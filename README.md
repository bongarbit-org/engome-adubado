# Engome Adubado

Instrumento digital: um microfone capta o som de um tambor (engome) e um
*frequency shifter* (banda lateral única, via Hilbert) desloca o som para o
grave ou para o agudo conforme a inclinação de um pedal de expressão.

- Microcontrolador: ESP32-S3
- ADC: PCM1808 (módulo)
- DAC: PCM5102 (módulo)
- Firmware: [firmware/engome_adubado/engome_adubado.ino](firmware/engome_adubado/engome_adubado.ino)
  (I²S full duplex, blocos de 32 amostras, 48 kHz, mono)

## Diagrama de blocos

```
Microfone -> pré-amp / acoplamento -> PCM1808 --I²S--> ESP32-S3 --I²S--> PCM5102 -> saída
                                                          ^
                                          Pedal de expressão (ADC do ESP32)
```

## Mapa de pinos

Os GPIOs abaixo são os definidos no topo do firmware. Se mudar um, mude nos dois lugares.

### ESP32-S3 ↔ PCM1808 (ADC)

| ESP32-S3 | PCM1808 (módulo) | Função |
|---|---|---|
| GPIO 18 | SCK | MCLK, 256 × fs = 12,288 MHz |
| GPIO 15 | BCK | Bit clock |
| GPIO 16 | LRC | Word select (LRCK) |
| GPIO 17 | OUT | Dados do ADC para o ESP32 (DIN do ESP32) |
| GND | GND (lado I²S) | Terra |
| 3V3 | 3.3V | Alimentação digital (VDD) |
| 5V externo | 5V | Alimentação analógica (VCC) |
| GND | GND (alimentação) | Terra comum |

Pinos de configuração do módulo: **FMT, MD0 e MD1 em GND**
(modo escravo, detecção automática do clock, I²S de 24 bits).

Entrada de áudio: ligue o sinal condicionado na entrada **esquerda (L)**, que é
a que o firmware lê. A outra entrada pode ficar sem uso.

### ESP32-S3 ↔ PCM5102 (DAC)

| ESP32-S3 | PCM5102 (módulo) | Função |
|---|---|---|
| GPIO 15 | BCK | Bit clock (o mesmo do ADC) |
| GPIO 16 | LCK (LRCK) | Word select (o mesmo do ADC) |
| GPIO 5 | DIN | Dados do ESP32 para o DAC (DOUT do ESP32) |
| GND | GND | Terra comum |
| 3V3 ou 5V | VIN | Conforme o módulo (confira a serigrafia) |

Pinos de configuração do módulo PCM5102 (verifique no seu módulo, pois varia
entre fabricantes; isto vem do conhecimento geral do chip, não do PDF do PCM1808):

- **SCK em GND** (o chip gera o clock interno, não precisa de MCLK)
- **FMT em GND** (I²S)
- **XSMT em nível alto** (sem mute)

O MCLK (GPIO 18) vai **só para o PCM1808**.

### ESP32-S3 ↔ pedal de expressão

| ESP32-S3 | Pedal | Função |
|---|---|---|
| 3V3 | Ponta do potenciômetro | Referência alta (0 a 3,3 V) |
| GND | Outra ponta do potenciômetro | Terra |
| GPIO 4 | Cursor | Leitura do ADC do ESP32 |

Meio do curso = 0 Hz de deslocamento. Extremos = ±300 Hz (`SHIFT_MAX_HZ`).

## Alimentação

| Rail | Origem | Alimenta |
|---|---|---|
| 5 V | Fonte externa estável | PCM1808 (VCC, analógico), e o módulo PCM5102 se for de 5 V |
| 3,3 V | Pino 3V3 do ESP32-S3 | PCM1808 (VDD, digital), pedal |
| GND | Comum a tudo | Todos os terras ligados juntos |

Cuidados (do datasheet do PCM1808, [pcm1808.pdf](docs/datasheets/pcm1808.pdf)):

- O VCC analógico precisa estar entre 4,5 e 5,5 V. Não alimente com 3,3 V.
- Uma tensão de VCC instável altera a referência do ADC; use uma fonte limpa.
- Entrada analógica: máximo de 3 Vp-p (cerca de ±1,5 V), centrada em 2,5 V.
  O microfone precisa de pré-amplificador com limitação, e a entrada precisa de
  capacitor de acoplamento em série (o datasheet usa 1 µF).
- Capacitores de desacoplamento de 0,1 µF e 10 µF perto de VCC, VDD e VREF
  (módulos prontos costumam já incluir).

## Evite estes GPIOs no ESP32-S3

- GPIO 19 e 20: USB nativo (D− e D+).
- GPIOs de boot (0, 3, 45, 46) e os da flash/PSRAM, conforme a sua placa.

## Observações

- Os pinos 15 a 18 vieram de um vídeo de tutorial feito com uma placa específica.
  O GPIO 5 (DOUT) e o GPIO 4 (pedal) foram escolhidos por mim. Confira se estão
  livres na sua placa.
- Este mapa ainda não foi testado em hardware.

## Branch experimental: pitch shifter do DaisySP

Neste branch (`experimental/daisysp-pitchshifter`) o efeito pode ser, em vez do
frequency shifter, um pitch shifter no domínio do tempo (dois taps de delay com
crossfade), portado do [DaisySP](https://github.com/electro-smith/DaisySP) (MIT) em
[firmware/engome_adubado/daisy_pitchshifter.h](firmware/engome_adubado/daisy_pitchshifter.h).
Mantém as relações harmônicas; o pedal varre −12 a +12 semitons. Escolha o motor em
`FX_ENGINE` no `.ino`. Latência ≈ tamanho do delay (`PITCH_DELAY`, 2400 amostras ≈ 50 ms).
O `main` continua só com o frequency shifter.
