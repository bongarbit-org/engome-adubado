# Engome Adubado

Um engome, tambor da Nação Xambá, com microfone por dentro e um efeito de **modulação em anel** controlado por um pedal e por uma cabaça. Toca sem computador.

![Thúlio Xambá com o Engome Adubado](docs/fotos/thulio-xamba-com-o-engome-adubado.jpg)
*Thúlio Xambá com o Engome Adubado (07/06/2025)*

## Como funciona

O tambor é tocado com as mãos, como sempre. Uma cápsula capta a pele por dentro, e uma placa Bela processa o som num patch de Pure
Data. O pedal leva o som para o grave ou para o agudo.

```
cápsula no tambor ──► Bela (Pure Data) ──► P10 (mesa ou caixa) ou amplificador e voice coil
                        ▲
                        └── MIDI por USB ── Arduino Pro Micro na cabaça ◄── potenciômetros, botão e pedal
```

![Diagrama de blocos](docs/desenhos/diagrama-de-blocos.png)

### O efeito

O patch parte de um exemplo de deslocador de frequência (*frequency shifter*) do Pure Data, com `hilbert~` e `complex-mod~`. Como ele
**soma as duas saídas** do `complex-mod~`, o resultado é uma modulação em anel: cada frequência do tambor aparece deslocada
para cima e para baixo ao mesmo tempo, e não só para um lado. É esse o som do instrumento.

## Como tocar

| Controle | O que faz |
|---|---|
| Pedal | varre a frequência do efeito, do limite grave ao agudo |
| Potenciômetro de cima (dry/wet) | mistura o som natural com o som com efeito |
| Potenciômetro de baixo, à esquerda | limite grave, de −100 a 0 Hz |
| Potenciômetro de baixo, à direita | limite agudo, de 0 a 800 Hz |
| Botão com LED | liga o efeito ou devolve um engome simples, só microfonado |

![Painel da cabaça](docs/desenhos/painel-da-cabaca.png)

## Medidas

| Parte | Medida |
|---|---|
| Altura do tambor | 63 cm |
| Diâmetro da pele | 35 cm |
| Diâmetro da arquilha | 38 cm |
| Diâmetro da base | 30 cm |
| Esticadores de afinação | vergalhão de obra de 5/16" (8 mm) |
| Cabaça de controle | 19 × 13 × 8 cm (altura, largura e profundidade) |

## Materiais

| Item | Observação |
|---|---|
| Engome melê-ancó | corpo de macaíba, afinado por esticadores de vergalhão |
| Cápsula de microfone para SM58, genérica | custou menos de R$ 50; fica a 1 cm da pele, fora do centro |
| Haste de madeira, 2 cantoneiras, lacre e EVA de 1 cm | prendem a cápsula sem furar o corpo |
| Piezo e esponja de maquiagem | opcionais: para um futuro disparador de samples |
| Placa Bela | entrada e saída de áudio |
| Placa de ilha, 2 conectores P10 e 1 XLR | a placa só segura as peças, sobre a Bela |
| 3 potenciômetros na placa | nas entradas analógicas 0, 1 e 2 da Bela; ainda sem função no patch |
| 2 plugues P2 (3,5 mm) | soldados por fios aos conectores; o da entrada é estéreo |
| 2 rabichos de áudio da Bela | P2 fêmea para KK |
| 2 ripas de madeira resistente e cantoneiras | prendem a placa no bojo |
| Cabaça pequena com tampo de compensado | base dos controles |
| Arduino Pro Micro (ATmega32U4, 5 V, 16 MHz) | dentro da cabaça |
| 3 potenciômetros lineares de 5 kΩ | na cabaça |
| Botão R16-503 com LED vermelho e resistor de 220 Ω | |
| Pedal de expressão Nektar NX-P | [circuito e mecânica](docs/pedal_expressao/README.md) |
| Amplificador Adafruit MAX9744 e voice coil | opcionais |

## Montagem

**Cápsula.** A haste de madeira atravessa o bojo por dentro, presa por duas cantoneiras. A cápsula vai presa nela por um lacre,
sobre o EVA de 1 cm, a 1 cm da pele e fora do centro. O corpo não foi furado, porque na época não sabíamos se podíamos furar. Como o engome,
diferente do ilu, não tem pele de resposta, o cabo sai pelo vão de baixo e se liga à placa por um conector P10. O sinal vai direto para a Bela, sem pré-amplificador.

![Cápsula dentro do tambor](docs/fotos/capsula-dentro-do-tambor.jpg)

**Piezo.** Há também um piezo preso à pele com uma esponja de maquiagem, para um futuro disparador de samples. Ele ainda não tem essa função.

**Placa.** A primeira estrutura, um quadro de ripas de pinus de 1 × 1 cm, quebrou no transporte. Thúlio Xambá fez outra, com
duas ripas de madeira reaproveitada mais resistente. Use a segunda.

![As duas estruturas](docs/fotos/estruturas-da-placa.jpg)
*(a) a primeira estrutura; (b) a de Thúlio Xambá*

### Ligações da placa

![Ligações da placa: áudio e potenciômetros de ganho](docs/desenhos/placa-de-audio.png)

A placa de ilha é só a estrutura mecânica que segura os conectores e os potenciômetros: o som não passa por trilhas dela. Os conectores são soldados por fios a
plugues P2 (3,5 mm), que se encaixam nos rabichos da Bela, cabos com P2 fêmea de um lado e conector KK do outro.

- **Entrada:** o P10 (canal 2) e o XLR (canal 1) entram em **canais separados** da Bela, por um só plugue P2 estéreo. O XLR está ligado como som desbalanceado. A cápsula entra pelo P10,
  com um cabo P10.
- **Saída:** um canal de saída da Bela vai para o P10 de saída.
- **Ganhos:** três potenciômetros estão ligados às entradas analógicas 0, 1 e 2 da Bela, para controlar os ganhos de entrada e de saída. O patch
  ainda não lê esses pinos.

No patch, os dois canais de entrada são somados e passam pelo mesmo efeito. Os ganhos são valores fixos: o P10 é multiplicado por
3, o XLR entra sem ganho, e a saída é multiplicada por 0,2.

O P10 de entrada e o de saída são iguais. **Etiquete os dois**: já aconteceu de serem ligados trocados.

## Circuito da cabaça

![Circuito da cabaça](docs/desenhos/circuito-da-cabaca.png)

| Pino | Controle | MIDI (canal 1) | No patch |
|---|---|---|---|
| A3 | Potenciômetro dry/wet (o de cima) | CC 13 | mistura entre som seco e efeito |
| A2 | Potenciômetro graves (embaixo, à esquerda) | CC 11 | fmin, de −100 a 0 Hz |
| A1 | Potenciômetro agudos (embaixo, à direita) | CC 12 | fmax, de 0 a 800 Hz |
| A0 | Pedal de expressão no P10 estéreo: anel = cursor, ponta = +5 V, corpo = GND | CC 10 | deslocamento de frequência |
| D15 | Botão para GND, com pull-up interno | CC 14 | 127 liga o efeito, 0 passa o som direto |
| D14 | LED, com resistor de 220 Ω para GND | — | acende com o efeito ligado |

Cada potenciômetro tem o cursor no pino analógico, um lado no 5 V e o outro no GND. A USB leva o MIDI e alimenta a placa.

## Programas

- **Bela:** crie um projeto e envie os arquivos de [`puredata/engome_adubado/`](puredata/engome_adubado/). O principal é o `_main.pd`.
- **Cabaça:** [`firmware/engome_adubado_pro_micro/`](firmware/engome_adubado_pro_micro/), com as bibliotecas MIDIUSB e Bounce2:

```
arduino-cli compile --fqbn arduino:avr:leonardo firmware/engome_adubado_pro_micro
```

Este é o firmware que está na cabaça, testado no instrumento.

## No palco

- Combine o volume antes: o grave é forte e já desligou a caixa de som de um show.
- Com um looper junto, o instrumento pode sobrecarregar e travar.
- O ruído depende da energia do local. Num lugar sem aterramento, o cabo de áudio chegou a dar choque: confira o aterramento antes de ligar.

## Versão experimental

O ramo [`dev`](../../tree/dev) guarda uma versão com ESP32-S3, mais barata que a Bela. Ela ainda não foi construída.

## Quem fez

| O quê | Quem |
|---|---|
| Ideia e nome | Thúlio Xambá |
| Controles em volta do tambor | desenho coletivo do Grupo Ori |
| Funções dos potenciômetros | pensadas em conjunto com o Grupo Ori |
| Mistura dry/wet, botão que desliga o efeito e base de cabaça | Thúlio Xambá |
| Estrutura atual da placa | Thúlio Xambá |
| Efeito, eletrônica e programação | João Tragtenberg |

![O Engome Adubado](docs/fotos/engome-adubado.jpg)
*O tambor, a cabaça de controle e o pedal (20/06/2025)*

## Licença

Licença própria do Bongarbit, em [LICENSE](LICENSE). O instrumento nasceu dos conhecimentos do Quilombo Urbano da Xambá.
Quer usar ou se inspirar nele? Fale com a gente. Se ele te trouxer ganho financeiro, contribua com uma parte para o
Centro de Arte e Cultura Grupo Bongar - Guitinho da Xambá, em Olinda/PE.
