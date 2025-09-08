# Teste Servo Motor SG90 - Raspberry Pi Pico

Este projeto demonstra como controlar um micro servo motor SG90 da Tower Pro usando uma Raspberry Pi Pico no GPIO 18.

## 📋 Componentes Necessários

- 1x Raspberry Pi Pico
- 1x Micro Servo Motor SG90 (Tower Pro)
- Jumpers para conexão
- Protoboard (opcional)
- Fonte de alimentação externa 5V (recomendada para servos)

## 🔌 Conexões

### Servo SG90 → Raspberry Pi Pico

| Servo SG90 | Pico GPIO | Cor do Fio | Função |
|------------|-----------|------------|--------|
| VCC (Vermelho) | VBUS (Pino 40) | Vermelho | Alimentação +5V |
| GND (Marrom/Preto) | GND (Pino 38) | Marrom | Terra |
| PWM (Laranja/Amarelo) | GPIO 18 (Pino 24) | Laranja | Sinal de Controle |

### Diagrama de Conexão

```
Servo SG90          Raspberry Pi Pico
┌─────────────┐     ┌─────────────────┐
│  VCC (5V)   │────▶│ VBUS (Pino 40) │
│  GND        │────▶│ GND  (Pino 38) │
│  PWM        │────▶│ GPIO18(Pino 24)│
└─────────────┘     └─────────────────┘
```

## 🚀 Funcionalidades

- **Controle Preciso**: Posicionamento de 0° a 180° com precisão
- **Movimento Suave**: Função para movimento gradual entre posições
- **Configuração Flexível**: Fácil alteração do GPIO de controle
- **Debugging**: Saída via USB para monitoramento
- **API Completa**: Funções para habilitação, controle e desabilitação

## 📁 Estrutura do Projeto

```
Teste servo motor/
├── src/
│   ├── servo.h          # Cabeçalho da biblioteca servo
│   └── servo.c          # Implementação da biblioteca servo
├── .cursor/
│   └── rules/           # Regras do Cursor IDE
├── CMakeLists.txt       # Configuração de compilação
├── pico_sdk_import.cmake# Importação do SDK do Pico
├── .gitignore          # Arquivos ignorados pelo git
└── README.md           # Este arquivo
```

## 🔧 Requisitos de Sistema

### Software Necessário

- **CMake** (versão 3.13 ou superior)
- **ARM GNU Toolchain** para compilação cruzada
- **Raspberry Pi Pico SDK**
- **Git** para versionamento
- **Visual Studio Code** com extensão C/C++ (opcional)

### Variáveis de Ambiente

Configure a variável de ambiente `PICO_SDK_PATH`:

```bash
# Windows (PowerShell)
$env:PICO_SDK_PATH = "C:\\caminho\\para\\pico-sdk"

# Windows (CMD)
set PICO_SDK_PATH=C:\\caminho\\para\\pico-sdk

# Linux/macOS
export PICO_SDK_PATH=/caminho/para/pico-sdk
```

## 🛠️ Compilação

### 1. Criar diretório de build

```bash
mkdir build
cd build
```

### 2. Configurar CMake

```bash
cmake .. -G "NMake Makefiles"
```

### 3. Compilar o projeto

```bash
cmake --build .
```

### 4. Resultado

O arquivo `servo_sg90_test.uf2` será gerado no diretório `build/`.

## 📤 Upload para o Pico

1. **Conecte o Pico no modo BOOTSEL**:
   - Segure o botão BOOTSEL
   - Conecte o cabo USB ao computador
   - Solte o botão BOOTSEL

2. **Copie o arquivo .uf2**:
   - O Pico aparecerá como drive USB (RPI-RP2)
   - Copie `servo_sg90_test.uf2` para o drive
   - O Pico reiniciará automaticamente

## 🎮 Uso da API

### Exemplo Básico

```c
#include "src/servo.h"

#define SERVO_PIN 18

int main() {
    stdio_init_all();
    
    // Habilitar servo no GPIO 18
    servo_enable(SERVO_PIN);
    
    // Mover para 90° (posição central)
    servo_set_position(SERVO_PIN, 90);
    
    // Movimento suave para 180°
    servo_move_smooth(SERVO_PIN, 180, 2, 50);
    
    return 0;
}
```

### Funções Disponíveis

```c
// Habilitação e controle básico
bool servo_enable(uint gpio_pin);
bool servo_set_position(uint gpio_pin, uint16_t angle_degrees);
bool servo_disable(uint gpio_pin);

// Controle avançado
bool servo_set_pulse_width(uint gpio_pin, uint16_t pulse_width_us);
bool servo_move_smooth(uint gpio_pin, uint16_t target_angle, uint16_t step_size, uint32_t delay_ms);

// Utilitários
uint16_t servo_get_position(uint gpio_pin);
bool servo_is_enabled(uint gpio_pin);
uint16_t servo_angle_to_pulse_width(uint16_t angle_degrees);
```

## 📊 Especificações Técnicas

### Servo SG90

- **Tensão de Operação**: 4.8V - 6V
- **Corrente**: 100-250mA (em movimento)
- **Torque**: 1.8 kg⋅cm (4.8V) / 2.2 kg⋅cm (6V)
- **Velocidade**: 0.1s/60° (4.8V) / 0.08s/60° (6V)
- **Ângulo de Rotação**: 180° ± 10°
- **Peso**: 9g
- **Dimensões**: 22.9 × 12.2 × 28.5mm

### Sinal PWM

- **Frequência**: 50Hz (período de 20ms)
- **Pulso para 0°**: 1ms (5% duty cycle)
- **Pulso para 90°**: 1.5ms (7.5% duty cycle)
- **Pulso para 180°**: 2ms (10% duty cycle)

## 🐛 Solução de Problemas

### Servo não se move

1. **Verifique as conexões**:
   - VCC conectado a VBUS (5V)
   - GND conectado ao terra
   - Sinal PWM no GPIO correto

2. **Verifique a alimentação**:
   - Use fonte externa se necessário
   - Corrente suficiente (300mA+)

3. **Verifique o código**:
   - `servo_enable()` foi chamado?
   - GPIO correto configurado?

### Movimento errático

1. **Problemas de alimentação**:
   - Use fonte externa estável
   - Capacitor de desacoplamento

2. **Interferência**:
   - Cabos mais curtos
   - Blindagem dos fios

### Erro de compilação

1. **SDK não encontrado**:
   - Verifique `PICO_SDK_PATH`
   - Reinstale o SDK se necessário

2. **CMake muito antigo**:
   - Atualize para versão 3.13+

## 📝 Licença

Este projeto está licenciado sob a Licença MIT - veja o arquivo [LICENSE](LICENSE) para detalhes.

## 🤝 Contribuições

Contribuições são bem-vindas! Por favor:

1. Faça um Fork do projeto
2. Crie uma branch para sua feature (`git checkout -b feature/AmazingFeature`)
3. Commit suas mudanças (`git commit -m 'Add some AmazingFeature'`)
4. Push para a branch (`git push origin feature/AmazingFeature`)
5. Abra um Pull Request

## 📚 Referências

- [Raspberry Pi Pico Datasheet](https://datasheets.raspberrypi.org/pico/pico-datasheet.pdf)
- [RP2040 Datasheet](https://datasheets.raspberrypi.org/rp2040/rp2040-datasheet.pdf)
- [Pico SDK Documentation](https://raspberrypi.github.io/pico-sdk-doxygen/)
- [Servo SG90 Datasheet](http://www.ee.ic.ac.uk/pcheung/teaching/DE1_EE/stores/sg90_datasheet.pdf)
- [Biblioteca pico-servo original](https://github.com/markushi/pico-servo)

---

**Desenvolvido para EmbarcaTech - Teste de Servo Motor SG90**
