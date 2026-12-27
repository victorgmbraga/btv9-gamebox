# Compilação cruzada x86_64 -> ARM64 do OpenLara (Debian 13, SDL2 e GLES2), sem emulação: segundos em vez de minutos
FROM debian:trixie
RUN dpkg --add-architecture arm64 && apt-get update \
 && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
      g++-aarch64-linux-gnu libsdl2-dev:arm64 libgles-dev:arm64 \
 && rm -rf /var/lib/apt/lists/*
WORKDIR /work
