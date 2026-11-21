#!/usr/bin/env python3
# BTV9: arte dos sistemas na lista do ES (theme/minui/<sistema>/console.png, 96x96, mostrada em 2x).
# Fonte: "2D Arcade & Consoles Sprites - 93 Pack" (Polyy.AI, https://polyyai.itch.io/2d-arcade-consoles-sprites-93-pack),
# licença CC0 1.0. Cada folha tem 8x4 quadros de 96 px (30 usados) com a rotação completa do objeto, paleta
# "16-bit", luz "studio". O console.png é a folha inteira: o tema a anima (frameGrid/frameCount/frameRate, fork
# do ES). "TV e mídia" e Doom vêm do "3D Retro Tech Pack" (Polyy.AI, https://polyyai.itch.io/3d-retro-tech-pack,
# CC0 1.0): os 30 quadros do GIF giratório do objeto, reduzidos a 96 px e a uma paleta única de 32 cores.
#   consoles-sprites.py PACOTE.zip PACOTE_3D.zip PASTA_DO_TEMA [folha.png]
import io, os, sys, zipfile
from PIL import Image

QUADRO = 2   # só para a folha de revisão
MAPA_3D = {
    "midia": "02_crt_tv_portable_cream",
    "ports": "21_home_computer_keyboard",   # tema do sistema Doom
}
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
    "psx": "console_grey_disc_flat",
    "atari2600": "console_woodfront_toggles",
    "arcade": "arcade_upright_neon_red",
    "mame": "arcade_upright_woodgrain",
    "nativos": "controller_dual_stick_green",
    "auto-allgames": "cartridge_art_starship",
    "auto-favorites": "cartridge_art_dragon",
    "auto-lastplayed": "cartridge_art_sunset",
    "custom-collections": "cartridge_art_wizard",
}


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
    pacote, pacote_3d, tema = sys.argv[1:4]
    z = zipfile.ZipFile(pacote)
    feitas = []
    for sistema in sorted(os.listdir(tema)):
        pasta = os.path.join(tema, sistema)
        if not os.path.isdir(pasta) or sistema.startswith("_"):
            continue
        if sistema in MAPA_3D:
            im = gif_3d(pacote_3d, MAPA_3D[sistema])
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
    if len(sys.argv) > 4:
        col = 6
        f = Image.new("RGBA", (col * 192, ((len(feitas) + col - 1) // col) * 192), (0, 0, 0, 255))
        for i, im in enumerate(feitas):
            f.alpha_composite(im.resize((192, 192), Image.NEAREST), ((i % col) * 192, (i // col) * 192))
        f.save(sys.argv[4])


if __name__ == "__main__":
    main()
