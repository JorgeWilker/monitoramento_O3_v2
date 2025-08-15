#include <stdio.h>
#include <stdint.h>
#include <string.h>  
#include "pico/stdlib.h"
#include "include/ZE14O3.h"

// Constantes do sensor
#define ZE14_BAUD_RATE     9600
#define ZE14_MSG_LENGTH    9

// Função para inicializar o sensor
void ze14_init(ZE14_t *sensor,
               int (*avail_func)(void),
               int (*read_func)(void),
               void (*begin_func)(uint32_t))
{
    sensor->serial_available = avail_func;
    sensor->serial_read      = read_func;
    sensor->serial_begin     = begin_func;

    if (sensor->serial_begin) {
        sensor->serial_begin(ZE14_BAUD_RATE);
    }
}

// Cálculo do checksum
uint8_t ze14_calculate_checksum(uint8_t msg[ZE14_MSG_LENGTH])
{
    uint8_t bytesum = 0;
    for (uint8_t i = 1; i <= ZE14_MSG_LENGTH - 2; i++) {
        bytesum += msg[i];
    }
    return (uint8_t)(~bytesum + 1);
}

// Leitura no modo ativo
float ze14_get_active_data(ZE14_t *sensor)
{
    uint8_t serial_buffer[64];
    uint8_t message_buffer[ZE14_MSG_LENGTH];
    memset(serial_buffer, 0, sizeof(serial_buffer));
    memset(message_buffer, 0, sizeof(message_buffer));

    int8_t counter = 0;

    if (sensor->serial_available && sensor->serial_available() >= ZE14_MSG_LENGTH) {
        // Lê todos os bytes disponíveis
        while (sensor->serial_available() > 0 && counter < (int)sizeof(serial_buffer)) {
            int val = sensor->serial_read();
            if (val >= 0) {
                serial_buffer[counter++] = (uint8_t)val;
            }
        }

        // Procura última mensagem completa
        for (int8_t i = (sizeof(serial_buffer) - 1); i >= 0; i--) {
            if ((serial_buffer[i]     == 0xFF) &&
                (serial_buffer[i + 1] == 0x2A) &&
                (serial_buffer[i + 2] == 0x03) &&
                ((i + ZE14_MSG_LENGTH - 1) < (int)sizeof(serial_buffer)))
            {
                for (int8_t k = 0; k < ZE14_MSG_LENGTH; k++) {
                    message_buffer[k] = serial_buffer[i + k];
                }
                break;
            }
        }

        // Validação e conversão para ppm
        if ((message_buffer[0] == 0xFF) &&
            (message_buffer[1] == 0x2A) &&
            (message_buffer[2] == 0x03) &&
            (message_buffer[8] == ze14_calculate_checksum(message_buffer)))
        {
            float ppm = ((message_buffer[4] * 256) + message_buffer[5]) * 0.1f;
            if (ppm > 100) {
                return -3.0f; // acima do alcance
            } else if (ppm < 0) {
                return -2.0f; // abaixo do alcance
            } else {
                return ppm;
            }
        } else {
            return -1.0f; // leitura inválida
        }
    } else {
        return -4.0f; // sem mensagem no buffer
    }
}

// Função de leitura principal (igual ao getPPM do original)
float ze14_get_ppm(ZE14_t *sensor)
{
    return ze14_get_active_data(sensor);
}