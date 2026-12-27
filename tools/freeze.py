"""Checks that the frozen files are unchanged. `--write` makes a new freeze, which starts a new protocol."""

import hashlib
import json
import sys

from lfeval import ROOT

PARTS = ["lib/linecore/src", "firmware/line_follower", "sim", "baseline", "emulation/emulate.mjs", "emulation/io.cpp",
         "configs/criteria.json", "tools/evaluate.py", "tools/lfeval.py", "tools/fetch_baseline.py"]  # fmt: skip
FILE = ROOT / "configs/freeze.json"


def digests() -> dict[str, str]:
    files = [f for p in PARTS for f in ([ROOT / p] if (ROOT / p).is_file() else sorted((ROOT / p).rglob("*"))) if f.is_file()]
    return {f.relative_to(ROOT).as_posix(): hashlib.sha256(f.read_bytes()).hexdigest() for f in files}


if __name__ == "__main__":
    now = digests()
    if "--write" in sys.argv:
        FILE.write_text(json.dumps(now, indent=1) + "\n", newline="\n")
    old = json.loads(FILE.read_text())
    changed = sorted(k for k in now.keys() | old.keys() if now.get(k) != old.get(k))
    print("changed since the freeze: " + ", ".join(changed) if changed else f"{len(now)} frozen files unchanged")
    raise SystemExit(bool(changed))
