// MyMQTTAgent.c
#include <string.h>
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"

#include "core_mqtt.h"
#include "core_mqtt_agent.h"

#include "TCPTransport.h"   // <- já DEFINE struct NetworkContext e tcp_getNetworkContext()
#include "MyMQTTAgent.h"

// ---------------- Configuração ----------------
#define MQTTAgent_CMD_QUEUE_LENGTH    (20U)   // fila de PONTEIROS p/ comandos
#define MQTTAgent_NET_BUFFER_BYTES    (2048U)
#define MQTTAgent_TASK_STACK_WORDS    (4096U)
#define MQTTAgent_TASK_PRIORITY       ( tskIDLE_PRIORITY + 2 )

// ---------------- Objetos estáticos ----------------
static MQTTAgentContext_t   sAgentCtx;
static MQTTFixedBuffer_t    sNetBuffer;
static uint8_t              sNetBufferStorage[ MQTTAgent_NET_BUFFER_BYTES ];
static TransportInterface_t sTransport;
static QueueHandle_t        sCmdQueue = NULL;
static TaskHandle_t         sAgentTask = NULL;

// -------- Message Interface (contexto da aplicação) ----------
typedef struct MQTTAgentMessageContext
{
    QueueHandle_t queue;   // fila de ponteiros MQTTAgentCommand_t*
} MQTTAgentMessageContext_t;

static MQTTAgentMessageInterface_t     sMsgInterface;
static MQTTAgentMessageContext_t       sMsgCtx;

// -------- Contexto do callback de conclusão (opaco p/ Agent) --
struct MQTTAgentCommandContext
{
    SemaphoreHandle_t done;
    MQTTStatus_t      result;
};

// -------- Registro simples de subscriptions -------------------
typedef void (* MQTTMsgCb)( const MQTTPublishInfo_t * pub );
typedef struct {
    const char * topic;
    MQTTQoS_t    qos;
    MQTTMsgCb    cb;
} SubEntry;

static SubEntry sSubs[16];
static size_t   sSubsCount = 0;

static bool registrar_handler( const char * topic, MQTTQoS_t qos, MQTTMsgCb cb )
{
    if( sSubsCount >= ( sizeof sSubs / sizeof sSubs[0] ) ) return false;
    sSubs[sSubsCount++] = (SubEntry){ topic, qos, cb };
    return true;
}

static void dispatch_publish( const MQTTPublishInfo_t * p )
{
    for( size_t i = 0; i < sSubsCount; ++i )
    {
        size_t tl = strlen( sSubs[i].topic );
        if( p->topicNameLength == tl &&
            strncmp( p->pTopicName, sSubs[i].topic, tl ) == 0 )
        {
            if( sSubs[i].cb ) sSubs[i].cb( p );
        }
    }
}

// -------- Transport wrappers (NetworkContext -> TCPTransport) ---
// Assinatura deve bater com TransportSend_t / TransportRecv_t
static int32_t netSend( struct NetworkContext * pCtx,
                        const void * buf,
                        size_t len )
{
    if( pCtx == NULL || pCtx->tcpTransport == NULL ) return -1;
    TCPTransport * tcp = (TCPTransport *) pCtx->tcpTransport;
    return tcpTransport_send( tcp, buf, len );
}

static int32_t netRecv( struct NetworkContext * pCtx,
                        void * buf,
                        size_t len )
{
    if( pCtx == NULL || pCtx->tcpTransport == NULL ) return -1;
    TCPTransport * tcp = (TCPTransport *) pCtx->tcpTransport;
    return tcpTransport_recv( tcp, buf, len );
}

// ---------------- Forwards ----------------
static void vAgentTask( void *pv );
static uint32_t prvGetTimeMs( void );
static void prvIncomingPublishCb( MQTTAgentContext_t * pAgentCtx,
                                  uint16_t             packetId,
                                  MQTTPublishInfo_t *  pPublishInfo );

// -------------- Message Interface funcs -----------------------
static bool prvAgentMsgSend( MQTTAgentMessageContext_t * pMsgCtx,
                             MQTTAgentCommand_t * const * pCommandToSend,
                             uint32_t blockTimeMs )
{
    return xQueueSend( pMsgCtx->queue, pCommandToSend,
                       pdMS_TO_TICKS( blockTimeMs ) ) == pdPASS;
}

static bool prvAgentMsgRecv( MQTTAgentMessageContext_t * pMsgCtx,
                             MQTTAgentCommand_t ** pReceivedCommand,
                             uint32_t blockTimeMs )
{
    return xQueueReceive( pMsgCtx->queue, pReceivedCommand,
                          pdMS_TO_TICKS( blockTimeMs ) ) == pdPASS;
}

// Alocação/liberação de comandos (heap do FreeRTOS)
static MQTTAgentCommand_t * prvGetCommand( uint32_t blockTimeMs )
{
    (void) blockTimeMs;
    return (MQTTAgentCommand_t *) pvPortMalloc( sizeof( MQTTAgentCommand_t ) );
}

static bool prvReleaseCommand( MQTTAgentCommand_t * pCommand )
{
    vPortFree( pCommand );
    return true;
}

// ----------------- Callbacks -----------------
static void prvIncomingPublishCb( MQTTAgentContext_t * pAgentCtx,
                                  uint16_t             packetId,
                                  MQTTPublishInfo_t *  pPublishInfo )
{
    (void) pAgentCtx;
    (void) packetId;
    if( pPublishInfo ) dispatch_publish( pPublishInfo );
}

static void cmdCompleteCb( MQTTAgentCommandContext_t *pCtx,
                           MQTTAgentReturnInfo_t *pRet )
{
    if (pCtx) {
        pCtx->result = pRet ? pRet->returnCode : MQTTBadParameter;
        xSemaphoreGive(pCtx->done);
    }
}

// ----------------- Utilitários -----------------
static uint32_t prvGetTimeMs( void )
{
    return ( ( uint32_t ) ( xTaskGetTickCount() * portTICK_PERIOD_MS ) );
}

static void vAgentTask( void *pv )
{
    (void)pv;
    (void)MQTTAgent_CommandLoop( &sAgentCtx );
    vTaskDelete( NULL );
}

// ----------------- API ------------------------
bool MyMQTTAgent_Init( void )
{
    // 1) fila de comandos (ponteiros)
    sCmdQueue = xQueueCreate( MQTTAgent_CMD_QUEUE_LENGTH,
                              sizeof( MQTTAgentCommand_t * ) );
    if( sCmdQueue == NULL ) return false;

    // 2) Message Interface
    sMsgCtx.queue = sCmdQueue;
    memset( &sMsgInterface, 0, sizeof( sMsgInterface ) );
    sMsgInterface.pMsgCtx        = &sMsgCtx;
    sMsgInterface.send           = prvAgentMsgSend;
    sMsgInterface.recv           = prvAgentMsgRecv;
    sMsgInterface.getCommand     = prvGetCommand;
    sMsgInterface.releaseCommand = prvReleaseCommand;

    // 3) Network buffer
    sNetBuffer.pBuffer = sNetBufferStorage;
    sNetBuffer.size    = sizeof( sNetBufferStorage );

    // 4) Transport Interface (usa o que já vem do seu TCPTransport.h)
    sTransport.pNetworkContext = tcp_getNetworkContext();
    sTransport.send            = netSend;
    sTransport.recv            = netRecv;

    // 5) Init do Agent
    MQTTStatus_t rc = MQTTAgent_Init( &sAgentCtx,
                                      &sMsgInterface,
                                      &sNetBuffer,
                                      &sTransport,
                                      prvGetTimeMs,
                                      prvIncomingPublishCb,
                                      /* pIncomingPacketContext */ NULL );
    if( rc != MQTTSuccess ) return false;

    // 6) Task do Agent
    BaseType_t ok = xTaskCreate( vAgentTask,
                                 "mqttAgent",
                                 MQTTAgent_TASK_STACK_WORDS,
                                 NULL,
                                 MQTTAgent_TASK_PRIORITY,
                                 &sAgentTask );
    return ( ok == pdPASS );
}

// (Opcional) helper para montar Will
static inline void fillWill( MQTTPublishInfo_t * will,
                             const char * topic,
                             const void * payload,
                             size_t len,
                             MQTTQoS_t qos,
                             bool retain )
{
    if( !will ) return;
    memset( will, 0, sizeof( *will ) );
    will->qos             = qos;
    will->retain          = retain;
    will->pTopicName      = topic;
    will->topicNameLength = (uint16_t) strlen( topic );
    will->pPayload        = payload;
    will->payloadLength   = len;
}

bool MyMQTTAgent_Connect( const char * clientId,
                          bool cleanSession,
                          uint16_t keepAliveSec,
                          const char * username,
                          const char * password,
                          const MQTTPublishInfo_t * willOpt,
                          uint32_t connectTimeoutMs )
{
    MQTTConnectInfo_t ci;
    memset( &ci, 0, sizeof ci );

    ci.cleanSession           = cleanSession;
    ci.keepAliveSeconds       = keepAliveSec;
    ci.pClientIdentifier      = clientId;
    ci.clientIdentifierLength = (uint16_t) strlen( clientId );

    if( username ) {
        ci.pUserName      = username;
        ci.userNameLength = (uint16_t) strlen( username );
    }
    if( password ) {
        ci.pPassword      = password;
        ci.passwordLength = (uint16_t) strlen( password );
    }

    bool sessionPresent = false;

    MQTTAgentConnectArgs_t args;
    memset( &args, 0, sizeof args );
    args.pConnectInfo    = &ci;
    args.pWillInfo       = ( MQTTPublishInfo_t * ) willOpt; // opcional
    args.sessionPresent = &sessionPresent;
    args.timeoutMs       = connectTimeoutMs;

    MQTTAgentCommandContext_t ctx = {
        .done = xSemaphoreCreateBinary(),
        .result = MQTTBadParameter
    };
    if( ctx.done == NULL ) return false;

    MQTTAgentCommandInfo_t cmd;
    memset( &cmd, 0, sizeof cmd );
    cmd.blockTimeMs                 = 5000;
    cmd.cmdCompleteCallback         = cmdCompleteCb;
    cmd.pCmdCompleteCallbackContext = &ctx;

    MQTTStatus_t s = MQTTAgent_Connect( &sAgentCtx, &args, &cmd );
    if( s != MQTTSuccess ) { vSemaphoreDelete( ctx.done ); return false; }

    bool ok = ( xSemaphoreTake( ctx.done, pdMS_TO_TICKS( connectTimeoutMs + 1000 ) ) == pdTRUE ) &&
              ( ctx.result == MQTTSuccess );

    vSemaphoreDelete( ctx.done );

    // opcional: guardar handle da task no contexto de rede
    tcp_getNetworkContext()->mqttTask = sAgentTask;

    (void) sessionPresent; // use no connection manager se quiser
    return ok;
}

bool MyMQTTAgent_Subscribe( const char * topic, MQTTQoS_t qos, MyMQTTAgent_MessageCallback cb )
{
    if( !registrar_handler( topic, qos, (MQTTMsgCb)cb ) ) return false;

    MQTTSubscribeInfo_t sub = {
        .pTopicFilter      = topic,
        .topicFilterLength = (uint16_t) strlen( topic ),
        .qos               = qos
    };
    MQTTAgentSubscribeArgs_t args = {
        .pSubscribeInfo   = &sub,
        .numSubscriptions = 1
    };

    MQTTAgentCommandContext_t ctx = {
        .done = xSemaphoreCreateBinary(),
        .result = MQTTBadParameter
    };
    MQTTAgentCommandInfo_t cmd = {
        .blockTimeMs = 5000,
        .cmdCompleteCallback = cmdCompleteCb,
        .pCmdCompleteCallbackContext = &ctx
    };

    MQTTStatus_t s = MQTTAgent_Subscribe( &sAgentCtx, &args, &cmd );
    if( s != MQTTSuccess ) { vSemaphoreDelete( ctx.done ); return false; }

    bool ok = ( xSemaphoreTake( ctx.done, pdMS_TO_TICKS( 6000 ) ) == pdTRUE ) &&
              ( ctx.result == MQTTSuccess );
    vSemaphoreDelete( ctx.done );
    return ok;
}

bool MyMQTTAgent_Publish( const char * topic, const void * payload, size_t len, MQTTQoS_t qos )
{
    MQTTPublishInfo_t pub = {
        .qos              = qos,
        .retain           = false,
        .dup              = false,
        .pTopicName       = topic,
        .topicNameLength  = (uint16_t) strlen(topic),
        .pPayload         = payload,
        .payloadLength    = len
    };

    MQTTAgentCommandContext_t ctx = {
        .done = xSemaphoreCreateBinary(),
        .result = MQTTBadParameter
    };
    MQTTAgentCommandInfo_t cmd = {0};
    cmd.blockTimeMs                 = 5000;
    cmd.cmdCompleteCallback         = cmdCompleteCb;
    cmd.pCmdCompleteCallbackContext = &ctx;

    MQTTStatus_t s = MQTTAgent_Publish( &sAgentCtx, &pub, &cmd );
    if (s != MQTTSuccess) { vSemaphoreDelete(ctx.done); return false; }

    bool ok = ( xSemaphoreTake(ctx.done, pdMS_TO_TICKS(6000)) == pdTRUE ) &&
              ( ctx.result == MQTTSuccess );
    vSemaphoreDelete(ctx.done);
    return ok;
}

bool MyMQTTAgent_ResubscribeAll( void )
{
    bool okAll = true;
    for( size_t i = 0; i < sSubsCount; ++i )
    {
        MQTTSubscribeInfo_t sub = {
            .pTopicFilter      = sSubs[i].topic,
            .topicFilterLength = (uint16_t) strlen( sSubs[i].topic ),
            .qos               = sSubs[i].qos
        };
        MQTTAgentSubscribeArgs_t args = { .pSubscribeInfo = &sub, .numSubscriptions = 1 };

        MQTTAgentCommandContext_t ctx = {
            .done = xSemaphoreCreateBinary(),
            .result = MQTTBadParameter
        };
        MQTTAgentCommandInfo_t cmd = {
            .blockTimeMs = 5000,
            .cmdCompleteCallback = cmdCompleteCb,
            .pCmdCompleteCallbackContext = &ctx
        };

        MQTTStatus_t s = MQTTAgent_Subscribe( &sAgentCtx, &args, &cmd );
        if( s != MQTTSuccess ||
            xSemaphoreTake( ctx.done, pdMS_TO_TICKS( 6000 ) ) != pdTRUE ||
            ctx.result != MQTTSuccess )
        {
            okAll = false;
        }
        vSemaphoreDelete( ctx.done );
    }
    return okAll;
}

bool MyMQTTAgent_Ping( void )
{
    MQTTAgentCommandContext_t ctx = {
        .done = xSemaphoreCreateBinary(),
        .result = MQTTBadParameter
    };
    MQTTAgentCommandInfo_t cmd = {
        .blockTimeMs = 3000,
        .cmdCompleteCallback = cmdCompleteCb,
        .pCmdCompleteCallbackContext = &ctx
    };
    MQTTStatus_t s = MQTTAgent_Ping( &sAgentCtx, &cmd );
    if( s != MQTTSuccess ) { vSemaphoreDelete( ctx.done ); return false; }
    bool ok = ( xSemaphoreTake( ctx.done, pdMS_TO_TICKS( 4000 ) ) == pdTRUE ) &&
              ( ctx.result == MQTTSuccess );
    vSemaphoreDelete( ctx.done );
    return ok;
}
