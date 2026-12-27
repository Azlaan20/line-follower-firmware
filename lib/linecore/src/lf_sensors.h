#pragma once
#include "lf_config.h"

namespace lf {

// What one pattern says about the line.
struct Reading {
  bool visible;
  int16_t position;  // of the line in the chosen mark, -2000 to 2000
  uint8_t width;     // sensors in the chosen mark
  uint8_t groups;    // separate marks
  Pattern chosen;    // sensors of the chosen mark
};

// Picks the mark that is closest to `expected`. The tape covers one or two sensors, so in a wider mark
// the line is where it was expected, not in the middle. Defined for all 32 patterns.
Reading read_pattern(Pattern p, int16_t expected);

// Sensors that are too far from the line at `position` to see it.
Pattern away_from(int16_t position);

// Turns raw samples into a checked pattern: polarity, debouncing, age, stuck and dead sensors.
class SensorBar {
 public:
  void reset(const Config& c, uint32_t now);
  void sample(const Config& c, uint32_t now, Pattern raw);
  // Once per control step, only while the robot drives.
  void supervise(const Config& c, uint32_t now, const Reading& r);
  // On for less than fresh_ms.
  bool fresh(const Config& c, uint32_t now, uint8_t sensor) const {
    return elapsed(now, on_since_[sensor]) < c.fresh_ms;
  }

  Pattern pattern() const { return stable_ & static_cast<Pattern>(~stuck_); }
  bool has_data() const { return has_data_; }
  uint32_t age(uint32_t now) const { return elapsed(now, last_sample_); }
  Pattern stuck() const { return stuck_; }  // ignored, always dark
  Pattern dead() const { return dead_; }    // never dark although the line passed
  uint8_t stuck_count() const;
  void ignore(Pattern p) { stuck_ |= p; }

 private:
  uint32_t last_sample_;
  uint32_t suspect_since_;
  uint32_t on_since_[kSensors];
  int16_t last_position_;
  uint8_t count_[kSensors];
  uint8_t skipped_[kSensors];
  Pattern stable_;
  Pattern stuck_;
  Pattern dead_;
  Pattern suspect_;
  bool has_data_;
  bool had_line_;
};

}  // namespace lf
