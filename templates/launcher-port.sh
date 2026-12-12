#!/bin/bash
# Modello di launcher per R36S Store (standard pacchetto v1).
# Sostituisci APP_ID e il comando finale. Il file va alla radice dello zip;
# i dati dell'app stanno nella cartella APP_ID/ accanto a questo file.
APP_ID="mia-app"

if [ "$(id -u)" -ne 0 ]; then exec sudo -- "$0" "$@"; fi
export TERM=linux
DIR="$(cd "$(dirname "$0")" && pwd)/$APP_ID"
cd "$DIR" || exit 1

# --- Tasti (obbligatorio se l'app usa dialog o ha menu): mappa di sistema, rispetta A/B scelti dall'utente
export SDL_GAMECONTROLLERCONFIG_FILE="/opt/inttools/gamecontrollerdb.txt"
export DIALOGRC=/opt/inttools/noshadows.dialogrc
chmod 666 /dev/uinput 2>/dev/null
pgrep -f gptokeyb > /dev/null && pkill -9 -f gptokeyb
/opt/inttools/gptokeyb -1 "$(basename "$0")" -c /opt/inttools/keys.gptk > /dev/null 2>&1 &
trap 'pkill -f "gptokeyb -1 $(basename "$0")" 2>/dev/null; printf "\033c" > /dev/tty1' EXIT
printf "\033c" > /dev/tty1
# Se l'app legge i tasti dal terminale (dialog, read), scarta quelli rimasti in coda (es. l'A premuto su "Avvia" nello store):
# sleep 0.2; while read -rsn1 -t 0.05 _ < /dev/tty1; do :; done

# --- Lancia l'app (sempre con timeout se e' una finestra dialog)
./mia-app > /dev/tty1 < /dev/tty1
