#include <stdio.h>
#include "pico/stdlib.h"
#include "include/tasks_manager.h"


#define LED_RED 13
#define LED_BLUE 12
#define LED_GREEN 11


void blink_led(int led_pin) {
    gpio_init(led_pin);
    gpio_set_dir(led_pin, GPIO_OUT);
    gpio_put(led_pin, 1);
    sleep_ms(200);
    gpio_put(led_pin, 0);
    sleep_ms(200);
    gpio_deinit(led_pin);
}

QueueHandle_t msg_receive_queue;
int main()
{
    stdio_init_all();
    
    sleep_ms(5000);
    
    printf("Iniciando monitoramento O3...\n");
    printf("heap livre: %u\n",(unsigned)xPortGetFreeHeapSize());
    msg_receive_queue=xQueueCreate(10, sizeof(mqtt_action_t));
    blink_led(LED_RED);
    printf("Fila de mensagens criada com sucesso!\n");
    xTaskCreate(wifi_manager_task, "WiFiManager", 2048, NULL, 1, NULL);
    xTaskCreate(mqtt_manager_task, "MQTTManager", 2048, NULL, 1, NULL);
    printf("Tarefas criadas com sucesso!\n");
    // Inicia o FreeRTOS scheduler
    printf("Iniciando o scheduler...\n");
    vTaskStartScheduler();

    while (true) {}
}
