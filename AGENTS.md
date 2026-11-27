# Agent instructions

- Start with [README.md](README.md) for commands and [docs/PROJECT.md](docs/PROJECT.md)
  for status and decisions. Target the tested [bench setup](bench/SETUP.md) for
  firmware integration. Confirm the board, labeled pad, raw GPIO and current
  wiring before uploading.
- Keep stand-alone sketches under `bench/<Sketch>/<Sketch>.ino`. The PlatformIO
  IR prototype and Arduino IRBasic sketch share code. Check both entry points
  when changing shared behavior or the wire format.
- Run `make test` for software changes and compile the affected firmware. Record
  which board, firmware and wiring you actually exercised when reporting physical tests.
- Keep raw captures in `artifacts/bench/runs/`. When a report needs a source
  capture, put the relevant evidence under `bench/results/evidence/` and link it.
- Update [docs/PROJECT.md](docs/PROJECT.md) when work changes a durable decision,
  catches a reproducible failure or resolves a known unknown. Include the reason,
  applicable hardware or settings, verification, and a link to the source.
  Put full test procedures and dated observations in [bench/results/](bench/results/README.md).
- See [hardware/README.md](hardware/README.md) for the provisional perfboard plan
  and archived drawings. Keep existing KiCad sources and their local libraries together.
