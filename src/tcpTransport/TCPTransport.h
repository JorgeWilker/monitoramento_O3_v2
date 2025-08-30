#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>


#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int sock;
} TCPTransport;


struct NetworkContext
{
    void * tcpTransport;
    void * mqttTask;
};

static struct NetworkContext sNetCtx;

struct NetworkContext * tcp_getNetworkContext();
bool    tcpTransport_connect(TCPTransport* t, const char* host, uint16_t port, int ioTimeoutMs);
int32_t tcpTransport_send   (TCPTransport* t, const void* buf, size_t len);
int32_t tcpTransport_recv   (TCPTransport* t, void* buf, size_t len);
void    tcpTransport_close  (TCPTransport* t);


#ifdef __cplusplus
}
#endif
