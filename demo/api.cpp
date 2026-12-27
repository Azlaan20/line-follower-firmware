// Simulator and control core for the browser. Same source files as the tests and the firmware.
#include <memory>

#include "world.h"

namespace {
sim::Track track;
std::unique_ptr<sim::World> world;
lf::Robot robot;
std::vector<float> ink, dirt;
double out[16];
int seen;
}  // namespace

#define API extern "C" __attribute__((visibility("default")))

API void start(int family, int trouble, int seed) {
  using T = sim::Trouble;
  const T t = static_cast<T>(trouble);
  world.reset();
  track = sim::make_track(static_cast<sim::Family>(family), static_cast<uint64_t>(seed), t == T::Gaps,
                          t == T::LineEnds, t == T::Dirt);
  world.reset(new sim::World(track, t, static_cast<uint64_t>(seed), false));
  robot.begin(sim::with_route(lf::Config(), track), 0, false);
  seen = 0;
  ink.clear();
  dirt.clear();
  for (const sim::Segment& s : track.ink)
    for (double v : {s.a.x, s.a.y, s.b.x, s.b.y}) ink.push_back(static_cast<float>(v));
  for (const sim::Point& p : track.dirt) {
    dirt.push_back(static_cast<float>(p.x));
    dirt.push_back(static_cast<float>(p.y));
  }
}

// Runs for some milliseconds. Returns 0 when the run is over.
API int run(int ms) {
  while (ms-- > 0) {
    if (!world->advance()) return 0;
    if (world->sensor_ok()) robot.sample(world->ms(), world->pattern());
    if (world->loop_blocked() || !robot.update(world->ms())) continue;
    world->drive(robot.motors().left, robot.motors().right);
    const int now = robot.counters().junctions + robot.counters().corners;
    if (now != seen) world->junction_seen(robot.last_junction());
    seen = now;
  }
  return 1;
}

API const double* status() {
  const sim::Result r = world->result();
  const double v[16] = {world->ms() * 0.001,
                        world->x(),
                        world->y(),
                        world->heading(),
                        static_cast<double>(world->pattern()),
                        static_cast<double>(robot.motors().left),
                        static_cast<double>(robot.motors().right),
                        static_cast<double>(robot.state()),
                        static_cast<double>(robot.fault()),
                        r.progress,
                        r.rms_mm,
                        static_cast<double>(r.named),
                        static_cast<double>(r.junctions),
                        static_cast<double>(robot.counters().searches),
                        static_cast<double>(robot.stuck()),
                        r.completed ? 1.0 : 0.0};
  for (int i = 0; i < 16; ++i) out[i] = v[i];
  return out;
}

API const float* ink_data() { return ink.data(); }
API int ink_size() { return static_cast<int>(ink.size()); }
API const float* dirt_data() { return dirt.data(); }
API int dirt_size() { return static_cast<int>(dirt.size()); }
