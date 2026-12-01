# Cube Chess Engine

C move-generation and search engine for **cubed chess**: a board made of the six
faces of a Rubik's cube, eight by eight squares per face. A move is either a
normal chess piece move or a cube layer turn (`R`, `L`, `M3`, `L'`, ...) that
moves and reorients pieces across faces.

This repository is the canonical source for the engine used by the
[`cubed-chess`](https://github.com/FelipeLecot/cubed-chess) platform. The
platform consumes it as a git submodule pinned to a release tag.

## Board variants

`BOARD_SIZE` is a compile-time constant, so one binary is built per variant:

| `BOARD_SIZE` | Board | Notes |
|---|---|---|
| `8` (default) | 8x8x8 | Classic cubed chess with bishops |
| `6` | 6x6x6 | No-bishops variant, also used for 6-rank positions |

## Build and test

```sh
make build                 # bin/engine_server, BOARD_SIZE=8
make build BOARD_SIZE=6    # 6x6x6 variant
make test                  # compile and run the test runner
make run                   # build and start the HTTP service
```

The test fixtures use 8x8 positions, so `make test` covers the default board. The
6x6x6 variant is compile-checked by CI and built in a fresh container by the
platform. Run `make clean` when switching `BOARD_SIZE` in one working tree.

The code is portable C11 and builds with GCC and Clang. It has no external
dependencies; `vendor/cjson` is the MIT-licensed JSON library.

Docker is the canonical build for deployment:

```sh
docker build -t cube-chess-engine .
docker build -t cube-chess-engine6 --build-arg BOARD_SIZE=6 .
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
