#!/usr/bin/env python3
"""Filmes e séries no Kodi, com cara de Stremio (docs/08-kodi.md): instala a skin Arctic Fuse 2, o TMDb Helper e o
Jacktook com as dependências, liga todos no banco de complementos do Kodi e troca a skin.

    python3 -I kodi-filmes.py CASA      (como root; o install.sh chama com --kodi-filmes)

Os complementos vêm dos repositórios do autor de cada um e do oficial do Kodi, na versão mais nova que roda no
Kodi 21. O que já está instalado numa versão igual ou mais nova fica como está; depois o próprio Kodi atualiza.
O Kodi precisa estar fechado (se estiver aberto, ele é fechado pelo JSON-RPC) e já ter sido aberto uma vez, porque
o banco de complementos só existe depois disso. Sem ele, os complementos são baixados e o script sai com código 3.
"""
import glob
import gzip
import hashlib
import io
import json
import os
import re
import shutil
import socket
import sqlite3
import subprocess
import sys
import tempfile
import time
import urllib.request
import xml.etree.ElementTree as ET
import zipfile
from datetime import datetime

RAIZES = ["skin.arctic.fuse.2", "plugin.video.themoviedb.helper", "plugin.video.jacktook",
          "repository.jurialmunkey", "repository.jacktook"]
SKIN = "skin.arctic.fuse.2"

# As pastas que cada repositório usa no Kodi 21 (Omega), como no addon.xml dele:
# (origem gravada no banco, índice addons.xml, pasta dos zips, hash publicado ao lado de cada zip)
JM = "https://raw.githubusercontent.com/jurialmunkey/repository.jurialmunkey/master/"
JT = "https://raw.githubusercontent.com/Sam-Max/repository.jacktook/master/repo/zips/"
KODI = "https://mirrors.kodi.tv/addons/omega/"
FONTES = [
    ("repository.jurialmunkey", JM + "repo/zips/addons.xml", JM + "repo/zips/", None),
    ("repository.jurialmunkey", JM + "omega/zips/addons.xml", JM + "omega/zips/", None),
    ("repository.jacktook", JT + "addons.xml", JT, None),
    ("repository.xbmc.org", KODI + "addons.xml.gz", KODI, "sha256"),
]
# repositórios que não estão no próprio índice: o zip fica na página de instalação ("fonte" no Kodi)
PAGINAS = [("repository.jacktook", "https://sam-max.github.io/repository.jacktook/")]
SISTEMA = "/usr/share/kodi/addons"
AGENTE = {"User-Agent": "btv9-gamebox"}


def baixar(url, tentativas=3):
    for i in range(tentativas):
        try:
            with urllib.request.urlopen(urllib.request.Request(url, headers=AGENTE), timeout=120) as r:
                return r.read()
        except OSError:
            if i == tentativas - 1:
                raise
            time.sleep(3)


def chave_versao(v):
    """Ordem das versões do Kodi: 1.0~beta1 < 1.0 < 1.0+matrix.1 (partes numéricas comparadas como números)."""
    base, _, pre = v.partition("~")
    partes = lambda s: [(0, int(t), "") if t.isdigit() else (1, 0, t) for t in re.findall(r"\d+|\D+", s)]
    return (partes(base), 0 if pre else 1, partes(pre))


def ler_addon(xml):
    raiz = ET.fromstring(xml) if isinstance(xml, (bytes, str)) else xml
    imports = [(i.get("addon"), i.get("version") or "0.0.0", i.get("optional") == "true")
               for i in raiz.findall("requires/import")]
    abi = raiz.find("backwards-compatibility")
    return dict(id=raiz.get("id"), versao=raiz.get("version"), imports=imports,
                abi=abi.get("abi") if abi is not None else None)


def instalados(pasta):
    r = {}
    for f in glob.glob(os.path.join(pasta, "*", "addon.xml")):
        try:
            a = ler_addon(open(f, "rb").read())
            r[a["id"]] = a
        except ET.ParseError:
            pass
    return r


def roda_neste_kodi(a, sistema):
    """Como o Kodi decide: cada xbmc.*/kodi.* pedido precisa estar entre o ABI e a versão que este Kodi traz."""
    for dep, versao, opcional in a["imports"]:
        s = sistema.get(dep)
        if s is None or not dep.startswith(("xbmc.", "kodi.")):
            continue
        if chave_versao(versao) > chave_versao(s["versao"]):
            return False
        if s["abi"] and chave_versao(versao) < chave_versao(s["abi"]):
            return False
    return True


def kodi_aberto():
    return subprocess.run(["pgrep", "-x", "kodi.bin"], capture_output=True).returncode == 0


def fechar_kodi():
    if not kodi_aberto():
        return
    print("o Kodi está aberto: fechando (as configurações dele são gravadas ao sair)")
    try:
        with socket.create_connection(("127.0.0.1", 9090), timeout=5) as s:
            s.sendall(json.dumps({"jsonrpc": "2.0", "method": "Application.Quit", "id": 1}).encode())
    except OSError:
        pass
    for _ in range(90):  # o serviço de atualização do Jacktook segura a saída por até ~40 s
        if not kodi_aberto():
            return
        time.sleep(1)
    sys.exit("ERRO: o Kodi não fechou; feche ele (Energia → Sair) e rode de novo")


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    kodi = os.path.join(sys.argv[1], ".kodi")
    pasta_addons = os.path.join(kodi, "addons")
    dados = os.path.join(kodi, "userdata")
    fechar_kodi()

    sistema = instalados(SISTEMA)
    usuario = instalados(pasta_addons)

    # índices: de cada complemento, a versão mais nova que roda neste Kodi, entre todas as fontes
    candidatos = {}
    for origem, indice, pasta, hashes in FONTES:
        xml = baixar(indice)
        if indice.endswith(".gz"):
            xml = gzip.decompress(xml)
        for el in ET.fromstring(xml).findall("addon"):
            a = ler_addon(el)
            if not roda_neste_kodi(a, sistema):
                continue
            atual = candidatos.get(a["id"])
            if atual is None or chave_versao(a["versao"]) > chave_versao(atual["versao"]):
                a.update(origem=origem, url=f"{pasta}{a['id']}/{a['id']}-{a['versao']}.zip", hashes=hashes)
                candidatos[a["id"]] = a

    for i, pagina in PAGINAS:
        versoes = re.findall(rf'href="{re.escape(i)}-([0-9][^"/]*)\.zip"', baixar(pagina).decode())
        if i not in candidatos and versoes:
            v = max(versoes, key=chave_versao)
            candidatos[i] = dict(id=i, versao=v, imports=[], abi=None, origem="", url=f"{pagina}{i}-{v}.zip",
                                 hashes=None)

    # a árvore de dependências obrigatórias (as opcionais o Kodi baixa sozinho quando precisar); o que já está
    # instalado numa versão mais velha que a do repositório é atualizado
    baixar_lista, ligar, vistos = [], {}, set()

    def visitar(i, minima="0.0.0"):
        if i in vistos or i.startswith(("xbmc.", "kodi.")):
            return
        vistos.add(i)
        s = sistema.get(i)
        if s and chave_versao(s["versao"]) >= chave_versao(minima):
            return
        a, u = candidatos.get(i), usuario.get(i)
        if a and (u is None or chave_versao(a["versao"]) > chave_versao(u["versao"])):
            baixar_lista.append(a)
            info = a
        elif u:
            info = u
        else:
            sys.exit(f"ERRO: {i} não está em nenhum repositório (para o Kodi 21)")
        # o repositório de cada autor fica sem origem, como quando é instalado por zip
        ligar[i] = "" if i.startswith("repository.") or a is None else a["origem"]
        for dep, versao, opcional in info["imports"]:
            if not opcional:
                visitar(dep, versao)

    for r in RAIZES:
        visitar(r)

    os.makedirs(pasta_addons, exist_ok=True)
    for i in sorted(set(ligar) - {a["id"] for a in baixar_lista}):
        print(f"  {i} {usuario[i]['versao']}: já instalado")
    with tempfile.TemporaryDirectory() as tmp:
        for a in baixar_lista:
            i, v = a["id"], a["versao"]
            z = baixar(a["url"])
            if a["hashes"]:
                esperado = baixar(f"{a['url']}.{a['hashes']}").decode().split()[0].lower()
                if hashlib.new(a["hashes"], z).hexdigest() != esperado:
                    sys.exit(f"ERRO: {i}-{v}.zip não confere com o {a['hashes']} do repositório")
            # uma pasta só no zip; o nome dela pode diferir do id (resource.font.robotocjksc vem em robotcjksc/)
            with zipfile.ZipFile(io.BytesIO(z)) as zf:
                topo = {n.split("/", 1)[0] for n in zf.namelist()}
                if len(topo) != 1:
                    sys.exit(f"ERRO: {i}-{v}.zip não tem uma pasta só")
                zf.extractall(os.path.join(tmp, i))
            pasta = os.path.join(tmp, i, topo.pop())
            if ler_addon(open(os.path.join(pasta, "addon.xml"), "rb").read())["id"] != i:
                sys.exit(f"ERRO: o addon.xml de {i}-{v}.zip é de outro complemento")
            alvo = os.path.join(pasta_addons, i)
            shutil.rmtree(alvo, ignore_errors=True)
            shutil.move(pasta, alvo)
            print(f"  {i} {v}: instalado")

    bancos = sorted(glob.glob(os.path.join(dados, "Database", "Addons*.db")),
                    key=lambda f: int(re.sub(r"\D", "", os.path.basename(f)) or 0))
    if not bancos:
        print("o Kodi ainda não foi aberto nesta conta: os complementos foram baixados, mas ficam desligados")
        sys.exit(3)

    # ligar no banco (é o que o Kodi faz ao instalar pelo repositório); a origem permite as atualizações
    db = bancos[-1]
    if not os.path.exists(db + ".antes-filmes"):
        shutil.copy2(db, db + ".antes-filmes")
    agora = datetime.now().strftime("%Y-%m-%d %H:%M:%S")
    con = sqlite3.connect(db)
    with con:
        for i, origem in sorted(ligar.items()):
            con.execute("INSERT INTO installed (addonID, enabled, installDate, origin, disabledReason) "
                        "VALUES (?, 1, ?, ?, 0) ON CONFLICT(addonID) DO UPDATE SET enabled = 1, disabledReason = 0, "
                        "origin = CASE WHEN IFNULL(origin, '') = '' THEN excluded.origin ELSE origin END",
                        (i, agora, origem))
    con.close()
    print(f"ligados no {os.path.basename(db)}: {len(ligar)} complementos")

    # o Play do TMDb Helper chama o Jacktook pelo arquivo de player que vem com ele
    player = os.path.join(pasta_addons, "plugin.video.jacktook", "jacktook.select.json")
    pasta_players = os.path.join(dados, "addon_data", "plugin.video.themoviedb.helper", "players")
    if os.path.exists(player):
        os.makedirs(pasta_players, exist_ok=True)
        shutil.copy2(player, pasta_players)

    # skin
    gui = os.path.join(dados, "guisettings.xml")
    if os.path.exists(gui):
        arvore = ET.parse(gui)
        raiz = arvore.getroot()
    else:
        raiz = ET.Element("settings", version="2")
        arvore = ET.ElementTree(raiz)
    el = raiz.find("setting[@id='lookandfeel.skin']")
    if el is None:
        el = ET.SubElement(raiz, "setting", id="lookandfeel.skin")
    if el.text != SKIN:
        if os.path.exists(gui) and not os.path.exists(gui + ".antes-filmes"):
            shutil.copy2(gui, gui + ".antes-filmes")
        el.text = SKIN
        el.attrib.pop("default", None)
        arvore.write(gui, encoding="utf-8", xml_declaration=False)
    print(f"skin: {SKIN}")


if __name__ == "__main__":
    main()
