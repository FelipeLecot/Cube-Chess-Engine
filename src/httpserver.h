#ifndef HTTPSERVER_H
#define HTTPSERVER_H

#define HTTP_MAX_BODY 16384

typedef struct {
    char method[8];
    char path[256];
    char body[HTTP_MAX_BODY];
} HttpRequest;

typedef struct {
    int statusCode;
    char body[HTTP_MAX_BODY];
} HttpResponse;

typedef void (*RouteHandler)(const HttpRequest *req, HttpResponse *res);

typedef struct {
    const char *method;
    const char *path;
    RouteHandler handler;
} Route;

/* Minimal single-threaded HTTP/1.1 server: read one request, dispatch by exact
 * method+path match, write one response, close the connection. No keep-alive, no
 * chunked transfer, no streaming — deliberately just enough for a handful of small
 * JSON routes and k8s httpGet probes. Blocks forever serving connections. */
int runHttpServer(const char *host, int port, const Route *routes, int routeCount);

#endif
