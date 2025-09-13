// Interface UART para comunicação com sensores médicos de ozônio
// Define protótipos para driver customizado ZE14-O3 em aplicações clínicas
// Sistema otimizado para comunicação estável em ambiente hospitalar
// Autores: JORGE WILKER MAMEDE DE ANDRADE, MAURICIO GONÇALES,
//          ROGER DE LIMA ARAUJO DE MELO, GUILHERME ALVES DOS SANTOS
// Setembro de 2025

#ifndef UART_H
#define UART_H

#include <stdint.h>

// Protótipos de funções para interface UART médica
void uart_init_custom(void);            // Inicialização para sensor ZE14-O3
int uart_available(void);               // Verificação de dados disponíveis
int uart_read(void);                    // Leitura não-bloqueante de byte
void uart_begin(uint32_t baudrate);     // Configuração dinâmica de baud rate

#endif
