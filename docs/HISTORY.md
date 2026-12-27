# The robot from 2023 and this project

The [original robot](https://github.com/Azlaan20/Arduino_Self_Driving_Car) was a course project by Azlaan Ranjha, Laiba Jabbar and Muneeb Arshad: a real robot with five infrared sensors and one sketch each for the left and right track. This repository was written in December 2026. Nothing in it was part of the course project.

**What the old sketches do well:** they are short, and on the track they were written for the route is fixed and the timing tuned by hand.

**What this project changes**

| Sketch from 2023 | This project |
|---|---|
| Route as a fixed count of junctions, one sketch per track | Route as a list |
| `delay()` during turns, no sensor reading | Control step every 5 ms, never waits |
| Line lost: drives on | Gap, search, then stop |
| Sensors read once, one wrong sample counts | Five equal samples, sensor checks |
| Motors can reverse at once | Pause and limited change |
| Two branches cannot be reached, because the sensors are not read again after the delay | Junctions are named after the robot has rolled over them |
| Only testable on the robot | Same code in simulator, emulator and browser |

The behaviour of the old sketches comes from running their unchanged files in the simulator, not from the real robot. The board type is not written down in the old repository. Its timer settings fit an ATmega328P with 16 MHz.
