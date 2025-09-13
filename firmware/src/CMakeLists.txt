set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
add_executable(${NAME} 
        wifi/WiFiHelper.c
        tcpTransport/TCPTransport.c
        mqtt/MyMQTTAgent.c
        mqtt/MQTTTopicHelper.cpp
        main.c
        sistema_medica_O3.c
        
        )

# pull in common dependencies
target_link_libraries(${NAME}
        pico_stdlib                        # for core pico functionality
        pico_cyw43_arch_lwip_sys_freertos  # Wifi with FreeRTOS
        FreeRTOS-Kernel-Heap4              # FreeRTOS kernel and dynamic heap
        FREERTOS_PORT                      # FreeRTOS config files
        LWIP_PORT                          # LWIP config files
	coreMQTT                           # coreMQTT for FreeRTOS
	coreMQTTAgent                      # coreMQTT Agent for FreeRTOS
        drivers
        )

# Setting up credentials. If it fails, check if you followed instructions in "example_device.cmake"
include(../creds/device.cmake)

# Compile definitions needed by the project
target_compile_definitions(${NAME} PRIVATE
    WIFI_SSID=\"${WIFI_SSID_SET}\"
    WIFI_PASSWORD=\"${WIFI_PASSWORD_SET}\"
    MQTT_CLIENT=\"${MQTT_CLIENT_SET}\"
    MQTT_USER=\"${MQTT_USER_SET}\"
    MQTT_PASSWD=\"${MQTT_PASSWD_SET}\"
    MQTT_HOST=\"${MQTT_HOST_SET}\"
    MQTT_PORT=${MQTT_PORT_SET}
    configNUM_CORES=1
)

        
# Enable print functionality on usb & disable on uart
pico_enable_stdio_usb(${NAME} 1) 
pico_enable_stdio_uart(${NAME} 0)

# create map/bin/hex file etc.
pico_add_extra_outputs(${NAME})

target_include_directories(${NAME} PRIVATE 
        ${CMAKE_CURRENT_LIST_DIR}
        ${CMAKE_CURRENT_LIST_DIR}/wifi
        ${CMAKE_CURRENT_LIST_DIR}/mqtt
        ${CMAKE_CURRENT_LIST_DIR}/wrapper
        ${CMAKE_CURRENT_LIST_DIR}/tcpTransport
)

