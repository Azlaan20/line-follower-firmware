#pragma once
#include "lf_types.h"

namespace lf {

constexpr uint8_t kMaxRoute = 16;

enum class ConfigError : uint8_t { None, Timing, Sensor, Speed, Gain, Motor, Recovery, Route };

struct Config {
  // Timing
  uint8_t period_ms = 5;       // control step
  uint8_t late_ms = 2;         // a step this much late counts as missed
  uint8_t late_limit = 5;      // missed steps in a row until the robot stops
  uint8_t deadline_ms = 40;    // one step later than this stops the robot at once

  // Sensors
  uint8_t debounce = 5;          // equal samples until a sensor bit changes
  uint8_t invert = 0;            // bits of sensors with inverted output
  uint16_t stale_ms = 20;        // older data: motors off
  uint16_t stale_fault_ms = 200; // still no data: fault
  uint16_t stuck_ms = 350;       // time a second, separate mark must stay until its sensor is ignored
  uint16_t dark_ms = 700;        // time with a wide mark until it counts as implausible
  uint16_t off_centre_ms = 400;  // steering hard for this long without any change, or an edge sensor
                                 // on for this long: sensor stuck
  uint16_t still_ms = 1500;      // pattern unchanged for this long: steer a little to test the sensors
  uint16_t probe_ms = 1000;      // still no change after this: fault
  int16_t probe = 500;           // size of the test, as a position
  uint8_t max_stuck = 1;         // ignored sensors the robot may drive with
  uint16_t arm_ms = 500;         // line under the middle for this long before the start
  bool need_start = false;       // wait for a start button as well

  // Speeds in PWM steps, 0 to 255
  int16_t cruise = 175;
  int16_t slow_down = 60;        // taken off at the edge of the sensor bar
  int16_t junction_speed = 140;
  int16_t turn_speed = 135;
  int16_t search_speed = 125;
  int16_t degraded_speed = 130;  // limit while a sensor is ignored

  // Steering, both divided by 1024
  int16_t kp = 93;
  int16_t kd = 0;      // no gain in the study, see docs/DESIGN.md
  uint8_t d_filter = 40;         // 1 to 255, larger follows faster

  // Junctions
  uint8_t wide_min_ms = 25;      // shorter wide marks are dirt or noise
  uint8_t fresh_ms = 100;        // an edge sensor that was on longer is no new branch
  uint16_t settle_ms = 40;       // time after the wide mark until the junction is named
  uint16_t rearm_ms = 150;       // no new junction for this long
  uint16_t advance_ms = 170;     // roll until the wheels are over the junction
  uint16_t turn_min_ms = 260;    // about 40 degrees, so the old line cannot count as the new one
  uint16_t turn_max_ms = 1200;

  // Lost line
  uint16_t gap_ms = 300;         // go straight on over a gap
  uint16_t search_ms = 600;      // first sweep, the second one is twice as long
  uint8_t max_searches = 3;      // in a row
  uint8_t max_searches_total = 8;  // since the start
  uint16_t stable_ms = 1000;     // time on the line until the count starts again

  // Motors
  int16_t max_pwm = 230;
  int16_t min_pwm = 70;          // below this the gear motors do not turn
  uint8_t slew = 25;             // largest change per step
  uint8_t reverse_ms = 10;       // pause at zero before the direction changes

  // What to do at junctions with a choice. After the end: straight on if possible, else right.
  uint8_t route_length = 0;
  Move route[kMaxRoute] = {};
};

ConfigError check(const Config& c);

}  // namespace lf
