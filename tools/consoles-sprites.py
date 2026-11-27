#!/usr/bin/env python3
# BTV9: arte dos sistemas na lista do ES (theme/minui/<sistema>/console.png, 96x96, mostrada em 2x).
# Fonte: "2D Arcade & Consoles Sprites - 93 Pack" (Polyy.AI, https://polyyai.itch.io/2d-arcade-consoles-sprites-93-pack),
# licença CC0 1.0. Cada folha tem 8x4 quadros de 96 px (30 usados) com a rotação completa do objeto, paleta
# "16-bit", luz "studio". O console.png é a folha inteira: o tema a anima (frameGrid/frameCount/frameRate, fork
# do ES). "TV e mídia" e Doom vêm do "3D Retro Tech Pack" (Polyy.AI, https://polyyai.itch.io/3d-retro-tech-pack,
# CC0 1.0): os 30 quadros do GIF giratório do objeto, reduzidos a 96 px e a uma paleta única de 32 cores.
# O monitor do Doom vem do pacote "crt_doom_estavel" (fornecido pelo autor do projeto): o mesmo monitor bege do
# 3D Retro Tech Pack com uma tela de DOOM (1993, © id Software), já numa folha 8x4 de 30 quadros de 96 px.
# Os controles de Mega Drive, Sega CD, Master System, PC Engine e PC Engine CD vêm do pacote
# "controles_prerender_360_v2" (fornecido pelo autor do projeto): 16 quadros de 96 px numa grade 4x4, 150 ms cada.
# Vão para as células 0 a 15 da folha 8x4; o theme.xml desses sistemas usa frameCount 16 e frameRate 6.6667.
# A célula 30 (livre) recebe o quadro 0 em preto e branco: é o ícone parado do carrossel (frameIdle no tema).
#   consoles-sprites.py PACOTE.zip PACOTE_3D.zip PACOTE_CONTROLES.zip PACOTE_DOOM.zip PASTA_DO_TEMA [folha.png]
#   consoles-sprites.py --parado PASTA_DO_TEMA     só refaz a célula 30 das folhas que já estão no tema
#   consoles-sprites.py --controles PACOTE_CONTROLES.zip PASTA_DO_TEMA     só refaz os cinco controles do pacote
#   consoles-sprites.py --doom PACOTE_DOOM.zip PASTA_DO_TEMA     só refaz o monitor do Doom
import colorsys, io, os, sys, zipfile
from PIL import Image

QUADRO = 2   # só para a folha de revisão
MAPA_3D = {
    "midia": "02_crt_tv_portable_cream",
}


def _hsv(r, g, b):
    return colorsys.rgb_to_hsv(r / 255, g / 255, b / 255)


def _rgb(h, s, v):
    return tuple(round(x * 255) for x in colorsys.hsv_to_rgb(h, s, min(v, 1)))


def clarear(r, g, b):   # peças pretas que sumiriam no fundo preto
    h, s, v = _hsv(r, g, b)
    return _rgb(.62, .12, .16 + v * .5) if s < .25 else (r, g, b)


# Consoles: o controle do sistema (Sega e PC Engine: ver MAPA_CONTROLES).
# Portáteis não têm controle separado e fliperamas ficam com o gabinete: os dois continuam como o próprio aparelho.
MAPA = {
    "nes": "controller_rect_dpad",
    "snes": "controller_curved_fourbutton",
    "n64": "controller_three_grip",
    "gb": "handheld_grey_brick",
    "gbc": "handheld_teal_colour_purple",
    "gba": "handheld_wide_purple",
    "gamegear": "handheld_colour_landscape",
    "psx": "controller_dual_stick",
    "atari2600": ("controller_joystick_black", clarear),
    "arcade": "arcade_upright_neon_red",
    "mame": "arcade_upright_woodgrain",
    "nativos": "controller_dual_stick_green",
    "auto-allgames": "cartridge_art_starship",
    "auto-favorites": "cartridge_art_dragon",
    "auto-lastplayed": "cartridge_art_sunset",
    "custom-collections": "cartridge_art_wizard",
}


PARADO = 30   # célula do quadro parado (preto e branco)
# Folhas cujo quadro 0 mostra o objeto de lado: a rotação começa neste quadro (o da frente).
FRENTE = {"custom-collections": 8, "gb": 8, "nes": 22}
MAPA_CONTROLES = {
    "megadrive": "mega_drive",
    "segacd": "sega_cd",
    "mastersystem": "master_system",
    "pcengine": "pc_engine",
    "pcenginecd": "pc_engine_cd",
}


def controle(pacote, nome):
    """Folha 4x4 de 16 quadros do pacote de controles -> células 0 a 15 da folha 8x4, alfa binário"""
    origem = Image.open(io.BytesIO(zipfile.ZipFile(pacote).read(
        f"controles_prerender_360_v2/{nome}/{nome}_spritesheet_96.png"))).convert("RGBA")
    if origem.size != (384, 384):
        sys.exit(f"{nome}: folha de tamanho inesperado {origem.size}")
    folha = Image.new("RGBA", (768, 384), (0, 0, 0, 0))
    for i in range(16):
        folha.paste(origem.crop(((i % 4) * 96, (i // 4) * 96, (i % 4 + 1) * 96, (i // 4 + 1) * 96)),
                    ((i % 8) * 96, (i // 8) * 96))
    folha.putalpha(folha.getchannel("A").point(lambda v: 255 if v >= 128 else 0))
    return folha


def comecar_em(im, inicio):
    """Reordena os 30 quadros da rotação para começar no quadro inicio"""
    quadros = [im.crop(((i % 8) * 96, (i // 8) * 96, (i % 8 + 1) * 96, (i // 8 + 1) * 96)) for i in range(30)]
    nova = im.copy()
    for i in range(30):
        x, y = (i % 8) * 96, (i // 8) * 96
        nova.paste(quadros[(i + inicio) % 30], (x, y))
    return nova


def com_parado(im):
    """Copia o quadro 0 para a célula PARADO, em tons de cinza (luminância), com o mesmo alfa"""
    q = im.crop((0, 0, 96, 96))
    cinza = q.convert("L").convert("RGBA")
    cinza.putalpha(q.getchannel("A"))
    x, y = (PARADO % 8) * 96, (PARADO // 8) * 96
    im.paste((0, 0, 0, 0), (x, y, x + 96, y + 96))
    im.paste(cinza, (x, y))
    return im


def doom(pacote):
    """Monitor do Doom (tema ports): folha 8x4 de 30 quadros de 96 px, com alfa binário"""
    im = Image.open(io.BytesIO(zipfile.ZipFile(pacote).read(
        "crt_doom_estavel/atlases/crt_doom_atlas_96.png"))).convert("RGBA")
    if im.size != (768, 384):
        sys.exit(f"crt_doom: folha de tamanho inesperado {im.size}")
    im.putalpha(im.getchannel("A").point(lambda v: 255 if v >= 128 else 0))
    return im


def gif_3d(pacote, nome):
    """Folha 8x4 de 96 px com a rotação do objeto, alfa binário e paleta comum a todos os quadros"""
    gif = Image.open(io.BytesIO(zipfile.ZipFile(pacote).read(f"3D_Retro_Tech_Pack/previews/{nome}.gif")))
    if gif.n_frames != 30:
        sys.exit(f"{nome}: {gif.n_frames} quadros, esperava 30")
    folha = Image.new("RGBA", (768, 384), (0, 0, 0, 0))
    for i in range(30):
        gif.seek(i)
        folha.paste(gif.convert("RGBA").resize((96, 96), Image.BOX), ((i % 8) * 96, (i // 8) * 96))
    alfa = folha.getchannel("A").point(lambda v: 255 if v >= 128 else 0)
    rgb = folha.convert("RGB")
    visiveis = [c for c, v in zip(rgb.getdata(), alfa.getdata()) if v]
    amostra = Image.new("RGB", (len(visiveis), 1))
    amostra.putdata(visiveis)
    paleta = amostra.quantize(32, method=Image.MEDIANCUT, dither=Image.NONE)
    final = rgb.quantize(palette=paleta, dither=Image.NONE).convert("RGBA")
    final.putalpha(alfa)
    return final


def main():
    if sys.argv[1] == "--parado":
        for sistema in sorted(os.listdir(sys.argv[2])):
            arq = os.path.join(sys.argv[2], sistema, "console.png")
            if os.path.isfile(arq):
                com_parado(Image.open(arq).convert("RGBA")).save(arq, optimize=True)
        return
    if sys.argv[1] == "--controles":
        for sistema, nome in MAPA_CONTROLES.items():
            com_parado(controle(sys.argv[2], nome)).save(os.path.join(sys.argv[3], sistema, "console.png"), optimize=True)
        return
    if sys.argv[1] == "--doom":
        com_parado(doom(sys.argv[2])).save(os.path.join(sys.argv[3], "ports", "console.png"), optimize=True)
        return
    pacote, pacote_3d, pacote_controles, pacote_doom, tema = sys.argv[1:6]
    z = zipfile.ZipFile(pacote)
    feitas = []
    for sistema in sorted(os.listdir(tema)):
        pasta = os.path.join(tema, sistema)
        if not os.path.isdir(pasta) or sistema.startswith("_"):
            continue
        if sistema == "ports":
            im = doom(pacote_doom)
        elif sistema in MAPA_3D:
            im = gif_3d(pacote_3d, MAPA_3D[sistema])
        elif sistema in MAPA_CONTROLES:
            im = controle(pacote_controles, MAPA_CONTROLES[sistema])
        elif sistema in MAPA:
            nome, cor = MAPA[sistema] if isinstance(MAPA[sistema], tuple) else (MAPA[sistema], None)
            im = Image.open(io.BytesIO(z.read(f"sprite/96px_studio/{nome}_16-bit.png"))).convert("RGBA")
            if im.size != (768, 384):
                sys.exit(f"{nome}: folha de tamanho inesperado {im.size}")
            if cor:
                im.putdata([(*cor(r, g, b), a) if a else (r, g, b, a) for r, g, b, a in im.getdata()])
        else:
            print("sem arte:", sistema)
            continue
        if sistema in FRENTE:
            im = comecar_em(im, FRENTE[sistema])
        com_parado(im).save(os.path.join(pasta, "console.png"), optimize=True)
        feitas.append(im.crop(((QUADRO % 8) * 96, (QUADRO // 8) * 96, (QUADRO % 8 + 1) * 96, (QUADRO // 8 + 1) * 96))
                      if im.size == (768, 384) else im)
    print(len(feitas), "artes")
    if len(sys.argv) > 6:
        col = 6
        f = Image.new("RGBA", (col * 192, ((len(feitas) + col - 1) // col) * 192), (0, 0, 0, 255))
        for i, im in enumerate(feitas):
            f.alpha_composite(im.resize((192, 192), Image.NEAREST), ((i % col) * 192, (i // col) * 192))
        f.save(sys.argv[6])


if __name__ == "__main__":
    main()
