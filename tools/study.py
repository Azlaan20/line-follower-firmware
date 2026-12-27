"""Settings compared on the development seeds: which steering, which filter, which times."""

import json
import sys

from lfeval import FAMILIES, ROOT, TROUBLES, run_all, summary

N = 40
CASES = {
    "chosen settings": [],
    "half gain": ["kp=46"],
    "double gain": ["kp=186"],
    "with D, 115": ["kd=115"],
    "with D, 230": ["kd=230"],
    "with D, 460": ["kd=460"],
    "no debouncing": ["debounce=1"],
    "debouncing 3": ["debounce=3"],
    "debouncing 8": ["debounce=8"],
    "off-centre check 250 ms": ["off_centre_ms=250"],
    "first sweep 400 ms": ["search_ms=400"],
    "first sweep 800 ms": ["search_ms=800"],
}


def main() -> None:
    cases = {" ".join(a): a for a in [sys.argv[1:]]} if len(sys.argv) > 1 else CASES
    jobs, keys = [], []
    for name, settings in cases.items():
        extra = [x for s in settings for x in ("--set", s)]
        for t in TROUBLES:
            for f in FAMILIES:
                jobs.append(("new", f, t, (1, 1 + N), extra))
                keys.append((name, t))
    runs: dict = {}
    for key, result in zip(keys, run_all(jobs), strict=True):
        runs.setdefault(key, []).extend(result)
    table = {}
    for name, settings in cases.items():
        healthy = [r for t in TROUBLES if not t.startswith("stuck") for r in runs[name, t]]
        s = summary(healthy)
        table[name] = {
            "settings": settings,
            "completion_working_sensors": s["completion"],
            "completion_noise": summary(runs[name, "noise"])["completion"],
            "completion_stuck_on": summary(runs[name, "stuck_on"])["completion"],
            "completion_stuck_off": summary(runs[name, "stuck_off"])["completion"],
            "rms_mm": summary(runs[name, "none"])["rms_mm"],
            "max_mm": summary(runs[name, "none"])["max_mm"],
            "false_junctions": s["false_junctions"],
        }
        print(name.ljust(26), *[f"{v:>8}" for k, v in table[name].items() if k != "settings"])
    if len(sys.argv) == 1:
        (ROOT / "results/study.json").write_text(json.dumps(table, indent=1) + "\n", newline="\n")


if __name__ == "__main__":
    main()
