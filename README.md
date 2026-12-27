# Line follower firmware

[![CI](https://github.com/Azlaan20/line-follower-firmware/actions/workflows/ci.yml/badge.svg)](https://github.com/Azlaan20/line-follower-firmware/actions/workflows/ci.yml)

Firmware in C++ for a small robot that follows a line with five infrared sensors, runs on an ATmega328P (Arduino Uno or Nano) and stops by itself when something breaks. It is a new version of the program of a [course robot from 2023](https://github.com/Azlaan20/Arduino_Self_Driving_Car).

> **Tested in simulation and on an emulated chip. It has not yet driven a real robot.**

**[Try it in the browser](https://azlaan20.github.io/line-follower-firmware/)**: break a sensor, push the robot or cut the line · [Results](docs/RESULTS.md) · [Design](docs/DESIGN.md)

<p align="center"><img src="docs/figures/paths.png" width="820" alt="Two simulated tracks from above. Left: the new firmware completes the track, the sketch from 2023 drives straight on at the third crossing. Right: with a stuck sensor both leave the line, the new firmware stops, the old sketch drives on."></p>

## At a glance

| | |
|---|---|
| **Goal** | A robot program that follows the line reliably and stops safely if it cannot |
| **My role** | Solo project, developed with AI-assisted programming tools. The robot from 2023 was built in a team of three |
| **Result** | 100 % of 1,400 new simulated tracks completed without a fault. With a broken sensor the robot finished or stopped in all 2,800 runs |
| **What I learned** | Separate control code from hardware, so that it can be tested without the robot |
| **Technology stack** | C++11, Arduino, AVR timers and watchdog, CMake, avr8js, WebAssembly, Python, GitHub Actions |

## Results

Code, simulator and [23 limits](configs/criteria.json) were fixed and published before the test tracks existed. Each version was scored once.

- **Version 1.0: 22 of 23 limits met.** In 3 of 2,800 runs with a broken sensor the robot neither finished nor stopped. [Result](results/heldout_1.json)
- **Version 1.1: 23 of 23 met**, on new tracks, after the causes were fixed. [Result](results/heldout_2.json), [protocol](docs/PROTOCOL_2.md)

<p align="center"><img src="docs/figures/completion.png" width="720" alt="Share of completed tracks for the new firmware and the sketch from 2023 under ten conditions"></p>

| On the emulated ATmega328P | |
|---|---|
| Longest control step | 0.28 ms of the 5 ms available |
| Flash, static RAM, deepest stack | 10.2 KiB (32 %), 488 bytes, 155 bytes |
| Motor commands equal to the simulation on the PC | all 11,525 compared steps |
| Main loop hangs: motors off after the watchdog reset | 0.26 ms |

**What does not work well:** with a sensor stuck on, the robot completes only 39 % of the tracks, with a dead one 62 %. In all other cases it stops.

## How it works

```mermaid
flowchart LR
  S[5 infrared sensors] -->|every 1 ms| D[Filter and<br>sensor check]
  D -->|every 5 ms| M[State machine<br>and steering]
  M --> O[Motor limits]
  O --> H[Motor driver]
  W[Watchdog] -.->|reset| M
```

The control core in [`lib/linecore`](lib/linecore/src) knows no Arduino function. The same files run in four places: on the chip, in the simulator, in the tests and in the browser.

| Folder | Content |
|---|---|
| `lib/linecore` | control core |
| `firmware` | Arduino sketch: timers, pins, watchdog |
| `sim` | robot, tracks and 12 kinds of faults |
| `baseline` | runs the unchanged sketches from 2023 in the simulator |
| `emulation` | runs the compiled firmware on an emulated ATmega328P |
| `tests`, `tools` | 57 test cases, evaluation, figures |

## Build and test

You need CMake, Ninja, a C++ compiler and Python 3.11 or newer.

```bash
python tools/fetch_baseline.py
cmake -S . -B build/cmake -G Ninja -DBASELINE=ON
cmake --build build/cmake
ctest --test-dir build/cmake --output-on-failure
```

Firmware, with [arduino-cli](https://arduino.github.io/arduino-cli/):

```bash
arduino-cli compile -b arduino:avr:uno --library lib/linecore firmware/line_follower
```

**Before the first run on a real robot:** lift the wheels, check the direction of both motors, then set the route in `line_follower.ino`. Speeds and turning times are fitted to a simulated robot and need tuning. The complete evaluation is described in [REPRODUCIBILITY.md](docs/REPRODUCIBILITY.md).

## Limits

- The simulator is a simple model. Its robot was fitted to the turning time of the old sketch, not to measurements.
- The test tracks come from the same generator as the development tracks.
- The old sketch has a fixed route for one track. A fair comparison is only possible on tracks with that route.
- No independent person has reviewed it.

## License

[MIT](LICENSE). The sketches from 2023 are by Azlaan Ranjha, Laiba Jabbar and Muneeb Arshad. They are downloaded for the comparison and not part of this repository.
