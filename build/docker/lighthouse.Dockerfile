# Dependências extras para compilar o Lighthouse (Banjo-Kazooie) — Debian 13 ARM64
FROM btv9-build
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
      ninja-build lsb-release libpng-dev libsdl2-net-dev libzip-dev zipcmp zipmerge ziptool \
      nlohmann-json3-dev libtinyxml2-dev libspdlog-dev libboost-dev libopengl-dev libogg-dev libvorbis-dev \
      libgl-dev libglx-dev \
 && rm -rf /var/lib/apt/lists/*
