# Reproducibility

Tested on Ubuntu 24.04 (CI) and Windows 11. You need Python 3.11 or newer, CMake, Ninja, GCC, Node 22 and arduino-cli 1.6.1.

```bash
python tools/fetch_baseline.py                       # the two sketches from 2023, checked by SHA-256
cmake -S . -B build/cmake -G Ninja -DBASELINE=ON
cmake --build build/cmake
ctest --test-dir build/cmake --output-on-failure

arduino-cli core install arduino:avr@1.8.8
arduino-cli compile -b arduino:avr:uno --library lib/linecore --output-dir build/avr firmware/line_follower
arduino-cli compile -b arduino:avr:uno --library lib/linecore --output-dir build/avr_hang \
  --build-property "compiler.cpp.extra_flags=-DLF_TEST_HANG" firmware/line_follower
npm ci --prefix emulation
```

Repeat the second held-out run, about one minute on a laptop:

```bash
python tools/freeze.py                               # the frozen files are unchanged
python tools/evaluate.py 182a692efa91a04515e6da81b9e60a22bca5837b --out out/again.json
python tools/compare.py out/again.json results/heldout_2.json
```

- All 36,400 simulated runs have to give the same numbers on every computer. CI checks this for every change. The last digit of an average can differ, because Python 3.12 adds up decimals in a more exact way than 3.11.
- The Arduino tools build a slightly different program on each system: 10,444 bytes on Windows, 10,440 on Linux. Size, stack and time on the emulated chip may therefore differ by up to 1 %.
- Repeating a run confirms the stored result. It is not a new held-out test.
- The first run belongs to version 1.0: check out commit `c94151d052f850e1529d6d00e1bf4b52b402641e` and use its hash. Build it with GCC, because its simulator depends on the compiler.

One run with its path: `build/cmake/lfsim --family course --trouble push --seeds 5:6 --trace`

**Figures and demo page**

```bash
pip install --require-hashes -r requirements.txt
python tools/figures.py
python tools/build_demo.py --old                     # site/robot.wasm and site/old.json
python -m http.server -d site
```
