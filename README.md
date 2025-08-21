Projetos de Sistemas Embarcados - EmbarcaTech 2025
# 🏥 Sistema de Monitoramento de Ozônio v1.0

Autor: Jorge Wilker Mamede de Andrade, Mauricio Gonçales, Roger de Lima Araujo de Melo, Guilherme Alves dos Santos  
Curso: Residência Tecnológica em Sistemas Embarcados  
Instituição: EmbarcaTech - HBr  
Campinas, Agosto de 2025

## 🎯 Objetivo

Este projeto implementa um sistema automatizado de monitoramento de concentração de ozônio para aplicações médicas em clínicas de ozonioterapia. O sistema utiliza sensor ZE14-O3 da Winsen para medição precisa em 6 níveis diferenciados (0.1 a 100 ppm), com alertas sonoros hospitalar-específicos e ventilação automática de emergência, garantindo segurança operacional em ambientes clínicos críticos.

## 🔧 Componentes Usados

### Hardware Principal
- **Raspberry Pi Pico** - Microcontrolador principal com ARM Cortex-M0+
- **Sensor ZE14-O3 (Winsen)** - Sensor eletroquímico de ozônio (0-100 ppm)
- **Buzzer MLT-8530** - Buzzer piezoelétrico para alertas médicos
- **Motor 28BYJ-48** - Motor de passo para sistema de ventilação
- **LEDs** - Indicadores visuais de status

### Software
- **Pico SDK 2.1.1** - Framework de desenvolvimento
- **CMake + Ninja** - Sistema de compilação
- **Protocolo UART** - Comunicação com sensor a 9600 bps

## ⚡ Pinagem dos Dispositivos

| Pino | Função | Dispositivo | Descrição |
|------|--------|-------------|-----------|
| GPIO 8 | TX | Sensor ZE14-O3 | Transmissão UART1 |
| GPIO 9 | RX | Sensor ZE14-O3 | Recepção UART1 |
| GPIO 10 | IN1 | Motor 28BYJ-48 | Bobina A1 (Fio Azul) |
| GPIO 11 | IN2 | Motor 28BYJ-48 | Bobina A2 (Fio Rosa) |
| GPIO 12 | IN3 | Motor 28BYJ-48 | Bobina B1 (Fio Amarelo) |
| GPIO 13 | IN4 | Motor 28BYJ-48 | Bobina B2 (Fio Laranja) |
| GPIO 21 | PWM | Buzzer MLT-8530 | Sinal PWM para alertas |
| GPIO 22 | LED | LED Status | Indicador de estado |
| GPIO 25 | LED | LED Onboard | LED integrado da Pico |

## 💾 Como Compilar e Executar

### Pré-requisitos
```bash
# Instalar Pico SDK 2.1.1
# Instalar CMake 3.13+
# Instalar Ninja Build System
# Instalar ARM GCC Toolchain
```

### Compilação
```bash
# Navegar para o diretório do projeto
cd Projeto-Final-Embarcatech

# Criar e entrar no diretório build
mkdir build && cd build

# Configurar com CMake
cmake .. -G Ninja

# Compilar o projeto
ninja

# Voltar ao diretório raiz
cd ..

# Converter BIN para UF2
python bin_to_uf2.py "build/projeto_final_segunda_fase.bin" "ozonio_medico.uf2"
```

### Instalação na Pico
1. Conectar Raspberry Pi Pico em modo BOOTSEL (segure BOOTSEL ao conectar USB)
2. Copiar `ozonio_medico.uf2` para o drive RPI-RP2 que aparece
3. O sistema reinicia automaticamente e inicia monitoramento

## 📈 Resultados Esperados

### Interface Serial (115200 bps)
```
🏥 MONITORAMENTO DE OZÔNIO EM CLÍNICAS DE OZONIOTERAPIA
🌬️  CONCENTRAÇÃO: 2.4 ppm (Precisão: ±0.001 ppm)
📊 BARRA DE NÍVEIS: ⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜ [2.4ppm / 100]
🏷️  CLASSIFICAÇÃO: 🟠 NÍVEL 3: MODERADO (2.0-5.0 ppm)
```

### Alertas Sonoros por Nível
- **NÍVEL 1** (0.1-1.0 ppm): Som de oxímetro (2000 Hz, 80ms)
- **NÍVEL 2** (1.0-2.0 ppm): Batimento cardíaco (2200 Hz x2)
- **NÍVEL 3** (2.0-5.0 ppm): Ventilador médico (2400 Hz x3)
- **NÍVEL 4** (5.0-8.0 ppm): Monitor ascendente (2600→3000 Hz)
- **NÍVEL 5** (8.0-10 ppm): Desfibrilador (3200/3600 Hz alternado)
- **NÍVEL 6** (10-100 ppm): Flatline ECG (4000 Hz contínuo)

### Sistemas Automáticos
- **Timing preciso**: Leituras exatamente a cada 1000ms
- **Ventilação automática**: Ativada em níveis críticos (≥5.0 ppm)
- **Validação de estabilidade**: Filtro de ruído com desvio padrão
- **Histórico de tendência**: Últimas 10 leituras visualizadas

## 📂 Arquivos

```
projeto_final_segunda_fase/
├── Projeto-Final-Embarcatech/
│   ├── src/
│   │   └── sistema_medica_O3.c          # Sistema principal de monitoramento
│   ├── drivers/
│   │   ├── buzzer.c                     # Driver PWM para alertas sonoros
│   │   ├── ZE14O3.c                     # Driver sensor ozônio Winsen
│   │   ├── motor_de_passo.c             # Driver motor ventilação
│   │   └── uart.c                       # Driver comunicação UART
│   ├── include/
│   │   ├── buzzer.h                     # Interface alertas sonoros
│   │   ├── ZE14O3.h                     # Interface sensor ozônio
│   │   ├── motor_de_passo.h             # Interface motor ventilação
│   │   └── uart.h                       # Interface comunicação
│   ├── build/                           # Arquivos de compilação (gerado)
│   ├── media/
│   │   └── VIDEO_REFERENCIA.txt         # Material de referência
│   ├── CMakeLists.txt                   # Configuração de build
│   ├── pico_sdk_import.cmake            # Importação do Pico SDK
│   └── README.md                        # Este arquivo
├── bin_to_uf2.py                        # Script conversão BIN→UF2
├── verify_uf2.py                        # Script verificação UF2
└── ozonio_medico.uf2                    # Firmware final (gerado)
```

## 📜 Licença

Este projeto é licenciado sob GNU General Public License v3.0 (GPL-3.0).
Para mais detalhes, consulte o arquivo [LICENSE](LICENSE) ou visite 
<https://www.gnu.org/licenses/gpl-3.0.html>.

---

*Sistema desenvolvido para aplicações médicas críticas em clínicas de ozonioterapia*  
*EmbarcaTech 2025 - Residência Tecnológica em Sistemas Embarcados*