"""Compiles the demo to WebAssembly with Zig (pip install ziglang==0.17.1) and stores the old sketch's runs."""

import json
import subprocess
import sys

from lfeval import FAMILIES, ROOT, run

EXPORTS = ["start", "run", "status", "ink_data", "ink_size", "dirt_data", "dirt_size"]


def main() -> None:
    sources = [str(p) for d in ("lib/linecore/src", "demo") for p in sorted((ROOT / d).glob("*.cpp"))]
    sources += [str(ROOT / "sim/track.cpp"), str(ROOT / "sim/world.cpp")]
    out = ROOT / "site/robot.wasm"
    cmd = [sys.executable, "-m", "ziglang", "c++", "-target", "wasm32-wasi", "-mexec-model=reactor", "-std=c++14", "-Os", "-s"]
    cmd += ["-ffp-contract=off", "-fno-exceptions", f"-I{ROOT / 'lib/linecore/src'}", f"-I{ROOT / 'sim'}", *sources, "-o", str(out)]
    subprocess.run([*cmd, *(f"-Wl,--export={e}" for e in EXPORTS)], check=True)
    print(f"{out.name}: {out.stat().st_size} bytes")
    if "--old" in sys.argv:  # needs the simulator with the sketch from 2023
        runs = {}
        for f in FAMILIES:
            for r in run("left", f, "none", (1, 4), ["--trace"]):
                path = [[round(s[1], 3), round(s[2], 3)] for s in r["trace"][::5]]
                runs[f"{f}-{r['seed']}"] = {"completed": r["completed"], "path": path[:400]}
        (ROOT / "site/old.json").write_text(json.dumps(runs, separators=(",", ":")) + "\n", newline="\n")


if __name__ == "__main__":
    main()
