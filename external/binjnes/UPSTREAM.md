# binjnes core subset

- Upstream: https://github.com/binji/binjnes
- Pinned revision: `e2f5871a28ff189daa82b70be9324a42e2aaf9fd`
- License: MIT; preserve the accompanying `LICENSE` when redistributing.
- Only core source dependencies are vendored. Upstream Sokol/cimgui frontend,
  platform threading, command-line tools and test ROM submodules are excluded.

PixelLink compiles these files as C11, behind its private C bridge and the public
`PixelLink::NES::NESCore` adapter. No upstream CPU dispatch changes are made.

Local integration changes in `emulator.c` / `emulator.h`:

1. `emulator_new_from_cart` accepts metadata validated by PixelLink's strict
   iNES/NES 2.0 reader, avoiding upstream's permissive legacy header parser and
   implicit ROM-database overrides. ROM data remains owned by the C++ adapter.
2. Guard a failed emulator allocation and release the allocated audio buffer
   when deleting an emulator, including failed initialization.
3. Check PPU step-table allocation and propagate initialization failure.

Upstream supports more boards than this integration currently exposes. PixelLink
accepts mappers 0, 1, 2, 3, 4, 7 and 23 and validates size, region, RAM and
submapper limits before invoking the core. See `docs/nes.md` for exact scope.
