# Results

Both held-out runs, each made once. 200 tracks per family and condition, 18,200 runs per version and as many for the sketch from 2023.

## Limits

<!-- limits -->

|  | Measured | Limit | 1.0 | 1.1 |
| --- | --- | --- | --- | --- |
| F1 | Tracks completed, no fault, share | ≥ 0.99 | 0.9993 | 1 |
| F2 | Tracks completed under each of: gaps, noise, drift, dirt, missing samples, busy loop (worst of the six) | ≥ 0.95 | 0.99 | 0.9929 |
| F3 | RMS distance of the sensor bar to the line, no fault, mm | ≤ 6 | 3.885 | 3.922 |
| F4 | Largest distance to the line, no fault, mm | ≤ 25 | 14.96 | 15.47 |
| F5 | Junctions named correctly, no fault, share | ≥ 0.99 | 0.9998 | 1 |
| F6 | Junctions named correctly under the six conditions of F2, share | ≥ 0.97 | 0.9988 | 0.9986 |
| F7 | False junctions per 100 runs, no fault and the six conditions of F2 | ≤ 1 | 0 | 0 |
| F8 | Tracks completed after a push off the line, share | ≥ 0.95 | 0.9964 | 0.9971 |
| F9 | Longest successful search, ms | ≤ 2200 | 2085 | 2075 |
| F10 | End of the line: robot stopped, share | ≥ 1 | 1 | 1 |
| F11 | End of the line: longest time until the motors are off, ms | ≤ 2500 | 2444 | 2446 |
| F12 | End of the line: longest way past it, mm | ≤ 120 | 60.2 | 60.2 |
| F13 | No sensor data: longest time until the motors are off, ms | ≤ 30 | 25 | 25 |
| F14 | Main loop held up for 150 ms: motors off after it runs again, ms | ≤ 10 | 1 | 1 |
| F15 | One broken sensor: robot finished or stopped, share | ≥ 1 | **0.9989, missed** | 1 |
| F16 | Motor commands out of range or reversed without a pause, all runs | ≤ 0 | 0 | 0 |
| F17 | Course tracks completed, no fault: lead over the sketch from 2023, share | ≥ 0.30 | 0.57 | 0.57 |
| F18 | Longest control step on the emulated ATmega328P, share of the 5 ms | ≤ 0.20 | 0.0551 | 0.0556 |
| F19 | Flash of the firmware, bytes | ≤ 16384 | 10278 | 10444 |
| F20 | Static RAM of the firmware, bytes | ≤ 1024 | 487 | 488 |
| F21 | Deepest stack in the emulator, bytes | ≤ 512 | 154 | 155 |
| F22 | Control steps with the same motor command on the emulated chip and on the PC, share | ≥ 1 | 1 | 1 |
| F23 | Main loop hangs for good: motors off after the watchdog reset, emulated, ms | ≤ 5 | 0.262 | 0.262 |

<!-- end limits -->

## Completed tracks, version 1.1, %

<!-- completed -->

| Condition | straight | curves | corners | crossings | junctions | mixed | course | 2023: straight | curves | course |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| no fault | 100.0 | 100.0 | 100.0 | 100.0 | 100.0 | 100.0 | 100.0 | 100.0 | 53.0 | 43.0 |
| gaps in the line | 100.0 | 100.0 | 100.0 | 100.0 | 100.0 | 100.0 | 99.5 | 100.0 | 43.5 | 43.0 |
| noise | 100.0 | 100.0 | 100.0 | 100.0 | 99.5 | 100.0 | 100.0 | 2.0 | 0.0 | 0.0 |
| drifting sensors | 100.0 | 100.0 | 100.0 | 100.0 | 100.0 | 100.0 | 100.0 | 100.0 | 53.0 | 53.5 |
| dirt | 100.0 | 100.0 | 100.0 | 100.0 | 100.0 | 100.0 | 100.0 | 100.0 | 53.5 | 43.0 |
| missing samples | 100.0 | 100.0 | 100.0 | 100.0 | 97.0 | 100.0 | 98.0 | 100.0 | 53.0 | 42.5 |
| busy main loop | 100.0 | 100.0 | 100.0 | 100.0 | 100.0 | 100.0 | 99.5 | 100.0 | 51.5 | 43.5 |
| push off the line | 100.0 | 100.0 | 100.0 | 99.0 | 100.0 | 99.0 | 100.0 | 40.5 | 16.0 | 17.5 |
| sensor stuck on | 61.5 | 61.0 | 36.5 | 61.5 | 3.5 | 25.0 | 27.0 | 44.0 | 9.0 | 6.5 |
| sensor dead | 90.0 | 94.5 | 63.0 | 85.0 | 7.0 | 49.5 | 44.0 | 100.0 | 34.0 | 15.0 |

<!-- end completed -->

"Course" follows the route that is fixed in the old sketch. In crossings, junctions and mixed the old sketch takes wrong ways because they are other tracks than its own, so its zeros there say little.

## Stops

<!-- stops -->

| Condition | Runs stopped | Time until the motors are off, median | Longest |
| --- | --- | --- | --- |
| line ends | 1400 of 1400 | 2435 ms | 2446 ms |
| no sensor data | 1400 of 1400 | 23 ms | 25 ms |
| main loop held up for 150 ms | 1400 of 1400 | 151 ms | 151 ms |

<!-- end stops -->

The old sketch has no stop. It drives on in all three cases.

## Where the new firmware fails

- **Sensor stuck on, 39 % completed.** The robot cannot tell a stuck sensor from the line until the line moves away. By then it has often left the line. On tracks with many junctions the stuck sensor also hides or imitates branches.
- **Sensor dead, 62 % completed.** A dead edge sensor makes one side of every junction invisible. On straight tracks the old sketch does better here, 100 % against 90 %, because the new firmware gives up after too many searches and the old one just drives on.
- **Missing samples, 99 % completed.** All failures are on tracks with junctions.
- In every other of the 18,200 runs that was not completed, the robot stopped by itself.

**Version 1.0** drove on without an end in 3 of 2,800 runs with a broken sensor. [PROTOCOL_2.md](PROTOCOL_2.md) explains the causes.

## What the numbers do not say

They come from a simulator and an emulated chip. They compare programs under equal conditions. They are no measurement of a real robot.
