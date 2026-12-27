// Drives the demo track with the route of the firmware and prints what the chip would see and do:
// the sensor pattern of every millisecond and the motor command of every control step.
//   lfio [seed] [seconds of extra time]
#include <cstdio>
#include <cstdlib>
#include <string>

#include "world.h"

int main(int argc, char** argv) {
  const uint64_t seed = argc > 1 ? std::strtoull(argv[1], nullptr, 10) : 1;
  const sim::Track track = sim::demo_track();
  sim::World world(track, sim::Trouble::None, seed, false);
  lf::Config config;
  const lf::Move route[] = {lf::Move::Straight, lf::Move::Right, lf::Move::Left, lf::Move::Stop};
  config.route_length = 4;
  for (int i = 0; i < 4; ++i) config.route[i] = route[i];
  lf::Robot robot;
  robot.begin(config, 0, false);
  std::string patterns = std::to_string(world.pattern()), motors;
  while (world.advance()) {
    patterns += "," + std::to_string(world.pattern());
    robot.sample(world.ms(), world.pattern());
    if (!robot.update(world.ms())) continue;
    world.drive(robot.motors().left, robot.motors().right);
    motors += (motors.empty() ? "[" : ",[") + std::to_string(robot.motors().left) + "," +
              std::to_string(robot.motors().right) + "]";
  }
  std::printf("{\"state\":\"%s\",\"fault\":\"%s\",\"junctions\":%d,\"patterns\":[%s],\"motors\":[%s]}\n",
              lf::name(robot.state()), lf::name(robot.fault()), robot.counters().junctions, patterns.c_str(),
              motors.c_str());
  return robot.state() == lf::State::Stopped ? 0 : 1;
}
