#ifndef UART_H
#define UART_H

#include <stdint.h>

void uart_init_custom(void);
int uart_available(void);
int uart_read(void);
void uart_begin(uint32_t baudrate);

#endif
