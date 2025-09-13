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

static void app_task(void *pv)
{
    (void) pv;

    // Se quiser logs USB/UART:
    stdio_init_all();
    vTaskDelay(pdMS_TO_TICKS(1500));
    printf("\n[APP] start\n");

    // 1) Wi-Fi: faça init/join **depois** do scheduler (estamos numa task)
    printf("[WiFi] init...\n");
    if (!wifi_init()) {
        printf("[WiFi] init FAILED\n");
        goto done;
    }
    printf("[WiFi] join SSID=\"%s\" ...\n", WIFI_SSID);
    if (!wifi_join(WIFI_SSID, WIFI_PASSWORD, WIFI_RETRIES)) {
        printf("[WiFi] join FAILED\n");
        goto done;
    }
    printf("[WiFi] connected\n");

    // 2) Inicializa o Agent (fila + task interna do Agent)
    if (!MyMQTTAgent_Init()) {
        printf("[MQTT] Agent init FAILED\n");
        goto done;
    }
    printf("[MQTT] Agent init OK\n");

    // 3) Abre TCP para o broker
    struct NetworkContext *nc = tcp_getNetworkContext();
    TCPTransport *t = (TCPTransport *) nc->tcpTransport;
    const int ioTimeoutMs = 5000;

    for (;;) {
        printf("[MQTT] TCP connecting %s:%d ...\n", MQTT_HOST, (int)MQTT_PORT);
        if (tcpTransport_connect(t, MQTT_HOST, MQTT_PORT, ioTimeoutMs)) {
            printf("[MQTT] TCP connected\n");
            break;
        }
        printf("[MQTT] TCP connect FAILED, retry in 2s\n");
        vTaskDelay(pdMS_TO_TICKS(2000));
    }

    // 4) MQTT CONNECT via Agent
    const uint16_t keepAliveSec = 60;
    const uint32_t connectTimeoutMs = 5000;

    if (!MyMQTTAgent_Connect(MQTT_CLIENT,
                             true,                 // cleanSession
                             keepAliveSec,
                             MQTT_USER,
                             MQTT_PASSWD,
                             NULL,                 // sem Will
                             connectTimeoutMs)) {
        printf("[MQTT] CONNECT FAILED\n");
        tcpTransport_close(t);
        goto done;
    }
    printf("[MQTT] CONNECT OK\n");

    // 5) Publica uma mensagem de teste
    o3_app_init(true, 4.0f);  // Initialize the O3 monitoring system

done:
    printf("[APP] end\n");
    vTaskDelete(NULL);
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


