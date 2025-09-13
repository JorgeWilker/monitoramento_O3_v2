// Interface para sensor de ozônio ZE14-O3 da Winsen em aplicações médicas
// Define estruturas e protótipos para monitoramento clínico de ozônio
// Implementa protocolo UART com validação rigorosa para aplicações críticas
// Autores: JORGE WILKER MAMEDE DE ANDRADE, MAURICIO GONÇALES,
//          ROGER DE LIMA ARAUJO DE MELO, GUILHERME ALVES DOS SANTOS
// Setembro de 2025

#ifndef ZE14O3_H
#define ZE14O3_H

#include "pico/stdlib.h"

// Constantes do protocolo ZE14-O3 para aplicações médicas
#define ZE14_BAUD_RATE     9600         // Taxa de comunicação padrão Winsen
#define ZE14_MSG_LENGTH    9            // Tamanho fixo do frame de dados

// Estrutura de controle do sensor ZE14-O3 para sistemas críticos
// Implementa callbacks para abstração da camada de comunicação
typedef struct {
    int  (*serial_available)(void);     // Callback: verificação dados disponíveis
    int  (*serial_read)(void);          // Callback: leitura de byte único
    void (*serial_begin)(uint32_t baudrate);  // Callback: configuração UART
} ZE14_t;

// Protótipos para controle do sensor de ozônio médico
void ze14_init(ZE14_t *sensor, int (*avail_func)(void),int (*read_func)(void),void (*begin_func)(uint32_t));  // Inicialização com callbacks
uint8_t ze14_calculate_checksum(uint8_t msg[ZE14_MSG_LENGTH]);  // Verificação integridade protocolo
bool ze14_validate_example_message(uint8_t msg[ZE14_MSG_LENGTH]);  // Validação exemplo da tabela
float ze14_get_active_data(ZE14_t *sensor);                    // Processamento modo ativo
float ze14_get_ppm(ZE14_t *sensor);                            // Interface principal leitura PPM

#endif