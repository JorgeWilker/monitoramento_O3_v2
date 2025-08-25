
#include "MyMQTTAgent.h"

#include <stdlib.h>

/* MQTT Agent ports. */
#include <freertos_agent_message.h>
#include <freertos_command_pool.h>

#include "NetTCPTransport.h"
#include "WiFiHelper.h"
#include "event_groups.h"

#define EVT_LOOP   (1u << 0)   /* CommandLoop ativo */
#define EVT_CONN   (1u << 1)   /* CONNACK recebido  */

#define MQTT_CMDLOOP_STACK    (8192)   /* aumente se usar TLS */
#define MQTT_FSM_STACK        (3072)   /* FSM enxuta */
#define MQTT_CMDLOOP_PRIO     (tskIDLE_PRIORITY + 3)
#define MQTT_FSM_PRIO         (tskIDLE_PRIORITY + 2)

static mqtt_incoming_cb_t _userIncomingCb = NULL;

/* --- Acrescente no topo do arquivo (globals) --- */
static TaskHandle_t sAgentLoopTask = NULL;
static volatile bool sAgentLoopRunning = false;

static volatile bool sConnectInFlight = false;
static bool sPoolInit = false;


/* Contadores opcionais de debug */
static volatile uint32_t g_cmd_posted = 0; // total de comandos postados
static volatile uint32_t g_cmd_done = 0; //

/// START PRIVATE METHODS/VARIABLES

/***
 * Initialisation code
 * @return
 */
static MQTTStatus_t _mqtt_agent_init();

/***
 * Task object running to manage MQTT interface
 * @param pvParameters
 */
static void _mqtt_agent_vTask(void *pvParameters);

/***
 * Call back function on connect
 * @param pCmdCallbackContext
 * @param pReturnInfo
 */
static void _mqtt_agent_connectCmdCallback(MQTTAgentCommandContext_t *pCmdCallbackContext,
                                           MQTTAgentReturnInfo_t *pReturnInfo);

/***
 * Callback on when new data is received
 * @param pMqttAgentContext
 * @param packetId
 * @param pxPublishInfo
 */
static void _mqtt_agent_incomingPublishCallback(MQTTAgentContext_t *pMqttAgentContext,
                                                uint16_t packetId,
                                                MQTTPublishInfo_t *pxPublishInfo);
/***
 * Run loop for the task
 */
static void _mqtt_agent_run();

/***
 * Connect to MQTT hub
 * @return
 */
static MQTTStatus_t _mqtt_agent_MQTTconn();

/***
 * Perform TCP Connection
 * @return true if succeeds
 */
static bool _mqtt_agent_TCPconn();

/***
 * Set the connection state variable
 * @param s
 */
static void _mqtt_agent_setConnState(MyMQTTState s);

NetworkContext_t _xNetworkContext;
// TCPTransport _xTcpTrans;

// MQTT Server and credentials
const char *_pUser;
const char *_pPasswd;
const char *_pId;
const char *_pTarget = NULL;
char _mqtt_agent_xMacStr[14];
uint16_t _mqtt_agent_xPort = 1883;
bool _mqtt_agent_xRecon = false;

// MQTT Will object
static const char *_WILLTOPICFORMAT;
char *_pWillTopic = NULL;
static const char *_WILLPAYLOAD = "{'online':0}";
MQTTPublishInfo_t _xWillInfo;

// Buffers and queues
uint8_t _xNetworkBuffer[MQTT_AGENT_NETWORK_BUFFER_SIZE];
uint8_t _xStaticQueueStorageArea[MQTT_AGENT_COMMAND_QUEUE_LENGTH * sizeof(MQTTAgentCommand_t *)];
StaticQueue_t _xStaticQueueStructure;
MQTTAgentMessageContext_t _xCommandQueue;
MQTTAgentContext_t _xGlobalMqttAgentContext;
/**
 * @brief The global array of subscription elements.
 *
 * @note No thread safety is required to this array, since the updates the array
 * elements are done only from one task at a time. The subscription manager
 * implementation expects that the array of the subscription elements used for
 * storing subscriptions to be initialized to 0. As this is a global array, it
 * will be initialized to 0 by default.
 */
int _xGlobalSubscriptionList = 0;
TaskHandle_t _mqtt_agent_xHandle = NULL;

// State machine state
MyMQTTState _mqtt_agent_xConnState = Offline;

// Storage for publishing message
MQTTAgentCommandInfo_t _mqtt_agent_xCommandInfo;

static EventGroupHandle_t sMqttEvt = NULL;



StaticQueue_t _xStaticQueueStructure;


// Single Observer
// MQTTAgentObserver *_pObserver = NULL;
/// END PRIVATE METHODS/VARIABLES

/***
 * Destructor
 */
TaskHandle_t mqtt_agent_getTask() {
    return _mqtt_agent_xHandle;
}



typedef struct {
    SemaphoreHandle_t done;   // opcional: sinalizar quem aguardou o connect
    MQTTStatus_t rc;          // retorno do comando
    bool sessionPresent;
} connect_ctx_t;



static void _incoming_cb(MQTTAgentContext_t *pCtx, uint16_t packetId, MQTTPublishInfo_t *px){
    (void)pCtx; (void)packetId;
    if (_userIncomingCb && px && px->pTopicName && px->pPayload){
        _userIncomingCb(px->pTopicName, px->topicNameLength,
                        (const uint8_t*)px->pPayload, px->payloadLength);
    }
}


static bool mqtt_agent_wait_ready(uint32_t timeoutMs){
    EventBits_t b = xEventGroupWaitBits(sMqttEvt, EVT_LOOP|EVT_CONN, pdFALSE, pdTRUE, pdMS_TO_TICKS(timeoutMs));
    return ((b & (EVT_LOOP|EVT_CONN)) == (EVT_LOOP|EVT_CONN));
}
static void ensure_client_id(void){
    if (_pId && _pId[0]) return;
    static char sId[24];
    uint32_t rnd = tcp_getCurrentTime();
    snprintf(sId, sizeof(sId), "picow-%08lx", (unsigned long)rnd);
    _pId = sId;
}

static inline uint32_t ms_now(void)
{
    /* Deve retornar milissegundos crescentes desde o boot */
    return tcp_getCurrentTime();
}


unsigned int mqtt_agent_getStakHighWater() {
    if (_mqtt_agent_xHandle != NULL)
        return uxTaskGetStackHighWaterMark(_mqtt_agent_xHandle);
    else
        return 0;
}

void mqtt_agent_destructor(void)
{
    if (_pWillTopic) {
        vPortFree(_pWillTopic);
        _pWillTopic = NULL;
    }
}

static MQTTStatus_t _mqtt_agent_init(void){
    if (!sMqttEvt){
        sMqttEvt = xEventGroupCreate();
        configASSERT(sMqttEvt != NULL);
    }

    tcp_setup(); /* transporte */
    if (!sPoolInit){ Agent_InitializePool(); sPoolInit = true; } /* antes do Agent_Init */

    MQTTFixedBuffer_t xFixedBuffer = { .pBuffer = _xNetworkBuffer, .size = MQTT_AGENT_NETWORK_BUFFER_SIZE };

    MQTTAgentMessageInterface_t messageInterface = {
        .pMsgCtx = NULL,
        .send = Agent_MessageSend,
        .recv = Agent_MessageReceive,
        .getCommand = Agent_GetCommand,
        .releaseCommand = Agent_ReleaseCommand
    };

    _xCommandQueue.queue = xQueueCreateStatic(
        MQTT_AGENT_COMMAND_QUEUE_LENGTH,
        sizeof(MQTTAgentCommand_t *),
        _xStaticQueueStorageArea,
        &_xStaticQueueStructure
    );
    if (_xCommandQueue.queue == NULL){
        LogError(("MQTTAgent::mqttInit ERROR Queue not initialised"));
        return MQTTIllegalState;
    }
    messageInterface.pMsgCtx = &_xCommandQueue;

    TransportInterface_t xTransport = {
        .pNetworkContext = &_xNetworkContext,
        .send = tcp_transSend,
        .recv = tcp_transRead
    };
    _xNetworkContext.mqttTask = NULL;
    _xNetworkContext.tcpTransport = NULL;

    return MQTTAgent_Init(&_xGlobalMqttAgentContext,
                          &messageInterface,
                          &xFixedBuffer,
                          &xTransport,
                          tcp_getCurrentTime,
                          /* incoming */ NULL, /* substituímos por callback do subscribe */
                          /* subscription mgr */ NULL);
}

/* Modifique o callback interno para encaminhar ao usuário (sem imprimir apenas): */

static void _mqtt_agent_incomingPublishCallback(MQTTAgentContext_t *pCtx,
                                                uint16_t packetId,
                                                MQTTPublishInfo_t *px)
{
    (void)pCtx; (void)packetId;
    if (_userIncomingCb && px && px->pTopicName && px->pPayload) {
        _userIncomingCb(px->pTopicName, px->topicNameLength,
                        (const uint8_t*)px->pPayload, px->payloadLength);
    }
} 

void mqtt_agent_credentials(const char *user, const char *passwd, const char *id){
    _pUser = user; _pPasswd = passwd; _pId = (id && id[0]) ? id : user;
    ensure_client_id();
    LogInfo(("MQTT Credentials Id=%s, usr=%s", _pId ? _pId : "(null)", _pUser ? _pUser : "(null)"));

    if (_pWillTopic == NULL){
        size_t need = mqtt_helper_lenLifeCycleTopic(_pId, MQTT_TOPIC_LIFECYCLE_OFFLINE) + 1;
        _pWillTopic = (char *)pvPortMalloc(need);
        if (_pWillTopic){ mqtt_helper_genLifeCycleTopic(_pWillTopic, _pId, MQTT_TOPIC_LIFECYCLE_OFFLINE); }
        else { LogError(("Unable to allocate LC topic; Will desabilitado")); }
    }
}

bool mqtt_agent_connect(const char *target, uint16_t port, bool recon)
{
    _pTarget = target;
    _mqtt_agent_xPort = port;
    _mqtt_agent_xRecon = recon;
    _mqtt_agent_setConnState(TCPReq);
    LogDebug(("TCP Requested"));
    return true;
}

/* --- Task dedicada do CommandLoop --- */
static void _mqtt_agent_cmdloop_task(void *arg){
    (void)arg;
    sAgentLoopRunning = true;

    for(;;){
        xEventGroupSetBits(sMqttEvt, EVT_LOOP);
        LogInfo(("MQTT CommandLoop started"));
        MQTTStatus_t st = MQTTAgent_CommandLoop(&_xGlobalMqttAgentContext);
        LogInfo(("CommandLoop returned %d", st));

        /* Ao cair, feche e limpe sinais para forçar reconexão limpa */
        tcp_transClose();
        xEventGroupClearBits(sMqttEvt, EVT_LOOP | EVT_CONN);
        _mqtt_agent_setConnState(Offline);

        vTaskDelay(pdMS_TO_TICKS(200));
    }
}
void mqtt_agent_start(UBaseType_t priority /* ignorado */){
    (void)priority;
    if (_mqtt_agent_init() == MQTTSuccess){
        /* Cria CommandLoop primeiro */
        if (xTaskCreate(_mqtt_agent_cmdloop_task, "MQTT_Loop",
                        MQTT_CMDLOOP_STACK, NULL, MQTT_CMDLOOP_PRIO, &sAgentLoopTask) != pdPASS){
            LogError(("Falha ao criar MQTTLoop task"));
            return;
        }
        /* Só depois suba a FSM */
        xTaskCreate(_mqtt_agent_vTask, "MQTT_FSM",
                    MQTT_FSM_STACK, NULL, MQTT_FSM_PRIO, &_mqtt_agent_xHandle);
    }
}

void mqtt_agent_stop(void)
{
    /* sinalize reconexão falsa e derrube FSM; Loop cairá ao fechar TCP */
    _mqtt_agent_xRecon = false;
    tcp_transClose();
    _mqtt_agent_setConnState(Offline);

    if (_mqtt_agent_xHandle) {
        TaskHandle_t h = _mqtt_agent_xHandle;
        _mqtt_agent_xHandle = NULL;
        vTaskDelete(h);
    }
}

static void _mqtt_agent_vTask(void *pvParameters)
{
    (void)pvParameters;
    _mqtt_agent_run();
}



static void _mqtt_agent_run(void)
{
    LogDebug(("MQTTAgent run"));
    uint32_t backoffMs = 1000; /* backoff exponencial */
    for(;;){
        switch (_mqtt_agent_xConnState){
            case Offline:
                /* Política de auto-reconexão */
                if (_mqtt_agent_xRecon){ _mqtt_agent_setConnState(MQTTRecon); }
                vTaskDelay(pdMS_TO_TICKS(50));
                break;

            case TCPReq:
                if (!wifi_isJoined()){ LogInfo(("Wi‑Fi offline")); vTaskDelay(pdMS_TO_TICKS(backoffMs)); break; }
                if (!_mqtt_agent_TCPconn()){ vTaskDelay(pdMS_TO_TICKS(backoffMs)); break; }

                /* Aguarde Loop ativo antes de CONNECT */
                if ((xEventGroupWaitBits(sMqttEvt, EVT_LOOP, pdFALSE, pdTRUE, pdMS_TO_TICKS(5000)) & EVT_LOOP)==0){
                    LogError(("CommandLoop não iniciou")); _mqtt_agent_setConnState(Offline); break;
                }
                backoffMs = 1000; /* reset backoff ao conectar TCP */
                /* cai para próximo estado */
                break;

            case TCPConned:
                if (!sConnectInFlight){
                    MQTTStatus_t status = _mqtt_agent_MQTTconn();
                    if (status != MQTTSuccess){ _mqtt_agent_setConnState(Offline); }
                    else { _mqtt_agent_setConnState(MQTTReq); }
                }
                vTaskDelay(pdMS_TO_TICKS(50));
                break;

            case MQTTReq:
                /* aguardando callback promover para Online */
                vTaskDelay(pdMS_TO_TICKS(50));
                break;

            case Online:
                /* aqui você pode publicar LC/ONLINE retained se quiser */
                vTaskDelay(pdMS_TO_TICKS(100));
                break;

            case MQTTRecon:
                /* Fecha transporte, espera um pouco e tenta de novo com backoff */
                tcp_transClose();
                vTaskDelay(pdMS_TO_TICKS(backoffMs + (rand() % 250)));
                if (backoffMs < 30000) backoffMs = backoffMs * 2;
                _mqtt_agent_setConnState(TCPReq);
                break;

            default: break;
        }
        taskYIELD();
    }
}

const char *mqtt_agent_getId() {
    return _pId;
}

static void _on_cmd_done(MQTTAgentCommandContext_t *ctx, MQTTAgentReturnInfo_t *ret){
    (void)ctx;
    g_cmd_done++;
    if (!ret || ret->returnCode != MQTTSuccess){
        LogError(("Cmd falhou rc=%d", ret ? ret->returnCode : -1));
    }
}


void mqtt_agent_close(void){
    tcp_transClose();
    _mqtt_agent_xRecon = false;
    _mqtt_agent_setConnState(Offline);
}
/* 3) Callback do CONNECT: promove para Online e seta EVT_CONN */
/* MyMQTTAgent.c — callback do CONNECT: libere o trava e promova estado */


static void _mqtt_agent_connectCmdCallback(MQTTAgentCommandContext_t *ctx, MQTTAgentReturnInfo_t *ret){
    (void)ctx;
    sConnectInFlight = false;
    g_cmd_done++;
    if (ret && ret->returnCode == MQTTSuccess){
        xEventGroupSetBits(sMqttEvt, EVT_CONN);
        _mqtt_agent_setConnState(Online);
        LogInfo(("CONNECT OK; posted=%lu done=%lu", (unsigned long)g_cmd_posted, (unsigned long)g_cmd_done));
    } else {
        xEventGroupClearBits(sMqttEvt, EVT_CONN);
        _mqtt_agent_setConnState(Offline);
        LogError(("CONNECT FAILED rc=%d", ret ? ret->returnCode : -1));
    }
}

static MQTTStatus_t _mqtt_agent_MQTTconn(void){
    MQTTConnectInfo_t xConnectInfo = {0};
    MQTTAgentConnectArgs_t xArgs = {0};
    MQTTAgentCommandInfo_t xCmdInfo = {0};

    ensure_client_id();

    xConnectInfo.cleanSession      = true;
    xConnectInfo.keepAliveSeconds  = 60U;
    xConnectInfo.pClientIdentifier = _pId;
    xConnectInfo.clientIdentifierLength = (uint16_t)strlen(_pId);

    if (_pUser && _pUser[0]){ xConnectInfo.pUserName = _pUser; xConnectInfo.userNameLength = (uint16_t)strlen(_pUser); }
    if (_pPasswd && _pPasswd[0]){ xConnectInfo.pPassword = _pPasswd; xConnectInfo.passwordLength = (uint16_t)strlen(_pPasswd); }

    if (_pWillTopic && _pWillTopic[0]){
        memset(&_xWillInfo, 0, sizeof(_xWillInfo));
        _xWillInfo.qos = MQTTQoS1;
        _xWillInfo.pTopicName = _pWillTopic;
        _xWillInfo.topicNameLength = (uint16_t)strlen(_pWillTopic);
        _xWillInfo.pPayload = _WILLPAYLOAD;
        _xWillInfo.payloadLength = (uint16_t)strlen(_WILLPAYLOAD);
        _xWillInfo.retain = true;
        xArgs.pWillInfo = &_xWillInfo;
    }

    xArgs.pConnectInfo   = &xConnectInfo;
    xArgs.timeoutMs      = MQTT_CMD_TIMEOUT_MS;
    xArgs.sessionPresent = false;

    xCmdInfo.blockTimeMs = MQTT_CMD_TIMEOUT_MS;
    xCmdInfo.cmdCompleteCallback = _mqtt_agent_connectCmdCallback;

    LogInfo(("CONNECT post (KA=%u, clean=%d, id=%s)", (unsigned)xConnectInfo.keepAliveSeconds, (int)xConnectInfo.cleanSession, _pId));
    MQTTStatus_t rc = MQTTAgent_Connect(&_xGlobalMqttAgentContext, &xArgs, &xCmdInfo);
    if (rc != MQTTSuccess){ LogError(("MQTTAgent_Connect error %d", rc)); }
    else { g_cmd_posted++; sConnectInFlight = true; }
    return rc;
}



static bool _mqtt_agent_TCPconn(void){
    LogDebug(("TCP Connect...."));
    if (_pTarget && tcp_transConnect(_pTarget, _mqtt_agent_xPort)){
        _mqtt_agent_setConnState(TCPConned);
        LogDebug(("TCP Connected"));
        return true;
    }
    LogDebug(("TCP Connection failed"));
    _mqtt_agent_setConnState(Offline);
    return false;
}


static void _mqtt_agent_setConnState(MyMQTTState s){
    _mqtt_agent_xConnState = s;
    LogInfo(("State %d", s));
    switch (s) {
        case Offline: MQTTOffline(); break;
        case Online:  MQTTOnline();  break;
        default: break;
    }
}




bool mqtt_agent_is_connected(void){
    EventBits_t b = xEventGroupGetBits(sMqttEvt);
    return ((b & (EVT_LOOP|EVT_CONN)) == (EVT_LOOP|EVT_CONN));
}

bool mqtt_agent_publish(const char* topic, const uint8_t* payload, size_t len, MQTTQoS_t qos, uint32_t timeoutMs){
    if (!timeoutMs) timeoutMs = MQTT_CMD_TIMEOUT_MS;
    if(!topic || !*topic || (!payload && len>0)) return false;
    if (!mqtt_agent_wait_ready(timeoutMs)) return false;
    if (strchr(topic,'+') || strchr(topic,'#')) return false;

    MQTTPublishInfo_t pub = {0};
    pub.qos = qos; pub.retain = false;
    pub.pTopicName = topic; pub.topicNameLength = (uint16_t)strlen(topic);
    pub.pPayload = payload; pub.payloadLength = len;

    MQTTAgentCommandInfo_t cmd = { .blockTimeMs = timeoutMs, .cmdCompleteCallback = _on_cmd_done };
    MQTTStatus_t rc = MQTTAgent_Publish(&_xGlobalMqttAgentContext, &pub, &cmd);
    if (rc == MQTTSuccess) g_cmd_posted++;
    return (rc == MQTTSuccess);
}

bool mqtt_agent_subscribe(const char* filter, MQTTQoS_t qos, mqtt_incoming_cb_t cb){
    if (!mqtt_agent_wait_ready(MQTT_CMD_TIMEOUT_MS)) return false;

    MQTTSubscribeInfo_t sub = {0};
    sub.qos = qos; sub.pTopicFilter = filter; sub.topicFilterLength = (uint16_t)strlen(filter);

    MQTTAgentSubscribeArgs_t args = { .pSubscribeInfo = &sub, .numSubscriptions = 1 };

    MQTTAgentCommandInfo_t cmd = { .blockTimeMs = MQTT_CMD_TIMEOUT_MS, .cmdCompleteCallback = _on_cmd_done };
    MQTTStatus_t rc = MQTTAgent_Subscribe(&_xGlobalMqttAgentContext, &args, &cmd);
    if (rc == MQTTSuccess){
        g_cmd_posted++;
        /* registra callback de incoming */
        _userIncomingCb = cb;
    }
    return (rc == MQTTSuccess);
}





