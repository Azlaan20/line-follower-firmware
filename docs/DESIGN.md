# Design

## States

```mermaid
stateDiagram-v2
  [*] --> Boot
  Boot --> Ready: first sample
  Ready --> Follow: one line under the middle for 0.5 s
  Follow --> Junction: wide mark
  Junction --> Follow: straight on
  Junction --> Turn: left or right
  Junction --> Stopped: route says stop
  Turn --> Follow: new line found
  Turn --> Recover: 1.2 s without a line
  Follow --> Gap: line gone in the middle
  Gap --> Follow: line back
  Gap --> Recover: 0.3 s without a line
  Follow --> Recover: line lost at the edge
  Recover --> Follow: line found
  Recover --> Fault: search failed
  Follow --> Fault: check failed
```

**Fault** and **Stopped** switch the motors off and only a restart leaves them. From every driving state a failed check leads to Fault.

## Checks

| Problem | How it is noticed | What happens |
|---|---|---|
| Settings out of range | checked at the start | robot does not start |
| No new sensor data | age of the last sample | motors off after 20 ms, fault after 200 ms |
| Control step late | clock | one step over 40 ms late, or five a little late in a row: fault |
| Main loop hangs | watchdog, 60 ms | chip resets, motors stay off |
| Sensor stuck on | mark that does not move with the line, or an edge sensor on for 0.4 s | one sensor is ignored and the speed reduced, a second one is a fault |
| Sensor dead | line jumps over it four times | the robot assumes the line below it if everything else is dark |
| Line lost | all sensors dark | 0.3 s straight on, back again, then a turn to both sides. At most 3 searches in a row and 8 in total |
| Motor direction | last stage before the driver | 10 ms pause before a change of direction, limited change per step |

## Timing on the chip

- **Timer 1** interrupts every millisecond, reads the sensors into a queue and counts the time.
- **Main loop** takes all samples up to the clock it has read and runs a control step every 5 ms.
- **Timer 0** makes the PWM with 7.8 kHz. This speeds up `millis()` and `delay()` eight times, so they are not used. The sketches from 2023 use the same setting with `delay()`, so their written times are eight times longer than the real ones.
- **Telemetry** is sent ten times a second and only if it fits into the send buffer. It never holds up the control step.
- A marker in RAM that is not cleared at the start shows that the last run ended in a reset, because some boot loaders clear the reset cause.

## Choice of the settings

Compared on development tracks 1 to 40 of each family ([results/study.json](../results/study.json)):

| Setting | Completed, working sensors | Distance to the line, RMS |
|---|---|---|
| **chosen** | **99.9 %** | **3.9 mm** |
| half gain | 96.3 % | 5.5 mm |
| double gain | 99.9 % | 3.3 mm |
| with D part, 230 | 99.9 % | 4.1 mm |
| no debouncing | 87.5 %, with noise 0 % | 4.3 mm |
| first search 0.4 s | 98.3 % | 3.9 mm |

- **No D part.** Five on/off sensors give a position in coarse steps. The derivative of steps is mostly noise and brought no gain.
- **Not the double gain**, although it is a little closer to the line: it named one junction that did not exist, and a real robot has more delay than the model.

## Simulator

- Differential drive with motor lag, different motors on both sides, slip, sensor thresholds and noise, all drawn from a seed.
- Fitted to the old sketch: its turn of 231 ms gives 90°.
- Own random numbers and own sine function, no fused multiply-add. GCC, Clang and WebAssembly give the same runs.
- Twelve faults: gaps, noise, drift, dirt, sensor stuck on, sensor dead, missing samples, busy loop, line ends, no sensor data, main loop held up, push.
