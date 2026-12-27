#include "lf_telemetry.h"

namespace lf {
namespace {

struct Writer {
  char* out;
  uint8_t n;
  void put(char c) {
    if (n < kLineSize - 1) out[n++] = c;
  }
  void number(int32_t v) {
    put(',');
    uint32_t u = static_cast<uint32_t>(v);
    if (v < 0) {
      put('-');
      u = 0u - u;
    }
    unsigned_number(u);
  }
  void unsigned_number(uint32_t u) {
    char digits[10];
    uint8_t k = 0;
    do {
      digits[k++] = static_cast<char>('0' + u % 10);
      u /= 10;
    } while (u);
    while (k) put(digits[--k]);
  }
};

char hex(uint8_t v) { return static_cast<char>(v < 10 ? '0' + v : 'A' + v - 10); }

}  // namespace

uint8_t telemetry_line(const Robot& robot, uint32_t now, char (&out)[kLineSize]) {
  Writer w = {out, 0};
  w.put('$');
  w.put('L');
  w.put('F');
  w.put(',');
  w.unsigned_number(now);
  w.number(static_cast<uint8_t>(robot.state()));
  w.number(static_cast<uint8_t>(robot.fault()));
  w.number(robot.pattern());
  w.number(robot.position());
  w.number(robot.motors().left);
  w.number(robot.motors().right);
  w.number(robot.counters().junctions);
  w.number(robot.counters().searches);
  w.number(robot.counters().late_steps);
  uint8_t sum = 0;
  for (uint8_t i = 1; i < w.n; ++i) sum ^= static_cast<uint8_t>(out[i]);
  w.put('*');
  w.put(hex(sum >> 4));
  w.put(hex(sum & 0x0F));
  out[w.n] = 0;
  return w.n;
}

}  // namespace lf
