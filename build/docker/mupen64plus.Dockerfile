# Dependências extras para compilar o mupen64plus (Nintendo 64) — Debian 13 ARM64
FROM btv9-build
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
      libpng-dev zlib1g-dev libfreetype-dev libgl-dev libgles-dev libegl-dev libglu1-mesa-dev \
      libsamplerate0-dev libspeexdsp-dev libminizip-dev \
 && rm -rf /var/lib/apt/lists/*
