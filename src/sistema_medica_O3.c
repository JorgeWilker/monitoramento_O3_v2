#include <stdio.h>
#include "pico/stdlib.h"
#include "include/buzzer.h"
#include "include/uart.h"
#include "include/ZE14O3.h"
#include "include/motor_de_passo.h"

int main() {
    stdio_init_all();

    uart_init_custom();

    ZE14_t sensor;
    ze14_init(&sensor, uart_available, uart_read, uart_begin);

    while (true) {
        float ppm = ze14_get_ppm(&sensor);
        if (ppm >= 0) {
            printf("Ozônio: %.1f ppm\n", ppm);
        } else {
            printf("Erro na leitura do sensor: %.1f\n", ppm);
        }
        sleep_ms(1000);
    }
}
