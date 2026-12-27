// The core on the simulated robot. Seeds here belong to the development set.
#include <doctest.h>

#include "world.h"

using namespace sim;

static Result go(Family f, Trouble t, uint64_t seed) {
  const Track track = make_track(f, seed, t == Trouble::Gaps, t == Trouble::LineEnds, t == Trouble::Dirt);
  return run_new(track, t, seed, lf::Config(), false);
}

TEST_CASE("every track family is driven to the end") {
  for (int f = 0; f < kFamilies; ++f)
    for (uint64_t seed = 1; seed <= 5; ++seed) {
      const Result r = go(static_cast<Family>(f), Trouble::None, seed);
      CAPTURE(f);
      CAPTURE(seed);
      CHECK(r.completed);
      CHECK(r.named == r.junctions);
      CHECK(r.false_junctions == 0);
      CHECK(r.bad_pwm == 0);
      CHECK(r.hard_reversals == 0);
    }
}

TEST_CASE("gaps, dirt, missing samples and a busy main loop") {
  for (Trouble t : {Trouble::Gaps, Trouble::Dirt, Trouble::Dropouts, Trouble::Jitter})
    for (uint64_t seed = 1; seed <= 5; ++seed) {
      CAPTURE(name(t));
      CAPTURE(seed);
      CHECK(go(Family::Mixed, t, seed).completed);
    }
}

TEST_CASE("end of the line, dead sensors and a hanging loop end in a stop") {
  const char* faults[] = {"line_lost", "stale_sensor", "deadline"};
  const Trouble troubles[] = {Trouble::LineEnds, Trouble::SensorDead, Trouble::Hang};
  for (int i = 0; i < 3; ++i)
    for (uint64_t seed = 1; seed <= 5; ++seed) {
      const Result r = go(Family::Mixed, troubles[i], seed);
      CHECK(r.stopped);
      CHECK(r.fault == faults[i]);
      CHECK(r.stop_ms >= 0);
    }
}

TEST_CASE("one broken sensor: the robot finishes or stops, it never drives on blindly") {
  for (Trouble t : {Trouble::StuckOn, Trouble::StuckOff})
    for (uint64_t seed = 1; seed <= 25; ++seed) {
      const Result r = go(Family::Mixed, t, seed);
      CAPTURE(seed);
      CHECK((r.completed || r.stopped));
    }
}

TEST_CASE("the same seed gives the same run") {
  const Result a = go(Family::Mixed, Trouble::Noise, 3), b = go(Family::Mixed, Trouble::Noise, 3);
  CHECK(a.time == b.time);
  CHECK(a.rms_mm == b.rms_mm);
  // Known values: a change here means that the simulator or the core behaves differently.
  const Result c = go(Family::Curves, Trouble::None, 1);
  CHECK(c.completed);
  CHECK(c.time == doctest::Approx(27.68).epsilon(1e-9));
  CHECK(c.rms_mm == doctest::Approx(4.6149448462175942).epsilon(1e-9));
}

TEST_CASE("own sine against known values") {
  CHECK(sine(0) == 0);
  CHECK(sine(kPi / 6) == doctest::Approx(0.5).epsilon(1e-14));
  CHECK(cosine(kPi / 3) == doctest::Approx(0.5).epsilon(1e-14));
  CHECK(sine(-kPi / 2) == doctest::Approx(-1).epsilon(1e-14));
  for (double a = -10; a < 10; a += 0.01) CHECK(std::fabs(sine(a) - std::sin(a)) < 1e-12);
}
