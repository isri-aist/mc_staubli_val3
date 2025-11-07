#pragma once
#include <vector>

namespace mc_staubli_val3
{

enum class Driver
{
  val3
};

enum class Mode
{
  script,
  teachPanel
};

/**
 * Provides the same interface for val3
 * Specialize this interface for each driver
 *
 * All joint indices are specified in the robot generalized joint vector (e.g 6 dof for TX2_60)
 * The user is responsible for converting to/from the control robot's mbc generalized vectors.
 */
struct DriverBridge
{
  virtual ~DriverBridge() = default;
  virtual void sync() = 0;
  virtual void setDataRead() {}
  virtual std::vector<double> getActualQ() = 0;
  virtual std::vector<double> getJointTorques() = 0;
  virtual void servoJ(const std::vector<double> & q) = 0;
  virtual void speedJ(const std::vector<double> & alpha) = 0;
  virtual void stop() = 0;

  virtual Driver driver() const noexcept = 0;

  Mode mode() const noexcept
  {
    return mode_;
  }

  Mode mode_;
};

} // namespace mc_staubli_val3
