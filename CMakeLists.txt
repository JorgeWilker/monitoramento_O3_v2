# CMake para Sistema de Monitoramento de Ozônio em Clínicas de Ozonioterapia
# Projeto de sistema IoT de baixo custo para monitoramento médico de ozônio
# Configurado para Raspberry Pi Pico com sensor ZE14-O3, buzzer PWM e motor de passo
# Autores: JORGE WILKER MAMEDE DE ANDRADE, MAURICIO GONÇALES,
#          ROGER DE LIMA ARAUJO DE MELO, GUILHERME ALVES DOS SANTOS
# Versão: 1.0 - 2025

cmake_minimum_required(VERSION 3.13)

# Configuração de padrões de linguagem para desenvolvimento embedded
set(CMAKE_C_STANDARD 11)                        # Padrão C11 para compatibilidade médica
set(CMAKE_CXX_STANDARD 17)                      # C++17 para recursos modernos
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)           # Exportação para ferramentas de análise

# Configuração do SDK da Raspberry Pi Pico para aplicações médicas
# Caminho configurável para diferentes ambientes de desenvolvimento
if(DEFINED ENV{PICO_SDK_PATH})
    set(PICO_SDK_PATH $ENV{PICO_SDK_PATH})       # Uso de variável de ambiente se disponível
else()
    set(PICO_SDK_PATH "C:/Users/jorge_wilker_tech/.pico-sdk/sdk/2.1.1" CACHE PATH "Path to the Raspberry Pi Pico SDK")
endif()

# == DO NOT EDIT THE FOLLOWING LINES for the Raspberry Pi Pico VS Code Extension to work ==
if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()
set(sdkVersion 2.1.1)
set(toolchainVersion 14_2_Rel1)
set(picotoolVersion 2.1.1)
set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
if (EXISTS ${picoVscode})
    include(${picoVscode})
endif()
# ====================================================================================

# Configuração da placa alvo para sistema médico de ozônio
# Otimizada para estabilidade em aplicações críticas de saúde
set(PICO_BOARD pico)                            # Raspberry Pi Pico padrão para máxima compatibilidade
#set(PICO_BOARD pico_w)                         # Pico W disponível para expansões futuras com IoT

# Opções de compilação para aplicações médicas
option(ENABLE_WIRELESS "Habilitar componentes wireless para transmissão de dados" OFF)

# Importação do SDK da Raspberry Pi Pico (obrigatório antes da definição do projeto)
include(pico_sdk_import.cmake)

# Definição do projeto de monitoramento médico de ozônio
project(projeto_final_segunda_fase C CXX ASM)

# Inicialização do SDK para desenvolvimento de sistemas embarcados médicos
pico_sdk_init()

# Executável principal do sistema de monitoramento de ozonioterapia
# Integra todos os drivers e módulos necessários para operação clínica
add_executable(projeto_final_segunda_fase 
            src/sistema_medica_O3.c             # Sistema principal de monitoramento
            drivers/buzzer.c                    # Driver PWM para alertas sonoros
            drivers/ZE14O3.c                    # Driver sensor ozônio Winsen ZE14-O3
            drivers/motor_de_passo.c            # Driver motor para ventilação automática
            drivers/uart.c                      # Driver comunicação UART customizado
            )

pico_set_program_name(projeto_final_segunda_fase "projeto_final_segunda_fase")
pico_set_program_version(projeto_final_segunda_fase "0.1")

# Configura a saída via USB e UART
pico_enable_stdio_uart(projeto_final_segunda_fase 1)
pico_enable_stdio_usb(projeto_final_segunda_fase 1)

# Add the standard include files to the build
target_include_directories(projeto_final_segunda_fase PRIVATE
        ${CMAKE_CURRENT_LIST_DIR}
        ${CMAKE_CURRENT_LIST_DIR}/include
)

# Configuração para estabilidade de compilação em sistemas médicos
# Desabilita dependências externas para garantir builds reproduzíveis
set(PICOTOOL_FETCH_FROM_GIT OFF CACHE BOOL "Disable picotool auto-fetch")
set(PICO_NO_PICOTOOL ON CACHE BOOL "Disable picotool dependency")

# Vinculação de bibliotecas do SDK para aplicações médicas
if(ENABLE_WIRELESS AND (${PICO_BOARD} STREQUAL "pico_w"))
    # Configuração com conectividade wireless para transmissão de dados médicos
    target_link_libraries(projeto_final_segunda_fase
        pico_stdlib                         # Biblioteca padrão do Pico SDK
        hardware_pwm                        # Controle PWM para buzzer de alertas
        hardware_clocks                     # Gerenciamento de clocks do sistema
        hardware_uart                       # Comunicação UART com sensor ZE14-O3
        pico_cyw43_arch_none               # Suporte wireless básico (Pico W)
    )
    message(STATUS "Compilando versão IoT com conectividade para Pico W")
else()
    # Configuração padrão para aplicações médicas locais
    target_link_libraries(projeto_final_segunda_fase
        pico_stdlib                         # Biblioteca padrão do Pico SDK
        hardware_pwm                        # Controle PWM para sistema de alertas
        hardware_clocks                     # Sincronização temporal precisa
        hardware_uart                       # Interface serial com sensor médico
    )
    message(STATUS "Compilando versão standalone para aplicações clínicas")
endif()

# Geração de firmware para clínicas de ozonioterapia
# Produz arquivos .uf2 otimizados para deploy em ambiente médico
pico_add_extra_outputs(projeto_final_segunda_fase)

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
