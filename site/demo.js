"use strict";
// Draws what robot.wasm calculates. The WebAssembly file is built by tools/build_demo.py.

const FAMILIES = ["straight", "curves", "corners", "crossings", "junctions", "mixed", "course"];
const TROUBLES = [
  [0, "none", "No fault", "The robot follows the line and takes the way that its route asks for."],
  [1, "gaps", "Gaps", "The line has breaks of 2 to 7 cm. The robot goes straight on for up to 0.3 s."],
  [2, "noise", "Noise", "Every sample can be wrong. A bit counts only after five equal samples."],
  [4, "dirt", "Dirt", "Dark spots beside the line make patterns that no line can make."],
  [5, "stuck_on", "Sensor stuck on", "One sensor always reports the line. The robot has to notice this from the way the other sensors change."],
  [6, "stuck_off", "Sensor dead", "One sensor never reports the line."],
  [7, "dropouts", "Missing samples", "Sensor samples are missing for up to 60 ms. After 20 ms without data the motors pause."],
  [12, "push", "Push", "A knock moves the robot off the line. It rolls back and searches on both sides."],
  [9, "line_ends", "Line ends", "The line stops for good. The search has an end, then the motors stay off."],
  [11, "hang", "Main loop hangs", "The program is held up for 150 ms. One control step that late stops the robot."],
];
const STATES = ["starting", "waiting for the line", "following", "at a junction", "turning", "over a gap", "searching", "stopped at the goal", "stopped, fault"];
const FAULTS = ["", "wrong settings", "watchdog reset", "no sensor data", "line lost", "sensor stuck", "control step too late"];

const $ = (id) => document.getElementById(id);
const canvas = $("plot"), g = canvas.getContext("2d");
const css = (n) => getComputedStyle(document.documentElement).getPropertyValue(n).trim();
let wasm, old = {}, trouble = 0, ink = [], dirt = [], trail = [], box, s, alive = false, last = null, debt = 0;
let playing = !matchMedia("(prefers-reduced-motion: reduce)").matches;

const view = (Type, at, n) => Array.from(new Type(wasm.memory.buffer, at, n));

function restart() {
  const family = $("family").selectedIndex;
  const seed = Math.min(9999, Math.max(1, Math.round(Number($("seed").value)) || 1));
  $("seed").value = seed;
  wasm.start(family, trouble, seed);
  ink = view(Float32Array, wasm.ink_data(), wasm.ink_size());
  dirt = view(Float32Array, wasm.dirt_data(), wasm.dirt_size());
  const xs = ink.filter((_, i) => i % 2 === 0), ys = ink.filter((_, i) => i % 2 === 1);
  box = [Math.min(...xs) - 0.15, Math.min(...ys) - 0.15, Math.max(...xs) + 0.15, Math.max(...ys) + 0.15];
  trail = [];
  alive = true;
  debt = 0;
  s = view(Float64Array, wasm.status(), 16);
  const known = old[`${FAMILIES[family]}-${seed}`];
  $("old").disabled = !known || trouble !== 0;
  $("oldlabel").classList.toggle("off", $("old").disabled);
  $("result").textContent = "";
  history.replaceState(null, "", `#${TROUBLES.find((t) => t[0] === trouble)[1]}-${FAMILIES[family]}-${seed}`);
  if (!playing) while (alive) step(20);  // no movement wanted: show the finished run
  show();
}

function step(ms) {
  alive = wasm.run(ms) === 1;
  s = view(Float64Array, wasm.status(), 16);
  trail.push([s[1], s[2], s[7]]);
  if (alive) return;
  const known = old[`${FAMILIES[$("family").selectedIndex]}-${$("seed").value}`];
  const fault = FAULTS[s[8]];
  $("result").textContent = (s[15] ? `Track completed after ${s[0].toFixed(1)} s.` : `Stopped after ${s[0].toFixed(1)} s and ${Math.round(100 * s[9])} % of the way: ${fault || "end of the run"}.`)
    + (known && !$("old").disabled ? ` The sketch from 2023 ${known.completed ? "completes" : "does not complete"} this track.` : "");
}

function show() {
  $("state").textContent = s[15] ? "track completed" : STATES[s[7]];
  $("progress").textContent = `${Math.round(100 * s[9])} %`;
  $("rms").textContent = `${s[10].toFixed(1)} mm`;
  $("junctions").textContent = s[12] ? `${s[11]} of ${s[12]}` : "none yet";
  $("searches").textContent = s[13];
  [...$("sensors").children].forEach((li, i) => {
    li.className = ((s[4] >> i) & 1 ? "on" : "") + ((s[14] >> i) & 1 ? " ignored" : "");
  });
  for (const [id, v] of [["left", s[5]], ["right", s[6]]]) {
    $(id).value = v;
    $(`${id}v`).textContent = v;
  }
  draw();
}

function draw() {
  const ratio = devicePixelRatio || 1, w = canvas.clientWidth, h = canvas.clientHeight;
  if (canvas.width !== Math.round(w * ratio) || canvas.height !== Math.round(h * ratio)) {
    canvas.width = Math.round(w * ratio);
    canvas.height = Math.round(h * ratio);
  }
  g.setTransform(ratio, 0, 0, ratio, 0, 0);
  g.clearRect(0, 0, w, h);
  // Tall tracks are turned, so that they use the width
  const turn = (box[3] - box[1] > box[2] - box[0]) === (w > h);
  const bw = turn ? box[3] - box[1] : box[2] - box[0], bh = turn ? box[2] - box[0] : box[3] - box[1];
  const k = Math.min(w / bw, h / bh);
  const ox = (w - bw * k) / 2, oy = (h - bh * k) / 2;
  const at = turn ? (x, y) => [ox + (box[3] - y) * k, h - oy - (x - box[0]) * k] : (x, y) => [ox + (x - box[0]) * k, h - oy - (y - box[1]) * k];
  const line = (points, colour, width, dash = []) => {
    g.strokeStyle = colour;
    g.lineWidth = width;
    g.setLineDash(dash);
    g.lineCap = "butt";
    g.lineJoin = "round";
    g.beginPath();
    points.forEach(([x, y], i) => (i ? g.lineTo(...at(x, y)) : g.moveTo(...at(x, y))));
    g.stroke();
    g.setLineDash([]);
  };
  for (let i = 0; i < ink.length; i += 4) line([[ink[i], ink[i + 1]], [ink[i + 2], ink[i + 3]]], css("--muted"), Math.max(2.5, 0.019 * k));
  g.fillStyle = css("--muted");
  for (let i = 0; i < dirt.length; i += 2) {
    g.beginPath();
    g.arc(...at(dirt[i], dirt[i + 1]), Math.max(1.5, 0.004 * k), 0, 7);
    g.fill();
  }
  if ($("old").checked && !$("old").disabled)
    line(old[`${FAMILIES[$("family").selectedIndex]}-${$("seed").value}`].path, css("--ink"), 1.5, [3, 4]);
  const colour = (state) => css(state === 6 || state === 8 ? "--bad" : state === 3 || state === 4 ? "--turn" : "--hit");
  for (let i = 1; i < trail.length; ) {
    let j = i;
    while (j < trail.length && trail[j][2] === trail[i][2]) j++;
    line(trail.slice(i - 1, j), colour(trail[i][2]), 2.5);
    i = j;
  }
  // The robot, drawn at least 22 pixels long
  const size = Math.max(1, 22 / (0.15 * k)), c = Math.cos(s[3]) * size, n = Math.sin(s[3]) * size;
  const local = (x, y) => at(s[1] + x * c - y * n, s[2] + x * n + y * c);
  g.fillStyle = css("--panel");
  g.strokeStyle = css("--ink");
  g.lineWidth = 2;
  g.beginPath();
  [[-0.07, -0.05], [0.05, -0.05], [0.05, 0.05], [-0.07, 0.05]].forEach((p, i) => (i ? g.lineTo(...local(...p)) : g.moveTo(...local(...p))));
  g.closePath();
  g.fill();
  g.stroke();
  for (const y of [-0.066, 0.066]) {
    g.lineWidth = Math.max(3, 0.02 * k * size);
    g.beginPath();
    g.moveTo(...local(-0.03, y));
    g.lineTo(...local(0.03, y));
    g.stroke();
  }
  for (let i = 0; i < 5; i++) {
    g.fillStyle = (s[4] >> i) & 1 ? css("--bad") : css("--line");
    g.beginPath();
    g.arc(...local(0.06, (2 - i) * 0.02), Math.max(1.8, 0.006 * k * size), 0, 7);
    g.fill();
  }
}

function frame(now) {
  if (playing && alive && last !== null) {
    debt += Math.min(100, now - last) * Number($("speed").value);
    while (debt >= 10 && alive) {
      step(10);
      debt -= 10;
    }
    show();
  }
  last = now;
  requestAnimationFrame(frame);
}

function setPlaying(on) {
  playing = on;
  $("play").textContent = on ? "Pause" : "Play";
}

function choose(id) {
  trouble = id;
  for (const b of $("troubles").children) b.setAttribute("aria-pressed", String(Number(b.dataset.id) === id));
  $("note").textContent = TROUBLES.find((t) => t[0] === id)[3];
  restart();
}

function fromAddress() {
  const [t, f, n] = location.hash.slice(1).split("-");
  $("family").selectedIndex = FAMILIES.includes(f) ? FAMILIES.indexOf(f) : 5;
  $("seed").value = Number(n) > 0 ? Number(n) : 1;
  choose((TROUBLES.find((x) => x[1] === t) ?? TROUBLES[0])[0]);
}

async function main() {
  const nothing = () => 0;  // the standard library asks for files it never uses here
  const wasi = new Proxy({}, { get: () => nothing });
  const [bytes, paths] = await Promise.all([fetch("robot.wasm").then((r) => r.arrayBuffer()), fetch("old.json").then((r) => r.json())]);
  const { exports } = (await WebAssembly.instantiate(bytes, { wasi_snapshot_preview1: wasi })).instance ?? {};
  wasm = exports;
  wasm._initialize?.();
  old = paths;
  for (const f of FAMILIES) $("family").add(new Option(f));
  for (const [id, , label] of TROUBLES) {
    const b = document.createElement("button");
    b.type = "button";
    b.textContent = label;
    b.dataset.id = id;
    b.onclick = () => choose(id);
    $("troubles").append(b);
  }
  $("family").onchange = $("seed").onchange = $("again").onclick = restart;
  $("old").onchange = draw;
  $("play").onclick = () => {
    setPlaying(!playing);
    if (playing && !alive) restart();
  };
  addEventListener("resize", draw);
  matchMedia("(prefers-color-scheme: dark)").addEventListener("change", draw);
  setPlaying(playing);
  addEventListener("hashchange", fromAddress);
  fromAddress();
  requestAnimationFrame(frame);
}
main().catch((e) => {
  $("result").textContent = `The simulation could not start: ${e.message}`;
});
