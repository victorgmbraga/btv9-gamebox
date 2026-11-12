#!/usr/bin/env python3
"""Grava a EDID da TV num arquivo, para o kernel usar no lugar da lida pelo HDMI (ver docs/07, "Preto acinzentado").

Algumas TVs recentes têm EDID de 4 blocos (campo HF-EEODB). O HDMI do S905X lê os blocos 2 e 3 corrompidos e o
kernel descarta a EDID inteira: a saída vira DVI, sem o aviso de faixa de cor, e o preto fica cinza.
Este script lê só os blocos 0 e 1 (byte a byte, duas vezes), tira o HF-EEODB e grava uma EDID de 2 blocos.
Os blocos 2 e 3 só têm recursos de 4K/HDMI 2.1, que não são usados em 720p.

Uso, no aparelho, como root (precisa do pacote i2c-tools):
  python3 -I edid-tv.py [/usr/lib/firmware/edid/btv9-tv.bin]
"""
import glob
import subprocess
import sys

SAIDA = sys.argv[1] if len(sys.argv) > 1 else "/usr/lib/firmware/edid/btv9-tv.bin"


def barramento():
    for d in glob.glob("/sys/bus/i2c/devices/i2c-*"):
        with open(d + "/name") as f:
            if "HDMI" in f.read():
                return d.rsplit("-", 1)[1]
    sys.exit("barramento I2C do HDMI não encontrado")


def ler(bus):
    subprocess.run(["i2cget", "-y", bus, "0x50", "0"], capture_output=True)  # a 1ª leitura às vezes vem errada
    out = []
    for i in range(256):
        r = subprocess.run(["i2cget", "-y", bus, "0x50", str(i)], capture_output=True, text=True)
        if r.returncode:
            sys.exit(f"falha lendo o byte {i}: {r.stderr.strip()}")
        out.append(int(r.stdout, 16))
    return bytearray(out)


def soma(b):
    return sum(b) % 256


bus = barramento()
a, b = ler(bus), ler(bus)
if a != b:
    sys.exit("duas leituras diferentes da EDID; tente de novo")
base, cta = a[:128], a[128:]
if base[:8] != bytes.fromhex("00ffffffffffff00") or soma(base) or soma(cta):
    sys.exit("EDID inválida (cabeçalho ou checksum)")
if base[126] == 0 or cta[0] != 0x02:
    sys.exit("a TV não tem bloco CTA-861: este script não se aplica")

# tira o bloco de dados HF-EEODB (tag estendida 0x78) da lista de blocos de dados do CTA
dtd = cta[2]
blocos, i, removido = bytearray(), 4, False
while i < dtd:
    tam = cta[i] & 31
    blk = cta[i:i + 1 + tam]
    if cta[i] >> 5 == 7 and tam >= 1 and cta[i + 1] == 0x78:
        removido = True
    else:
        blocos += blk
    i += 1 + tam
novo = cta[:4] + blocos + cta[dtd:127]
novo[2] = 4 + len(blocos)
novo += bytes(127 - len(novo))
novo.append((-sum(novo)) % 256)

base[126] = 1  # só 1 extensão
base[127] = (-sum(base[:127])) % 256

with open(SAIDA, "wb") as f:
    f.write(bytes(base) + bytes(novo))
print(f"gravado {SAIDA} (HF-EEODB {'removido' if removido else 'não existia'})")
