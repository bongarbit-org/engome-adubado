// Pitch shifter no dominio do tempo (dois taps de delay com crossfade senoidal),
// port autocontido do PitchShifter do DaisySP (Electrosmith, MIT):
//   https://github.com/electro-smith/DaisySP  (Source/Effects/pitchshifter.h)
// Copyright (c) 2020 Electrosmith, Corp. Licenca MIT.
//
// Diferencas em relacao ao original, para rodar no ESP32-S3 sem trazer o DaisySP inteiro:
//   - DelayLine e Phasor embutidos (Phasor em ciclos 0..1, nao em radianos);
//   - buffers de tamanho potencia de 2, indice por mascara em vez de modulo;
//   - tamanho do buffer e parametro de template (original: 16384 amostras por linha).
// Algoritmo: duas linhas de delay lidas por ponteiros que andam numa rampa (dente de serra)
// de frequencia f = (ratio - 1) * fs / tamanhoDoDelay, defasadas de meio ciclo; o ganho de
// cada uma e sin(pi * rampa), o que apaga a linha no ponto em que o ponteiro "pula".
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <math.h>

namespace engome {

template <size_t kSize = 4096>  // potencia de 2; 4096 = ~85 ms a 48 kHz
class PitchShifterT {
  static_assert((kSize & (kSize - 1)) == 0, "kSize precisa ser potencia de 2");

 public:
  void init(float sr) {
    sr_ = sr;
    for (int i = 0; i < 2; i++) {
      for (size_t k = 0; k < kSize; k++) line_[i][k] = 0.0f;
      phs_[i] = (i == 0) ? 0.0f : 0.5f;  // defasados de meio ciclo
      slewed_[i] = 0.0f;
      modCoeff_[i] = 0.0002f;
    }
    wp_ = 0;
    transpose_ = 0.0f;
    setDelaySize(kSize * 3 / 4);  // original sugere 30-100 ms
  }

  // Tamanho do delay em amostras: menor = menos latencia, mais "granulado".
  void setDelaySize(uint32_t size) {
    delSize_ = size < kSize ? size : (uint32_t)kSize;
    forceRecalc_ = true;
    setTransposition(transpose_);
  }

  // Transposicao em semitons (fracionaria).
  void setTransposition(float semitones) {
    if (transpose_ != semitones || forceRecalc_) {
      transpose_ = semitones;
      const float ratio = powf(2.0f, transpose_ / 12.0f);
      inc_ = ((ratio - 1.0f) * sr_ / (float)delSize_) / sr_;  // ciclos por amostra
      forceRecalc_ = false;
    }
  }

  // Modulacao aleatoria interna (efeito de "fita"). 0 = desligado.
  void setFun(float f) { fun_ = f; }

  inline float process(float in) {
    float fade1 = phs_[0], fade2 = phs_[1];
    advance(phs_[0]); advance(phs_[1]);

    const bool up = transpose_ >= 0.0f;
    bool reA = (up && prevA_ > fade1) || (!up && prevA_ < fade1);
    bool reB = (up && prevB_ > fade2) || (!up && prevB_ < fade2);
    if (transpose_ >= -0.25f && transpose_ < 0.25f && fun_ > 0.0f && (rnd() % 65536) < 4)
      reA = reB = true;
    if (reA) {
      modAmt_[0] = fun_ * ((float)(rnd() % 255) / 255.0f) * (delSize_ * 0.5f);
      modCoeff_[0] = 0.0002f + ((float)(rnd() % 255) / 255.0f) * 0.001f;
    }
    if (reB) {
      modAmt_[1] = fun_ * ((float)(rnd() % 255) / 255.0f) * (delSize_ * 0.5f);
      modCoeff_[1] = 0.0002f + ((float)(rnd() % 255) / 255.0f) * 0.001f;
    }
    slewed_[0] += modCoeff_[0] * (modAmt_[0] - slewed_[0]);
    slewed_[1] += modCoeff_[1] * (modAmt_[1] - slewed_[1]);
    prevA_ = fade1; prevB_ = fade2;
    fade1 = 1.0f - fade1; fade2 = 1.0f - fade2;

    const float g0 = sinf(fade1 * (float)M_PI), g1 = sinf(fade2 * (float)M_PI);
    line_[0][wp_] = in;
    line_[1][wp_] = in;
    const float d0 = fade1 * (float)(delSize_ - 1) + slewed_[0];
    const float d1 = fade2 * (float)(delSize_ - 1) + slewed_[1];
    const float out = read(0, d0) * g0 + read(1, d1) * g1;
    wp_ = (wp_ - 1) & (kSize - 1);
    return out;
  }

 private:
  inline void advance(float &p) const {
    p += inc_;
    if (p > 1.0f) p -= 1.0f;
    if (p < 0.0f) p += 1.0f;
  }
  inline float read(int ch, float delay) const {
    if (delay > (float)(kSize - 2)) delay = (float)(kSize - 2);
    const int32_t di = (int32_t)delay;
    const float fr = delay - (float)di;
    const float a = line_[ch][(wp_ + di) & (kSize - 1)];
    const float b = line_[ch][(wp_ + di + 1) & (kSize - 1)];
    return a + (b - a) * fr;
  }
  uint32_t rnd() {
    seed_ ^= seed_ << 13; seed_ ^= seed_ >> 17; seed_ ^= seed_ << 5;
    return seed_;
  }

  float line_[2][kSize];
  float phs_[2], slewed_[2], modAmt_[2] = {0, 0}, modCoeff_[2];
  float prevA_ = 0, prevB_ = 0;
  float sr_ = 48000.0f, inc_ = 0.0f, transpose_ = 0.0f, fun_ = 0.0f;
  uint32_t delSize_ = kSize, wp_ = 0, seed_ = 1;
  bool forceRecalc_ = false;
};
using PitchShifter = PitchShifterT<4096>;

}  // namespace engome
