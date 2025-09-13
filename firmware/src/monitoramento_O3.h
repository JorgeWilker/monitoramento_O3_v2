#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"
#include "event_groups.h"
#include "MyMQTTAgent.h"

/* Medida publicada para MQTT e usada por alarme/UI */
typedef struct {
    float     ppm;
    bool      via_ativo;   // true=ativo, false=passivo
    uint32_t  ts_ms;       // ms desde o boot
} medida_o3_t;


#define STACK_BOOT      4096
#define STACK_SENSOR    4096
#define STACK_ALARME    2048
#define STACK_MQTT      4096

#define PRIO_BOOT       (tskIDLE_PRIORITY + 3)
#define PRIO_SENSOR     (tskIDLE_PRIORITY + 3)
#define PRIO_ALARME     (tskIDLE_PRIORITY + 2)
#define PRIO_MQTT       (tskIDLE_PRIORITY + 2)

#define EG_BIT_NEW_DATA     (1u << 0)
#define EG_BIT_SENSOR_ATIVO (1u << 1)

static QueueHandle_t q_alarm = NULL;  // fila para task_alarme
static QueueHandle_t q_mqtt  = NULL;  // fila para task_mqtt_pub
static SemaphoreHandle_t  mtx_uart  = NULL;
static SemaphoreHandle_t  mtx_pwm   = NULL;
static SemaphoreHandle_t  mtx_last  = NULL;
static EventGroupHandle_t eg_flags  = NULL;

static volatile bool      g_modo_teste = false;
static float              g_ppm_teste_simulado = 2.5f;

#define TOPIC_PPM "clinica/ozonio/ppm"

/* API */
void          o3_app_init(bool modo_teste, float ppm_simulado);
void          o3_app_set_modo_teste(bool modo_teste, float ppm_simulado);
QueueHandle_t o3_app_queue(void);
