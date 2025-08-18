// Interface para sistema de alertas sonoros médicos PWM
// Define protótipos para controle de buzzer em aplicações de ozonioterapia
// Projeto: Monitoramento de Ozônio em Clínicas de Ozonioterapia
// Autores: JORGE WILKER MAMEDE DE ANDRADE, MAURICIO GONÇALES,
//          ROGER DE LIMA ARAUJO DE MELO, GUILHERME ALVES DOS SANTOS

#ifndef BUZZER_H
#define BUZZER_H

#include "pico/stdlib.h"

// Configuração padrão para sistema de alerta médico
#define BUZZER_PIN 21                   // GPIO padrão para buzzer de emergência

// Protótipos para controle de alertas sonoros médicos
void pwm_init_buzzer(uint pin);         // Inicialização PWM para aplicações críticas
void play_tone(uint pin, uint frequency, uint duration_ms);  // Geração de tons de alerta
void play_star_wars(uint pin);          // Sequência de teste do sistema de som

// Declaração de arrays para sequências de teste
extern const uint star_wars_notes[];   // Notas da sequência de verificação
extern const uint note_duration[];     // Durações para teste de funcionalidade

#endif