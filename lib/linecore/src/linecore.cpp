#include "linecore.h"

namespace lf {

void Robot::begin(const Config& c, uint32_t now, bool watchdog_reset) {
  config_ = c;
  config_error_ = check(c);
  bar_.reset(c, now);
  stage_.reset();
  counters_ = Counters();
  still_ = 0;
  still_since_ = last_step_ = entered_ = mark_ = follow_since_ = armed_since_ = lock_until_ = now;
  slow_position_ = 0;
  position_ = 0;
  state_ = State::Boot;
  fault_ = Fault::None;
  last_kind_ = JunctionKind::None;
  wide_steps_ = late_run_ = searches_ = route_index_ = 0;
  saw_left_ = saw_right_ = false;
  turn_right_ = turning_ = line_left_ = search_right_ = search_back_ = false;
  armed_ = start_ = locked_ = holding_ = false;
  if (config_error_ != ConfigError::None)
    fail(Fault::Config, now);
  else if (watchdog_reset)
    fail(Fault::WatchdogReset, now);
}

void Robot::sample(uint32_t now, Pattern raw) { bar_.sample(config_, now, raw); }

void Robot::enter(State s, uint32_t now) {
  state_ = s;
  entered_ = now;
  still_since_ = now;
}

void Robot::fail(Fault f, uint32_t now) {
  if (fault_ == Fault::None) fault_ = f;  // the first cause stays
  stage_.stop();
  enter(State::Fault, now);
}

void Robot::stop() {
  stage_.stop();
  if (state_ != State::Fault) state_ = State::Stopped;
}

bool Robot::timing_ok(uint32_t now) {
  const uint32_t dt = elapsed(now, last_step_);
  last_step_ = now;
  if (dt > config_.deadline_ms) return false;
  if (dt >= static_cast<uint32_t>(config_.period_ms) + config_.late_ms) {
    ++counters_.late_steps;
    return ++late_run_ < config_.late_limit;
  }
  late_run_ = 0;
  return true;
}

int16_t Robot::limited(int16_t speed) const {
  return degraded() && speed > config_.degraded_speed ? config_.degraded_speed : speed;
}

void Robot::steer(int16_t speed, int16_t position) {
  const int32_t p = static_cast<int32_t>(position) * 256;
  const int32_t change = (p - slow_position_) / 256;
  slow_position_ += (p - slow_position_) / 256 * config_.d_filter;
  const int32_t turn = (static_cast<int32_t>(config_.kp) * position + config_.kd * change) / 1024;
  const int16_t t = clamp16(turn, -255, 255);
  stage_.drive(config_, static_cast<int16_t>(speed + t), static_cast<int16_t>(speed - t));
}

void Robot::spin(int16_t speed, bool right) {
  const int16_t v = limited(speed);
  const int16_t back = static_cast<int16_t>(-v);
  if (right)
    stage_.drive(config_, v, back);
  else
    stage_.drive(config_, back, v);
}

Reading Robot::read() const {
  Reading r = read_pattern(bar_.pattern(), position_);
  if (r.visible || !bar_.dead()) return r;
  // Dark everywhere, and the line was last seen next to a dead sensor: it is probably under that one.
  for (uint8_t i = 1; i < kSensors - 1; ++i) {
    const int16_t at = static_cast<int16_t>((static_cast<int16_t>(i) - 2) * kPitch);
    if ((bar_.dead() >> i & 1) && position_ - at <= kPitch && at - position_ <= kPitch)
      return {true, at, 1, 1, static_cast<Pattern>(1u << i)};
  }
  return r;
}

bool Robot::update(uint32_t now) {
  if (state_ != State::Fault && elapsed(now, last_step_) < config_.period_ms) return false;
  if (state_ == State::Fault || state_ == State::Stopped) {
    last_step_ = now;
    stage_.stop();
    return true;
  }
  const bool driving = state_ != State::Boot && state_ != State::Ready;
  if (!timing_ok(now) && driving) {
    fail(Fault::Deadline, now);
    return true;
  }

  // Old sensor data: motors off at once, go on if the data comes back soon.
  if (driving && bar_.age(now) > config_.stale_ms) {
    if (!holding_) ++counters_.holds;
    holding_ = true;
    stage_.stop();
    if (bar_.age(now) > config_.stale_fault_ms) fail(Fault::StaleSensor, now);
    return true;
  }
  holding_ = false;

  const Reading r = read();
  if (driving) {
    if (state_ == State::Follow || state_ == State::Gap || state_ == State::Junction)
      bar_.supervise(config_, now, r);
    if (bar_.stuck_count() > config_.max_stuck) {
      fail(Fault::SensorStuck, now);
      return true;
    }
  }

  switch (state_) {
    case State::Boot:
      if (bar_.has_data()) enter(State::Ready, now);
      break;
    case State::Ready: {
      // Start only with exactly one narrow mark near the middle, and only if it stays there.
      const bool good = bar_.age(now) <= config_.stale_ms && r.visible && r.groups == 1 &&
                        r.width <= 2 && r.position >= -kPitch && r.position <= kPitch;
      if (!good) {
        armed_ = false;
      } else if (!armed_) {
        armed_ = true;
        armed_since_ = now;
      } else if (elapsed(now, armed_since_) >= config_.arm_ms && (start_ || !config_.need_start)) {
        position_ = r.position;
        slow_position_ = static_cast<int32_t>(position_) * 256;
        follow_since_ = now;
        enter(State::Follow, now);
      }
      break;
    }
    case State::Follow:
      follow(now, r);
      break;
    case State::Junction:
      junction(now, r);
      break;
    case State::Turn:
      turn(now);
      break;
    case State::Gap:
      gap(now, r);
      break;
    case State::Recover:
      search(now, r);
      break;
    case State::Stopped:
    case State::Fault:
      break;
  }
  return true;
}

void Robot::follow(uint32_t now, const Reading& r) {
  if (locked_ && elapsed(now, lock_until_) >= config_.rearm_ms) locked_ = false;
  if (searches_ && elapsed(now, follow_since_) >= config_.stable_ms) searches_ = 0;

  if (!r.visible) {
    // Lost over the edge: the line left to that side, so look there. Lost in the middle: a gap.
    if (position_ >= 2 * kPitch - kPitch / 2)
      begin_search(now, true);
    else if (position_ <= -(2 * kPitch - kPitch / 2))
      begin_search(now, false);
    else {
      enter(State::Gap, now);
      steer(limited(config_.junction_speed), 0);
    }
    return;
  }
  if (!locked_) {
    saw_left_ = saw_right_ = false;
    wide_steps_ = 0;
    if (branch(now, r)) {
      enter(State::Junction, now);
      junction(now, r);
      return;
    }
  }
  position_ = r.position;
  if (!moving_line(now, r)) return;
  const int16_t away = position_ < 0 ? static_cast<int16_t>(-position_) : position_;
  const int16_t less =
      static_cast<int16_t>(static_cast<int32_t>(config_.slow_down) * away / (2 * kPitch));
  int16_t aim = position_;
  if (elapsed(now, still_since_) >= config_.still_ms)
    aim = static_cast<int16_t>(aim + (slow_position_ < 0 ? -config_.probe : config_.probe));
  steer(limited(static_cast<int16_t>(config_.cruise - less)), aim);
}

// A robot that moves sees changes. A sensor that is stuck on looks like a perfect line instead, and the
// robot would follow it anywhere.
bool Robot::moving_line(uint32_t now, const Reading& r) {
  if (bar_.pattern() != still_) {
    still_ = bar_.pattern();
    still_since_ = now;
    return true;
  }
  const uint32_t t = elapsed(now, still_since_);
  if ((r.position >= kPitch || r.position <= -kPitch) && t >= config_.off_centre_ms) {
    bar_.ignore(r.chosen);
    begin_search(now, position_ < 0);  // the line is on the other side
    return false;
  }
  if (t >= static_cast<uint32_t>(config_.still_ms) + config_.probe_ms) {
    fail(Fault::SensorStuck, now);
    return false;
  }
  return true;
}

bool Robot::branch(uint32_t now, const Reading& r) {
  if (r.width < 3) return false;
  // Only an edge that has just come on belongs to a branch. One that was on before is stuck or dirt.
  const bool left = (r.chosen & kLeftEdge) && (saw_left_ || bar_.fresh(config_, now, 0));
  const bool right = (r.chosen & kRightEdge) && (saw_right_ || bar_.fresh(config_, now, kSensors - 1));
  if (left) saw_left_ = true;
  if (right) saw_right_ = true;
  return left || right;
}

void Robot::junction(uint32_t now, const Reading& r) {
  if (branch(now, r)) {
    mark_ = now;
    if (wide_steps_ < 255) ++wide_steps_;
  }
  if (in_state(now) >= config_.dark_ms) {
    fail(Fault::SensorStuck, now);
    return;
  }
  steer(limited(config_.junction_speed), 0);
  if (elapsed(now, mark_) < config_.settle_ms) return;
  if (static_cast<uint16_t>(wide_steps_) * config_.period_ms < config_.wide_min_ms) {
    if (r.visible) position_ = r.position;
    enter(State::Follow, now);
    return;
  }
  choose(now, r.visible);
}

void Robot::choose(uint32_t now, bool straight) {
  const bool l = saw_left_, r = saw_right_;
  if (!straight && l != r) {
    last_kind_ = l ? JunctionKind::CornerLeft : JunctionKind::CornerRight;
    ++counters_.corners;
  } else {
    last_kind_ = l && r ? (straight ? JunctionKind::Cross : JunctionKind::Tee)
                        : (l ? JunctionKind::SideLeft : JunctionKind::SideRight);
    ++counters_.junctions;
  }

  Move move = straight ? Move::Straight : (r ? Move::Right : Move::Left);
  if (straight || l == r) {
    if (route_index_ < config_.route_length) {
      const Move wish = config_.route[route_index_++];
      const bool possible = wish == Move::Stop || (wish == Move::Straight && straight) ||
                            (wish == Move::Left && l) || (wish == Move::Right && r);
      if (possible)
        move = wish;
      else
        ++counters_.route_mismatch;
    }
  }

  locked_ = true;
  lock_until_ = now;
  position_ = 0;
  if (move == Move::Stop) {
    stage_.stop();
    enter(State::Stopped, now);
  } else if (move == Move::Straight) {
    follow_since_ = now;
    enter(State::Follow, now);
  } else {
    turn_right_ = move == Move::Right;
    turning_ = false;
    line_left_ = false;
    enter(State::Turn, now);
  }
}

void Robot::turn(uint32_t now) {
  if (!turning_) {
    if (in_state(now) < config_.advance_ms) {
      steer(limited(config_.junction_speed), 0);
      return;
    }
    turning_ = true;
    mark_ = now;
  }
  const uint32_t t = elapsed(now, mark_);
  if (t > config_.turn_max_ms) {
    begin_search(now, turn_right_);
    return;
  }
  // The old line has to leave the middle first, then the new one comes in from the inner side.
  const Pattern p = bar_.pattern();
  const Pattern inner = static_cast<Pattern>(kCentre | (turn_right_ ? 0x08 : 0x02));
  if (!(p & inner)) line_left_ = true;
  if (t >= config_.turn_min_ms && line_left_ && (p & inner)) {
    position_ = read_pattern(p, 0).position;
    slow_position_ = static_cast<int32_t>(position_) * 256;
    locked_ = true;
    lock_until_ = now;
    follow_since_ = now;
    enter(State::Follow, now);
    return;
  }
  spin(config_.turn_speed, turn_right_);
}

void Robot::gap(uint32_t now, const Reading& r) {
  if (r.visible) {
    position_ = r.position;
    enter(State::Follow, now);
    follow(now, r);
    return;
  }
  if (in_state(now) >= config_.gap_ms) {
    begin_search(now, position_ >= 0, true);
    return;
  }
  steer(limited(config_.junction_speed), 0);
}

void Robot::begin_search(uint32_t now, bool right, bool back) {
  ++counters_.searches;
  if (++searches_ > config_.max_searches || counters_.searches > config_.max_searches_total) {
    fail(Fault::LineLost, now);
    return;
  }
  search_right_ = right;
  search_back_ = back;
  enter(State::Recover, now);
  if (!back) spin(config_.search_speed, right);
}

void Robot::search(uint32_t now, const Reading& r) {
  if (r.visible && (r.chosen & 0x0E)) {
    position_ = r.position;
    slow_position_ = static_cast<int32_t>(position_) * 256;
    follow_since_ = now;
    enter(State::Follow, now);
    follow(now, r);
    return;
  }
  uint32_t t = in_state(now);
  if (search_back_) {
    // First back to where the line was lost. From there a turn on the spot reaches it.
    if (t < config_.gap_ms) {
      const int16_t v = static_cast<int16_t>(-limited(config_.junction_speed));
      stage_.drive(config_, v, v);
      return;
    }
    t -= config_.gap_ms;
  }
  const uint32_t first = config_.search_ms;
  if (t >= 3 * first) {
    fail(Fault::LineLost, now);
    return;
  }
  spin(config_.search_speed, t < first ? search_right_ : !search_right_);
}

const char* name(State s) {
  switch (s) {
    case State::Boot: return "boot";
    case State::Ready: return "ready";
    case State::Follow: return "follow";
    case State::Junction: return "junction";
    case State::Turn: return "turn";
    case State::Gap: return "gap";
    case State::Recover: return "recover";
    case State::Stopped: return "stopped";
    case State::Fault: return "fault";
  }
  return "?";
}

const char* name(Fault f) {
  switch (f) {
    case Fault::None: return "none";
    case Fault::Config: return "config";
    case Fault::WatchdogReset: return "watchdog_reset";
    case Fault::StaleSensor: return "stale_sensor";
    case Fault::LineLost: return "line_lost";
    case Fault::SensorStuck: return "sensor_stuck";
    case Fault::Deadline: return "deadline";
  }
  return "?";
}

}  // namespace lf
