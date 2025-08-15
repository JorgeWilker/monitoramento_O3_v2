#ifndef MOTOR_DE_PASSO_H
#define MOTOR_DE_PASSO_H

#include "pico/stdlib.h"

#define IN1  5  // Azul
#define IN2  6  // Rosa
#define IN3  7  // Amarelo
#define IN4  8  // Laranja

void inicializa_pinos();
void gira_horario();
void gira_antihorario();

#endif