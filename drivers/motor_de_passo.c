#include <stdio.h>
#include "pico/stdlib.h"
#include "include/motor_de_passo.h"

#define IN1  5  // Azul
#define IN2  6  // Rosa
#define IN3  7  // Amarelo
#define IN4  8  // Laranja

 uint pinos[4] = {IN1, IN2, IN3, IN4};

// Sequência de 8 passos Half-Step
int passos[8][4] = {
  {1, 0, 0, 0},  // Passo 1
  {1, 1, 0, 0},  // Passo 2
  {0, 1, 0, 0},  // Passo 3
  {0, 1, 1, 0},  // Passo 4
  {0, 0, 1, 0},  // Passo 5
  {0, 0, 1, 1},  // Passo 6
  {0, 0, 0, 1},  // Passo 7
  {1, 0, 0, 1}   // Passo 8
};


void inicializa_pinos() {
    for(int i=0; i<4;i++){
        gpio_init(pinos[i]);        // Inicializa o pino
        gpio_set_dir(pinos[i], GPIO_OUT);  // Define direção saída
        gpio_put(pinos[i], 0);              // Inicializa desligado
    }
}

void gira_horario() {
  // Gira continuamente no sentido horário (ajuste delay para velocidade)
  for (int i=0; i<8; i++) {
    gpio_put(IN1, passos[i][0]);
    gpio_put(IN2, passos[i][1]);
    gpio_put(IN3, passos[i][2]);
    gpio_put(IN4, passos[i][3]);
    sleep_ms(2); // Reduza para maior velocidade
}
}

void gira_antihorario() {
  for (int i=7; i>=0; i--) {
    gpio_put(IN1, passos[i][0]);
    gpio_put(IN2, passos[i][1]);
    gpio_put(IN3, passos[i][2]);
    gpio_put(IN4, passos[i][3]);
    sleep_ms(2); // Reduza para maior velocidade
}
}