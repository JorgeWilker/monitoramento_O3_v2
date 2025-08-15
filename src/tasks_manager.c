#include "mqtt_communication.h"
#include "wifi_connection.h"
#include "tasks_manager.h"
#include <stdio.h>


void mqtt_manager_task(void *pvParameters) {
    // Configurações do cliente MQTT
    const char *client_id = "Bitdog";
    const char *broker_ip = "192.168.15.4";

    
    // Inscreve-se em um tópico específico
    const char *topic = "monitoramento/O3/data";
    printf("Iniciando MQTT...\n");

    while(1){
        mqtt_action_t action;
        if(xQueueReceive(msg_receive_queue, &action, portMAX_DELAY)) {
            // Processa a mensagem recebida
            if (action == WIFI_UP) {
                // Inicia comunicação MQTT
                printf("Wi-Fi conectado, iniciando MQTT...\n");
                mqtt_setup(client_id, broker_ip, NULL, NULL, NULL, NULL);
                subscribe_to_topic(topic, 1);
            } else if (action == WIFI_DOWN) {
                // Lógica para ligar o Wi-Fi
                printf("Ligando Wi-Fi...\n");
            } else if (action == MQTT_SEND) {
                printf("Enviando dados via MQTT...\n");
                // Lógica para enviar dados via MQTT
                mqtt_comm_publish(topic, (const uint8_t *)"Dados de teste", 15);
            }else if (action == MQTT_FORCE_RECONNECT) {
                // Força reconexão MQTT
                printf("Forçando reconexão MQTT...\n");
                mqtt_setup(client_id, broker_ip, NULL, NULL, NULL, NULL);
            }else if(action == WIFI_CONNECTING) {
                // Lógica para conectar ao Wi-Fi
                printf("Esperando conexão Wi-Fi...\n");
            }
        }
        vTaskDelay(pdMS_TO_TICKS(50));
    }      
}

void wifi_manager_task(void *pvParameters) {
    const char *ssid = "MAURICIO 1632";
    const char *password = "U560y0>6";
    printf("Iniciando Wi-Fi...\n");
    TaskHandle_t self = xTaskGetCurrentTaskHandle();
    wifi_events_set_notify_task(self);
    TickType_t backoff = pdMS_TO_TICKS(1000), bkmax = pdMS_TO_TICKS(60000);
    while(1) {
        mqtt_action_t connecting = WIFI_CONNECTING;
        // Fase 1: tentar conectar (sem bloquear em notificação)
        xQueueSend(msg_receive_queue, &connecting, 0);
        while (!connect_to_wifi(ssid, password)) {
            printf("Tentando reconectar Wi-Fi...\n");
            mqtt_action_t down = WIFI_DOWN;
            xQueueSend(msg_receive_queue, &down, 0);      // não trava o scheduler
            vTaskDelay(backoff);
            if (backoff < bkmax) backoff <<= 1;           // backoff exponencial
        }

        // Conectou: zera backoff e avisa MQTT
        backoff = pdMS_TO_TICKS(1000);
        mqtt_action_t up = WIFI_UP;
        xQueueSend(msg_receive_queue, &up, 0);
        printf("Wi-Fi conectado com sucesso!\n");
        // Fase 2: dorme até o callback avisar que caiu
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

        // Acordou por desconexão: avisa MQTT e volta a tentar
        mqtt_action_t down = WIFI_DOWN;
        xQueueSend(msg_receive_queue, &down, 0);
    }
}

    