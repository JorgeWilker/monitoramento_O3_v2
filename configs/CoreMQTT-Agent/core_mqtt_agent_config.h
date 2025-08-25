/***
 * Core MQTT Agent Config.
 */

#ifndef CORE_MQTT_AGENT_CONFIG_H_
#define CORE_MQTT_AGENT_CONFIG_H_


    #ifndef MQTT_COMMAND_CONTEXTS_POOL_SIZE
    #define MQTT_COMMAND_CONTEXTS_POOL_SIZE   16U   /* 12–16 é uma boa margem */
    #endif
    /* Fila do Agent: sempre um pouco maior que o pool para absorver rajadas */
    #ifndef MQTT_AGENT_COMMAND_QUEUE_LENGTH
    #define MQTT_AGENT_COMMAND_QUEUE_LENGTH  (MQTT_COMMAND_CONTEXTS_POOL_SIZE + 8U)
    #endif
    /* Timeout padrão de comandos (CONNECT/SUB/PUB) */
    #ifndef MQTT_CMD_TIMEOUT_MS
    #define MQTT_CMD_TIMEOUT_MS              20000U
    #endif

#endif //CORE_MQTT_AGENT_CONFIG_H_
