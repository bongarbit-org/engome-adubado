"""Esquemático do pedal de expressão do Engome Adubado.

Gera pedal_expressao.svg e pedal_expressao.png nesta mesma pasta.

    pip install schemdraw matplotlib
    python pedal_expressao.py
"""

from pathlib import Path

import schemdraw
import schemdraw.elements as elm

AQUI = Path(__file__).resolve().parent
VERMELHO = "#c62828"
CINZA = "#555555"
FONTE_PEQ = 9


def pino(d, xy, texto, loc="right", dx=0.15, dy=0.0):
    """Rótulo pequeno de pino (ex.: '1 (esq.)')."""
    x, y = xy
    halign = "left" if loc == "right" else "right"
    sx = dx if loc == "right" else -dx
    d.add(elm.Label().at((x + sx, y + dy)).label(texto, fontsize=FONTE_PEQ, halign=halign, color=CINZA))


def desenhar():
    d = schemdraw.Drawing(show=False)
    d.config(fontsize=11, unit=3)

    # ---------------- RV2: pot do pedal (gesto do pé) ----------------
    # pino 1 (esquerda) embaixo, pino 3 (direita) em cima, cursor para a direita
    rv2 = d.add(elm.Potentiometer().up().at((6, 0)).flip())
    d.add(elm.Label().at((rv2.center[0] - 1.0, rv2.center[1] + 0.35)).label(
        "RV2\nB12k77\npedal (gesto do pé)", halign="right", fontsize=10))
    d.add(elm.Label().at((rv2.center[0] - 1.0, rv2.center[1] - 0.75)).label(
        "eixo preso à alavanca\n(peças plásticas)", halign="right", fontsize=FONTE_PEQ, color=CINZA))
    pino(d, rv2.start, "1 (esq.)", loc="left", dy=0.35)
    pino(d, rv2.end, "3 (dir.)", loc="left", dy=-0.35)

    # cursor -> R1 560R
    d.add(elm.Line().right(1.4).at(rv2.tap))
    pino(d, rv2.tap, "2 (centro)", loc="right", dy=0.3)
    r1 = d.add(elm.Resistor().right(2.5).label("R1\n560 Ω", loc="top"))

    # ---------------- SW1: chave DPDT que inverte T e R ----------------
    # posiciona a chave de forma que o polo p2 fique na altura do R1
    sw_x = 13.0
    sw = d.add(elm.SwitchDpdt().scale(1.5).anchor("p2").at((sw_x, r1.end[1])))
    d.add(elm.Label().at((sw.p1[0] + 0.55, sw.t1[1] + 0.75)).label(
        "SW1 (DPDT)\ninverte T ↔ R", fontsize=10))

    # fio preto Y: R1 -> polo p2
    d.add(elm.Line().at(r1.end).to(sw.p2))
    d.add(elm.Label().at(((r1.end[0] + sw.p2[0]) / 2, r1.end[1] - 0.3)).label(
        "fio preto", fontsize=FONTE_PEQ, color=CINZA))

    # fio preto X: pino 3 do RV2 -> polo p1
    d.add(elm.Line().at(rv2.end).up(sw.p1[1] - rv2.end[1]))
    topo_x = d.here
    d.add(elm.Line().at(topo_x).to(sw.p1))
    d.add(elm.Label().at(((topo_x[0] + sw.p1[0]) / 2, sw.p1[1] + 0.3)).label(
        "fio preto", fontsize=FONTE_PEQ, color=CINZA))

    # rótulos das posições nos contatos
    for t, txt in ((sw.t1, "A"), (sw.t3, "A"), (sw.t2, "B"), (sw.t4, "B")):
        d.add(elm.Label().at((t[0] - 0.05, t[1] + 0.3)).label(txt, fontsize=FONTE_PEQ, color=CINZA))

    # ---------------- J1: P10 estéreo (TRS) ----------------
    jx = sw.t1[0] + 5.0
    # anel na altura média entre t2 e t3
    anel_y = (sw.t2[1] + sw.t3[1]) / 2
    j1 = d.add(elm.AudioJack(ring=True).scale(2).reverse().anchor("ring").at((jx, anel_y)))
    d.add(elm.Label().at((j1.tip[0] + 1.6, j1.tip[1] + 1.2)).label("J1\nP10 estéreo (TRS)", fontsize=10))
    pino(d, j1.tip, "T", loc="left", dx=0.25, dy=0.3)
    pino(d, j1.ring, "R", loc="left", dx=0.25, dy=0.3)
    pino(d, j1.sleeve, "S", loc="left", dx=0.25, dy=-0.3)

    # rede do TIP: t1 (posição A) e t4 (posição B)
    x_tip = sw.t1[0] + 1.9
    d.add(elm.Line().at(sw.t1).to((x_tip, sw.t1[1])))
    d.add(elm.Dot().at((x_tip, sw.t1[1])))
    d.add(elm.Line().at((x_tip, sw.t1[1])).to((x_tip, sw.t4[1])))
    d.add(elm.Line().at((x_tip, sw.t4[1])).to(sw.t4))
    d.add(elm.Line().at((x_tip, sw.t1[1])).to((x_tip, j1.tip[1])))
    d.add(elm.Line().at((x_tip, j1.tip[1])).to(j1.tip))

    # rede do RING: t2 (posição B) e t3 (posição A), unidos, cruzando a rede do tip com "ponte"
    x_ring = sw.t1[0] + 0.9
    d.add(elm.Line().at(sw.t2).to((x_ring, sw.t2[1])))
    d.add(elm.Line().at(sw.t3).to((x_ring, sw.t3[1])))
    d.add(elm.Line().at((x_ring, sw.t2[1])).to((x_ring, sw.t3[1])))
    d.add(elm.Dot().at((x_ring, anel_y)))
    salto = 0.28
    d.add(elm.Line().at((x_ring, anel_y)).to((x_tip - salto, anel_y)))
    d.add(elm.Arc2(k=0.6).at((x_tip - salto, anel_y)).to((x_tip + salto, anel_y)))
    d.add(elm.Line().at((x_tip + salto, anel_y)).to(j1.ring))

    # ---------------- fio vermelho: RV2 pino 1 -> RV1 pino 1 ----------------
    d.add(elm.Line().at(rv2.start).down(1.2).color(VERMELHO))
    d.add(elm.Label().at((rv2.start[0] + 0.15, rv2.start[1] - 0.6)).label(
        "fio vermelho", fontsize=FONTE_PEQ, color=VERMELHO, halign="left"))

    # ---------------- RV1: pot de ajuste B50K (reostato) ----------------
    rv1 = d.add(elm.Potentiometer().down())
    d.add(elm.Label().at((rv1.center[0] - 1.0, rv1.center[1] + 0.2)).label(
        "RV1\nB50K\najuste (knob)", halign="right", fontsize=10))
    pino(d, rv1.start, "1 (esq.)", loc="left", dy=-0.35)
    pino(d, rv1.end, "3 (dir.)", loc="left", dy=0.35)
    pino(d, rv1.tap, "2 (centro)", loc="right", dy=0.3, dx=0.05)
    # cursor (pino 2) ligado ao pino 3
    d.add(elm.Line().at(rv1.tap).right(0.6))
    d.add(elm.Line().down(rv1.tap[1] - rv1.end[1] + 0.6))
    canto = d.here
    d.add(elm.Line().at(canto).to((rv1.end[0], canto[1])))
    d.add(elm.Line().at(rv1.end).to((rv1.end[0], canto[1])))
    d.add(elm.Dot().at((rv1.end[0], canto[1])))

    # ---------------- terra: chapa de ferro (tampa) e sleeve ----------------
    gnd_y = canto[1] - 1.0
    d.add(elm.Line().at((rv1.end[0], canto[1])).to((rv1.end[0], gnd_y)))
    d.add(elm.Dot().at((rv1.end[0], gnd_y)))
    d.add(elm.GroundChassis().at((rv1.end[0], gnd_y)))
    d.add(elm.Label().at((rv1.end[0] - 0.6, gnd_y - 0.9)).label(
        "tampa de baixo do pedal\n(chapa de ferro)", halign="right", fontsize=FONTE_PEQ, color=CINZA))
    x_sleeve = j1.sleeve[0] - 0.9
    d.add(elm.Line().at((rv1.end[0], gnd_y)).to((x_sleeve, gnd_y)))
    d.add(elm.Label().at(((rv1.end[0] + x_sleeve) / 2, gnd_y - 0.3)).label(
        "fio preto (direto ao sleeve)", fontsize=FONTE_PEQ, color=CINZA))
    d.add(elm.Line().at((x_sleeve, gnd_y)).to((x_sleeve, j1.sleeve[1])))
    d.add(elm.Line().at((x_sleeve, j1.sleeve[1])).to(j1.sleeve))

    # ---------------- lado da cabaça (fora do pedal) ----------------
    cx = j1.tip[0] + 6.6
    d.add(elm.Label().at((cx, anel_y + 0.35)).label(
        "cabo P10\nestéreo  ⟶", fontsize=FONTE_PEQ, color=CINZA))
    caixa_x = cx + 1.6
    d.add(elm.Label().at((caixa_x, anel_y - 0.1)).label(
        "CABAÇA\nArduino Pro Micro (5 V)\n\nT  →  VCC (+5 V)\nR  →  entrada analógica\nS  →  GND",
        halign="left", fontsize=10))
    bx0, bx1 = caixa_x - 0.4, caixa_x + 4.0
    by0, by1 = anel_y - 1.7, anel_y + 1.5
    for a, b in (((bx0, by0), (bx1, by0)), ((bx1, by0), (bx1, by1)),
                 ((bx1, by1), (bx0, by1)), ((bx0, by1), (bx0, by0))):
        d.add(elm.Line().at(a).to(b))

    # moldura tracejada do pedal
    x0, x1 = 1.2, j1.tip[0] + 4.9
    y0, y1 = gnd_y - 1.7, sw.t1[1] + 2.2
    d.add(elm.Line().at((x0, y0)).to((x1, y0)).linestyle("--").color(CINZA))
    d.add(elm.Line().at((x1, y0)).to((x1, y1)).linestyle("--").color(CINZA))
    d.add(elm.Line().at((x1, y1)).to((x0, y1)).linestyle("--").color(CINZA))
    d.add(elm.Line().at((x0, y1)).to((x0, y0)).linestyle("--").color(CINZA))
    d.add(elm.Label().at((x0 + 0.2, y1 - 0.35)).label(
        "PEDAL DE EXPRESSÃO", halign="left", fontsize=11))

    # legenda das posições da chave
    d.add(elm.Label().at((x0 + 0.2, y0 - 0.9)).label(
        "SW1 posição A (desenhada): pino 3 do RV2 → T (+5 V), cursor via R1 → R (ADC).  Use esta com a cabaça.\n"
        "SW1 posição B: cursor via R1 → T, pino 3 do RV2 → R.  Para equipamentos com T = sinal e R = referência.\n"
        "Pinos dos pots numerados olhando o eixo de frente, terminais para baixo: 1 = esquerda, 2 = centro, 3 = direita.",
        halign="left", valign="top", fontsize=FONTE_PEQ, color=CINZA))
    return d


if __name__ == "__main__":
    d = desenhar()
    d.save(str(AQUI / "pedal_expressao.svg"))
    d.save(str(AQUI / "pedal_expressao.png"), dpi=150)
    print("ok:", AQUI / "pedal_expressao.svg")
