"""Compares a repeated evaluation with the stored one.

The simulation has to be identical. The Arduino tools build a program that differs by a few bytes between
operating systems, so size, stack and time on the emulated chip may differ by 1 %.
"""

import json
import sys

CHIP = {"F18", "F19", "F20", "F21", "F23"}


def main(new: str, stored: str) -> int:
    a, b = (json.load(open(p, encoding="utf8")) for p in (new, stored))
    wrong = [k for k in b if k not in ("chip", "criteria") and a.get(k) != b[k]]
    for x, y in zip(a["criteria"], b["criteria"]):
        close = abs(x["value"] - y["value"]) <= 0.01 * abs(y["value"]) if y["id"] in CHIP else x["value"] == y["value"]
        if not close or x["met"] != y["met"] or x["limit"] != y["limit"]:
            wrong.append(f"{y['id']}: {x['value']} instead of {y['value']}")
        elif x["value"] != y["value"]:
            print(f"{y['id']}: {x['value']}, stored {y['value']}")
    if len(a["criteria"]) != len(b["criteria"]):
        wrong.append("criteria")
    print("different: " + ", ".join(wrong) if wrong else "same result")
    return bool(wrong)


if __name__ == "__main__":
    raise SystemExit(main(*sys.argv[1:3]))
