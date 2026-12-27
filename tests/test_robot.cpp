#include <doctest.h>

#include <cstdlib>
#include <initializer_list>
#include <string>

#include "lf_telemetry.h"
#include "num.h"

using namespace lf;

namespace {

// The core with a clock and a sensor bar that a test sets by hand.
struct Bench {
  Config c;
  Robot r;
  uint32_t t;
  explicit Bench(uint32_t start = 0, Config config = Config(), bool crashed = false) : c(config), t(start) {
    r.begin(c, t, crashed);
  }
  void run(int ms, int pattern) {
    while (ms--) {
      r.sample(++t, static_cast<Pattern>(pattern));
      r.update(t);
    }
  }
  void blind(int ms) {  // no sensor samples
    while (ms--) r.update(++t);
  }
  // On the line, with the small movements of a real one
  void drive(int ms) {
    for (; ms > 0; ms -= 100) {
      run(50, 0b00100);
      run(25, 0b00110);
      run(25, 0b01100);
    }
  }
  bool off() const { return r.motors().left == 0 && r.motors().right == 0; }
  void ready() { run(c.arm_ms + 40, 0b00100); }
};

Config routed(std::initializer_list<Move> moves) {
  Config c;
  for (Move m : moves) c.route[c.route_length++] = m;
  return c;
}

}  // namespace

TEST_CASE("start: motors stay off until the line was under the middle long enough") {
  Bench b;
  CHECK(b.r.state() == State::Boot);
  b.run(b.c.arm_ms - 20, 0b00100);
  CHECK(b.r.state() == State::Ready);
  CHECK(b.off());
  b.run(60, 0b00100);
  CHECK(b.r.state() == State::Follow);
  CHECK(!b.off());
}

TEST_CASE("start: no drive with a pattern that is no single line") {
  for (int p = 0; p < 32; ++p) {
    const bool good = p == 0b00100 || p == 0b00010 || p == 0b01000 || p == 0b00110 || p == 0b01100;
    Bench b;
    b.run(3000, p);
    CAPTURE(p);
    CHECK((b.r.state() == State::Ready) == !good);
    if (!good) CHECK(b.off());
  }
}

TEST_CASE("start: button") {
  Config c;
  c.need_start = true;
  Bench b(0, c);
  b.run(3000, 0b00100);
  CHECK(b.r.state() == State::Ready);
  b.r.start();
  b.run(10, 0b00100);
  CHECK(b.r.state() == State::Follow);
}

TEST_CASE("start: nothing moves without sensor data") {
  Bench b;
  b.blind(5000);
  CHECK(b.r.state() == State::Boot);
  CHECK(b.off());
}

TEST_CASE("start: after a watchdog reset the robot stays off") {
  Bench b(0, Config(), true);
  b.run(5000, 0b00100);
  CHECK(b.r.fault() == Fault::WatchdogReset);
  CHECK(b.off());
}

TEST_CASE("settings out of range are refused and the robot stays off") {
  struct Case {
    void (*change)(Config&);
    ConfigError error;
  };
  const Case cases[] = {
      {[](Config& c) { c.period_ms = 0; }, ConfigError::Timing},
      {[](Config& c) { c.deadline_ms = 6; }, ConfigError::Timing},
      {[](Config& c) { c.late_limit = 0; }, ConfigError::Timing},
      {[](Config& c) { c.debounce = 0; }, ConfigError::Sensor},
      {[](Config& c) { c.stale_fault_ms = c.stale_ms; }, ConfigError::Sensor},
      {[](Config& c) { c.max_stuck = 3; }, ConfigError::Sensor},
      {[](Config& c) { c.cruise = 255; }, ConfigError::Speed},
      {[](Config& c) { c.turn_speed = -10; }, ConfigError::Speed},
      {[](Config& c) { c.kp = 0; }, ConfigError::Gain},
      {[](Config& c) { c.max_pwm = 300; }, ConfigError::Motor},
      {[](Config& c) { c.reverse_ms = 0; }, ConfigError::Motor},
      {[](Config& c) { c.turn_max_ms = c.turn_min_ms; }, ConfigError::Recovery},
      {[](Config& c) { c.max_searches = 0; }, ConfigError::Recovery},
      {[](Config& c) { c.route_length = 17; }, ConfigError::Route},
      {[](Config& c) { c.route_length = 1; c.route[0] = static_cast<Move>(9); }, ConfigError::Route},
  };
  CHECK(check(Config()) == ConfigError::None);
  for (const Case& k : cases) {
    Config c;
    k.change(c);
    CHECK(check(c) == k.error);
    Bench b(0, c);
    b.run(2000, 0b00100);
    CHECK(b.r.fault() == Fault::Config);
    CHECK(b.r.config_error() == k.error);
    CHECK(b.off());
  }
}

TEST_CASE("steering goes towards the line") {
  Bench b;
  b.ready();
  b.run(60, 0b01000);  // the line is on the right
  CHECK(b.r.motors().left > b.r.motors().right);
  b.run(60, 0b00010);
  CHECK(b.r.motors().left < b.r.motors().right);
}

TEST_CASE("clock overflow: the same run around it and far from it") {
  // Start so that the counter overflows while the robot drives, turns and searches.
  for (uint32_t before : {600u, 1500u, 2300u, 3000u}) {
    Bench a(1000, routed({Move::Right})), b(0u - before, routed({Move::Right}));
    const auto both = [&](int ms, int p) {
      while (ms--) {
        a.run(1, p);
        b.run(1, p);
        REQUIRE(a.r.state() == b.r.state());
        REQUIRE(a.r.motors().left == b.r.motors().left);
        REQUIRE(a.r.motors().right == b.r.motors().right);
      }
    };
    both(600, 0b00100);
    both(700, 0b00110);
    both(60, 0b11100);
    both(300, 0b00100);
    both(300, 0);
    both(200, 0b10000);
    both(200, 0b00100);
    both(3000, 0);
    CHECK(a.r.fault() == Fault::LineLost);
    CHECK(b.r.fault() == Fault::LineLost);
  }
}

TEST_CASE("junctions are named after all their sides") {
  struct Case {
    int wide, after;
    JunctionKind kind;
  };
  const Case cases[] = {{0b11111, 0b00100, JunctionKind::Cross},      {0b11111, 0, JunctionKind::Tee},
                        {0b00111, 0b00100, JunctionKind::SideLeft},   {0b11100, 0b00100, JunctionKind::SideRight},
                        {0b00111, 0, JunctionKind::CornerLeft},       {0b11100, 0, JunctionKind::CornerRight},
                        {0b01111, 0b00100, JunctionKind::SideLeft},   {0b11110, 0b00100, JunctionKind::SideRight}};
  for (const Case& k : cases) {
    Bench b;
    b.ready();
    b.run(60, k.wide);
    CHECK(b.r.state() == State::Junction);
    b.run(80, k.after);
    CHECK(b.r.last_junction() == k.kind);
    CHECK(b.r.counters().junctions + b.r.counters().corners == 1);
  }
}

TEST_CASE("a crossing reached at an angle is one crossing") {
  Bench b;
  b.ready();
  b.run(30, 0b00111);
  b.run(30, 0b11111);
  b.run(30, 0b11100);
  b.run(80, 0b00100);
  CHECK(b.r.last_junction() == JunctionKind::Cross);
  CHECK(b.r.counters().junctions == 1);
}

TEST_CASE("a short wide mark is no junction") {
  Bench b;
  b.ready();
  b.run(15, 0b11111);
  b.run(200, 0b00100);
  CHECK(b.r.counters().junctions == 0);
  CHECK(b.r.state() == State::Follow);
}

TEST_CASE("route: moves are used in order, a way that is not there is counted") {
  Bench b(0, routed({Move::Straight, Move::Left, Move::Stop}));
  b.ready();
  const auto cross = [&](int wide) {
    b.run(60, wide);
    b.run(60, 0b00100);
  };
  cross(0b11111);
  CHECK(b.r.state() == State::Follow);
  b.drive(400);
  cross(0b11100);  // the route says left, but there is only a way to the right
  CHECK(b.r.counters().route_mismatch == 1);
  CHECK(b.r.state() == State::Follow);
  b.drive(400);
  cross(0b11111);
  CHECK(b.r.state() == State::Stopped);
  CHECK(b.off());
  b.run(1000, 0b00100);
  CHECK(b.off());
}

TEST_CASE("turn: rolls on, turns on the spot, ends on the new line") {
  Bench b(0, routed({Move::Right}));
  b.ready();
  b.run(60, 0b11100);
  b.run(60, 0b00100);
  REQUIRE(b.r.state() == State::Turn);
  b.run(b.c.advance_ms + 60, 0b00100);
  CHECK(b.r.motors().left > 0);
  CHECK(b.r.motors().right < 0);
  b.run(300, 0);
  CHECK(b.r.state() == State::Turn);
  b.run(20, 0b01000);
  CHECK(b.r.state() == State::Follow);
}

TEST_CASE("turn: without a new line it ends in a search and then in a stop") {
  Bench b(0, routed({Move::Left}));
  b.ready();
  b.run(60, 0b00111);
  b.run(60, 0b00100);
  b.run(b.c.advance_ms + b.c.turn_max_ms + 40, 0);
  CHECK(b.r.state() == State::Recover);
  b.run(3 * b.c.search_ms + 40, 0);
  CHECK(b.r.fault() == Fault::LineLost);
  CHECK(b.off());
}

TEST_CASE("short gap: straight on and no search") {
  Bench b;
  b.ready();
  b.drive(200);
  b.run(b.c.gap_ms - 50, 0);
  CHECK(b.r.state() == State::Gap);
  CHECK(!b.off());
  b.run(30, 0b00100);
  CHECK(b.r.state() == State::Follow);
  CHECK(b.r.counters().searches == 0);
}

TEST_CASE("line lost for good: the search has an end") {
  Bench b;
  b.ready();
  b.drive(200);
  const uint32_t from = b.t;
  while (b.r.state() != State::Fault && b.t - from < 10000) b.run(1, 0);
  CHECK(b.r.fault() == Fault::LineLost);
  CHECK(b.off());
  CHECK(b.t - from <= 2u * b.c.gap_ms + 3u * b.c.search_ms + 30u);
}

TEST_CASE("lost in the middle: straight on, back to that place, then the turn on the spot") {
  Bench b;
  b.ready();
  b.drive(200);
  b.run(b.c.gap_ms - 20, 0);
  CHECK(b.r.motors().left > 0);
  CHECK(b.r.motors().right > 0);
  b.run(100, 0);
  CHECK(b.r.state() == State::Recover);
  CHECK(b.r.motors().left < 0);
  CHECK(b.r.motors().right < 0);
  b.run(b.c.gap_ms, 0);
  CHECK(b.r.motors().left * b.r.motors().right < 0);
}

TEST_CASE("line lost over the edge: the search starts on that side") {
  Bench b;
  b.ready();
  b.run(30, 0b01000);
  b.run(30, 0b10000);
  b.run(60, 0);
  CHECK(b.r.state() == State::Recover);
  CHECK(b.r.motors().left > 0);
  CHECK(b.r.motors().right < 0);
}

TEST_CASE("too many searches in a row end in a fault") {
  Bench b;
  b.ready();
  int found = 0;
  while (b.r.state() != State::Fault && found < 10) {
    b.run(b.c.gap_ms + 60, 0);
    if (b.r.state() == State::Recover) {
      ++found;
      b.run(100, 0b00100);
    }
  }
  CHECK(found == b.c.max_searches);
  CHECK(b.r.fault() == Fault::LineLost);
}

TEST_CASE("a second on the line sets the search count back") {
  Bench b;
  b.ready();
  for (int i = 0; i < b.c.max_searches_total; ++i) {
    b.run(b.c.gap_ms + 60, 0);
    CHECK(b.r.state() == State::Recover);
    b.drive(b.c.stable_ms + 200);
    CHECK(b.r.state() == State::Follow);
  }
}

TEST_CASE("old sensor data: pause, go on, and a fault if it lasts") {
  Bench b;
  b.ready();
  b.drive(200);
  b.blind(b.c.stale_ms - 5);
  CHECK(!b.off());
  b.blind(12);
  CHECK(b.off());
  CHECK(b.r.state() == State::Follow);
  b.run(40, 0b00100);
  CHECK(!b.off());
  CHECK(b.r.counters().holds == 1);
  b.blind(b.c.stale_fault_ms + 10);
  CHECK(b.r.fault() == Fault::StaleSensor);
  b.run(3000, 0b00100);
  CHECK(b.off());
}

TEST_CASE("deadline: one very late step or many late ones stop the robot") {
  Bench b;
  b.ready();
  for (int i = 0; i < 45; ++i) b.r.sample(++b.t, 0b00100);
  b.r.update(b.t);
  CHECK(b.r.fault() == Fault::Deadline);
  CHECK(b.off());
  CHECK(!b.r.healthy());

  Bench d;
  d.ready();
  int late = 0;
  while (d.r.state() != State::Fault && late < 50) {
    for (int k = 0; k < 9; ++k) d.r.sample(++d.t, 0b00100);
    d.r.update(d.t);
    ++late;
  }
  CHECK(late == d.c.late_limit);
  CHECK(d.r.fault() == Fault::Deadline);
}

TEST_CASE("single late steps are counted and forgiven") {
  Bench b;
  b.ready();
  for (int i = 0; i < 20; ++i) {
    for (int k = 0; k < 9; ++k) b.r.sample(++b.t, i % 2 ? 0b00100 : 0b00110);
    b.r.update(b.t);
    b.run(20, i % 2 ? 0b00100 : 0b00110);
  }
  CHECK(b.r.counters().late_steps == 20);
  CHECK(b.r.state() == State::Follow);
}

TEST_CASE("a pattern that never changes while driving is no line") {
  Bench b;
  b.ready();
  b.run(b.c.still_ms + b.c.probe_ms + 60, 0b00100);
  CHECK(b.r.fault() == Fault::SensorStuck);
  CHECK(b.off());
}

TEST_CASE("a stuck edge sensor is found although the real line comes by again and again") {
  Bench b;
  b.ready();
  for (int i = 0; i < 6; ++i) {  // circling: 250 ms edge only, then the line passes below the bar
    b.run(250, 0b10000);
    b.run(20, 0b11000);
    b.run(20, 0b10100);
    b.run(20, 0b10010);
  }
  CHECK((b.r.stuck() & kRightEdge) != 0);
}

TEST_CASE("the number of searches since the start is limited") {
  Bench b;
  b.ready();
  int searches = 0;
  while (b.r.state() != State::Fault && searches < 50) {
    b.run(b.c.gap_ms + 60, 0);
    ++searches;
    if (b.r.state() == State::Recover) b.drive(b.c.stable_ms + 200);
  }
  CHECK(searches == b.c.max_searches_total + 1);
  CHECK(b.r.fault() == Fault::LineLost);
}

TEST_CASE("a turn does not end on the old line") {
  Bench b(0, routed({Move::Right}));
  b.ready();
  b.run(60, 0b11100);
  b.run(60, 0b00100);
  b.run(b.c.advance_ms, 0b10000);  // the old line leaves the middle while the robot rolls on
  b.run(100, 0b10000);
  b.run(40, 0b01000);  // and comes back early in the turn
  CHECK(b.r.state() == State::Turn);
}

TEST_CASE("everything dark: fault, for example when the robot is lifted") {
  Bench b;
  b.ready();
  b.run(b.c.dark_ms + 60, 0b11111);
  CHECK(b.r.state() == State::Fault);
  CHECK(b.off());
}

TEST_CASE("one stuck edge sensor: slower, two: stop") {
  Bench b;
  b.ready();
  for (int i = 0; i < 30; ++i) b.run(20, i % 2 ? 0b10100 : 0b10110);
  CHECK(b.r.stuck() == 0b10000);
  CHECK(b.r.degraded());
  CHECK(b.r.state() == State::Follow);
  CHECK(b.r.motors().left + b.r.motors().right <= 2 * b.c.degraded_speed);
  // Now the other edge as well
  for (int i = 0; i < 60 && b.r.state() == State::Follow; ++i) b.run(20, i % 2 ? 0b10101 : 0b11001);
  CHECK(b.off());
  CHECK(b.r.state() == State::Fault);
}

TEST_CASE("a fault stays until the next start and keeps its first cause") {
  Bench b;
  b.ready();
  b.blind(b.c.stale_fault_ms + 20);
  REQUIRE(b.r.fault() == Fault::StaleSensor);
  for (int p = 0; p < 32; ++p) b.run(50, p);
  b.r.start();
  b.r.stop();
  b.run(50, 0b00100);
  CHECK(b.r.fault() == Fault::StaleSensor);
  CHECK(b.r.state() == State::Fault);
  CHECK(b.off());
  b.r.begin(b.c, b.t, false);
  b.ready();
  CHECK(b.r.state() == State::Follow);
}

TEST_CASE("stop() works in every moment") {
  Bench b;
  b.ready();
  b.r.stop();
  CHECK(b.off());
  b.run(1000, 0b00100);
  CHECK(b.r.state() == State::Stopped);
  CHECK(b.off());
}

TEST_CASE("random sensor input: limits hold and the motors are off whenever the robot says so") {
  sim::Random random(11);
  for (int round = 0; round < 60; ++round) {
    Bench b(static_cast<uint32_t>(random.next()));
    b.ready();
    for (int i = 0; i < 4000; ++i) {
      const int p = random.pick(32), hold = 1 + random.pick(60);
      if (random.chance(0.03)) b.blind(hold);
      else b.run(hold, p);
      const Motors m = b.r.motors();
      REQUIRE(std::abs(m.left) <= b.c.max_pwm);
      REQUIRE(std::abs(m.right) <= b.c.max_pwm);
      const State s = b.r.state();
      if (s == State::Fault || s == State::Stopped || s == State::Ready || s == State::Boot) REQUIRE(b.off());
      REQUIRE((s == State::Fault) == (b.r.fault() != Fault::None));
      if (s == State::Fault) break;
    }
  }
}

TEST_CASE("telemetry: fields, checksum, and the longest line fits") {
  Bench b(4294960000u);
  b.ready();
  char line[kLineSize];
  const uint8_t n = telemetry_line(b.r, 4294967295u, line);
  const std::string s(line);
  CHECK(s.size() == n);
  CHECK(s.rfind("$LF,4294967295,2,0,4,0,", 0) == 0);
  int sum = 0;
  for (size_t i = 1; i < s.find('*'); ++i) sum ^= s[i];
  CHECK(std::stoi(s.substr(s.find('*') + 1), nullptr, 16) == sum);
  // Longest possible values: 10 + 1 + 1 + 2 + 5 + 4 + 4 + 5 + 5 + 5 digits, commas, frame
  CHECK(3 + 10 + 1 + 1 + 1 + 2 + 5 + 4 + 4 + 5 + 5 + 5 + 9 + 3 < kLineSize);
}

TEST_CASE("every state and fault has a name") {
  for (int i = 0; i <= 8; ++i) CHECK(std::string(name(static_cast<State>(i))) != "?");
  for (int i = 0; i <= 6; ++i) CHECK(std::string(name(static_cast<Fault>(i))) != "?");
}
