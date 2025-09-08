// Interface de controle para sistema de alertas sonoros médicos
// Define protótipos para geração de tons PWM diferenciados por nível de risco
// Sistema otimizado para buzzers piezoelétricos MLT-8530
// Autores: JORGE WILKER MAMEDE DE ANDRADE, MAURICIO GONÇALES,
//          ROGER DE LIMA ARAUJO DE MELO, GUILHERME ALVES DOS SANTOS
// Agosto de 2025

#ifndef BUZZER_H
#define BUZZER_H

#include "pico/stdlib.h"

// Configuração de hardware para sistema de alertas médicos
#define BUZZER_PIN 21                   // GPIO configurado para buzzer de emergência

// Protótipos das funções de controle sonoro
void pwm_init_buzzer(uint pin);         // Inicialização do sistema PWM para alertas
void play_tone(uint pin, uint frequency, uint duration_ms);  // Geração de tons diferenciados
void play_star_wars(uint pin);          // Sequência de diagnóstico do sistema

// Arrays para sequências de teste de funcionalidade
extern const uint star_wars_notes[];   // Frequências para teste de hardware
extern const uint note_duration[];     // Durações correspondentes para verificação

#endif