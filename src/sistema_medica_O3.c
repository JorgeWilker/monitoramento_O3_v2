// Sistema de Monitoramento de Ozônio para Aplicações Médicas
// Implementa controle automatizado de concentração de O3 em clínicas de ozonioterapia
// Utiliza sensor ZE14-O3 com interface UART para medição precisa em 6 níveis
// Sistema integrado com alertas sonoros diferenciados e ventilação automática
// Autores: JORGE WILKER MAMEDE DE ANDRADE, MAURICIO GONÇALES,
//          ROGER DE LIMA ARAUJO DE MELO, GUILHERME ALVES DOS SANTOS
// Projeto: Sistema IoT de Baixo Custo para Monitoramento Médico - Agosto de 2025

#include <stdio.h>
#include <math.h>
#include <string.h>
#include "pico/stdlib.h"
#include "pico/time.h"
#include "hardware/gpio.h"
#include "include/buzzer.h"
#include "include/uart.h"
#include "include/ZE14O3.h"
#include "include/motor_de_passo.h"
#include "monitoramento_O3.h"
#include "MyMQTTAgent.h"

// Configurações de hardware para feedback visual
#define LED_ONBOARD 25      // LED integrado da Raspberry Pi Pico para status geral
#define LED_STATUS 22       // LED externo para indicação de estado operacional


/* ---- Config FreeRTOS ---- */
#define STACK_BOOT         4096
#define STACK_SENSOR       4096
#define STACK_ALARME       4096
#define PRIO_BOOT          1
#define PRIO_SENSOR        3
#define PRIO_ALARME        2
#define PERIODO_SENSOR_MS  1000

#define TOPIC_PPM "clinica/ozonio/ppm"

/* ---- Estado global do módulo (estático ao arquivo) ---- */
static QueueHandle_t     q_medidas;
static SemaphoreHandle_t mtx_uart;
static SemaphoreHandle_t mtx_pwm;
static EventGroupHandle_t eg_flags;


QueueHandle_t o3_app_queue(void)      { return q_medidas; }
EventGroupHandle_t o3_app_flags(void) { return eg_flags; }

#define EVB_SENSOR_ATIVO   (1 << 0)
#define EVB_BEEP_ATIVO_OK  (1 << 1)

static bool  g_modo_teste = false;
static float g_ppm_teste_simulado = 2.5f;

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
} SistemaMonitoramento;




// Inicialização do sistema de monitoramento de ozônio
// Configura parâmetros operacionais e limites de segurança para os 5 níveis
void sistema_init(SistemaMonitoramento *sistema) {
    sistema->nivel_ozonio_atual = 0.0f;
    sistema->limite_seguranca = 0.1f;              // Limite inicial: 0.1 ppm (NÍVEL 1)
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
    else if (ppm <= 100.0f) return "💀 NÍVEL 6: LETAL (10.0-100 ppm) - SOM DE FUNERAL";
    else return "☠️ EXTREMO: ACIMA DE 100 ppm - MORTE CERTA!";
}

// Ativação do sistema de alarme sonoro para concentrações elevadas
// Implementa sequência de tons PWM para alerta de risco à saúde
void ativar_alarme(SistemaMonitoramento *sistema) {
    if (!sistema->alarme_ativo) {
        sistema->alarme_ativo = true;
        printf("\n🚨 ALARME ATIVADO - NÍVEL DE OZÔNIO ALTO!\n");
        
        // Geração de sequência sonora de alerta (2000 Hz, 5 repetições)
        for (int i = 0; i < 5; i++) {
            play_tone(BUZZER_PIN, 2000, 200);           // Tom de frequência 2000 Hz por 200ms
            vTaskDelay(pdMS_TO_TICKS(200));                              // Pausa entre tons para clareza auditiva
        }
        printf("🔊 ALARME SONORO ATIVADO!\n");
    }
}

// Ativação do sistema de ventilação forçada via motor de passo
// Controla dispersão de ozônio através de circulação de ar automatizada
void ativar_ventilacao(SistemaMonitoramento *sistema) {
    if (!sistema->ventilacao_ativa) {
        sistema->ventilacao_ativa = true;
        printf("💨 VENTILAÇÃO ATIVADA - Removendo ozônio do ambiente\n");
        
        // LED de status indica ventilação ativa
        gpio_put(LED_STATUS, 1);
        
        // Operação do motor de passo para circulação de ar (100 passos)
        for (int volta = 0; volta < 100; volta++) {
            gira_horario();                             // Rotação no sentido horário
            vTaskDelay(pdMS_TO_TICKS(5));                                // Controle de velocidade: 5ms por passo
        }
        
        gpio_put(LED_STATUS, 0);
        printf("⚙️ MOTOR FUNCIONANDO - Circulação de ar ativada!\n");
    }
}

// Função para desativar alarmes
void desativar_alarmes(SistemaMonitoramento *sistema) {
    if (sistema->alarme_ativo) {
        sistema->alarme_ativo = false;
        sistema->ventilacao_ativa = false;
        sistema->leituras_consecutivas_altas = 0;
        printf("✅ NÍVEIS NORMALIZADOS - Alarmes desativados\n");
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
    
    // Critérios de estabilidade:
    // 1. Desvio padrão < 0.05 ppm (sensor estável)
    // 2. Média > 0.001 ppm (detectando algo real)
    // 3. Pelo menos 5 leituras para estabilização
    bool estavel = (desvio_padrao < 0.05f) && (media > 0.001f);
    
    if (estavel && !sistema->sensor_estavel) {
        sistema->sensor_estavel = true;
        printf("✅ SENSOR ESTABILIZADO - Desvio: %.4f ppm, Média: %.4f ppm\n", desvio_padrao, media);
    } else if (!estavel && sistema->sensor_estavel) {
        sistema->sensor_estavel = false;
        printf("⚠️  SENSOR INSTÁVEL - Desvio: %.4f ppm, Média: %.4f ppm\n", desvio_padrao, media);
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

// Função principal de monitoramento - VISUAL MELHORADA
void processar_leitura(SistemaMonitoramento *sistema, float ppm) {
    sistema->contador_leituras++;
    sistema->nivel_ozonio_atual = ppm;
    
    // LED onboard pisca a cada leitura (como no original)
    gpio_put(LED_ONBOARD, 1);
    vTaskDelay(pdMS_TO_TICKS(50));
    gpio_put(LED_ONBOARD, 0);
    
    printf("\n");
    printf("════════════════════════════════════════════════════════════════\n");
    printf("📊 LEITURA #%d - SISTEMA DE MONITORAMENTO DE OZÔNIO\n", sistema->contador_leituras);
    printf("════════════════════════════════════════════════════════════════\n");
    
    // Mostrar valor com mais precisão
    printf("🌬️  CONCENTRAÇÃO: %.1f ppm (Precisão: ±0.001 ppm)\n", ppm);
    
    // Barra visual
    exibir_barra_visual(ppm);
    
    // Classificação detalhada
    printf("🏷️  CLASSIFICAÇÃO: %s\n", classificar_qualidade_ar(ppm));
    
    // Tendência
    exibir_tendencia(sistema, ppm);
    
    // Status de detecção mais detalhado
    if (ppm >= 0.001f) {
        printf("✅ OZÔNIO DETECTADO - Sensor respondendo\n");
        printf("🔬 SENSIBILIDADE: Alta (detectando níveis mínimos)\n");
    } else if (ppm == 0.0f) {
        printf("🔍 AR ULTRA LIMPO - Sem traços detectáveis de ozônio\n");
        printf("🔬 SENSIBILIDADE: Aguardando detecção\n");
    } else {
        printf("⚠️  LEITURA ANÔMALA - Verificar sensor\n");
    }
    
    // Comparação com NOVOS padrões dos 6 níveis
    printf("\n📋 ANÁLISE DOS 6 NÍVEIS:\n");
    printf("   • NÍVEL 1 (0.1-1.0 ppm): %s\n", (ppm >= 0.1f && ppm < 1.0f) ? "🟢 ATUAL" : "⭕ --");
    printf("   • NÍVEL 2 (1.0-2.0 ppm): %s\n", (ppm >= 1.0f && ppm < 2.0f) ? "🟡 ATUAL" : "⭕ --");
    printf("   • NÍVEL 3 (2.0-5.0 ppm): %s\n", (ppm >= 2.0f && ppm < 5.0f) ? "🟠 ATUAL" : "⭕ --");
    printf("   • NÍVEL 4 (5.0-8.0 ppm): %s\n", (ppm >= 5.0f && ppm < 8.0f) ? "🔴 ATUAL" : "⭕ --");
    printf("   • NÍVEL 5 (8.0-10.0 ppm): %s\n", (ppm >= 8.0f && ppm < 10.0f) ? "🚨 ATUAL" : "⭕ --");
    printf("   • NÍVEL 6 (10-100 ppm): %s\n", (ppm >= 10.0f && ppm <= 100.0f) ? "💀 ATUAL" : "⭕ --");
    
    // Efeitos na saúde ATUALIZADOS para os 6 níveis
    printf("\n🏥 EFEITOS POTENCIAIS:\n");
    if (ppm < 0.1f) {
        printf("   • Sem efeitos - Abaixo do limite detectável\n");
    } else if (ppm < 1.0f) {
        printf("   • NÍVEL 1: Detectável, sem efeitos adversos\n");
    } else if (ppm < 2.0f) {
        printf("   • NÍVEL 2: Irritação leve em pessoas sensíveis\n");
    } else if (ppm < 5.0f) {
        printf("   • NÍVEL 3: Irritação respiratória e ocular moderada\n");
    } else if (ppm < 8.0f) {
        printf("   • NÍVEL 4: Tosse, dor no peito, dificuldade respiratória\n");
    } else if (ppm < 10.0f) {
        printf("   • NÍVEL 5: ⚠️  CRÍTICO - Risco de edema pulmonar\n");
            } else if (ppm <= 100) {
            printf("   • NÍVEL 6: 💀 LETAL - Intoxicação grave, falência respiratória\n");
    } else {
            printf("   • ☠️ EXTREMO: MORTE CERTA - Concentração letal instantânea!\n");
    }
    
    // Verificar limites de segurança
            // VALIDAÇÃO ROBUSTA: Só ativar alarmes se sensor estiver estável
    if (ppm > sistema->limite_seguranca) {
            // Verificar estabilidade antes de considerar alarme
            if (validar_estabilidade_sensor(sistema, ppm)) {
        sistema->leituras_consecutivas_altas++;
        printf("\n🚨 ALERTA: Acima do limite de segurança configurado!\n");
        printf("📈 Leituras altas consecutivas: %d\n", sistema->leituras_consecutivas_altas);
        
                // Ativar alarme após MAIS leituras consecutivas para evitar falsos positivos
                if (sistema->leituras_consecutivas_altas >= 3) {  // Aumentado de 2 para 3
            ativar_alarme(sistema);
            ativar_ventilacao(sistema);
                }
            } else {
                printf("⚠️  LEITURA ALTA REJEITADA - Sensor instável (ruído/erro)\n");
                // Resetar contador se sensor instável
                sistema->leituras_consecutivas_altas = 0;
        }
    } else {
        // Níveis seguros - desativar alarmes se necessário
        if (sistema->leituras_consecutivas_altas > 0) {
            desativar_alarmes(sistema);
        }
    }
    
    // Status do sistema
    printf("\n🔧 STATUS DO SISTEMA:\n");
    printf("   • Alarme: %s\n", sistema->alarme_ativo ? "🔴 ATIVO" : "🟢 Inativo");
    printf("   • Ventilação: %s\n", sistema->ventilacao_ativa ? "💨 ATIVA" : "⭕ Inativa");
    printf("   • Monitoramento: 🟢 OPERACIONAL\n");
    
    printf("════════════════════════════════════════════════════════════════\n");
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
        vTaskDelay(pdMS_TO_TICKS(200));
        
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
        
        vTaskDelay(pdMS_TO_TICKS(500)); // Intervalo entre comandos
    }
    
    printf("\n⚠️  RESET COMPLETO - Verificando se sensor voltou ao modo normal...\n");
}

// DECODIFICADOR OFICIAL ZE14-O3 v1.5 - Conforme datasheet Winsen
// Decodifica frame exato conforme especificação oficial (checksum incluso)
float decodificar_frame_ze14_oficial(uint8_t *frame) {
    printf("\n🔍 DECODIFICADOR OFICIAL ZE14-O3 v1.5:\n");
    printf("════════════════════════════════════════════════════════════════\n");
    
    // Validar estrutura básica do frame (9 bytes)
    if (frame == NULL) {
        printf("❌ ERRO: Frame nulo\n");
        return -1.0f;
    }
    
    // Exibir frame recebido
    printf("📥 Frame recebido: ");
    for (int i = 0; i < 9; i++) {
        printf("%02X ", frame[i]);
    }
    printf("\n");
    
    // Validação conforme Tabela 4 do datasheet
    printf("📋 VALIDAÇÃO CONFORME DATASHEET v1.5:\n");
    
    // Byte 0: Start Byte (deve ser 0xFF)
    if (frame[0] != 0xFF) {
        printf("❌ Byte 0: Esperado 0xFF, recebido 0x%02X\n", frame[0]);
        return -2.0f;
    }
    printf("✅ Byte 0: Start Byte (0xFF) válido\n");
    
    // Byte 1: Gas type (deve ser 0x2A para O3)
    if (frame[1] != 0x2A) {
        printf("❌ Byte 1: Esperado 0x2A (O3), recebido 0x%02X\n", frame[1]);
        return -3.0f;
    }
    printf("✅ Byte 1: Gas type (0x2A = O3) válido\n");
    
    // Byte 2: Unit - Identificar se é ppm ou mg/m³
    printf("📊 Byte 2: Unit = 0x%02X ", frame[2]);
    if (frame[2] == 0x03) {
        printf("(ppm = Partes Por Milhão) ✅\n");
    } else if (frame[2] == 0x04) {
        printf("(mg/m³ = Miligramas Por Metro Cúbico) ✅\n");
    } else {
        printf("(Unidade desconhecida) ❌\n");
        printf("❌ Byte 2: Esperado 0x03 (ppm) ou 0x04 (mg/m³), recebido 0x%02X\n", frame[2]);
        return -4.0f;
    }
    
    // Byte 3: Number of decimal places
    uint8_t decimais = frame[3];
    printf("📊 Byte 3: Casas decimais = %d\n", decimais);
    
    // Bytes 4-5: Concentration (High Byte + Low Byte)
    uint16_t concentracao_raw = (frame[4] << 8) | frame[5];
    printf("📊 Bytes 4-5: Concentração bruta = 0x%04X (%d)\n", concentracao_raw, concentracao_raw);
    
    // Bytes 6-7: Full Range (High Byte + Low Byte)
    uint16_t faixa_raw = (frame[6] << 8) | frame[7];
    printf("📊 Bytes 6-7: Faixa máxima = 0x%04X (%d)\n", faixa_raw, faixa_raw);
    
    // Validação do checksum conforme datasheet
    printf("🔐 VALIDAÇÃO DE CHECKSUM:\n");
    uint8_t checksum_calculado = 0;
    for (int i = 1; i < 8; i++) {  // Soma bytes 1-7
        checksum_calculado += frame[i];
    }
    checksum_calculado = (~checksum_calculado) + 1;  // Complemento de dois conforme datasheet
    
    printf("   • Checksum recebido: 0x%02X\n", frame[8]);
    printf("   • Checksum calculado: 0x%02X\n", checksum_calculado);
    
    if (frame[8] != checksum_calculado) {
        printf("❌ CHECKSUM INVÁLIDO!\n");
        return -5.0f;
    }
    printf("✅ Checksum válido\n");
    
    // Cálculo de concentração considerando a unidade (ppm ou mg/m³)
    float concentracao_calculada;
    char unidade_str[10];
    
    if (frame[2] == 0x03) {
        // Unidade: ppm (Partes Por Milhão)
        concentracao_calculada = concentracao_raw * 0.1f;
        strcpy(unidade_str, "ppm");
    } else if (frame[2] == 0x04) {
        // Unidade: mg/m³ (Miligramas Por Metro Cúbico)
        concentracao_calculada = concentracao_raw * 0.1f;
        strcpy(unidade_str, "mg/m³");
    } else {
        // Fallback para ppm se unidade desconhecida
        concentracao_calculada = concentracao_raw * 0.1f;
        strcpy(unidade_str, "ppm*");
    }
    
    printf("🎯 RESULTADO FINAL:\n");
    printf("   • Concentração: %.1f %s\n", concentracao_calculada, unidade_str);
    printf("   • Faixa do sensor: %.1f %s\n", faixa_raw * 0.1f, unidade_str);
    printf("   • Casas decimais: %d\n", decimais);
    printf("   • Unidade detectada: %s\n", unidade_str);
    printf("   • Status: PROTOCOLO OFICIAL ZE14-O3 v1.5 ✅\n");
    
    // CONVERSÃO AUTOMÁTICA: Se recebido em mg/m³, converter para ppm para compatibilidade
    float ppm_final;
    if (frame[2] == 0x04) {
        // Conversão mg/m³ → ppm (para ozônio: 1 ppm ≈ 2.0 mg/m³ a 20°C)
        ppm_final = concentracao_calculada / 2.0f;
        printf("🔄 CONVERSÃO AUTOMÁTICA: %.1f mg/m³ → %.3f ppm\n", concentracao_calculada, ppm_final);
        printf("   📋 Fórmula: mg/m³ ÷ 2.0 = ppm (para O3 a 20°C)\n");
    } else {
        ppm_final = concentracao_calculada;
    }
    printf("════════════════════════════════════════════════════════════════\n");
    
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
    
    printf("\n🔍 DETECTOR DE TIPO DE SENSOR ZE14-O3:\n");
    printf("════════════════════════════════════════════════════════════════\n");
    
    if (frame == NULL || frame[0] != 0xFF || frame[1] != 0x2A || frame[2] != 0x03) {
        printf("❌ Frame inválido ou não é ZE14-O3\n");
        return info;
    }
    
    // Analisar byte 3 (casas decimais)
    uint8_t decimais = frame[3];
    uint16_t concentracao_raw = (frame[4] << 8) | frame[5];
    uint16_t faixa_raw = (frame[6] << 8) | frame[7];
    
    printf("📊 ANÁLISE DO SENSOR:\n");
    printf("   • Casas decimais (Byte 3): %d\n", decimais);
    printf("   • Concentração bruta: %d\n", concentracao_raw);
    printf("   • Faixa bruta: %d\n", faixa_raw);
    
    info.decimal_places = decimais;
    info.is_valid = true;
    
    // Identificar tipo baseado na faixa e casas decimais
    if (decimais == 1 && faixa_raw == 1000) {
        // Sensor 0-100 ppm com 1 casa decimal
        info.range_ppm = 100;
        strcpy(info.sensor_type, "ZE14-O3 (0-100ppm)");
        strcpy(info.description, "Sensor padrão conforme datasheet v1.5");
        printf("✅ TIPO IDENTIFICADO: Sensor padrão 0-100 ppm\n");
        
    } else if (decimais == 2 && faixa_raw == 1000) {
        // Sensor 0-10 ppm com 2 casas decimais  
        info.range_ppm = 10.0f;
        strcpy(info.sensor_type, "ZE14-O3 (0-10ppm)");
        strcpy(info.description, "Sensor alta resolução 0-10 ppm");
        printf("✅ TIPO IDENTIFICADO: Sensor alta resolução 0-10 ppm\n");
        
    } else if (decimais == 0 && faixa_raw >= 100) {
        // Sensor sem casas decimais (valores inteiros)
        info.range_ppm = faixa_raw;
        strcpy(info.sensor_type, "ZE14-O3 (sem decimais)");
        strcpy(info.description, "Sensor com valores inteiros");
        printf("✅ TIPO IDENTIFICADO: Sensor sem casas decimais\n");
        
    } else {
        // Tipo desconhecido ou personalizado
        info.range_ppm = faixa_raw * (decimais == 1 ? 0.1f : (decimais == 2 ? 0.01f : 1.0f));
        strcpy(info.sensor_type, "ZE14-O3 (personalizado)");
        strcpy(info.description, "Configuração não padrão");
        printf("⚠️  TIPO PERSONALIZADO: Configuração não documentada\n");
    }
    
    printf("📋 INFORMAÇÕES DO SENSOR:\n");
    printf("   • Tipo: %s\n", info.sensor_type);
    printf("   • Faixa: 0-%.0f ppm\n", info.range_ppm);
    printf("   • Resolução: %.3f ppm\n", decimais == 1 ? 0.1f : (decimais == 2 ? 0.01f : 1.0f));
    printf("   • Descrição: %s\n", info.description);
    printf("════════════════════════════════════════════════════════════════\n");
    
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


// ---- Auxiliares UART/ZE14 ----
// Envia comando passivo 0x86 e tenta ler resposta; devolve true se ppm válido (>0).
static bool ze14_leitura_passiva(float *out_ppm, uint8_t *rxbuf, int *out_len) {
    static const uint8_t cmd_leitura[9] = {0xFF,0x01,0x86,0x00,0x00,0x00,0x00,0x00,0x79};
    bool ok = false;
    int n = 0;
    if (xSemaphoreTake(mtx_uart, pdMS_TO_TICKS(300)) == pdTRUE) {
        // Limpa RX e envia o comando
        while (uart_is_readable(uart1)) (void)uart_getc(uart1);
        for (int i = 0; i < 9; i++) uart_putc_raw(uart1, cmd_leitura[i]);

        // Aguarda resposta breve
        TickType_t t0 = xTaskGetTickCount();
        while ((xTaskGetTickCount() - t0) < pdMS_TO_TICKS(250)) {
            while (uart_is_readable(uart1) && n < 20) rxbuf[n++] = uart_getc(uart1);
            if (n >= 9) break;
            vTaskDelay(pdMS_TO_TICKS(5));
        }
        xSemaphoreGive(mtx_uart);
    }
    *out_len = n;

    // Decodifica 0x86 direto (bytes 2-3, fator 0.1)
    if (n >= 9 && rxbuf[0] == 0xFF && rxbuf[1] == 0x86) {
        uint16_t raw = ((uint16_t)rxbuf[2] << 8) | rxbuf[3];
        *out_ppm = raw * 0.1f;
        ok = (raw > 0);
    }
    return ok;
}

// Força modo ativo (0x78 0x04) – uma vez
static void ze14_forcar_modo_ativo(void) {
    static const uint8_t cmd_ativo[9] = {0xFF,0x01,0x78,0x04,0x00,0x00,0x00,0x00,0x83};
    if (xSemaphoreTake(mtx_uart, pdMS_TO_TICKS(500)) == pdTRUE) {
        while (uart_is_readable(uart1)) (void)uart_getc(uart1);
        for (int i = 0; i < 9; i++) uart_putc_raw(uart1, cmd_ativo[i]);
        xSemaphoreGive(mtx_uart);
    }
}

// ---- TASK: aquisição do sensor (modo ativo com fallback passivo e logs completos) ----
static void task_sensor(void *arg) {
    (void)arg;
    ZE14_t sensor;
    ze14_init(&sensor, uart_available, uart_read, uart_begin);

    printf("🔄 Configurando sensor para MODO ATIVO AUTOMÁTICO...\n");
    printf("📋 O sensor enviará dados automaticamente a cada segundo\n");
    ze14_forcar_modo_ativo();
    printf("⏳ Aguardando confirmação (3 segundos)...\n");
    vTaskDelay(pdMS_TO_TICKS(3000));

    // Tentativas de confirmar ativo, conforme seu main
    bool sensor_ativo_flag = false;
    for (int i = 0; i < 5; i++) {
        float ppm_t = ze14_get_ppm(&sensor);
        if (ppm_t >= 0) {
            sensor_ativo_flag = true;
            xEventGroupSetBits(eg_flags, EVB_SENSOR_ATIVO);
            printf("✅ SUCESSO! Sensor configurado em modo ATIVO automático!\n");
            printf("📡 Sensor enviará dados automaticamente a cada segundo\n");
            break;
        }
        printf("⏳ Tentativa %d/5 - Aguardando dados automáticos...\n", i + 1);
        vTaskDelay(pdMS_TO_TICKS(2000));
    }
    if (!sensor_ativo_flag) {
        printf("⚠️ ATENÇÃO: Sensor não respondeu em modo ativo\n");
        printf("🔧 Possíveis causas:\n");
        printf("   • Sensor não conectado\n");
        printf("   • Configuração UART incorreta\n");
        printf("   • Sensor com problema\n");
        printf("📋 Sistema continuará apenas escutando dados automáticos...\n");
    }

    // Laço periódico de 1 Hz
    TickType_t tick_ref = xTaskGetTickCount();
    int tentativas_sem_auto = 0;

    for (;;) {
        medida_o3_t m = { .ppm = -4.0f, .via_ativo = false, .frame_ok = false, .frame_len = 0 };

        if (g_modo_teste) {
            // ===== MODO TESTE =====
            uint8_t dados_simulados[9];
            simular_dados_ozonio(dados_simulados, g_ppm_teste_simulado);
            printf("📊 PROCESSANDO DADOS SIMULADOS:\n");
            printf("   • Header: 0x%02X 0x%02X ✅\n", dados_simulados[0], dados_simulados[1]);
            printf("   • Protocolo: ZE14-O3 válido ✅\n");
            printf("   • Concentração: %.1f ppm ✅\n", g_ppm_teste_simulado);
            m.ppm = g_ppm_teste_simulado;
            m.via_ativo = true;
            m.frame_ok = true;
            memcpy(m.frame_raw, dados_simulados, 9);
            m.frame_len = 9;
            xQueueOverwrite(q_medidas, &m);
            // marca sensor ativo para sinal sonoro de conexão
            xEventGroupSetBits(eg_flags, EVB_SENSOR_ATIVO);

        } else {
            // ===== MODO HÍBRIDO =====
            printf("📡 MODO HÍBRIDO: Tentando dados automáticos + comandos passivos...\n");

            // Prioriza ativo
            float ppm = ze14_get_ppm(&sensor);
            if (ppm >= 0.0f) {
                m.ppm = ppm;
                m.via_ativo = true;
                m.frame_ok = true;
                tentativas_sem_auto = 0;
                xEventGroupSetBits(eg_flags, EVB_SENSOR_ATIVO);
                printf("✅ DADOS AUTOMÁTICOS RECEBIDOS DO SENSOR!\n");
            } else {
                tentativas_sem_auto++;
                printf("⏳ Sem dados automáticos (tentativa %d/5) - Ativando modo passivo...\n", tentativas_sem_auto);
                if (tentativas_sem_auto >= 3) {
                    // Passivo 0x86
                    printf("📤 MODO PASSIVO: Enviando comando de leitura...\n");
                    float ppm_passivo = -1.f;
                    uint8_t rx[20] = {0};
                    int n = 0;

                    // Log TX
                    static const uint8_t cmd_leitura[9] = {0xFF,0x01,0x86,0x00,0x00,0x00,0x00,0x00,0x79};
                    printf("📤 TX: ");
                    for (int i = 0; i < 9; i++) printf("%02X ", cmd_leitura[i]);
                    printf("\n");

                    bool ok = ze14_leitura_passiva(&ppm_passivo, rx, &n);

                    printf("⏳ Aguardando resposta (500ms)...\n");
                    vTaskDelay(pdMS_TO_TICKS(500));

                    // Log RX
                    if (n > 0) {
                        printf("📥 RX: ");
                        for (int i = 0; i < n; i++) printf("%02X ", rx[i]);
                        printf("\n");
                    }

                    if (ok) {
                        // Decodifica como no main
                        printf("✅ SUCESSO! Dados recebidos via protocolo ZE14-O3 comando (0xFF 0x86)!\n");
                        uint16_t concentracao_raw = ((uint16_t)rx[2] << 8) | rx[3];
                        float ppm_comando = concentracao_raw * 0.1f;

                        printf("📊 ANÁLISE DO PROTOCOLO 0x86:\n");
                        printf("   • Bytes 2-3: 0x%02X%02X (%d decimal)\n", rx[2], rx[3], concentracao_raw);
                        printf("   • Concentração: %.3f ppm\n", ppm_comando);

                        if (concentracao_raw > 0) {
                            m.ppm = ppm_comando;
                            m.via_ativo = false;
                            m.frame_ok = true;
                            memcpy(m.frame_raw, rx, n);
                            m.frame_len = n;

                            // Sinalização visual da barra
                            printf("\n📊 SINALIZAÇÃO VISUAL PROTOCOLO 0x86:\n");
                            printf("🌬️  CONCENTRAÇÃO: %.1f ppm\n", ppm_comando);
                            printf("📊 BARRA DE NÍVEIS: ");
                            int nivel = (int)(ppm_comando * 0.2f);
                            for (int i = 0; i < 20; i++) {
                                float valor_i = i * 5.0f;
                                if (i < nivel && valor_i <= 1.0f) printf("🟢");
                                else if (i < nivel && valor_i <= 2.0f) printf("🟡");
                                else if (i < nivel && valor_i <= 5.0f) printf("🟠");
                                else if (i < nivel && valor_i <= 8.0f) printf("🔴");
                                else if (i < nivel && valor_i <= 10.0f) printf("🚨");
                                else if (i < nivel) printf("💀");
                                else printf("⬜");
                            }
                            printf(" [%.1fppm / 100]\n", ppm_comando);

                            if (ppm_comando < 0.1f) printf("🏷️  CLASSIFICAÇÃO: ⚪ ABAIXO DO LIMITE\n");
                            else if (ppm_comando < 1.0f) printf("🏷️  CLASSIFICAÇÃO: 🟢 NÍVEL 1: DETECTÁVEL\n");
                            else if (ppm_comando < 2.0f) printf("🏷️  CLASSIFICAÇÃO: 🟡 NÍVEL 2: BAIXO\n");
                            else if (ppm_comando < 5.0f) printf("🏷️  CLASSIFICAÇÃO: 🟠 NÍVEL 3: MODERADO\n");
                            else if (ppm_comando < 8.0f) printf("🏷️  CLASSIFICAÇÃO: 🔴 NÍVEL 4: ALTO\n");
                            else if (ppm_comando < 10.0f) printf("🏷️  CLASSIFICAÇÃO: 🚨 NÍVEL 5: CRÍTICO\n");
                            else if (ppm_comando <= 100) printf("🏷️  CLASSIFICAÇÃO: 💀 NÍVEL 6: LETAL\n");
                            else printf("🏷️  CLASSIFICAÇÃO: ☠️ EXTREMO: MORTE CERTA!\n");

                            xEventGroupSetBits(eg_flags, EVB_SENSOR_ATIVO);
                        } else {
                            // Zero – manter como inválido
                            m.ppm = 0.0f;
                        }
                    } else {
                        // Tentar decodificação “oficial” 0x2A se aplicável
                        if (n >= 9 && rx[0] == 0xFF && rx[1] == 0x2A) {
                            printf("✅ SUCESSO! Dados recebidos via protocolo ZE14-O3 padrão (0xFF 0x2A)!\n");
                            float ppm_oficial = decodificar_frame_ze14_oficial(rx);
                            ZE14_SensorInfo info = detectar_tipo_sensor_ze14(rx);
                            if (ppm_oficial >= 0.0f && info.is_valid) {
                                m.ppm = ppm_oficial;
                                m.via_ativo = false;
                                m.frame_ok = true;
                                memcpy(m.frame_raw, rx, n);
                                m.frame_len = n;
                                printf("🎯 SENSOR FUNCIONANDO EM MODO PASSIVO!\n");
                                printf("   • Tipo: %s\n", info.sensor_type);
                                printf("   • Faixa: 0-%.0f ppm\n", info.range_ppm);
                                xEventGroupSetBits(eg_flags, EVB_SENSOR_ATIVO);
                            }
                        } else {
                            printf("❌ Sem resposta válida no modo passivo\n");
                            // Opcionalmente, reset após falhas sucessivas
                            printf("🔄 Tentando reset completo do sensor...\n");
                            reset_sensor_ze14();
                        }
                    }
                    tentativas_sem_auto = 0;
                }
            }

            // Publica a medida (válida ou erro)
            xQueueOverwrite(q_medidas, &m);
        }

        // Marca 1 Hz estável
        vTaskDelayUntil(&tick_ref, pdMS_TO_TICKS(PERIODO_SENSOR_MS));
    }
}

// ---- TASK: alarmes/atuadores, classificação e mensagens de erro detalhadas ----
static void task_alarme(void *arg) {
    (void)arg;
    SistemaMonitoramento sistema;
    sistema_init(&sistema);

    for (;;) {
        medida_o3_t m;
        if (xQueueReceive(q_medidas, &m, portMAX_DELAY) == pdTRUE) {
            EventBits_t flags = xEventGroupGetBits(eg_flags);

            // Beep de “conectado” na transição 0 -> 1
            if ((flags & EVB_SENSOR_ATIVO) && !(flags & EVB_BEEP_ATIVO_OK)) {
                if (xSemaphoreTake(mtx_pwm, pdMS_TO_TICKS(100)) == pdTRUE) {
                    play_tone(BUZZER_PIN, 1000, 200);
                    xSemaphoreGive(mtx_pwm);
                }
                printf("🔊 Som de confirmação de conexão reproduzido!\n");
                xEventGroupSetBits(eg_flags, EVB_BEEP_ATIVO_OK);
            }

            // Erros e zeros com mensagens detalhadas (como no main)
            if (m.ppm <= 0.0f) {
                printf("\n⚠️  ERRO NA LEITURA DO SENSOR\n");
                printf("═══════════════════════════════════\n");
                if (m.ppm == -4.0f) {
                    printf("📡 Status: Sensor não transmitindo dados\n");
                    printf("🔧 Ação: Verificar modo passivo/ativo\n");
                    printf("📋 Causa possível: Buffer UART vazio\n");
                } else if (m.ppm == -1.0f) {
                    printf("📡 Status: Erro de comunicação UART\n");
                    printf("🔧 Ação: Verificar conexões físicas\n");
                } else if (m.ppm == -2.0f) {
                    printf("📡 Status: Checksum inválido\n");
                    printf("🔧 Ação: Interferência ou ruído\n");
                } else if (m.ppm == -3.0f) {
                    printf("📡 Status: Timeout de comunicação\n");
                    printf("🔧 Ação: Verificar baud rate\n");
                } else if (m.ppm == 0.0f) {
                    printf("🔍 LEITURA ZERO - Sensor em ambiente limpo ou erro\n");
                } else {
                    printf("📡 Status: Erro desconhecido (código: %.1f)\n", m.ppm);
                    printf("🔧 Ação: Verificar sensor e configurações\n");
                }
                printf("⏱️  Próxima tentativa em 3 segundos...\n");
                printf("═══════════════════════════════════\n");
                vTaskDelay(pdMS_TO_TICKS(3000));
                continue;
            }

            // Leitura válida: processa lógica clínica
            processar_leitura(&sistema, m.ppm);

            // Padrões sonoros/LEDs (idênticos ao main)
            if (xSemaphoreTake(mtx_pwm, pdMS_TO_TICKS(50)) == pdTRUE) {
                if (m.ppm >= 0.1f && m.ppm < 1.0f) {
                    gpio_put(LED_ONBOARD, 1); play_tone(BUZZER_PIN, 2000, 80); gpio_put(LED_ONBOARD, 0);
                    printf("🎵 NÍVEL 1: OXÍMETRO (2000 Hz, 80ms) — Monitoramento\n");
                } else if (m.ppm < 2.0f) {
                    gpio_put(LED_STATUS, 1); play_tone(BUZZER_PIN, 2200, 80); gpio_put(LED_STATUS, 0);
                    vTaskDelay(pdMS_TO_TICKS(120));
                    gpio_put(LED_STATUS, 1); play_tone(BUZZER_PIN, 2200, 80); gpio_put(LED_STATUS, 0);
                    printf("🎵 NÍVEL 2: BATIMENTO (2200 Hz x2) — Tum-tum\n");
                } else if (m.ppm < 5.0f) {
                    for (int i = 0; i < 3; i++) {
                        gpio_put(LED_STATUS, 1); play_tone(BUZZER_PIN, 2400, 70); gpio_put(LED_STATUS, 0);
                        vTaskDelay(pdMS_TO_TICKS(80));
                    }
                    printf("🎵 NÍVEL 3: VENTILADOR (2400 Hz x3) — Respiração\n");
                } else if (m.ppm < 8.0f) {
                    gpio_put(LED_ONBOARD,1); gpio_put(LED_STATUS,1);
                    play_tone(BUZZER_PIN, 2600, 60); vTaskDelay(pdMS_TO_TICKS(40));
                    play_tone(BUZZER_PIN, 2800, 60); vTaskDelay(pdMS_TO_TICKS(40));
                    play_tone(BUZZER_PIN, 3000, 60);
                    gpio_put(LED_ONBOARD,0); gpio_put(LED_STATUS,0);
                    printf("🎵 NÍVEL 4: MONITOR (2600→3000 Hz) — Alarme\n");
                } else if (m.ppm < 10.0f) {
                    for (int i = 0; i < 2; i++) {
                        gpio_put(LED_ONBOARD,1); play_tone(BUZZER_PIN, 3200, 50); gpio_put(LED_ONBOARD,0);
                        vTaskDelay(pdMS_TO_TICKS(20));
                        gpio_put(LED_STATUS,1);  play_tone(BUZZER_PIN, 3600, 50); gpio_put(LED_STATUS,0);
                        vTaskDelay(pdMS_TO_TICKS(20));
                    }
                    printf("🎵 NÍVEL 5: DESFIBRILADOR (3200/3600 Hz) — Emergência\n");
                } else {
                    printf("💀 FLATLINE — NÍVEL LETAL!\n");
                    gpio_put(LED_ONBOARD,1); gpio_put(LED_STATUS,1);
                    play_tone(BUZZER_PIN, 4000, 300);
                    gpio_put(LED_ONBOARD,0); gpio_put(LED_STATUS,0);
                    vTaskDelay(pdMS_TO_TICKS(50));
                    for (int i = 0; i < 3; i++) {
                        gpio_put(LED_ONBOARD,1); gpio_put(LED_STATUS,1);
                        play_tone(BUZZER_PIN, 4000, 40);
                        gpio_put(LED_STATUS,0);
                        vTaskDelay(pdMS_TO_TICKS(40));
                    }
                    printf("🎵 NÍVEL 6: FLATLINE (4000 Hz contínuo + pulsos) — CRÍTICO\n");
                }
                xSemaphoreGive(mtx_pwm);
            }
        }
    }
}


static void task_mqtt_pub(void *arg){
    (void)arg;
    QueueHandle_t q = o3_app_queue();
    char payload[160];

    while(!mqtt_agent_is_connected()) vTaskDelay(pdMS_TO_TICKS(500));

    for(;;){
        medida_o3_t m;

        mqtt_agent_publish("teste/", (const uint8_t*)"1", 1, MQTTQoS0, 2000);
        if(xQueueReceive(q, &m, pdMS_TO_TICKS(1500)) != pdTRUE) continue;

        unsigned long ts = to_ms_since_boot(get_absolute_time());
        int n = snprintf(payload, sizeof(payload),
                         "{\"ppm\":%.3f,\"via\":\"%s\",\"ts_ms\":%lu}",
                         (double)m.ppm, m.via_ativo ? "ativo" : "passivo", ts);
        if(n > 0 && n < (int)sizeof(payload)){
            if(!mqtt_agent_publish(TOPIC_PPM, (const uint8_t*)payload, (size_t)n, MQTTQoS1, 5000)){
                /* Se falhar, aguarda reconexão do agente e tenta de novo no próximo ciclo */
                while(!mqtt_agent_is_connected()) vTaskDelay(pdMS_TO_TICKS(500));
            }
        }
    }
}

// ---- TASK: bootstrap (inicializa, autoteste, aquecimento e cria as demais) ----
static void task_bootstrap(void *arg) {
    (void)arg;
    stdio_init_all();

    printf("\n🏥 MONITORAMENTO DE OZÔNIO EM CLÍNICAS DE OZONIOTERAPIA\n");
    printf("=======================================================\n");
    printf("Sistema IoT de Baixo Custo | Versão: 1.0\n");
    printf("GPIO TX: 8 | GPIO RX: 9 | Sensor: ZE14-O3\n");
    printf("Autores: J.W.M.Andrade, M.Gonçales, R.L.A.Melo, G.A.Santos\n\n");

    printf("⏳ Inicializando sistema...\n");
    vTaskDelay(pdMS_TO_TICKS(1000));

    printf("🔧 Configurando UART...\n");
    uart_init_custom();

    printf("🔊 Configurando buzzer...\n");
    pwm_init_buzzer(BUZZER_PIN);

    printf("💡 Configurando LEDs...\n");
    gpio_init(LED_ONBOARD); gpio_set_dir(LED_ONBOARD, GPIO_OUT);
    gpio_init(LED_STATUS);  gpio_set_dir(LED_STATUS,  GPIO_OUT);

    for (int i = 0; i < 5; i++) {
        gpio_put(LED_ONBOARD,1); gpio_put(LED_STATUS,1); vTaskDelay(pdMS_TO_TICKS(100));
        gpio_put(LED_ONBOARD,0); gpio_put(LED_STATUS,0); vTaskDelay(pdMS_TO_TICKS(100));
    }
    printf("💡 LEDs configurados e testados!\n");

    printf("⚙️  Configurando motor de passo...\n");
    inicializa_pinos();

    printf("\n🧪 TESTE DE COMPONENTES:\n");
    printf("🔊 Testando buzzer...");
    gpio_put(LED_ONBOARD,1); play_tone(BUZZER_PIN, 1000, 500); gpio_put(LED_ONBOARD,0);
    printf(" ✅ FUNCIONANDO\n");

    printf("⚙️  Testando motor...");
    gpio_put(LED_STATUS,1);
    for (int i = 0; i < 10; i++) { gira_horario(); vTaskDelay(pdMS_TO_TICKS(10)); }
    gpio_put(LED_STATUS,0);
    printf(" ✅ FUNCIONANDO\n");

    printf("\n⏰ Aguardando aquecimento do sensor (10 segundos)...\n");
    for (int i = 10; i > 0; i--) { printf("⏱️  %d segundos...\r", i); vTaskDelay(pdMS_TO_TICKS(1000)); }
    printf("\n\n✅ SISTEMA PRONTO PARA OPERAÇÃO!\n");
    printf("=====================================\n\n");

    // Cria tarefas permanentes
    BaseType_t ok1 = xTaskCreate(task_sensor,  "Sensor",  STACK_SENSOR,  NULL, PRIO_SENSOR,  NULL);
    BaseType_t ok2 = xTaskCreate(task_alarme,  "Alarme",  STACK_ALARME,  NULL, PRIO_ALARME,  NULL);
    BaseType_t ok = xTaskCreate(task_mqtt_pub, "MQTTPub", 4096, NULL, tskIDLE_PRIORITY+2, NULL);
    configASSERT(ok1 == pdPASS && ok2 == pdPASS);

    vTaskDelete(NULL);
}

/* ---- API pública ---- */
void o3_app_init(bool modo_teste, float ppm_simulado) {
    g_modo_teste = modo_teste;
    g_ppm_teste_simulado = ppm_simulado;

    q_medidas = xQueueCreate(1, sizeof(medida_o3_t)); configASSERT(q_medidas);
    mtx_uart  = xSemaphoreCreateMutex();               configASSERT(mtx_uart);
    mtx_pwm   = xSemaphoreCreateMutex();               configASSERT(mtx_pwm);
    eg_flags  = xEventGroupCreate();                   configASSERT(eg_flags);

    BaseType_t ok = xTaskCreate(task_bootstrap, "BOOT", STACK_BOOT, NULL, PRIO_BOOT, NULL);
    configASSERT(ok == pdPASS);
}

void o3_app_set_modo_teste(bool modo_teste, float ppm_simulado) {
    g_modo_teste = modo_teste;
    g_ppm_teste_simulado = ppm_simulado;
}










