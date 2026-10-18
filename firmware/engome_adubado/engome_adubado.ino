// Engome Adubado - I2S full duplex (ESP32-S3 + PCM1808 + PCM5102) com o efeito do _main.pd
// Blocos de 32 amostras a 44,1 kHz, mono (le canal esquerdo, escreve nos dois slots).
// DSP em engome_fx.h (o mesmo codigo roda no teste em g++, ver test/test_fx.cpp na raiz do projeto).
// Requer Arduino-ESP32 3.x (driver I2S novo do IDF 5).

#include <Arduino.h>
#include "driver/i2s_std.h"
#include "engome_fx.h"

using namespace engome;

// ---- Pinos I2S (ajuste para a sua placa; evite GPIO19/20, sao o USB do S3) ----
#define PIN_MCLK 18  // -> SCK do PCM1808
#define PIN_BCK  15  // -> BCK do PCM1808 e do PCM5102
#define PIN_WS   16  // -> LRC do PCM1808 e LCK do PCM5102
#define PIN_DIN  17  // <- OUT do PCM1808
#define PIN_DOUT 5   // -> DIN do PCM5102

#define SAMPLE_RATE 44100
#define BLOCK       32  // amostras (quadros) por bloco, 32/44100 = 0,73 ms

// ---- Controles analogicos: todos no ADC1 (GPIO1..10) ----
// O ADC2 (GPIO11..20) fica indisponivel quando o Wi-Fi esta ligado; o ADC1 nao tem conflito
// com Wi-Fi nem com o I2S. O GPIO5 e o DOUT do I2S, por isso o pedal fica no 4 e os pots em 6..10.
// Cada pot: extremos em 3V3 e GND, cursor no pino. Pedal de expressao: mesmo esquema.
#define PIN_PEDAL  4   // ctlin 10: varre a frequencia de fmin a fmax
#define PIN_FMIN   6   // ctlin 11: fmin, -100..0 Hz  (ver setRange)
#define PIN_FMAX   7   // ctlin 12: fmax, 0..800 Hz
#define PIN_WET    8   // ctlin 13: seco/efeito
#define PIN_INGAIN 9   // ganho de entrada, 0..INPUT_GAIN_MAX
#define PIN_OUTLVL 10  // nivel de saida, 0..1

// ---- Chave liga/desliga do efeito (com trava, entre o pino e GND), como o ctlin 14 do patch ----
// O estado do efeito segue a posicao da chave: fechada (pino em GND) = 127 = efeito ligado,
// aberta = 0 = bypass. Para inverter a logica, troque FX_ON_LEVEL para HIGH.
#define PIN_FXSW    21
#define FX_ON_LEVEL LOW
#define DEBOUNCE_MS 30

// ---- Ajustes do efeito ----
#define FX_MODE        FreqShifter::Ring  // Ring (como o patch), Up ou Down (banda lateral unica)
#define FX_ENGINE      EngomeFx::Pitch    // Pitch (DaisySP, em semitons) ou FreqShift (SSB/ring, em Hz)
#define PITCH_MIN_ST   -12.0f             // Pitch: transposicao com o pedal no minimo
#define PITCH_MAX_ST   12.0f              // Pitch: transposicao com o pedal no maximo
#define PITCH_DELAY    2400               // Pitch: tamanho do delay em amostras (~50 ms; menor = menos latencia)
#define FMIN_LOW_HZ    -100.0f            // fmin com o pot no minimo
#define FMAX_TOP_HZ    800.0f             // fmax com o pot no maximo
#define INPUT_GAIN_MAX 3.0f               // ganho de entrada com o pot no maximo (o *~ 3 do patch)

static i2s_chan_handle_t tx_chan, rx_chan;
static EngomeFx fx(SAMPLE_RATE, FX_MODE, FX_ENGINE);

static void audioTask(void *) {
  static int32_t rxBuf[BLOCK * 2];  // estereo intercalado: L,R,L,R...
  static int32_t txBuf[BLOCK * 2];
  float in[BLOCK], out[BLOCK];
  size_t n;

  for (;;) {
    // Bloqueia ate chegar um bloco: este read marca o ritmo do loop
    i2s_channel_read(rx_chan, rxBuf, sizeof(rxBuf), &n, portMAX_DELAY);

    // 24 bits do ADC vem alinhados a esquerda no slot de 32
    for (int i = 0; i < BLOCK; i++) in[i] = rxBuf[2 * i] * (1.0f / 2147483648.0f);

    fx.process(in, out, BLOCK);  // ja limita a +-0,999

    for (int i = 0; i < BLOCK; i++) {
      int32_t s = (int32_t)(out[i] * 2147483647.0f);
      txBuf[2 * i] = s;      // esquerdo
      txBuf[2 * i + 1] = s;  // direito (mesmo sinal)
    }

    i2s_channel_write(tx_chan, txBuf, sizeof(txBuf), &n, portMAX_DELAY);
  }
}

// Le um pot: media de 4 leituras, cortando 1% nas pontas (o ADC do S3 e ruim perto de 0 e 4095)
static float readPot(int pin) {
  int acc = 0;
  for (int i = 0; i < 4; i++) acc += analogRead(pin);
  float v = (acc * 0.25f / 4095.0f - 0.01f) / 0.98f;
  return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
}

void setup() {
  Serial.begin(115200);
  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);  // faixa completa 0..3,3 V
  pinMode(PIN_FXSW, INPUT_PULLUP);
  fx.ctl.fxOn = (digitalRead(PIN_FXSW) == FX_ON_LEVEL);  // ja comeca na posicao da chave
  fx.setRange(FMIN_LOW_HZ, FMAX_TOP_HZ, INPUT_GAIN_MAX);
  fx.setPitchRange(PITCH_MIN_ST, PITCH_MAX_ST);
  fx.setPitchDelaySize(PITCH_DELAY);

  // TX e RX na mesma porta: compartilham BCK e WS
  i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
  chan_cfg.dma_frame_num = BLOCK;  // um bloco por buffer DMA
  chan_cfg.dma_desc_num = 4;       // 4 buffers; aumente se ouvir estalos
  ESP_ERROR_CHECK(i2s_new_channel(&chan_cfg, &tx_chan, &rx_chan));

  i2s_std_config_t std_cfg = {
    .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(SAMPLE_RATE),
    .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_STEREO),
    .gpio_cfg = {},
  };
  std_cfg.clk_cfg.mclk_multiple = I2S_MCLK_MULTIPLE_256;  // MCLK = 256 * fs = 11,2896 MHz
  std_cfg.gpio_cfg.mclk = (gpio_num_t)PIN_MCLK;
  std_cfg.gpio_cfg.bclk = (gpio_num_t)PIN_BCK;
  std_cfg.gpio_cfg.ws = (gpio_num_t)PIN_WS;
  std_cfg.gpio_cfg.dout = (gpio_num_t)PIN_DOUT;
  std_cfg.gpio_cfg.din = (gpio_num_t)PIN_DIN;

  ESP_ERROR_CHECK(i2s_channel_init_std_mode(tx_chan, &std_cfg));
  ESP_ERROR_CHECK(i2s_channel_init_std_mode(rx_chan, &std_cfg));
  ESP_ERROR_CHECK(i2s_channel_enable(tx_chan));
  ESP_ERROR_CHECK(i2s_channel_enable(rx_chan));

  // Audio no nucleo 1, prioridade alta; nucleo 0 fica para pots, footswitch, Serial etc.
  xTaskCreatePinnedToCore(audioTask, "audio", 8192, nullptr, configMAX_PRIORITIES - 2, nullptr, 1);
}

void loop() {
  // Filtro simples contra ruido do ADC (o EngomeFx ainda suaviza ~10 ms por dentro)
  static float pedal, fmin, fmax, wet, inK, outK;
  const float a = 0.3f;
  pedal += a * (readPot(PIN_PEDAL) - pedal);
  fmin  += a * (readPot(PIN_FMIN) - fmin);
  fmax  += a * (readPot(PIN_FMAX) - fmax);
  wet   += a * (readPot(PIN_WET) - wet);
  inK   += a * (readPot(PIN_INGAIN) - inK);
  outK  += a * (readPot(PIN_OUTLVL) - outK);
  fx.ctl.pedal = pedal;
  fx.ctl.minK = fmin;
  fx.ctl.maxK = fmax;
  fx.ctl.wet = wet;
  fx.ctl.inK = inK;
  fx.ctl.outK = outK;

  // Chave liga/desliga: o efeito segue o nivel do pino, com debounce
  static bool lastRaw = digitalRead(PIN_FXSW), stable = lastRaw;
  static uint32_t tChange = 0;
  bool raw = digitalRead(PIN_FXSW);
  if (raw != lastRaw) { lastRaw = raw; tChange = millis(); }
  if (raw != stable && millis() - tChange > DEBOUNCE_MS) {
    stable = raw;
    fx.ctl.fxOn = (stable == FX_ON_LEVEL);
  }

  // Depuracao: descomente para ver os valores no Serial Monitor
  // static uint32_t tPrint = 0;
  // if (millis() - tPrint > 500) {
  //   tPrint = millis();
  //   Serial.printf("pedal %.2f  hz %.1f  wet %.2f  in %.2f  out %.2f  fx %d\n",
  //                 pedal, fx.lastHz(), wet, inK, outK, (int)fx.ctl.fxOn);
  // }

  delay(5);
}
