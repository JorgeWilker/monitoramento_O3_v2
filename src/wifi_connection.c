#include "include/wifi_connection.h"         // Cabeçalho com a declaração da função de conexão Wi-Fi
#include "pico/cyw43_arch.h"
#include "lwip/ip_addr.h"           // Biblioteca para controle do chip Wi-Fi CYW43 no Raspberry Pi Pico W
#include <stdio.h>                     // Biblioteca padrão de entrada/saída (para usar printf)

/**
 * Função: connect_to_wifi
 * Objetivo: Inicializar o chip Wi-Fi da Pico W e conectar a uma rede usando SSID e senha fornecidos.
 */

static TaskHandle_t s_notify_task = NULL;
static struct netif *s_sta = NULL;

static void netif_status_cb(struct netif *netif) {
    // Caiu se interface "down" ou IP inválido
    if (!(netif_is_up(netif)) || ip_addr_isany(&netif->ip_addr)) {
        BaseType_t hpw = pdFALSE;
        if (s_notify_task) {
            vTaskNotifyGiveFromISR(s_notify_task, &hpw);
            portYIELD_FROM_ISR(hpw);
        }
    }
}

void wifi_events_init(struct netif *sta_netif) {
    s_sta = sta_netif;
    netif_set_status_callback(s_sta, netif_status_cb);
    // Se quiser também link up/down: netif_set_link_callback(s_sta, ...);
}

void wifi_events_set_notify_task(TaskHandle_t task) {
    s_notify_task = task;
}
 
int connect_to_wifi(const char *ssid, const char *password) {
    // Inicializa o driver Wi-Fi (CYW43). Retorna 0 se for bem-sucedido.
    if (cyw43_arch_init()) {
        printf("Erro ao iniciar Wi-Fi\n");
        return 0;
    }
    // Habilita o modo estação (STA) para se conectar a um ponto de acesso.
    cyw43_arch_enable_sta_mode();
    
    // Tenta conectar à rede Wi-Fi com um tempo limite de 30 segundos (30000 ms).
    // Utiliza autenticação WPA2 com criptografia AES.
    if (cyw43_arch_wifi_connect_timeout_ms(ssid, password, CYW43_AUTH_WPA2_AES_PSK, 30000)) {
        printf("Erro ao conectar\n");  // Se falhar, imprime mensagem de erro.
        return 0;
    } else {        
        printf("Conectado ao Wi-Fi\n");  // Se conectar com sucesso, exibe confirmação.
    }
    
    struct netif *sta = netif_list; // Pico W costuma expor a STA como primeira netif
    wifi_events_init(sta);

    return 1;
}


