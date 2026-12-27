#include <doctest.h>

#include <cstdlib>
#include <initializer_list>

#include "lf_motors.h"
#include "num.h"

using namespace lf;

TEST_CASE("commands are cut at the largest PWM") {
  Config c;
  MotorStage m;
  m.reset();
  for (int i = 0; i < 50; ++i) m.drive(c, 32767, -32768);
  CHECK(m.output().left == c.max_pwm);
  CHECK(m.output().right == -c.max_pwm);
}

TEST_CASE("the speed changes by the slew rate at most") {
  Config c;
  MotorStage m;
  m.reset();
  int last = m.drive(c, 200, 200).left;
  CHECK(last <= c.min_pwm + c.slew);
  for (int i = 0; i < 20; ++i) {
    const int now = m.drive(c, 200, 200).left;
    CHECK(now - last <= c.slew);
    last = now;
  }
  CHECK(last == 200);
}

TEST_CASE("a change of direction pauses at zero") {
  Config c;
  for (int ms : {5, 10, 23}) {
    c.reverse_ms = static_cast<uint8_t>(ms);
    MotorStage m;
    m.reset();
    for (int i = 0; i < 20; ++i) m.drive(c, 200, 200);
    int zeros = 0;
    while (m.drive(c, -200, 200).left == 0) ++zeros;
    CHECK(zeros * c.period_ms >= ms);
    CHECK(zeros * c.period_ms < ms + c.period_ms);
    CHECK(m.output().left < 0);
    CHECK(m.output().right == 200);
  }
}

TEST_CASE("values in the dead zone become zero or the smallest useful speed") {
  Config c;
  MotorStage m;
  m.reset();
  CHECK(m.drive(c, 10, -10).left == 0);
  CHECK(m.output().right == 0);
  CHECK(m.drive(c, static_cast<int16_t>(c.min_pwm - 5), 0).left == c.min_pwm);
}

TEST_CASE("a stop is immediate") {
  Config c;
  MotorStage m;
  m.reset();
  for (int i = 0; i < 20; ++i) m.drive(c, 230, 230);
  m.stop();
  CHECK(m.output().left == 0);
  CHECK(m.output().right == 0);
}

TEST_CASE("random commands never break a limit") {
  Config c;
  MotorStage m;
  m.reset();
  sim::Random r(7);
  int last = 0, zeros = 100;
  for (int i = 0; i < 200000; ++i) {
    const int16_t l = static_cast<int16_t>(r.next()), v = static_cast<int16_t>(r.next());
    const Motors o = m.drive(c, l, v);
    REQUIRE(std::abs(o.left) <= c.max_pwm);
    REQUIRE(std::abs(o.right) <= c.max_pwm);
    if (o.left == 0) {
      ++zeros;
    } else {
      if (last != 0 && (last > 0) != (o.left > 0)) REQUIRE(zeros * c.period_ms >= c.reverse_ms);
      last = o.left;
      zeros = 0;
    }
  }
}
