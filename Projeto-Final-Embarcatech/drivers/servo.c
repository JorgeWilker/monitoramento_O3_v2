/**
 * @file servo.c
 * @brief Implementação da biblioteca para controle de servo motores
 * 
 * Esta implementação usa o hardware PWM da Raspberry Pi Pico para
 * gerar os sinais de controle necessários para servo motores hobby.
 * 
 * Baseado na biblioteca pico-servo: https://github.com/markushi/pico-servo
 */

#include "servo.h"
#include "pico/time.h"
#include <stdio.h>

// Array para armazenar informações de servos ativos (máximo 29 pinos GPIO)
static servo_info_t servo_instances[29] = {0};

/**
 * @brief Inicializa estrutura de informações do servo
 */
static void servo_init_info(uint gpio_pin) {
    if (gpio_pin >= 29) return;
    
    servo_instances[gpio_pin].gpio_pin = gpio_pin;
    servo_instances[gpio_pin].slice_num = pwm_gpio_to_slice_num(gpio_pin);
    servo_instances[gpio_pin].channel = pwm_gpio_to_channel(gpio_pin);
    servo_instances[gpio_pin].enabled = false;
    servo_instances[gpio_pin].current_angle = 90; // Posição inicial neutra
}

/**
 * @brief Valida se o pino GPIO é válido para PWM
 */
static bool servo_validate_gpio(uint gpio_pin) {
    return gpio_pin < 29; // GPIO 0-28 são válidos no Pico
}

/**
 * @brief Converte ângulo em duty cycle para PWM
 */
static uint16_t servo_angle_to_duty_cycle(uint16_t angle_degrees, uint16_t wrap_value) {
    // Limita o ângulo entre 0° e 180°
    if (angle_degrees > SERVO_MAX_ANGLE) {
        angle_degrees = SERVO_MAX_ANGLE;
    }
    
    // Converte ângulo para largura de pulso
    uint16_t pulse_width_us = servo_angle_to_pulse_width(angle_degrees);
    
    // Converte largura de pulso para duty cycle
    // duty_cycle = (pulse_width_us * wrap_value) / (período_us)
    uint32_t period_us = SERVO_PERIOD_MS * 1000; // Período em microssegundos
    uint32_t duty_cycle = ((uint32_t)pulse_width_us * wrap_value) / period_us;
    
    return (uint16_t)duty_cycle;
}

bool servo_enable(uint gpio_pin) {
    if (!servo_validate_gpio(gpio_pin)) {
        printf("ERRO: GPIO %d inválido para servo\n", gpio_pin);
        return false;
    }
    
    // Inicializar informações do servo
    servo_init_info(gpio_pin);
    
    // Configurar pino como saída PWM
    gpio_set_function(gpio_pin, GPIO_FUNC_PWM);
    
    // Obter slice e configurar PWM
    uint slice_num = pwm_gpio_to_slice_num(gpio_pin);
    
    // Calcular divisor para atingir 50Hz
    // Clock do sistema: 125MHz (padrão)
    // Para 50Hz: período = 20ms = 20000µs
    // wrap = 20000 (contagens para período completo)
    // divisor = clock_freq / (wrap * freq) = 125MHz / (20000 * 50) = 125
    float clock_freq = (float)clock_get_hz(clk_sys);
    float target_freq = SERVO_FREQUENCY_HZ;
    uint16_t wrap = 20000; // Valor alto para boa resolução
    float divisor = clock_freq / (wrap * target_freq);
    
    // Configurar PWM
    pwm_config config = pwm_get_default_config();
    pwm_config_set_clkdiv(&config, divisor);
    pwm_config_set_wrap(&config, wrap - 1); // wrap - 1 porque conta de 0
    
    // Aplicar configuração
    pwm_init(slice_num, &config, false);
    
    // Definir posição inicial (90° - neutro)
    uint16_t initial_duty = servo_angle_to_duty_cycle(90, wrap);
    pwm_set_gpio_level(gpio_pin, initial_duty);
    
    // Habilitar PWM
    pwm_set_enabled(slice_num, true);
    
    // Marcar como habilitado
    servo_instances[gpio_pin].enabled = true;
    servo_instances[gpio_pin].current_angle = 90;
    
    printf("Servo habilitado no GPIO %d (slice %d, canal %c, divisor %.2f)\n", 
           gpio_pin, slice_num, 
           (pwm_gpio_to_channel(gpio_pin) == PWM_CHAN_A) ? 'A' : 'B',
           divisor);
    
    return true;
}

bool servo_set_position(uint gpio_pin, uint16_t angle_degrees) {
    if (!servo_validate_gpio(gpio_pin)) {
        return false;
    }
    
    if (!servo_instances[gpio_pin].enabled) {
        printf("ERRO: Servo no GPIO %d não está habilitado\n", gpio_pin);
        return false;
    }
    
    // Limitar ângulo
    if (angle_degrees > SERVO_MAX_ANGLE) {
        angle_degrees = SERVO_MAX_ANGLE;
        printf("AVISO: Ângulo limitado a %d°\n", SERVO_MAX_ANGLE);
    }
    
    // Calcular duty cycle para o ângulo
    uint16_t wrap = 20000; // Mesmo valor usado na configuração
    uint16_t duty_cycle = servo_angle_to_duty_cycle(angle_degrees, wrap);
    
    // Aplicar novo duty cycle
    pwm_set_gpio_level(gpio_pin, duty_cycle);
    
    // Atualizar posição atual
    servo_instances[gpio_pin].current_angle = angle_degrees;
    
    return true;
}

bool servo_set_pulse_width(uint gpio_pin, uint16_t pulse_width_us) {
    if (!servo_validate_gpio(gpio_pin)) {
        return false;
    }
    
    if (!servo_instances[gpio_pin].enabled) {
        printf("ERRO: Servo no GPIO %d não está habilitado\n", gpio_pin);
        return false;
    }
    
    // Limitar largura de pulso
    if (pulse_width_us < SERVO_MIN_PULSE_US) {
        pulse_width_us = SERVO_MIN_PULSE_US;
    } else if (pulse_width_us > SERVO_MAX_PULSE_US) {
        pulse_width_us = SERVO_MAX_PULSE_US;
    }
    
    // Calcular duty cycle diretamente da largura de pulso
    uint16_t wrap = 20000;
    uint32_t period_us = SERVO_PERIOD_MS * 1000;
    uint32_t duty_cycle = ((uint32_t)pulse_width_us * wrap) / period_us;
    
    // Aplicar novo duty cycle
    pwm_set_gpio_level(gpio_pin, (uint16_t)duty_cycle);
    
    // Atualizar ângulo atual baseado na largura de pulso
    servo_instances[gpio_pin].current_angle = servo_pulse_width_to_angle(pulse_width_us);
    
    return true;
}

uint16_t servo_get_position(uint gpio_pin) {
    if (!servo_validate_gpio(gpio_pin)) {
        return 0xFFFF;
    }
    
    if (!servo_instances[gpio_pin].enabled) {
        return 0xFFFF;
    }
    
    return servo_instances[gpio_pin].current_angle;
}

bool servo_disable(uint gpio_pin) {
    if (!servo_validate_gpio(gpio_pin)) {
        return false;
    }
    
    if (!servo_instances[gpio_pin].enabled) {
        return true; // Já desabilitado
    }
    
    // Desabilitar PWM
    uint slice_num = pwm_gpio_to_slice_num(gpio_pin);
    pwm_set_enabled(slice_num, false);
    
    // Configurar pino como entrada (alta impedância)
    gpio_set_function(gpio_pin, GPIO_FUNC_SIO);
    gpio_set_dir(gpio_pin, GPIO_IN);
    gpio_disable_pulls(gpio_pin);
    
    // Marcar como desabilitado
    servo_instances[gpio_pin].enabled = false;
    
    printf("Servo desabilitado no GPIO %d\n", gpio_pin);
    
    return true;
}

bool servo_is_enabled(uint gpio_pin) {
    if (!servo_validate_gpio(gpio_pin)) {
        return false;
    }
    
    return servo_instances[gpio_pin].enabled;
}

bool servo_move_smooth(uint gpio_pin, uint16_t target_angle, uint16_t step_size, uint32_t delay_ms) {
    if (!servo_validate_gpio(gpio_pin)) {
        return false;
    }
    
    if (!servo_instances[gpio_pin].enabled) {
        printf("ERRO: Servo no GPIO %d não está habilitado\n", gpio_pin);
        return false;
    }
    
    // Limitar ângulo de destino
    if (target_angle > SERVO_MAX_ANGLE) {
        target_angle = SERVO_MAX_ANGLE;
    }
    
    // Limitar tamanho do passo
    if (step_size == 0) {
        step_size = 1;
    }
    
    uint16_t current_angle = servo_instances[gpio_pin].current_angle;
    
    printf("Movimento suave: %d° → %d° (passo: %d°, delay: %dms)\n",
           current_angle, target_angle, step_size, delay_ms);
    
    // Mover em direção ao ângulo de destino
    while (current_angle != target_angle) {
        if (current_angle < target_angle) {
            // Movimento positivo
            uint16_t next_angle = current_angle + step_size;
            if (next_angle > target_angle) {
                next_angle = target_angle;
            }
            current_angle = next_angle;
        } else {
            // Movimento negativo
            uint16_t next_angle;
            if (current_angle >= step_size) {
                next_angle = current_angle - step_size;
                if (next_angle < target_angle) {
                    next_angle = target_angle;
                }
            } else {
                next_angle = target_angle;
            }
            current_angle = next_angle;
        }
        
        // Aplicar nova posição
        servo_set_position(gpio_pin, current_angle);
        
        // Aguardar antes do próximo passo
        if (current_angle != target_angle) {
            sleep_ms(delay_ms);
        }
    }
    
    printf("Movimento suave concluído: posição final %d°\n", current_angle);
    
    return true;
}

uint16_t servo_angle_to_pulse_width(uint16_t angle_degrees) {
    // Limitar ângulo
    if (angle_degrees > SERVO_MAX_ANGLE) {
        angle_degrees = SERVO_MAX_ANGLE;
    }
    
    // Interpolação linear entre pulso mínimo e máximo
    // pulse_width = min_pulse + (angle / max_angle) * (max_pulse - min_pulse)
    uint32_t pulse_range = SERVO_MAX_PULSE_US - SERVO_MIN_PULSE_US;
    uint32_t pulse_width = SERVO_MIN_PULSE_US + (angle_degrees * pulse_range) / SERVO_MAX_ANGLE;
    
    return (uint16_t)pulse_width;
}

uint16_t servo_pulse_width_to_angle(uint16_t pulse_width_us) {
    // Limitar largura de pulso
    if (pulse_width_us < SERVO_MIN_PULSE_US) {
        pulse_width_us = SERVO_MIN_PULSE_US;
    } else if (pulse_width_us > SERVO_MAX_PULSE_US) {
        pulse_width_us = SERVO_MAX_PULSE_US;
    }
    
    // Interpolação linear inversa
    // angle = (pulse_width - min_pulse) * max_angle / (max_pulse - min_pulse)
    uint32_t pulse_range = SERVO_MAX_PULSE_US - SERVO_MIN_PULSE_US;
    uint32_t angle = ((pulse_width_us - SERVO_MIN_PULSE_US) * SERVO_MAX_ANGLE) / pulse_range;
    
    return (uint16_t)angle;
}


