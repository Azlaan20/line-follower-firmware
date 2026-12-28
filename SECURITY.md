# Security

Please report a problem through "Report a vulnerability" in the Security tab of this repository, not in a public issue.

- The firmware has no radio and takes no commands. The serial port only sends.
- The demo page runs in the browser, loads only its own files and sends nothing.
- `tools/fetch_baseline.py` downloads two files from a fixed commit and checks their SHA-256.
- CodeQL, dependency updates and secret scanning are active. Packages are pinned with checksums, actions with their commit.
- **Known exception:** CVE-2026-137940, a crash in the module ImageMath of Pillow 13.0.0. The fix is merged and planned for Pillow 13.1.0 (2 January 2027), which was not released on 28 December 2026. Pillow comes with matplotlib, which only the figure script on a developer's computer uses. That script opens no foreign images. CI audits the packages, ignores only this number and fails if a Python file here mentions the module.

**Safety:** this is a program for a small learning robot, not a safety function. Test it with the wheels lifted first.
