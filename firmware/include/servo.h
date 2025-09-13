// Interface para controle de servo motores SG90 em aplicações médicas
// Define protótipos e configurações para controle de ventilação automática
// Sistema otimizado para controle de abertura/fechamento de saídas de ar
// Utiliza PWM da Raspberry Pi Pico para controle preciso de posicionamento
// Autores: JORGE WILKER MAMEDE DE ANDRADE, MAURICIO GONÇALES,
//          ROGER DE LIMA ARAUJO DE MELO, GUILHERME ALVES DOS SANTOS
// Setembro de 2025

#ifndef SERVO_H
#define SERVO_H

#include "pico/stdlib.h"
#include "hardware/pwm.h"
#include "hardware/clocks.h"

#ifdef __cplusplus
extern "C" {
#endif

// Configurações padrão para servo motores SG90 em aplicações médicas
// Frequência: 50Hz (período de 20ms)
// Pulso mínimo: 1ms (0°) - Pulso máximo: 2ms (180°) - Pulso neutro: 1.5ms (90°)
#define SERVO_FREQUENCY_HZ      50      // Frequência padrão para servos hobby
#define SERVO_PERIOD_MS         20      // Período em milissegundos (1000/50Hz)
#define SERVO_MIN_PULSE_US      500     // Pulso mínimo em microssegundos (0°)
#define SERVO_MAX_PULSE_US      2400    // Pulso máximo em microssegundos (180°)
#define SERVO_NEUTRAL_PULSE_US  1500    // Pulso neutro em microssegundos (90°)

// Limites angulares suportados pelo servo SG90
#define SERVO_MIN_ANGLE         0       // Ângulo mínimo em graus
#define SERVO_MAX_ANGLE         180     // Ângulo máximo em graus

/**
 * @brief Estrutura para armazenar informações do servo
 */
typedef struct {
    uint gpio_pin;          // Pino GPIO usado
    uint slice_num;         // Slice do PWM
    uint channel;           // Canal do PWM (A ou B)
    bool enabled;           // Status de habilitação
    uint16_t current_angle; // Ângulo atual do servo
} servo_info_t;

/**
 * @brief Habilita o controle PWM para um servo motor no pino especificado
 * 
 * Configura o pino GPIO para gerar PWM com frequência de 50Hz,
 * adequada para controle de servo motores hobby padrão.
 * 
 * @param gpio_pin Pino GPIO onde o servo está conectado (0-28)
 * @return true se a configuração foi bem-sucedida, false caso contrário
 */
bool servo_enable(uint gpio_pin);

/**
 * @brief Define a posição do servo motor em graus
 * 
 * Move o servo para o ângulo especificado. O valor é limitado
 * automaticamente entre 0° e 180°.
 * 
 * @param gpio_pin Pino GPIO do servo
 * @param angle_degrees Ângulo desejado em graus (0-180)
 * @return true se a posição foi definida com sucesso, false caso contrário
 */
bool servo_set_position(uint gpio_pin, uint16_t angle_degrees);

/**
 * @brief Define a posição do servo usando largura de pulso em microssegundos
 * 
 * Permite controle mais preciso especificando diretamente a largura
 * do pulso PWM em microssegundos.
 * 
 * @param gpio_pin Pino GPIO do servo
 * @param pulse_width_us Largura do pulso em microssegundos (1000-2000)
 * @return true se a posição foi definida com sucesso, false caso contrário
 */
bool servo_set_pulse_width(uint gpio_pin, uint16_t pulse_width_us);

/**
 * @brief Obtém o ângulo atual do servo
 * 
 * @param gpio_pin Pino GPIO do servo
 * @return Ângulo atual em graus, ou 0xFFFF se o servo não estiver configurado
 */
uint16_t servo_get_position(uint gpio_pin);

/**
 * @brief Desabilita o controle PWM do servo
 * 
 * Para o sinal PWM e libera os recursos associados ao servo.
 * O servo ficará livre para movimento manual.
 * 
 * @param gpio_pin Pino GPIO do servo
 * @return true se desabilitado com sucesso, false caso contrário
 */
bool servo_disable(uint gpio_pin);

/**
 * @brief Verifica se um servo está habilitado
 * 
 * @param gpio_pin Pino GPIO do servo
 * @return true se o servo estiver habilitado, false caso contrário
 */
bool servo_is_enabled(uint gpio_pin);

/**
 * @brief Move o servo gradualmente para uma nova posição
 * 
 * Move o servo da posição atual para a posição de destino
 * em pequenos passos, criando um movimento suave.
 * 
 * @param gpio_pin Pino GPIO do servo
 * @param target_angle Ângulo de destino em graus (0-180)
 * @param step_size Tamanho do passo em graus (recomendado: 1-5)
 * @param delay_ms Atraso entre passos em milissegundos
 * @return true se o movimento foi completado, false caso contrário
 */
bool servo_move_smooth(uint gpio_pin, uint16_t target_angle, uint16_t step_size, uint32_t delay_ms);

/**
 * @brief Converte ângulo em graus para largura de pulso em microssegundos
 * 
 * Função utilitária para conversão de ângulos para valores de PWM.
 * 
 * @param angle_degrees Ângulo em graus (0-180)
 * @return Largura de pulso correspondente em microssegundos
 */
uint16_t servo_angle_to_pulse_width(uint16_t angle_degrees);

/**
 * @brief Converte largura de pulso em microssegundos para ângulo em graus
 * 
 * Função utilitária para conversão de valores de PWM para ângulos.
 * 
 * @param pulse_width_us Largura de pulso em microssegundos (1000-2000)
 * @return Ângulo correspondente em graus
 */
uint16_t servo_pulse_width_to_angle(uint16_t pulse_width_us);

#ifdef __cplusplus
}
#endif

#endif // SERVO_H


