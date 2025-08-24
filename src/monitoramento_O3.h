#include <FreeRTOS.h>
#include <task.h>
#include <queue.h>
#include <semphr.h>
#include "event_groups.h"

// ---- Configuração de build/execução ----
#define STACK_BOOT      4096
#define STACK_SENSOR    4096
#define STACK_ALARME    4096
#define PRIO_BOOT       1
#define PRIO_SENSOR     3
#define PRIO_ALARME     2
#define PERIODO_SENSOR_MS 1000


// ---- IPC/RTOS ----
typedef struct {
    float ppm;                 // >= 0 válido; < 0 códigos de erro (-1…-4) conforme seu driver
    bool  via_ativo;           // true: leitura via modo ativo; false: via comando passivo (0x86)
    bool  frame_ok;            // true se frame válido foi lido (especialmente passivo)
    uint8_t frame_raw[20];     // bytes lidos em passivo para log/decodificação
    int    frame_len;          // comprimento em bytes do frame_raw
} medida_o3_t;


/* Inicializa o módulo (cria fila/mutex/event group e agenda as tasks). NÃO inicia o scheduler. */
void o3_app_init(bool modo_teste, float ppm_simulado);

/* alterar modo de teste em runtime. */
void o3_app_set_modo_teste(bool modo_teste, float ppm_simulado);

/* Acesso aos IPCs se outro módulo precisar observar leituras/flags. */
QueueHandle_t      o3_app_queue(void);
EventGroupHandle_t o3_app_flags(void);


static void task_bootstrap(void *arg);