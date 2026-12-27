// Control core of the line follower.
//
//   Robot robot;
//   robot.begin(config, millis, reset_by_watchdog);
//   every millisecond:  robot.sample(millis, pattern);
//   in the main loop:   if (robot.update(millis)) write robot.motors();
//
// All calls return at once. The core never waits.
#pragma once
#include "lf_config.h"
#include "lf_motors.h"
#include "lf_sensors.h"
#include "lf_types.h"

namespace lf {

struct Counters {
  uint16_t junctions;       // with a choice
  uint16_t corners;         // only one way to go
  uint16_t searches;
  uint16_t late_steps;
  uint16_t route_mismatch;  // the route asked for a way that is not there
  uint16_t holds;           // stops because of old sensor data
};

class Robot {
 public:
  void begin(const Config& c, uint32_t now, bool watchdog_reset);
  void sample(uint32_t now, Pattern raw);
  bool update(uint32_t now);  // true if a control step ran
  void start() { start_ = true; }
  void stop();

  Motors motors() const { return stage_.output(); }
  State state() const { return state_; }
  Fault fault() const { return fault_; }
  ConfigError config_error() const { return config_error_; }
  JunctionKind last_junction() const { return last_kind_; }
  int16_t position() const { return position_; }
  Pattern pattern() const { return bar_.pattern(); }
  Pattern stuck() const { return bar_.stuck(); }
  Pattern dead() const { return bar_.dead(); }
  bool degraded() const { return bar_.stuck() != 0 || bar_.dead() != 0; }
  const Counters& counters() const { return counters_; }
  const Config& config() const { return config_; }
  // The hardware watchdog may only be served while this is true.
  bool healthy() const { return fault_ != Fault::Deadline; }

 private:
  void enter(State s, uint32_t now);
  void fail(Fault f, uint32_t now);
  bool timing_ok(uint32_t now);
  void follow(uint32_t now, const Reading& r);
  void junction(uint32_t now, const Reading& r);
  bool branch(uint32_t now, const Reading& r);  // notes the sides of a crossing line
  void choose(uint32_t now, bool straight);
  void turn(uint32_t now);
  bool moving_line(uint32_t now, const Reading& r);
  void gap(uint32_t now, const Reading& r);
  void search(uint32_t now, const Reading& r);
  void begin_search(uint32_t now, bool right, bool back = false);
  Reading read() const;
  void steer(int16_t speed, int16_t position);
  void spin(int16_t speed, bool right);
  int16_t limited(int16_t speed) const;
  uint32_t in_state(uint32_t now) const { return elapsed(now, entered_); }

  Config config_;
  SensorBar bar_;
  MotorStage stage_;
  Counters counters_;
  uint32_t last_step_;
  uint32_t still_since_;  // last change of the pattern while following
  uint32_t entered_;
  uint32_t mark_;         // last wide pattern, or start of the turn on the spot
  uint32_t follow_since_;
  uint32_t armed_since_;
  uint32_t lock_until_;   // start of the time without new junctions
  int32_t slow_position_; // filtered position, 256 per unit
  int16_t position_;
  Pattern still_;
  State state_;
  Fault fault_;
  ConfigError config_error_;
  JunctionKind last_kind_;
  uint8_t wide_steps_;
  uint8_t late_run_;
  uint8_t searches_;
  uint8_t route_index_;
  bool saw_left_, saw_right_;
  bool turn_right_, turning_, line_left_;
  bool search_right_, search_back_;
  bool armed_, start_, locked_, holding_;
};

const char* name(State s);
const char* name(Fault f);

}  // namespace lf
