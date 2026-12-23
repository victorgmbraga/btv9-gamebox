# Ambiente do NuWorld (protótipo GL 2.1): Debian 13 ARM64 com o Clang 22. O 18 troca a ordem da raiz quadrada com o modo
# de arredondamento, e a conta sai diferente da do PS2.
FROM btv9-build
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends curl \
 && curl -fsSL https://apt.llvm.org/llvm-snapshot.gpg.key -o /etc/apt/trusted.gpg.d/llvm.asc \
 && echo "deb http://apt.llvm.org/trixie/ llvm-toolchain-trixie-22 main" > /etc/apt/sources.list.d/llvm.list \
 && apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
      clang-22 lld-22 ninja-build python3-pip libudev-dev \
 && python3 -m pip install --break-system-packages libclang==18.1.1 \
 && rm -rf /var/lib/apt/lists/*
ENV PATH=/usr/lib/llvm-22/bin:$PATH
