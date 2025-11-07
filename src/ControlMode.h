#pragma once

#include <mc_rtc/Configuration.h>
#include <mc_rtc/logging.h>

namespace mc_staubli_val3
{

enum class ControlMode
{
  Position,
  Velocity,
  Torque
};
} // namespace mc_staubli_val3

namespace mc_rtc
{

template<>
struct ConfigurationLoader<mc_staubli_val3::ControlMode>
{
  static Configuration save(const mc_staubli_val3::ControlMode & cm)
  {
    Configuration c;
    switch(cm)
    {
      case mc_staubli_val3::ControlMode::Position:
        c.add("cm", "Position");
        break;
      case mc_staubli_val3::ControlMode::Velocity:
        c.add("cm", "Velocity");
        break;
      case mc_staubli_val3::ControlMode::Torque:
        c.add("cm", "Torque");
        break;
      default:
        log::error_and_throw<std::runtime_error>("ControlMode has unexpected value");
    }
    return c("cm");
  }

  static mc_staubli_val3::ControlMode load(const Configuration & conf)
  {
    std::string cm = conf;
    if(cm == "Position")
    {
      return mc_staubli_val3::ControlMode::Position;
    }
    if(cm == "Velocity")
    {
      return mc_staubli_val3::ControlMode::Velocity;
    }
    if(cm == "Torque")
    {
      return mc_staubli_val3::ControlMode::Torque;
    }
    log::error_and_throw<std::runtime_error>("ControlMode has unexpected value {}", cm);
  }
};

} // namespace mc_rtc
