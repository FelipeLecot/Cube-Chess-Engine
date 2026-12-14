# Changelog

All notable changes to the engine are recorded here. Releases use annotated git
tags named `engine-v<major>.<minor>.<patch>` and follow semantic versioning for
the engine's public surface (cube-turn notation, the HTTP JSON contract, and the
C API used by the WebAssembly bindings).

## engine-v1.4.0

### Added

- `searchRequestStop()` core API: asks the running search to stop after the
  iteration in flight. The first iteration always completes.

### Changed

- The HTTP/JSON service, its `/stop` endpoint, Dockerfile, WASM bindings and
  adapter tests moved to `cubed-chess/apps/engine`, which pins this repository as
  its `upstream/` submodule. This repository is the C core only.

## engine-v1.3.0

### Added

- Board sizes 3, 4, 5 and 7 alongside the existing 6 and 8. The engine was already
  size-parametric in most places; the changes below are what was actually size-specific.
  The 2x2 board is deliberately not supported as a variant: a knight has no legal move
  on a 2x2 face, a bishop has one diagonal square, and one layer turn relocates half of
  all 24 squares, so most start positions are forced king captures on turn one.
- `smoke.c` — a per-size start-position test (`make smoke BOARD_SIZE=<n>`), covering
  parse, move generation, a full turn, search, re-encoding, and a start-position
  safeguard: the start must not show a forced king capture for either side at that
  size's `START_SAFEGUARD_DEPTH` (6 for 3-6, 5 for 7 and 8, where depth 6 exceeds a
  CI-friendly run time). Replaces `smoke6.c`. `make smoke-all` runs every size and is
  what CI now runs.
- `clearTranspositionTable()` in `tt.c`/`tt.h`. The table keeps entries across
  `performSearch` calls by design, which changes move ordering for an unrelated later
  search — the same cold safeguard search costs 5s or 400s depending on what ran before
  it. Tests that need a reproducible search clear the table first.

### Changed

- Pawns no longer have a double step below `BOARD_SIZE == 6`. On a 4x4 or 5x5 face a
  double step from the pawn rank would land on the promotion row, which is a free
  promotion rather than an opening move.
- The castling path helper is compiled only at `BOARD_SIZE == 8`, matching the existing
  "castling is disabled on other sizes" guard, and removing an unused-function warning
  from every other size's build.

## engine-v1.2.0

### Added

- The en-passant token in the position string may carry a facing marker after the
  square (`Fe3^`). It is the facing of the pawn that double-stepped, and the
  engine always writes it. Strings without the marker still parse.
- `CubeBoard.hasEnPassantFacing` / `enPassantFacing`, part of the Zobrist hash.

### Fixed

- On a cube two enemy pawns could both match the en-passant victim (for example
  two pawns with perpendicular facings next to the target). With the marker the
  capture removes exactly the pawn that double-stepped. Without it the engine
  keeps the engine-v1.1.1 search.

## engine-v1.1.1

### Fixed

- A pawn facing -row (Black's start facing) never set an en-passant target
  after a double step, because the distance check tested `to.row - from.row`
  twice. Black's double steps can now be captured en passant.
- En passant was detected by a column change alone. A pawn facing along
  columns changes its column on every push, and its en-passant capture cleared
  the square beside it instead of the pawn that double-stepped. A capture now
  needs a diagonal move onto the en-passant target, and the removed pawn is the
  one that double-stepped through the target.

## engine-v1.1.0

Relicense the engine from MIT to GNU GPL version 3 only (`GPL-3.0-only`).

## engine-v1.0.0

First tagged engine release.

- Cubed chess on six 8x8 faces, including cube layer turns and their interaction
  with castling, en passant, promotion, and pawn direction.
- Capture-the-king game end, as used by the platform.
- `BOARD_SIZE=6` build for the 6x6x6 no-bishops variant.
- HTTP service with `/legal-moves`, `/analyze`, and `/apply-move`.
- WebAssembly bindings for browser move validation and bot play.
- Quiescence search, PVS, aspiration windows, incremental derived state, and a
  transposition table.
