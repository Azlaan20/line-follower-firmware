"""Table over the development seeds. Used while building, never with the held-out seeds."""

import sys

from lfeval import FAMILIES, STOPPING, TROUBLES, percentile, run_all, summary

n = int(sys.argv[1]) if len(sys.argv) > 1 else 40
extra = [x for s in sys.argv[2:] for x in ("--set", s)]
jobs = [("new", f, t, (1, 1 + n), extra) for t in TROUBLES for f in FAMILIES]
old = [("left", f, t, (1, 1 + n)) for t in TROUBLES for f in FAMILIES]
stops = [("new", "mixed", t, (1, 1 + n), extra) for t in STOPPING] + [("left", "mixed", t, (1, 1 + n)) for t in STOPPING]
res = run_all(jobs + old + stops)
print("completion %, new | old".ljust(12), *[f.rjust(11) for f in FAMILIES])
for i, t in enumerate(TROUBLES):
    row = []
    for k in range(len(FAMILIES)):
        a, b = summary(res[i * len(FAMILIES) + k]), summary(res[len(jobs) + i * len(FAMILIES) + k])
        row.append(f"{100 * a['completion']:.0f} | {100 * b['completion']:.0f}".rjust(11))
    print(t.ljust(24), *row)
flat = [r for x in res[: len(jobs)] for r in x]
print("new", summary(flat))
print("old", summary([r for x in res[len(jobs) : len(jobs) + len(old)] for r in x]))
for j, x in zip(stops, res[len(jobs) + len(old) :]):
    ms = [r["stop_ms"] for r in x if r["stopped"]]
    print(j[0], j[2], "stopped", sum(r["stopped"] for r in x), "of", len(x), "ms median/max", percentile(ms, 0.5), max(ms, default=None),
          "run on mm max", max(r["run_on_mm"] for r in x), {r["fault"] for r in x})
for i, t in enumerate(TROUBLES):
    x = [r for k in range(len(FAMILIES)) for r in res[i * len(FAMILIES) + k]]
    print(t.ljust(10), "neither finished nor stopped:", [(r["family"], r["seed"]) for r in x if not r["completed"] and not r["stopped"]][:12],
          {f: sum(r["fault"] == f for r in x) for f in sorted({r["fault"] for r in x})}, "false", sum(r["false_junctions"] for r in x))
bad = [(r["family"], r["trouble"], r["seed"], r["fault"], r["progress"]) for r in flat if not r["completed"]]
print(len(bad), "not completed:", bad[:40])
