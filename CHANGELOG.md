# Changelog

All notable changes to the engine are recorded here. Releases use annotated git
tags named `engine-v<major>.<minor>.<patch>` and follow semantic versioning for
the engine's public surface (cube-turn notation, the HTTP JSON contract, and the
C API used by the WebAssembly bindings).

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
