#pragma once
#include "linecore.h"

namespace lf {

constexpr uint8_t kLineSize = 64;

// One text line with a checksum, like NMEA:
// $LF,<ms>,<state>,<fault>,<pattern>,<position>,<left>,<right>,<junctions>,<searches>,<late>*<XOR>
// Returns the length without the closing zero. Never writes past kLineSize.
uint8_t telemetry_line(const Robot& robot, uint32_t now, char (&out)[kLineSize]);

}  // namespace lf
