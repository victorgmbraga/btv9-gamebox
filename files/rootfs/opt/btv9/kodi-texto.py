#!/usr/bin/env python3
"""Escreve no teclado do Kodi aberto na tela um texto lido da entrada padrão e confirma (JSON-RPC na porta 9090).
Serve para endereços e chaves compridos, que dão trabalho no controle remoto (docs/08-kodi.md):

    /opt/btv9/kodi-texto.py < arquivo.txt

O texto não aparece no terminal nem na lista de processos.
"""
import json
import socket
import sys

TECLADO = 10103


def rpc(metodo, params=None):
    pedido = {"jsonrpc": "2.0", "method": metodo, "id": 1}
    if params:
        pedido["params"] = params
    with socket.create_connection(("127.0.0.1", 9090), timeout=10) as s:
        s.sendall(json.dumps(pedido).encode())
        resposta, dec = b"", json.JSONDecoder()
        while True:
            parte = s.recv(65536)
            if not parte:
                raise OSError("o Kodi fechou a conexão")
            resposta += parte
            try:
                return dec.raw_decode(resposta.decode())[0]
            except ValueError:
                continue


texto = sys.stdin.read().strip()
if not texto:
    sys.exit("nada na entrada: use  /opt/btv9/kodi-texto.py < arquivo.txt")
try:
    janela = rpc("GUI.GetProperties", {"properties": ["currentwindow"]})["result"]["currentwindow"]["id"]
except (OSError, KeyError) as e:
    sys.exit(f"o Kodi não respondeu na porta 9090 ({e}); ele está aberto?")
if janela != TECLADO:
    sys.exit("abra primeiro o teclado do Kodi na tela (o campo onde o texto vai)")
r = rpc("Input.SendText", {"text": texto, "done": True})
print("enviado" if r.get("result") == "OK" else f"o Kodi recusou: {r}")
