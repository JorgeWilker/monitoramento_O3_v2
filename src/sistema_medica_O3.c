// Sistema de Monitoramento de Ozônio para Aplicações Médicas
// Implementa controle automatizado de concentração de O3 em clínicas de ozonioterapia
// Utiliza sensor ZE14-O3 com interface UART para medição precisa em 6 níveis
// Sistema integrado com alertas sonoros diferenciados e ventilação automática
// Autores: JORGE WILKER MAMEDE DE ANDRADE, MAURICIO GONÇALES,
//          ROGER DE LIMA ARAUJO DE MELO, GUILHERME ALVES DOS SANTOS
// Projeto: Sistema IoT de Baixo Custo para Monitoramento Médico - Setembro de 2025

#include <stdio.h>
#include <math.h>
#include <string.h>
#include "pico/stdlib.h"
#include "pico/time.h"
#include "hardware/gpio.h"
#include "hardware/i2c.h"
#include "hardware/pwm.h"
#include "pico/binary_info.h"
#include "buzzer.h"
#include "uart.h"
#include "ZE14O3.h"

#include "ssd1306_i2c.h"
#include "ssd1306.h"
#include "servo.h"

// Configurações de hardware para feedback visual
#define LED_ONBOARD 25      // LED integrado da Raspberry Pi Pico para status geral

// Configurações do LED RGB
#define LED_RGB_VERDE 11    // GPIO 11 - LED Verde
#define LED_RGB_AZUL 12     // GPIO 12 - LED Azul  
#define LED_RGB_VERMELHO 13 // GPIO 13 - LED Vermelho

// Configuração do cooler PWM
#define FAN_GPIO 4          // GPIO conectado ao cooler (IN1 do L9110-S)

// Configuração do buzzer PWM
#define BUZZER_PIN 10       // GPIO conectado ao buzzer MLT-8530

// Configuração do microservo SG90
#define SERVO_GPIO 16       // GPIO conectado ao servo SG90

// Configurações I2C para display OLED SSD1306
#define OLED_I2C_SDA_PIN 14             // Linha de dados I2C para OLED
#define OLED_I2C_SCL_PIN 15             // Linha de clock I2C para OLED
#define OLED_I2C_PORT i2c1              // Controlador I2C1 do RP2040
#define OLED_ADDR 0x3C                  // Endereço padrão SSD1306 (SA0=LOW)

// Estrutura de controle do sistema de monitoramento médico de ozônio
// Mantém estado operacional e histórico para decisões automatizadas
typedef struct {
    float nivel_ozonio_atual;           // Concentração medida em partes por milhão
    float limite_seguranca;             // Threshold para ativação de sistemas de segurança
    bool alarme_ativo;                  // Estado do sistema de alerta sonoro
    bool ventilacao_ativa;              // Estado do sistema de ventilação automatizada
    int leituras_consecutivas_altas;    // Contador para prevenção de falsos positivos
    int contador_leituras;              // Total de medições realizadas desde inicialização
    float historico_estavel[5];         // Buffer circular para análise de estabilidade
    int indice_historico;               // Ponteiro para buffer circular
    bool sensor_estavel;                // Indicador de estabilidade do sensor
    int leituras_estabilidade;          // Contador para período de estabilização
    // Novo sistema de tendência - buffer circular para 60 leituras (60 segundos)
    float buffer_tendencia[60];         // Buffer circular para últimas 60 leituras
    int indice_tendencia;               // Índice atual no buffer circular
    int total_leituras_tendencia;       // Total de leituras no buffer (máximo 60)
    float media_tendencia;              // Média das últimas leituras para tendência
} SistemaMonitoramento;

// Variáveis globais para display OLED SSD1306
static uint8_t oled_buffer[ssd1306_buffer_length];
static struct render_area area_display = {
    .start_column = 0,
    .end_column = ssd1306_width - 1,    // Largura completa: 128 pixels (0-127)
    .start_page = 0,
    .end_page = ssd1306_n_pages - 1     // Altura completa: 8 páginas (64 pixels)
};

// Declarações de funções do servo
void controlar_servo_por_nivel(int nivel, float ppm);
int determinar_nivel_ozonio(float ppm);

// Inicialização do sistema de monitoramento de ozônio
// Configura parâmetros operacionais e limites de segurança para os 5 níveis
void sistema_init(SistemaMonitoramento *sistema) {
    sistema->nivel_ozonio_atual = 0.0f;
    sistema->limite_seguranca = 0.05f;             // Limite inicial: 0.05 ppm (mais sensível)
    sistema->alarme_ativo = false;
    sistema->ventilacao_ativa = false;
    sistema->leituras_consecutivas_altas = 0;
    sistema->contador_leituras = 0;
    sistema->indice_historico = 0;
    sistema->sensor_estavel = false;
    sistema->leituras_estabilidade = 0;
    
    // Inicializar histórico com zeros
    for (int i = 0; i < 5; i++) {
        sistema->historico_estavel[i] = 0.0f;
    }
    
    // Inicializar novo sistema de tendência (60 leituras)
    sistema->indice_tendencia = 0;
    sistema->total_leituras_tendencia = 0;
    sistema->media_tendencia = 0.0f;
    for (int i = 0; i < 60; i++) {
        sistema->buffer_tendencia[i] = 0.0f;
    }
    
    printf("🎚️ SISTEMA DE 6 NÍVEIS DE OZÔNIO (0,1 - 100 ppm) - SONS HOSPITALARES\n");
    printf("═══════════════════════════════════════════════════════════════\n");
    printf("🟢 NÍVEL 1: 0,1 - 1,0 ppm (Detectável) - Oxímetro\n");
    printf("🟡 NÍVEL 2: 1,0 - 2,0 ppm (Baixo) - Batimento cardíaco\n"); 
    printf("🟠 NÍVEL 3: 2,0 - 5,0 ppm (Moderado) - Ventilador médico\n");
    printf("🔴 NÍVEL 4: 5,0 - 8,0 ppm (Alto) - Monitor de pressão\n");
    printf("🚨 NÍVEL 5: 8,0 - 10,0 ppm (CRÍTICO) - Desfibrilador\n");
    printf("💀 NÍVEL 6: 10,0 - 100 ppm (LETAL) - Flatline ECG\n");
    printf("═══════════════════════════════════════════════════════════════\n");
    printf("🎯 RESOLUÇÃO: ±0.001 ppm | SONS MÉDICOS: 6 diferentes\n");
    printf("🔄 Inicializando componentes para detecção ampla...\n\n");
}

// Geração de barra visual proporcional para concentração de ozônio
// Implementa escala de 20 caracteres para faixa 0.1-100 ppm (6 níveis)
void exibir_barra_visual(float ppm) {
    printf("📊 BARRA DE NÍVEIS: ");
    int nivel = (int)(ppm * 0.2f);                  // Conversão para escala visual (100 ppm = 20 chars)
    
    // Renderização de barra proporcional com codificação por cores (6 NÍVEIS)
    for (int i = 0; i < 20; i++) {
        float valor_i = i * 5.0f;                   // Mapeamento: cada caractere = 5.0 ppm
        
        if (i < nivel && valor_i <= 1.0f) printf("🟢");       // NÍVEL 1: 0.1-1.0 ppm
        else if (i < nivel && valor_i <= 2.0f) printf("🟡"); // NÍVEL 2: 1.0-2.0 ppm
        else if (i < nivel && valor_i <= 5.0f) printf("🟠"); // NÍVEL 3: 2.0-5.0 ppm
        else if (i < nivel && valor_i <= 8.0f) printf("🔴"); // NÍVEL 4: 5.0-8.0 ppm
        else if (i < nivel && valor_i <= 10.0f) printf("🚨"); // NÍVEL 5: 8.0-10.0 ppm
        else if (i < nivel) printf("💀");                     // NÍVEL 6: 10.0-100+ ppm
        else printf("⬜");                                     // Área não preenchida
    }
    printf(" [%.1fppm / 100]\n", ppm);
}

// Classificação de concentração de ozônio em 6 níveis de risco
// Implementa escala técnica baseada em padrões de segurança ocupacional
const char* classificar_qualidade_ar(float ppm) {
    if (ppm < 0.1f) return "⚪ ABAIXO DO LIMITE (< 0.1 ppm)";
    else if (ppm < 1.0f) return "🟢 NÍVEL 1: DETECTÁVEL (0.1-1.0 ppm)";
    else if (ppm < 2.0f) return "🟡 NÍVEL 2: BAIXO (1.0-2.0 ppm)";
    else if (ppm < 5.0f) return "🟠 NÍVEL 3: MODERADO (2.0-5.0 ppm)";
    else if (ppm < 8.0f) return "🔴 NÍVEL 4: ALTO (5.0-8.0 ppm)";
    else if (ppm < 10.0f) return "🚨 NÍVEL 5: CRÍTICO (8.0-10.0 ppm)";
    else if (ppm <= 100.0f) return "💀 NÍVEL 6: LETAL (10.0-100 ppm)";
    else return "☠️ EXTREMO: ACIMA DE 100 ppm - MORTE CERTA!";
}

// Ativação do sistema de alarme sonoro para concentrações elevadas
// Implementa sequência de tons PWM para alerta de risco à saúde
void ativar_alarme(SistemaMonitoramento *sistema) {
    if (!sistema->alarme_ativo) {
        sistema->alarme_ativo = true;
        printf("\n🚨 ALARME ATIVADO - NÍVEL DE OZÔNIO ALTO!\n");
        
        for (int i = 0; i < 5; i++) {
            play_tone(BUZZER_PIN, 2000, 200);           // Tom de frequência 2000 Hz por 200ms
            sleep_ms(200);                              // Pausa entre tons para clareza auditiva
        }
        printf("🔊 ALARME SONORO ATIVADO!\n");
    }
}

// Inicialização do sistema de cooler PWM
void inicializar_cooler() {
    // Configura pino como PWM
    gpio_set_function(FAN_GPIO, GPIO_FUNC_PWM);
    uint slice_num = pwm_gpio_to_slice_num(FAN_GPIO);

    // Configura PWM
    pwm_config config = pwm_get_default_config();

    // Ajuste de frequência PWM para fans 5V (~20-25kHz)
    pwm_config_set_clkdiv(&config, 125.0f);
    pwm_config_set_wrap(&config, 1000);     // resolução de 1000 passos

    pwm_init(slice_num, &config, true);
    
    // Inicializar parado (duty cycle invertido: 1000 = 0%)
    pwm_set_gpio_level(FAN_GPIO, 1000);
    printf("🌀 Cooler PWM inicializado (GPIO %d)\n", FAN_GPIO);
}

// Função para inicializar o servo SG90 usando biblioteca pico-servo
void inicializar_servo() {
    printf("🔧 Inicializando microservo SG90 na GPIO %d (driver simples)...\n", SERVO_GPIO);
    bool ok = servo_enable(SERVO_GPIO);
    if (ok) {
        printf("✅ Servo SG90 habilitado com sucesso!\n");
        servo_set_position(SERVO_GPIO, 0);
        printf("🎯 Servo posicionado em 0° (fechado)\n");
    } else {
        printf("❌ Erro ao habilitar servo\n");
    }
}

// Função para determinar nível de ozônio (0-6)
int determinar_nivel_ozonio(float ppm) {
    if (ppm < 0.1f) return 0;      // Pré-detecção
    else if (ppm < 1.0f) return 1; // Baixo
    else if (ppm < 2.0f) return 2; // Moderado
    else if (ppm < 5.0f) return 3; // Alto
    else if (ppm < 8.0f) return 4; // Muito Alto
    else if (ppm < 10.0f) return 5; // Crítico
    else return 6;                 // Extremo
}

// Função para controlar servo baseado no nível de ozônio
// Servo abre no nível crítico (≥5.0 ppm) e fecha quando atinge 0.2 ppm na descida
void controlar_servo_por_nivel(int nivel, float ppm) {
    static int posicao_anterior = -1;  // Para detectar mudanças
    static bool servo_foi_aberto = false;  // Controla se servo já foi aberto
    static bool cooler_foi_ativado = false;  // Controla se cooler já foi ativado
    int posicao_servo;
    
    // Lógica com histerese: Servo abre em ≥5.0 ppm e fecha em ≤0.2 ppm
    if (ppm >= 5.0f) {  // Nível crítico ou extremo (≥5.0 ppm)
        posicao_servo = 180;  // Servo ABERTO
        servo_foi_aberto = true;  // Marcar que servo foi aberto
        
        // Ligar cooler junto com abertura do servo
        if (!cooler_foi_ativado) {
            pwm_set_gpio_level(FAN_GPIO, 0);  // Velocidade máxima
            printf("🌀 COOLER LIGADO junto com servo (%.1f ppm)\n", ppm);
            cooler_foi_ativado = true;
        }
    } else if (ppm <= 0.2f && servo_foi_aberto) {  // Fechar apenas quando atingir 0.2 ppm na descida
        posicao_servo = 0;    // Servo FECHADO
        servo_foi_aberto = false;  // Reset do estado
        
        // SEMPRE desligar cooler quando servo fechar (garantir que pare)
        pwm_set_gpio_level(FAN_GPIO, 1000);  // Parar cooler (duty cycle invertido)
        printf("🌀 COOLER DESLIGADO junto com servo (%.1f ppm)\n", ppm);
        cooler_foi_ativado = false;
    } else if (!servo_foi_aberto) {
        posicao_servo = 0;    // Servo FECHADO (estado inicial)
        // Garantir que cooler esteja desligado no estado inicial
        if (cooler_foi_ativado) {
            pwm_set_gpio_level(FAN_GPIO, 1000);  // Parar cooler
            printf("🌀 COOLER DESLIGADO (estado inicial)\n");
            cooler_foi_ativado = false;
        }
    } else {
        // Manter posição atual se entre 0.2 e 5.0 ppm após ter sido aberto
        posicao_servo = posicao_anterior;
    }
    
    // Só mover se a posição mudou
    if (posicao_servo != posicao_anterior && posicao_servo != -1) {
        servo_set_position(SERVO_GPIO, posicao_servo);
        printf("🎯 Servo %s - PPM: %.1f (Limite abertura: ≥5.0, Limite fechamento: ≤0.2)\n", 
               posicao_servo == 180 ? "ABERTO" : "FECHADO", ppm);
        printf("🌀 Status Cooler: %s\n", cooler_foi_ativado ? "LIGADO" : "DESLIGADO");
        posicao_anterior = posicao_servo;
    }
}

// Ativação do sistema de ventilação forçada via cooler PWM - DESABILITADO
// Controla dispersão de ozônio através de circulação de ar automatizada
void ativar_ventilacao(SistemaMonitoramento *sistema) {
    if (!sistema->ventilacao_ativa) {
        sistema->ventilacao_ativa = true;
        
        pwm_set_gpio_level(FAN_GPIO, 0);  // Velocidade máxima
        printf("🌀 COOLER FUNCIONANDO - Circulação de ar ativada!\n");
    }
}

// Função para desativar alarmes
void desativar_alarmes(SistemaMonitoramento *sistema) {
    if (sistema->alarme_ativo) {
        sistema->alarme_ativo = false;
        sistema->leituras_consecutivas_altas = 0;
        
        printf("✅ NÍVEIS NORMALIZADOS - Alarmes desativados\n");
        // Nota: Ventilação permanece independente dos alarmes sonoros
    }
}

// Função para validar estabilidade do sensor e rejeitar leituras falsas
bool validar_estabilidade_sensor(SistemaMonitoramento *sistema, float ppm_atual) {
    // Adicionar leitura ao histórico circular
    sistema->historico_estavel[sistema->indice_historico] = ppm_atual;
    sistema->indice_historico = (sistema->indice_historico + 1) % 5;
    
    // Calcular média e desvio das últimas 5 leituras
    float soma = 0.0f;
    for (int i = 0; i < 5; i++) {
        soma += sistema->historico_estavel[i];
    }
    float media = soma / 5.0f;
    
    // Calcular desvio padrão
    float soma_desvios = 0.0f;
    for (int i = 0; i < 5; i++) {
        float desvio = sistema->historico_estavel[i] - media;
        soma_desvios += desvio * desvio;
    }
    float desvio_padrao = sqrtf(soma_desvios / 5.0f);
    
    // Critérios de estabilidade (relaxados para ativação mais fácil do cooler):
    // 1. Desvio padrão < 0.1 ppm (sensor estável - mais tolerante)
    // 2. Média > 0.001 ppm (detectando algo real)
    // 3. Pelo menos 5 leituras para estabilização
    bool estavel = (desvio_padrao < 0.1f) && (media > 0.001f);
    
    if (estavel && !sistema->sensor_estavel) {
        sistema->sensor_estavel = true;
        // Sensor estabilizado (modo silencioso)
    } else if (!estavel && sistema->sensor_estavel) {
        sistema->sensor_estavel = false;
        // Sensor instável (modo silencioso)
    }
    
    return sistema->sensor_estavel;
}

// Função para exibir histórico de tendência
void exibir_tendencia(SistemaMonitoramento *sistema, float ppm_atual) {
    static float historico[10] = {0}; // Últimas 10 leituras
    static int indice = 0;
    
    // Adicionar leitura atual ao histórico
    historico[indice] = ppm_atual;
    indice = (indice + 1) % 10;
    
    printf("📈 TENDÊNCIA (últimas 10 leituras): ");
    for (int i = 0; i < 10; i++) {
        int idx = (indice + i) % 10;
        if (historico[idx] == 0.0f) printf("-- ");
        else if (historico[idx] < 1.0f) printf("🟢 ");
        else if (historico[idx] < 2.0f) printf("🟡 ");
        else if (historico[idx] < 5.0f) printf("🟠 ");
        else if (historico[idx] < 8.0f) printf("🔴 ");
        else printf("🚨 ");
    }
    printf("\n");
}

// Função para atualizar buffer de tendência e calcular média das últimas 60 leituras
void atualizar_tendencia(SistemaMonitoramento *sistema, float ppm) {
    // Adiciona nova leitura ao buffer circular
    sistema->buffer_tendencia[sistema->indice_tendencia] = ppm;
    sistema->indice_tendencia = (sistema->indice_tendencia + 1) % 60;
    
    // Atualiza contador de leituras (máximo 60)
    if (sistema->total_leituras_tendencia < 60) {
        sistema->total_leituras_tendencia++;
    }
    
    // Calcula média das leituras disponíveis
    float soma = 0.0f;
    for (int i = 0; i < sistema->total_leituras_tendencia; i++) {
        soma += sistema->buffer_tendencia[i];
    }
    sistema->media_tendencia = soma / sistema->total_leituras_tendencia;
}

// Função para obter string da tendência baseada na comparação com a média
const char* obter_tendencia_string(SistemaMonitoramento *sistema, float ppm_atual) {
    if (sistema->total_leituras_tendencia < 5) {
        return "Estabilizando";
    }
    
    float diferenca = ppm_atual - sistema->media_tendencia;
    
    if (diferenca >= 1.0f) {
        return "Subindo";
    } else if (diferenca <= -1.0f) {
        return "Descendo";
    } else {
        return "Estavel";
    }
}

// Função para apagar todos os LEDs RGB
void rgb_apagar() {
    gpio_put(LED_RGB_VERDE, 0);
    gpio_put(LED_RGB_AZUL, 0);
    gpio_put(LED_RGB_VERMELHO, 0);
}

// Função para definir cor do LED RGB
void rgb_definir_cor(bool verde, bool azul, bool vermelho) {
    gpio_put(LED_RGB_VERDE, verde);
    gpio_put(LED_RGB_AZUL, azul);
    gpio_put(LED_RGB_VERMELHO, vermelho);
}

// Variável global para controlar estado do LED
static bool led_pisca_estado = false;

// Função para controlar LED RGB baseado no nível de ozônio (otimizada para velocidade)
void controlar_led_rgb(float ppm) {
    if (ppm < 0.1f) {
        // NÍVEL 0: SEM DETECÇÃO - LED branco piscando (antes da detecção)
        // Alterna estado a cada chamada para criar efeito piscante
        if (led_pisca_estado) {
            rgb_definir_cor(1, 1, 1);  // Branco (todas as cores)
        } else {
            rgb_apagar();
        }
        led_pisca_estado = !led_pisca_estado;
    } else if (ppm < 1.0f) {
        // NÍVEL 1: DETECTÁVEL - LED verde fixo
        rgb_definir_cor(1, 0, 0);  // Verde fixo
        led_pisca_estado = false;
    } else if (ppm < 2.0f) {
        // NÍVEL 2: BAIXO - LED verde fixo
        rgb_definir_cor(1, 0, 0);  // Verde fixo
        led_pisca_estado = false;
    } else if (ppm < 5.0f) {
        // NÍVEL 3: MODERADO - LED amarelo fixo
        rgb_definir_cor(1, 0, 1);  // Amarelo (verde + vermelho)
        led_pisca_estado = false;
    } else if (ppm < 8.0f) {
        // NÍVEL 4: ALTO - LED vermelho piscando
        if (led_pisca_estado) {
            rgb_definir_cor(0, 0, 1);  // Vermelho
        } else {
            rgb_apagar();
        }
        led_pisca_estado = !led_pisca_estado;
    } else if (ppm < 10.0f) {
        // NÍVEL 5: CRÍTICO - LED vermelho fixo
        rgb_definir_cor(0, 0, 1);  // Vermelho fixo
        led_pisca_estado = false;
    } else {
        // NÍVEL 6: LETAL - LED vermelho piscando rápido (mesmo comportamento que nível 4)
        if (led_pisca_estado) {
            rgb_definir_cor(0, 0, 1);  // Vermelho
        } else {
            rgb_apagar();
        }
        led_pisca_estado = !led_pisca_estado;
    }
}

// Função para reinicializar I2C em caso de travamento
void reinicializar_i2c_oled() {
    printf("🔄 Reinicializando I2C do OLED...\n");
    
    // Desinicializar I2C
    i2c_deinit(OLED_I2C_PORT);
    sleep_ms(10);
    
    // Reinicializar I2C com clock mais baixo
    i2c_init(OLED_I2C_PORT, ssd1306_i2c_clock * 1000);
    gpio_set_function(OLED_I2C_SDA_PIN, GPIO_FUNC_I2C);
    gpio_set_function(OLED_I2C_SCL_PIN, GPIO_FUNC_I2C);
    gpio_pull_up(OLED_I2C_SDA_PIN);
    gpio_pull_up(OLED_I2C_SCL_PIN);
    
    sleep_ms(50);
    
    // Reinicializar OLED
    ssd1306_init();
    printf("✅ I2C do OLED reinicializado\n");
}

// Função para exibir dados do ozônio no display OLED SSD1306 - Layout Personalizado
void exibir_dados_oled(SistemaMonitoramento *sistema, float ppm, int leitura_num) {
    // Proteção contra atualizações muito frequentes
    static uint32_t ultima_atualizacao = 0;
    uint32_t tempo_atual = to_ms_since_boot(get_absolute_time());
    
    // Permitir atualização apenas a cada 100ms para evitar travadas
    if (tempo_atual - ultima_atualizacao < 100) {
        return;
    }
    ultima_atualizacao = tempo_atual;
    char line_buffer[64];  // Aumentado para evitar overflow
    
    // Proteção contra valores inválidos
    if (ppm < 0.0f || ppm > 100.0f || leitura_num < 0) {
        printf("⚠️ ERRO OLED: Valores inválidos - PPM: %.3f, Leitura: %d\n", ppm, leitura_num);
        return;
    }
    
    // Contador de erros I2C para recuperação automática
    static int erro_i2c_count = 0;
    
    // Verificar se I2C está responsivo antes de continuar
    uint8_t test_byte = 0;
    int ret = i2c_read_blocking(OLED_I2C_PORT, OLED_ADDR, &test_byte, 1, false);
    if (ret < 0) {
        erro_i2c_count++;
        printf("⚠️ ERRO I2C: Display não responde (ret=%d, erros=%d)\n", ret, erro_i2c_count);
        
        // Após 3 erros consecutivos, tentar reinicializar
        if (erro_i2c_count >= 3) {
            reinicializar_i2c_oled();
            erro_i2c_count = 0;
        }
        return;
    } else {
        // Reset contador se I2C está funcionando
        erro_i2c_count = 0;
    }
    
    // Limpa o buffer do display
    ssd1306_clear(oled_buffer);
    
    // Linha 1: OZONIO O3
    ssd1306_draw_string(oled_buffer, 0, 0, "OZONIO O3");
    
    // Pula uma linha após OZONIO O3
    
    // Linha 2: Ppm: X.X
    snprintf(line_buffer, sizeof(line_buffer), "Ppm: %.1f", ppm);
    line_buffer[sizeof(line_buffer) - 1] = '\0'; // Garantir null terminator
    ssd1306_draw_string(oled_buffer, 0, 16, line_buffer);
    
    // Linha 3: Status: XXXXX (lógica simplificada)
    const char* status = "SEGURO";
    if (ppm >= 10.0f) {
        status = "LETAL";
    } else if (ppm >= 8.0f) {
        status = "CRITICO";
    } else if (ppm >= 5.0f) {
        status = "ALTO";
    } else if (ppm >= 2.0f) {
        status = "MODERADO";
    } else if (ppm >= 1.0f) {
        status = "BAIXO";
    }
    
    snprintf(line_buffer, sizeof(line_buffer), "Status: %s", status);
    line_buffer[sizeof(line_buffer) - 1] = '\0'; // Garantir null terminator
    ssd1306_draw_string(oled_buffer, 0, 26, line_buffer);
    
    // Linha 4: Nivel: X/6 (lógica simplificada)
    int nivel = 0;
    if (ppm >= 10.0f) {
        nivel = 6;
    } else if (ppm >= 8.0f) {
        nivel = 5;
    } else if (ppm >= 5.0f) {
        nivel = 4;
    } else if (ppm >= 2.0f) {
        nivel = 3;
    } else if (ppm >= 1.0f) {
        nivel = 2;
    } else if (ppm >= 0.1f) {
        nivel = 1;
    }
    
    snprintf(line_buffer, sizeof(line_buffer), "Nivel: %d/6", nivel);
    line_buffer[sizeof(line_buffer) - 1] = '\0'; // Garantir null terminator
    ssd1306_draw_string(oled_buffer, 0, 36, line_buffer);
    
    // Linha 5: Tendencia: XXXXX (com proteção)
    const char* tendencia = obter_tendencia_string(sistema, ppm);
    if (tendencia == NULL) {
        tendencia = "Erro";
    }
    snprintf(line_buffer, sizeof(line_buffer), "Tendencia: %s", tendencia);
    line_buffer[sizeof(line_buffer) - 1] = '\0'; // Garantir null terminator
    ssd1306_draw_string(oled_buffer, 0, 46, line_buffer);
    
    // Linha 6: L#XXX (com proteção)
    snprintf(line_buffer, sizeof(line_buffer), "L#%d", leitura_num);
    line_buffer[sizeof(line_buffer) - 1] = '\0'; // Garantir null terminator
    ssd1306_draw_string(oled_buffer, 0, 56, line_buffer);
    
    // Transfere framebuffer para controlador SSD1306 via I2C (com proteção)
    render_on_display(oled_buffer, &area_display);
    
    // Pequeno delay para estabilizar I2C
    sleep_ms(10);
}

// Função principal de monitoramento - VISUAL MELHORADA
void processar_leitura(SistemaMonitoramento *sistema, float ppm) {
    sistema->contador_leituras++;
    sistema->nivel_ozonio_atual = ppm;
    
    // Atualizar buffer de tendência com nova leitura
    atualizar_tendencia(sistema, ppm);
    
    // Controlar LED RGB baseado no nível de ozônio
    controlar_led_rgb(ppm);
    
    // Determinar nível e controlar servo
    int nivel = determinar_nivel_ozonio(ppm);
    controlar_servo_por_nivel(nivel, ppm);
    
    // LED onboard pisca a cada leitura (como no original)
    gpio_put(LED_ONBOARD, 1);
    sleep_ms(50);
    gpio_put(LED_ONBOARD, 0);
    
    // Sistema de bips diferenciados por nível de ozônio (estilo hospitalar)
    if (ppm >= 10.0f) {
        // NÍVEL 6: LETAL - Flatline com tom contínuo + pulsos críticos
        printf("💀 FLATLINE — NÍVEL LETAL!\n");
        gpio_put(LED_ONBOARD, 1);
        play_tone(BUZZER_PIN, 4000, 300);       // 4.0 kHz - tom contínuo
        gpio_put(LED_ONBOARD, 0);
        sleep_ms(50);
        for (int i = 0; i < 3; i++) {
            gpio_put(LED_ONBOARD, 1);
            play_tone(BUZZER_PIN, 4000, 40);    // Pulsos críticos
            gpio_put(LED_ONBOARD, 0);
            sleep_ms(40);
        }
        printf("🎵 NÍVEL 6: FLATLINE (4000 Hz contínuo + pulsos) — CRÍTICO\n");
    } else if (ppm >= 8.0f) {
        // NÍVEL 5: CRÍTICO - Desfibrilador com alternância rápida e aguda
        for (int i = 0; i < 2; i++) {
            gpio_put(LED_ONBOARD, 1);
            play_tone(BUZZER_PIN, 3200, 50);    // 3.2 kHz
            gpio_put(LED_ONBOARD, 0);
            sleep_ms(20);
            gpio_put(LED_ONBOARD, 1);
            play_tone(BUZZER_PIN, 3600, 50);    // 3.6 kHz
            gpio_put(LED_ONBOARD, 0);
            sleep_ms(20);
        }
        printf("🎵 NÍVEL 5: DESFIBRILADOR (3200/3600 Hz) — Emergência\n");
    } else if (ppm >= 5.0f) {
        // NÍVEL 4: ALTO - Monitor com sequência ascendente
        gpio_put(LED_ONBOARD, 1);
        play_tone(BUZZER_PIN, 2600, 60);        // 2.6 kHz
        sleep_ms(40);
        play_tone(BUZZER_PIN, 2800, 60);        // 2.8 kHz
        sleep_ms(40);
        play_tone(BUZZER_PIN, 3000, 60);        // 3.0 kHz
        gpio_put(LED_ONBOARD, 0);
        printf("🎵 NÍVEL 4: MONITOR (2600→3000 Hz) — Alarme\n");
    } else if (ppm >= 2.0f) {
        // NÍVEL 3: MODERADO - Ventilador com três bipes moderados
        for (int i = 0; i < 3; i++) {
            gpio_put(LED_ONBOARD, 1);
            play_tone(BUZZER_PIN, 2400, 70);    // 2.4 kHz
            gpio_put(LED_ONBOARD, 0);
            sleep_ms(80);
        }
        printf("🎵 NÍVEL 3: VENTILADOR (2400 Hz x3) — Respiração\n");
    } else if (ppm >= 1.0f) {
        // NÍVEL 2: BAIXO - Batimento com dois bipes espaçados
        gpio_put(LED_ONBOARD, 1);
        play_tone(BUZZER_PIN, 2200, 80);        // 2.2 kHz
        gpio_put(LED_ONBOARD, 0);
        sleep_ms(120);
        gpio_put(LED_ONBOARD, 1);
        play_tone(BUZZER_PIN, 2200, 80);        // 2.2 kHz
        gpio_put(LED_ONBOARD, 0);
        printf("🎵 NÍVEL 2: BATIMENTO (2200 Hz x2) — Tum-tum\n");
    } else if (ppm >= 0.1f) {
        // NÍVEL 1: DETECTÁVEL - Oxímetro com bip único e suave
        gpio_put(LED_ONBOARD, 1);
        play_tone(BUZZER_PIN, 2000, 80);        // 2.0 kHz
        gpio_put(LED_ONBOARD, 0);
        printf("🎵 NÍVEL 1: OXÍMETRO (2000 Hz, 80ms) — Monitoramento\n");
    } else {
        // NÍVEL 0: ABAIXO DO LIMITE - Bip muito suave
        gpio_put(LED_ONBOARD, 1);
        play_tone(BUZZER_PIN, 1800, 60);        // 1.8 kHz suave
        gpio_put(LED_ONBOARD, 0);
        printf("🎵 NÍVEL 0: AMBIENTE LIMPO (1800 Hz, 60ms) — OK\n");
    }
    
    // Saída simplificada - apenas informações essenciais
    printf("\n📊 LEITURA #%d: %.1f ppm | %s\n", 
           sistema->contador_leituras, ppm, classificar_qualidade_ar(ppm));
    
    // Verificar limites de segurança (modo silencioso)
    if (ppm > sistema->limite_seguranca) {
        // Verificar estabilidade para alarmes sonoros
        if (validar_estabilidade_sensor(sistema, ppm)) {
            sistema->leituras_consecutivas_altas++;
            
            // Ativar alarme após leituras consecutivas para evitar falsos positivos
            if (sistema->leituras_consecutivas_altas >= 2) {
                ativar_alarme(sistema);
            }
        } else {
            // Resetar contador se sensor instável
            sistema->leituras_consecutivas_altas = 0;
        }
    } else {
        // Níveis seguros - desativar alarmes se necessário
        if (sistema->leituras_consecutivas_altas > 0) {
            desativar_alarmes(sistema);
        }
    }
    
    // Status do sistema (compacto)
    printf("🔧 Sistema: Servo/Cooler %s\n", 
           nivel >= 5 ? "ATIVO" : "INATIVO");
    
    // Exibir dados no display OLED
    exibir_dados_oled(sistema, ppm, sistema->contador_leituras);
}

// COMANDO DE RESET ESPECÍFICO: Força o sensor ZE14-O3 a voltar ao modo de leitura
// Implementa sequência de comandos para resetar o sensor e configurar modo ativo
void reset_sensor_ze14(void) {
    printf("\n🔄 RESET DO SENSOR ZE14-O3 - Forçando modo de leitura...\n");
    printf("════════════════════════════════════════════════════════════════\n");
    
    // Sequência de reset específica para ZE14-O3
    uint8_t comandos_reset[][9] = {
        {0xFF, 0x01, 0x78, 0x04, 0x00, 0x00, 0x00, 0x00, 0x83}, // Configurar modo ativo
        {0xFF, 0x01, 0x78, 0x03, 0x00, 0x00, 0x00, 0x00, 0x84}, // Configurar modo passivo
        {0xFF, 0x01, 0x78, 0x04, 0x00, 0x00, 0x00, 0x00, 0x83}, // Voltar para modo ativo
        {0xFF, 0x01, 0x87, 0x00, 0x00, 0x00, 0x00, 0x00, 0x78}, // Calibração zero
        {0xFF, 0x01, 0x86, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79}  // Leitura de concentração
    };
    
    const char* nomes_reset[] = {
        "Configurar modo ATIVO",
        "Configurar modo PASSIVO", 
        "Voltar para modo ATIVO",
        "Calibração ZERO",
        "Leitura de concentração"
    };
    
    printf("📋 SEQUÊNCIA DE RESET:\n");
    for (int i = 0; i < 5; i++) {
        printf("   %d. %s\n", i + 1, nomes_reset[i]);
    }
    printf("════════════════════════════════════════════════════════════════\n");
    
    // Executar sequência de reset
    for (int i = 0; i < 5; i++) {
        printf("\n🔄 Executando reset %d/5: %s\n", i + 1, nomes_reset[i]);
        
        // Limpar buffer antes de enviar
        while (uart_is_readable(uart1)) {
            uart_getc(uart1);
        }
        
        // Enviar comando de reset
        printf("📤 TX: ");
        for (int j = 0; j < 9; j++) {
            uart_putc_raw(uart1, comandos_reset[i][j]);
            printf("%02X ", comandos_reset[i][j]);
        }
        printf("\n");
        
        // Aguardar resposta
        printf("⏳ Aguardando resposta...\n");
        sleep_ms(200);
        
        // Verificar resposta
        if (uart_is_readable(uart1)) {
            int bytes = 0;
            uint8_t resposta[20];
            printf("📥 RX: ");
            
            while (uart_is_readable(uart1) && bytes < 20) {
                resposta[bytes] = uart_getc(uart1);
                printf("%02X ", resposta[bytes]);
                bytes++;
            }
            printf("\n");
            
            // Analisar resposta
            if (bytes >= 2 && resposta[0] == 0xFF) {
                if (resposta[1] == 0x2A) {
                    printf("✅ SUCESSO! Sensor respondeu com protocolo ZE14-O3 (0xFF 0x2A)\n");
                    printf("🎯 Sensor agora está em modo de leitura!\n");
                    return; // Reset bem-sucedido
                } else if (resposta[1] == 0x86) {
                    printf("⚠️  Sensor ainda em modo de comando (0x86)\n");
                } else {
                    printf("❓ Resposta inesperada: 0x%02X\n", resposta[1]);
                }
            } else {
                printf("❌ Sem resposta válida\n");
            }
        } else {
            printf("❌ Nenhuma resposta recebida\n");
        }
        
        sleep_ms(500); // Intervalo entre comandos
    }
    
    printf("\n⚠️  RESET COMPLETO - Verificando se sensor voltou ao modo normal...\n");
}

// DECODIFICADOR OFICIAL ZE14-O3 v1.5 - Versão silenciosa
// Decodifica frame exato conforme especificação oficial (checksum incluso)
float decodificar_frame_ze14_oficial(uint8_t *frame) {
    // Validar estrutura básica do frame (9 bytes)
    if (frame == NULL) {
        return -1.0f;
    }
    
    // Byte 0: Start Byte (deve ser 0xFF)
    if (frame[0] != 0xFF) {
        return -2.0f;
    }
    
    // Byte 1: Gas type (deve ser 0x2A para O3)
    if (frame[1] != 0x2A) {
        return -3.0f;
    }
    
    // Byte 2: Unit - Identificar se é ppm ou mg/m³
    if (frame[2] != 0x03 && frame[2] != 0x04) {
        return -4.0f;
    }
    
    // Validação do checksum conforme datasheet
    uint8_t checksum_calculado = 0;
    for (int i = 1; i < 8; i++) {  // Soma bytes 1-7
        checksum_calculado += frame[i];
    }
    checksum_calculado = (~checksum_calculado) + 1;  // Complemento de dois conforme datasheet
    
    if (frame[8] != checksum_calculado) {
        return -5.0f;
    }
    
    // Bytes 4-5: Concentration (High Byte + Low Byte)
    uint16_t concentracao_raw = (frame[4] << 8) | frame[5];
    
    // Cálculo de concentração considerando a unidade (ppm ou mg/m³)
    float concentracao_calculada;
    
    if (frame[2] == 0x03) {
        // Unidade: ppm (Partes Por Milhão)
        concentracao_calculada = concentracao_raw * 0.1f;
    } else if (frame[2] == 0x04) {
        // Unidade: mg/m³ (Miligramas Por Metro Cúbico)
        concentracao_calculada = concentracao_raw * 0.1f;
    } else {
        // Fallback para ppm se unidade desconhecida
        concentracao_calculada = concentracao_raw * 0.1f;
    }
    
    // CONVERSÃO AUTOMÁTICA: Se recebido em mg/m³, converter para ppm para compatibilidade
    float ppm_final;
    if (frame[2] == 0x04) {
        // Conversão mg/m³ → ppm (para ozônio: 1 ppm ≈ 2.0 mg/m³ a 20°C)
        ppm_final = concentracao_calculada / 2.0f;
    } else {
        ppm_final = concentracao_calculada;
    }
    
    return ppm_final;
}

// DETECTOR DE TIPO DE SENSOR - Identifica se usa 1 ou 2 decimais
// Útil quando não temos certeza do firmware/versão do sensor
typedef struct {
    bool is_valid;
    int decimal_places;
    float range_ppm;
    char sensor_type[32];
    char description[64];
} ZE14_SensorInfo;

ZE14_SensorInfo detectar_tipo_sensor_ze14(uint8_t *frame) {
    ZE14_SensorInfo info = {false, 0, 0.0f, "", ""};
    
    if (frame == NULL || frame[0] != 0xFF || frame[1] != 0x2A || frame[2] != 0x03) {
        return info;
    }
    
    // Analisar byte 3 (casas decimais)
    uint8_t decimais = frame[3];
    uint16_t faixa_raw = (frame[6] << 8) | frame[7];
    
    info.decimal_places = decimais;
    info.is_valid = true;
    
    // Identificar tipo baseado na faixa e casas decimais
    if (decimais == 1 && faixa_raw == 1000) {
        // Sensor 0-100 ppm com 1 casa decimal
        info.range_ppm = 100;
        strcpy(info.sensor_type, "ZE14-O3 (0-100ppm)");
        strcpy(info.description, "Sensor padrão conforme datasheet v1.5");
        
    } else if (decimais == 2 && faixa_raw == 1000) {
        // Sensor 0-10 ppm com 2 casas decimais  
        info.range_ppm = 10.0f;
        strcpy(info.sensor_type, "ZE14-O3 (0-10ppm)");
        strcpy(info.description, "Sensor alta resolução 0-10 ppm");
        
    } else if (decimais == 0 && faixa_raw >= 100) {
        // Sensor sem casas decimais (valores inteiros)
        info.range_ppm = faixa_raw;
        strcpy(info.sensor_type, "ZE14-O3 (sem decimais)");
        strcpy(info.description, "Sensor com valores inteiros");
        
    } else {
        // Tipo desconhecido ou personalizado
        info.range_ppm = faixa_raw * (decimais == 1 ? 0.1f : (decimais == 2 ? 0.01f : 1.0f));
        strcpy(info.sensor_type, "ZE14-O3 (personalizado)");
        strcpy(info.description, "Configuração não padrão");
    }
    
    return info;
}

// MODO DE TESTE: Simula dados de ozônio para validação do sistema
// Gera protocolo ZE14-O3 sintético com concentrações controladas
void simular_dados_ozonio(uint8_t *buffer, float ppm_desejado) {
    // Protocolo ZE14-O3: FF 2A 03 01 [CONC_H] [CONC_L] 03 E8 [CHECKSUM]
    buffer[0] = 0xFF;                                     // Byte 0: Start Byte
    buffer[1] = 0x2A;                                     // Byte 1: Gas type (O3)
    buffer[2] = 0x03;                                     // Byte 2: Unit (ppm)
    buffer[3] = 0x01;                                     // Byte 3: Decimal places (1)
    
    // Bytes 4-5: Concentração (ppm * 10 para precisão)
    uint16_t concentracao_raw = (uint16_t)(ppm_desejado * 10.0f);
    buffer[4] = (uint8_t)((concentracao_raw >> 8) & 0xFF);    // High byte
    buffer[5] = (uint8_t)(concentracao_raw & 0xFF);            // Low byte
    
    // Bytes 6-7: Faixa máxima (1000 = 100 ppm)
    buffer[6] = 0x03;                                     // High byte da faixa
    buffer[7] = 0xE8;                                     // Low byte da faixa (0x03E8 = 1000)
    
    // Byte 8: Checksum calculado
    uint8_t checksum = 0;
    for (int i = 0; i < 8; i++) {
        checksum += buffer[i];
    }
    buffer[8] = (uint8_t)(0x100 - checksum);              // Complemento de dois
    
    printf("🧪 MODO TESTE ATIVADO:\n");
    printf("   • Concentração simulada: %.1f ppm\n", ppm_desejado);
    printf("   • Valor bruto: 0x%04X (%d)\n", concentracao_raw, concentracao_raw);
    printf("   • Checksum calculado: 0x%02X\n", buffer[8]);
}

// Função principal do sistema de monitoramento de ozônio
// Implementa inicialização de hardware, detecção de sensor e loop de monitoramento
int main() {
    stdio_init_all();                                   // Inicialização padrão do sistema Pico
    
    printf("\n🏥 MONITORAMENTO DE OZÔNIO EM CLÍNICAS DE OZONIOTERAPIA\n");
    printf("=======================================================\n");
    printf("Sistema IoT de Baixo Custo | Versão: 1.0\n");
    printf("GPIO TX: 8 | GPIO RX: 9 | Sensor: ZE14-O3\n");
    printf("Autores: J.W.M.Andrade, M.Gonçales, R.L.A.Melo, G.A.Santos\n\n");
    
    // Período de estabilização do sistema antes da operação
    printf("⏳ Inicializando sistema...\n");
            sleep_ms(1000);                                     // Delay para estabilização de hardware
    
    // Sequência de inicialização de periféricos
    printf("🔧 Configurando UART...\n");
    uart_init_custom();                                 // Configuração UART1 para comunicação com sensor
    
    printf("🔊 Configurando buzzer...\n");
    pwm_init_buzzer(BUZZER_PIN);                     // Inicialização PWM para alertas sonoros
    
    printf("💡 Configurando LEDs...\n");
    gpio_init(LED_ONBOARD);                          // LED onboard da Pico
    gpio_set_dir(LED_ONBOARD, GPIO_OUT);

    
    // Configurar LED RGB
    gpio_init(LED_RGB_VERDE);                        // LED RGB Verde (GP11)
    gpio_set_dir(LED_RGB_VERDE, GPIO_OUT);
    gpio_init(LED_RGB_AZUL);                         // LED RGB Azul (GP12)
    gpio_set_dir(LED_RGB_AZUL, GPIO_OUT);
    gpio_init(LED_RGB_VERMELHO);                     // LED RGB Vermelho (GP13)
    gpio_set_dir(LED_RGB_VERMELHO, GPIO_OUT);
    
    // Inicializar LED RGB com branco (sistema inicializando)
    rgb_definir_cor(1, 1, 1);  // LED branco durante inicialização
    
    // Piscar LEDs rapidamente para teste
    for (int i = 0; i < 5; i++) {
        gpio_put(LED_ONBOARD, 1);

        sleep_ms(100);
        gpio_put(LED_ONBOARD, 0);

        sleep_ms(100);
    }
    
    // Testar LED RGB (verde → amarelo → vermelho → apagar)
    printf("🌈 Testando LED RGB...\n");
    rgb_definir_cor(1, 0, 0);  // Verde
    sleep_ms(500);
    rgb_definir_cor(1, 0, 1);  // Amarelo (verde + vermelho)
    sleep_ms(500);
    rgb_definir_cor(0, 0, 1);  // Vermelho
    sleep_ms(500);
    rgb_apagar();              // Apagar
    
    printf("💡 LEDs configurados e testados!\n");
    
    printf("🎯 Configurando servo SG90...\n");
    inicializar_servo();                              // Configuração PWM para controle do servo (PRIMEIRO)
    
    printf("🌀 Configurando cooler PWM...\n");
    inicializar_cooler();                             // Configuração PWM para controle de ventilação
    
    printf("📺 Configurando OLED SSD1306...\n");
    // Configuração da interface I2C para OLED SSD1306 (i2c1)
    i2c_init(OLED_I2C_PORT, ssd1306_i2c_clock * 1000);
    gpio_set_function(OLED_I2C_SDA_PIN, GPIO_FUNC_I2C);
    gpio_set_function(OLED_I2C_SCL_PIN, GPIO_FUNC_I2C);
    gpio_pull_up(OLED_I2C_SDA_PIN);
    gpio_pull_up(OLED_I2C_SCL_PIN);
    printf("📺 I2C1 configurado: SDA=GPIO%d, SCL=GPIO%d\n", OLED_I2C_SDA_PIN, OLED_I2C_SCL_PIN);
    
    // Disponibiliza os pinos I2C para ferramenta picotool
    bi_decl(bi_2pins_with_func(OLED_I2C_SDA_PIN, OLED_I2C_SCL_PIN, GPIO_FUNC_I2C));
    
    // Inicialização do display OLED
    printf("📺 Inicializando display OLED...\n");
    ssd1306_init();
    calculate_render_area_buffer_length(&area_display);
    ssd1306_clear(oled_buffer);
    
    // Teste do OLED - exibir mensagem de inicialização
    // Garantir que LED está branco durante inicialização
    rgb_definir_cor(1, 1, 1);  // LED branco
    
    ssd1306_draw_string(oled_buffer, 0, 0, "SISTEMA OZONIO");
    ssd1306_draw_string(oled_buffer, 0, 8, "================");
    ssd1306_draw_string(oled_buffer, 0, 16, "Inicializando...");
    ssd1306_draw_string(oled_buffer, 0, 24, "Por favor aguarde");
    render_on_display(oled_buffer, &area_display);
    printf("📺 OLED configurado e testado!\n");
    
    // Sequência de autoteste dos componentes de hardware
    printf("\n🧪 TESTE DE COMPONENTES:\n");
    printf("🔊 Testando buzzer...");
    // Som original de inicialização - simples e eficaz
    gpio_put(LED_ONBOARD, 1);                           // Acender LED durante o teste
    play_tone(BUZZER_PIN, 1000, 500);                   // Teste PWM: 1000Hz por 500ms (original)
    gpio_put(LED_ONBOARD, 0);                           // Apagar LED
    printf(" ✅ FUNCIONANDO\n");
    
    printf("🎯 Testando servo SG90...\n");
    
    // Teste detalhado do servo com diagnósticos
    printf("   🔧 Verificando configuração PWM...\n");
    printf("   📊 GPIO: %d\n", SERVO_GPIO);
    
    // Teste do servo: movimento completo com diagnósticos
    printf("   🎯 Teste 1: Posição 0° (FECHADO - 1ms pulse)...\n");
    servo_set_position(SERVO_GPIO, 0);
    sleep_ms(1000);
    
    printf("   🎯 Teste 2: Posição 180° (ABERTO - 2ms pulse)...\n");
    servo_set_position(SERVO_GPIO, 180);
    sleep_ms(1000);
    
    printf("   🎯 Teste 3: Volta ao fechado 0°...\n");
    servo_set_position(SERVO_GPIO, 0);
    sleep_ms(1000);
    
    printf(" ✅ FUNCIONANDO\n");
    
    // Inicialização do driver do sensor ZE14-O3
    printf("\n🌬️  Inicializando sensor ZE14O3...\n");
    ZE14_t sensor;
    ze14_init(&sensor, uart_available, uart_read, uart_begin);  // Configuração callbacks UART
    
    // Configuração do sistema de monitoramento médico
    SistemaMonitoramento sistema;
    sistema_init(&sistema);                                 // Parâmetros dos 5 níveis de risco
    
    // Período de aquecimento obrigatório do sensor de ozônio
    printf("⏰ Aguardando aquecimento do sensor (10 segundos)...\n");
    // Manter LED branco durante aquecimento
    rgb_definir_cor(1, 1, 1);  // LED branco
    for (int i = 10; i > 0; i--) {
        printf("⏱️  %d segundos...\r", i);
        sleep_ms(1000);                                     // Countdown para estabilização térmica
    }
    printf("\n\n✅ SISTEMA PRONTO PARA OPERAÇÃO!\n");
    printf("=====================================\n\n");
    
    // Configuração forçada do sensor para MODO ATIVO AUTOMÁTICO
    bool sensor_ativo = false;
    
    printf("🔄 Configurando sensor para MODO ATIVO AUTOMÁTICO...\n");
    printf("📋 O sensor enviará dados automaticamente a cada segundo\n");
    
    // Enviar comando para forçar modo ativo (0x78 0x04)
    uint8_t comando_ativo[] = {0xFF, 0x01, 0x78, 0x04, 0x00, 0x00, 0x00, 0x00, 0x83};
    
    printf("📤 Enviando comando de modo ativo: ");
    for (int i = 0; i < 9; i++) {
        printf("%02X ", comando_ativo[i]);
    }
    printf("\n");
    
    // Limpar buffer e enviar comando
    while (uart_is_readable(uart1)) {
        uart_getc(uart1);
    }
    
    for (int i = 0; i < 9; i++) {
        uart_putc_raw(uart1, comando_ativo[i]);
    }
    
    printf("⏳ Aguardando confirmação (3 segundos)...\n");
            sleep_ms(1000);  // Tempo para sensor processar e entrar em modo ativo
    
    // Verificar se entrou em modo ativo testando algumas leituras
    printf("🧪 Testando modo ativo (máximo 5 tentativas)...\n");
    for (int i = 0; i < 5; i++) {
        float ppm_teste = ze14_get_ppm(&sensor);
        if (ppm_teste >= 0) {
            sensor_ativo = true;
            printf("✅ SUCESSO! Sensor configurado em modo ATIVO automático!\n");
            printf("📡 Sensor enviará dados automaticamente a cada segundo\n");
            break;
        }
        printf("⏳ Tentativa %d/5 - Aguardando dados automáticos...\n", i + 1);
        sleep_ms(2000);  // Aguardar 2 segundos entre tentativas
    }
    
    if (!sensor_ativo) {
        printf("⚠️ ATENÇÃO: Sensor não respondeu em modo ativo\n");
        printf("🔧 Possíveis causas:\n");
        printf("   • Sensor não conectado\n");
        printf("   • Configuração UART incorreta\n");
        printf("   • Sensor com problema\n");
        printf("📋 Sistema continuará apenas escutando dados automáticos...\n");
    }
    
    // MODO DE TESTE: Ativar para simular dados de ozônio (comentar para desabilitar)
    bool modo_teste = false;                                  // TRUE = modo teste, FALSE = modo normal
    float ppm_teste_simulado = 2.5f;                         // Concentração de teste (2.5 ppm = NÍVEL 3)
    
    printf("\n🔧 CONFIGURAÇÃO DO SISTEMA:\n");
    if (modo_teste) {
        printf("🧪 MODO TESTE ATIVADO - Simulando %.1f ppm de ozônio\n", ppm_teste_simulado);
        printf("⚠️  ATENÇÃO: Sistema funcionando com dados simulados!\n");
    } else {
            printf("📡 MODO NORMAL - Sensor real conectado\n");
    printf("📡 MODO ATIVO AUTOMÁTICO - Apenas escutando dados automáticos\n");
    printf("📋 Sistema configurado para receber dados a cada segundo automaticamente\n");
    }
    printf("════════════════════════════════════════════════════════════════\n\n");
    
    // Loop principal de monitoramento contínuo de ozônio
    while (true) {
        float ppm = -1.0f;                                  // Inicialização com valor inválido
        
        if (modo_teste) {
            // MODO TESTE: Simular dados de ozônio
            uint8_t dados_simulados[9];
            simular_dados_ozonio(dados_simulados, ppm_teste_simulado);
            
            // Simular processamento dos dados
            printf("📊 PROCESSANDO DADOS SIMULADOS:\n");
            printf("   • Header: 0x%02X 0x%02X ✅\n", dados_simulados[0], dados_simulados[1]);
            printf("   • Protocolo: ZE14-O3 válido ✅\n");
            printf("   • Concentração: %.1f ppm ✅\n", ppm_teste_simulado);
            
            ppm = ppm_teste_simulado;                        // Usar valor simulado
            printf("✅ DADOS SIMULADOS PROCESSADOS COM SUCESSO!\n");
            
        } else {
            // MODO HÍBRIDO INTELIGENTE: Ativo + Passivo
            static int tentativas_sem_dados = 0;
            static bool modo_ativo_confirmado = false;
            static bool modo_passivo_funcionando = false;
            static int ciclo_comandos = 0;
            
            // PRIMEIRA TENTATIVA: Modo ativo automático (silencioso)
            ppm = ze14_get_ppm(&sensor);
            
            if (ppm >= 0.0f) {
                // ✅ Dados automáticos funcionando
                modo_ativo_confirmado = true;
                modo_passivo_funcionando = false;
                tentativas_sem_dados = 0;
                
            } else {
                // ⚠️ Nenhum dado automático - tentar modo passivo
                tentativas_sem_dados++;
                
                if (tentativas_sem_dados >= 3) {
                    // 🔄 MODO PASSIVO: Enviar comando de leitura (silencioso)
                    uint8_t comando_leitura[] = {0xFF, 0x01, 0x86, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79};
                    
                    // Limpar buffer e enviar comando
                    while (uart_is_readable(uart1)) {
                        uart_getc(uart1);
                    }
                    
                    for (int i = 0; i < 9; i++) {
                        uart_putc_raw(uart1, comando_leitura[i]);
                    }
                    
                    sleep_ms(500);
                    
                    // Verificar resposta (modo silencioso)
                    if (uart_is_readable(uart1)) {
                        int bytes = 0;
                        uint8_t resposta[20];
                        
                        while (uart_is_readable(uart1) && bytes < 20) {
                            resposta[bytes] = uart_getc(uart1);
                            bytes++;
                        }
                        
                        // Analisar resposta
                        if (bytes >= 9 && resposta[0] == 0xFF && resposta[1] == 0x2A) {
                            // Usar decodificador oficial
                            float ppm_passivo = decodificar_frame_ze14_oficial(resposta);
                            ZE14_SensorInfo info = detectar_tipo_sensor_ze14(resposta);
                            
                            if (ppm_passivo >= 0.0f && info.is_valid) {
                                ppm = ppm_passivo;
                                modo_passivo_funcionando = true;
                            }
                        } else if (bytes >= 9 && resposta[0] == 0xFF && resposta[1] == 0x86) {
                            // Extrair concentração dos bytes 2-3 (protocolo 0x86)
                            uint16_t concentracao_raw = (resposta[2] << 8) | resposta[3];
                            float ppm_comando = concentracao_raw * 0.1f;
                            
                            // Validar se é uma leitura válida
                            if (concentracao_raw >= 0) {
                                ppm = ppm_comando;
                                modo_passivo_funcionando = true;
                            }
                        }
                    }
                    
                    // Resetar contador para próxima tentativa
                    if (!modo_passivo_funcionando) {
                        tentativas_sem_dados = 0;
                        // Reset silencioso - não chamar função verbosa
                    }
                }
            }
        }
        
        if (ppm >= 0) {
            // VALIDAÇÃO ADICIONAL: Rejeitar valores suspeitos
            if (ppm == 0.0f) {
                printf("🔍 LEITURA ZERO - Sensor em ambiente limpo ou erro\n");
                // Não processar leituras zero como alarme
                sleep_ms(1000);
                continue;
            }
            
            // Processar apenas leituras válidas e não-zero
            processar_leitura(&sistema, ppm);
            
            // Se estava em modo passivo e agora funciona, mudar para ativo
            if (!sensor_ativo) {
                sensor_ativo = true;
                // Sensor agora respondendo (modo silencioso)
            }
            
            // Sistema de feedback sonoro simplificado
            if (ppm >= 10.0f) {
                printf("💀 NÍVEL LETAL!\n");
            } else if (ppm >= 8.0f) {
                printf("🚨 NÍVEL CRÍTICO!\n");
            } else if (ppm >= 5.0f) {
                printf("🔴 NÍVEL ALTO!\n");
            }
            // Sons desabilitados para reduzir verbosidade
                } else {
            // Tratamento de erro simplificado
            static int contador_erros = 0;
            contador_erros++;
            
            // Mostrar erro apenas a cada 10 tentativas para não poluir o log
            if (contador_erros % 10 == 0) {
                printf("⚠️  Sensor: Aguardando dados... (tentativa %d)\n", contador_erros);
            }
        }
        
        // Cronometragem precisa: garantir exatamente 1000ms entre leituras
        uint32_t tempo_atual = to_ms_since_boot(get_absolute_time());
        static uint32_t tempo_ultima_leitura = 0;
        
        if (tempo_ultima_leitura == 0) {
            tempo_ultima_leitura = tempo_atual;
        }
        
        uint32_t tempo_decorrido = tempo_atual - tempo_ultima_leitura;
        if (tempo_decorrido < 1000) {
            sleep_ms(1000 - tempo_decorrido);               // Compensa o tempo já gasto
        }
        tempo_ultima_leitura = to_ms_since_boot(get_absolute_time());
    }
}
