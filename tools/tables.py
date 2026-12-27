"""Writes the tables of docs/RESULTS.md from the stored results. With --check it only compares."""

import json
import sys

from lfeval import FAMILIES, ROOT

NAMES = {
    "none": "no fault",
    "gaps": "gaps in the line",
    "noise": "noise",
    "drift": "drifting sensors",
    "dirt": "dirt",
    "dropouts": "missing samples",
    "jitter": "busy main loop",
    "push": "push off the line",
    "stuck_on": "sensor stuck on",
    "stuck_off": "sensor dead",
}
STOPS = {"line_ends": "line ends", "sensor_dead": "no sensor data", "hang": "main loop held up for 150 ms"}


def table(head: list[str], rows: list[list[str]]) -> str:
    return "\n".join("| " + " | ".join(r) + " |" for r in [head, ["---"] * len(head), *rows])


def main() -> int:
    first, second = (json.loads((ROOT / f"results/heldout_{n}.json").read_text()) for n in (1, 2))
    mark = lambda c: f"{c['value']:g}" if c["met"] else f"**{c['value']:g}, missed**"  # noqa: E731
    share = lambda c, t, f: f"{100 * second['table'][c][t][f]['completion']:.1f}"  # noqa: E731
    parts = {
        "limits": table(
            ["", "Measured", "Limit", "1.0", "1.1"],
            [[a["id"], a["what"], a["limit"].replace(">=", "≥").replace("<=", "≤"), mark(a), mark(b)] for a, b in zip(first["criteria"], second["criteria"])],
        ),
        "completed": table(
            ["Condition", *FAMILIES, "2023: straight", "curves", "course"],
            [[label, *(share("new", t, f) for f in FAMILIES), *(share("left", t, f) for f in ("straight", "curves", "course"))] for t, label in NAMES.items()],
        ),
        "stops": table(
            ["Condition", "Runs stopped", "Time until the motors are off, median", "Longest"],
            [
                [label, f"{s['stopped']} of {s['runs']}", f"{s['stop_ms_median']:g} ms", f"{s['stop_ms_max']} ms"]
                for t, label in STOPS.items()
                for s in [second["stops"]["new"][t]]
            ],
        ),
    }
    path = ROOT / "docs/RESULTS.md"
    old = text = path.read_text(encoding="utf8")
    for key, body in parts.items():
        start, end = f"<!-- {key} -->\n\n", f"\n\n<!-- end {key} -->"
        a, b = text.index(start) + len(start), text.index(end)
        text = text[:a] + body + text[b:]
    if "--check" in sys.argv:
        return int(text != old)
    path.write_text(text, encoding="utf8", newline="\n")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
