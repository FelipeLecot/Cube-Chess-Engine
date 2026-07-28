#include "httpserver.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define RECV_BUF_SIZE 8192

static const char *statusText(int statusCode) {
    switch (statusCode) {
        case 200: return "OK";
        case 404: return "Not Found";
        case 503: return "Service Unavailable";
        default: return "Internal Server Error";
    }
}

static void parseRequest(const char *raw, HttpRequest *req) {
    memset(req, 0, sizeof(*req));
    sscanf(raw, "%7s %255s", req->method, req->path);

    const char *headerEnd = strstr(raw, "\r\n\r\n");
    if (headerEnd) {
        const char *body = headerEnd + 4;
        strncpy(req->body, body, sizeof(req->body) - 1);
    }
}

static void writeResponse(int clientFd, const HttpResponse *res) {
    char header[256];
    int headerLen = snprintf(
        header, sizeof(header),
        "HTTP/1.1 %d %s\r\nContent-Type: application/json\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n",
        res->statusCode, statusText(res->statusCode), strlen(res->body));
    send(clientFd, header, (size_t)headerLen, 0);
    send(clientFd, res->body, strlen(res->body), 0);
}

static void handleConnection(int clientFd, const Route *routes, int routeCount) {
    char buf[RECV_BUF_SIZE];
    ssize_t n = recv(clientFd, buf, sizeof(buf) - 1, 0);
    if (n <= 0) return;
    buf[n] = '\0';

    HttpRequest req;
    parseRequest(buf, &req);

    HttpResponse res;
    res.statusCode = 404;
    snprintf(res.body, sizeof(res.body), "{\"error\":\"not found\"}");

    for (int i = 0; i < routeCount; i++) {
        if (strcmp(req.method, routes[i].method) == 0 && strcmp(req.path, routes[i].path) == 0) {
            routes[i].handler(&req, &res);
            break;
        }
    }

    writeResponse(clientFd, &res);
}

int runHttpServer(const char *host, int port, const Route *routes, int routeCount) {
    int serverFd = socket(AF_INET, SOCK_STREAM, 0);
    if (serverFd < 0) {
        perror("socket");
        return 1;
    }

    int opt = 1;
    setsockopt(serverFd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons((uint16_t)port);
    if (inet_pton(AF_INET, host, &addr.sin_addr) != 1) {
        addr.sin_addr.s_addr = INADDR_ANY;
    }

    if (bind(serverFd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind");
        close(serverFd);
        return 1;
    }

    if (listen(serverFd, 16) < 0) {
        perror("listen");
        close(serverFd);
        return 1;
    }

    printf("cubed-chess engine listening on %s:%d\n", host, port);
    fflush(stdout);

    for (;;) {
        int clientFd = accept(serverFd, NULL, NULL);
        if (clientFd < 0) continue;
        handleConnection(clientFd, routes, routeCount);
        close(clientFd);
    }
}
