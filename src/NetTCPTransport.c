// NetTCPTransport.c (RP2040 + lwIP) — BLOQUEANTE com timeout de 2s
#include "NetTCPTransport.h"
#include <errno.h>
#include <string.h>
#include <pico/stdlib.h>
#include "FreeRTOS.h"
#include "semphr.h"
#include <lwip/sockets.h>
#include <lwip/dns.h>
#include <lwip/ip4_addr.h>

#define TCP_RECV_TIMEOUT_MS 2000
#define TCP_SEND_TIMEOUT_MS 2000
#ifndef TCP_TRANSPORT_WAIT
#define TCP_TRANSPORT_WAIT  pdMS_TO_TICKS(5000)
#endif

static int _xSock = -1;
static uint16_t _xPort = 80;
static ip_addr_t _xHost;
static char _xHostName[80];
static SemaphoreHandle_t _xHostDNSFound = NULL;

static bool set_socket_timeouts(int fd, int recv_ms, int send_ms){
    struct timeval tv;
    tv.tv_sec=recv_ms/1000; tv.tv_usec=(recv_ms%1000)*1000;
    lwip_setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    tv.tv_sec=send_ms/1000; tv.tv_usec=(send_ms%1000)*1000;
    lwip_setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
#ifdef SO_KEEPALIVE
    int yes=1; lwip_setsockopt(fd, SOL_SOCKET, SO_KEEPALIVE, &yes, sizeof(yes));
#endif
    return true;
}

static bool _transConnect(void){
    struct sockaddr_in sa; memset(&sa,0,sizeof(sa));
    _xSock = lwip_socket(AF_INET, SOCK_STREAM, 0);
    if(_xSock<0){ LogError(("socket errno=%d", errno)); return false; }
    sa.sin_family = AF_INET;
    sa.sin_port   = htons(_xPort);
    sa.sin_addr.s_addr = ip4_addr_get_u32(ip_2_ip4(&_xHost));
    if(lwip_connect(_xSock, (struct sockaddr*)&sa, sizeof(sa))<0){
        LogError(("connect %s:%u errno=%d", ipaddr_ntoa(&_xHost), (unsigned)_xPort, errno));
        lwip_close(_xSock); _xSock=-1; return false;
    }
    /* IMPORTANTE: NÃO usar FIONBIO; deixe BLOQUEANTE com timeout */
    set_socket_timeouts(_xSock, TCP_RECV_TIMEOUT_MS, TCP_SEND_TIMEOUT_MS);
    LogInfo(("TCP connected to %s:%u", ipaddr_ntoa(&_xHost), (unsigned)_xPort));
    return true;
}

static void _dnsCB(const char *name, const ip_addr_t *ipaddr, void *arg){
    (void)name; (void)arg;
    if(ipaddr){ memcpy(&_xHost, ipaddr, sizeof(_xHost)); if(_xHostDNSFound) xSemaphoreGive(_xHostDNSFound); }
}

void tcp_setup(void){
    if(!_xHostDNSFound){ _xHostDNSFound = xSemaphoreCreateBinary(); configASSERT(_xHostDNSFound); }
}

void tcp_destruct(void){
    if(_xSock>=0){ lwip_close(_xSock); _xSock=-1; }
    if(_xHostDNSFound){ vSemaphoreDelete(_xHostDNSFound); _xHostDNSFound=NULL; }
}

bool tcp_transConnect(const char *host, uint16_t port){
    if(!host||!*host) return false;
    strncpy(_xHostName, host, sizeof(_xHostName)-1); _xHostName[sizeof(_xHostName)-1]='\0';
    _xPort = port;
    while(xSemaphoreTake(_xHostDNSFound, 0)==pdTRUE){} /* drenar semáforo */
    err_t r = dns_gethostbyname(_xHostName, &_xHost, _dnsCB, NULL);
    if(r==ERR_INPROGRESS){
        if(xSemaphoreTake(_xHostDNSFound, TCP_TRANSPORT_WAIT)!=pdTRUE){
            LogError(("DNS timeout %s", _xHostName)); return false;
        }
    }else if(r!=ERR_OK){
        LogError(("DNS err=%d %s", (int)r, _xHostName)); return false;
    }
    return _transConnect();
}

int tcp_status(void){
    if(_xSock<0) return -1;
    int err=0; socklen_t len=sizeof(err);
    lwip_getsockopt(_xSock, SOL_SOCKET, SO_ERROR, &err, &len);
    return err;
}

bool tcp_transClose(void){
    if(_xSock>=0){ lwip_close(_xSock); _xSock=-1; }
    return true;
}

/* >0=bytes; 0=timeout benigno; -1=erro/fechamento */
int32_t tcp_transRead(NetworkContext_t *ctx, void *buf, size_t len){
    (void)ctx; if(_xSock<0||!buf||!len) return -1;
    ssize_t r = lwip_recv(_xSock, buf, len, 0);
    if(r>0) return (int32_t)r;
    if(r==0) return -1; /* peer fechou */
    int e=errno;
    if(e==0 || e==EWOULDBLOCK || e==EAGAIN
#ifdef ETIMEDOUT
      || e==ETIMEDOUT
#endif
#ifdef EINTR
      || e==EINTR
#endif
    ) return 0;
    LogError(("recv errno=%d", e)); return -1;
}

int32_t tcp_transSend(NetworkContext_t *ctx, const void *buf, size_t len){
    (void)ctx; if(_xSock<0||!buf||!len) return -1;
    ssize_t w = lwip_send(_xSock, buf, len, 0);
    if(w>0) return (int32_t)w;
    int e=errno;
    if(e==0 || e==EWOULDBLOCK || e==EAGAIN
#ifdef ETIMEDOUT
      || e==ETIMEDOUT
#endif
#ifdef EINTR
      || e==EINTR
#endif
    ) return 0;
    LogError(("send errno=%d", e)); return -1;
}

uint32_t tcp_getCurrentTime(void){ return to_ms_since_boot(get_absolute_time()); }
