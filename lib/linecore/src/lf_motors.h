#pragma once
#include "lf_config.h"

namespace lf {

// Last stage before the motor driver. Every command goes through it: limits, slew rate,
// dead zone of the gear motors and a pause at zero before a change of direction.
class MotorStage {
 public:
  void reset();
  Motors drive(const Config& c, int16_t left, int16_t right);
  Motors stop();  // at once, without the slew rate
  Motors output() const { return out_; }

 private:
  struct Side {
    int16_t speed;
    uint8_t pause;
  };
  static int16_t step(const Config& c, Side& s, int16_t target);
  Side left_;
  Side right_;
  Motors out_;
};

int16_t clamp16(int32_t v, int16_t lo, int16_t hi);

}  // namespace lf
