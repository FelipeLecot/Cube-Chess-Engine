#ifndef CONFIG_H
#define CONFIG_H

typedef struct {
    char host[64];
    int port;
} EngineConfig;

EngineConfig loadConfigFromEnv(void);

#endif
