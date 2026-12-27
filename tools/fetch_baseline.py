"""Loads the two sketches from 2023 at a fixed commit and checks them. They are not copied into this repository."""

import hashlib
import pathlib
import sys
import urllib.request

COMMIT = "205a7c63747945d915043028d044863cef54867a"
BASE = f"https://raw.githubusercontent.com/Azlaan20/Arduino_Self_Driving_Car/{COMMIT}/Github%20Code/"
FILES = {
    "Left_Track_Code.ino": "91d7c20b7e7613f9ef9e0cf2f92b953f454f101924f19d77557c5334925abe89",
    "Right_Track_Code.ino": "717e7bc2791c7b9d7d5db9cb4eb61233c501791118596d9efbc23b8568e2c6a0",
}


def main() -> int:
    out = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else "build/baseline")
    out.mkdir(parents=True, exist_ok=True)
    for name, digest in FILES.items():
        target = out / name
        if not target.exists():
            folder = name.removesuffix(".ino")
            with urllib.request.urlopen(f"{BASE}{folder}/{name}", timeout=30) as r:
                target.write_bytes(r.read())
        if hashlib.sha256(target.read_bytes()).hexdigest() != digest:
            target.unlink()
            print(f"{name}: wrong checksum", file=sys.stderr)
            return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
