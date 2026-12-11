# Cube Chess Engine

C move-generation and search engine for **cubed chess**: a board made of the six
faces of a Rubik's cube, N by N squares per face. A move is either a normal chess
piece move or a cube layer turn (`R`, `L`, `M3`, `L'`, ...) that moves and
reorients pieces across faces.

This repository is the canonical source for the engine used by the
[`cubed-chess`](https://github.com/FelipeLecot/cubed-chess) platform. The
platform consumes it as a git submodule pinned to a release tag.

## Board variants

`BOARD_SIZE` is a compile-time constant, so one binary is built per variant:

| `BOARD_SIZE` | Board | Start position |
|---|---|---|
| `8` (default) | 8x8x8 | Full set: `RNBKQBNR` + 8 pawns, castling enabled |
| `7` | 7x7x7 | `RNBKQNR` + 7 pawns, one bishop |
| `6` | 6x6x6 | No-bishops variant: `RNQKNR` + 6 pawns |
| `5` | 5x5x5 | Gardner minichess: `RNBQK` + 5 pawns |
| `4` | 4x4x4 | Silverman minichess: `RQKR` + 4 pawns |
| `3` | 3x3x3 | `RNK` back rank plus `NBQ` on the face below it, no pawns |

`2` is not a shipped variant: a knight has no legal move on a 2x2 face, a bishop has
one diagonal square, and a single layer turn relocates half the board, so most start
positions are forced king captures on turn one.

Rules that vary by size:

- Castling exists only at `BOARD_SIZE == 8` (its home squares are the 8x8 start's).
- Pawns have no double step below `BOARD_SIZE == 6`: on a 4x4 or 5x5 face a double
  step from the pawn rank would land on the promotion row.
- 3x3 has no pawns at all: the pawn rank is one square from promotion.

Each size's start position is the image of White's placement under a 180-degree
rotation about the x axis, so the two sides are geometrically symmetric. `smoke.c`
asserts every start is not already decided (no forced king capture at a depth where a
capture would mean the game is over before it begins).

## Build and test

```sh
make build                 # bin/engine_server, BOARD_SIZE=8
make build BOARD_SIZE=6    # 6x6x6 variant
make test                  # compile and run the test runner (BOARD_SIZE=8)
make smoke BOARD_SIZE=3    # start-position smoke test for one size
make smoke-all             # test runner at 8, then smoke 3..8 — what CI runs
make run                   # build and start the HTTP service
```

The test fixtures use 8x8 positions, so `make test` covers the default board. Every
other size is covered by `make smoke`, which parses that size's start position,
generates legal moves, plays a full turn, searches, re-encodes, and runs the
start-position safeguard. Run `make clean` when switching `BOARD_SIZE` in one working
tree.

The code is portable C11 and builds with GCC and Clang. It has no external
dependencies; `vendor/cjson` is the MIT-licensed JSON library.

Docker is the canonical build for deployment:

```sh
docker build -t cube-chess-engine .
docker build -t cube-chess-engine7 --build-arg BOARD_SIZE=7 .
docker run -p 4000:4000 cube-chess-engine
```

## HTTP service

Config is environment-driven: `APP_HOST` (default `0.0.0.0`) and `APP_PORT`
(default `4000`).

| Method | Path | Purpose |
|---|---|---|
| GET | `/health` | Liveness: `{"status":"ok"}` |
| GET | `/ready` | Readiness: identical to `/health` |
| POST | `/legal-moves` | Legal moves for a position |
| POST | `/analyze` | Iterative-deepening search |
| POST | `/stop` | Stop the running search after its current iteration |
| POST | `/apply-move` | Authoritative validate-and-apply |

The request and response JSON contract is in the platform repository at
`docs/engine-contract.md`.

## WebAssembly

`wasm/bindings.c` is the Emscripten adapter. The `cubed-chess` web image builds
both variants from this source (see `apps/web/Dockerfile` in that repository).
The WASM artifact is generated, not committed here.

## Releases and versioning

Released versions are annotated git tags named
`engine-v<major>.<minor>.<patch>`, and the matching version is stored in
`VERSION`. See `CHANGELOG.md` for the history.

A tag is the package boundary: the platform pins the tag through its submodule,
then its CI builds the Docker image and WASM bundle from exactly that commit.

## License

GNU General Public License v3.0, version 3 only (`GPL-3.0-only`). See
[`LICENSE`](LICENSE) for the full text and [`NOTICE`](NOTICE) for the copyright
notice. The bundled `vendor/cjson` library remains MIT.
