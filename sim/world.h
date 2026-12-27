// The simulated robot on a track. Every number here is an assumption about a small robot with TT gear
// motors, not a measurement of the robot from 2023.
#pragma once
#include <string>
#include <vector>

#include "track.h"

namespace sim {

enum class Trouble {
  None,
  Gaps,        // short breaks in the line
  Noise,       // every sensor sample can be wrong
  Drift,       // the switching point of the sensors moves
  Dirt,        // dark spots beside the line: patterns no line can make
  StuckOn,     // one sensor always sees the line
  StuckOff,    // one sensor never sees it
  Dropouts,    // sensor samples missing for 5 to 60 ms
  Jitter,      // the main loop is held up now and then
  LineEnds,    // the line stops for good
  SensorDead,  // no sensor samples at all from some moment on
  Hang,        // the main loop hangs for 150 ms
  Push         // a knock moves the robot 30 to 45 mm sideways and turns it by up to 35 degrees
};
constexpr int kTroubles = 13;
const char* name(Trouble t);

struct Plant {
  // Fitted to the one trace the real robot left: its sketch turns 90 degrees in 231 ms at PWM 240
  // and rolls about 45 mm on before that. Wheel speed, track width and bar position follow from it.
  double top_speed = 0.55;   // m/s at full PWM
  double dead_pwm = 55;      // no movement below
  double lag = 0.06;         // s
  double track_width = 0.15; // m between the wheels
  double bar_ahead = 0.060;  // m from the axle to the sensor bar
  double pitch = 0.015;      // m between sensors
  double left_gain = 1, right_gain = 1;
  double blur = 0.0025;      // m, soft edge of a sensor
  double noise = 0.05;       // of the analogue value
};

struct Event {
  double t;
  lf::JunctionKind kind;  // None: the controller only knows that something is there
  Point bar;
};

struct Sample {
  float t, x, y, heading;
  int16_t left, right;
  uint8_t pattern, state;
};

struct Result {
  std::string controller, family, trouble;
  uint64_t seed = 0;
  bool completed = false;
  bool stopped = false;       // motors off at the end and kept off
  double progress = 0;        // 0 to 1
  double time = 0;
  double rms_mm = 0, max_mm = 0;
  int junctions = 0, recognised = 0, named = 0, false_junctions = 0;
  int searches = 0, found_again = 0;
  double search_ms = 0;       // longest successful search
  double stop_ms = -1;        // from the cause to motors off
  double run_on_mm = 0;       // way after the end of the line
  int bad_pwm = 0;            // outside -255 to 255
  int hard_reversals = 0;     // direction changed without a pause at zero
  std::string state, fault;
  std::vector<Sample> trace;
};

// One run. The controller calls advance() and reads pattern(); the world keeps the score.
class World {
 public:
  World(const Track& track, Trouble trouble, uint64_t seed, bool trace);

  // One millisecond. False if the run is over.
  bool advance();
  uint32_t ms() const { return ms_; }
  bool over() const { return over_; }
  bool sensor_ok() const { return sensor_ok_; }  // a new sample is there in this millisecond
  bool loop_blocked() const { return blocked_ > 0; }
  lf::Pattern pattern() const { return pattern_; }
  void drive(int left, int right);
  void junction_seen(lf::JunctionKind kind);
  void set_state(uint8_t s) { state_ = s; }
  Result result() const;
  const Track& track() const { return track_; }
  double x() const { return x_; }
  double y() const { return y_; }
  double heading() const { return h_; }
  Point bar() const;
  double trouble_time() const { return cause_; }
  const Plant& plant() const { return plant_; }

 private:
  void sense();
  void score();
  double motor(double v, int pwm, double gain) const;

  const Track& track_;
  Trouble trouble_;
  Random noise_;
  Plant plant_;
  bool keep_trace_;
  uint32_t ms_ = 0, limit_ = 0;
  bool over_ = false, completed_ = false, sensor_ok_ = true;
  int blocked_ = 0, missing_ = 0;
  lf::Pattern pattern_ = 0, on_ = 0;
  double x_ = 0, y_ = 0, h_ = 0, vl_ = 0, vr_ = 0;
  int left_ = 0, right_ = 0;
  double drift_[lf::kSensors] = {};
  bool pushed_ = false;
  int broken_ = 0;
  double trouble_at_ = 0;     // s
  double cause_ = -1;         // time the trouble that needs a stop began
  double motors_off_ = -1;    // time the motors went off and stayed off
  size_t at_ = 0;             // segment of the path
  double s_ = 0;
  double sum2_ = 0, worst_ = 0, run_on_ = 0;
  long n_ = 0;
  int last_left_ = 0, last_right_ = 0;
  uint32_t zero_left_ = 1000, zero_right_ = 1000;
  int bad_pwm_ = 0, hard_ = 0;
  uint8_t state_ = 0;
  std::vector<Event> events_;
  std::vector<Sample> trace_;
};

// The new firmware core in the loop.
Result run_new(const Track& track, Trouble trouble, uint64_t seed, const lf::Config& config, bool trace);

lf::Config with_route(lf::Config c, const Track& track);

}  // namespace sim
