# Sistema de Monitoramento de Ozônio - Raspberry Pi Pico
# Baseado no modelo servo que funcionava

cmake_minimum_required(VERSION 3.13)

# Configuração básica
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Configuração do SDK
if(DEFINED ENV{PICO_SDK_PATH})
    set(PICO_SDK_PATH $ENV{PICO_SDK_PATH})
else()
    set(PICO_SDK_PATH "C:/Users/jorge_wilker_tech/.pico-sdk/sdk/2.1.1" CACHE PATH "Path to the Raspberry Pi Pico SDK")
endif()

# Importar SDK do Pico
include(pico_sdk_import.cmake)

# Definir nome e versão do projeto
project(projeto_final_segunda_fase VERSION 1.0.0)

# Placa alvo (pico)
set(PICO_BOARD pico)

# Inicializar SDK do Pico
pico_sdk_init()

# Incluir diretórios de cabeçalhos
include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}/Projeto-Final-Embarcatech/include
    ${CMAKE_CURRENT_SOURCE_DIR}/Projeto-Final-Embarcatech/drivers
    ${CMAKE_CURRENT_SOURCE_DIR}/Projeto-Final-Embarcatech/src
)

# Criar executável principal
add_executable(projeto_final_segunda_fase
    Projeto-Final-Embarcatech/src/sistema_medica_O3.c
    Projeto-Final-Embarcatech/drivers/servo.c
    Projeto-Final-Embarcatech/drivers/buzzer.c
    Projeto-Final-Embarcatech/drivers/ZE14O3.c
    Projeto-Final-Embarcatech/drivers/uart.c
    Projeto-Final-Embarcatech/include/ssd1306_i2c.c
)

# Configurar stdio: habilita USB e UART
pico_enable_stdio_usb(projeto_final_segunda_fase 1)
pico_enable_stdio_uart(projeto_final_segunda_fase 1)

# Vincular executável com bibliotecas necessárias
target_link_libraries(projeto_final_segunda_fase
    pico_stdlib
    hardware_pwm
    hardware_clocks
    hardware_gpio
    hardware_uart
    hardware_i2c
    pico_time
)

# Desabilitar dependência do picotool
set(PICOTOOL_FETCH_FROM_GIT OFF CACHE BOOL "Disable picotool auto-fetch")
set(PICO_NO_PICOTOOL ON CACHE BOOL "Disable picotool dependency")

# Saídas adicionais (hex, bin, map, dis, UF2)
pico_add_extra_outputs(projeto_final_segunda_fase)
