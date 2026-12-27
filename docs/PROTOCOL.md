# Test protocol, fixed before the held-out run

**What is tested:** the control core in `lib/linecore`, the firmware for the ATmega328P and, for comparison, the unchanged sketch for the left track from 2023.

**What is fixed:** all files listed with their SHA-256 in [configs/freeze.json](../configs/freeze.json), and the 23 limits in [configs/criteria.json](../configs/criteria.json).

**Development data:** seeds 1 to 1000. Settings were chosen on seeds 1 to 40. The limits were set after looking at development results, so they say "stays this good on new tracks" and not "reaches a requirement from outside".

**Held-out data:** 200 new tracks and robots for each of 7 track families and 13 conditions, for both controllers. The first seed is calculated from the hash of the commit that contains this freeze. The hash does not exist before the commit, so nobody can look at the tracks first.

**Rules**
1. The held-out run is made once. Its result stays in `results/heldout.json`, also if limits are missed.
2. No limit is changed afterwards. A later version needs a new freeze and new seeds.
3. A run counts as completed if the robot drives the whole way in order. At most 15 cm may be cut off at a corner, and the axle stays within 10 cm of the way.
4. The held-out tracks come from the same generator as the development tracks. They show that the settings do not only fit known tracks. They do not show how a real robot behaves.
5. Both controllers get the same track, the same robot and the same faults for a seed.

**Fair to the old sketch:** the simulated robot is fitted to it (it turns 90° in the 231 ms that its turn lasts). Its route is fixed in the code, so only the family "course" follows that route, and only that family is used for the comparison limit. In the families crossings, junctions and mixed it takes wrong ways because they are other tracks than its own.
