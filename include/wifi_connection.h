#ifndef WIFI_CONN_H
#define WIFI_CONN_H
#include "FreeRTOS.h"
#include "task.h"
#include "lwip/netif.h" 

int connect_to_wifi(const char *ssid, const char *password);
void wifi_events_init(struct netif *sta_netif);
void wifi_events_set_notify_task(TaskHandle_t task);
#endif