#include "include/uart.h"
#include "hardware/uart.h"
#include "hardware/gpio.h"

#define UART_ID uart0
#define UART_BAUDRATE 9600

#define UART_TX_PIN 8  
#define UART_RX_PIN 9  

void uart_init_custom(void) {
    uart_init(UART_ID, UART_BAUDRATE);
    gpio_set_function(UART_TX_PIN, GPIO_FUNC_UART);
    gpio_set_function(UART_RX_PIN, GPIO_FUNC_UART);
}

int uart_available(void) {
    return uart_is_readable(UART_ID);
}

int uart_read(void) {
    if (uart_is_readable(UART_ID))
        return uart_getc(UART_ID);
    else
        return -1;
}

void uart_begin(uint32_t baudrate) {
    uart_init(UART_ID, baudrate);
}
