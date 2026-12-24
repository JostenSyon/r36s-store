#!/bin/bash
# Compila l'interfaccia grafica in un container Docker (aarch64, Debian 12 come dArkOS) e mette il binario in build/.
# Non serve nessuna console collegata. Requisiti: Docker Desktop acceso. Uso: scripts/build_ui_docker.sh
set -e
cd "$(dirname "$0")/.."
IMG=r36s-store-build
docker build -q -t "$IMG" docker >/dev/null
mkdir -p build
# image/ttf: nessun header ne' .pc nel container -> dichiarazioni minime (ui/compat) e link diretto al .so.0, come sulla console
docker run --rm -v "$PWD":/src "$IMG" sh -c '
  gcc -std=gnu11 -O2 -Wall -Iui/compat -I/usr/include/SDL2 -o build/r36s-store-ui ui/r36s_store_ui.c \
    -lSDL2 -l:libSDL2_ttf-2.0.so.0 -l:libSDL2_image-2.0.so.0 -lm && strip build/r36s-store-ui && ls -l build/r36s-store-ui'
# System Info++ per ZyperOS (src/sysinfo/ui): stesso container
docker run --rm -v "$PWD":/src "$IMG" sh -c '
  gcc -std=gnu11 -O2 -Wall -Iui -Iui/compat -I/usr/include/SDL2 -o build/sysinfo-ui src/sysinfo/ui/sysinfo-ui.c \
    -lSDL2 -l:libSDL2_ttf-2.0.so.0 && strip build/sysinfo-ui && ls -l build/sysinfo-ui'
# Toolbox per ZyperOS (src/toolbox/ui): stesso container
docker run --rm -v "$PWD":/src "$IMG" sh -c '
  gcc -std=gnu11 -O2 -Wall -Iui -Iui/compat -I/usr/include/SDL2 -o build/toolbox-ui src/toolbox/ui/toolbox_ui.c \
    -lSDL2 -l:libSDL2_ttf-2.0.so.0 -lm && strip build/toolbox-ui && ls -l build/toolbox-ui'
file build/r36s-store-ui build/sysinfo-ui build/toolbox-ui
