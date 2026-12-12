# build/

Intermediate build output, created by `make`. Everything in this folder except
this note is ignored by git and removed by `make clean`.

| Folder | Made by |
|---|---|
| `arm/` | `make` / `make release` (objects and `.elf` for the calculator) |
| `debug/` | `make debug` (calculator build with run-time checks) |
| `host/`, `host-sdl/` | `make host` (PC builds) |
| `tests/` | `make test` |
| `tools/`, `tour/` | `make tour` (screenshots as `.ppm`) |
| `armv5/` | `make test-arm` / `make tour-arm` (emulated ARM926) |

The finished calculator program goes to `dist/RetroGridiron32.tns`.
