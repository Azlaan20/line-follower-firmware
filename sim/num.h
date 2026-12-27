// Small maths with the same bits on every computer. The C library versions of sin and cos differ in
// the last digit between systems, which is enough to change a simulated run.
#pragma once
#include <cstdint>
#include <cmath>

namespace sim {

constexpr double kPi = 3.14159265358979323846;

inline double wrap(double a) {
  while (a > kPi) a -= 2 * kPi;
  while (a < -kPi) a += 2 * kPi;
  return a;
}

inline double sine(double a) {
  a = wrap(a);
  if (a > kPi / 2) a = kPi - a;
  if (a < -kPi / 2) a = -kPi - a;
  const double x = a * a;
  double term = a, sum = a;
  for (int k = 1; k < 10; ++k) {
    term *= -x / ((2 * k) * (2 * k + 1));
    sum += term;
  }
  return sum;
}

inline double cosine(double a) { return sine(a + kPi / 2); }

// SplitMix64: short, public domain, equal everywhere.
class Random {
 public:
  explicit Random(uint64_t seed) : s_(seed) {}
  uint64_t next() {
    uint64_t z = (s_ += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
  }
  double unit() { return static_cast<double>(next() >> 11) / 9007199254740992.0; }
  double range(double lo, double hi) { return lo + (hi - lo) * unit(); }
  int pick(int n) { return static_cast<int>(next() % static_cast<uint64_t>(n)); }
  bool chance(double p) { return unit() < p; }
  double normal() {  // sum of twelve, no logarithm needed
    double s = -6;
    for (int i = 0; i < 12; ++i) s += unit();
    return s;
  }

 private:
  uint64_t s_;
};

}  // namespace sim
