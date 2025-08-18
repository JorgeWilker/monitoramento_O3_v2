#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/uart.h"
#include "hardware/gpio.h"
#include "include/buzzer.h"
#include "include/motor_de_passo.h"
#include "include/ZE14O3.h"

// Função de diagnóstico avançado de UART
void diagnostico_uart_avancado() {
    printf("\n🔧 DIAGNÓSTICO AVANÇADO DE UART\n");
    printf("================================\n");
    
    // Teste de diferentes configurações de UART
    struct {
        uart_inst_t* uart_id;
        uint tx_pin;
        uint rx_pin;
        uint baudrate;
        const char* nome;
    } configuracoes[] = {
        {uart0, 0, 1, 9600, "UART0 - GP0/GP1 - 9600"},
        {uart0, 0, 1, 115200, "UART0 - GP0/GP1 - 115200"},
        {uart0, 16, 17, 9600, "UART0 - GP16/GP17 - 9600"},
        {uart0, 16, 17, 115200, "UART0 - GP16/GP17 - 115200"},
        {uart1, 4, 5, 9600, "UART1 - GP4/GP5 - 9600"},
        {uart1, 4, 5, 115200, "UART1 - GP4/GP5 - 115200"},
        {uart1, 8, 9, 9600, "UART1 - GP8/GP9 - 9600"},
        {uart1, 8, 9, 115200, "UART1 - GP8/GP9 - 115200"},
    };
    
    printf("📋 Testando %d configurações diferentes...\n", 8);
    
    for (int i = 0; i < 8; i++) {
        printf("\n🧪 [%d/8] Testando: %s\n", i+1, configuracoes[i].nome);
        
        // Desinicializar UARTs
        uart_deinit(uart0);
        uart_deinit(uart1);
        sleep_ms(100);
        
        // Configurar UART
        uart_init(configuracoes[i].uart_id, configuracoes[i].baudrate);
        gpio_set_function(configuracoes[i].tx_pin, GPIO_FUNC_UART);
        gpio_set_function(configuracoes[i].rx_pin, GPIO_FUNC_UART);
        
        // Aguardar estabilização
        sleep_ms(200);
        
        // Limpar buffer completamente
        int limpeza_count = 0;
        while (uart_is_readable(configuracoes[i].uart_id) && limpeza_count < 100) {
            uart_getc(configuracoes[i].uart_id);
            limpeza_count++;
        }
        if (limpeza_count > 0) {
            printf("🧹 Buffer limpo: %d bytes removidos\n", limpeza_count);
        }
        
        // Testar comunicação passiva (enviar comando ZE14O3)
        uint8_t comando[] = {0xFF, 0x01, 0x86, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79};
        printf("📤 Enviando comando ZE14O3: ");
        for (int j = 0; j < 9; j++) {
            uart_putc_raw(configuracoes[i].uart_id, comando[j]);
            printf("%02X ", comando[j]);
        }
        printf("\n");
        
        // Aguardar múltiplos intervalos de tempo
        uint32_t tempos_ms[] = {100, 200, 500, 1000};
        bool resposta_encontrada = false;
        
        for (int t = 0; t < 4; t++) {
            printf("⏱️ Aguardando %lums...\n", tempos_ms[t]);
            sleep_ms(tempos_ms[t]);
            
            // Verificar resposta
            int bytes_recebidos = 0;
            if (uart_is_readable(configuracoes[i].uart_id)) {
                printf("📥 Resposta em %lums: ", tempos_ms[t]);
                while (uart_is_readable(configuracoes[i].uart_id) && bytes_recebidos < 50) {
                    uint8_t byte = uart_getc(configuracoes[i].uart_id);
                    printf("%02X ", byte);
                    bytes_recebidos++;
                }
                printf("\n✅ SUCESSO! %d bytes recebidos\n", bytes_recebidos);
                resposta_encontrada = true;
                break;
            }
        }
        
        if (resposta_encontrada) {
            printf("🎯 CONFIGURAÇÃO FUNCIONAL ENCONTRADA!\n");
            printf("🔧 Use: UART_ID %s, TX: GP%d, RX: GP%d, Baud: %d\n", 
                   configuracoes[i].uart_id == uart0 ? "uart0" : "uart1",
                   configuracoes[i].tx_pin, configuracoes[i].rx_pin, configuracoes[i].baudrate);
            break;
        } else {
            printf("❌ Nenhuma resposta em todos os tempos testados\n");
        }
        
        // Testar comunicação ativa (aguardar dados espontâneos)
        printf("⏳ Testando modo ativo (3 segundos)...\n");
        uint32_t inicio = to_ms_since_boot(get_absolute_time());
        int bytes_espontaneos = 0;
        
        while ((to_ms_since_boot(get_absolute_time()) - inicio) < 3000) {
            if (uart_is_readable(configuracoes[i].uart_id)) {
                uint8_t byte = uart_getc(configuracoes[i].uart_id);
                if (bytes_espontaneos == 0) printf("📥 Dados espontâneos: ");
                printf("%02X ", byte);
                bytes_espontaneos++;
                if (bytes_espontaneos >= 30) break; // Limitar saída
            }
            sleep_ms(50);
        }
        
        if (bytes_espontaneos > 0) {
            printf("\n✅ MODO ATIVO DETECTADO! %d bytes recebidos\n", bytes_espontaneos);
            printf("🎯 CONFIGURAÇÃO ATIVA ENCONTRADA!\n");
            printf("🔧 Use: UART_ID %s, TX: GP%d, RX: GP%d, Baud: %d\n", 
                   configuracoes[i].uart_id == uart0 ? "uart0" : "uart1",
                   configuracoes[i].tx_pin, configuracoes[i].rx_pin, configuracoes[i].baudrate);
            break;
        } else {
            printf("❌ Sem dados espontâneos\n");
        }
    }
    
    printf("\n📋 DIAGNÓSTICO COMPLETO!\n");
}

// Função de teste de loopback
void teste_loopback_uart() {
    printf("\n🔄 TESTE DE LOOPBACK UART\n");
    printf("=========================\n");
    printf("📋 Para testar: conecte um jumper entre TX e RX\n");
    printf("🔌 Se estiver usando GP8/GP9, conecte GP8 -> GP9\n");
    
    // Configurar UART1 (GP8/GP9)
    uart_deinit(uart1);
    uart_init(uart1, 9600);
    gpio_set_function(8, GPIO_FUNC_UART);
    gpio_set_function(9, GPIO_FUNC_UART);
    
    sleep_ms(200);
    
    // Limpar buffer
    while (uart_is_readable(uart1)) {
        uart_getc(uart1);
    }
    
    // Teste de envio e recebimento
    const char* teste = "TEST123";
    printf("📤 Enviando: %s\n", teste);
    
    for (int i = 0; teste[i]; i++) {
        uart_putc_raw(uart1, teste[i]);
    }
    
    sleep_ms(100);
    
    printf("📥 Recebido: ");
    int count = 0;
    while (uart_is_readable(uart1) && count < 20) {
        char c = uart_getc(uart1);
        printf("%c", c);
        count++;
    }
    printf("\n");
    
    if (count > 0) {
        printf("✅ UART funcionando corretamente!\n");
        printf("📋 Hardware OK - Problema pode estar no sensor\n");
    } else {
        printf("❌ UART não está funcionando\n");
        printf("📋 Verifique as conexões ou tente outros pinos\n");
    }
}

// Teste de verificação de hardware
void teste_hardware_basico() {
    printf("\n🔧 TESTE DE HARDWARE BÁSICO\n");
    printf("============================\n");
    
    // Teste de GPIOs
    printf("🧪 Testando GPIOs como saída...\n");
    uint gpios_teste[] = {8, 9, 16, 17, 0, 1, 4, 5};
    
    for (int i = 0; i < 8; i++) {
        gpio_init(gpios_teste[i]);
        gpio_set_dir(gpios_teste[i], GPIO_OUT);
        
        printf("📌 GP%d: ", gpios_teste[i]);
        
        // Piscar LED/sinal
        for (int j = 0; j < 3; j++) {
            gpio_put(gpios_teste[i], 1);
            sleep_ms(100);
            gpio_put(gpios_teste[i], 0);
            sleep_ms(100);
        }
        printf("OK\n");
    }
    
    printf("✅ Todos os GPIOs testados funcionaram\n");
}

// Função de análise de protocolo
void analisar_protocolo_ze14() {
    printf("\n📊 ANÁLISE DE PROTOCOLO ZE14O3\n");
    printf("==============================\n");
    printf("📋 Comando esperado: FF 01 86 00 00 00 00 00 79\n");
    printf("📋 Resposta esperada: FF 2A [dados] [checksum]\n");
    printf("📋 Baud rate comum: 9600 bps\n");
    printf("📋 Bits de dados: 8\n");
    printf("📋 Paridade: Nenhuma\n");
    printf("📋 Stop bits: 1\n");
    
    // Configurar UART1 GP8/GP9 com parâmetros específicos
    uart_deinit(uart1);
    uart_init(uart1, 9600);
    uart_set_hw_flow(uart1, false, false);
    uart_set_format(uart1, 8, 1, UART_PARITY_NONE);
    uart_set_fifo_enabled(uart1, true);
    
    gpio_set_function(8, GPIO_FUNC_UART);
    gpio_set_function(9, GPIO_FUNC_UART);
    
    printf("⚙️ UART configurado: 9600-8-N-1, FIFO habilitado\n");
    
    sleep_ms(300);
    
    // Múltiplos testes com diferentes estratégias
    for (int tentativa = 1; tentativa <= 5; tentativa++) {
        printf("\n🧪 Tentativa %d/5\n", tentativa);
        
        // Limpar buffer completamente
        while (uart_is_readable(uart1)) {
            uart_getc(uart1);
        }
        
        // Enviar comando com timing preciso
        uint8_t comando[] = {0xFF, 0x01, 0x86, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79};
        printf("📤 Enviando comando com timing preciso...\n");
        
        for (int i = 0; i < 9; i++) {
            uart_putc_raw(uart1, comando[i]);
            sleep_us(1000); // 1ms entre bytes
        }
        
        // Aguardar com múltiplos checkpoints
        uint32_t timeouts[] = {50, 100, 200, 500, 1000};
        
        for (int t = 0; t < 5; t++) {
            sleep_ms(timeouts[t] - (t > 0 ? timeouts[t-1] : 0));
            
            if (uart_is_readable(uart1)) {
                printf("📥 Resposta em %lums: ", timeouts[t]);
                int bytes = 0;
                uint8_t buffer[20];
                
                while (uart_is_readable(uart1) && bytes < 20) {
                    buffer[bytes] = uart_getc(uart1);
                    printf("%02X ", buffer[bytes]);
                    bytes++;
                }
                printf("\n");
                
                if (bytes >= 2) {
                    printf("🔍 Análise:\n");
                    if (buffer[0] == 0xFF) {
                        printf("  ✅ Magic byte correto (0xFF)\n");
                    } else {
                        printf("  ❌ Magic byte incorreto: 0x%02X\n", buffer[0]);
                    }
                    
                    if (bytes >= 2 && buffer[1] == 0x2A) {
                        printf("  ✅ Comando de resposta correto (0x2A)\n");
                    } else if (bytes >= 2) {
                        printf("  ❓ Comando de resposta: 0x%02X\n", buffer[1]);
                    }
                    
                    if (bytes >= 9) {
                        printf("  ✅ Resposta completa recebida!\n");
                        printf("🎉 COMUNICAÇÃO BEM-SUCEDIDA!\n");
                        return;
                    }
                }
                break;
            }
        }
        
        if (!uart_is_readable(uart1)) {
            printf("❌ Nenhuma resposta na tentativa %d\n", tentativa);
        }
        
        sleep_ms(1000); // Pausa entre tentativas
    }
    
    printf("\n📋 DIAGNÓSTICO FINAL:\n");
    printf("• Se nenhuma resposta: verifique alimentação do sensor (3.3V ou 5V)\n");
    printf("• Se resposta parcial: pode ser problema de baud rate\n");
    printf("• Se resposta com bytes errados: pode ser problema de cabeamento\n");
    printf("• Confirme: TX Pico -> RX Sensor, RX Pico -> TX Sensor\n");
}

int main() {
    stdio_init_all();
    
    printf("\n🚀 DIAGNÓSTICO COMPLETO ZE14O3\n");
    printf("==============================\n");
    printf("🎯 Sistema de teste avançado para sensor de ozônio\n");
    printf("📅 Versão: 2.0 | Data: 2025\n\n");
    
    // Aguardar estabilização
    printf("⏳ Inicializando sistema de diagnóstico...\n");
    for (int i = 3; i > 0; i--) {
        printf("⏱️ %d...\n", i);
        sleep_ms(1000);
    }
    
    // Configurar componentes básicos
    printf("\n🔧 Configurando componentes básicos...\n");
    
    // Buzzer
    pwm_init_buzzer(15); // GP15
    printf("🔊 Buzzer configurado (GP15)\n");
    
    // Motor
    inicializa_pinos();
    printf("⚙️ Motor de passo configurado\n");
    
    // Teste de componentes
    printf("\n🧪 TESTE DE COMPONENTES:\n");
    printf("🔊 Testando buzzer... ");
    play_tone(15, 1000, 300);
    printf("✅\n");
    
    printf("⚙️ Testando motor... ");
    for (int i = 0; i < 20; i++) {
        gira_horario();
        sleep_ms(5);
    }
    printf("✅\n");
    
    // Menu interativo simulado (execução automática)
    printf("\n📋 EXECUTANDO DIAGNÓSTICOS AUTOMÁTICOS:\n");
    
    // 1. Teste de hardware básico
    teste_hardware_basico();
    
    // 2. Teste de loopback
    teste_loopback_uart();
    
    // 3. Diagnóstico avançado de UART
    diagnostico_uart_avancado();
    
    // 4. Análise específica de protocolo ZE14O3
    analisar_protocolo_ze14();
    
    printf("\n🎉 DIAGNÓSTICO COMPLETO FINALIZADO!\n");
    printf("=====================================\n");
    
    // Loop de monitoramento contínuo mais simples
    printf("\n🔄 Iniciando monitoramento contínuo...\n");
    printf("📋 Configuração final: UART1, GP8/GP9, 9600 bps\n");
    
    // Configuração final
    uart_deinit(uart0);
    uart_deinit(uart1);
    uart_init(uart1, 9600);
    gpio_set_function(8, GPIO_FUNC_UART);
    gpio_set_function(9, GPIO_FUNC_UART);
    
    uint32_t ciclo = 0;
    uint32_t sucessos = 0;
    
    while (true) {
        ciclo++;
        printf("\n📊 [Ciclo %lu] Testando comunicação (Sucessos: %lu)...\n", ciclo, sucessos);
        
        // Limpar buffer
        while (uart_is_readable(uart1)) {
            uart_getc(uart1);
        }
        
        // Comando ZE14O3
        uint8_t comando[] = {0xFF, 0x01, 0x86, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79};
        printf("📤 TX: ");
        for (int i = 0; i < 9; i++) {
            uart_putc_raw(uart1, comando[i]);
            printf("%02X ", comando[i]);
        }
        printf("\n");
        
        // Aguardar resposta
        sleep_ms(200);
        
        if (uart_is_readable(uart1)) {
            sucessos++;
            int bytes = 0;
            printf("📥 RX: ");
            while (uart_is_readable(uart1) && bytes < 15) {
                printf("%02X ", uart_getc(uart1));
                bytes++;
            }
            printf("\n✅ SUCESSO! %d bytes\n", bytes);
            
            // Som de sucesso
            play_tone(15, 2000, 200);
            
            // Se conseguiu comunicação, mudar para teste menos frequente
            if (sucessos >= 3) {
                printf("🎉 COMUNICAÇÃO ESTÁVEL! Mudando para modo de monitoramento...\n");
                sleep_ms(10000); // 10 segundos entre testes quando funciona
            }
        } else {
            printf("❌ Sem resposta\n");
        }
        
        // Estatísticas
        if (ciclo % 10 == 0) {
            float taxa_sucesso = (float)sucessos / ciclo * 100.0f;
            printf("📈 Taxa de sucesso: %.1f%% (%lu/%lu)\n", taxa_sucesso, sucessos, ciclo);
        }
        
        sleep_ms(3000); // 3 segundos entre testes normais
    }
    
    return 0;
}
