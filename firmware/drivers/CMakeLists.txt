add_library(drivers STATIC
        buzzer.c                    # Driver PWM para alertas sonoros
        ZE14O3.c                    # Driver sensor ozônio Winsen ZE14-O3
        motor_de_passo.c            # Driver motor para ventilação automática
        uart.c
        servo.c                      # Driver comunicação UART customizado
        ssd1306_i2c.c
        )

option(ENABLE_WIRELESS "Habilitar componentes wireless para transmissão de dados" OFF)

# Vinculação de bibliotecas do SDK para aplicações médicas
if(ENABLE_WIRELESS AND (${PICO_BOARD} STREQUAL "pico_w"))
    # Configuração com conectividade wireless para transmissão de dados médicos
    target_link_libraries(drivers 
        pico_stdlib                         # Biblioteca padrão do Pico SDK
        hardware_pwm                        # Controle PWM para buzzer de alertas
        hardware_clocks                     # Gerenciamento de clocks do sistema
        hardware_uart                       # Comunicação UART com sensor ZE14-O3
    )
    message(STATUS "Compilando versão IoT com conectividade para Pico W")
else()
    # Configuração padrão para aplicações médicas locais
    target_link_libraries(drivers 
        pico_stdlib                         # Biblioteca padrão do Pico SDK
        hardware_pwm                        # Controle PWM para sistema de alertas
        hardware_clocks                     # Sincronização temporal precisa
        hardware_uart                       # Interface serial com sensor médico
        hardware_i2c
    )
    message(STATUS "Compilando versão standalone para aplicações clínicas")
endif()

target_include_directories(drivers PUBLIC 
            ${CMAKE_CURRENT_LIST_DIR}
            ${PROJECT_SOURCE_DIR}/include
)