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


add_subdirectory(src) # Source code dir
