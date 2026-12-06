# Changelog

All notable changes to the engine are recorded here. Releases use annotated git
tags named `engine-v<major>.<minor>.<patch>` and follow semantic versioning for
the engine's public surface (cube-turn notation, the HTTP JSON contract, and the
C API used by the WebAssembly bindings).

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
