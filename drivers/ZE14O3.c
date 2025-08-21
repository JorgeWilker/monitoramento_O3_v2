// Driver para sensor de ozônio ZE14-O3 da Winsen em aplicações médicas
// Implementa protocolo de comunicação específico para monitoramento clínico
// Sistema otimizado para detecção precisa em ambientes de ozonioterapia
// Validação rigorosa de protocolo com suporte a múltiplas unidades
// Autores: JORGE WILKER MAMEDE DE ANDRADE, MAURICIO GONÇALES,
//          ROGER DE LIMA ARAUJO DE MELO, GUILHERME ALVES DOS SANTOS
// Agosto de 2025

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

// Função de validação com exemplo da tabela de protocolo
// Valida se uma mensagem corresponde ao formato esperado do ZE14-O3
bool ze14_validate_example_message(uint8_t msg[ZE14_MSG_LENGTH])
{
    // Exemplo da tabela: 0xFF 0x2A 0x03 0x01 0x01 0x90 0x03 0xE8 0x56
    uint8_t expected_msg[ZE14_MSG_LENGTH] = {
        0xFF,  // Byte 0: Start Byte
        0x2A,  // Byte 1: Gas type (O3)
        0x03,  // Byte 2: Unit (ppm)
        0x01,  // Byte 3: Decimal places (1)
        0x01,  // Byte 4: Concentration High Byte (exemplo: 0x01)
        0x90,  // Byte 5: Concentration Low Byte (exemplo: 0x90) = 0x0190 = 400 * 0.1 = 40.0 ppm
        0x03,  // Byte 6: Full Range High Byte (0x03)
        0xE8,  // Byte 7: Full Range Low Byte (0xE8) = 0x03E8 = 1000 = 100.0 ppm range
        0x56   // Byte 8: Checksum (exemplo calculado)
    };
    
    printf("🔍 VALIDAÇÃO EXEMPLO DA TABELA:\n");
    for (int i = 0; i < ZE14_MSG_LENGTH; i++) {
        printf("   • Byte %d: Recebido=0x%02X, Esperado=0x%02X %s\n", 
               i, msg[i], expected_msg[i], 
               (msg[i] == expected_msg[i]) ? "✅" : "❌");
    }
    
    // Retorna true se corresponder ao exemplo da tabela
    for (int i = 0; i < ZE14_MSG_LENGTH; i++) {
        if (msg[i] != expected_msg[i]) {
            return false;
        }
    }
    return true;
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
        if ((message_buffer[0] == 0xFF) &&              // Byte 0: Start Byte
            (message_buffer[1] == 0x2A) &&              // Byte 1: Gas type (O3)
            ((message_buffer[2] == 0x03) || (message_buffer[2] == 0x04)) && // Byte 2: Unit (0x03=ppm ou 0x04=mg/m³)
            (message_buffer[3] == 0x01) &&              // Byte 3: Decimal places (1)
            (message_buffer[8] == ze14_calculate_checksum(message_buffer)))  // Byte 8: Checksum
        {
            // Validação da faixa máxima do sensor (Bytes 6-7)
            uint16_t sensor_range = (message_buffer[6] << 8) | message_buffer[7];
            uint16_t expected_range = 1000;             // 1000 = 100.0 ppm range (0x03 0xE8)
            
            // Debug detalhado dos bytes de faixa
            printf("🔍 DEBUG FAIXA: Byte6=0x%02X, Byte7=0x%02X, Combined=0x%04X (%d)\n", 
                   message_buffer[6], message_buffer[7], sensor_range, sensor_range);
            printf("🎯 ESPERADO: 0x03E8 (%d) = 100 ppm range\n", expected_range);
            
            if (sensor_range != expected_range) {       // Validação rigorosa da faixa
                printf("❌ FAIXA INCORRETA: sensor=%d, esperado=%d\n", sensor_range, expected_range);
                return -5.0f;                           // Sensor fora da especificação
            } else {
                printf("✅ FAIXA CORRETA: %d (100 ppm)\n", sensor_range);
            }
            
            // Decodificação da concentração segundo especificação Winsen (Bytes 4-5)
            uint16_t raw_value = (message_buffer[4] << 8) | message_buffer[5];
            float concentracao = raw_value * 0.1f;
            float ppm;  // Sempre retornar em ppm para compatibilidade
            
            // Considerar unidade conforme Byte 2
            if (message_buffer[2] == 0x03) {
                // Já está em ppm
                ppm = concentracao;
            } else if (message_buffer[2] == 0x04) {
                // Convertendo mg/m³ para ppm (Ozônio: 1 ppm ≈ 2.0 mg/m³ a 20°C)
                ppm = concentracao / 2.0f;
                printf("🔄 CONVERSÃO: %.1f mg/m³ → %.1f ppm\n", concentracao, ppm);
            } else {
                // Fallback para ppm
                ppm = concentracao;
            }
            
            // Debug detalhado dos bytes recebidos
            printf("🔍 DEBUG PROTOCOLO ZE14-O3:\n");
            printf("   • Byte 0 (Start): 0x%02X ✅\n", message_buffer[0]);
            printf("   • Byte 1 (Gas O3): 0x%02X ✅\n", message_buffer[1]);
            if (message_buffer[2] == 0x03) {
                printf("   • Byte 2 (Unit ppm): 0x%02X ✅\n", message_buffer[2]);
            } else if (message_buffer[2] == 0x04) {
                printf("   • Byte 2 (Unit mg/m³): 0x%02X ✅\n", message_buffer[2]);
            }
            printf("   • Byte 3 (Decimal): 0x%02X ✅\n", message_buffer[3]);
            printf("   • Byte 4 (Conc High): 0x%02X\n", message_buffer[4]);
            printf("   • Byte 5 (Conc Low): 0x%02X\n", message_buffer[5]);
            printf("   • Byte 6 (Range High): 0x%02X\n", message_buffer[6]);
            printf("   • Byte 7 (Range Low): 0x%02X\n", message_buffer[7]);
            printf("   • Byte 8 (Checksum): 0x%02X ✅\n", message_buffer[8]);
            printf("   • Concentração calculada: %.1f ppm\n", ppm);
            printf("   • Faixa do sensor: %d (100 ppm)\n", sensor_range);
            
            // Validação rigorosa de faixa operacional para segurança médica
            if (ppm > 100) {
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