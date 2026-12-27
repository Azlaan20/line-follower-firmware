#include "world.h"

#include <algorithm>

namespace sim {

const char* name(Trouble t) {
  static const char* const names[] = {"none",      "gaps",     "noise",  "drift",     "dirt",        "stuck_on",
                                      "stuck_off", "dropouts", "jitter", "line_ends", "sensor_dead", "hang", "push"};
  return names[static_cast<int>(t)];
}

World::World(const Track& track, Trouble trouble, uint64_t seed, bool trace)
    : track_(track), trouble_(trouble), noise_(seed ^ 0xA5A5A5A5ull), keep_trace_(trace) {
  // No two robots are equal: battery, motors and start position differ from run to run.
  Random r(seed * 31ull + 17ull);
  plant_.top_speed *= r.range(0.88, 1.08);
  plant_.lag = r.range(0.045, 0.075);
  plant_.dead_pwm = r.range(45, 65);
  plant_.left_gain = r.range(0.96, 1.04);
  plant_.right_gain = r.range(0.96, 1.04);
  y_ = r.range(-0.006, 0.006);
  h_ = r.range(-0.08, 0.08);
  x_ = 0.02;
  broken_ = r.pick(lf::kSensors);
  trouble_at_ = r.range(1.5, 3.5);
  for (double& d : drift_) d = trouble == Trouble::Drift ? r.range(-0.32, 0.32) : r.range(-0.05, 0.05);
  limit_ = static_cast<uint32_t>(1000 * (track.length() / 0.12 + 5));
  sense();
}

Point World::bar() const {
  return {x_ + plant_.bar_ahead * cosine(h_), y_ + plant_.bar_ahead * sine(h_)};
}

void World::sense() {
  const double c = cosine(h_), s = sine(h_), t = ms_ * 0.001;
  const Point b = {x_ + plant_.bar_ahead * c, y_ + plant_.bar_ahead * s};
  pattern_ = 0;
  for (int i = 0; i < lf::kSensors; ++i) {
    const double off = (2 - i) * plant_.pitch;  // left is positive y
    const double d = track_.distance({b.x - off * s, b.y + off * c});
    double a = 0.5 + (track_.half_width - d) / (2 * plant_.blur);
    a = std::min(1.0, std::max(0.0, a));
    a += plant_.noise * (trouble_ == Trouble::Noise ? 4 : 1) * noise_.normal();
    const double drift = drift_[i] * (trouble_ == Trouble::Drift ? std::min(1.0, t / 5) : 1);
    // The comparator on the sensor board has a little hysteresis.
    const bool was = on_ & (1u << i);
    if (a > 0.5 + drift + (was ? -0.05 : 0.05)) pattern_ |= static_cast<lf::Pattern>(1u << i);
  }
  on_ = pattern_;
  if (trouble_ == Trouble::Noise)
    for (int i = 0; i < lf::kSensors; ++i)
      if (noise_.chance(0.02)) pattern_ ^= static_cast<lf::Pattern>(1u << i);
  if (t >= trouble_at_) {
    if (trouble_ == Trouble::StuckOn) pattern_ |= static_cast<lf::Pattern>(1u << broken_);
    if (trouble_ == Trouble::StuckOff) pattern_ &= static_cast<lf::Pattern>(~(1u << broken_));
  }
}

double World::motor(double v, int pwm, double gain) const {
  const double size = std::abs(pwm);
  double target = 0;
  if (size > plant_.dead_pwm)
    target = gain * plant_.top_speed * (size - plant_.dead_pwm) / (255 - plant_.dead_pwm);
  if (pwm < 0) target = -target;
  return v + (target - v) * 0.001 / plant_.lag;
}

void World::drive(int left, int right) {
  if (std::abs(left) > 255 || std::abs(right) > 255) ++bad_pwm_;
  left_ = std::max(-255, std::min(255, left));
  right_ = std::max(-255, std::min(255, right));
  const auto turnover = [&](int now, int& last, uint32_t& zero) {
    if (now == 0) return;
    // Less than 5 ms at zero between forward and backward counts as a hard reversal.
    if (last != 0 && (now > 0) != (last > 0) && zero < 5) ++hard_;
    last = now;
    zero = 0;
  };
  turnover(left_, last_left_, zero_left_);
  turnover(right_, last_right_, zero_right_);
}

void World::junction_seen(lf::JunctionKind kind) { events_.push_back({ms_ * 0.001, kind, bar()}); }

bool World::advance() {
  if (over_) return false;
  ++ms_;
  const double t = ms_ * 0.001, dt = 0.001;
  if (left_ == 0) ++zero_left_;
  if (right_ == 0) ++zero_right_;
  vl_ = motor(vl_, left_, plant_.left_gain);
  vr_ = motor(vr_, right_, plant_.right_gain);
  const double v = (vl_ + vr_) / 2, w = (vr_ - vl_) / plant_.track_width;
  x_ += v * dt * cosine(h_ + w * dt / 2);
  y_ += v * dt * sine(h_ + w * dt / 2);
  h_ = wrap(h_ + w * dt);

  if (left_ == 0 && right_ == 0) {
    if (motors_off_ < 0) motors_off_ = t;
  } else {
    motors_off_ = -1;
  }

  if (trouble_ == Trouble::Push && !pushed_ && t >= trouble_at_) {
    bool free = true;  // not at a junction, where the way to go on would be unclear
    for (const TrueJunction& j : track_.junctions) free = free && std::fabs(j.s - s_) > 0.25;
    if (free) {
      const int sign = noise_.chance(0.5) ? 1 : -1;
      const double side = sign * noise_.range(0.030, 0.045);
      x_ -= side * sine(h_);
      y_ += side * cosine(h_);
      h_ = wrap(h_ + noise_.range(-0.6, 0.6));
      pushed_ = true;
    }
  }

  // Trouble with time
  sensor_ok_ = true;
  if (trouble_ == Trouble::Dropouts) {
    if (missing_ > 0)
      --missing_, sensor_ok_ = false;
    else if (t > 1 && noise_.chance(0.004))
      missing_ = 5 + noise_.pick(56);
  }
  if (trouble_ == Trouble::SensorDead && t >= trouble_at_) {
    sensor_ok_ = false;
    if (cause_ < 0) cause_ = t;
  }
  if (blocked_ > 0) --blocked_;
  else if (trouble_ == Trouble::Jitter && t > 1 && noise_.chance(0.02))
    blocked_ = 1 + noise_.pick(8);
  else if (trouble_ == Trouble::Hang && t >= trouble_at_ && cause_ < 0) {
    blocked_ = 150;
    cause_ = t;
  }
  if (sensor_ok_) sense();
  score();
  if (keep_trace_ && ms_ % 20 == 0)
    trace_.push_back({static_cast<float>(t), static_cast<float>(x_), static_cast<float>(y_),
                      static_cast<float>(h_), static_cast<int16_t>(left_), static_cast<int16_t>(right_),
                      pattern_, state_});
  if (ms_ >= limit_) over_ = true;
  // Everything is said once the robot stands still with its motors off.
  if (motors_off_ >= 0 && t - motors_off_ > 1.5 && t > 3) over_ = true;
  return !over_;
}

void World::score() {
  // Progress goes on along the way step by step: at most 15 cm can be cut off, for example at the
  // inside of a corner. The axle has to stay within 10 cm of the way.
  const auto& p = track_.path;
  double nearest = 0.10;
  const double from = s_;
  for (size_t i = at_; i + 1 < p.size() && track_.path_s[i] <= from + 0.15; ++i) {
    const double dx = p[i + 1].x - p[i].x, dy = p[i + 1].y - p[i].y;
    const double l = track_.path_s[i + 1] - track_.path_s[i];
    const double u = std::min(l, std::max(0.0, ((x_ - p[i].x) * dx + (y_ - p[i].y) * dy) / l));
    const double d = segment_distance({p[i], p[i + 1]}, {x_, y_});
    if (d < nearest && track_.path_s[i] + u <= from + 0.15) {
      nearest = d;
      if (track_.path_s[i] + u > s_) s_ = track_.path_s[i] + u, at_ = i;
    }
  }
  const Point b = bar();
  if (track_.line_end >= 0) {
    // The bar has passed the end of the line: from here on the robot should stop.
    const Point e = {p[p.size() - 2].x, p[p.size() - 2].y};
    if (cause_ < 0 && s_ + plant_.bar_ahead >= track_.line_end) cause_ = ms_ * 0.001;
    if (cause_ >= 0) run_on_ = std::max(run_on_, std::sqrt((x_ - e.x) * (x_ - e.x) + (y_ - e.y) * (y_ - e.y)));
  } else if (s_ >= track_.length() - 0.12) {
    completed_ = over_ = true;
  }

  // Distance of the bar to the way, away from corners and junctions.
  if (s_ < 0.15) return;
  for (const TrueJunction& j : track_.junctions)
    if (std::fabs(j.s - s_) < 0.18) return;
  double d = 1;
  for (size_t i = at_ > 12 ? at_ - 12 : 0; i + 1 < p.size() && i < at_ + 14; ++i)
    d = std::min(d, segment_distance({p[i], p[i + 1]}, b));
  if (pushed_) return;  // the way back to the line is no tracking error
  sum2_ += d * d;
  ++n_;
  worst_ = std::max(worst_, d);
}

Result World::result() const {
  Result r;
  r.completed = completed_;
  r.stopped = motors_off_ >= 0 && (vl_ * vl_ + vr_ * vr_) < 1e-4;
  r.progress = std::min(1.0, s_ / (track_.length() - 0.12));
  r.time = ms_ * 0.001;
  r.rms_mm = n_ ? 1000 * std::sqrt(sum2_ / static_cast<double>(n_)) : 0;
  r.max_mm = 1000 * worst_;
  r.bad_pwm = bad_pwm_;
  r.hard_reversals = hard_;
  if (cause_ >= 0 && motors_off_ >= 0) r.stop_ms = std::max(0.0, 1000 * (motors_off_ - cause_));
  r.run_on_mm = 1000 * run_on_;
  // Each junction counts once, and only if the robot got there.
  std::vector<bool> used(events_.size(), false);
  for (const TrueJunction& j : track_.junctions) {
    if (j.s > s_ + 0.02) break;
    ++r.junctions;
    for (size_t i = 0; i < events_.size(); ++i) {
      const double dx = events_[i].bar.x - j.at.x, dy = events_[i].bar.y - j.at.y;
      if (used[i] || dx * dx + dy * dy > 0.09 * 0.09) continue;
      used[i] = true;
      ++r.recognised;
      if (events_[i].kind == j.kind) ++r.named;
      break;
    }
  }
  for (size_t i = 0; i < events_.size(); ++i) {
    bool real = used[i];
    for (const TrueJunction& j : track_.junctions) {
      const double dx = events_[i].bar.x - j.at.x, dy = events_[i].bar.y - j.at.y;
      // A junction ahead that was seen, but the run ended before the axle got there.
      if (j.s > s_ + 0.02 && dx * dx + dy * dy <= 0.09 * 0.09) real = true;
    }
    if (!real) ++r.false_junctions;
  }
  r.trace = trace_;
  return r;
}

lf::Config with_route(lf::Config c, const Track& track) {
  c.route_length = static_cast<uint8_t>(std::min<size_t>(lf::kMaxRoute, track.route.size()));
  for (uint8_t i = 0; i < c.route_length; ++i) c.route[i] = track.route[i];
  return c;
}

Result run_new(const Track& track, Trouble trouble, uint64_t seed, const lf::Config& config, bool trace) {
  World w(track, trouble, seed, trace);
  lf::Robot robot;
  robot.begin(with_route(config, track), 0, false);
  int seen = 0, found = 0;
  double longest = 0;
  uint32_t since = 0;
  lf::State before = robot.state();
  while (w.advance()) {
    // The timer interrupt samples even while the main loop is busy.
    if (w.sensor_ok()) robot.sample(w.ms(), w.pattern());
    if (w.loop_blocked()) continue;
    if (!robot.update(w.ms())) continue;
    w.drive(robot.motors().left, robot.motors().right);
    w.set_state(static_cast<uint8_t>(robot.state()));
    const int now = robot.counters().junctions + robot.counters().corners;
    if (now != seen) w.junction_seen(robot.last_junction());
    seen = now;
    const lf::State s = robot.state();
    if (s == lf::State::Recover && before != s) since = w.ms();
    if (before == lf::State::Recover && s != before && s != lf::State::Fault) {
      ++found;
      longest = std::max(longest, static_cast<double>(w.ms() - since));
    }
    before = s;
  }
  Result r = w.result();
  r.searches = robot.counters().searches;
  r.found_again = found;
  r.search_ms = longest;
  r.state = lf::name(robot.state());
  r.fault = lf::name(robot.fault());
  return r;
}

}  // namespace sim
