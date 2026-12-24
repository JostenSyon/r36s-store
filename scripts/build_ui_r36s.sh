#!/bin/bash
# Compila l'interfaccia grafica SULLA console (gcc + SDL2 ci sono) e scarica il binario in build/.
# Uso: scripts/build_ui_r36s.sh <IP> [chiave-ssh]     (chiave di default: ~/.ssh/id_ed25519_rpi_guida)
set -e
IP="${1:?uso: $0 <IP> [chiave-ssh]}"
KEY="${2:-$HOME/.ssh/id_ed25519_rpi_guida}"
cd "$(dirname "$0")/.."
SSHO=(-i "$KEY" -o IdentitiesOnly=yes -o BatchMode=yes -o ConnectTimeout=8)
R=/tmp/r36s-ui-build
ssh "${SSHO[@]}" "ark@$IP" "rm -rf $R && mkdir -p $R/compat"
scp "${SSHO[@]}" ui/r36s_store_ui.c "ark@$IP:$R/" >/dev/null
scp "${SSHO[@]}" ui/pad.h "ark@$IP:$R/" >/dev/null
scp "${SSHO[@]}" ui/compat/*.h "ark@$IP:$R/compat/" >/dev/null
# image/ttf: nessun header ne' .pc sulla console -> dichiarazioni minime e link diretto al .so.0
ssh "${SSHO[@]}" "ark@$IP" "cd $R && gcc -std=gnu11 -O2 -Wall -Icompat -I/usr/include/SDL2 -o r36s-store-ui r36s_store_ui.c \
  -lSDL2 -l:libSDL2_ttf-2.0.so.0 -l:libSDL2_image-2.0.so.0 -lm && strip r36s-store-ui && ls -l r36s-store-ui"
mkdir -p build
scp "${SSHO[@]}" "ark@$IP:$R/r36s-store-ui" build/r36s-store-ui >/dev/null
file build/r36s-store-ui
