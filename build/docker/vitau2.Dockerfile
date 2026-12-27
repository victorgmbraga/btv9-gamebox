# Compilação cruzada x86_64 -> ARM64 do VitaU2 (Debian 13, SDL2, GLES2, FreeType e o Rust que o projeto pede)
FROM debian:trixie
RUN dpkg --add-architecture arm64 && apt-get update \
 && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
      build-essential g++-aarch64-linux-gnu ca-certificates curl git pkg-config python3 \
      libsdl2-dev:arm64 libgles-dev:arm64 libegl-dev:arm64 libfreetype-dev:arm64 \
 && rm -rf /var/lib/apt/lists/*
ENV RUSTUP_HOME=/opt/rustup CARGO_HOME=/opt/cargo PATH=/opt/cargo/bin:/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin
RUN curl -sSf https://sh.rustup.rs | sh -s -- -y --profile minimal --default-toolchain nightly-2026-08-23 \
      -t aarch64-unknown-linux-gnu -c rust-src -c rustfmt
WORKDIR /w
