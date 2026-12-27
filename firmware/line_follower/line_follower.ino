// Line follower on an ATmega328P with 16 MHz (Arduino Uno or Nano). Same pins as the robot from 2023.
//
// Timer 0  PWM on pins 5 and 6 with 7.8 kHz. This changes the time base of millis() and delay(),
//          so neither of them is used here.
// Timer 1  interrupt every millisecond: reads the sensors and counts the time
// Watchdog resets the chip if the main loop hangs for 60 ms. After that the motors stay off.
#include <avr/interrupt.h>
#include <avr/wdt.h>
#include <linecore.h>
#include <lf_telemetry.h>
#include <util/atomic.h>

#if !defined(__AVR_ATmega328P__) || F_CPU != 16000000L
#error "This file is for an ATmega328P with 16 MHz. Other boards need their own timers and pins."
#endif

namespace {

constexpr uint8_t kPwmLeft = 5, kLeftA = 9, kLeftB = 10;
constexpr uint8_t kPwmRight = 6, kRightA = 7, kRightB = 8;
constexpr uint8_t kStepPin = A0;    // high while the control step runs, for a logic analyser
constexpr uint16_t kReportMs = 100;

// Ways at the junctions of the track. Change these for your track.
constexpr lf::Move kRoute[] = {lf::Move::Straight, lf::Move::Right, lf::Move::Left, lf::Move::Stop};

lf::Robot robot;

// Samples from the interrupt, read by the main loop.
constexpr uint8_t kQueue = 64;  // power of two
volatile uint8_t queue[kQueue];
volatile uint8_t head = 0;
volatile uint32_t ticks = 0;
uint8_t tail = 0;
uint32_t sampled = 0;           // number of samples taken out of the queue

// Survives a reset, but not a power cut. Set while the robot may drive.
uint16_t running __attribute__((section(".noinit")));
constexpr uint16_t kRunning = 0xA5C3;

uint8_t read_sensors() {
  // Far left to far right: pins 2, 3, 4, 11, 12
  const uint8_t d = PIND, b = PINB;
  return ((d >> 2) & 0x07) | (b & 0x18);
}

void write_side(uint8_t pwm, uint8_t a, uint8_t b, int16_t v) {
  if (v == 0) analogWrite(pwm, 0);  // power off before the direction changes
  digitalWrite(a, v > 0);
  digitalWrite(b, v < 0);
  if (v != 0) analogWrite(pwm, v < 0 ? -v : v);
}

void write_motors(const lf::Motors& m) {
  write_side(kPwmLeft, kLeftA, kLeftB, m.left);
  write_side(kPwmRight, kRightA, kRightB, m.right);
}

uint32_t now_ms() {
  uint32_t t;
  ATOMIC_BLOCK(ATOMIC_RESTORESTATE) { t = ticks; }
  return t;
}

void report(uint32_t now) {
  static uint32_t last = 0;
  if (lf::elapsed(now, last) < kReportMs) return;
  char line[lf::kLineSize];
  const uint8_t n = lf::telemetry_line(robot, now, line);
  // Only if it fits into the send buffer. The control step never waits for the serial port.
  static_assert(SERIAL_TX_BUFFER_SIZE >= lf::kLineSize, "a line has to fit");
  if (Serial.availableForWrite() < n + 2) return;
  last = now;
  Serial.println(line);
}

}  // namespace

ISR(TIMER1_COMPA_vect) {
  ++ticks;
  queue[head] = read_sensors();
  head = (head + 1) & (kQueue - 1);
}

void setup() {
  const uint8_t cause = MCUSR;
  MCUSR = 0;  // the watchdog cannot be switched off while its reset flag is set
  wdt_disable();
  const uint8_t outputs[] = {kPwmLeft, kLeftA, kLeftB, kPwmRight, kRightA, kRightB, kStepPin};
  const uint8_t inputs[] = {2, 3, 4, 11, 12};
  for (uint8_t p : outputs) {
    digitalWrite(p, LOW);
    pinMode(p, OUTPUT);
  }
  for (uint8_t p : inputs) pinMode(p, INPUT);
  Serial.begin(115200);

  // Some boot loaders clear the reset cause, so the mark in the RAM counts as well.
  const bool crashed = running == kRunning || (cause & _BV(WDRF));
  running = 0;

  lf::Config config;
  config.invert = lf::kAll;  // the sensor boards give LOW on the line
  config.route_length = sizeof(kRoute) / sizeof(kRoute[0]);
  for (uint8_t i = 0; i < config.route_length; ++i) config.route[i] = kRoute[i];
  robot.begin(config, 0, crashed);

  noInterrupts();
  TCCR0B = (TCCR0B & 0xF8) | 0x02;  // PWM 7.8 kHz
  TIMSK0 = 0;                       // no millis() interrupt
  TCCR1A = 0;
  TCCR1B = _BV(WGM12) | _BV(CS11);  // clock / 8, start again at OCR1A
  OCR1A = 1999;                     // 1 ms
  TCNT1 = 0;
  TIMSK1 = _BV(OCIE1A);
  interrupts();
  wdt_enable(WDTO_60MS);
}

void loop() {
#ifdef LF_TEST_HANG
  if (now_ms() > 3000) for (;;) {}  // for the watchdog test in the emulator
#endif
  // Read the clock first and take exactly the samples up to that moment. A tick that comes in between
  // is for the next round.
  const uint32_t now = now_ms();
  if (lf::elapsed(now, sampled) >= kQueue) {  // held up so long that the queue ran over
    sampled = now;
    tail = head;
  }
  while (sampled != now && tail != head) {
    robot.sample(++sampled, queue[tail]);
    tail = (tail + 1) & (kQueue - 1);
  }

  PORTC |= _BV(0);
  const bool stepped = robot.update(now);
  if (stepped) write_motors(robot.motors());
  PORTC &= ~_BV(0);

  if (stepped) {
    const lf::State s = robot.state();
    running = s == lf::State::Fault || s == lf::State::Stopped || s == lf::State::Boot ? 0 : kRunning;
    report(now);
  }
  if (robot.healthy()) wdt_reset();
}
