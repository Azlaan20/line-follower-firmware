"""Runs the simulator over many seeds and adds the runs up."""

from __future__ import annotations

import json
import os
import pathlib
import subprocess
from concurrent.futures import ThreadPoolExecutor

ROOT = pathlib.Path(__file__).resolve().parent.parent
FAMILIES = ["straight", "curves", "corners", "crossings", "junctions", "mixed", "course"]
TROUBLES = ["none", "gaps", "noise", "drift", "dirt", "stuck_on", "stuck_off", "dropouts", "jitter", "push"]
STOPPING = ["line_ends", "sensor_dead", "hang"]


def simulator() -> pathlib.Path:
    for name in ("build/lfsim", "build/lfsim.exe", "build/cmake/lfsim", "build/cmake/lfsim.exe"):
        if (ROOT / name).exists():
            return ROOT / name
    raise SystemExit("Simulator not found. Build it first, see README.")


def run(controller: str, family: str, trouble: str, seeds: tuple[int, int], extra: list[str] | None = None) -> list[dict]:
    cmd = [str(simulator()), "--controller", controller, "--family", family, "--trouble", trouble]
    cmd += ["--seeds", f"{seeds[0]}:{seeds[1]}", *(extra or [])]
    out = subprocess.run(cmd, capture_output=True, text=True, check=True).stdout
    return [json.loads(line) for line in out.splitlines()]


def run_all(jobs: list[tuple]) -> list[list[dict]]:
    with ThreadPoolExecutor(max(1, (os.cpu_count() or 2) - 2)) as pool:
        return list(pool.map(lambda j: run(*j), jobs))


def percentile(values: list[float], q: float) -> float:
    v = sorted(values)
    return v[min(len(v) - 1, round(q * (len(v) - 1)))] if v else 0.0


def wilson(k: int, n: int) -> list[float]:
    """95 % interval of a share."""
    if n == 0:
        return [0.0, 1.0]
    z, p = 1.959964, k / n
    mid = (p + z * z / (2 * n)) / (1 + z * z / n)
    half = z * ((p * (1 - p) / n + z * z / (4 * n * n)) ** 0.5) / (1 + z * z / n)
    return [round(max(0.0, mid - half), 4), round(min(1.0, mid + half), 4)]


def summary(runs: list[dict]) -> dict:
    n = len(runs)
    done = sum(r["completed"] for r in runs)
    km = sum(r["junctions"] for r in runs)
    good = [r for r in runs if r["completed"]]
    searches = sum(r["searches"] for r in runs)
    return {
        "runs": n,
        "completed": done,
        "completion": round(done / n, 4),
        "completion_95": wilson(done, n),
        "progress": round(sum(r["progress"] for r in runs) / n, 4),
        "rms_mm": round((sum(r["rms_mm"] ** 2 for r in good) / len(good)) ** 0.5, 3) if good else None,
        "max_mm": round(max((r["max_mm"] for r in good), default=0), 2) if good else None,
        "speed_time_s": round(sum(r["time"] for r in good) / len(good), 2) if good else None,
        "junctions": km,
        "recognised": sum(r["recognised"] for r in runs),
        "named": sum(r["named"] for r in runs),
        "false_junctions": sum(r["false_junctions"] for r in runs),
        "searches": searches,
        "found_again": sum(r["found_again"] for r in runs),
        "search_ms_max": max(r["search_ms"] for r in runs),
        "bad_pwm": sum(r["bad_pwm"] for r in runs),
        "hard_reversals": sum(r["hard_reversals"] for r in runs),
    }
