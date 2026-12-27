// Shared types of the control core. No Arduino headers here: the same files run on the robot,
// in the simulator and in the browser.
#pragma once
#include <stdint.h>

namespace lf {

// One bit per infrared sensor, 1 = sees the line. Bit 0 is the far left, bit 4 the far right.
typedef uint8_t Pattern;
constexpr uint8_t kSensors = 5;
constexpr Pattern kAll = 0x1F;
constexpr Pattern kLeftEdge = 0x01;
constexpr Pattern kCentre = 0x04;
constexpr Pattern kRightEdge = 0x10;

// Positions across the sensor bar: 1000 is one sensor distance, right is positive.
constexpr int16_t kPitch = 1000;

enum class State : uint8_t { Boot, Ready, Follow, Junction, Turn, Gap, Recover, Stopped, Fault };

enum class Fault : uint8_t {
  None,
  Config,         // a parameter is out of range
  WatchdogReset,  // the last run ended in a watchdog reset
  StaleSensor,    // no new sensor sample for too long
  LineLost,       // search failed, or too many searches in a row
  SensorStuck,    // more sensors stuck than the robot can do without, or all dark for too long
  Deadline        // the control step came too late, or late too often
};

enum class Move : uint8_t { Straight, Left, Right, Stop };

enum class JunctionKind : uint8_t { None, Cross, Tee, SideLeft, SideRight, CornerLeft, CornerRight };

struct Motors {
  int16_t left;   // -255 to 255
  int16_t right;
};

// Safe over the overflow of the millisecond counter after 49.7 days.
inline uint32_t elapsed(uint32_t now, uint32_t since) { return now - since; }

}  // namespace lf
