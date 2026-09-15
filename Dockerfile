FROM alpine:3.20 AS builder
RUN apk add --no-cache build-base
WORKDIR /app
# One binary per board size (see Makefile's BOARD_SIZE): default 8 (classic board);
# the compose engine6 service / CI's cubed-chess-engine6 build pass BOARD_SIZE=6.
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
