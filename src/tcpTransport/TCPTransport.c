// TCPTransport.c  —  BSD sockets sobre lwIP (arch: pico_cyw43_arch_lwip_sys_freertos)

#include "TCPTransport.h"

#include <stdio.h>
#include <errno.h>
#include <string.h>
#include <unistd.h>

// lwIP (RP2040)
#include <lwip/inet.h>
#include <lwip/netdb.h>
#include <lwip/sockets.h>


// -------------------------
// Estado estático do transporte/contexto
// -------------------------







static TCPTransport sTcp = { .sock = -1 };

static struct NetworkContext sNetCtx = {
    .tcpTransport = &sTcp,
    .mqttTask     = NULL
};

struct NetworkContext * tcp_getNetworkContext( void )
{
    return &sNetCtx;
}

// -------------------------
// Utilitário: timeouts
// -------------------------

static void set_nonblocking(int s)
{
    int nb = 1;
#ifdef FIONBIO
    if (lwip_ioctl(s, FIONBIO, &nb) < 0) {
        printf("ioctl(FIONBIO) FAILED errno=%d\n", errno);
    } else {
        printf("socket set to NONBLOCK (ioctl)\n");
    }
#else
    int flags = fcntl(s, F_GETFL, 0);
    if (flags >= 0 && fcntl(s, F_SETFL, flags | O_NONBLOCK) == 0) {
        printf("socket set to NONBLOCK (fcntl)\n");
    } else {
        printf("fcntl(O_NONBLOCK) FAILED errno=%d\n", errno);
    }
#endif
}

static void set_sock_timeout_best_effort(int s, int rcvTimeoutMs, int sndTimeoutMs)
{
    int v = rcvTimeoutMs;
    if (setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &v, sizeof(v)) < 0) {
        printf("WARN: SO_RCVTIMEO errno=%d (seguindo sem timeout)\n", errno);
    }
    v = sndTimeoutMs;
    if (setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &v, sizeof(v)) < 0) {
        printf("WARN: SO_SNDTIMEO errno=%d (seguindo sem timeout)\n", errno);
    }
}

static bool set_sock_timeout(int s, int rcvTimeoutMs, int sndTimeoutMs)
{
    int r1, r2;

    // --- lwIP preferido: INT em milissegundos ---
    int rcv = rcvTimeoutMs;
    r1 = setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &rcv, sizeof(rcv));
    if (r1 < 0) {
        // fallback: timeval (Linux style)
        struct timeval tv;
        tv.tv_sec  = rcvTimeoutMs / 1000;
        tv.tv_usec = (rcvTimeoutMs % 1000) * 1000;
        r1 = setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    }
    if (r1 < 0) {
        printf("setsockopt(SO_RCVTIMEO) FAILED, errno=%d\n", errno);
    }

    int snd = sndTimeoutMs;
    r2 = setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &snd, sizeof(snd));
    if (r2 < 0) {
        // fallback: timeval
        struct timeval tv;
        tv.tv_sec  = sndTimeoutMs / 1000;
        tv.tv_usec = (sndTimeoutMs % 1000) * 1000;
        r2 = setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
    }
    if (r2 < 0) {
        printf("setsockopt(SO_SNDTIMEO) FAILED, errno=%d\n", errno);
    }

    // Se falhou, apenas avisa. Não é fatal para o connect.
    return (r1 == 0 && r2 == 0);
}

// -------------------------
// Conectar (com fast-path IP literal)
// -------------------------
bool tcpTransport_connect( TCPTransport * t, const char * host, uint16_t port, int ioTimeoutMs )
{
    if( !t || !host ) return false;
    t->sock = -1;

    printf("tcpTransport_connect: host=%s port=%u timeout=%dms\n", host, (unsigned)port, ioTimeoutMs);

    // 1) IP literal? (ex.: "192.168.15.6") -> evita DNS
    struct in_addr ip;
    if( inet_aton( host, &ip ) )
    {
        printf("  IPv4 literal detectado: %s\n", inet_ntoa(ip));

        int s = socket( AF_INET, SOCK_STREAM, 0 );
        if( s < 0 ){
            printf("  socket() FAILED, errno=%d\n", errno);
            return false;
        }
        printf("  socket() OK, fd=%d\n", s);

        set_sock_timeout_best_effort(s, ioTimeoutMs, ioTimeoutMs);
        printf("  timeouts configurados\n");

        struct sockaddr_in sa;
        memset( &sa, 0, sizeof sa );
        sa.sin_family      = AF_INET;
        sa.sin_port        = htons( port );
        sa.sin_addr.s_addr = ip.s_addr;

        int cr = connect( s, (struct sockaddr*)&sa, sizeof sa );
        if( cr < 0 ) {  // <-- corrigido: sem '!' antes do connect
            int e = errno;
            printf("  connect(IP) FAILED, errno=%d\n", e);
            close( s );
            return false;
        }

        printf("  connect(IP) OK\n");
        set_nonblocking(s);
        t->sock = s;
        return true;
    }

    // 2) Hostname -> resolve via DNS
    struct addrinfo hints, *res = NULL;
    memset( &hints, 0, sizeof hints );
    hints.ai_family   = AF_INET;
    hints.ai_socktype = SOCK_STREAM;

    char portstr[8];
    snprintf( portstr, sizeof portstr, "%u", (unsigned)port );

    int gai = getaddrinfo( host, portstr, &hints, &res );
    printf("  getaddrinfo(%s:%s) -> %d\n", host, portstr, gai);
    if( gai != 0 || !res ) {
        printf("  getaddrinfo FAILED\n");
        return false;
    }

    // (opcional) log do primeiro endereço resolvido
    struct sockaddr_in *sin = (struct sockaddr_in *) res->ai_addr;
    printf("  resolved IPv4: %s\n", inet_ntoa(sin->sin_addr));

    int s = socket( res->ai_family, res->ai_socktype, 0 );
    if( s < 0 ) {
        printf("  socket() FAILED, errno=%d\n", errno );
        freeaddrinfo( res );
        return false;
    }
    printf("  socket() OK, fd=%d\n", s);

    if( !set_sock_timeout( s, ioTimeoutMs, ioTimeoutMs ) ) {
        printf("  setsockopt(SO_RCVTIMEO/SO_SNDTIMEO) FAILED, errno=%d\n", errno );
        close( s );
        freeaddrinfo( res );
        return false;
    }
    printf("  timeouts configurados\n");

    int cr = connect( s, res->ai_addr, res->ai_addrlen );
    if( cr < 0 ) {
        int e = errno;
        printf("  connect(DNS) FAILED, errno=%d\n", e );
        close( s );
        freeaddrinfo( res );
        return false;
    }

    freeaddrinfo( res );
    printf("  connect(DNS) OK\n");
    set_nonblocking(s);
    t->sock = s;
    return true;
}

// -------------------------
// Envio/Recepção/Fechamento
// -------------------------
int32_t tcpTransport_send(TCPTransport* t, const void* buf, size_t len)
{
    if (!t || t->sock < 0) return -1;
    int r = send(t->sock, buf, len, 0);
    if (r < 0) {
        int e = errno;
        if (e == EWOULDBLOCK || e == EAGAIN) return 0; // sem espaço agora
        printf("tcpTransport_send: errno=%d\n", e);
        return -1;
    }
    return r;
}

int32_t tcpTransport_recv(TCPTransport* t, void* buf, size_t len)
{
    if (!t || t->sock < 0) return -1;

    int r = recv(t->sock, buf, len, 0);
    if (r > 0) return r;

    if (r == 0) {
        // 0 = peer fechou a conexão
        printf("tcpTransport_recv: peer closed\n");
        return -1;
    }

    // r < 0
    int e = errno;
    // Em alguns ports do lwIP, para socket non-blocking sem dados, errno pode ficar 0.
    if (e == 0 || e == EWOULDBLOCK || e == EAGAIN || e == ETIMEDOUT) {
        // Sem dados agora — deixe o coreMQTT tentar novamente.
        // printf("tcpTransport_recv: no data (e=%d)\n", e); // log opcional
        return 0;
    }

    printf("tcpTransport_recv: errno=%d\n", e);
    return -1; // erro real
}


void tcpTransport_close( TCPTransport * t )
{
    if( t && t->sock >= 0 ) {
        close( t->sock );
        t->sock = -1;
    }
}
