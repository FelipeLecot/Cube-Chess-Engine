FROM alpine:3.20 AS builder
RUN apk add --no-cache build-base
WORKDIR /app
# One binary per board size (see Makefile's BOARD_SIZE): default 8 (classic board);
# pass BOARD_SIZE=<3|4|5|6|7> for the other cube variants (the platform's
# cubed-chess-engine<N> images each pass one).
ARG BOARD_SIZE=8
COPY Makefile ./
COPY src ./src
COPY vendor ./vendor
RUN make build BOARD_SIZE=${BOARD_SIZE}

FROM alpine:3.20 AS runtime
WORKDIR /app
COPY --from=builder /app/bin/engine_server /app/engine_server

ENV APP_HOST=0.0.0.0
ENV APP_PORT=4000
EXPOSE 4000
CMD ["/app/engine_server"]
