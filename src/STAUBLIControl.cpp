
#include "STAUBLIControl.h"
#include "ControlMode.h"
#include <condition_variable>
#include <ctime>
#include <exception>
#include <iostream>
#include <mc_control/mc_global_controller.h>
#include <mc_rtc/gui/Label.h>
#include <mc_rtc/logging.h>
#include <mutex>
#include <thread>

#include <boost/program_options.hpp>
namespace po = boost::program_options;

namespace mc_staubli_val3
{

struct ControlLoopDataBase
{

  ControlLoopDataBase(ControlMode cm) : cm_(cm), controller_(nullptr), staubli_threads_(nullptr){};

  ControlMode cm_;
  mc_control::MCGlobalController * controller_;
  std::thread * controller_run_ = nullptr;
  std::condition_variable controller_run_cv_;
  std::vector<std::thread> * staubli_threads_;
};

template<ControlMode cm>
struct ControlLoopData : public ControlLoopDataBase
{
  ControlLoopData() : ControlLoopDataBase(cm), staublis(nullptr){};

  std::vector<StaubliControlLoopPtr<cm>> * staublis;
};

template<ControlMode cm>
void * global_thread_init(mc_control::MCGlobalController::GlobalConfiguration & qconfig, const bool & interrupt)
{
  auto staubliConfig = qconfig.config("STAUBLI_VAL3");

  auto loop_data = new ControlLoopData<cm>();
  loop_data->controller_ = new mc_control::MCGlobalController(qconfig);
  loop_data->staubli_threads_ = new std::vector<std::thread>();
  auto & controller = *loop_data->controller_;

  double cycle_s = staubliConfig("RobotTimestep");
  double controller_s = controller.controller().timeStep;
  size_t cycle_ns = cycle_s * 1e9;
  size_t controller_ns = controller_s * 1e9;
  if(controller_ns < cycle_ns)
  {
    mc_rtc::log::error_and_throw("[mc_staubli_val3] mc_rtc cannot run faster than the robot's control frequency "
                                 "(RobotTimeStep= {}ms, Timestep={}ms)",
                                 cycle_s, controller_s);
  }
  if(controller_ns % cycle_ns != 0)
  {
    mc_rtc::log::error_and_throw(
        "[mc_staubli_val3] mc_rtc timestep must be a multiple of the robot's control loop frequency "
        "(RobotTimeStep= {}ms, Timestep={}ms)",
        cycle_s, controller_s);
  }

  size_t n_steps = controller_ns / cycle_ns;
  size_t freq = std::ceil(1 / controller_s);
  size_t robot_freq = std::ceil(1 / cycle_s);
  mc_rtc::log::info("[mc_staubli_val3] mc_rtc running at {}Hz, robot running at {}Hz, will compute commands every {} "
                    "robot control step",
                    freq, robot_freq, n_steps);
  auto & robots = controller.controller().robots();
  // Initialize all real robots
  for(size_t i = controller.realRobots().size(); i < robots.size(); ++i)
  {
    controller.realRobots().robotCopy(robots.robot(i), robots.robot(i).name());
  }
  // Initialize controlled staubli robots
  loop_data->staublis = new std::vector<StaubliControlLoopPtr<cm>>();
  auto & staublis = *loop_data->staublis;

  std::vector<std::thread> staubli_init_thread;
  std::mutex staubli_init_mutex;
  std::condition_variable staubli_init_cv;
  bool staubli_init_ready = false;
  for(auto & robot : robots)
  {
    if(robot.mb().nrDof() == 0)
    {
      continue;
    }

    if(staubliConfig.has(robot.name()))
    {
      std::string ip = staubliConfig(robot.name())("ip");
      staubli_init_thread.emplace_back(
          [&, ip]()
          {
            {
              std::unique_lock<std::mutex> lock(staubli_init_mutex);
              staubli_init_cv.wait(lock, [&staubli_init_ready]() { return staubli_init_ready; });
            }

            auto staubli = std::unique_ptr<STAUBLIControlLoop<cm>>(
                new STAUBLIControlLoop<cm>(Driver::val3, robot.name(), ip, cycle_s));
            std::unique_lock<std::mutex> lock(staubli_init_mutex);
            staublis.emplace_back(std::move(staubli));
          });
    }
    else
    {
      mc_rtc::log::warning("The loaded controller uses an actuated robot that is not configured and not ignored: {}",
                           robot.name());
    }
  }

  staubli_init_ready = true;
  staubli_init_cv.notify_all();
  for(auto & th : staubli_init_thread)
  {
    th.join();
  }

  for(auto & staubli : staublis)
  {
    staubli->init(controller);
  }

  controller.init(robots.robot().encoderValues());
  std::vector<double> qIn(6, 0.0);
  for(int i = 0; i < 6; ++i)
  {
    qIn[i] = robots.robot().mbc().q[robots.robot().jointIndexInMBC(i)][0];
  }
  std::cout << "qIn is " << qIn[0] << " " << qIn[1] << " " << qIn[2] << " " << qIn[3] << " " << qIn[4] << " " << qIn[5]
            << std::endl;
  controller.running = true;
  controller.controller().gui()->addElement(
      {"STAUBLI"}, mc_rtc::gui::Button("Stop controller", [&controller]() { controller.running = false; }));

  // Start staubli control loop
  static std::mutex startMutex;
  static std::condition_variable startCV;
  static bool startControl = false;

  for(auto & staubli : staublis)
  {
    // Create STAUBLI control threads but don't run them yet, wait on startCV
    // until the first control command has been computed (by MCGlobalController::run)
    loop_data->staubli_threads_->emplace_back(
        [&]() { staubli->controlThread(controller, startMutex, startCV, startControl, controller.running); });
  }

  // Create main mc_rtc control thread:
  // - get the latest sensor readings from the robots
  // - run mc_rtc controller (MCGlobalController::run)
  // - sends the latest command
  //
  // This thread runs at the same frequency as the low-level control (cycle_ns).
  // However, the mc_rtc control loop can run at a lower frequency.
  // This frequency must be a multiple (n_steps) of cycle_ns as lower frequencies
  // are simply achieved by calling MCGlobalController every n_steps iterations of the low-level control loop
  loop_data->controller_run_ = new std::thread(
      [loop_data, n_steps, &interrupt]()
      {
        auto controller_ptr = loop_data->controller_;
        auto & controller = *controller_ptr;
        auto & staublis_ = *loop_data->staublis;
        std::mutex controller_run_mtx;
        std::timespec tv;
        clock_gettime(CLOCK_REALTIME, &tv);
        // Current time in milliseconds
        double current_t = tv.tv_sec * 1000 + tv.tv_nsec * 1e-6;
        // Will record the time that passed between two runs
        double elapsed_t = 0;
        controller.controller().logger().addLogEntry("mc_staubli_delay", [&elapsed_t]() { return elapsed_t; });

        size_t n_iter = n_steps;

        while(controller.running)
        {
          std::unique_lock lck(controller_run_mtx);
          loop_data->controller_run_cv_.wait(lck);
          if(interrupt)
          {
            std::cout << "controller_run_ interrupted" << std::endl;
            controller.running = false;
            return;
          }
          clock_gettime(CLOCK_REALTIME, &tv);
          elapsed_t = tv.tv_sec * 1000 + tv.tv_nsec * 1e-6 - current_t;
          current_t = elapsed_t + current_t;

          // Update from the latest available staubli sensors (non blocking)
          for(auto & staubli : staublis_)
          {
            if(staubli->mode() == Mode::script) staubli->updateSensors(controller);
          }

          if(n_iter % n_steps == 0)
          {
            // Run the controller
            // std::cout << "Running the controller at iter " << n_iter << std::endl;
            controller.run();
          }

          // Wait until the first command has been computed to start the robot's control loop
          startControl = true;
          startCV.notify_all();

          // Update staubli commands (non blocking)
          // If mc_rtc is running at a lower frequency than the low-level control, then intermediate commands
          // will need to be interpolated (especially for position control)
          for(auto & staubli : staublis_)
          {
            if(staubli->mode() == Mode::script) staubli->updateControl(controller);
          }
          n_iter++;
        }
      });

  return loop_data;
}

template<ControlMode cm>
void run_impl(void * data, const bool & interrupt)
{
  auto control_data = static_cast<ControlLoopData<cm> *>(data);
  auto controller_ptr = control_data->controller_;
  auto & controller = *controller_ptr;
  if(interrupt)
  {
    controller.running = false;
  }
  while(controller.running)
  {
    control_data->controller_run_cv_.notify_one();

    // Sleep until the next cycle
    sched_yield();
  }
  std::cout << "Waiting for the staubli control threads to stop" << std::endl;
  for(auto & th : *control_data->staubli_threads_)
  {
    th.join();
  }
  std::cout << "Waiting for the main control thread to stop" << std::endl;
  control_data->controller_run_cv_.notify_one();
  control_data->controller_run_->join();
  std::cout << "Main control thread stopped" << std::endl;
  control_data->staublis->clear();
  delete control_data->staublis;
  delete controller_ptr;
}

void run(void * data, const bool & interrupt)
{
  auto control_data = static_cast<ControlLoopDataBase *>(data);
  switch(control_data->cm_)
  {
    case ControlMode::Position:
      run_impl<ControlMode::Position>(data, interrupt);
      break;
    case ControlMode::Velocity:
      run_impl<ControlMode::Velocity>(data, interrupt);
      break;
    case ControlMode::Torque:
      run_impl<ControlMode::Torque>(data, interrupt);
      break;
  }
}

void * init(int argc, char * argv[], uint64_t & cycle_ns, const bool & interrupt)
{
  std::string conf_file = "";
  po::options_description desc("MCControlStaubli options");
  // clang-format off
   desc.add_options()
    ("help", "Display help message")
    ("conf,f", po::value<std::string>(&conf_file), "Configuration file");
  // clang-format on

  po::variables_map vm;
  po::store(po::parse_command_line(argc, argv, desc), vm);
  po::notify(vm);

  if(vm.count("help"))
  {
    std::cout << desc << "\n";
    std::cout << "see etc/mc_rtc_staubli.yaml for staubli_val3 configuration\n";
    return nullptr;
  }

  mc_control::MCGlobalController::GlobalConfiguration gconfig(conf_file, nullptr);
  if(!gconfig.config.has("STAUBLI_VAL3"))
  {
    mc_rtc::log::error_and_throw<std::runtime_error>(
        "No STAUBLI_VAL3 section in the configuration, see etc/mc_rtc_staubli.yaml for an example");
  }
  auto staubliConfig = gconfig.config("STAUBLI_VAL3");
  ControlMode cm = staubliConfig("ControlMode", ControlMode::Position);
  if(staubliConfig.has("RobotTimestep"))
  {
    cycle_ns = static_cast<double>(staubliConfig("RobotTimestep")) * 1e9;
  }
  else
  {
    staubliConfig.add("RobotTimestep", cycle_ns * 1e-9);
  }
  auto cycle_s = cycle_ns * 1e-9;
  if(cycle_s < 0.001)
  {
    mc_rtc::log::error_and_throw<std::runtime_error>("RobotTimestep must be at least 1ms");
  }
  mc_rtc::log::info("RobotTimestep is: {}s (frequency={:.2f}Hz), the RT thread will run at this frequency", cycle_s,
                    1 / cycle_s);
  try
  {
    switch(cm)
    {
      case ControlMode::Position:
        return global_thread_init<ControlMode::Position>(gconfig, interrupt);
      case ControlMode::Velocity:
        return global_thread_init<ControlMode::Velocity>(gconfig, interrupt);
      case ControlMode::Torque:
        return global_thread_init<ControlMode::Torque>(gconfig, interrupt);
      default:
        return nullptr;
    }
  }
  catch(const std::exception & e)
  {
    std::cerr << "mc_staubli_val3::Exception " << e.what() << "\n";
    return nullptr;
  }
}

} // namespace mc_staubli_val3
