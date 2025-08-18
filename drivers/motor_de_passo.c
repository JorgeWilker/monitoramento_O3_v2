// Driver para motor de passo bipolar em sistema de ventilação médica
// Implementa controle de ventilação automática para dispersão de ozônio
// Configurado para operação segura em ambientes clínicos de ozonioterapia
// Projeto: Monitoramento de Ozônio em Clínicas de Ozonioterapia
// Autores: JORGE WILKER MAMEDE DE ANDRADE, MAURICIO GONÇALES,
//          ROGER DE LIMA ARAUJO DE MELO, GUILHERME ALVES DOS SANTOS

#include <stdio.h>
#include "pico/stdlib.h"
#include "include/motor_de_passo.h"

// Mapeamento GPIO para controle de motor de passo 28BYJ-48
// Pinos realocados para evitar conflitos com UART do sensor
#define IN1  10                     // Bobina A1 - Fio Azul
#define IN2  11                     // Bobina A2 - Fio Rosa  
#define IN3  12                     // Bobina B1 - Fio Amarelo
#define IN4  13                     // Bobina B2 - Fio Laranja

uint pinos[4] = {IN1, IN2, IN3, IN4};  // Array de controle das bobinas

// Matriz de sequência Half-Step para operação suave
// Otimizada para aplicações médicas com baixo ruído acústico
int passos[8][4] = {
  {1, 0, 0, 0},                     // Passo 1: Energização bobina A1
  {1, 1, 0, 0},                     // Passo 2: Transição A1+A2
  {0, 1, 0, 0},                     // Passo 3: Energização bobina A2
  {0, 1, 1, 0},                     // Passo 4: Transição A2+B1
  {0, 0, 1, 0},                     // Passo 5: Energização bobina B1
  {0, 0, 1, 1},                     // Passo 6: Transição B1+B2
  {0, 0, 0, 1},                     // Passo 7: Energização bobina B2
  {1, 0, 0, 1}                      // Passo 8: Transição B2+A1
};

// Inicialização dos GPIO para controle de ventilação médica
// Configura pinos para operação segura em ambiente clínico
void inicializa_pinos() {
    for(int i=0; i<4; i++){
        gpio_init(pinos[i]);                            // Inicialização básica do GPIO
        gpio_set_dir(pinos[i], GPIO_OUT);               // Configuração como saída digital
        gpio_put(pinos[i], 0);                          // Estado inicial: motor desligado
    }
}

// Rotação horária para ativação de ventilação de emergência
// Implementa 8 passos para circulação de ar em caso de concentração elevada
void gira_horario() {
    for (int i=0; i<8; i++) {
        gpio_put(IN1, passos[i][0]);                    // Controle bobina A1
        gpio_put(IN2, passos[i][1]);                    // Controle bobina A2
        gpio_put(IN3, passos[i][2]);                    // Controle bobina B1
        gpio_put(IN4, passos[i][3]);                    // Controle bobina B2
        sleep_ms(2);                                    // Temporização para operação silenciosa
    }
}

// Rotação anti-horária para ventilação reversa ou teste
// Sequência invertida para verificação operacional do sistema
void gira_antihorario() {
    for (int i=7; i>=0; i--) {
        gpio_put(IN1, passos[i][0]);                    // Controle bobina A1 (reverso)
        gpio_put(IN2, passos[i][1]);                    // Controle bobina A2 (reverso)
        gpio_put(IN3, passos[i][2]);                    // Controle bobina B1 (reverso)
        gpio_put(IN4, passos[i][3]);                    // Controle bobina B2 (reverso)
        sleep_ms(2);                                    // Temporização consistente
    }
}