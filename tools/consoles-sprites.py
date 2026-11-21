#!/usr/bin/env python3
# BTV9: arte dos sistemas na lista do ES (theme/minui/<sistema>/console.png, 96x96, mostrada em 2x).
# Fonte: "2D Arcade & Consoles Sprites - 93 Pack" (Polyy.AI, https://polyyai.itch.io/2d-arcade-consoles-sprites-93-pack),
# licença CC0 1.0. Cada folha tem 8x4 quadros de 96 px (30 usados) com a rotação completa do objeto, paleta
# "16-bit", luz "studio". O console.png é a folha inteira: o tema a anima (frameGrid/frameCount/frameRate, fork
# do ES). "TV e mídia" não tem objeto no pacote: é uma imagem parada de 96x96 desenhada aqui.
#   consoles-sprites.py PACOTE.zip PASTA_DO_TEMA [folha.png]
import io, os, sys, zipfile
from PIL import Image, ImageDraw

QUADRO = 2   # só para a folha de revisão
MAPA = {
    "nes": "console_frontloader_grey",
    "snes": "console_curved_grey_purple",
    "n64": "controller_three_grip",
    "gb": "handheld_grey_brick",
    "gbc": "handheld_teal_colour_purple",
    "gba": "handheld_wide_purple",
    "gamegear": "handheld_colour_landscape",
    "mastersystem": "controller_rect_dpad",   # o console preto some no fundo preto
    "megadrive": "console_16bit_black",
    "segacd": "console_charcoal_cartridge",
    "pcengine": "console_white_disc_small",
    "pcenginecd": "console_grey_disc_flat",
    "psx": "controller_dual_stick",
    "atari2600": "console_woodfront_toggles",
    "arcade": "arcade_upright_neon_red",
    "mame": "arcade_upright_woodgrain",
    "ports": "lightgun_orange",
    "doom": "lightgun_orange",
    "nativos": "controller_dual_stick_green",
    "auto-allgames": "cartridge_art_starship",
    "auto-favorites": "cartridge_art_dragon",
    "auto-lastplayed": "cartridge_art_sunset",
    "custom-collections": "cartridge_art_wizard",
}


def tv():
    """TV com o símbolo de "play", 96x96, no mesmo estilo de volume simples"""
    im = Image.new("RGBA", (96, 96), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    k = (20, 20, 22)
    d.rectangle([6, 14, 89, 73], fill=k)                     # moldura
    d.rectangle([7, 15, 88, 72], fill=(52, 52, 58))
    d.rectangle([7, 15, 88, 17], fill=(78, 78, 86))
    d.rectangle([12, 20, 83, 67], fill=k)                    # tela
    d.rectangle([13, 21, 82, 66], fill=(40, 90, 170))
    d.rectangle([13, 21, 82, 25], fill=(70, 120, 200))
    for i in range(14):                                     # "play"
        d.line([40 + i, 30 + i // 2, 40 + i, 57 - i // 2], fill=(245, 245, 245))
    d.rectangle([42, 74, 53, 78], fill=k)                   # pé
    d.rectangle([30, 79, 65, 82], fill=k)
    d.rectangle([31, 79, 64, 81], fill=(52, 52, 58))
    return im


def main():
    pacote, tema = sys.argv[1], sys.argv[2]
    z = zipfile.ZipFile(pacote)
    feitas = []
    for sistema in sorted(os.listdir(tema)):
        pasta = os.path.join(tema, sistema)
        if not os.path.isdir(pasta) or sistema.startswith("_"):
            continue
        if sistema == "midia":
            im = tv()
        elif sistema in MAPA:
            im = Image.open(io.BytesIO(z.read(f"sprite/96px_studio/{MAPA[sistema]}_16-bit.png"))).convert("RGBA")
            if im.size != (768, 384):
                sys.exit(f"{MAPA[sistema]}: folha de tamanho inesperado {im.size}")
        else:
            print("sem arte:", sistema)
            continue
        im.save(os.path.join(pasta, "console.png"), optimize=True)
        feitas.append(im.crop(((QUADRO % 8) * 96, (QUADRO // 8) * 96, (QUADRO % 8 + 1) * 96, (QUADRO // 8 + 1) * 96))
                      if im.size == (768, 384) else im)
    print(len(feitas), "artes")
    if len(sys.argv) > 3:
        col = 6
        f = Image.new("RGBA", (col * 192, ((len(feitas) + col - 1) // col) * 192), (0, 0, 0, 255))
        for i, im in enumerate(feitas):
            f.alpha_composite(im.resize((192, 192), Image.NEAREST), ((i % col) * 192, (i // col) * 192))
        f.save(sys.argv[3])


if __name__ == "__main__":
    main()
