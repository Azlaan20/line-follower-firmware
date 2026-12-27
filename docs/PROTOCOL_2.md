# Second test protocol, for version 1.1

The [first held-out run](PROTOCOL.md) missed one of 23 limits: in 3 of 2,800 runs with a broken sensor the robot neither finished nor stopped. That result stays in [results/heldout_1.json](../results/heldout_1.json).

**Causes, found by replaying the three runs and one failed run without a fault**

| What happened | Change in version 1.1 |
|---|---|
| Edge sensor stuck on: the robot drove in circles and saw the real line in every round, so the pattern was never still | An edge sensor that is on for 0.4 s without a break is ignored |
| Dead sensor: the robot lost and found the line again and again, 15 times | At most 8 searches since the start, besides the 3 in a row |
| Tee reached at an angle: the turn ended after 26° on the old line | A turn lasts at least 0.26 s, about 40° |

**What stays:** all 23 limits, the simulator, the comparison, the number of runs and the rules of the first protocol.

**What is new:** the control core, a new freeze in [configs/freeze.json](../configs/freeze.json) and new seeds, again from the hash of the freeze commit. The seeds of the first held-out run were used to find the causes and count as development data from now on.

**One change after the run.** Two places in the simulator drew two random numbers inside one expression, and C++ leaves their order open. GCC and Clang built different tracks from the same seed, which showed when the browser demo was compared. The order that GCC had used is now written out. The complete second run was repeated with the changed files and gives the same file, byte by byte. `configs/freeze.json` holds the new checksums of `sim/track.cpp` and `sim/world.cpp`.
