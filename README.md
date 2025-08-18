# Monitoramento da Concentração de Ozônio em Clínicas de Ozonioterapia com Sistema de baixo custo IoT

Sistema embarcado para monitoramento médico de ozônio desenvolvido para aplicações críticas em clínicas de ozonioterapia, utilizando Raspberry Pi Pico e sensor ZE14-O3.

## 👥 Autores

- **JORGE WILKER MAMEDE DE ANDRADE**
- **MAURICIO GONÇALES**
- **ROGER DE LIMA ARAUJO DE MELO**
- **GUILHERME ALVES DOS SANTOS**

## 📋 Descrição do Projeto

Este sistema IoT de baixo custo implementa monitoramento contínuo da concentração de ozônio em tempo real, fornecendo alertas sonoros diferenciados e ventilação automática para garantir a segurança em ambientes de ozonioterapia médica.

### 🎯 Características Principais

- **5 Níveis de Detecção**: Monitoramento de 0,1 a 10+ ppm com classificação por risco
- **Alertas Sonoros Diferenciados**: Sistema PWM com 5 padrões sonoros distintos
- **Ventilação Automática**: Ativação de motor de passo para dispersão de ozônio
- **Interface Visual Completa**: Display detalhado no monitor serial
- **Comunicação UART**: Protocolo otimizado para sensor ZE14-O3 da Winsen

## 🔧 Componentes de Hardware

| Componente | Modelo | Função | GPIO |
|------------|--------|--------|------|
| Microcontrolador | Raspberry Pi Pico | Processamento principal | - |
| Sensor de Ozônio | Winsen ZE14-O3 | Detecção de concentração | UART1 (8/9) |
| Buzzer | Buzzer PWM | Alertas sonoros | GPIO 10 |
| Motor de Passo | 28BYJ-48 | Ventilação automática | GPIO 10-13 |

## 📊 Níveis de Monitoramento

| Nível | Faixa (ppm) | Classificação | Alerta Sonoro | Ação |
|-------|-------------|---------------|---------------|------|
| 🟢 1 | 0,1 - 1,0 | Detectável | Suave (800 Hz) | Monitoramento |
| 🟡 2 | 1,0 - 2,0 | Baixo | Médio (1200 Hz) | Atenção |
| 🟠 3 | 2,0 - 5,0 | Moderado | Forte (1600 Hz) | Precaução |
| 🔴 4 | 5,0 - 8,0 | Alto | Urgente (2000 Hz) | Ventilação |
| 🚨 5 | 8,0 - 10+ | Crítico | Emergência (2500/3000 Hz) | Evacuação |

## 🛠️ Instalação e Compilação

### Pré-requisitos

- Raspberry Pi Pico SDK 2.1.1
- CMake 3.13+
- Ninja Build System
- Compilador ARM GCC

### Compilação

```bash
# Navegar para o diretório build
cd build

# Configurar projeto
cmake -G Ninja ..

# Compilar
ninja

# Gerar arquivo .uf2
python ../bin_to_uf2.py projeto_final_segunda_fase.bin ozonioterapia.uf2
```

### Deploy

1. Conecte o Raspberry Pi Pico em modo BOOTSEL
2. Copie o arquivo `ozonioterapia_COMPLETO.uf2` para o drive RPI-RP2
3. O sistema reiniciará automaticamente e iniciará o monitoramento

## 📡 Configuração do Hardware

### Conexões do Sensor ZE14-O3
- **VCC**: 5V (pino VBUS)
- **GND**: GND comum
- **TXD**: GPIO 9 (RX do Pico)
- **RXD**: GPIO 8 (TX do Pico)

### Conexões do Motor de Passo
- **IN1**: GPIO 10 (Fio Azul)
- **IN2**: GPIO 11 (Fio Rosa)
- **IN3**: GPIO 12 (Fio Amarelo)
- **IN4**: GPIO 13 (Fio Laranja)

### Conexão do Buzzer
- **Signal**: GPIO 10 (PWM)
- **VCC**: 3.3V
- **GND**: GND comum

## 🏥 Aplicação Médica

### Padrões de Segurança
- **OSHA 8h**: 0,1 ppm limite de exposição
- **OSHA STEL 15min**: 0,3 ppm limite de curta exposição
- **EPA**: 0,12 ppm limite de 1 hora
- **WHO**: 0,06 ppm guideline de qualidade do ar

### Funcionalidades Médicas
- Monitoramento contínuo em tempo real
- Histórico de tendências (10 últimas leituras)
- Alertas escalonados por nível de risco
- Ventilação automática de emergência
- Interface visual detalhada com efeitos na saúde

## 📁 Estrutura do Projeto

```
Projeto-Final-Embarcatech/
├── src/
│   └── sistema_medica_O3.c      # Sistema principal
├── drivers/
│   ├── uart.c                   # Driver UART customizado
│   ├── buzzer.c                 # Driver PWM para alertas
│   ├── ZE14O3.c                 # Driver sensor ozônio
│   └── motor_de_passo.c         # Driver motor ventilação
├── include/
│   ├── uart.h                   # Interface UART
│   ├── buzzer.h                 # Interface buzzer
│   ├── ZE14O3.h                 # Interface sensor
│   └── motor_de_passo.h         # Interface motor
├── build/                       # Arquivos de compilação
├── CMakeLists.txt              # Configuração CMake
└── README.md                   # Documentação
```

## 🔍 Debugging e Monitoramento

### Monitor Serial
- **Baud Rate**: 115200
- **Interface**: USB CDC
- **Formato**: Dados em tempo real com interface visual

### Códigos de Erro
- `-1.0`: Erro de comunicação UART
- `-2.0`: Checksum inválido
- `-3.0`: Timeout de comunicação
- `-4.0`: Buffer UART vazio

## 📜 Licenciamento

Este projeto está licenciado sob GNU General Public License v3.0 (GPL-3.0).
Para mais detalhes, consulte o arquivo LICENSE ou visite https://www.gnu.org/licenses/gpl-3.0.html.

## 🤝 Contribuições

Este é um projeto acadêmico desenvolvido para o curso EmbarcaTech. 
Para sugestões ou melhorias, entre em contato com os autores.

## 🏭 Versão

**Versão**: 1.0  
**Data**: 2025  
**Plataforma**: Raspberry Pi Pico  
**SDK**: 2.1.1

---

*Desenvolvido para aplicações médicas críticas em clínicas de ozonioterapia*
