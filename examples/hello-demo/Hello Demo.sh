#!/bin/bash
if [ "$(id -u)" -ne 0 ]; then exec sudo -- "$0" "$@"; fi
export TERM=linux
export SDL_GAMECONTROLLERCONFIG_FILE="/opt/inttools/gamecontrollerdb.txt"
export DIALOGRC=/opt/inttools/noshadows.dialogrc
chmod 666 /dev/uinput 2>/dev/null
pgrep -f gptokeyb > /dev/null && pkill -9 -f gptokeyb
/opt/inttools/gptokeyb -1 "$(basename "$0")" -c /opt/inttools/keys.gptk > /dev/null 2>&1 &
trap 'pkill -f "gptokeyb -1 $(basename "$0")" 2>/dev/null; printf "c" > /dev/tty1' EXIT
printf "c" > /dev/tty1
# Mostra solo un messaggio. Si chiude con A (o dopo 60 secondi).
timeout 60 dialog --msgbox "Ciao dallo R36S Store!\n\nSe vedi questo messaggio, l'installazione funziona.\n\nPremi A per chiudere." 10 50 > /dev/tty1 < /dev/tty1
