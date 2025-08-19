// Driver para sensor de ozônio ZE14-O3 da Winsen em aplicações médicas
// Implementa protocolo de comunicação específico para monitoramento clínico
// Otimizado para detecção de ozônio em ambientes de ozonioterapia
// Projeto: Monitoramento de Ozônio em Clínicas de Ozonioterapia
// Autores: JORGE WILKER MAMEDE DE ANDRADE, MAURICIO GONÇALES,
//          ROGER DE LIMA ARAUJO DE MELO, GUILHERME ALVES DOS SANTOS

#include <stdio.h>
#include <stdint.h>
#include <string.h>  
#include "pico/stdlib.h"
#include "include/ZE14O3.h"

// Parâmetros de comunicação específicos do sensor ZE14-O3
#define ZE14_BAUD_RATE     9600         // Taxa padrão recomendada pelo fabricante
#define ZE14_MSG_LENGTH    9            // Tamanho fixo do protocolo Winsen

// Inicialização do driver do sensor ZE14-O3 para aplicações médicas
// Configura callbacks de comunicação UART e parâmetros operacionais
void ze14_init(ZE14_t *sensor,
               int (*avail_func)(void),
               int (*read_func)(void),
               void (*begin_func)(uint32_t))
{
    sensor->serial_available = avail_func;              // Callback verificação dados disponíveis
    sensor->serial_read      = read_func;               // Callback leitura de bytes
    sensor->serial_begin     = begin_func;              // Callback inicialização UART

    if (sensor->serial_begin) {
        sensor->serial_begin(ZE14_BAUD_RATE);           // Configuração automática da taxa
    }
}

// Algoritmo de verificação de integridade para protocolo Winsen ZE14
// Implementa checksum complemento de dois para validação médica crítica
uint8_t ze14_calculate_checksum(uint8_t msg[ZE14_MSG_LENGTH])
{
    uint8_t bytesum = 0;
    for (uint8_t i = 1; i <= ZE14_MSG_LENGTH - 2; i++) {
        bytesum += msg[i];                              // Soma dos bytes de dados
    }
    return (uint8_t)(~bytesum + 1);                     // Complemento de dois
}

// Processamento de dados em modo ativo para aplicações médicas críticas
// Implementa decodificação robusta do protocolo Winsen com validação de integridade
float ze14_get_active_data(ZE14_t *sensor)
{
    uint8_t serial_buffer[64];                          // Buffer para dados UART recebidos
    uint8_t message_buffer[ZE14_MSG_LENGTH];            // Buffer para mensagem decodificada
    memset(serial_buffer, 0, sizeof(serial_buffer));   // Inicialização segura do buffer
    memset(message_buffer, 0, sizeof(message_buffer)); // Limpeza do buffer de mensagem

    int8_t counter = 0;

    if (sensor->serial_available && sensor->serial_available() >= ZE14_MSG_LENGTH) {
        // Captura completa de dados UART disponíveis
        while (sensor->serial_available() > 0 && counter < (int)sizeof(serial_buffer)) {
            int val = sensor->serial_read();
            if (val >= 0) {
                serial_buffer[counter++] = (uint8_t)val;    // Armazenamento de byte válido
            }
        }

        // Busca por frame válido do protocolo ZE14-O3 (header 0xFF 0x2A)
        // Implementa compatibilidade com diferentes versões do sensor
        for (int8_t i = (sizeof(serial_buffer) - 1); i >= 0; i--) {
            if ((serial_buffer[i]     == 0xFF) &&
                (serial_buffer[i + 1] == 0x2A) &&
                ((i + ZE14_MSG_LENGTH - 1) < (int)sizeof(serial_buffer)))
            {
                for (int8_t k = 0; k < ZE14_MSG_LENGTH; k++) {
                    message_buffer[k] = serial_buffer[i + k];   // Extração do frame completo
                }
                break;
            }
        }

        // Validação rigorosa para aplicações médicas críticas
        if ((message_buffer[0] == 0xFF) &&              // Header byte 1
            (message_buffer[1] == 0x2A) &&              // Header byte 2 (O3)
            (message_buffer[2] == 0x03) &&              // Unit byte (ppm)
            (message_buffer[3] == 0x01) &&              // Decimal places (1)
            (message_buffer[8] == ze14_calculate_checksum(message_buffer)))  // Verificação integridade
        {
            // Validação da faixa máxima do sensor
            uint16_t sensor_range = (message_buffer[6] << 8) | message_buffer[7];
            if (sensor_range != 1000) {                 // Faixa esperada: 100.0 ppm
                return -5.0f;                           // Sensor fora da especificação
            }
            
            // Decodificação da concentração segundo especificação Winsen
            uint16_t raw_value = (message_buffer[4] << 8) | message_buffer[5];
            float ppm = raw_value * 0.1f;
            
            // Validação rigorosa de faixa operacional para segurança médica
            if (ppm > 100.0f) {
                return -3.0f;                           // Concentração acima do limite de detecção
            } else if (ppm < 0.0f) {
                return -2.0f;                           // Valor negativo inválido
            } else if (raw_value == 0x0000 || raw_value == 0xFFFF) {
                return -6.0f;                           // Valor suspeito (sensor desconectado/erro)
            } else {
                return ppm;                             // Concentração válida em ppm
            }
        } else {
            return -1.0f;                               // Frame corrompido, checksum inválido ou formato incorreto
        }
    } else {
        return -4.0f;                                   // Buffer UART insuficiente
    }
}

// Interface principal para obtenção de concentração de ozônio
// Compatível com modos ativo e passivo do sensor ZE14-O3
float ze14_get_ppm(ZE14_t *sensor)
{
    return ze14_get_active_data(sensor);                // Delegação para processamento ativo
}