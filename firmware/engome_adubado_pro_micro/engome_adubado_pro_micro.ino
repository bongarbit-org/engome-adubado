/*
  Engome Adubado: controlador MIDI USB (Arduino Pro Micro, ATmega32U4)

  Lê três potenciômetros, um pedal de expressão (P10) e um botão com LED, e
  manda Control Change pela USB para a Bela (patch de Pure Data em
  puredata/engome_adubado/_main.pd, neste repositório).

  Bibliotecas: MIDIUSB e Bounce2 (Gerenciador de Bibliotecas da Arduino IDE).
  Placa: Arduino Leonardo ou SparkFun Pro Micro 5V/16MHz.

  Ligações (as da prancha "Engome Adubado, circuito de controle: Pro Micro",
  Figura 72 da tese em 20/12/2026):
    A3  potenciômetro DRY/WET   -> CC 13
    A2  potenciômetro GRAVES    -> CC 11  (fmin, -100 a 0 Hz no patch)
    A1  potenciômetro AGUDOS    -> CC 12  (fmax, 0 a 800 Hz no patch)
    A0  pedal de expressão, P10 fêmea estéreo     -> CC 10
          anel = cursor (A0), ponta = +5 V, corpo = GND
    D15 botão para GND, com pull-up interno, sem resistor -> CC 14
          127 = efeito ligado, 0 = som direto (o sel 0 127 do patch)
    D14 LED, com resistor de 220 ohms, para GND: acende com o efeito ligado
  Potenciômetros de 5 k ohms lineares: cursor no pino analógico, o lado de
  cima no 5 V e o de baixo no GND.
  Tudo vai pela USB, no canal MIDI 1, que também alimenta a placa.

  Só manda mensagem quando o valor muda: o EMA tira o ruído do conversor, e a
  histerese impede que um valor parado na fronteira entre dois degraus fique
  oscilando.
*/

#include <MIDIUSB.h>
#include <Bounce2.h>

// ---------- pinos ----------
const byte PINO_DRYWET = A3;
const byte PINO_GRAVES = A2;
const byte PINO_AGUDOS = A1;
const byte PINO_PEDAL  = A0;
const byte PINO_BOTAO  = 15;
const byte PINO_LED    = 14;

// ---------- MIDI ----------
// No MIDIUSB o canal vai de 0 a 15: 0 é o canal 1, o que o patch lê (ctlin N 1).
const byte CANAL_MIDI = 0;
const byte CC_PEDAL  = 10;
const byte CC_GRAVES = 11;
const byte CC_AGUDOS = 12;
const byte CC_DRYWET = 13;
const byte CC_LIGA   = 14;

// ---------- filtro e histerese ----------
// EMA: y = y + alfa * (x - y). Quanto menor o alfa, mais suave e mais lento.
// Pedal com alfa maior, para acompanhar o pé sem atraso perceptível.
const float ALFA_POT   = 0.10;
const float ALFA_PEDAL = 0.25;
// Em unidades do conversor (0 a 1023; um degrau de CC vale cerca de 8).
// O valor só é aceito depois de se afastar do último enviado por mais que isto.
const float HISTERESE = 6.0;
// Intervalo de leitura dos potenciômetros, em ms.
const unsigned long INTERVALO_LEITURA = 5;

struct Controle {
  byte pino;
  byte cc;
  float alfa;
  float filtrado;      // saída do EMA, em 0 a 1023
  float enviado;       // valor filtrado no último envio
  int ultimoCC;        // último valor de CC enviado, -1 se nenhum
};

Controle controles[] = {
  { PINO_DRYWET, CC_DRYWET, ALFA_POT,   0, 0, -1 },
  { PINO_GRAVES, CC_GRAVES, ALFA_POT,   0, 0, -1 },
  { PINO_AGUDOS, CC_AGUDOS, ALFA_POT,   0, 0, -1 },
  { PINO_PEDAL,  CC_PEDAL,  ALFA_PEDAL, 0, 0, -1 },
};
const byte N_CONTROLES = sizeof(controles) / sizeof(controles[0]);

Bounce botao = Bounce();
bool efeitoLigado = true;
unsigned long ultimaLeitura = 0;

void enviaCC(byte cc, byte valor) {
  midiEventPacket_t evento = { 0x0B, (byte)(0xB0 | CANAL_MIDI), cc, valor };
  MidiUSB.sendMIDI(evento);
  MidiUSB.flush();
}

byte paraCC(float v) {
  int cc = (int)(v * 127.0 / 1023.0 + 0.5);
  return (byte)constrain(cc, 0, 127);
}

void enviaEstadoDoEfeito() {
  enviaCC(CC_LIGA, efeitoLigado ? 127 : 0);
  digitalWrite(PINO_LED, efeitoLigado ? HIGH : LOW);
}

void setup() {
  pinMode(PINO_LED, OUTPUT);
  botao.attach(PINO_BOTAO, INPUT_PULLUP);
  botao.interval(10);

  // Parte do valor real, para o EMA não subir do zero ao ligar.
  for (byte i = 0; i < N_CONTROLES; i++) {
    float v = analogRead(controles[i].pino);
    controles[i].filtrado = v;
    controles[i].enviado = v;
  }

  // Dá tempo da Bela enumerar o dispositivo USB e manda o estado inicial,
  // para o patch começar sincronizado com as posições dos potenciômetros.
  delay(1500);
  for (byte i = 0; i < N_CONTROLES; i++) {
    controles[i].ultimoCC = paraCC(controles[i].filtrado);
    enviaCC(controles[i].cc, controles[i].ultimoCC);
  }
  enviaEstadoDoEfeito();
}

void loop() {
  // Botão: cada aperto alterna ligado e desligado.
  botao.update();
  if (botao.fell()) {
    efeitoLigado = !efeitoLigado;
    enviaEstadoDoEfeito();
  }

  // Potenciômetros e pedal.
  unsigned long agora = millis();
  if (agora - ultimaLeitura >= INTERVALO_LEITURA) {
    ultimaLeitura = agora;
    for (byte i = 0; i < N_CONTROLES; i++) {
      Controle &c = controles[i];
      float bruto = analogRead(c.pino);
      c.filtrado += c.alfa * (bruto - c.filtrado);

      // Nas pontas do curso a histerese não vale, para o CC chegar a 0 e a 127.
      bool nasPontas = (c.filtrado < 3.0 || c.filtrado > 1020.0);
      if (fabs(c.filtrado - c.enviado) >= HISTERESE || nasPontas) {
        byte novo = paraCC(c.filtrado);
        if (novo != c.ultimoCC) {
          enviaCC(c.cc, novo);
          c.ultimoCC = novo;
        }
        c.enviado = c.filtrado;
      }
    }
  }
}
