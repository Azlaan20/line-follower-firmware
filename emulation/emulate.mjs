// Runs the compiled firmware on an emulated ATmega328P and compares it with the same core on the PC.
//   node emulate.mjs <firmware.hex> <inputs.json> [--expect-reset]
// Reported times are clock cycles of the emulator, not a measurement on a real chip.
import { readFileSync } from "node:fs";
import {
  AVRClock, AVRIOPort, AVRTimer, AVRUSART, AVRWatchdog, CPU, avrInstruction, clockConfig, portBConfig,
  portCConfig, portDConfig, timer0Config, timer1Config, usart0Config, watchdogConfig,
} from "avr8js";

const MHZ = 16e6;
const PER_MS = MHZ / 1000;

function loadHex(text) {
  const bytes = new Uint8Array(0x8000).fill(0xff);
  for (const line of text.split(/\r?\n/)) {
    if (line[0] !== ":" || line.slice(7, 9) !== "00") continue;
    const n = parseInt(line.slice(1, 3), 16), at = parseInt(line.slice(3, 7), 16);
    for (let i = 0; i < n; i++) bytes[at + i] = parseInt(line.slice(9 + 2 * i, 11 + 2 * i), 16);
  }
  return new Uint16Array(bytes.buffer);
}

const [hexFile, inputFile, flag] = process.argv.slice(2);
const inputs = JSON.parse(readFileSync(inputFile, "utf8"));
const cpu = new CPU(loadHex(readFileSync(hexFile, "utf8")));
const clock = new AVRClock(cpu, MHZ, clockConfig);
new AVRWatchdog(cpu, watchdogConfig, clock);
new AVRTimer(cpu, timer0Config);
new AVRTimer(cpu, timer1Config);
const b = new AVRIOPort(cpu, portBConfig), c = new AVRIOPort(cpu, portCConfig), d = new AVRIOPort(cpu, portDConfig);
const uart = new AVRUSART(cpu, usart0Config, MHZ);

const lines = [];
uart.onLineTransmit = (l) => lines.push(l.trim());
let resets = 0, resetAt = 0, began = -1;
// A reset leaves the RAM of the chip as it is. The emulator clears it, so it is put back here.
const clear = cpu.reset.bind(cpu);
cpu.reset = () => {
  const ram = cpu.data.slice(0x100);
  clear();
  cpu.data.set(ram, 0x100);
  resets++;
  resetAt = cpu.cycles;
  began = -1;
};

const OCR0A = 0x47, OCR0B = 0x48, PORTB = 0x25, PORTD = 0x2b, OCR1A = 0x88, TIMSK1 = 0x6f, TCCR0A = 0x44;
function motors() {
  const pb = cpu.data[PORTB], pd = cpu.data[PORTD], com = cpu.data[TCCR0A];
  const side = (up, down, on, duty) => (up === down || !on ? 0 : up ? duty : -duty);
  const left = side((pb >> 1) & 1, (pb >> 2) & 1, com & 0x20, cpu.data[OCR0B]);  // pins 9, 10 and 5
  const right = side((pd >> 7) & 1, pb & 1, com & 0x80, cpu.data[OCR0A]);        // pins 7, 8 and 6
  return [left, right];
}

function setSensors(pattern) {  // low on the line
  for (let i = 0; i < 3; i++) d.setPin(2 + i, !((pattern >> i) & 1));
  for (let i = 3; i < 5; i++) b.setPin(i, !((pattern >> i) & 1));
}
setSensors(inputs.patterns[0]);

const steps = [];
let up = 0, high = false, ms = 0;
c.addListener((v) => {
  const now = (v & 1) !== 0;
  if (now && !high) up = cpu.cycles;
  if (!now && high) steps.push({ cycles: cpu.cycles - up, at: cpu.cycles, ms, motors: null });
  high = now;
});

let motorsOff = null, minStack = 0x8ff;
const end = inputs.patterns.length;
while (ms < end - 1 && cpu.cycles < MHZ * 120) {
  avrInstruction(cpu);
  cpu.tick();
  if (cpu.SP > 0x100 && cpu.SP < minStack) minStack = cpu.SP;
  if (!resets) {
    if (began < 0) {
      if (cpu.data[TIMSK1] & 2 && cpu.data[OCR1A] === 0xcf) began = cpu.cycles;  // set-up is done
      continue;
    }
    // New sensor values half a millisecond before each interrupt
    const next = Math.floor((cpu.cycles - began + PER_MS / 2) / PER_MS);
    if (next !== ms) { ms = next; setSensors(inputs.patterns[Math.min(ms, end - 1)]); }
  } else if (motorsOff === null) {
    const m = motors();
    if (m[0] === 0 && m[1] === 0) motorsOff = cpu.cycles;
  } else if (cpu.cycles - resetAt > MHZ * 0.5) break;
  const last = steps[steps.length - 1];
  if (last && last.motors === null) last.motors = motors();
}

const long = steps.filter((s) => s.cycles > 600);  // calls that did a control step
const sorted = long.map((s) => s.cycles).sort((x, y) => x - y);
const at = (q) => sorted[Math.min(sorted.length - 1, Math.round(q * (sorted.length - 1)))];
const out = {
  chip: "ATmega328P at 16 MHz, emulated with avr8js",
  simulated_ms: ms,
  control_steps: long.length,
  cycles_median: at(0.5), cycles_p99: at(0.99), cycles_max: at(1),
  step_us_max: at(1) / 16, share_of_5_ms_percent: +((at(1) / 80000) * 100).toFixed(2),
  stack_bytes_max: 0x8ff - minStack,
  telemetry_lines: lines.length, last_line: lines[lines.length - 1],
};
if (flag === "--expect-reset") {
  out.resets = resets;
  out.motors_off_after_reset_ms = motorsOff === null ? null : +((motorsOff - resetAt) / PER_MS).toFixed(3);
  const f = (out.last_line ?? "").split(",");
  out.state_after_reset = +f[2]; out.fault_after_reset = +f[3];
  out.ok = resets === 1 && f[2] === "8" && f[3] === "2";
} else {
  // Same motor commands as the core on the PC, step by step
  let same = 0, first = null;
  const n = Math.min(long.length, inputs.motors.length);
  for (let i = 0; i < n; i++) {
    const [l, r] = long[i].motors ?? [];
    if (l === inputs.motors[i][0] && r === inputs.motors[i][1]) same++;
    else first ??= { step: i, ms: long[i].ms, chip: long[i].motors, pc: inputs.motors[i] };
  }
  out.compared = n; out.equal = same; out.first_difference = first;
  out.ok = same === n && n > 100;
}
console.log(JSON.stringify(out, null, 1));
process.exit(out.ok ? 0 : 1);
