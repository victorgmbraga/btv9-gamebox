#!/usr/bin/env python3
# BTV9: baixa a tela de cada jogo (captura da jogabilidade, "Named_Snaps" do acervo libretro-thumbnails no
# GitHub) para <pasta do sistema>/media/<nome da ROM>.png, que o EmulationStation mostra à direita da lista.
#   baixar-telas.py [PASTA_DOS_JOGOS] [sistema ...]    (padrão: /media/JOGOS, todos os sistemas)
# Só baixa o que falta: rode de novo depois de acrescentar jogos. Os nomes sem imagem vão para
# <pasta>/media/sem-tela.txt. Arcade e MAME: o nome curto do .zip vira título pelo DAT do FBNeo.
import concurrent.futures, json, os, re, sys, time, urllib.parse, urllib.request
import xml.etree.ElementTree as ET

RAIZ = sys.argv[1] if len(sys.argv) > 1 else "/media/JOGOS"
SO = set(sys.argv[2:])
REPOS = {
    "nes": ["Nintendo_-_Nintendo_Entertainment_System"],
    "snes": ["Nintendo_-_Super_Nintendo_Entertainment_System"],
    "gb": ["Nintendo_-_Game_Boy"],
    "gbc": ["Nintendo_-_Game_Boy_Color"],
    "gba": ["Nintendo_-_Game_Boy_Advance"],
    "n64": ["Nintendo_-_Nintendo_64"],
    "mastersystem": ["Sega_-_Master_System_-_Mark_III"],
    "gamegear": ["Sega_-_Game_Gear"],
    "megadrive": ["Sega_-_Mega_Drive_-_Genesis"],
    "segacd": ["Sega_-_Mega-CD_-_Sega_CD"],
    "pcengine": ["NEC_-_PC_Engine_-_TurboGrafx_16"],
    "pcenginecd": ["NEC_-_PC_Engine_CD_-_TurboGrafx-CD"],
    "psx": ["Sony_-_PlayStation"],
    "atari2600": ["Atari_-_2600"],
    "arcade": ["FBNeo_-_Arcade_Games", "MAME"],
    "mame": ["FBNeo_-_Arcade_Games", "MAME"],
    "doom": ["DOOM"],
}
ARCADE = {"arcade", "mame"}
IGNORAR_EXT = {".txt", ".xml", ".dat", ".png", ".jpg", ".cfg", ".srm", ".state", ".sav", ".m3u.bak"}
REGIOES = ["usa", "world", "europe", "brazil", "japan"]
CACHE = os.path.join(RAIZ, ".btv9-cache")
UA = {"User-Agent": "btv9-gamebox"}
DAT_URL = ("https://raw.githubusercontent.com/libretro/FBNeo/master/dats/"
           "FinalBurn%20Neo%20(ClrMame%20Pro%20XML,%20Arcade%20only).dat")


def baixar(url, destino=None, tentativas=3):
    for i in range(tentativas):
        try:
            with urllib.request.urlopen(urllib.request.Request(url, headers=UA), timeout=60) as r:
                dados = r.read()
            if destino:
                tmp = destino + ".tmp"
                with open(tmp, "wb") as f:
                    f.write(dados)
                os.replace(tmp, destino)
            return dados
        except urllib.error.HTTPError as e:
            if e.code == 404:
                return None
            if i == tentativas - 1:
                raise
        except Exception:
            if i == tentativas - 1:
                raise
        time.sleep(2 * (i + 1))


def lista_repo(repo):
    """Nomes dos arquivos em Named_Snaps (2 chamadas à API do GitHub; guardado em cache por 7 dias)."""
    os.makedirs(CACHE, exist_ok=True)
    arq = os.path.join(CACHE, repo + ".json")
    if os.path.exists(arq) and time.time() - os.path.getmtime(arq) < 7 * 86400:
        return json.load(open(arq))
    api = "https://api.github.com/repos/libretro-thumbnails/" + repo + "/git/trees/"
    raiz = json.loads(baixar(api + "master"))
    sha = [x["sha"] for x in raiz["tree"] if x["path"] == "Named_Snaps"]
    nomes = []
    if sha:
        nomes = [x["path"] for x in json.loads(baixar(api + sha[0]))["tree"] if x["path"].endswith(".png")]
    json.dump(nomes, open(arq, "w"))
    return nomes


def sanear(nome):  # regra do libretro para nomes de arquivo
    return re.sub(r'[&*/:`<>?\\|"]', "_", nome)


def titulo(nome):
    s = nome.lower()
    s = re.sub(r"\(.*?\)|\[.*?\]", " ", s)
    s = s.replace("&", " and ").replace("_", " ")
    s = re.sub(r"^(.*?),\s*the\b", r"the \1", s)
    s = re.sub(r"[^a-z0-9]+", " ", s).strip()
    return re.sub(r"^the ", "", s)


def regioes(nome):
    tags = " ".join(re.findall(r"\((.*?)\)", nome.lower()))
    return [r for r in REGIOES if r in tags]


class Indice:
    def __init__(self, repos):
        self.exato, self.por_titulo = {}, {}
        for repo in repos:
            for arq in lista_repo(repo):
                base = arq[:-4]
                self.exato.setdefault(base.lower(), (repo, arq))
                self.por_titulo.setdefault(titulo(base), []).append((repo, arq))

    def achar(self, nome):
        e = self.exato.get(sanear(nome).lower())
        if e:
            return e
        cands = self.por_titulo.get(titulo(sanear(nome)))
        if not cands:
            return None
        quer = regioes(nome)
        def nota(c):
            n = c[1].lower()
            r = regioes(c[1])
            return (0 if (quer and set(quer) & set(r)) else 1,
                    min([REGIOES.index(x) for x in r] or [9]),
                    ("[bootleg]" in n or "hack" in n or "beta" in n or "proto" in n), len(n))
        return min(cands, key=nota)


def titulos_arcade():
    os.makedirs(CACHE, exist_ok=True)
    dat = os.path.join(CACHE, "fbneo-arcade.dat")
    if not os.path.exists(dat):
        print("baixando o DAT do FBNeo...", flush=True)
        baixar(DAT_URL, dat)
    return {g.get("name"): (g.findtext("description") or "") for g in ET.parse(dat).getroot().iter("game")}


def nomes_gamelist(pasta):
    arq = os.path.join(pasta, "gamelist.xml")
    if not os.path.exists(arq):
        return {}
    try:
        return {os.path.basename(g.findtext("path") or ""): g.findtext("name") or ""
                for g in ET.parse(arq).getroot().iter("game")}
    except ET.ParseError:
        return {}


def main():
    total_novas = 0
    desc = None
    for sistema, repos in REPOS.items():
        pasta = os.path.join(RAIZ, sistema)
        if (SO and sistema not in SO) or not os.path.isdir(pasta):
            continue
        roms = sorted(f for f in os.listdir(pasta)
                      if os.path.isfile(os.path.join(pasta, f)) and not f.startswith(".")
                      and os.path.splitext(f)[1].lower() not in IGNORAR_EXT)
        if not roms:
            continue
        media = os.path.join(pasta, "media")
        os.makedirs(media, exist_ok=True)
        faltam = [r for r in roms if not os.path.exists(os.path.join(media, os.path.splitext(r)[0] + ".png"))]
        if not faltam:
            print(f"{sistema}: {len(roms)} jogos, todas as telas já estão lá", flush=True)
            continue
        indice = Indice(repos)
        gl = nomes_gamelist(pasta) if sistema in ARCADE else {}
        if sistema in ARCADE and desc is None:
            desc = titulos_arcade()
        tarefas, sem = [], []
        for rom in faltam:
            stem = os.path.splitext(rom)[0]
            nomes = [stem]
            if sistema in ARCADE:
                nomes = [n for n in (desc.get(stem), gl.get(rom)) if n] or [stem]
            achado = next((a for a in (indice.achar(n) for n in nomes) if a), None)
            if achado:
                repo, arq = achado
                url = ("https://raw.githubusercontent.com/libretro-thumbnails/" + repo + "/master/Named_Snaps/"
                       + urllib.parse.quote(arq))
                tarefas.append((url, os.path.join(media, stem + ".png"), rom))
            else:
                sem.append(rom)
        novas = 0
        with concurrent.futures.ThreadPoolExecutor(4) as ex:
            for rom, ok in zip([t[2] for t in tarefas], ex.map(lambda t: baixar(t[0], t[1]) is not None, tarefas)):
                if ok:
                    novas += 1
                else:
                    sem.append(rom)
        with open(os.path.join(media, "sem-tela.txt"), "w") as f:
            f.write("".join(r + "\n" for r in sorted(sem)))
        total_novas += novas
        print(f"{sistema}: {len(roms)} jogos, {novas} telas novas, {len(sem)} sem tela", flush=True)
    print(f"pronto: {total_novas} telas novas")


if __name__ == "__main__":
    main()
