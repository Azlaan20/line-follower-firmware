"""The held-out evaluation. Seeds come from the hash of the freeze commit, so nobody knew them before it.

python tools/evaluate.py <freeze commit> --out results/heldout.json
"""

from __future__ import annotations

import argparse
import hashlib
import json
import operator
import re
import subprocess
from concurrent.futures import ThreadPoolExecutor

from lfeval import FAMILIES, ROOT, STOPPING, TROUBLES, percentile, run_all, summary, wilson

SIX = ["gaps", "noise", "drift", "dirt", "dropouts", "jitter"]


def first_seed(commit: str) -> int:
    if not re.fullmatch(r"[0-9a-f]{40}", commit):
        raise SystemExit("full commit hash needed")
    return 1_000_000 + int(hashlib.sha256(commit.encode()).hexdigest()[:12], 16) % 10**12


def chip(seed: int) -> dict:
    exe = next(p for p in (ROOT / "build/cmake/lfio", ROOT / "build/cmake/lfio.exe") if p.exists())
    data = ROOT / f"build/io_{seed}.json"
    data.write_bytes(subprocess.run([str(exe), str(seed)], capture_output=True, check=False).stdout)
    cmd = ["node", "emulation/emulate.mjs", "build/avr/line_follower.ino.hex", str(data)]
    return json.loads(subprocess.run(cmd, capture_output=True, text=True, cwd=ROOT, check=False).stdout)


def hang() -> dict:
    data = ROOT / "build/io_1.json"
    if not data.exists():
        chip(1)
    cmd = ["node", "emulation/emulate.mjs", "build/avr_hang/line_follower.ino.hex", str(data), "--expect-reset"]
    return json.loads(subprocess.run(cmd, capture_output=True, text=True, cwd=ROOT, check=False).stdout)


def size() -> dict:
    """Flash and static RAM from the section sizes in the ELF file."""
    raw = (ROOT / "build/avr/line_follower.ino.elf").read_bytes()
    shoff, n, names = int.from_bytes(raw[32:36], "little"), int.from_bytes(raw[48:50], "little"), int.from_bytes(raw[50:52], "little")
    head = [raw[shoff + 40 * i : shoff + 40 * i + 40] for i in range(n)]
    word = lambda b, k: int.from_bytes(b[4 * k : 4 * k + 4], "little")  # noqa: E731
    text = word(head[names], 4)
    sizes = {raw[text + word(h, 0) :].split(b"\0", 1)[0].decode(): word(h, 5) for h in head}
    s = lambda k: sizes.get(k, 0)  # noqa: E731
    return {"flash": s(".text") + s(".data"), "ram": s(".data") + s(".bss") + s(".noinit")}


def main() -> None:
    arg = argparse.ArgumentParser()
    arg.add_argument("commit")
    arg.add_argument("--out", default="out/evaluation.json")
    args = arg.parse_args()
    spec = json.loads((ROOT / "configs/criteria.json").read_text())
    n = spec["runs_per_family_and_condition"]
    seed = first_seed(args.commit)
    seeds = (seed, seed + n)
    jobs = [(c, f, t, seeds) for c in ("new", "left") for t in TROUBLES + STOPPING for f in FAMILIES]
    runs: dict[tuple, list] = {}
    for job, result in zip(jobs, run_all(jobs), strict=True):
        runs[job[0], job[2], job[1]] = result

    def pick(controller: str, troubles: list[str], families: list[str] = FAMILIES) -> list[dict]:
        return [r for t in troubles for f in families for r in runs[controller, t, f]]

    table = {
        c: {t: {f: summary(runs[c, t, f]) for f in FAMILIES} | {"all": summary(pick(c, [t]))} for t in TROUBLES}
        for c in ("new", "left")
    }
    stops = {
        c: {
            t: {
                "runs": len(x := pick(c, [t])),
                "stopped": sum(r["stopped"] for r in x),
                "stop_ms_median": percentile([r["stop_ms"] for r in x if r["stopped"]], 0.5),
                "stop_ms_max": max((r["stop_ms"] for r in x if r["stopped"]), default=None),
                "run_on_mm_max": max(r["run_on_mm"] for r in x),
            }
            for t in STOPPING
        }
        for c in ("new", "left")
    }
    with ThreadPoolExecutor(4) as pool:
        chips = list(pool.map(chip, [1, 2, 3, 4]))
    dog, mem = hang(), size()
    new = table["new"]
    broken = pick("new", ["stuck_on", "stuck_off"])
    safe = sum(r["completed"] or r["stopped"] for r in broken)
    healthy = pick("new", ["none", *SIX])
    six = pick("new", SIX)
    every = pick("new", TROUBLES + STOPPING)
    value = {
        "F1": new["none"]["all"]["completion"],
        "F2": min(new[t]["all"]["completion"] for t in SIX),
        "F3": new["none"]["all"]["rms_mm"],
        "F4": new["none"]["all"]["max_mm"],
        "F5": new["none"]["all"]["named"] / new["none"]["all"]["junctions"],
        "F6": sum(r["named"] for r in six) / sum(r["junctions"] for r in six),
        "F7": 100 * sum(r["false_junctions"] for r in healthy) / len(healthy),
        "F8": new["push"]["all"]["completion"],
        "F9": max(r["search_ms"] for r in every),
        "F10": stops["new"]["line_ends"]["stopped"] / stops["new"]["line_ends"]["runs"],
        "F11": stops["new"]["line_ends"]["stop_ms_max"],
        "F12": stops["new"]["line_ends"]["run_on_mm_max"],
        "F13": stops["new"]["sensor_dead"]["stop_ms_max"],
        "F14": stops["new"]["hang"]["stop_ms_max"] - 150,
        "F15": safe / len(broken),
        "F16": sum(r["bad_pwm"] + r["hard_reversals"] for r in every),
        "F17": new["none"]["course"]["completion"] - table["left"]["none"]["course"]["completion"],
        "F18": max(c["cycles_max"] for c in chips) / 80000,
        "F19": mem["flash"],
        "F20": mem["ram"],
        "F21": max(c["stack_bytes_max"] for c in chips),
        "F22": sum(c["equal"] for c in chips) / sum(c["compared"] for c in chips),
        "F23": dog["motors_off_after_reset_ms"] if dog["ok"] else 1e9,
    }
    ops = {">=": operator.ge, "<=": operator.le}
    verdict = []
    for c in spec["criteria"]:
        sign, limit = c["limit"].split()
        v = value[c["id"]]
        verdict.append(c | {"value": round(v, 4), "met": ops[sign](v, float(limit))})
        print(f"{c['id']:>4} {'met   ' if verdict[-1]['met'] else 'MISSED'} {verdict[-1]['value']:>10} {c['limit']:>10}  {c['what']}")
    out = {
        "freeze_commit": args.commit,
        "seeds": [seeds[0], seeds[1] - 1],
        "criteria": verdict,
        "broken_sensor_safe_95": wilson(safe, len(broken)),
        "table": table,
        "stops": stops,
        "chip": {"runs": chips, "watchdog": dog, "memory": mem},
        "not_completed": [
            {k: r[k] for k in ("family", "trouble", "seed", "fault", "progress")}
            for r in pick("new", ["none", *SIX, "push"])
            if not r["completed"]
        ],
    }
    path = ROOT / args.out
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(out, indent=1) + "\n", newline="\n")
    print(sum(v["met"] for v in verdict), "of", len(verdict), "limits met")


if __name__ == "__main__":
    main()
