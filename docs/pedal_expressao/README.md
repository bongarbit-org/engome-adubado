# Pedal de expressão

Circuito interno do pedal de expressão, levantado a partir da fiação existente,
e a mecânica que leva o movimento do pedal até o potenciômetro.

![Esquemático do pedal de expressão](pedal_expressao.svg)

## Conector P10 estéreo (TRS)

| Contato | Na cabaça | No pedal |
|---|---|---|
| T (tip) | +5 V | Pino 3 do RV2 (chave na posição A) |
| R (ring) | Entrada analógica do Arduino Pro Micro (versão 5 V) | Cursor do RV2 via R1 (chave na posição A) |
| S (sleeve) | GND | Tampa de baixo (chapa de ferro) e RV1 |

No Pure Data o pedal chega como `ctlin 10` (MIDI CC 10).

## Componentes

| Ref. | Valor | Função |
|---|---|---|
| RV1 | B50K (linear) | Ajuste no knob. Ligado como resistor variável de 0 a 50 kΩ para o terra |
| RV2 | B12k77 (linear, 12,77 kΩ) | Gesto do pé. Eixo movido pela alavanca do pedal (peças de plástico, provavelmente ABS) |
| R1 | 560 Ω | Em série com o cursor do RV2 |
| SW1 | Chave DPDT | Inverte T e R |
| J1 | P10 estéreo (TRS) | Conector do pedal |

Os pinos dos pots são numerados olhando o eixo de frente, com os terminais para
baixo: 1 = esquerda, 2 = centro, 3 = direita.

## Fiação

- **Fio vermelho:** pino 1 do RV1 → pino 1 do RV2.
- **Fio preto (RV1):** pinos 2 e 3 do RV1 → tampa de ferro do pedal → S do P10.
- **Fio preto (RV2, pino 3):** → SW1 → T (posição A) ou R (posição B).
- **Fio preto (RV2, pino 2):** cursor → R1 (560 Ω) → SW1 → R (posição A) ou T (posição B).

## Funcionamento

### Posição A da chave (a certa para a cabaça)

O RV2 e o RV1 formam um divisor de tensão entre +5 V e GND. O cursor do RV2 vai
para o ADC através do R1. Como a entrada do ADC quase não puxa corrente, o R1 não
altera a leitura.

```
V_ADC = 5 V × (R_aj + R_pé) / (R_aj + 12,77 kΩ)
```

- `R_aj`: resistência do RV1 entre os pinos 1 e 2 (de 0 a 50 kΩ, conforme o knob)
- `R_pé`: resistência do RV2 entre os pinos 1 e 2 (de 0 a 12,77 kΩ, conforme o pé)

O máximo é sempre 5 V. O knob do RV1 só sobe o **mínimo** do curso:

| R_aj (knob) | Faixa no ADC | Leitura do Pro Micro (10 bits, ref. 5 V) |
|---|---|---|
| 0 | 0 a 5 V | 0 a 1023 |
| 5 kΩ | 1,41 a 5 V | ≈ 288 a 1023 |
| 12,77 kΩ | 2,50 a 5 V | ≈ 512 a 1023 |
| 25 kΩ | 3,31 a 5 V | ≈ 677 a 1023 |
| 50 kΩ | 3,98 a 5 V | ≈ 815 a 1023 |

A maior parte do efeito do knob está no começo do giro. Para usar o curso inteiro
do pedal, deixe o RV1 em zero. Num pot comum, isso é todo anti-horário, mas confirme
com um multímetro entre o fio vermelho e o terra.

### Posição B da chave

Os papéis se invertem: o +5 V do T entra pelo R1 no cursor, e o pino 3 vai para
o R (ADC). Essa posição serve para equipamentos em que o tip é o sinal e o ring é
a referência. **Na cabaça ela não funciona direito:** com o RV1 em zero, a tensão
sobe muito rápido no começo do curso (3,48 V a 10 % do curso, 4,60 V na metade,
4,79 V no fim). Com o RV1 no máximo, a leitura fica parada perto de 5 V.

Nessa posição, o R1 limita a corrente a cerca de 9 mA quando o cursor chega ao
pino 1 com o RV1 em zero. Sem ele, o +5 V iria direto para o terra. Esta é
provavelmente a razão do resistor estar ali (dedução a partir do circuito).

## Pontos não verificados

Este documento descreve a fiação como ela foi relatada; nada foi medido. Para
confirmar no próprio pedal:

- **Valor do RV2:** "B12k77" foi lido como pot linear de 12,77 kΩ (talvez um valor
  medido). Com o RV1 em zero, o valor exato não muda a leitura, só a corrente.
- **Ligação interna do SW1:** sabe-se só que ele troca T e R. Qual posição física
  da alavanca corresponde à posição A precisa ser testado (com multímetro entre T e
  o pino 3 do RV2).
- **Sentido do pedal:** que movimento do pé leva o cursor do RV2 para o pino 3
  (tensão máxima) depende da mecânica da alavanca.

## Mecânica: do pedal ao RV2

![Interior do pedal com as peças identificadas](foto_interior_anotada.jpg)

![Desenho técnico da manivela](manivela.svg)

O que dá para ver na foto ([foto_interior.jpg](foto_interior.jpg), pedal aberto por
baixo, com a tampa de ferro levantada):

- O RV2 fica preso por porca num suporte de plástico, com o eixo deitado,
  atravessado no pedal.
- No eixo há uma **manivela** de plástico preto: um cubo em volta do eixo, um braço
  chato e um **pino** paralelo ao eixo, a cerca de 12 mm do centro.
- A manivela fica sobre a **parte móvel do pedal**, que aparece num vão retangular do
  piso da carcaça. Quando o pedal sobe e desce, essa parte move o pino; a manivela gira e
  leva o eixo do RV2 junto.
- **Como essa parte encaixa no pino não aparece na foto**, e por isso o desenho não
  mostra o encaixe. Pode ser um garfo, uma fenda ou um ressalto que empurra o pino.

O desenho mostra só o que se vê na foto. O que ainda é incerto está aqui, e não nele.

### Medidas estimadas

Medidas tiradas da foto, usando o próprio RV2 como régua: corpo Ø16 mm e eixo
Ø6 mm, típicos de um pot de 16 mm. A perspectiva foi corrigida a olho, então conte
com uns ±15 %: as cotas do desenho levam "≈" por isso. No conjunto, a posição do piso
e da parte móvel em relação ao eixo também é aproximada. Não há parafuso visível
prendendo a manivela no eixo.

| Item | Medida estimada |
|---|---|
| Furo do cubo (eixo do RV2) | Ø6 |
| Cubo | Ø10,5 × 8 de comprimento |
| Braço | 6 de largura × 3 de espessura, 23 do centro do eixo até a ponta |
| Centro do eixo → centro do pino | 12 |
| Pino | Ø5,5, saindo 5 do braço (lado da ponta do eixo) |
| Do outro lado do braço, no pino | ressalto Ø7,5 × 1,5 e toco Ø3 × 2 |

A ponta do braço, além do pino, parece irregular na foto. Pode ter quebrado ou sido
consertada com cola.

### Para fechar o desenho

Com um paquímetro e o pedal aberto:

1. Distância entre o centro do eixo do RV2 e o centro do pino.
2. Diâmetro do pino e quanto ele sai de cada lado do braço.
3. Largura, espessura e comprimento total do braço.
4. Diâmetro e comprimento do cubo. Tipo de eixo do RV2 (recartilhado, com chato em
   D ou liso) e como a manivela se prende (pressão, cola ou parafuso).
5. Ângulo que a manivela gira do calcanhar à ponta. Marque a posição do braço nos
   dois extremos do pedal.
6. Uma foto, pelo vão da parte móvel ou com o pedal desmontado, da peça que encaixa no pino.

As medidas ficam no bloco `MEDIDAS` no começo de [manivela.py](manivela.py): troque os
valores e rode de novo.

O item 5 também importa para a parte elétrica. Um pot gira uns 300°, e se a
manivela gira só uma parte disso, a leitura no Pro Micro cobre só uma parte de 0 a
5 V, mesmo com o RV1 em zero. O código precisa então calibrar o mínimo e o máximo
reais.

## Ligar o pedal direto no ESP32-S3

O mesmo pedal funciona no GPIO 4 do ESP32-S3 (ver o [README principal](../../README.md)),
desde que o T receba **3V3 e não 5 V**: os pinos do ESP32-S3 não toleram 5 V. A
leitura é proporcional, então a curva é a mesma, só que de 0 a 3,3 V. O firmware
considera o meio do curso como 0 Hz de deslocamento. Se o RV1 não estiver em zero,
o mínimo sobe e esse ponto deixa de ficar no meio físico do pedal.

## Regerar os desenhos

```
pip install schemdraw matplotlib
python docs/pedal_expressao/pedal_expressao.py   # esquemático elétrico
python docs/pedal_expressao/manivela.py          # desenho técnico e foto anotada
```

Os scripts gravam os `.svg` e `.png` nesta pasta.
