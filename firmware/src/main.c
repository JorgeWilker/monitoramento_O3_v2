// main.c – demo MQTT com coreMQTT-Agent no RP2040 (FreeRTOS + Pico W)

#include <stdio.h>
#include <string.h>

#include "pico/stdlib.h"     // stdio_init_all, sleep_ms
#include "FreeRTOS.h"
#include "task.h"

#include "WiFiHelper.h"
#include "MyMQTTAgent.h"
#include "TCPTransport.h"

#include "monitoramento_O3.h"

// -------- Defaults caso não venham do build --------
#ifndef WIFI_SSID
#error "WIFI_SSID not defined"
#endif
#ifndef WIFI_PASSWORD
#error "WIFI_PASSWORD not defined"
#endif
#ifndef MQTT_CLIENT
#error "MQTT_CLIENT not defined"
#endif
#ifndef MQTT_USER
#error "MQTT_PASSWD not defined"
#endif
#ifndef MQTT_PASSWD
#error "MQTT_PASSWD not defined"
#endif
#ifndef MQTT_HOST
#error "MQTT_HOST not defined"
#endif
#ifndef MQTT_PORT
#error "MQTT_PORT not defined"
#endif


void runTimeStats();

volatile app_state_t g_app_state = APP_STATE_INIT;

static void app_task(void *pv)
{
    (void) pv;

    stdio_init_all();
    vTaskDelay(pdMS_TO_TICKS(1500));
    printf("\n[APP] start\n");

    // App O3 roda sempre, online ou offline
    o3_app_init(true, 4.0f);

    struct NetworkContext *nc = NULL;
    TCPTransport *t = NULL;

    const int      ioTimeoutMs        = 5000;
    const uint16_t keepAliveSec       = 60;
    const uint32_t connectTimeoutMs   = 5000;

    // contadores p/ escalar recuperação
    int tcp_fail   = 0;   // falhas consecutivas de TCP
    int conn_fail  = 0;   // falhas consecutivas de CONNECT
    int total_fail = 0;   // falhas gerais para decidir refazer Wi-Fi

    g_app_state = APP_STATE_WIFI_INIT;

    for (;;) {
        switch (g_app_state) {
        case APP_STATE_WIFI_INIT:
            printf("[WiFi] init...\n");
            if (wifi_init()) {
                printf("[WiFi] init OK\n");
                g_app_state = APP_STATE_WIFI_JOIN;
            } else {
                printf("[WiFi] init FAILED, retry in 3s\n");
                vTaskDelay(pdMS_TO_TICKS(3000));
            }
            break;

        case APP_STATE_WIFI_JOIN:
            printf("[WiFi] join SSID=\"%s\" ...\n", WIFI_SSID);
            if (wifi_join(WIFI_SSID, WIFI_PASSWORD, WIFI_RETRIES)) {
                printf("[WiFi] connected\n");
                // zera contadores ao conseguir link
                tcp_fail = conn_fail = total_fail = 0;
                g_app_state = APP_STATE_AGENT_INIT;
            } else {
                printf("[WiFi] join FAILED, retry in 5s\n");
                vTaskDelay(pdMS_TO_TICKS(5000));
            }
            break;

        case APP_STATE_AGENT_INIT:
            printf("[MQTT] Agent init...\n");
            if (MyMQTTAgent_Init()) {
                printf("[MQTT] Agent init OK\n");
                // **sempre re-adquire o contexto/transport após (re)inicializar o Agent**
                nc = tcp_getNetworkContext();
                t  = (TCPTransport *) (nc ? nc->tcpTransport : NULL);

                tcp_fail = conn_fail = 0; // reset progressivo
                g_app_state = APP_STATE_TCP_CONNECT;
            } else {
                printf("[MQTT] Agent init FAILED, retry in 3s\n");
                vTaskDelay(pdMS_TO_TICKS(3000));
            }
            break;

        case APP_STATE_TCP_CONNECT:
            if (!t) {
                // caso raro: Agent não entregou contexto válido
                printf("[MQTT] Transport NULL, reinit Agent\n");
                g_app_state = APP_STATE_AGENT_INIT;
                vTaskDelay(pdMS_TO_TICKS(500));
                break;
            }

            printf("[MQTT] TCP connecting %s:%d ...\n", MQTT_HOST, (int)MQTT_PORT);
            if (tcpTransport_connect(t, MQTT_HOST, MQTT_PORT, ioTimeoutMs)) {
                printf("[MQTT] TCP connected\n");
                tcp_fail = 0;
                g_app_state = APP_STATE_MQTT_CONNECT;
            } else {
                printf("[MQTT] TCP connect FAILED\n");
                tcp_fail++; total_fail++;

                // backoff curto
                vTaskDelay(pdMS_TO_TICKS(1500));

                // após algumas falhas de TCP, faça uma limpeza do Agent para garantir estado novo
                if (tcp_fail >= 4) {
                    printf("[MQTT] many TCP fails -> reinit Agent\n");
                    tcpTransport_close(t);
                    t = NULL;
                    tcp_fail = 0;
                    g_app_state = APP_STATE_AGENT_INIT;
                } else {
                    g_app_state = APP_STATE_NO_BROKER; // broker pode estar fora do ar
                }

                // se acumulou muitas falhas gerais, refaça também o Wi-Fi join
                if (total_fail >= 15) {
                    printf("[NET] too many failures -> redo Wi-Fi join\n");
                    total_fail = 0;
                    g_app_state = APP_STATE_WIFI_JOIN;
                    vTaskDelay(pdMS_TO_TICKS(1000));
                }
            }
            break;

        case APP_STATE_MQTT_CONNECT:
            printf("[MQTT] CONNECT...\n");
            if (MyMQTTAgent_Connect(MQTT_CLIENT, true, keepAliveSec,
                                    MQTT_USER, MQTT_PASSWD, NULL, connectTimeoutMs)) {
                printf("[MQTT] CONNECT OK\n");
                conn_fail  = 0;
                total_fail = 0;                 // <<< NEW: zera acumulado ao conectar
                g_app_state = APP_STATE_CONNECTED;
            } else {
                printf("[MQTT] CONNECT FAILED\n");
                conn_fail++; total_fail++;

                if (t) tcpTransport_close(t);
                t = NULL;

                vTaskDelay(pdMS_TO_TICKS(1500));

                if (conn_fail >= 4) {
                    printf("[MQTT] many CONNECT fails -> reinit Agent\n");
                    conn_fail = 0;
                    g_app_state = APP_STATE_AGENT_INIT;
                } else {
                    g_app_state = APP_STATE_NO_BROKER;
                }

                if (total_fail >= 15) {
                    printf("[NET] too many failures -> redo Wi-Fi join\n");
                    total_fail = 0;
                    g_app_state = APP_STATE_WIFI_JOIN;
                    vTaskDelay(pdMS_TO_TICKS(1000));
                }
            }
            break;

        case APP_STATE_CONNECTED:
            // Online — outras tasks publicam.
            // IMPORTANTE: só mude para DISCONNECTED se o Publish falhar.
            vTaskDelay(pdMS_TO_TICKS(800));
            break;

        case APP_STATE_DISCONNECTED:
            printf("[MQTT] disconnected -> resetting TCP\n");
            if (t) tcpTransport_close(t);
            t = NULL;
            g_app_state = APP_STATE_TCP_CONNECT;
            vTaskDelay(pdMS_TO_TICKS(800));
            break;

        case APP_STATE_NO_BROKER:
            // Broker fora do ar: pequeno respiro antes de tentar de novo
            vTaskDelay(pdMS_TO_TICKS(500));   // <<< NEW: evita hot-loop
            g_app_state = APP_STATE_TCP_CONNECT;
            break;

        case APP_STATE_INIT:
        case APP_STATE_ERROR:
        default:
            g_app_state = APP_STATE_WIFI_INIT;
            vTaskDelay(pdMS_TO_TICKS(500));
            break;
        }
    }
}



int main(void)
{   
    runTimeStats();
    // NADA de Wi-Fi aqui fora — deixe para a task!
    xTaskCreate(app_task, "app", 4096, NULL, tskIDLE_PRIORITY + 1, NULL);
    
    vTaskStartScheduler();

    // nunca deve chegar aqui
    while (1) { 
    }
    return 0;
}


void runTimeStats() {
    TaskStatus_t *pxTaskStatusArray;
    volatile UBaseType_t uxArraySize, x;
    unsigned long ulTotalRunTime;

    /* Take a snapshot of the number of tasks in case it changes while this
    function is executing. */
    uxArraySize = uxTaskGetNumberOfTasks();
    printf("Number of tasks %d\n", uxArraySize);

    /* Allocate a TaskStatus_t structure for each task.  An array could be
    allocated statically at compile time. */
    pxTaskStatusArray = (TaskStatus_t *)pvPortMalloc(uxArraySize * sizeof(TaskStatus_t));

    if (pxTaskStatusArray != NULL) {
        /* Generate raw status information about each task. */
        uxArraySize = uxTaskGetSystemState(pxTaskStatusArray,
                                           uxArraySize,
                                           &ulTotalRunTime);

        /* For each populated position in the pxTaskStatusArray array,
        format the raw data as human readable ASCII data. */
        for (x = 0; x < uxArraySize; x++) {
            printf("Task: %d \t cPri:%d \t bPri:%d \t hw:%d \t%s\n",
                   pxTaskStatusArray[x].xTaskNumber,
                   pxTaskStatusArray[x].uxCurrentPriority,
                   pxTaskStatusArray[x].uxBasePriority,
                   pxTaskStatusArray[x].usStackHighWaterMark,
                   pxTaskStatusArray[x].pcTaskName);
        }

        /* The array is no longer needed, free the memory it consumes. */
        vPortFree(pxTaskStatusArray);
    } else {
        printf("Failed to allocate space for stats\n");
    }

    HeapStats_t heapStats;
    vPortGetHeapStats(&heapStats);
    printf("HEAP avl: %d, blocks %d, alloc: %d, free: %d\n",
           heapStats.xAvailableHeapSpaceInBytes,
           heapStats.xNumberOfFreeBlocks,
           heapStats.xNumberOfSuccessfulAllocations,
           heapStats.xNumberOfSuccessfulFrees);
}


