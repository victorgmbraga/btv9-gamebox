#!/bin/bash
# Confere o repositório antes de publicar: procura chaves, senhas, endereços da rede local
# e arquivos de jogo (ROMs, BIOS) em tudo que está no git (incluindo o histórico).
cd "$(git rev-parse --show-toplevel)"
fail=0
echo "== arquivos de jogo ou binários no histórico"
git log --all --name-only --format= | sort -u | grep -iE '\.(z64|n64|v64|o2r|iso|chd|cue|bin|zip|7z|pk3|wad|wl[16]|so|exe|pem|key)$' && fail=1
echo "== segredos e dados da rede local no conteúdo atual e no histórico"
# o próprio script fica de fora: a expressão de busca dele casaria consigo mesma
git log --all -p -- . ':(exclude)tools/check-publico.sh' | grep -nE 'BEGIN [A-Z ]*PRIVATE KEY|ssh-(ed25519|rsa) AAAA|(password|senha|psk)[ "]*[=:]|ghp_[A-Za-z0-9]{20}|github_pat_|(10|172\.(1[6-9]|2[0-9]|3[01])|192\.168)\.[0-9]+\.[0-9]+' \
  | grep -v '192\.168\.0\.50' && fail=1
echo "== e-mails de autor"
git log --all --format='%ae%n%ce' | sort -u
[ $fail = 0 ] && echo "OK: nada encontrado" || { echo "ATENÇÃO: revise os itens acima"; exit 1; }
