#include "run.h"

#include "shim.h"

// Constants with "static" would be shared between runs. As plain members every run starts fresh.
#define static
namespace baseline {
struct LeftSketch : Arduino {
  using Arduino::Arduino;
#include "Left_Track_Code.ino"
};
}  // namespace baseline
#undef defaultspeed
#undef slowerturnspeed
#undef sharpturnspeed
#undef sidemidsensoralignment
#undef extremesensoralignment
#undef IR_SENSOR_MID
#undef IR_SENSOR_RIGHT1
#undef IR_SENSOR_RIGHT2
#undef IR_SENSOR_LEFT1
#undef IR_SENSOR_LEFT2
namespace baseline {
struct RightSketch : Arduino {
  using Arduino::Arduino;
#include "Right_Track_Code.ino"
};
}  // namespace baseline
#undef static

namespace baseline {

template <class Sketch>
static sim::Result run_sketch(const sim::Track& track, sim::Trouble trouble, uint64_t seed, bool trace) {
  sim::World world(track, trouble, seed, trace);
  Sketch s(world);
  int crosses = 0, sides = 0;
  try {
    s.setup();
    for (;;) {
      s.loop();
      const int c = s.tripleline, d = s.doublelineright + s.doublelineleft;
      if (c != crosses) world.junction_seen(lf::JunctionKind::Cross);
      if (d != sides)
        world.junction_seen(s.doublelineleft ? lf::JunctionKind::SideLeft : lf::JunctionKind::SideRight);
      crosses = c;
      sides = d;
      s.pass();
    }
  } catch (const RunOver&) {
  }
  sim::Result r = world.result();
  r.state = "-";
  r.fault = "-";
  return r;
}

sim::Result run(bool left, const sim::Track& track, sim::Trouble trouble, uint64_t seed, bool trace) {
  return left ? run_sketch<LeftSketch>(track, trouble, seed, trace)
              : run_sketch<RightSketch>(track, trouble, seed, trace);
}

}  // namespace baseline
