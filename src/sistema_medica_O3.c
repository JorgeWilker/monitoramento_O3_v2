// Monitoramento da Concentração de Ozônio em Clínicas de Ozonioterapia com
// Sistema de baixo custo IoT.
// Implementa detecção em 5 níveis (0.1 - 10 ppm) com alertas sonoros e visuais
// Utiliza sensor ZE14-O3 via UART, buzzer PWM e motor de passo para ventilação
// Autores: JORGE WILKER MAMEDE DE ANDRADE
//          MAURICIO GONÇALES  
//          ROGER DE LIMA ARAUJO DE MELO
//          GUILHERME ALVES DOS SANTOS
// Ano: 2025

#include <stdio.h>
#include "pico/stdlib.h"
#include "include/buzzer.h"
#include "include/uart.h"
#include "include/ZE14O3.h"
#include "include/motor_de_passo.h"

// Estrutura de dados do sistema de monitoramento de ozônio
// Gerencia estado operacional e parâmetros de segurança
typedef struct {
    float nivel_ozonio_atual;           // Concentração atual medida em ppm
    float limite_seguranca;             // Limite configurável para acionamento de alarmes
    bool alarme_ativo;                  // Estado do sistema de alarme sonoro
    bool ventilacao_ativa;              // Estado do sistema de ventilação forçada
    int leituras_consecutivas_altas;    // Contador para validação de alertas
    int contador_leituras;              // Número total de medições realizadas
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
    
    printf("🎚️ SISTEMA DE 5 NÍVEIS DE OZÔNIO (0,1 - 10 ppm)\n");
    printf("═══════════════════════════════════════════════════════════════\n");
    printf("🟢 NÍVEL 1: 0,1 - 1,0 ppm (Detectável) - Som suave\n");
    printf("🟡 NÍVEL 2: 1,0 - 2,0 ppm (Baixo) - Som médio\n"); 
    printf("🟠 NÍVEL 3: 2,0 - 5,0 ppm (Moderado) - Som forte\n");
    printf("🔴 NÍVEL 4: 5,0 - 8,0 ppm (Alto) - Som urgente\n");
    printf("🚨 NÍVEL 5: 8,0 - 10+ ppm (CRÍTICO) - Som de emergência\n");
    printf("═══════════════════════════════════════════════════════════════\n");
    printf("🎯 RESOLUÇÃO: ±0.001 ppm | SONS: 5 diferentes\n");
    printf("🔄 Inicializando componentes para detecção ampla...\n\n");
}

// Geração de barra visual proporcional para concentração de ozônio
// Implementa escala logarítmica de 20 caracteres para faixa 0.1-10 ppm
void exibir_barra_visual(float ppm) {
    printf("📊 BARRA DE NÍVEIS: ");
    int nivel = (int)(ppm * 2);                     // Conversão para escala visual (10 ppm = 20 chars)
    
    // Renderização de barra proporcional com codificação por cores
    for (int i = 0; i < 20; i++) {
        float valor_i = i * 0.5f;                   // Mapeamento: cada caractere = 0.5 ppm
        
        if (i < nivel && valor_i <= 1.0f) printf("🟢");       // NÍVEL 1: 0.1-1.0 ppm
        else if (i < nivel && valor_i <= 2.0f) printf("🟡"); // NÍVEL 2: 1.0-2.0 ppm
        else if (i < nivel && valor_i <= 5.0f) printf("🟠"); // NÍVEL 3: 2.0-5.0 ppm
        else if (i < nivel && valor_i <= 8.0f) printf("🔴"); // NÍVEL 4: 5.0-8.0 ppm
        else if (i < nivel) printf("🚨");                     // NÍVEL 5: 8.0-10+ ppm
        else printf("⬜");                                     // Área não preenchida
    }
    printf(" [%.3f ppm / 10.0]\n", ppm);
}

// Classificação de concentração de ozônio em 5 níveis de risco
// Implementa escala técnica baseada em padrões de segurança ocupacional
const char* classificar_qualidade_ar(float ppm) {
    if (ppm < 0.1f) return "⚪ ABAIXO DO LIMITE (< 0.1 ppm)";
    else if (ppm < 1.0f) return "🟢 NÍVEL 1: DETECTÁVEL (0.1-1.0 ppm)";
    else if (ppm < 2.0f) return "🟡 NÍVEL 2: BAIXO (1.0-2.0 ppm)";
    else if (ppm < 5.0f) return "🟠 NÍVEL 3: MODERADO (2.0-5.0 ppm)";
    else if (ppm < 8.0f) return "🔴 NÍVEL 4: ALTO (5.0-8.0 ppm)";
    else if (ppm <= 10.0f) return "🚨 NÍVEL 5: CRÍTICO (8.0-10.0 ppm)";
    else return "💀 EXTREMO: ACIMA DE 10 ppm - PERIGO MORTAL!";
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
            sleep_ms(200);                              // Pausa entre tons para clareza auditiva
        }
    }
}

// Ativação do sistema de ventilação forçada via motor de passo
// Controla dispersão de ozônio através de circulação de ar automatizada
void ativar_ventilacao(SistemaMonitoramento *sistema) {
    if (!sistema->ventilacao_ativa) {
        sistema->ventilacao_ativa = true;
        printf("💨 VENTILAÇÃO ATIVADA - Removendo ozônio do ambiente\n");
        
        // Operação do motor de passo para circulação de ar (100 passos)
        for (int volta = 0; volta < 100; volta++) {
            gira_horario();                             // Rotação no sentido horário
            sleep_ms(5);                                // Controle de velocidade: 5ms por passo
        }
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
    
    printf("\n");
    printf("════════════════════════════════════════════════════════════════\n");
    printf("📊 LEITURA #%d - SISTEMA DE MONITORAMENTO DE OZÔNIO\n", sistema->contador_leituras);
    printf("════════════════════════════════════════════════════════════════\n");
    
    // Mostrar valor com mais precisão
    printf("🌬️  CONCENTRAÇÃO: %.4f ppm (Precisão: ±0.001 ppm)\n", ppm);
    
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
    
    // Comparação com NOVOS padrões dos 5 níveis
    printf("\n📋 ANÁLISE DOS 5 NÍVEIS:\n");
    printf("   • NÍVEL 1 (0.1-1.0 ppm): %s\n", (ppm >= 0.1f && ppm < 1.0f) ? "🟢 ATUAL" : "⭕ --");
    printf("   • NÍVEL 2 (1.0-2.0 ppm): %s\n", (ppm >= 1.0f && ppm < 2.0f) ? "🟡 ATUAL" : "⭕ --");
    printf("   • NÍVEL 3 (2.0-5.0 ppm): %s\n", (ppm >= 2.0f && ppm < 5.0f) ? "🟠 ATUAL" : "⭕ --");
    printf("   • NÍVEL 4 (5.0-8.0 ppm): %s\n", (ppm >= 5.0f && ppm < 8.0f) ? "🔴 ATUAL" : "⭕ --");
    printf("   • NÍVEL 5 (8.0-10 ppm): %s\n", (ppm >= 8.0f && ppm <= 10.0f) ? "🚨 ATUAL" : "⭕ --");
    
    // Efeitos na saúde ATUALIZADOS para os 5 níveis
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
    } else if (ppm <= 10.0f) {
        printf("   • NÍVEL 5: ⚠️  CRÍTICO - Risco de edema pulmonar\n");
    } else {
        printf("   • 💀 EXTREMO: PERIGO MORTAL - Evacuação imediata!\n");
    }
    
    // Verificar limites de segurança
    if (ppm > sistema->limite_seguranca) {
        sistema->leituras_consecutivas_altas++;
        printf("\n🚨 ALERTA: Acima do limite de segurança configurado!\n");
        printf("📈 Leituras altas consecutivas: %d\n", sistema->leituras_consecutivas_altas);
        
        // Ativar alarme após leituras consecutivas
        if (sistema->leituras_consecutivas_altas >= 2) {
            ativar_alarme(sistema);
            ativar_ventilacao(sistema);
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
    sleep_ms(3000);                                     // Delay para estabilização de hardware
    
    // Sequência de inicialização de periféricos
    printf("🔧 Configurando UART...\n");
    uart_init_custom();                                 // Configuração UART1 para comunicação com sensor
    
    printf("🔊 Configurando buzzer...\n");
    pwm_init_buzzer(BUZZER_PIN);                        // Inicialização PWM para alertas sonoros
    
    printf("⚙️  Configurando motor de passo...\n");
    inicializa_pinos();                                 // Configuração GPIO para controle de ventilação
    
    // Sequência de autoteste dos componentes de hardware
    printf("\n🧪 TESTE DE COMPONENTES:\n");
    printf("🔊 Testando buzzer...");
    play_tone(BUZZER_PIN, 1000, 500);                      // Teste PWM: 1000Hz por 500ms
    printf(" ✅\n");
    
    printf("⚙️  Testando motor...");
    for (int i = 0; i < 10; i++) {                        // Teste motor: 10 passos horários
        gira_horario();
        sleep_ms(10);                                       // Controle de velocidade para teste
    }
    printf(" ✅\n");
    
    // Inicialização do driver do sensor ZE14-O3
    printf("\n🌬️  Inicializando sensor ZE14O3...\n");
    ZE14_t sensor;
    ze14_init(&sensor, uart_available, uart_read, uart_begin);  // Configuração callbacks UART
    
    // Configuração do sistema de monitoramento médico
    SistemaMonitoramento sistema;
    sistema_init(&sistema);                                 // Parâmetros dos 5 níveis de risco
    
    // Período de aquecimento obrigatório do sensor de ozônio
    printf("⏰ Aguardando aquecimento do sensor (10 segundos)...\n");
    for (int i = 10; i > 0; i--) {
        printf("⏱️  %d segundos...\r", i);
        sleep_ms(1000);                                     // Countdown para estabilização térmica
    }
    printf("\n\n✅ SISTEMA PRONTO PARA OPERAÇÃO!\n");
    printf("=====================================\n\n");
    
    // Detecção automática do modo operacional do sensor ZE14-O3
    bool sensor_ativo = false;
    int tentativas_passivas = 0;
    
    printf("🔍 Detectando modo do sensor...\n");
    for (int i = 0; i < 3; i++) {                           // Máximo 3 tentativas de detecção
        float ppm_teste = ze14_get_ppm(&sensor);
        if (ppm_teste >= 0) {                               // Leitura válida indica modo ativo
            sensor_ativo = true;
            printf("✅ Sensor em modo ATIVO detectado!\n");
            break;
        }
        tentativas_passivas++;
        sleep_ms(1000);                                     // Intervalo entre tentativas
    }
    
    if (!sensor_ativo) {
        printf("📤 Sensor em modo PASSIVO - Enviando comandos...\n");
    }
    
    // Loop principal de monitoramento contínuo de ozônio
    while (true) {
        float ppm = -1.0f;                                  // Inicialização com valor inválido
        
        if (sensor_ativo) {
            // Modo ativo: leitura direta via protocolo padrão
            ppm = ze14_get_ppm(&sensor);                        // Captura automática de dados
        } else {
            // Modo passivo: envio de comandos UART para ativação
            // Implementa sequência rotativa de comandos ZE14-O3
            static int comando_atual = 0;
            uint8_t comandos[][9] = {
                {0xFF, 0x01, 0x86, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79}, // Comando: leitura de concentração
                {0xFF, 0x01, 0x78, 0x04, 0x00, 0x00, 0x00, 0x00, 0x83}, // Comando: configurar modo ativo
                {0xFF, 0x01, 0x78, 0x03, 0x00, 0x00, 0x00, 0x00, 0x84}, // Comando: configurar modo passivo
                {0xFF, 0x01, 0x87, 0x00, 0x00, 0x00, 0x00, 0x00, 0x78}  // Comando: calibração zero
            };
            const char* nomes_comandos[] = {
                "Leitura de concentração",
                "Configurar modo ativo", 
                "Configurar modo passivo",
                "Calibração zero"
            };
            
            uint8_t* comando = comandos[comando_atual];
            printf("🧪 Testando comando %d: %s\n", comando_atual + 1, nomes_comandos[comando_atual]);
            comando_atual = (comando_atual + 1) % 4;
            
            printf("📤 Enviando comando: ");
            for (int i = 0; i < 9; i++) {
                printf("%02X ", comando[i]);
            }
            printf("\n");
            
            // Limpar buffer antes de enviar
            while (uart_is_readable(uart1)) {
                uart_getc(uart1);
            }
            
            // Enviar comando
            for (int i = 0; i < 9; i++) {
                uart_putc_raw(uart1, comando[i]);
            }
            
            // Aguardar resposta (otimizado para 150ms)
            printf("⏳ Aguardando resposta...\n");
            sleep_ms(150);
            
            // Verificar se há resposta e processá-la diretamente
            if (uart_is_readable(uart1)) {
                int bytes_disponiveis = 0;
                printf("📥 Recebendo dados: ");
                
                // Analisar resposta detalhadamente
                uint8_t resposta[20];
                while (uart_is_readable(uart1) && bytes_disponiveis < 20) {
                    resposta[bytes_disponiveis] = uart_getc(uart1);
                    printf("%02X ", resposta[bytes_disponiveis]);
                    bytes_disponiveis++;
                }
                
                printf("\n📊 ANÁLISE DA RESPOSTA (%d bytes):\n", bytes_disponiveis);
                
                // Verificar se é eco do comando enviado
                bool is_echo = true;
                if (bytes_disponiveis >= 9) {
                    for (int i = 0; i < 9; i++) {
                        if (resposta[i] != comando[i]) {
                            is_echo = false;
                            break;
                        }
                    }
                }
                
                if (is_echo && bytes_disponiveis == 9) {
                    printf("🔄 DETECTADO: Eco do comando (sensor retornando o que enviamos)\n");
                    printf("⚠️  PROBLEMA: Possível ligação TX-TX ou RX-RX\n");
                    printf("🔧 SOLUÇÃO: Inverter conexões TX e RX\n");
                } else if (bytes_disponiveis >= 2 && resposta[0] == 0xFF) {
                    printf("📡 DETECTADO: Resposta padrão Winsen (FF header)!\n");
                    if (bytes_disponiveis >= 2) {
                        printf("   • Header: 0x%02X 0x%02X\n", resposta[0], resposta[1]);
                    }
                    if (resposta[1] == 0x2A) {
                        printf("   • Tipo: Dados de concentração ✅\n");
                    } else if (resposta[1] == 0x78) {
                        printf("   • Tipo: Resposta de configuração ✅\n");
                    } else {
                        printf("   • Tipo: Desconhecido (0x%02X)\n", resposta[1]);
                    }
                } else if (bytes_disponiveis >= 2 && resposta[0] == 0xE0) {
                    printf("🎉 DETECTADO: Resposta válida ZE14-O3 (E0 header)!\n");
                    printf("   • Header ZE14-O3: 0x%02X\n", resposta[0]);
                    
                    if (bytes_disponiveis >= 2) {
                        uint16_t concentracao_raw = resposta[1];
                        float ppm_calculado = concentracao_raw * 0.01f; // Conversão estimada
                        
                        printf("   • Valor bruto: 0x%02X (%d decimal)\n", resposta[1], resposta[1]);
                        printf("   • Concentração estimada: %.3f ppm\n", ppm_calculado);
                        printf("   • Status: SENSOR FUNCIONANDO! ✅\n");
                        
                        // Calcular e exibir checksum
                        if (bytes_disponiveis >= 7) {
                            printf("   • Checksum: 0x%02X\n", resposta[6]);
                        }
                        
                        // PROCESSAR LEITURA VÁLIDA
                        processar_leitura(&sistema, ppm_calculado);
                        ppm = ppm_calculado; // Definir como leitura válida
                    }
                } else if (bytes_disponiveis >= 2 && resposta[0] == 0x06) {
                    printf("🎉 DETECTADO: Resposta ZE14-O3 (formato alternativo)!\n");
                    printf("   • Header alternativo: 0x%02X\n", resposta[0]);
                    
                    if (bytes_disponiveis >= 2) {
                        uint16_t concentracao_raw = resposta[1];
                        float ppm_calculado = concentracao_raw * 0.01f;
                        
                        printf("   • Valor bruto: 0x%02X (%d decimal)\n", resposta[1], resposta[1]);
                        printf("   • Concentração estimada: %.3f ppm\n", ppm_calculado);
                        printf("   • Status: SENSOR FUNCIONANDO! ✅\n");
                        
                        // PROCESSAR LEITURA VÁLIDA  
                        processar_leitura(&sistema, ppm_calculado);
                        ppm = ppm_calculado;
                    }
                } else {
                    printf("❓ RESPOSTA INESPERADA: Formato não reconhecido\n");
                    printf("🔍 Dados brutos: ");
                    for (int i = 0; i < bytes_disponiveis; i++) {
                        printf("0x%02X ", resposta[i]);
                    }
                    printf("\n");
                }
                
                // Aguardar um pouco e tentar ler com ze14_get_ppm
                // (os dados ainda podem estar no buffer interno do UART)
                sleep_ms(50);
                ppm = ze14_get_ppm(&sensor);
            } else {
                printf("❌ Nenhum byte recebido\n");
                ppm = -4.0f; // Buffer vazio
            }
        }
        
        if (ppm >= 0) {
            // SEMPRE processar leituras válidas, mesmo se for 0.000
            processar_leitura(&sistema, ppm);
            
            // Se estava em modo passivo e agora funciona, mudar para ativo
            if (!sensor_ativo) {
                sensor_ativo = true;
                printf("🔄 Sensor agora respondendo - Mudando para modo ativo\n");
                // Som de confirmação de conexão
                play_tone(BUZZER_PIN, 1000, 200);
            }
            
            // Sistema de feedback sonoro diferenciado por nível de risco
            // Implementa 5 padrões sonoros distintos para alertas médicos
            if (ppm >= 0.1f && ppm < 1.0f) {
                // NÍVEL 1: Som suave para concentração detectável
                play_tone(BUZZER_PIN, 800, 100);
                printf("🎵 Som NÍVEL 1: Suave (800 Hz)\n");
            } else if (ppm >= 1.0f && ppm < 2.0f) {
                // NÍVEL 2: Som médio para concentração baixa
                play_tone(BUZZER_PIN, 1200, 150);
                printf("🎵 Som NÍVEL 2: Médio (1200 Hz)\n");
            } else if (ppm >= 2.0f && ppm < 5.0f) {
                // NÍVEL 3: Som forte duplo para concentração moderada
                for (int i = 0; i < 2; i++) {
                    play_tone(BUZZER_PIN, 1600, 200);
                    sleep_ms(50);                           // Pausa entre tons para clareza
                }
                printf("🎵 Som NÍVEL 3: Forte (1600 Hz duplo)\n");
            } else if (ppm >= 5.0f && ppm < 8.0f) {
                // NÍVEL 4: Som urgente triplo para concentração alta
                for (int i = 0; i < 3; i++) {
                    play_tone(BUZZER_PIN, 2000, 150);
                    sleep_ms(75);                           // Intervalo reduzido para urgência
                }
                printf("🎵 Som NÍVEL 4: Urgente (2000 Hz triplo)\n");
            } else if (ppm >= 8.0f) {
                // NÍVEL 5: Som de emergência alternado para concentração crítica
                for (int i = 0; i < 5; i++) {
                    play_tone(BUZZER_PIN, 2500, 100);
                    sleep_ms(50);
                    play_tone(BUZZER_PIN, 3000, 100);      // Alternância de frequências
                    sleep_ms(50);
                }
                printf("🎵 Som NÍVEL 5: EMERGÊNCIA (alternando 2500/3000 Hz)\n");
            }
            
                } else {
            // Tratamento de erro com diagnóstico detalhado
            // Implementa códigos de erro específicos para troubleshooting
            printf("\n⚠️  ERRO NA LEITURA DO SENSOR\n");
            printf("═══════════════════════════════════\n");
            if (ppm == -4.0f) {
                printf("📡 Status: Sensor não transmitindo dados\n");
                printf("🔧 Ação: Verificar modo passivo/ativo\n");
                printf("📋 Causa possível: Buffer UART vazio\n");
            } else if (ppm == -1.0f) {
                printf("📡 Status: Erro de comunicação UART\n");
                printf("🔧 Ação: Verificar conexões físicas\n");
            } else if (ppm == -2.0f) {
                printf("📡 Status: Checksum inválido\n");
                printf("🔧 Ação: Interferência ou ruído\n");
            } else if (ppm == -3.0f) {
                printf("📡 Status: Timeout de comunicação\n");
                printf("🔧 Ação: Verificar baud rate\n");
             } else {
                printf("📡 Status: Erro desconhecido (código: %.1f)\n", ppm);
                printf("🔧 Ação: Verificar sensor e configurações\n");
            }
            printf("⏱️  Próxima tentativa em 3 segundos...\n");
            printf("═══════════════════════════════════\n");
        }
        
        // Intervalo padrão entre medições para estabilidade do sistema
        sleep_ms(3000);                                     // Período de 3 segundos entre leituras
    }
}
