# Ambiente de compilação igual ao BTV9: Debian 13 (trixie) ARM64
FROM debian:trixie
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
      build-essential cmake git ca-certificates pkg-config ccache python3 bsdextrautils \
      libsdl2-dev libfreeimage-dev libfreetype-dev libcurl4-openssl-dev \
      libvlc-dev libvlccore-dev libgles-dev libgles2-mesa-dev libegl-dev libgbm-dev libdrm-dev \
      rapidjson-dev libasound2-dev libpulse-dev zlib1g-dev \
 && rm -rf /var/lib/apt/lists/*
ENV PATH=/usr/lib/ccache:$PATH CCACHE_DIR=/work/.ccache
WORKDIR /work
