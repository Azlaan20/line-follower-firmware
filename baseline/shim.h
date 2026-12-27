// Runs the two Arduino sketches from 2023 without a change to them.
//
// The sketches are the work of a team of three and have no licence, so they are not in this
// repository. tools/fetch_baseline.py loads them from the original repository at a fixed commit.
// The struct below gives them the few Arduino functions they use.
#pragma once
#include <stdlib.h>

#include "world.h"

#define HIGH 1
#define LOW 0
#define INPUT 0
#define OUTPUT 1
#define B11111000 0xF8
#define B00000010 0x02

namespace baseline {

struct RunOver {};

struct Arduino {
  explicit Arduino(sim::World& w) : world(w) {}
  sim::World& world;
  int pin[20] = {};
  int pwm[20] = {};
  double debt_us = 0;
  // Timer 0 of the ATmega328P makes the PWM on pins 5 and 6 and also the time base of delay().
  // The core sets it to a 64th of the clock. The sketches set it to an 8th, for a PWM of 7.8 kHz.
  unsigned char TCCR0B = 0x03;

  struct {
    void begin(long) {}
    template <class T> void print(T) {}
    template <class T> void println(T) {}
  } Serial;

  void pinMode(int, int) {}
  int digitalRead(int p) const {
    // Sensor pins from far left to far right. The sensors give LOW on the line.
    static const int pins[5] = {2, 3, 4, 11, 12};
    for (int i = 0; i < 5; ++i)
      if (pins[i] == p) return (world.pattern() >> i) & 1 ? LOW : HIGH;
    return HIGH;
  }
  void digitalWrite(int p, int v) { pin[p] = v; }
  void analogWrite(int p, int v) {
    pwm[p] = v;
    push();
  }
  // Direction pins and PWM are written one after the other within microseconds. Only the state
  // after both PWM writes counts, so this is called at the end of every loop and delay.
  void push() {}
  int speed(int enable, int a, int b) const {
    return pin[a] == pin[b] ? 0 : (pin[a] ? pwm[enable] : -pwm[enable]);
  }
  void flush() { world.drive(speed(5, 9, 10), speed(6, 7, 8)); }
  double delay_scale() const { return (TCCR0B & 7) == 2 ? 1.0 / 8 : 1.0; }
  void delay(long ms) {
    flush();
    debt_us += static_cast<double>(ms) * 1000 * delay_scale();
    while (debt_us >= 1000) {
      debt_us -= 1000;
      if (!world.advance()) throw RunOver();
    }
  }
  void pass() {  // time of one loop
    flush();
    do {
      if (!world.advance()) throw RunOver();
    } while (world.loop_blocked());
  }
};

}  // namespace baseline
