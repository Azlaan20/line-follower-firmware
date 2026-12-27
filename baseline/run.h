#pragma once
#include "world.h"

namespace baseline {
sim::Result run(bool left, const sim::Track& track, sim::Trouble trouble, uint64_t seed, bool trace);
}
