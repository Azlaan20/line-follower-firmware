"""Compares a repeated evaluation with the stored one.

The simulation has to be identical. Averages may differ by one step of the last digit, because Python 3.12
adds up decimals in a more exact way than 3.11. The Arduino tools build a program that differs by a few bytes between
operating systems, so size, stack and time on the emulated chip may differ by 1 %.
"""

import json
import sys

CHIP = {"F18", "F19", "F20", "F21", "F23"}


def places(a, b, at: str = "") -> list[str]:
    """Where two results differ."""
    if isinstance(a, dict) and isinstance(b, dict) and a.keys() == b.keys():
        return [p for k in b for p in places(a[k], b[k], f"{at}/{k}")]
    if isinstance(a, float) and isinstance(b, float):  # one step of the last digit, see above
        last = max(len(str(v).partition(".")[2]) for v in (a, b))
        return [] if abs(a - b) < 1.01 * 10**-last else [f"{at}: {a} instead of {b}"]
    return [] if a == b else [f"{at}: {str(a)[:80]} instead of {str(b)[:80]}"]


def main(new: str, stored: str) -> int:
    a, b = (json.load(open(p, encoding="utf8")) for p in (new, stored))
    wrong = [p for k in b if k not in ("chip", "criteria") for p in places(a.get(k), b[k], k)]
    for x, y in zip(a["criteria"], b["criteria"]):
        close = abs(x["value"] - y["value"]) <= 0.01 * abs(y["value"]) if y["id"] in CHIP else not places(x["value"], y["value"])
        if not close or x["met"] != y["met"] or x["limit"] != y["limit"]:
            wrong.append(f"{y['id']}: {x['value']} instead of {y['value']}")
        elif x["value"] != y["value"]:
            print(f"{y['id']}: {x['value']}, stored {y['value']}")
    if len(a["criteria"]) != len(b["criteria"]):
        wrong.append("criteria")
    print(f"{len(wrong)} different:", *wrong[:20], sep="\n") if wrong else print("same result")
    return bool(wrong)


if __name__ == "__main__":
    raise SystemExit(main(*sys.argv[1:3]))
