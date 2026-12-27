#include "lf_config.h"

namespace lf {

static bool within(int32_t v, int32_t lo, int32_t hi) { return v >= lo && v <= hi; }

ConfigError check(const Config& c) {
  if (!within(c.period_ms, 1, 20) || !within(c.late_ms, 1, 50) || c.late_limit == 0 ||
      c.deadline_ms <= c.period_ms + c.late_ms)
    return ConfigError::Timing;
  if (!within(c.debounce, 1, 10) || c.invert > kAll || c.stale_ms < c.period_ms ||
      c.stale_ms > 100 || c.stale_fault_ms <= c.stale_ms || c.stale_fault_ms > 1000 ||
      !within(c.stuck_ms, 50, 5000) || !within(c.dark_ms, 100, 5000) || c.max_stuck > 2 ||
      c.arm_ms < 100 || !within(c.off_centre_ms, 100, 5000) || !within(c.still_ms, 200, 10000) ||
      c.probe_ms < 100 || c.probe_ms > 5000 || !within(c.probe, 0, 1000))
    return ConfigError::Sensor;
  if (!within(c.max_pwm, 1, 255) || !within(c.min_pwm, 0, c.max_pwm) || c.slew == 0 ||
      !within(c.reverse_ms, 1, 200))
    return ConfigError::Motor;
  const int16_t speeds[] = {c.cruise, c.junction_speed, c.turn_speed, c.search_speed,
                            c.degraded_speed};
  for (int16_t v : speeds)
    if (!within(v, c.min_pwm, c.max_pwm)) return ConfigError::Speed;
  if (!within(c.slow_down, 0, c.cruise)) return ConfigError::Speed;
  if (!within(c.kp, 1, 1024) || !within(c.kd, 0, 4096) || c.d_filter == 0) return ConfigError::Gain;
  if (!within(c.settle_ms, c.period_ms, 500) || c.wide_min_ms > 200 || c.fresh_ms < 20 || c.rearm_ms > 2000 || c.advance_ms > 2000 ||
      c.turn_min_ms >= c.turn_max_ms || c.turn_max_ms > 5000 || c.gap_ms > 2000 ||
      !within(c.search_ms, 50, 2000) || !within(c.max_searches, 1, 10) ||
      c.max_searches_total < c.max_searches || c.stable_ms > 10000)
    return ConfigError::Recovery;
  if (c.route_length > kMaxRoute) return ConfigError::Route;
  for (uint8_t i = 0; i < c.route_length; ++i)
    if (static_cast<uint8_t>(c.route[i]) > static_cast<uint8_t>(Move::Stop))
      return ConfigError::Route;
  return ConfigError::None;
}

}  // namespace lf
