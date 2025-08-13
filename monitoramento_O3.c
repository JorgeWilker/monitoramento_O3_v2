#include <stdio.h>
#include "pico/stdlib.h"
#include "include/tasks_manager.h"

QueueHandle_t msg_receive_queue;
int main()
{
    stdio_init_all();
    sleep_ms(2000);
    printf("Iniciando monitoramento O3...\n");
    printf("Heap livre inicial: %lu bytes\n", xPortGetFreeHeapSize());

    printf("Fila de mensagens criada com sucesso!\n");
    xTaskCreate(wifi_manager_task, "WiFiManager", 2048, NULL, 1, NULL);
    xTaskCreate(mqtt_manager_task, "MQTTManager", 2048, NULL, 1, NULL);
    printf("Tarefas criadas com sucesso!\n");
    // Inicia o FreeRTOS scheduler
    vTaskStartScheduler();

    while (true) {}
}
