// Driver PWM para sistema de alertas sonoros em aplicações médicas
// Implementa controle preciso de buzzer piezoelétrico MLT-8530
// Sistema otimizado para 6 níveis diferenciados de alerta de ozônio
// Frequências calibradas para máxima eficiência e clareza auditiva
// Autores: JORGE WILKER MAMEDE DE ANDRADE, MAURICIO GONÇALES,
//          ROGER DE LIMA ARAUJO DE MELO, GUILHERME ALVES DOS SANTOS
// Setembro de 2025

#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/pwm.h"
#include "hardware/clocks.h"
#include "buzzer.h"

// Configuração GPIO para sistema de alerta médico
// BUZZER_PIN definido no arquivo principal sistema_medica_O3.c

// Sequência de notas para teste de sistema (tema Star Wars)
// Utilizada para verificação de funcionamento durante inicialização
const uint star_wars_notes[] = {
    392, 392, 392, 311, 466, 392, 311, 466, 392,
    494, 494, 494, 494, 494, 392, 311, 466, 392
};

// Temporização das notas para sequência de teste
const uint note_duration[] = {
    500, 500, 500, 350, 150, 150, 350, 150, 300,
    500, 500, 500, 350, 150, 150, 350, 150, 300
};

// Inicialização do sistema PWM para alertas médicos
// Configura parâmetros otimizados para ambientes clínicos
void pwm_init_buzzer(uint pin) {
    gpio_set_function(pin, GPIO_FUNC_PWM);              // Atribuição função PWM ao GPIO
    uint slice_num = pwm_gpio_to_slice_num(pin);        // Identificação do slice PWM
    pwm_config config = pwm_get_default_config();       // Configuração padrão inicial
    pwm_config_set_clkdiv(&config, 4.0f);              // Divisor de clock para precisão
    pwm_init(slice_num, &config, true);                 // Ativação do slice PWM
    pwm_set_gpio_level(pin, 0);                         // Estado inicial: silencioso
}

// Geração de tom específico para alertas médicos diferenciados
// Implementa controle preciso de frequência e duração para safety-critical systems
void play_tone(uint pin, uint frequency, uint duration_ms) {
    uint slice_num = pwm_gpio_to_slice_num(pin);        // Obtenção do slice PWM
    uint32_t clock_freq = clock_get_hz(clk_sys);        // Frequência do clock do sistema
    
    // Calcular divisor de clock apropriado para a frequência desejada
    uint32_t div = clock_freq / (frequency * 65535);
    if (div < 1) div = 1;
    if (div > 255) div = 255;
    
    uint32_t top = (clock_freq / div) / frequency - 1;  // Cálculo do período PWM
    if (top > 65535) top = 65535;                       // Limitar ao máximo de 16 bits
    
    // Configurar PWM
    pwm_config config = pwm_get_default_config();
    pwm_config_set_clkdiv(&config, (float)div);
    pwm_config_set_wrap(&config, top);
    pwm_init(slice_num, &config, true);
    
    pwm_set_gpio_level(pin, top / 12);                  // Duty cycle 5% para volume muito baixo

    sleep_ms(duration_ms);                              // Duração controlada do alerta

    pwm_set_gpio_level(pin, 0);                         // Desativação do sinal PWM
    sleep_ms(50);                                       // Pausa inter-tons para clareza auditiva
}

// Função de teste do sistema de alertas médicos
// Executa sequência musical para verificação operacional
void play_star_wars(uint pin) {
    for (int i = 0; i < sizeof(star_wars_notes) / sizeof(star_wars_notes[0]); i++) {
        if (star_wars_notes[i] == 0) {
            sleep_ms(note_duration[i]);                 // Pausa musical
        } else {
            play_tone(pin, star_wars_notes[i], note_duration[i]);  // Execução da nota
        }
    }
}