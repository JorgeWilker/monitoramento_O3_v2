// Interface para controle de motor de passo em sistema de ventilação médica
// Define protótipos para controle automático de circulação de ar em clínicas
// Sistema implementado com motor 28BYJ-48 para ventilação de emergência
// Autores: JORGE WILKER MAMEDE DE ANDRADE, MAURICIO GONÇALES,
//          ROGER DE LIMA ARAUJO DE MELO, GUILHERME ALVES DOS SANTOS
// Agosto de 2025

#ifndef MOTOR_DE_PASSO_H
#define MOTOR_DE_PASSO_H

#include "pico/stdlib.h"

// Mapeamento GPIO atualizado para motor de passo 28BYJ-48
// Configuração otimizada para evitar conflitos com sistema UART
#define IN1  10                     // Bobina A1 - Conexão fio azul
#define IN2  11                     // Bobina A2 - Conexão fio rosa
#define IN3  12                     // Bobina B1 - Conexão fio amarelo
#define IN4  13                     // Bobina B2 - Conexão fio laranja

// Protótipos para controle de ventilação em aplicações médicas
void inicializa_pinos();            // Configuração inicial dos GPIO
void gira_horario();                // Rotação para ventilação de emergência
void gira_antihorario();            // Rotação reversa para teste do sistema

#endif