#!/usr/bin/env python3
# BTV9: gera a arte de cada sistema (pixel art 128x96, fundo transparente) para a lista de sistemas do ES:
# theme/minui/<sistema>/console.png. Só formas planas, sem logotipos nem textos de marca.
#   pixel-consoles.py PASTA_DO_TEMA [folha.png]   (folha: todas as artes lado a lado, ampliadas, para revisar)
import os, sys
from PIL import Image, ImageDraw

W, H = 128, 96
K = (20, 20, 22)          # contorno
SH = (0, 0, 0, 90)        # sombra no chão


class Arte:
    def __init__(self):
        self.im = Image.new("RGBA", (W, H), (0, 0, 0, 0))
        self.d = ImageDraw.Draw(self.im)

    def r(self, x, y, w, h, c, borda=None):
        """retângulo; borda = cor do contorno de 1 pixel"""
        if borda:
            self.d.rectangle([x, y, x + w - 1, y + h - 1], fill=borda)
            x, y, w, h = x + 1, y + 1, w - 2, h - 2
        if w > 0 and h > 0:
            self.d.rectangle([x, y, x + w - 1, y + h - 1], fill=c)

    def rr(self, x, y, w, h, c, borda=None, raio=2):
        """retângulo com cantos cortados (raio em pixels)"""
        def caixa(x, y, w, h, c, k):
            for i in range(h):
                corte = max(0, k - i, k - (h - 1 - i))
                self.d.line([x + corte, y + i, x + w - 1 - corte, y + i], fill=c)
        if borda:
            caixa(x, y, w, h, borda, raio)
            caixa(x + 1, y + 1, w - 2, h - 2, c, max(0, raio - 1))
        else:
            caixa(x, y, w, h, c, raio)

    def o(self, x, y, w, h, c, borda=None):
        """elipse inscrita no retângulo"""
        self.d.ellipse([x, y, x + w - 1, y + h - 1], fill=c, outline=borda)

    def p(self, x, y, c):
        self.d.point((x, y), fill=c)

    def sombra(self, x, w, y):
        self.d.rectangle([x + 2, y, x + w + 1, y + 2], fill=SH)

    def dpad(self, x, y, c=(30, 30, 34), t=3):
        self.r(x + t, y, t, 3 * t, c)
        self.r(x, y + t, 3 * t, t, c)

    def botao(self, x, y, d, c, borda=K):
        self.o(x, y, d, d, c, borda)


# ---------------------------------------------------------------------------------------- consoles de mesa
def nes(a):
    cinza, claro, escuro = (186, 186, 182), (210, 210, 206), (60, 60, 64)
    a.sombra(8, 112, 82)
    a.r(8, 34, 112, 48, cinza, K)
    a.r(9, 35, 110, 8, claro)                    # tampa de cima
    a.r(9, 62, 110, 19, escuro)                  # faixa preta da frente
    a.r(12, 38, 72, 22, (150, 150, 146), K)      # tampa do cartucho
    for i in range(5):
        a.r(16, 42 + 4 * i, 64, 1, (128, 128, 124))
    a.r(90, 40, 24, 6, escuro, K)                # botões
    a.r(92, 41, 9, 4, (200, 40, 40))
    a.r(103, 41, 9, 4, (200, 40, 40))
    a.r(16, 66, 10, 8, (40, 40, 44), (120, 120, 120))  # portas de controle
    a.r(30, 66, 10, 8, (40, 40, 44), (120, 120, 120))
    a.r(100, 67, 3, 2, (230, 40, 40))            # luz


def snes(a):
    corpo, claro, roxo, lil = (196, 196, 204), (220, 220, 228), (92, 72, 148), (150, 130, 200)
    a.sombra(10, 108, 80)
    a.rr(10, 30, 108, 50, corpo, K, 6)
    a.rr(14, 34, 100, 10, claro, None, 3)
    a.r(38, 26, 52, 12, (140, 140, 150), K)      # cartucho
    a.r(42, 28, 44, 8, (110, 110, 120))
    a.r(24, 50, 14, 6, roxo, K)                  # interruptores
    a.r(90, 50, 14, 6, lil, K)
    a.r(60, 50, 8, 5, (120, 120, 130), K)        # ejetar
    a.r(10, 64, 108, 1, (150, 150, 160))
    a.r(26, 68, 8, 6, (60, 60, 70), K)           # portas
    a.r(38, 68, 8, 6, (60, 60, 70), K)
    a.r(52, 70, 2, 2, (220, 40, 40))


def n64(a):
    corpo, claro, escuro = (64, 64, 72), (92, 92, 102), (36, 36, 42)
    a.sombra(6, 116, 84)
    a.rr(6, 40, 116, 44, corpo, K, 10)            # corpo
    a.rr(10, 42, 108, 6, claro, None, 4)
    a.rr(34, 24, 60, 34, corpo, K, 6)             # elevação central
    a.r(38, 26, 52, 4, claro)
    a.r(44, 30, 40, 10, escuro, K)                # entrada do cartucho
    a.r(48, 33, 32, 3, (20, 20, 24))
    a.r(40, 46, 10, 6, (150, 150, 160), K)        # chaves
    a.r(78, 46, 10, 6, (150, 150, 160), K)
    a.r(42, 47, 4, 4, (210, 40, 40))
    for i in range(4):                            # 4 portas de controle
        a.r(28 + 20 * i, 68, 12, 10, escuro, (110, 110, 120))
        a.r(31 + 20 * i, 71, 6, 2, (20, 20, 24))
    a.r(10, 62, 108, 1, escuro)
    a.r(60, 62, 8, 3, (230, 40, 40))              # luz


def mastersystem(a):
    preto, cinza, vermelho = (36, 36, 40), (70, 70, 76), (210, 30, 40)
    a.sombra(6, 116, 80)
    a.r(6, 36, 116, 44, preto, K)
    a.r(7, 37, 114, 6, cinza)
    for i in range(6):
        a.r(60 + 9 * i, 46, 6, 24, (54, 54, 60))  # aletas
    a.r(14, 46, 40, 14, vermelho, K)             # tampa vermelha
    a.r(16, 48, 36, 4, (240, 70, 80))
    a.r(14, 66, 8, 6, cinza, K)                  # botões
    a.r(26, 66, 8, 6, cinza, K)
    a.r(7, 74, 114, 2, vermelho)


def megadrive(a):
    preto, cinza, vermelho = (30, 30, 34), (64, 64, 70), (200, 30, 36)
    a.sombra(8, 112, 82)
    a.rr(8, 34, 112, 48, preto, K, 8)
    a.o(30, 34, 68, 40, (44, 44, 50), K)          # círculo de cima
    a.o(38, 39, 52, 30, (56, 56, 62))
    a.r(48, 36, 32, 10, (24, 24, 28), K)          # entrada do cartucho
    a.r(16, 60, 6, 14, cinza, K)                  # volume
    a.r(96, 66, 16, 4, vermelho)                  # faixa vermelha
    a.r(98, 58, 10, 5, cinza, K)                  # reset
    a.r(14, 77, 2, 2, (230, 40, 40))


def segacd(a):
    preto, cinza = (30, 30, 34), (70, 70, 76)
    a.sombra(10, 108, 84)
    a.r(10, 24, 108, 60, preto, K)
    a.o(28, 28, 72, 50, (50, 50, 56), K)          # tampa do disco
    a.o(48, 42, 32, 22, (90, 90, 100))
    a.o(58, 49, 12, 8, (30, 30, 34))
    a.r(14, 72, 30, 6, cinza, K)
    a.r(102, 72, 10, 6, (190, 40, 40), K)


def pcengine(a):
    branco, cinza, escuro = (232, 232, 226), (180, 180, 176), (60, 60, 64)
    a.sombra(26, 76, 80)
    a.r(26, 26, 76, 54, branco, K)
    a.r(27, 27, 74, 6, (250, 250, 246))
    a.r(30, 40, 68, 10, escuro, K)               # entrada do HuCard
    a.r(34, 43, 60, 3, (30, 30, 34))
    a.r(30, 58, 30, 16, cinza, K)                # grade
    for i in range(4):
        a.r(32, 61 + 3 * i, 26, 1, (140, 140, 136))
    a.r(84, 62, 10, 4, (210, 40, 40))
    a.r(70, 70, 24, 6, escuro, K)


def pcenginecd(a):
    branco, cinza, escuro = (232, 232, 226), (176, 176, 172), (60, 60, 64)
    a.sombra(12, 104, 84)
    a.r(12, 40, 104, 44, cinza, K)               # base com o CD
    a.o(28, 44, 72, 34, (210, 210, 206), K)
    a.o(52, 54, 24, 14, (130, 130, 140))
    a.r(42, 18, 44, 28, branco, K)               # console em cima
    a.r(46, 26, 36, 6, escuro, K)
    a.r(76, 36, 6, 3, (210, 40, 40))
    a.r(16, 74, 20, 6, escuro, K)


def psx(a):
    cinza, claro, escuro = (186, 186, 190), (208, 208, 212), (110, 110, 116)
    a.sombra(8, 112, 82)
    a.rr(8, 26, 112, 56, cinza, K, 4)
    a.r(9, 27, 110, 6, claro)
    a.o(18, 32, 54, 44, (170, 170, 176), K)       # tampa redonda
    a.o(26, 38, 38, 32, (196, 196, 200))
    a.o(41, 50, 8, 8, escuro)
    a.r(82, 36, 28, 10, escuro, K)               # botões
    a.r(84, 38, 7, 6, (90, 90, 96))
    a.r(101, 38, 7, 6, (90, 90, 96))
    a.r(82, 52, 28, 4, (150, 150, 156))
    a.r(84, 66, 10, 8, escuro, K)                # portas
    a.r(98, 66, 10, 8, escuro, K)
    a.r(112, 38, 2, 2, (60, 210, 80))


def atari2600(a):
    preto, madeira, mescuro, prata = (34, 30, 30), (150, 90, 44), (110, 64, 30), (190, 190, 196)
    a.sombra(6, 116, 82)
    a.r(6, 40, 116, 42, preto, K)
    a.r(6, 62, 116, 20, madeira, K)              # frente de madeira
    for i in range(3):
        a.r(7, 66 + 5 * i, 114, 1, mescuro)
    a.r(36, 26, 56, 20, (24, 22, 22), K)         # parte elevada
    a.r(48, 28, 32, 6, (10, 10, 10), K)          # entrada do cartucho
    for i in range(6):
        a.r(40 + 8 * i, 38, 4, 4, (60, 54, 54))
    for i, x in enumerate((12, 24, 98, 110)):    # chaves
        a.r(x, 46, 6, 12, prata, K)
        a.r(x + 1, 47 + (6 if i % 2 else 0), 4, 4, (90, 90, 96))


# ---------------------------------------------------------------------------------------- portáteis
def gb(a, corpo=(200, 200, 192), tela_moldura=(90, 90, 104), tela=(140, 160, 60), botao=(150, 30, 80)):
    a.sombra(36, 56, 90)
    a.rr(36, 4, 56, 86, corpo, K, 3)
    a.r(36, 4, 56, 1, K)
    a.r(42, 10, 44, 36, tela_moldura, K)
    a.r(48, 14, 32, 28, tela)
    a.r(50, 16, 12, 2, tuple(min(255, c + 30) for c in tela))
    a.dpad(44, 56)
    a.botao(70, 62, 7, botao)
    a.botao(79, 57, 7, botao)
    a.r(56, 76, 6, 2, (110, 110, 110))
    a.r(66, 76, 6, 2, (110, 110, 110))
    for i in range(3):
        a.r(78 + 3 * i, 78 - 2 * i, 1, 6, (150, 150, 144))
    a.r(44, 21, 2, 2, (210, 40, 40))


def gbc(a):
    gb(a, corpo=(120, 80, 170), tela_moldura=(50, 50, 60), tela=(90, 150, 200), botao=(40, 40, 46))


def gba(a):
    corpo, claro = (90, 70, 170), (120, 100, 200)
    a.sombra(8, 112, 76)
    a.rr(8, 24, 112, 52, corpo, K, 10)
    a.r(20, 22, 22, 4, claro, K)                 # gatilhos
    a.r(86, 22, 22, 4, claro, K)
    a.r(38, 30, 52, 38, (40, 40, 50), K)         # tela
    a.r(42, 33, 44, 32, (100, 160, 220))
    a.r(44, 35, 14, 2, (150, 200, 240))
    a.dpad(16, 40, (40, 40, 50), 3)
    a.botao(98, 44, 7, (200, 200, 210))
    a.botao(106, 38, 7, (200, 200, 210))
    a.r(22, 62, 2, 2, (80, 220, 90))


def gamegear(a):
    corpo = (36, 36, 40)
    a.sombra(8, 112, 78)
    a.rr(8, 26, 112, 52, corpo, K, 12)
    a.r(38, 32, 52, 40, (20, 20, 24), K)
    a.r(42, 36, 44, 32, (60, 150, 90))
    a.dpad(16, 42, (70, 70, 76), 3)
    a.botao(98, 48, 8, (60, 90, 200))
    a.botao(108, 42, 8, (60, 90, 200))
    a.r(100, 34, 8, 4, (200, 40, 50), K)


# ---------------------------------------------------------------------------------------- fliperama e outros
def fliperama(a, lateral=(40, 60, 150), marquise=(250, 200, 40)):
    a.sombra(36, 56, 92)
    a.r(36, 2, 56, 90, lateral, K)               # gabinete
    a.r(40, 6, 48, 12, marquise, K)              # letreiro
    a.r(44, 10, 40, 4, tuple(max(0, c - 60) for c in marquise))
    a.r(40, 20, 48, 34, (20, 20, 24), K)         # tela
    a.r(43, 23, 42, 28, (30, 40, 90))
    for x, y, c in ((48, 30, (240, 80, 80)), (60, 38, (80, 220, 120)), (72, 28, (250, 220, 80)), (54, 44, (240, 240, 240))):
        a.r(x, y, 4, 4, c)
    a.r(38, 56, 52, 14, (70, 70, 80), K)         # painel
    a.r(46, 58, 2, 6, (30, 30, 30))              # alavanca
    a.botao(44, 56, 6, (220, 40, 40))
    for i, c in enumerate(((240, 60, 60), (250, 200, 40), (60, 140, 240))):
        a.botao(62 + 8 * i, 61, 6, c)
    a.r(56, 76, 16, 8, (30, 30, 34), K)          # fichas
    a.r(60, 78, 2, 4, (250, 200, 40))
    a.r(66, 78, 2, 4, (250, 200, 40))


def arcade(a):
    fliperama(a)


def mame(a):
    fliperama(a, lateral=(140, 40, 40), marquise=(120, 220, 250))


def doom(a):
    # monitor CRT com uma cena vermelha
    bege = (200, 192, 170)
    a.sombra(16, 96, 88)
    a.r(16, 8, 96, 72, bege, K)
    a.r(22, 14, 84, 58, (30, 30, 34), K)
    a.r(25, 17, 78, 52, (120, 20, 16))
    a.r(25, 52, 78, 17, (70, 40, 30))
    for i in range(6):
        a.r(30 + 12 * i, 44 - (i % 2) * 4, 6, 10 + (i % 2) * 4, (60, 10, 8))
    a.r(56, 50, 16, 18, (90, 90, 90), K)          # arma
    a.r(60, 46, 8, 6, (120, 120, 120), K)
    a.r(44, 80, 40, 8, bege, K)                  # pé


def ports(a):
    doom(a)


def nativos(a):
    # controle genérico (os jogos nativos usam o controle Xbox)
    corpo = (60, 60, 66)
    a.sombra(14, 100, 84)
    a.rr(14, 34, 100, 36, corpo, K, 10)
    a.rr(14, 52, 30, 32, corpo, K, 8)            # empunhaduras
    a.rr(84, 52, 30, 32, corpo, K, 8)
    a.r(16, 36, 96, 2, (84, 84, 92))
    a.dpad(26, 44, (30, 30, 34), 4)
    a.o(48, 56, 12, 12, (30, 30, 34), K)         # analógicos
    a.o(68, 56, 12, 12, (30, 30, 34), K)
    for x, y, c in ((92, 40, (250, 200, 40)), (84, 47, (60, 140, 240)), (100, 47, (220, 50, 50)), (92, 54, (70, 200, 80))):
        a.botao(x, y, 7, c)
    a.o(58, 40, 12, 10, (200, 200, 210), K)


def midia(a):
    # TV com o símbolo de "play"
    a.sombra(10, 108, 86)
    a.r(10, 8, 108, 72, (40, 40, 44), K)
    a.r(16, 14, 96, 60, (20, 20, 24), K)
    a.r(18, 16, 92, 56, (40, 90, 170))
    a.r(18, 16, 92, 6, (70, 120, 200))
    for i in range(16):                          # triângulo de "play"
        a.r(54 + i, 28 + i // 2, 1, 32 - i, (245, 245, 245))
    a.r(58, 80, 12, 4, (40, 40, 44), K)
    a.r(44, 84, 40, 4, (40, 40, 44), K)


def colecao(a, cor, simbolo):
    # pilha de cartuchos com um símbolo
    for i, c in enumerate(((120, 120, 130), (150, 150, 160), cor)):
        x, y = 30 + 6 * i, 14 + 8 * i
        a.r(x, y, 56, 64, c, K)
        a.r(x + 6, y + 6, 44, 30, tuple(max(0, v - 50) for v in c), K)
    simbolo(a, 60, 41)   # centro da etiqueta do cartucho da frente


def estrela(a, x, y):
    linhas = ["....##....", "....##....", "...####...", "##########", ".########.", "..######..",
              "..######..", ".###..###.", ".##....##.", "##......##"]
    for j, l in enumerate(linhas):
        for i, ch in enumerate(l):
            if ch == "#":
                a.r(x + 2 * i, y + 2 * j, 2, 2, (250, 220, 60))


def relogio(a, x, y):
    a.o(x, y, 20, 20, (240, 240, 240), K)
    a.r(x + 9, y + 4, 2, 7, K)
    a.r(x + 9, y + 9, 6, 2, K)


def tudo(a, x, y):
    for j in range(3):
        for i in range(3):
            a.r(x + 7 * i, y + 7 * j, 5, 5, (240, 240, 240))


def auto_allgames(a):
    colecao(a, (60, 150, 90), tudo)


def auto_favorites(a):
    colecao(a, (200, 70, 60), estrela)


def auto_lastplayed(a):
    colecao(a, (60, 110, 190), relogio)


def custom_collections(a):
    colecao(a, (150, 90, 180), tudo)


ARTES = {
    "nes": nes, "snes": snes, "n64": n64, "gb": gb, "gbc": gbc, "gba": gba, "gamegear": gamegear,
    "mastersystem": mastersystem, "megadrive": megadrive, "segacd": segacd,
    "pcengine": pcengine, "pcenginecd": pcenginecd, "psx": psx, "atari2600": atari2600,
    "arcade": arcade, "mame": mame, "ports": ports, "doom": doom, "nativos": nativos, "midia": midia,
    "auto-allgames": auto_allgames, "auto-favorites": auto_favorites,
    "auto-lastplayed": auto_lastplayed, "custom-collections": custom_collections,
}

if __name__ == "__main__":
    tema = sys.argv[1]
    feitas = []
    for nome, f in ARTES.items():
        pasta = os.path.join(tema, nome)
        if not os.path.isdir(pasta):
            continue
        a = Arte()
        f(a)
        a.im.save(os.path.join(pasta, "console.png"), optimize=True)
        feitas.append((nome, a.im))
    print(len(feitas), "artes")
    if len(sys.argv) > 2:
        z, col = 2, 6
        lin = (len(feitas) + col - 1) // col
        folha = Image.new("RGBA", (col * W * z, lin * H * z), (0, 0, 0, 255))
        for i, (_, im) in enumerate(feitas):
            folha.alpha_composite(im.resize((W * z, H * z), Image.NEAREST), ((i % col) * W * z, (i // col) * H * z))
        folha.save(sys.argv[2])
