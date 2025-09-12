// Driver UART para comunicação com sensor ZE14-O3 de ozônio
// Implementa interface personalizada para protocolo de sensores médicos
// Sistema configurado para UART1 em GPIO 8/9 com estabilidade aprimorada
// Interface otimizada para comunicação crítica em ambiente hospitalar
// Autores: JORGE WILKER MAMEDE DE ANDRADE, MAURICIO GONÇALES,
//          ROGER DE LIMA ARAUJO DE MELO, GUILHERME ALVES DOS SANTOS
// Setembro de 2025

#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "hardware/uart.h"
#include "uart.h"

// Configurações específicas para comunicação com sensor ZE14-O3
#define UART_ID uart1                   // UART1 selecionada para comunicação com sensor
#define UART_BAUDRATE 9600              // Taxa padrão recomendada pelo fabricante Winsen

// Mapeamento GPIO otimizado para aplicações médicas
#define UART_TX_PIN 8                   // GPIO 8 - Transmissão para sensor ZE14-O3
#define UART_RX_PIN 9                   // GPIO 9 - Recepção de dados do sensor

// Inicialização customizada da interface UART para sensor de ozônio
// Configura hardware específico para comunicação médica de alta confiabilidade
void uart_init_custom(void) {
    uart_init(UART_ID, UART_BAUDRATE);                     // Configuração básica UART
    gpio_set_function(UART_TX_PIN, GPIO_FUNC_UART);        // Atribuição função TX ao GPIO
    gpio_set_function(UART_RX_PIN, GPIO_FUNC_UART);        // Atribuição função RX ao GPIO
}

// Verificação de disponibilidade de dados no buffer UART
// Retorna status de dados pendentes para leitura não-bloqueante
int uart_available(void) {
    return uart_is_readable(UART_ID);                       // Estado do buffer de recepção
}

// Leitura não-bloqueante de byte único do sensor
// Implementa tratamento de erro para comunicação robusta
int uart_read(void) {
    if (uart_is_readable(UART_ID))
        return uart_getc(UART_ID);                          // Retorna byte válido
    else
        return -1;                                          // Indica buffer vazio
}

// Reconfiguração dinâmica da taxa de transmissão
// Permite adaptação para diferentes modelos de sensores da série ZE14
void uart_begin(uint32_t baudrate) {
    uart_init(UART_ID, baudrate);                          // Aplicação de nova taxa
}
