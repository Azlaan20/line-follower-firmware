#include "lf_motors.h"

namespace lf {

int16_t clamp16(int32_t v, int16_t lo, int16_t hi) {
  if (v < lo) return lo;
  if (v > hi) return hi;
  return static_cast<int16_t>(v);
}

void MotorStage::reset() {
  left_ = {0, 0};
  right_ = {0, 0};
  out_ = {0, 0};
}

Motors MotorStage::stop() {
  reset();
  return out_;
}

int16_t MotorStage::step(const Config& c, Side& s, int16_t target) {
  target = clamp16(target, static_cast<int16_t>(-c.max_pwm), c.max_pwm);
  // Between zero and the smallest useful value: round to the nearer one.
  const int16_t size = target < 0 ? static_cast<int16_t>(-target) : target;
  if (size < c.min_pwm) {
    const int16_t lifted = 2 * size >= c.min_pwm ? c.min_pwm : static_cast<int16_t>(0);
    target = target < 0 ? static_cast<int16_t>(-lifted) : lifted;
  }

  if (s.pause > 0) {
    --s.pause;
    s.speed = 0;
    return 0;
  }
  const bool reversing = (s.speed > 0 && target < 0) || (s.speed < 0 && target > 0);
  if (reversing) {
    s.speed = 0;
    // Round up, so the pause is never shorter than asked for. This step is the first of it.
    s.pause = static_cast<uint8_t>((c.reverse_ms + c.period_ms - 1) / c.period_ms - 1);
    return 0;
  }
  int16_t from = s.speed;
  if (from == 0 && target != 0) from = target > 0 ? c.min_pwm : static_cast<int16_t>(-c.min_pwm);
  s.speed = clamp16(target, static_cast<int16_t>(from - c.slew), static_cast<int16_t>(from + c.slew));
  const int16_t now = s.speed < 0 ? static_cast<int16_t>(-s.speed) : s.speed;
  if (target == 0 && now < c.min_pwm) s.speed = 0;
  return s.speed;
}

Motors MotorStage::drive(const Config& c, int16_t left, int16_t right) {
  out_.left = step(c, left_, left);
  out_.right = step(c, right_, right);
  return out_;
}

}  // namespace lf
