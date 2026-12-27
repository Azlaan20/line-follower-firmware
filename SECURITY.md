# Security

Please report a problem through "Report a vulnerability" in the Security tab of this repository, not in a public issue.

- The firmware has no radio and takes no commands. The serial port only sends.
- The demo page runs in the browser, loads only its own files and sends nothing.
- `tools/fetch_baseline.py` downloads two files from a fixed commit and checks their SHA-256.
- CodeQL, dependency updates and secret scanning are active. Packages are pinned with checksums, actions with their commit.

**Safety:** this is a program for a small learning robot, not a safety function. Test it with the wheels lifted first.
