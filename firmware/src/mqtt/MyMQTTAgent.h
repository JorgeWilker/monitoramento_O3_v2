#pragma once
#include <stdbool.h>
#include <stddef.h>
#include "core_mqtt.h"          // para MQTTQoS_t, MQTTPublishInfo_t

#ifdef __cplusplus
extern "C" {
#endif

// Callback de aplicação para mensagens recebidas em tópicos inscritos
typedef void (*MyMQTTAgent_MessageCallback)( const MQTTPublishInfo_t * pub );

// Inicializa o Agent (fila, message interface, buffer e task do Agent)
bool MyMQTTAgent_Init(void);

// Conecta ao broker via Agent (usa MQTTAgent_Connect com args novos)
bool MyMQTTAgent_Connect( const char * clientId,
                          bool cleanSession,
                          uint16_t keepAliveSec,
                          const char * username,        // pode ser NULL
                          const char * password,        // pode ser NULL
                          const MQTTPublishInfo_t * willOpt, // pode ser NULL
                          uint32_t connectTimeoutMs );

// Inscreve em um tópico e registra callback
bool MyMQTTAgent_Subscribe( const char * topic,
                            MQTTQoS_t qos,
                            MyMQTTAgent_MessageCallback cb );

// Publica em um tópico (QoS0/1)
bool MyMQTTAgent_Publish( const char * topic,
                          const void * payload,
                          size_t len,
                          MQTTQoS_t qos );

// Reinscreve todos os tópicos registrados (para reconexão sem sessão)
bool MyMQTTAgent_ResubscribeAll(void);

// Opcional: PING manual (health check)
bool MyMQTTAgent_Ping(void);

#ifdef __cplusplus
}
#endif
