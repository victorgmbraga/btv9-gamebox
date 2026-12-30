# Compilação cruzada x86_64 -> ARM64 (Debian 13, SDL2 e GLES2), sem emulação: usada por build-snesrev.sh, build-perfectdark.sh
# e build-wipeout.sh. O Python é para tirar os recursos do cartucho (Pillow e PyYAML: Zelda).
FROM debian:trixie
RUN dpkg --add-architecture arm64 && apt-get update \
 && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
      gcc-aarch64-linux-gnu g++-aarch64-linux-gnu make cmake git pkg-config python3 python3-pil python3-yaml \
      libsdl2-dev:arm64 libgles-dev:arm64 zlib1g-dev:arm64 \
 && rm -rf /var/lib/apt/lists/*
WORKDIR /work
