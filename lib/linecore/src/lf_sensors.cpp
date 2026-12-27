#include "lf_sensors.h"

namespace lf {

static int16_t sensor_position(uint8_t i) {
  return static_cast<int16_t>((static_cast<int16_t>(i) - 2) * kPitch);
}

static int16_t distance(int16_t a, int16_t b) {
  return static_cast<int16_t>(a > b ? a - b : b - a);
}

Reading read_pattern(Pattern p, int16_t expected) {
  Reading r = {false, 0, 0, 0, 0};
  uint8_t i = 0;
  while (i < kSensors) {
    if (!(p & (1u << i))) {
      ++i;
      continue;
    }
    const uint8_t first = i;
    Pattern bits = 0;
    while (i < kSensors && (p & (1u << i))) bits |= static_cast<Pattern>(1u << i++);
    const uint8_t last = static_cast<uint8_t>(i - 1);
    const int16_t lo = sensor_position(first), hi = sensor_position(last);
    int16_t middle = static_cast<int16_t>((lo + hi) / 2);
    if (last - first >= 2) middle = expected < lo ? lo : (expected > hi ? hi : expected);
    ++r.groups;
    if (!r.visible || distance(middle, expected) < distance(r.position, expected)) {
      r.visible = true;
      r.position = middle;
      r.width = static_cast<uint8_t>(last - first + 1);
      r.chosen = bits;
    }
  }
  return r;
}

Pattern away_from(int16_t position) {
  Pattern p = 0;
  for (uint8_t i = 0; i < kSensors; ++i)
    if (distance(sensor_position(i), position) >= kPitch + kPitch / 2) p |= static_cast<Pattern>(1u << i);
  return p;
}

void SensorBar::reset(const Config&, uint32_t now) {
  last_sample_ = now;
  suspect_since_ = now;
  last_position_ = 0;
  for (uint8_t i = 0; i < kSensors; ++i) {
    count_[i] = skipped_[i] = 0;
    on_since_[i] = now;
  }
  stable_ = stuck_ = dead_ = suspect_ = 0;
  has_data_ = had_line_ = false;
}

void SensorBar::sample(const Config& c, uint32_t now, Pattern raw) {
  const Pattern p = static_cast<Pattern>((raw ^ c.invert) & kAll);
  last_sample_ = now;
  has_data_ = true;
  for (uint8_t i = 0; i < kSensors; ++i) {
    const Pattern bit = static_cast<Pattern>(1u << i);
    if ((p ^ stable_) & bit) {
      if (++count_[i] >= c.debounce) {
        stable_ ^= bit;
        if (stable_ & bit) on_since_[i] = now;
        count_[i] = 0;
      }
    } else {
      count_[i] = 0;
    }
  }
}

uint8_t SensorBar::stuck_count() const {
  uint8_t n = 0;
  for (uint8_t i = 0; i < kSensors; ++i) n = static_cast<uint8_t>(n + ((stuck_ >> i) & 1u));
  return n;
}

void SensorBar::supervise(const Config& c, uint32_t now, const Reading& r) {
  // A mark far from the line that stays under the same sensor while the robot drives is no line.
  const Pattern extra = r.visible ? static_cast<Pattern>(pattern() & away_from(r.position)) : static_cast<Pattern>(0);
  const Pattern both = suspect_ & extra;
  if (both) {
    suspect_ = both;
    if (elapsed(now, suspect_since_) >= c.stuck_ms) {
      stuck_ |= suspect_;
      suspect_ = 0;
    }
  } else {
    suspect_ = extra;
    suspect_since_ = now;
  }

  // The line crosses an edge sensor within a moment, also at a junction. This check does not depend on
  // the other sensors: a robot that circles because of a stuck edge sees the real line in every round.
  for (uint8_t i = 0; i < kSensors; i = static_cast<uint8_t>(i + kSensors - 1)) {
    const Pattern bit = static_cast<Pattern>(1u << i);
    if ((pattern() & bit) && elapsed(now, on_since_[i]) >= c.off_centre_ms) stuck_ |= bit;
  }

  // The line went from one side of a sensor to the other, but the sensor never saw it.
  if (!r.visible) return;
  for (uint8_t i = 1; i < kSensors - 1; ++i) {
    const Pattern bit = static_cast<Pattern>(1u << i);
    if (stable_ & bit) {
      skipped_[i] = 0;
      dead_ &= static_cast<Pattern>(~bit);
    } else if (had_line_) {
      const int16_t at = sensor_position(i);
      if ((last_position_ < at && r.position > at) || (last_position_ > at && r.position < at)) {
        if (skipped_[i] < 4) ++skipped_[i];
        if (skipped_[i] >= 4) dead_ |= bit;
      }
    }
  }
  last_position_ = r.position;
  had_line_ = true;
}

}  // namespace lf
