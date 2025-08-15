#ifndef ZE14O3_H
#define ZE14O3_H

#include "pico/stdlib.h"

#define ZE14_BAUD_RATE     9600
#define ZE14_MSG_LENGTH    9

typedef struct {
    int  (*serial_available)(void);
    int  (*serial_read)(void);
    void (*serial_begin)(uint32_t baudrate);
} ZE14_t;

void ze14_init(ZE14_t *sensor, int (*avail_func)(void),int (*read_func)(void),void (*begin_func)(uint32_t));
uint8_t ze14_calculate_checksum(uint8_t msg[ZE14_MSG_LENGTH]);
float ze14_get_active_data(ZE14_t *sensor);
float ze14_get_ppm(ZE14_t *sensor);

#endif