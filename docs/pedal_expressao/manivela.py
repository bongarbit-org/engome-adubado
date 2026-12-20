"""Desenho técnico da manivela que liga o pedal ao RV2.

No desenho vai só o que se vê na foto: nada de "?", "conferir" ou nota de pendência.
O que é incerto fica no README desta pasta.

Gera, nesta pasta:
  manivela.svg / manivela.png          folha A3 com a peça (4:1) e o conjunto (2:1)
  foto_interior_anotada.jpg            foto do pedal aberto com as peças identificadas

    pip install schemdraw matplotlib     (matplotlib basta para este script)
    python manivela.py

Todas as medidas são ESTIMADAS a partir de uma foto (foto_interior.jpg), usando o
próprio RV2 como régua (corpo Ø16 mm, eixo Ø6 mm). Edite o bloco MEDIDAS abaixo
quando tiver os valores do paquímetro e rode de novo.
"""

from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
from matplotlib.patches import Polygon, Rectangle

AQUI = Path(__file__).resolve().parent
plt.rcParams["lines.scale_dashes"] = False
plt.rcParams["svg.fonttype"] = "path"

# ------------------------------------------------------------------
# MEDIDAS (mm). "est" = estimada pela foto.
# ------------------------------------------------------------------
M = dict(
    eixo_d=6.0,        # eixo do RV2 (furo do cubo)
    cubo_d=10.5,       # diâmetro externo do cubo
    cubo_l=8.0,        # comprimento do cubo ao longo do eixo
    braco_l=23.0,      # do centro do eixo até a ponta do braço
    braco_w=6.0,       # largura do braço
    braco_t=3.0,       # espessura do braço (ao longo do eixo)
    pino_r=12.0,       # distância entre o centro do eixo e o centro do pino
    pino_d=5.5,        # diâmetro do pino
    pino_l=5.0,        # quanto o pino sai do braço, do lado da ponta do eixo
    ressalto_d=7.5,    # ressalto em volta do pino, do lado do RV2
    ressalto_h=1.5,
    toco_d=3.0,        # toco na ponta do pino, do lado do RV2
    toco_h=2.0,
    # conjunto
    piso_z=-8.0,       # piso da carcaça em relação ao centro do eixo
    piso_e=2.5,        # espessura do piso
    janela_x0=-27.0,   # vão no piso onde aparece a parte móvel do pedal, em relação ao centro do eixo
    janela_x1=16.0,
    rv2_d=16.0,        # corpo do RV2
)

# ------------------------------------------------------------------
# primitivas de desenho técnico (coordenadas da folha em mm)
# ------------------------------------------------------------------
PT = 72 / 25.4                     # pontos por mm
LW_V = 0.5 * PT                    # linha visível
LW_F = 0.25 * PT                   # linha fina (cotas, centro, oculta)
OCULTA = (0, (3 * PT, 1 * PT))
CENTRO = (0, (8 * PT, 1 * PT, 1 * PT, 1 * PT))
FANTASMA = (0, (8 * PT, 1 * PT, 1 * PT, 1 * PT, 1 * PT, 1 * PT))
F_COTA = 8
F_NOTA = 8.5
CINZA = "#555555"

fig = plt.figure(figsize=(420 / 25.4, 297 / 25.4))
ax = fig.add_axes([0, 0, 1, 1])
ax.set_xlim(0, 420)
ax.set_ylim(0, 297)
ax.set_aspect("equal")
ax.axis("off")


def linha(pts, tipo="v", cor="k"):
    pts = np.asarray(pts, dtype=float)
    estilo = {"v": ("-", LW_V), "o": (OCULTA, LW_F), "c": (CENTRO, LW_F),
              "f": ("-", LW_F), "p": (FANTASMA, LW_F)}[tipo]
    ax.plot(pts[:, 0], pts[:, 1], linestyle=estilo[0], lw=estilo[1], color=cor,
            solid_capstyle="round", dash_capstyle="butt")


def arco(c, r, a0, a1, tipo="v", n=90, cor="k"):
    t = np.radians(np.linspace(a0, a1, n))
    linha(np.c_[c[0] + r * np.cos(t), c[1] + r * np.sin(t)], tipo, cor)


def seta(ponta, direcao, cor="k", tam=2.6):
    d = np.asarray(direcao, float)
    d = d / np.hypot(*d)
    n = np.array([-d[1], d[0]])
    p = np.asarray(ponta, float)
    base = p - d * tam
    ax.add_patch(Polygon([p, base + n * tam * 0.22, base - n * tam * 0.22],
                         closed=True, color=cor, lw=0))


def texto(xy, s, tam=F_COTA, rot=0, ha="center", va="center", cor="k", **kw):
    ax.text(xy[0], xy[1], s, fontsize=tam, rotation=rot, ha=ha, va=va, color=cor, **kw)


def _ext(p_feat, p_dim, sentido):
    """Linha de chamada de cota: começa 1 mm depois da peça e passa 1,5 mm da cota."""
    p_feat, p_dim = np.asarray(p_feat, float), np.asarray(p_dim, float)
    linha([p_feat + sentido * 1.0, p_dim + sentido * 1.5], "f")


def cota_h(x1, x2, yf1, yf2, yd, s, lado_txt="direita"):
    """Cota horizontal entre x1 e x2 (folha). yf1/yf2: onde estão os pontos na peça."""
    for x, yf in ((x1, yf1), (x2, yf2)):
        sentido = np.array([0, np.sign(yd - yf) or 1])
        _ext((x, yf), (x, yd), sentido)
    cima = 1 if yd >= max(yf1, yf2) else -1
    L = abs(x2 - x1)
    xa, xb = min(x1, x2), max(x1, x2)
    linha([(xa, yd), (xb, yd)], "f")
    if L >= 10:
        seta((xa, yd), (-1, 0))
        seta((xb, yd), (1, 0))
        texto(((xa + xb) / 2, yd + cima * 1.4), s, va="bottom" if cima > 0 else "top")
    else:
        seta((xa, yd), (1, 0))
        seta((xb, yd), (-1, 0))
        linha([(xa - 5, yd), (xb + 5, yd)], "f")
        if lado_txt == "direita":
            texto((xb + 6, yd), s, ha="left")
        else:
            texto((xa - 6, yd), s, ha="right")


def cota_v(y1, y2, xf1, xf2, xd, s, pequena_txt="esquerda"):
    """Cota vertical entre y1 e y2 (folha). Texto lido da direita (ISO)."""
    for y, xf in ((y1, xf1), (y2, xf2)):
        sentido = np.array([np.sign(xd - xf) or 1, 0])
        _ext((xf, y), (xd, y), sentido)
    L = abs(y2 - y1)
    ya, yb = min(y1, y2), max(y1, y2)
    linha([(xd, ya), (xd, yb)], "f")
    if L >= 10:
        seta((xd, ya), (0, -1))
        seta((xd, yb), (0, 1))
        texto((xd - 1.4, (ya + yb) / 2), s, rot=90, ha="right" if False else "center", va="bottom")
    else:
        seta((xd, ya), (0, 1))
        seta((xd, yb), (0, -1))
        if pequena_txt == "esquerda":
            texto((xd - 2.0, (ya + yb) / 2), s, ha="right")
        else:
            texto((xd + 2.0, (ya + yb) / 2), s, ha="left")


def chamada(alvo, txt_xy, s, seta_ok=True, tam=F_COTA, cor="k"):
    """Linha de chamada com seta no alvo e texto com 'ombro' horizontal."""
    alvo, txt_xy = np.asarray(alvo, float), np.asarray(txt_xy, float)
    lado = 1 if txt_xy[0] >= alvo[0] else -1
    ombro = txt_xy + np.array([lado * 3, 0])
    linha([alvo, txt_xy, ombro], "f", cor=cor)
    if seta_ok:
        seta(alvo, alvo - txt_xy, cor=cor)
    texto(ombro + np.array([lado * 1, 0]), s, ha="left" if lado > 0 else "right", tam=tam, cor=cor)


def mm(v):
    """'≈10,5' com vírgula decimal."""
    return f"≈{v:g}".replace(".", ",")


def diam(v):
    return f"Ø{v:g}".replace(".", ",")


# ------------------------------------------------------------------
# geometria da manivela no plano de rotação (u = ao longo do braço, v = largura)
# o braço aponta para -u (para a esquerda, como na foto)
# ------------------------------------------------------------------
R_cubo = M["cubo_d"] / 2
W2 = M["braco_w"] / 2
u_tang = -np.sqrt(R_cubo**2 - W2**2)          # onde a borda do braço encontra o cubo
ang_tang = np.degrees(np.arctan2(W2, u_tang))  # ~145°
u_ponta = -(M["braco_l"] - W2)                 # centro do arredondamento da ponta
u_pino = -M["pino_r"]


def contorno_manivela(P, rot=0.0, cinza_pino=False):
    """Desenha a manivela no plano de rotação. P(u, v) -> folha; rot em graus."""
    c, s_ = np.cos(np.radians(rot)), np.sin(np.radians(rot))
    Q = lambda u, v: P(u * c - v * s_, u * s_ + v * c)
    esc = np.hypot(*(np.subtract(P(1, 0), P(0, 0))))
    arco(Q(0, 0), esc * R_cubo, -ang_tang + rot, ang_tang + rot)
    linha([Q(u_tang, W2), Q(u_ponta, W2)])
    linha([Q(u_tang, -W2), Q(u_ponta, -W2)])
    arco(Q(u_ponta, 0), esc * W2, 90 + rot, 270 + rot)
    arco(Q(0, 0), esc * M["eixo_d"] / 2, 0, 360)
    if cinza_pino:
        ax.add_patch(plt.Circle(Q(u_pino, 0), esc * M["pino_d"] / 2, color="#dddddd", zorder=0))
    arco(Q(u_pino, 0), esc * M["pino_d"] / 2, 0, 360)
    return Q, esc


def vista_frontal(O, s):
    """Vista ao longo do eixo, olhando da ponta do eixo para o RV2."""
    P = lambda u, v: (O[0] + s * u, O[1] + s * v)
    contorno_manivela(P)
    # ressalto atrás do braço: visível só onde passa da largura do braço
    rr = M["ressalto_d"] / 2
    if rr > W2:
        a = np.degrees(np.arcsin(W2 / rr))
        arco(P(u_pino, 0), s * rr, a, 180 - a)
        arco(P(u_pino, 0), s * rr, 180 + a, 360 - a)
        arco(P(u_pino, 0), s * rr, -a, a, "o")
        arco(P(u_pino, 0), s * rr, 180 - a, 180 + a, "o")
    else:
        arco(P(u_pino, 0), s * rr, 0, 360, "o")
    arco(P(u_pino, 0), s * M["toco_d"] / 2, 0, 360, "o")
    # linhas de centro
    linha([P(-M["braco_l"] - 2.5, 0), P(R_cubo + 2.5, 0)], "c")
    linha([P(0, -R_cubo - 2.5), P(0, R_cubo + 7.5)], "c")
    linha([P(u_pino, -W2 - 2.5), P(u_pino, W2 + 7.5)], "c")
    # cotas
    x0, xp, xe = P(0, 0)[0], P(u_pino, 0)[0], P(-M["braco_l"], 0)[0]
    ytop = P(0, R_cubo)[1]
    cota_h(xp, x0, P(0, W2 + 2.6)[1], P(0, R_cubo + 2.6)[1], ytop + 9, mm(M["pino_r"]))
    cota_h(xe, x0, O[1], P(0, R_cubo + 2.6)[1], ytop + 18, mm(M["braco_l"]))
    xd = xe - 8
    cota_v(P(0, -W2)[1], P(0, W2)[1], P(u_ponta, 0)[0], P(u_ponta, 0)[0], xd, mm(M["braco_w"]))
    # chamadas de diâmetro
    def borda(uc, r, ang):
        t = np.radians(ang)
        return P(uc + r * np.cos(t), r * np.sin(t))
    chamada(borda(0, M["eixo_d"] / 2, 45), (x0 + 30, ytop + 6),
            f"furo {diam(M['eixo_d'])} (eixo do RV2)")
    chamada(borda(0, R_cubo, -35), (x0 + 30, O[1] - 26), f"{diam(M['cubo_d'])} (cubo)")
    chamada(borda(u_pino, M["pino_d"] / 2, -65), (xp + 14, O[1] - 28), f"{diam(M['pino_d'])} (pino)")
    chamada(borda(u_ponta, W2, 215), (xe - 4, O[1] - 26), f"R{W2:g}".replace(".", ","))


def vista_superior(O, s):
    """Vista de cima (1º diedro: fica abaixo da frontal). a = ao longo do eixo,
    a > 0 aponta para o RV2; a face da frente do braço está em a = 0."""
    P = lambda u, a: (O[0] + s * u, O[1] + s * a)
    L, t = M["cubo_l"], M["braco_t"]
    pr, rr, h1 = M["pino_d"] / 2, M["ressalto_d"] / 2, M["ressalto_h"]
    tr, h2 = M["toco_d"] / 2, M["toco_h"]
    # cubo + braço
    linha([P(R_cubo, 0), P(R_cubo, L), P(-R_cubo, L), P(-R_cubo, t),
           P(-M["braco_l"], t), P(-M["braco_l"], 0), P(R_cubo, 0)])
    linha([P(u_tang, 0), P(u_tang, t)], "f")       # tangência braço/cubo
    for u in (-M["eixo_d"] / 2, M["eixo_d"] / 2):  # furo passante (oculto)
        linha([P(u, 0), P(u, L)], "o")
    # pino (lado da ponta do eixo), ressalto e toco (lado do RV2)
    linha([P(u_pino - pr, 0), P(u_pino - pr, -M["pino_l"]), P(u_pino + pr, -M["pino_l"]),
           P(u_pino + pr, 0)])
    linha([P(u_pino - rr, t), P(u_pino - rr, t + h1), P(u_pino + rr, t + h1), P(u_pino + rr, t)])
    linha([P(u_pino - tr, t + h1), P(u_pino - tr, t + h1 + h2), P(u_pino + tr, t + h1 + h2),
           P(u_pino + tr, t + h1)])
    # linhas de centro
    linha([P(0, -2.5), P(0, L + 2.5)], "c")
    linha([P(u_pino, -M["pino_l"] - 2.5), P(u_pino, t + h1 + h2 + 2.5)], "c")
    # eixo do RV2 (fantasma), para mostrar o sentido
    e = M["eixo_d"] / 2
    for u in (-e, e):
        linha([P(u, L), P(u, L + 4)], "p", cor=CINZA)
    texto((P(0, 0)[0], P(0, L + 4)[1] + 2.5), "para o RV2", tam=7.5, cor=CINZA)
    linha([P(-e, 0), P(-e, -3.5), P(e, -3.5), P(e, 0)], "p", cor=CINZA)
    texto((P(0, 0)[0], P(0, -3.5)[1] - 3), "ponta do eixo", tam=7.5, cor=CINZA)
    # cotas em corrente, à esquerda
    xe = P(-M["braco_l"], 0)[0]
    xd = xe - 10
    xs_pino, xs_res, xs_toc = P(u_pino - pr, 0)[0], P(u_pino - rr, 0)[0], P(u_pino - tr, 0)[0]
    y = lambda a: P(0, a)[1]
    cota_v(y(-M["pino_l"]), y(0), xs_pino, xe, xd, mm(M["pino_l"]))
    cota_v(y(0), y(t), xe, xe, xd, mm(t))
    cota_v(y(t), y(t + h1), xe, xs_res, xd, mm(h1))
    cota_v(y(t + h1), y(t + h1 + h2), xs_res, xs_toc, xd, mm(h2))
    # comprimento do cubo, à direita
    xr = P(R_cubo, 0)[0]
    cota_v(y(0), y(L), xr, xr, xr + 10, mm(L))
    # diâmetros do ressalto e do toco, acima
    xa, xb = P(u_pino - rr, 0)[0], P(u_pino + rr, 0)[0]
    cota_h(xa, xb, y(t + h1), y(t + h1), y(t + h1 + h2) + 15, diam(M["ressalto_d"]))
    xa, xb = P(u_pino - tr, 0)[0], P(u_pino + tr, 0)[0]
    cota_h(xa, xb, y(t + h1 + h2), y(t + h1 + h2), y(t + h1 + h2) + 7, diam(M["toco_d"]),
           lado_txt="direita")


def conjunto(O, s):
    """Corte esquemático pelo plano da manivela, olhando ao longo do eixo
    (mesmo sentido da vista frontal). Orientação como na foto: tampa de
    ferro (removida) para cima, piso da carcaça embaixo."""
    P = lambda x, z: (O[0] + s * x, O[1] + s * z)
    zp, ep = M["piso_z"], M["piso_e"]
    x0, x1 = M["janela_x0"], M["janela_x1"]
    xa, xb = x0 - 14, x1 + 16
    # piso em corte (hachurado), com o vão da parte móvel do pedal
    for (a, b) in ((xa, x0), (x1, xb)):
        ax.add_patch(Rectangle(P(a, zp - ep), s * (b - a), s * ep, fill=False,
                               hatch="////", lw=LW_V, ec="k"))
    # RV2 e porca atrás (ocultos)
    arco(P(0, 0), s * M["rv2_d"] / 2, 0, 360, "o")
    hexr = 5.8
    linha([P(hexr * np.cos(np.radians(30 + 60 * k)), hexr * np.sin(np.radians(30 + 60 * k)))
           for k in range(7)], "o")
    # manivela na posição da foto (braço quase horizontal, ponta ~8° acima)
    rot = -8.0
    Q, _ = contorno_manivela(lambda u, v: P(u, v), rot=rot, cinza_pino=True)
    cp = np.array(Q(u_pino, 0))
    # trajetória do pino
    arco(P(0, 0), s * M["pino_r"], 110, 250, "c")
    # giro φ (acima do braço)
    rr = M["pino_r"] + 7
    arco(P(0, 0), s * rr, 100, 140, "f")
    for ang, sentido in ((100, -1), (140, 1)):
        t = np.radians(ang)
        seta(P(rr * np.cos(t), rr * np.sin(t)), (-np.sin(t) * sentido, np.cos(t) * sentido))
    t = np.radians(120)
    texto(P((rr + 3.5) * np.cos(t), (rr + 3.5) * np.sin(t)), "φ", tam=12)
    # o encaixe da parte móvel no pino não aparece na foto e não é desenhado (ver o README)
    zb_folha = P(0, zp - ep)[1]
    # empurra o pino para cima/baixo
    ya, yb = zb_folha + 2, cp[1] - s * M["pino_d"] / 2 - 1.5
    linha([(cp[0], ya), (cp[0], yb)], "f")
    seta((cp[0], yb), (0, 1))
    seta((cp[0], ya), (0, -1))
    texto((cp[0] - 3, (ya + yb) / 2 + 0.5), "sobe/desce\ncom o pedal", tam=7.5, ha="right")
    # rótulos
    chamada(Q(-7, W2), (O[0] - 66, O[1] + 32), "manivela")
    chamada(np.array(Q(u_pino, 0)) + np.array([-1.0, 0.0]) * s * M["pino_d"] / 2,
            (O[0] - 66, O[1] + 22), "pino")
    t = np.radians(40)
    chamada(P(M["rv2_d"] / 2 * np.cos(t), M["rv2_d"] / 2 * np.sin(t)), (O[0] + 36, O[1] + 32),
            "RV2 e porca, atrás (tracejado)")
    chamada(P(0.4, -0.4), (O[0] + 36, O[1] + 22), "eixo do RV2 (gira junto)")
    chamada(P(x1 + 9, zp - ep / 2), (P(x1 + 9, 0)[0] - 4, zb_folha - 12), "piso da carcaça")
    chamada(P(x0 + 4, zp - ep / 2), (P(x0, 0)[0] - 10, zb_folha - 12), "parte móvel do pedal")
    linha([P(xa - 3, 21), P(xb + 3, 21)], "p", cor=CINZA)
    texto(P(xb + 3, 22.8), "tampa de ferro (removida na foto)", tam=7.5, cor=CINZA, ha="right")


# ------------------------------------------------------------------
# folha
# ------------------------------------------------------------------
def moldura():
    ax.add_patch(Rectangle((10, 10), 400, 277, fill=False, lw=0.7 * PT))
    # carimbo
    x0, y0, w, h = 250, 10, 160, 42
    ax.add_patch(Rectangle((x0, y0), w, h, fill=False, lw=0.5 * PT))
    for y in (y0 + 14, y0 + 24, y0 + 33):
        linha([(x0, y), (x0 + w, y)], "f")
    linha([(x0 + 80, y0), (x0 + 80, y0 + 24)], "f")
    linha([(x0 + 125, y0), (x0 + 125, y0 + 14)], "f")
    texto((x0 + 3, y0 + 37.5), "ENGOME ADUBADO · pedal de expressão", tam=9, ha="left")
    texto((x0 + 3, y0 + 28.5), "MANIVELA DO POTENCIÔMETRO RV2", tam=10,
          ha="left", weight="bold")
    texto((x0 + 3, y0 + 19), "Material: plástico preto", tam=8, ha="left")
    texto((x0 + 83, y0 + 19), "Medidas: a partir da foto", tam=8, ha="left")
    texto((x0 + 3, y0 + 7), "Escalas: peça 4:1 · conjunto 2:1", tam=8, ha="left")
    texto((x0 + 83, y0 + 7), "Cotas em mm · 1º diedro", tam=8, ha="left")
    texto((x0 + 128, y0 + 7), "2026-12-18", tam=8, ha="left")


def notas(x, y):
    linhas = [
        "NOTAS",
        "1. Medidas tiradas de foto_interior.jpg, usando o RV2 como régua",
        "    (corpo Ø16, eixo Ø6).",
        "2. Furo Ø6 para o eixo do RV2.",
        "3. φ: ângulo que a manivela gira com o pedal.",
    ]
    for i, s in enumerate(linhas):
        texto((x, y - i * 4.6), s, tam=F_NOTA, ha="left", va="top",
              weight="bold" if i == 0 else "normal")


def titulo_vista(xy, s, sub):
    texto(xy, s, tam=10, weight="bold")
    texto((xy[0], xy[1] - 4.5), sub, tam=8, cor=CINZA)


moldura()
conjunto(O=(125, 192), s=2.0)
titulo_vista((118, 277), "CONJUNTO: do pedal ao RV2", "corte esquemático pelo plano da manivela · 2:1")
vista_frontal(O=(328, 222), s=4.0)
titulo_vista((318, 277), "VISTA FRONTAL", "olhando da ponta do eixo para o RV2 · 4:1")
vista_superior(O=(328, 98), s=4.0)
titulo_vista((318, 172), "VISTA SUPERIOR", "4:1")
notas(16, 98)



# ------------------------------------------------------------------
# foto anotada
# ------------------------------------------------------------------
ROTULOS = [  # (texto, ponto na foto, posição do texto), em pixels da foto original
    ("RV2: pot do pedal (B12k77)", (585, 425), (395, 330)),
    ("porca", (545, 505), (330, 455)),
    ("suporte do RV2", (634, 525), (700, 470)),
    ("eixo do RV2", (588, 535), (740, 530)),
    ("cubo da manivela", (618, 605), (740, 590)),
    ("braço da manivela", (462, 598), (275, 575)),
    ("pino", (512, 642), (300, 640)),
    ("parte móvel do pedal", (440, 680), (250, 700)),
    ("terminal de terra (vai na tampa de ferro)", (668, 650), (720, 700)),
    ("RV1: ajuste (B50K) e knob", (808, 440), (880, 370)),
    ("eixo metálico", (998, 560), (930, 640)),
    ("placa verde: chave T/R", (300, 215), (420, 175)),
]


def foto_anotada():
    from matplotlib.image import imread
    img = imread(AQUI / "foto_interior.jpg")
    x0, y0, x1, y1 = 150, 130, 1060, 730
    f = plt.figure(figsize=((x1 - x0) / 100, (y1 - y0) / 100))
    a = f.add_axes([0, 0, 1, 1])
    a.imshow(img[y0:y1, x0:x1], extent=(x0, x1, y1, y0))
    a.set_xlim(x0, x1)
    a.set_ylim(y1, y0)
    a.axis("off")
    for txt, pt, pos in ROTULOS:
        a.annotate(txt, xy=pt, xytext=pos, fontsize=9, color="black",
                   ha="center", va="center",
                   bbox=dict(boxstyle="round,pad=0.25", fc="#ffe94d", ec="none", alpha=0.95),
                   arrowprops=dict(arrowstyle="-|>", color="#ffe94d", lw=1.4,
                                   shrinkA=2, shrinkB=1, mutation_scale=10))
    f.savefig(AQUI / "foto_interior_anotada.jpg", dpi=150, pil_kwargs={"quality": 85})


if __name__ == "__main__":
    fig.savefig(AQUI / "manivela.svg")
    fig.savefig(AQUI / "manivela.png", dpi=110)
    foto_anotada()
    print("ok:", AQUI / "manivela.svg", AQUI / "foto_interior_anotada.jpg")
