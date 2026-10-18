// Engome Adubado - DSP do efeito (port do _main.pd, hilbert~.pd e complex-mod~.pd)
// Header-only, sem dependencia de Arduino: o mesmo codigo roda no ESP32-S3 e no teste
// em g++ (test/test_fx.cpp). Tudo em float de 32 bits (o S3 tem FPU de precisao simples;
// evite double no caminho de audio, ele e emulado em software).
#pragma once
#include <stdint.h>
#include <math.h>
#include "daisy_pitchshifter.h"

namespace engome {

// ---- biquad~ do Pd (forma direta II) ----
//   w[n] = x[n] + fb1*w[n-1] + fb2*w[n-2]
//   y[n] = ff1*w[n] + ff2*w[n-1] + ff3*w[n-2]
template <typename T>
struct PdBiquadT {
  T fb1 = 0, fb2 = 0, ff1 = 0, ff2 = 0, ff3 = 0;
  T w1 = 0, w2 = 0;

  void set(double a, double b, double c, double d, double e) {
    fb1 = (T)a; fb2 = (T)b; ff1 = (T)c; ff2 = (T)d; ff3 = (T)e;
  }
  inline T process(T x) {
    T w = x + fb1 * w1 + fb2 * w2;
    // equivalente ao PD_BIGORSMALL do Pd: zera valores minusculos (denormais) e absurdos/NaN
    if (w > (T)-1e-20 && w < (T)1e-20) w = 0;
    else if (!(w > (T)-1e18 && w < (T)1e18)) w = 0;
    T y = ff1 * w + ff2 * w1 + ff3 * w2;
    w2 = w1; w1 = w;
    return y;
  }
};

// ---- hilbert~.pd: dois caminhos all-pass de 4a ordem, saidas a ~90 graus uma da outra ----
// Coeficientes copiados do patch (Favreau, 1982); projetados para ~44,1 kHz.
template <typename T>
class HilbertT {
 public:
  HilbertT() {
    s_[0].set(-0.02569, 0.260502, -0.260502, 0.02569, 1);   // caminho A (outlet 0)
    s_[1].set(1.8685, -0.870686, 0.870686, -1.8685, 1);
    s_[2].set(1.94632, -0.94657, 0.94657, -1.94632, 1);     // caminho B (outlet 1)
    s_[3].set(0.83774, -0.06338, 0.06338, -0.83774, 1);
  }
  inline void process(T in, T &a, T &b) {
    a = s_[1].process(s_[0].process(in));
    b = s_[3].process(s_[2].process(in));
  }
 private:
  PdBiquadT<T> s_[4];
};
using Hilbert = HilbertT<float>;

// ---- complex-mod~.pd + phasor~/cos~ ----
// Oscilador: fase em uint32 (wrap de graca, exato; faz o papel do phasor~ em double do Pd)
// e tabela de cosseno de 2048 pontos com interpolacao linear (igual ao cos~ do Pd).
class FreqShifter {
 public:
  // Up   = outlet 0 do complex-mod~:  a*cos - b*sin  (banda lateral superior para f > 0)
  // Down = outlet 1:                  a*cos + b*sin  (banda lateral inferior para f > 0)
  // Ring = soma dos dois outlets (o que o _main.pd faz de fato): 2*a*cos = ring modulator
  enum Mode : uint8_t { Up = 0, Down = 1, Ring = 2 };

  explicit FreqShifter(float sampleRate) : phaseInc_(4294967296.0f / sampleRate) {
    for (int i = 0; i <= N; i++) tab_[i] = (float)cos(2.0 * M_PI * i / N);
  }

  inline float process(float in, float hz, Mode mode) {
    float a, b;
    hil_.process(in, a, b);
    float c = cosLookup(ph_);
    float s = cosLookup(ph_ - 0x40000000u);  // cos(fase - 0,25 ciclo) = sin
    ph_ += (uint32_t)(int32_t)(hz * phaseInc_);  // hz negativo tambem funciona
    switch (mode) {
      case Up:   return a * c - b * s;
      case Down: return a * c + b * s;
      default:   return 2.0f * a * c;
    }
  }

 private:
  static constexpr int N = 2048;
  inline float cosLookup(uint32_t ph) const {
    uint32_t idx = ph >> 21;                                   // 11 bits -> 0..2047
    float frac = (float)(ph & 0x1FFFFFu) * (1.0f / 2097152.0f);
    return tab_[idx] + frac * (tab_[idx + 1] - tab_[idx]);
  }
  Hilbert hil_;
  float tab_[N + 1];
  float phaseInc_;
  uint32_t ph_ = 0;
};

// ---- Controles (escritos pelo loop() no nucleo 0, lidos pelo audio no nucleo 1) ----
// Tudo normalizado 0..1, exceto fxOn.
struct FxControls {
  volatile float pedal = 0.0f;  // ctlin 10: varre a frequencia de fmin ate fmax
  volatile float minK  = 0.0f;  // ctlin 11: fmin = fminLow * (1 - minK)  (-100..0 Hz)
  volatile float maxK  = 0.5f;  // ctlin 12: fmax = fmaxTop * maxK        (0..800 Hz)
  volatile float wet   = 1.0f;  // ctlin 13: mistura seco/efeito
  volatile float inK   = 1.0f;  // ganho de entrada = inGainMax * inK
  volatile float outK  = 0.2f;  // nivel de saida (0..1); o patch fixava 0,2
  volatile bool  fxOn  = true;  // footswitch: true = efeito, false = bypass
};

// ---- Cadeia completa: entrada -> shifter -> mix seco/efeito -> crossfade bypass -> saida ----
class EngomeFx {
 public:
  FxControls ctl;

  // Motor de efeito: FreqShift (SSB/ring, em Hz) ou Pitch (DaisySP, em semitons).
  enum Engine : uint8_t { FreqShift = 0, Pitch = 1 };

  EngomeFx(float sampleRate, FreqShifter::Mode mode, Engine engine = FreqShift)
      : shifter_(sampleRate), mode_(mode), engine_(engine) {
    pitch_.init(sampleRate);
    smooth_ = 1.0f - expf(-1.0f / (0.010f * sampleRate));  // suavizacao de ~10 ms
    xfStep_ = 1.0f / (0.010f * sampleRate);                // crossfade bypass/efeito de 10 ms
  }

  // Faixas do patch (ctlin 11 e 12) e fundo de escala do ganho de entrada (o *~ 3 do patch)
  void setRange(float fminLowHz, float fmaxTopHz, float inGainMax) {
    fminLow_ = fminLowHz; fmaxTop_ = fmaxTopHz; inGainMax_ = inGainMax;
  }
  void setMode(FreqShifter::Mode m) { mode_ = m; }
  void setEngine(Engine e) { engine_ = e; }
  // Faixa do pedal em semitons para o motor Pitch (minK/maxK nao se aplicam a ele).
  void setPitchRange(float minSemi, float maxSemi) { semiMin_ = minSemi; semiMax_ = maxSemi; }
  void setPitchDelaySize(uint32_t samples) { pitch_.setDelaySize(samples); }
  float lastHz() const { return hz_; }

  void process(const float *in, float *out, int n) {
    const float tPedal = ctl.pedal, tMin = ctl.minK, tMax = ctl.maxK;
    const float tWet = ctl.wet, tIn = ctl.inK, tOut = ctl.outK;
    const float tFx = ctl.fxOn ? 1.0f : 0.0f;

    for (int i = 0; i < n; i++) {
      pedal_ += smooth_ * (tPedal - pedal_);
      minK_  += smooth_ * (tMin - minK_);
      maxK_  += smooth_ * (tMax - maxK_);
      wet_   += smooth_ * (tWet - wet_);
      inK_   += smooth_ * (tIn - inK_);
      outK_  += smooth_ * (tOut - outK_);

      if (fxG_ < tFx)      { fxG_ += xfStep_; if (fxG_ > tFx) fxG_ = tFx; }
      else if (fxG_ > tFx) { fxG_ -= xfStep_; if (fxG_ < tFx) fxG_ = tFx; }

      const float fmin = fminLow_ * (1.0f - minK_);
      const float fmax = fmaxTop_ * maxK_;
      hz_ = fmin + (fmax - fmin) * pedal_;

      const float x  = in[i] * (inGainMax_ * inK_);
      float sh;
      if (engine_ == Pitch) {
        pitch_.setTransposition(semiMin_ + (semiMax_ - semiMin_) * pedal_);
        sh = pitch_.process(x);
      } else {
        sh = shifter_.process(x, hz_, mode_);  // roda sempre, para nao estalar ao religar
      }
      const float fx = wet_ * sh + (1.0f - wet_) * x;
      float y = outK_ * (fxG_ * fx + (1.0f - fxG_) * x);

      if (y > 0.999f) y = 0.999f;
      if (y < -0.999f) y = -0.999f;
      out[i] = y;
    }
  }

 private:
  FreqShifter shifter_;
  PitchShifter pitch_;
  FreqShifter::Mode mode_;
  Engine engine_;
  float semiMin_ = -12.0f, semiMax_ = 12.0f;
  float fminLow_ = -100.0f, fmaxTop_ = 800.0f, inGainMax_ = 3.0f;
  float smooth_, xfStep_;
  float pedal_ = 0, minK_ = 0, maxK_ = 0.5f, wet_ = 1, inK_ = 1, outK_ = 0.2f;
  float fxG_ = 1.0f;  // 1 = efeito, 0 = bypass; byG = 1 - fxG
  float hz_ = 0;
};

}  // namespace engome
