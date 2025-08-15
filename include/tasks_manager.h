// task_comm.h — tipos compartilhados e protótipos
#ifndef TASK_COMM_H
#define TASK_COMM_H
#include "FreeRTOS.h"            // Biblioteca principal do FreeRTOS
#include "queue.h"
#include <stdint.h>


typedef enum {
    WIFI_UP,           // Wi‑Fi conectado (IP pronto)
    WIFI_DOWN, 
    WIFI_CONNECTING,        // Wi‑Fi caiu
    MQTT_SEND,         // solicitar envio de payload
    MQTT_FORCE_RECONNECT
} mqtt_action_t;
    

extern QueueHandle_t msg_send_queue;
extern QueueHandle_t msg_receive_queue;

void wifi_manager_task(void *pvParameters);
void mqtt_manager_task(void *pvParameters);



#endif // TASK_COMM_H
