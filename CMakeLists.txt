# Generated Cmake Pico project file

cmake_minimum_required(VERSION 3.16)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Initialise pico_sdk from installed location
# (note this can come from environment, CMake cache etc)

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
set(PICO_BOARD pico_w CACHE STRING "Board type")

# Pull in Raspberry Pi Pico SDK (must be before project)
include(pico_sdk_import.cmake)

project(monitoramento_O3 C CXX ASM)
include(FetchContent)

# Initialise the Raspberry Pi Pico SDK
pico_sdk_init()

# Add executable. Default name is the project name, version 0.1

add_executable(monitoramento_O3 monitoramento_O3.c src/mqtt_communication.c src/tasks_manager.c src/wifi_connection.c)

pico_set_program_name(monitoramento_O3 "monitoramento_O3")
pico_set_program_version(monitoramento_O3 "0.1")


# Adicionando FreeRTOS
FetchContent_Declare( freertos_kernel
  GIT_REPOSITORY https://github.com/FreeRTOS/FreeRTOS-Kernel.git
  GIT_TAG        main #Note: Best practice to use specific git-hash or tagged version
)

add_library(freertos_config INTERFACE)

target_include_directories(freertos_config SYSTEM
INTERFACE
    include
)

target_compile_definitions(freertos_config
  INTERFACE
    projCOVERAGE_TEST=0
)

set(FREERTOS_HEAP "4" CACHE STRING "" FORCE)
# Port nativo do RP2040 (presente em portable/ThirdParty/GCC/RP2040)
# Se sua cópia do kernel não tiver o port RP2040, use o port genérico de Cortex-M0:
set(FREERTOS_PORT "GCC_ARM_CM0" CACHE STRING "" FORCE)


FetchContent_MakeAvailable(freertos_kernel)

# Modify the below lines to enable/disable output over UART/USB
pico_enable_stdio_uart(monitoramento_O3 0)
pico_enable_stdio_usb(monitoramento_O3 1)

# Add the standard library to the build
target_link_libraries(monitoramento_O3
        pico_stdlib
        freertos_kernel
        pico_lwip_mqtt
        # A pilha Lightweight IP (LwIP), que fornece funcionalidades TCP/IP (HTTP, MQTT, UDP, DHCP, etc.).
        pico_lwip
        )

# Add the standard include files to the build
target_include_directories(monitoramento_O3 PRIVATE
        ${CMAKE_CURRENT_LIST_DIR}
        ${CMAKE_CURRENT_LIST_DIR}/include
)

# Add any user requested libraries
target_link_libraries(monitoramento_O3 
        pico_cyw43_arch_lwip_threadsafe_background
        )

pico_add_extra_outputs(monitoramento_O3)

