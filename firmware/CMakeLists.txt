# == DO NOT EDIT THE FOLLOWING LINES for the Raspberry Pi Pico VS Code Extension to work ==
if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()
set(sdkVersion 2.2.0)
set(toolchainVersion 14_2_Rel1)
set(picotoolVersion 2.2.0)
set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
if (EXISTS ${picoVscode})
    include(${picoVscode})
endif()
# ====================================================================================
cmake_minimum_required(VERSION 3.12)
set(PICO_BOARD pico_w CACHE STRING "Board type")

# Change your executable name to something creative!
set(NAME picow-mqtt-c) # <-- Name your project/executable here!

# Pull in Pico SDK (must be before project)
include(pico_sdk_import.cmake)

project(picow-mqtt-c C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(PICO_BOARD pico_w) # Set the board used

# Set config files paths to be used
set(COREMQTT_PORT_PATH ${CMAKE_CURRENT_LIST_DIR}/configs/CoreMQTT) # coreMQTT config files
set(COREMQTT_AGENT_PORT_PATH ${CMAKE_CURRENT_LIST_DIR}/configs/CoreMQTT-Agent) # coreMQTT config files
include(lwip_import.cmake) # lwip config files
SET(FREERTOS_CONFIG_FILE_DIRECTORY "${CMAKE_CURRENT_LIST_DIR}/configs/FreeRTOS-Kernel" CACHE STRING "Local Config")
include_directories("${FREERTOS_CONFIG_FILE_DIRECTORY}") # FreeRTOS config files
set(FREERTOS_KERNEL_PATH ${CMAKE_CURRENT_LIST_DIR}/external/FreeRTOS-Kernel CACHE PATH "Path to FreeRTOS Kernel")
set(CORE_MQTT_PATH ${CMAKE_CURRENT_LIST_DIR}/external/coreMQTT CACHE PATH "Path to coreMQTT")
set(CORE_MQTT_AGENT_PATH ${CMAKE_CURRENT_LIST_DIR}/external/coreMQTT-Agent CACHE PATH "Path to coreMQTT-Agent")



# Initialize the Pico SDK
pico_sdk_init() 

# Initialize all other external libs & dependencies
include(FreeRTOS_Kernel_import.cmake) # Configure FreeRTOS Kernel
include(FreeRTOS_core_MQTT.cmake) # Configure FreeRTOS coreMQTT
include(FreeRTOS_core_MQTT_Agent.cmake) # Configure FreeRTOS coreMQTT Agent

add_subdirectory(drivers) # Drivers dir

add_subdirectory(src) # Source code dir




pico_set_program_name(${NAME}  "projeto_final_segunda_fase")
pico_set_program_version(${NAME}  "0.1")

# Configura a saída via USB e UART
pico_enable_stdio_uart(${NAME}  1)
pico_enable_stdio_usb(${NAME}  1)

# Add the standard include files to the build
target_include_directories(${NAME}  PRIVATE
        ${CMAKE_CURRENT_LIST_DIR}
        ${CMAKE_CURRENT_LIST_DIR}/include
)



# Instruções de compilação para desenvolvedores
# Comandos para build em diferentes configurações de sistema médico
#
# Compilação padrão (aplicações clínicas locais):
#   cmake -G Ninja ..
#   ninja
#
# Compilação IoT (transmissão de dados médicos):
#   cmake -G Ninja -DENABLE_WIRELESS=ON -DPICO_BOARD=pico_w ..
#   ninja
