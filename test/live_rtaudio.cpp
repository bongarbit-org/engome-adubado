// Teste em tempo real no Mac: microfone -> EngomeFx (o mesmo engome_fx.h do ESP32) -> saida.
// Usa RtAudio 6.x (brew install rtaudio). USE FONES: com alto-falante o microfone realimenta.
//
//   g++ -O2 -std=c++17 -Wall live_rtaudio.cpp $(pkg-config --cflags --libs rtaudio) -o out/live_rtaudio
//   ./live_rtaudio --list              # lista os dispositivos de audio
//   ./live_rtaudio                     # mic e saida padrao do sistema
//   ./live_rtaudio --in 3 --out 5 --buffer 64 --mode up
//
// Opcoes: --in ID, --out ID (ids do --list), --buffer N (quadros, padrao 128),
//         --mode up|down|ring|pitch (padrao ring; pitch = DaisySP, pedal varre -12..+12 semitons), --fmin Hz (<=0, padrao -100), --fmax Hz (padrao 800)
//
// Teclas (os pares sao - / +, em passos de 0,05 ou 5%):
//   1 2  pedal         3 4  fmin (pot)     5 6  fmax (pot)
//   7 8  wet           9 0  ganho entrada  - =  nivel de saida
//   espaco  liga/desliga efeito (crossfade de 10 ms)      m  troca o modo (Up/Down/Ring)
//   s  varredura automatica do pedal (triangulo de 6 s)   q ou ESC  sai
//
// O primeiro uso pede permissao de microfone para o Terminal (ou para o VS Code, se rodar de la).
#include "../firmware/engome_adubado/engome_fx.h"

#include <RtAudio.h>
#include <poll.h>
#include <signal.h>
#include <termios.h>
#include <unistd.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

using namespace engome;

static EngomeFx *g_fx = nullptr;
static std::atomic<int> g_xruns{0}, g_calls{0};
static std::atomic<float> g_inPeak{0}, g_outPeak{0};

// ---------------------------------------------------------------- callback de audio
static int audioCb(void *outBuf, void *inBuf, unsigned nFrames, double, RtAudioStreamStatus status, void *) {
  static float mono[8192], y[8192];
  float *out = (float *)outBuf;
  const float *in = (const float *)inBuf;
  g_calls++;
  if (status) g_xruns++;
  if (nFrames > 8192) nFrames = 8192;

  float pi = 0, po = 0;
  for (unsigned i = 0; i < nFrames; i++) { mono[i] = in[i]; pi = std::max(pi, fabsf(in[i])); }
  g_fx->process(mono, y, (int)nFrames);
  for (unsigned i = 0; i < nFrames; i++) {
    out[2 * i] = out[2 * i + 1] = y[i];
    po = std::max(po, fabsf(y[i]));
  }
  if (pi > g_inPeak) g_inPeak = pi;
  if (po > g_outPeak) g_outPeak = po;
  return 0;
}

// ---------------------------------------------------------------- terminal
static termios g_old;
static bool g_raw = false;
static void restoreTerm() { if (g_raw) tcsetattr(STDIN_FILENO, TCSANOW, &g_old); g_raw = false; }
static void onSigint(int) { restoreTerm(); _exit(0); }
static void rawTerm() {
  if (!isatty(STDIN_FILENO)) return;
  tcgetattr(STDIN_FILENO, &g_old);
  termios t = g_old;
  t.c_lflag &= ~(ICANON | ECHO);
  t.c_cc[VMIN] = 0; t.c_cc[VTIME] = 0;
  tcsetattr(STDIN_FILENO, TCSANOW, &t);
  g_raw = true;
  atexit(restoreTerm);
  signal(SIGINT, onSigint);
}

static float clamp01(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }

static void listDevices(RtAudio &rt) {
  unsigned defIn = rt.getDefaultInputDevice(), defOut = rt.getDefaultOutputDevice();
  for (unsigned id : rt.getDeviceIds()) {
    RtAudio::DeviceInfo d = rt.getDeviceInfo(id);
    printf("  id %-4u in %-2u out %-2u  %6u Hz  %s%s%s\n", id, d.inputChannels, d.outputChannels,
           d.preferredSampleRate, d.name.c_str(), id == defIn ? "  [entrada padrao]" : "",
           id == defOut ? "  [saida padrao]" : "");
  }
}

int main(int argc, char **argv) {
  bool list = false;
  long inId = -1, outId = -1;
  unsigned buffer = 128;
  float fmin = -100, fmax = 800;
  FreqShifter::Mode mode = FreqShifter::Ring;
  EngomeFx::Engine engine = EngomeFx::FreqShift;
  for (int i = 1; i < argc; i++) {
    std::string a = argv[i];
    bool more = i + 1 < argc;
    if (a == "--list") list = true;
    else if (a == "--in" && more) inId = atol(argv[++i]);
    else if (a == "--out" && more) outId = atol(argv[++i]);
    else if (a == "--buffer" && more) buffer = (unsigned)atoi(argv[++i]);
    else if (a == "--fmin" && more) fmin = (float)atof(argv[++i]);
    else if (a == "--fmax" && more) fmax = (float)atof(argv[++i]);
    else if (a == "--mode" && more) {
      std::string m = argv[++i];
      if (m == "pitch") engine = EngomeFx::Pitch;
      mode = m == "up" ? FreqShifter::Up : m == "down" ? FreqShifter::Down : FreqShifter::Ring;
    } else { fprintf(stderr, "opcao desconhecida: %s (veja o topo do arquivo)\n", a.c_str()); return 2; }
  }

  RtAudio rt;
  rt.setErrorCallback([](RtAudioErrorType, const std::string &msg) { fprintf(stderr, "RtAudio: %s\n", msg.c_str()); });
  if (list) { listDevices(rt); return 0; }

  RtAudio::StreamParameters ip, op;
  ip.deviceId = inId >= 0 ? (unsigned)inId : rt.getDefaultInputDevice();
  op.deviceId = outId >= 0 ? (unsigned)outId : rt.getDefaultOutputDevice();
  ip.nChannels = 1; ip.firstChannel = 0;   // microfone mono: canal 0
  op.nChannels = 2; op.firstChannel = 0;
  if (ip.deviceId == 0 || op.deviceId == 0) { fprintf(stderr, "sem dispositivo de audio padrao; use --list\n"); return 1; }

  EngomeFx fx(44100.0f, mode, engine);
  fx.setRange(fmin, fmax, 3.0f);
  fx.setPitchRange(-12.0f, 12.0f);
  fx.ctl.minK = 0.0f; fx.ctl.maxK = 1.0f;     // pots de faixa no maximo: fmin..fmax = --fmin..--fmax
  g_fx = &fx;

  RtAudio::StreamOptions opt;
  opt.flags = RTAUDIO_MINIMIZE_LATENCY;
  if (rt.openStream(&op, &ip, RTAUDIO_FLOAT32, 44100, &buffer, &audioCb, nullptr, &opt) != RTAUDIO_NO_ERROR) return 1;
  if (rt.startStream() != RTAUDIO_NO_ERROR) return 1;

  printf("Entrada: %s | Saida: %s | 44100 Hz, buffer %u (%.1f ms)\n",
         rt.getDeviceInfo(ip.deviceId).name.c_str(), rt.getDeviceInfo(op.deviceId).name.c_str(),
         buffer, 1000.0 * buffer / 44100.0);
  printf("USE FONES. Teclas: 1/2 pedal  3/4 fmin  5/6 fmax  7/8 wet  9/0 ganho in  -/= saida\n"
         "        espaco efeito on/off  m modo  s varredura do pedal  q sair\n\n");

  float pedal = 0, minK = 0.0f, maxK = 1.0f, wet = 1.0f, inK = 1.0f / 3.0f, outK = 0.2f;
  bool sweep = false, fxOn = true;
  const char *modeNames[] = {"Up  ", "Down", "Ring"};
  int modeIdx = (int)mode;
  rawTerm();
  auto t0 = std::chrono::steady_clock::now();
  const float step = 0.05f;
  bool quit = false;

  while (!quit) {
    pollfd pfd = {STDIN_FILENO, POLLIN, 0};
    while (g_raw && poll(&pfd, 1, 0) > 0) {
      char c;
      if (read(STDIN_FILENO, &c, 1) != 1) break;
      switch (c) {
        case '1': pedal = clamp01(pedal - step); sweep = false; break;
        case '2': pedal = clamp01(pedal + step); sweep = false; break;
        case '3': minK = clamp01(minK - step); break;
        case '4': minK = clamp01(minK + step); break;
        case '5': maxK = clamp01(maxK - step); break;
        case '6': maxK = clamp01(maxK + step); break;
        case '7': wet = clamp01(wet - step); break;
        case '8': wet = clamp01(wet + step); break;
        case '9': inK = clamp01(inK - step); break;
        case '0': inK = clamp01(inK + step); break;
        case '-': outK = clamp01(outK - step); break;
        case '=': case '+': outK = clamp01(outK + step); break;
        case ' ': fxOn = !fxOn; break;
        case 'm': modeIdx = (modeIdx + 1) % 3; fx.setMode((FreqShifter::Mode)modeIdx); break;
        case 's': sweep = !sweep; break;
        case 'q': case 27: quit = true; break;
      }
    }
    if (sweep) {
      double t = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
      pedal = (float)(0.5 - 0.5 * cos(2.0 * M_PI * t / 6.0));
    }
    fx.ctl.pedal = pedal; fx.ctl.minK = minK; fx.ctl.maxK = maxK;
    fx.ctl.wet = wet; fx.ctl.inK = inK; fx.ctl.outK = outK; fx.ctl.fxOn = fxOn;

    float pi = g_inPeak.exchange(0), po = g_outPeak.exchange(0);
    printf("\r%s %s  pedal %.2f  %7.1f Hz  fmin %.2f fmax %.2f  wet %.2f  in x%.2f  out %.2f  | pico in %4.2f out %4.2f%s  xruns %d  blocos %d   ",
           modeNames[modeIdx], fxOn ? "FX " : "BYP", pedal, fx.lastHz(), minK, maxK, wet, inK * 3.0f, outK,
           pi, po, po >= 0.99f ? " CLIP" : "     ", g_xruns.load(), g_calls.load());
    fflush(stdout);
    usleep(50000);
    if (!g_raw) { sleep(5); break; }  // sem terminal interativo: roda 5 s e sai
  }

  printf("\n");
  rt.stopStream();
  if (rt.isStreamOpen()) rt.closeStream();
  return 0;
}
