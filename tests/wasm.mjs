// The browser build has to give the same runs as the native simulator.
import { execFileSync } from "node:child_process";
import { existsSync, readFileSync } from "node:fs";

const exe = ["build/cmake/lfsim", "build/cmake/lfsim.exe"].find(existsSync);
const wasi = new Proxy({}, { get: () => () => 0 });
const { instance } = await WebAssembly.instantiate(readFileSync("site/robot.wasm"), { wasi_snapshot_preview1: wasi });
const w = instance.exports;
w._initialize?.();
const families = ["straight", "curves", "corners", "crossings", "junctions", "mixed", "course"];
const troubles = ["none", "gaps", "noise", "drift", "dirt", "stuck_on", "stuck_off", "dropouts", "jitter", "line_ends", "sensor_dead", "hang", "push"];
let bad = 0, runs = 0;
families.forEach((f, i) => troubles.forEach((t, k) => {
  const native = JSON.parse(execFileSync(exe, ["--family", f, "--trouble", t, "--seeds", "11:12"], { encoding: "utf8" }));
  w.start(i, k, 11);
  while (w.run(1));
  const s = new Float64Array(w.memory.buffer, w.status(), 16);
  runs++;
  if (s[0].toFixed(3) !== native.time.toFixed(3) || s[10].toFixed(3) !== native.rms_mm.toFixed(3) || !!s[15] !== native.completed) {
    bad++;
    console.log(f, t, s[0], native.time, s[10], native.rms_mm);
  }
}));
console.log(`${runs - bad} of ${runs} runs equal`);
process.exit(bad ? 1 : 0);
