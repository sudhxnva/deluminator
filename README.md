# Deluminator

The Deluminator is an ESP32 wand that aims at lamps using infrared. It sends
three NEC-timed discovery frames with a session ID. Lamps that decode a frame
reply over ESP-NOW. The wand counts each lamp once within a 750 ms window and
reports no target, one target, or an ambiguous target.

Develop the integrated firmware against the [XIAO ESP32-S3 bench setup](bench/SETUP.md)
and its four lamp prototypes. See the [project context](docs/PROJECT.md) for
integration guidance and test status. The [final perfboard plan](hardware/final-perfboard-plan.md)
is provisional.

## Quick start

From the project root, run `make` for the command list.

| Task | Command or guide |
|---|---|
| Run the host tests using Python 3 and a C++ compiler | `make test` |
| Build the two default ESP32 prototype targets using PlatformIO Core | `make build` |
| Compile an individual sketch with Arduino CLI | `make bench-compile SKETCH=IRBasic` |
| Open the XIAO wand dashboard with `uv` and pyserial | `make bench-dashboard` or [Open IR Monitor.command](scripts/Open%20IR%20Monitor.command) on macOS |
| Upload to a bench board and run a physical check | [Bench guide](bench/README.md) |
| Use the earlier classic ESP32 wand and C3 lamp | [PlatformIO prototype guide](docs/legacy-platformio.md) |

If a tool is installed outside `PATH`, pass its executable with `PIO=…`,
`ARDUINO_CLI=…`, or `CXX=…`. On macOS, a selected Xcode installation can block
`make` until its license is accepted. With standalone Command Line Tools installed,
select them for a single invocation using
`DEVELOPER_DIR=/Library/Developer/CommandLineTools make`.

## Where things live

| Path | Contents |
|---|---|
| `platformio.ini`, `src/`, `include/` | Firmware build profiles, PlatformIO entry point and configuration |
| [`bench/`](bench/README.md) | Standalone Arduino sketches, wiring, reports and selected evidence |
| `scripts/` | Serial observer, browser dashboard and macOS launcher |
| `tests/` | Host-side protocol and Python tests |
| [`docs/PROJECT.md`](docs/PROJECT.md), [`AGENTS.md`](AGENTS.md) | Project context, integration notes and contributor instructions |
| [`hardware/`](hardware/README.md) | Final perfboard plan and local design archive |
| `artifacts/` | Local output and backups, ignored by Git. New serial logs go to `artifacts/bench/runs/`. |
