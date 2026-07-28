FROM alpine:3.20 AS builder
RUN apk add --no-cache build-base
WORKDIR /app
COPY Makefile ./
COPY src ./src
COPY vendor ./vendor
RUN make build

FROM alpine:3.20 AS runtime
WORKDIR /app
COPY --from=builder /app/bin/engine_server /app/engine_server

ENV APP_HOST=0.0.0.0
ENV APP_PORT=4000
EXPOSE 4000
CMD ["/app/engine_server"]
