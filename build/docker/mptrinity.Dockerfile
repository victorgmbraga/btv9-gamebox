# Compilação cruzada x86_64 -> ARM64 do Mario Party (Debian 13): clang, SDL2, FreeType e GLES2 do aparelho
FROM debian:trixie
ENV DEBIAN_FRONTEND=noninteractive
RUN dpkg --add-architecture arm64 && apt-get update && apt-get install -y --no-install-recommends \
      ca-certificates git make ninja-build ccache python3 clang lld llvm cmake pkg-config g++ g++-aarch64-linux-gnu \
      libboost-dev libsdl2-dev:arm64 libgles-dev:arm64 libegl-dev:arm64 libfreetype-dev:arm64 libpng-dev:arm64 zlib1g-dev:arm64 \
 && rm -rf /var/lib/apt/lists/*
