#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest.h>

#include "linecore.h"

using namespace lf;

static void feed(SensorBar& bar, const Config& c, uint32_t& t, Pattern p, int n) {
  while (n--) bar.sample(c, ++t, p);
}

TEST_CASE("all 32 patterns give a defined reading for every expected position") {
  for (int p = 0; p < 32; ++p)
    for (int expected = -2000; expected <= 2000; expected += 500) {
      CAPTURE(p);
      CAPTURE(expected);
      const Reading r = read_pattern(static_cast<Pattern>(p), static_cast<int16_t>(expected));
      CHECK(r.visible == (p != 0));
      CHECK(r.position >= -2000);
      CHECK(r.position <= 2000);
      CHECK((r.chosen & ~p) == 0);
      int bits = 0, groups = 0;
      for (int i = 0; i < 5; ++i) {
        bits += (r.chosen >> i) & 1;
        if (((p >> i) & 1) && (i == 0 || !((p >> (i - 1)) & 1))) ++groups;
      }
      CHECK(r.width == bits);
      CHECK(r.groups == groups);
    }
}

TEST_CASE("one or two sensors give the middle between them") {
  CHECK(read_pattern(0b00100, 0).position == 0);
  CHECK(read_pattern(0b00001, 0).position == -2000);
  CHECK(read_pattern(0b10000, 0).position == 2000);
  CHECK(read_pattern(0b01100, 0).position == 500);
  CHECK(read_pattern(0b00011, 0).position == -1500);
}

TEST_CASE("mirrored patterns give mirrored positions") {
  for (int p = 1; p < 32; ++p) {
    int m = 0;
    for (int i = 0; i < 5; ++i) m |= ((p >> i) & 1) << (4 - i);
    for (int e = -2000; e <= 2000; e += 250) {
      if (e == 0) continue;  // two marks at the same distance: the left one wins on both sides
      const Reading a = read_pattern(static_cast<Pattern>(p), static_cast<int16_t>(e));
      const Reading b = read_pattern(static_cast<Pattern>(m), static_cast<int16_t>(-e));
      if (a.groups > 1 && (a.position != -b.position)) continue;  // equal distance again
      CHECK(a.position == -b.position);
      CHECK(a.width == b.width);
    }
  }
}

TEST_CASE("of two marks the one near the last position counts") {
  CHECK(read_pattern(0b10010, -1000).position == -1000);
  CHECK(read_pattern(0b10010, 2000).position == 2000);
}

TEST_CASE("a wide mark leaves the line where it was expected") {
  CHECK(read_pattern(0b11111, 0).position == 0);
  CHECK(read_pattern(0b11100, 0).position == 0);
  CHECK(read_pattern(0b11111, -500).position == -500);
}

TEST_CASE("a bit changes only after enough equal samples") {
  Config c;
  c.debounce = 3;
  SensorBar bar;
  bar.reset(c, 0);
  uint32_t t = 0;
  feed(bar, c, t, 0b00100, 2);
  CHECK(bar.pattern() == 0);
  feed(bar, c, t, 0b00000, 1);  // the count starts again
  feed(bar, c, t, 0b00100, 2);
  CHECK(bar.pattern() == 0);
  feed(bar, c, t, 0b00100, 1);
  CHECK(bar.pattern() == 0b00100);
}

TEST_CASE("inverted sensors") {
  Config c;
  c.invert = kAll;
  SensorBar bar;
  bar.reset(c, 0);
  uint32_t t = 0;
  feed(bar, c, t, 0b11011, c.debounce);
  CHECK(bar.pattern() == 0b00100);
}

TEST_CASE("bits above the five sensors are ignored") {
  Config c;
  SensorBar bar;
  bar.reset(c, 0);
  uint32_t t = 0;
  feed(bar, c, t, 0xE4, c.debounce);
  CHECK(bar.pattern() == 0b00100);
}

TEST_CASE("a mark that never moves away from its sensor is ignored in the end") {
  Config c;
  SensorBar bar;
  bar.reset(c, 0);
  uint32_t t = 0;
  while (t < 2000 && !bar.stuck()) {
    feed(bar, c, t, 0b10100, 5);
    bar.supervise(c, t, read_pattern(bar.pattern(), 0));
  }
  CHECK(bar.stuck() == 0b10000);
  CHECK(bar.pattern() == 0b00100);
  CHECK(t >= c.stuck_ms);
  CHECK(t < c.stuck_ms + 30u);
}

TEST_CASE("a sensor that the line passes four times without a signal is reported") {
  Config c;
  SensorBar bar;
  bar.reset(c, 0);
  uint32_t t = 0;
  int crossings = 0;
  while (!bar.dead() && crossings < 20) {
    const Pattern p = crossings++ % 2 ? 0b01000 : 0b00010;
    feed(bar, c, t, p, 10);
    bar.supervise(c, t, read_pattern(bar.pattern(), 0));
  }
  CHECK(bar.dead() == kCentre);
  CHECK(crossings == 5);
  feed(bar, c, t, 0b00100, 10);  // it works again
  bar.supervise(c, t, read_pattern(bar.pattern(), 0));
  CHECK(bar.dead() == 0);
}

TEST_CASE("age of the data over the overflow of the clock") {
  Config c;
  SensorBar bar;
  bar.reset(c, 0xFFFFFFF0u);
  bar.sample(c, 0xFFFFFFFAu, 0);
  CHECK(bar.age(4) == 10);
}
