#!/bin/bash
# Chiede a GitHub l'ultima versione di ZyperOS e la tiene in cache (un'ora). Se non c'e' rete non fa niente.
OUT=${XDG_CACHE_HOME:-/tmp}/sysinfo-zyper-latest
[ -f "$OUT" ] && [ -n "$(find "$OUT" -mmin -60 2>/dev/null)" ] && exit 0
V=$(curl -fsS -m 6 --cacert /mnt/SDCARD/ZyperOS/cacert.pem https://api.github.com/repos/tarikbc/ZyperOS/releases/latest 2>/dev/null | sed -n 's/.*"tag_name": *"v\{0,1\}\([^"]*\)".*/\1/p' | head -1)
[ -n "$V" ] && echo "$V" > "$OUT"
exit 0
