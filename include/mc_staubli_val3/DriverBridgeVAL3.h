#pragma once

#include <mc_rtc/logging.h>
#include <mc_staubli_val3/DriverBridge.h>

#include <socket/tcp_socket.h>

#include <condition_variable>

namespace mc_staubli_val3
{

struct DriverBridgeVAL3 : public DriverBridge
{
  DriverBridgeVAL3(const std::string & ip) : DriverBridge()
  {
    tcp_receive = std::make_unique<TcpClient>(ip, 11002);
    tcp_control = std::make_unique<TcpClient>(ip, 11000);

    tcp_receive->connect();

    tcp_control->setBuffer(tcp_receive->getBuffer());
    tcp_control->connect();

    mode_ = Mode::script;
  }

  ~DriverBridgeVAL3()
  {
    tcp_control->stop();
    tcp_receive->stop();
  }

  std::vector<double> getActualQ() override
  {
    float * buffer = tcp_receive->getBuffer();
    std::vector<double> q(buffer, buffer + 6);
    return q;
  }

  std::vector<double> getJointTorques() override
  {
    // TODO implement
    return {};
  }

  void servoJ(const std::vector<double> & q) override
  {
    std::vector<float> qf(q.begin(), q.end());
    tcp_control->setBuffer(qf.data());
  }

  void speedJ(const std::vector<double> & dq) override
  {
    // TODO send joint velocities
  }

  void stop() override
  {
    tcp_control->stop();
    tcp_receive->stop();
  }

  Driver driver() const noexcept override
  {
    return Driver::val3;
  }

  void sync() override {}

protected:
  /* Communication information with a real robot */
  std::unique_ptr<TcpClient> tcp_receive;
  std::unique_ptr<TcpClient> tcp_control;
};

} // namespace mc_staubli_val3
