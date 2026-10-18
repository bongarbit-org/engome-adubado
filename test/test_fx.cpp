// Teste offline do engome_fx.h (mesmo codigo do ESP32) no computador.
//
// Compilar e rodar (dentro da pasta test/; saidas ficam em test/out/):
//   g++ -O2 -std=c++17 -Wall test_fx.cpp -o out/test_fx
//   cd out && ./test_fx                      # entrada sintetica (serra de 110 Hz pulsando)
//   ./test_fx voz.wav              # sua propria gravacao (WAV 16/24 bits ou float32, 44,1 kHz)
//   ./test_fx voz.wav --fmin -300 --fmax 300 --toggle
//
// Faz duas coisas:
//   1) Verificacoes numericas: quadratura do Hilbert, float x double, e o espectro de um
//      seno de 1 kHz em cada modo (Up / Down / Ring).
//   2) Escreve WAVs para voce ouvir: out_in.wav (entrada), out_up.wav, out_down.wav,
//      out_ring.wav, out_pitch.wav (pitch shifter DaisySP, -12..+12 semitons). O pedal varre fmin -> fmax -> fmin (triangulo suave) em 8 s.
//
// Opcoes: --fmin Hz (negativo ou 0, padrao -100), --fmax Hz (padrao 800),
//         --toggle (bypass entre 40% e 60% do arquivo, para ouvir o crossfade de 10 ms).
#include "../firmware/engome_adubado/engome_fx.h"

#include <algorithm>
#include <complex>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

using namespace engome;
static const float SR = 44100.0f;
static const int BLOCK = 32;

// ---------------------------------------------------------------- WAV
static bool readWav(const char *path, std::vector<float> &out, int &rate) {
  FILE *f = fopen(path, "rb");
  if (!f) return false;
  std::vector<uint8_t> d;
  uint8_t buf[65536];
  size_t n;
  while ((n = fread(buf, 1, sizeof buf, f)) > 0) d.insert(d.end(), buf, buf + n);
  fclose(f);
  if (d.size() < 12 || memcmp(&d[0], "RIFF", 4) || memcmp(&d[8], "WAVE", 4)) return false;
  auto u16 = [&](size_t p) { return (int)(d[p] | d[p + 1] << 8); };
  auto u32 = [&](size_t p) { return (uint32_t)(d[p] | d[p + 1] << 8 | d[p + 2] << 16 | (uint32_t)d[p + 3] << 24); };
  int fmt = 0, ch = 1, bits = 16;
  rate = 44100;
  size_t p = 12;
  while (p + 8 <= d.size()) {
    uint32_t sz = u32(p + 4);
    if (!memcmp(&d[p], "fmt ", 4)) {
      fmt = u16(p + 8); ch = u16(p + 10); rate = (int)u32(p + 12); bits = u16(p + 22);
      if (fmt == 0xFFFE) fmt = u16(p + 32);  // WAVE_FORMAT_EXTENSIBLE: subformato
    } else if (!memcmp(&d[p], "data", 4)) {
      size_t start = p + 8, end = std::min(d.size(), start + sz);
      size_t bps = bits / 8, frame = bps * ch;
      for (size_t q = start; q + frame <= end; q += frame) {
        float v;
        if (fmt == 3 && bits == 32) { float x; memcpy(&x, &d[q], 4); v = x; }
        else if (fmt == 1 && bits == 16) v = (int16_t)u16(q) / 32768.0f;
        else if (fmt == 1 && bits == 24) v = (int32_t)(d[q] << 8 | d[q + 1] << 16 | (uint32_t)d[q + 2] << 24) / 2147483648.0f;
        else if (fmt == 1 && bits == 32) v = (int32_t)u32(q) / 2147483648.0f;
        else return false;
        out.push_back(v);  // so o primeiro canal
      }
      return true;
    }
    p += 8 + sz + (sz & 1);
  }
  return false;
}

static void writeWav(const char *path, const std::vector<float> &x) {
  FILE *f = fopen(path, "wb");
  if (!f) { perror(path); return; }
  uint32_t dataBytes = (uint32_t)(x.size() * 2), rate = (uint32_t)SR, byteRate = rate * 2;
  uint16_t fmt = 1, ch = 1, align = 2, bits = 16;
  uint32_t riff = 36 + dataBytes, fmtSize = 16;
  fwrite("RIFF", 1, 4, f); fwrite(&riff, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
  fwrite(&fmtSize, 4, 1, f); fwrite(&fmt, 2, 1, f); fwrite(&ch, 2, 1, f);
  fwrite(&rate, 4, 1, f); fwrite(&byteRate, 4, 1, f); fwrite(&align, 2, 1, f); fwrite(&bits, 2, 1, f);
  fwrite("data", 1, 4, f); fwrite(&dataBytes, 4, 1, f);
  for (float v : x) {
    v = std::max(-1.0f, std::min(1.0f, v));
    int16_t s = (int16_t)lrintf(v * 32767.0f);
    fwrite(&s, 2, 1, f);
  }
  fclose(f);
  printf("  escrito %s (%.1f s)\n", path, x.size() / SR);
}

// ---------------------------------------------------------------- FFT / espectro
typedef std::complex<double> cd;
static void fft(std::vector<cd> &a) {
  size_t n = a.size();
  for (size_t i = 1, j = 0; i < n; i++) {
    size_t bit = n >> 1;
    for (; j & bit; bit >>= 1) j ^= bit;
    j ^= bit;
    if (i < j) std::swap(a[i], a[j]);
  }
  for (size_t len = 2; len <= n; len <<= 1) {
    cd wl = std::polar(1.0, -2.0 * M_PI / len);
    for (size_t i = 0; i < n; i += len) {
      cd w = 1;
      for (size_t k = 0; k < len / 2; k++) {
        cd u = a[i + k], v = a[i + k + len / 2] * w;
        a[i + k] = u + v; a[i + k + len / 2] = u - v;
        w *= wl;
      }
    }
  }
}

struct Spectrum {
  std::vector<double> amp;  // amplitude de senoide estimada por bin
  double binHz;
  // nivel (dB) relativo a refAmp, maximo numa janela de +-2 Hz em torno de hz
  double levelDb(double hz, double refAmp) const {
    long c = lround(hz / binHz), w = (long)(2.0 / binHz) + 1;
    double m = 1e-12;
    for (long k = std::max(0L, c - w); k <= c + w && k < (long)amp.size(); k++) m = std::max(m, amp[k]);
    return 20.0 * log10(m / refAmp);
  }
};

static Spectrum analyze(const std::vector<float> &x, size_t N = 65536) {
  std::vector<cd> a(N);
  double sw = 0;
  size_t off = x.size() - N;
  for (size_t i = 0; i < N; i++) {
    double w = 0.5 - 0.5 * cos(2.0 * M_PI * i / (N - 1));
    a[i] = x[off + i] * w; sw += w;
  }
  fft(a);
  Spectrum s;
  s.binHz = SR / N;
  s.amp.resize(N / 2);
  for (size_t k = 0; k < N / 2; k++) s.amp[k] = 2.0 * std::abs(a[k]) / sw;
  return s;
}

// ---------------------------------------------------------------- testes
static bool g_ok = true;
static void check(bool c, const char *what) {
  if (!c) { g_ok = false; printf("    ** FALHOU: %s\n", what); }
}

template <typename T>
static void hilbertPhase(double hz, double &phaseDeg, double &gainDb) {
  HilbertT<T> h;
  const int total = (int)(2.5 * SR), N = 65536;
  cd ca = 0, cb = 0;
  for (int n = 0; n < total; n++) {
    T a, b;
    h.process((T)sin(2.0 * M_PI * hz * n / SR), a, b);
    int i = n - (total - N);
    if (i >= 0) {
      double w = 0.5 - 0.5 * cos(2.0 * M_PI * i / (N - 1));
      cd e = std::polar(1.0, -2.0 * M_PI * hz * n / SR);
      ca += w * (double)a * e; cb += w * (double)b * e;
    }
  }
  cd r = cb / ca;
  phaseDeg = std::arg(r) * 180.0 / M_PI;
  gainDb = 20.0 * log10(std::abs(r));
}

static void testHilbert() {
  printf("\n[1] Hilbert: defasagem entre os dois caminhos (ideal: 90 graus, 0 dB)\n");
  printf("      freq    fase(float)  ganho B/A(dB)\n");
  const double fr[] = {30, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 15000, 18000};
  for (double f : fr) {
    double p, g;
    hilbertPhase<float>(f, p, g);
    printf("  %7.0f Hz   %8.2f   %8.2f\n", f, p, g);
    if (f >= 100 && f <= 10000) check(fabs(fabs(p) - 90.0) < 3.0 && fabs(g) < 0.5, "quadratura fora de 90+-3 graus / 0,5 dB entre 100 Hz e 10 kHz");
  }

  // float de 32 bits vs double: os polos em 0,9945 podem amplificar o erro de arredondamento?
  HilbertT<float> hf; HilbertT<double> hd;
  uint32_t rng = 12345;
  double eA = 0, eB = 0, sA = 0, sB = 0;
  for (int n = 0; n < (int)(5 * SR); n++) {
    rng = rng * 1664525u + 1013904223u;
    float x = ((rng >> 8) / 8388608.0f - 1.0f) * 0.5f;
    float af, bf; double ad, bd;
    hf.process(x, af, bf); hd.process((double)x, ad, bd);
    eA += (af - ad) * (af - ad); eB += (bf - bd) * (bf - bd); sA += ad * ad; sB += bd * bd;
  }
  double errA = 10 * log10(eA / sA), errB = 10 * log10(eB / sB);
  printf("  erro float32 vs double com ruido branco: A %.1f dB, B %.1f dB (relativo ao sinal)\n", errA, errB);
  check(errA < -90 && errB < -90, "float32 com erro pior que -90 dB");
}

static std::vector<float> sine(double hz, double amp, double sec) {
  std::vector<float> x((size_t)(sec * SR));
  for (size_t n = 0; n < x.size(); n++) x[n] = (float)(amp * sin(2.0 * M_PI * hz * n / SR));
  return x;
}

static void testShifter() {
  printf("\n[2] Espectro de um seno de 1000 Hz (amp 0,5); 0 dB = mesma amplitude da entrada\n");
  printf("   modo   shift     @1200 Hz   @800 Hz   @1000 Hz\n");
  const char *names[] = {"Up", "Down", "Ring"};
  const double shifts[] = {200.0, -200.0};
  for (int m = 0; m < 3; m++) {
    for (double sh : shifts) {
      FreqShifter fs(SR);
      std::vector<float> in = sine(1000.0, 0.5, 3.0), out(in.size());
      for (size_t n = 0; n < in.size(); n++) out[n] = fs.process(in[n], (float)sh, (FreqShifter::Mode)m);
      Spectrum s = analyze(out);
      double l12 = s.levelDb(1200, 0.5), l8 = s.levelDb(800, 0.5), l10 = s.levelDb(1000, 0.5);
      printf("  %-5s %+6.0f Hz  %8.1f  %8.1f  %8.1f\n", names[m], sh, l12, l8, l10);
      if (m == 2) {
        check(fabs(l12) < 1.0 && fabs(l8) < 1.0, "Ring deveria ter as duas bandas laterais a 0 dB");
      } else {
        double wantUp = ((m == 0) == (sh > 0)) ? l12 : l8;   // banda que deve sobrar
        double image  = ((m == 0) == (sh > 0)) ? l8 : l12;   // banda que deve sumir
        check(fabs(wantUp) < 1.0, "banda desejada deveria estar a 0 dB");
        check(image < -30.0, "banda imagem deveria estar a menos de -30 dB");
      }
    }
  }
  printf("  (Up com shift>0 sobe, Down com shift>0 desce; invertem com shift<0)\n");
}

static void testPitch() {
  printf("\n[2b] Pitch shifter (DaisySP): seno de 1102,5 Hz, delay 2400 amostras; esperado = 1102,5*2^(st/12)\n");
  printf("   semitons   esperado    medido(pico)   nivel(dB)   nivel@esperado(dB)\n");
  const double st[] = {-12, -7, 0, 7, 12};
  for (double s : st) {
    PitchShifter ps;
    ps.init(SR);
    ps.setDelaySize(2400);
    ps.setTransposition((float)s);
    // 1102,5 Hz = 30 * 44100/1200: os dois taps (separados por 1200 amostras) ficam em fase.
    // Em outras frequencias os taps interferem e o nivel oscila com a frequencia (limite
    // conhecido deste algoritmo; com tom de 1000 Hz a linha central some a -60 dB).
    std::vector<float> in = sine(1102.5, 0.5, 3.0), out(in.size());
    for (size_t n = 0; n < in.size(); n++) out[n] = ps.process(in[n]);
    Spectrum sp = analyze(out);
    size_t pk = 1;
    for (size_t k = 1; k < sp.amp.size(); k++) if (sp.amp[k] > sp.amp[pk]) pk = k;
    double want = 1102.5 * pow(2.0, s / 12.0), got = pk * sp.binHz;
    double atWant = sp.levelDb(want, 0.5);
    printf("  %+6.0f     %8.1f    %8.1f      %7.1f      %7.1f\n", s, want, got, 20.0 * log10(sp.amp[pk] / 0.5), atWant);
    // o crossfade dos dois taps modula a amplitude e cria bandas laterais a cada f_mod; o pico
    // pode cair numa delas, entao conferimos que ha energia forte na frequencia esperada
    check(atWant > -3.0 && fabs(got - want) < 0.02 * want, "pitch shifter sem energia forte na frequencia esperada");
  }
}

static std::vector<float> synthInput() {
  std::vector<float> x((size_t)(8 * SR));
  for (size_t n = 0; n < x.size(); n++) {
    double t = n / SR, v = 0;
    for (int k = 1; k <= 40; k++) v += sin(2.0 * M_PI * 110.0 * k * t) / k;
    double env = 0.5 + 0.5 * sin(2.0 * M_PI * 1.5 * t);   // pulsa, para ouvir o efeito entrando
    x[n] = (float)(0.35 * v * env);
  }
  return x;
}

static std::vector<float> render(const std::vector<float> &in, FreqShifter::Mode mode,
                                 float fmin, float fmax, bool toggle,
                                 EngomeFx::Engine engine = EngomeFx::FreqShift) {
  EngomeFx fx(SR, mode, engine);
  fx.setRange(fmin, fmax, 3.0f);
  fx.setPitchRange(-12.0f, 12.0f);  // motor Pitch: pedal varre -12..+12 semitons
  fx.ctl.minK = 0.0f;   // fmin = fminLow
  fx.ctl.maxK = 1.0f;   // fmax = fmaxTop
  fx.ctl.wet = 1.0f;
  fx.ctl.inK = 1.0f / 3.0f;  // ganho de entrada 1
  fx.ctl.outK = 1.0f;
  std::vector<float> out(in.size());
  for (size_t i = 0; i + BLOCK <= in.size(); i += BLOCK) {
    double t = i / SR;
    fx.ctl.pedal = (float)(0.5 - 0.5 * cos(2.0 * M_PI * t / 8.0));
    if (toggle) fx.ctl.fxOn = !(i > in.size() * 0.4 && i < in.size() * 0.6);
    fx.process(&in[i], &out[i], BLOCK);
  }
  return out;
}

int main(int argc, char **argv) {
  const char *inPath = nullptr;
  float fmin = -100, fmax = 800;
  bool toggle = false;
  for (int i = 1; i < argc; i++) {
    if (!strcmp(argv[i], "--fmin") && i + 1 < argc) fmin = (float)atof(argv[++i]);
    else if (!strcmp(argv[i], "--fmax") && i + 1 < argc) fmax = (float)atof(argv[++i]);
    else if (!strcmp(argv[i], "--toggle")) toggle = true;
    else inPath = argv[i];
  }

  testHilbert();
  testShifter();
  testPitch();

  printf("\n[3] Renderizando WAVs (fmin %.0f Hz, fmax %.0f Hz%s)\n", fmin, fmax, toggle ? ", com bypass 40%-60%" : "");
  std::vector<float> in;
  if (inPath) {
    int rate = 0;
    if (!readWav(inPath, in, rate)) { fprintf(stderr, "nao consegui ler %s\n", inPath); return 2; }
    if (rate != 44100) printf("  AVISO: %s esta em %d Hz; o teste assume 44100 (o som ficara com outra afinacao)\n", inPath, rate);
  } else {
    in = synthInput();
  }
  writeWav("out_in.wav", in);
  writeWav("out_up.wav", render(in, FreqShifter::Up, fmin, fmax, toggle));
  writeWav("out_down.wav", render(in, FreqShifter::Down, fmin, fmax, toggle));
  writeWav("out_ring.wav", render(in, FreqShifter::Ring, fmin, fmax, toggle));
  writeWav("out_pitch.wav", render(in, FreqShifter::Ring, fmin, fmax, toggle, EngomeFx::Pitch));

  printf("\n%s\n", g_ok ? "TODAS AS VERIFICACOES PASSARAM" : "HOUVE FALHAS (veja acima)");
  return g_ok ? 0 : 1;
}
