#!/bin/bash
# R36S Store: file unico. Copialo nella cartella "tools" della SD e lancialo dal menu Tools.
# ambiente: ZyperOS (sistema proprio, cartella ZyperOS sulla SD) oppure dArkOS/ArkOS (default)
if [ -d /mnt/SDCARD/ZyperOS ]; then R36S_ENV=zyperos; else R36S_ENV=darkos; fi
export R36S_ENV
if [ "$(id -u)" -ne 0 ] && command -v sudo > /dev/null 2>&1; then exec sudo -- "$0" "$@"; fi
export TERM=linux
HERE="$(cd "$(dirname "$0")" && pwd)"
export R36S_SELF="$HERE/$(basename "$0")"  # il file unico: lo usa "Aggiorna lo store"
DIR="$HERE/r36s-store"
printf "\033c" > /dev/tty1
stty -F /dev/tty1 -echo 2>/dev/null   # i tasti premuti non devono comparire a schermo sul terminale
# estrae il client incluso in questo file (ad ogni avvio: sempre aggiornato)
mkdir -p "$DIR"
if [ "$R36S_ENV" = zyperos ]; then exec >> "$DIR/run.log" 2>&1; echo "=== $(date '+%F %T') avvio ($0)"; set -x; fi  # su ZyperOS ogni passo resta scritto in run.log
N=$(awk '/^__PAYLOAD__$/{print NR+1; exit}' "$0")
untar() { if [ "$R36S_ENV" = zyperos ]; then tar xzf - -C "$DIR"; else tar xz --no-same-owner --no-same-permissions -m -C "$DIR"; fi; }  # il tar di busybox non ha le opzioni lunghe
tail -n +"$N" "$0" | untar || { echo "Extraction error / Errore estrazione" > /dev/tty1; sleep 3; exit 1; }
# ---- ZyperOS: l'icona dello store nello scaffale Ports ha l'accent scelto in MENU > Display > Theme ----
if [ "$R36S_ENV" = zyperos ] && [ -f "$DIR/make_icon.py" ]; then
  mkdir -p "$HERE/images" && ICON=$(sed -n 's/^icon=//p' "$HOME/.r36s-store.cfg" 2>/dev/null | head -1); python3 "$DIR/make_icon.py" "$HERE/images/R36S Store-image.png" auto "${ICON:-kraft}" || true
fi
# ---- ZyperOS: la lingua di MENU > Language (file "language" nei dati utente) vale finche' non la cambi nello store ----
if [ "$R36S_ENV" = zyperos ] && ! grep -q '^lang=' "$HOME/.r36s-store.cfg" 2>/dev/null; then
  for LF in "$USERDATA_PATH/language" /mnt/SDCARD/.userdata/*/language; do
    [ -f "$LF" ] || continue
    ZL=$(head -1 "$LF" | tr -d '\r\n ')
    case "$ZL" in it*) export R36S_LANG=it ;; *) export R36S_LANG=en ;; esac
    break
  done
fi
# ---- ZyperOS: accent e tema chiaro/scuro del sistema (l'interfaccia usa Cartone se e' chiaro, Neon se e' scuro, finche' non scegli tu) ----
if [ "$R36S_ENV" = zyperos ] && [ -f "$DIR/zy_look.py" ]; then
  eval "$(python3 "$DIR/zy_look.py" 2>/dev/null)"
fi
# ---- ZyperOS: i tasti li fa il gptokeyb di PortMaster (A = conferma, B = indietro, Start = F1) ----
# ZyperOS: i tasti li legge l'interfaccia dal pad (SDL), senza PortMaster. La riga di mappatura della console la da' ZyperOS
# stesso in ZyperOS/portmaster/device.txt (PM_SDL_LINE); se manca, vale la mappatura di SDL.
zy_pad() {
  local L=""
  [ -r /mnt/SDCARD/ZyperOS/portmaster/device.txt ] && L=$( . /mnt/SDCARD/ZyperOS/portmaster/device.txt > /dev/null 2>&1; printf '%s' "${PM_SDL_LINE:-}" )
  printf '%s\n' "$L" > /tmp/gamecontrollerdb.txt
  export SDL_GAMECONTROLLERCONFIG_FILE=/tmp/gamecontrollerdb.txt R36S_PAD=1
}
zy_keys() {
  PM=/mnt/SDCARD/Roms/Ports/PortMaster
  if [ ! -x "$PM/gptokeyb" ] || [ ! -r "$PM/control.txt" ]; then
    printf "\033c\n  R36S Store\n\n  Install PortMaster first.\n  Installa prima PortMaster.\n" > /dev/tty1; sleep 5; return 1
  fi
  controlfolder="$PM"; source "$PM/control.txt"; [ -f "$PM/mod_${CFW_NAME}.txt" ] && source "$PM/mod_${CFW_NAME}.txt"
  get_controls
  chmod 666 /dev/uinput 2>/dev/null
  pkill -9 -f "gptokeyb.*r36s-store-ui" 2>/dev/null
  $GPTOKEYB "r36s-store-ui" -c "$DIR/keys-zyperos.gptk" > /dev/null 2>&1 &
  for _ in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20; do
    grep -q "Fake Keyboard" /proc/bus/input/devices 2>/dev/null && return 0
    sleep 0.1
  done
  return 0   # su ZyperOS il nome della tastiera puo' cambiare: si prosegue comunque
}
if [ "$R36S_ENV" = zyperos ]; then
  zy_pad
  KEYS_OK=1
else
# Tasti: usa la stessa mappa del sistema (keys.gptk), cosi' rispetta lo scambio A/B scelto dall'utente
export SDL_GAMECONTROLLERCONFIG_FILE="/opt/inttools/gamecontrollerdb.txt"
export DIALOGRC=/opt/inttools/noshadows.dialogrc
chmod 666 /dev/uinput 2>/dev/null
# Tasti: gptokeyb deve partire E creare la tastiera virtuale ("Fake Keyboard"), altrimenti niente
# interfaccia utilizzabile: si riprova una volta, poi si avvisa e si esce (senza lasciare uno schermo muto).
start_keys() {
  pkill -9 -f "gptokeyb -1" 2>/dev/null
  sleep 0.1
  # stessa mappa del sistema (A/B come li ha scelti l'utente) ma con Start su F1, che apre le Impostazioni
  KEYS=/opt/inttools/keys.gptk
  if sed 's/^start *=.*/start = f1/' "$KEYS" > /tmp/r36s-store-keys.gptk 2>/dev/null && [ -s /tmp/r36s-store-keys.gptk ]; then KEYS=/tmp/r36s-store-keys.gptk; fi
  /opt/inttools/gptokeyb -1 "R36S Store.sh" -c "$KEYS" > /dev/null 2>&1 &
  GP=$!
  for _ in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20; do
    if kill -0 "$GP" 2>/dev/null && grep -q "Fake Keyboard" /proc/bus/input/devices 2>/dev/null; then return 0; fi
    sleep 0.1
  done
  return 1
}
KEYS_OK=0
if [ -x /opt/inttools/gptokeyb ] && [ -r /opt/inttools/keys.gptk ]; then
  start_keys || start_keys
  [ $? -eq 0 ] && KEYS_OK=1
fi
if [ "$KEYS_OK" -ne 1 ]; then
  pkill -f "gptokeyb -1 R36S Store.sh" 2>/dev/null
  printf "\033c\n  R36S Store\n\n  Controls not available (gptokeyb).\n  Controlli non disponibili (gptokeyb).\n\n  Closing...\n" > /dev/tty1
  stty -F /dev/tty1 echo 2>/dev/null
  sleep 5
  printf "\033c" > /dev/tty1
  exit 0
fi
fi
# svuota la coda di input del terminale: i tasti premuti nello store restano li' e un'app che legge dal terminale
# (dialog, System Info...) li troverebbe subito e si chiuderebbe da sola
flush_tty() { python3 -c 'import termios; termios.tcflush(0, termios.TCIFLUSH)' < /dev/tty1 2>/dev/null; }
# Grafica SDL2 se c'e' (exit 0 = fine, 77 = cambiato qualcosa); in ogni altro caso (3 = niente video,
# crash, ecc.) si ripiega sul menu a testo, che e' la stessa logica con un'altra interfaccia.
RC=3
if [ -x "$DIR/r36s-store-ui" ] && [ -z "$R36S_NO_UI" ]; then
  if [ "$R36S_ENV" = zyperos ]; then
    for F in /mnt/SDCARD/ZyperOS/menu.ttf /mnt/SDCARD/ZyperOS/title.ttf /usr/share/fonts/truetype/dejavu/DejaVuSans.ttf; do [ -r "$F" ] && export R36S_FONT="$F" && break; done  # il font lo cerca l'interfaccia
    SDL_VIDEODRIVER=kmsdrm "$DIR/r36s-store-ui" > /dev/null 2> /tmp/r36s-store-ui.log < /dev/null
    RC=$?
    if [ "$RC" -eq 4 ]; then   # nessun pad riconosciuto: se c'e' PortMaster si ripiega sui suoi tasti (gptokeyb)
      cp /tmp/r36s-store-ui.log "$DIR/ui.log" 2>/dev/null
      unset R36S_PAD
      if zy_keys; then
        SDL_VIDEODRIVER=kmsdrm "$DIR/r36s-store-ui" > /dev/null 2> /tmp/r36s-store-ui.log < /dev/null
        RC=$?
      fi
    fi
    cp /tmp/r36s-store-ui.log "$DIR/ui.log" 2>/dev/null   # leggibile dal computer
  else
    SDL_VIDEODRIVER=kmsdrm SDL_VIDEO_EGL_DRIVER=libmali.so "$DIR/r36s-store-ui" > /dev/null 2> /tmp/r36s-store-ui.log < /dev/null
    RC=$?
  fi
fi
if [ "$RC" -ne 0 ] && [ "$RC" -ne 77 ] && [ "$RC" -ne 78 ] && [ "$R36S_ENV" = zyperos ]; then
  echo "$(date '+%F %T') ui: codice=$RC" >> "$DIR/ui.log"
  RC=0   # niente menu a testo su ZyperOS (manca dialog): si esce
elif [ "$RC" -ne 0 ] && [ "$RC" -ne 77 ] && [ "$RC" -ne 78 ]; then
  printf "\033c" > /dev/tty1
  flush_tty
  python3 "$DIR/r36s-store.py" > /dev/tty1 < /dev/tty1
  RC=$?
fi
# codice 78 = "Avvia" dalla grafica: la UI ha scritto il percorso del launcher (e se e' cambiato qualcosa)
if [ "$RC" -eq 78 ]; then
  APP=$(sed -n 1p /tmp/r36s-store-launch 2>/dev/null); CH=$(sed -n 2p /tmp/r36s-store-launch 2>/dev/null)
  pkill -f "gptokeyb -1 R36S Store.sh" 2>/dev/null
  pkill -f "gptokeyb.*r36s-store-ui" 2>/dev/null
  printf "\033c" > /dev/tty1
  stty -F /dev/tty1 echo 2>/dev/null
  sleep 0.3; flush_tty
  # registro di diagnosi: quando parte, quando finisce, con che codice e quanto e' durata
  LOG=/tmp/r36s-store-launch.log
  T0=$(date +%s)
  echo "$(date '+%F %T') avvio: $APP (cambiato=$CH)" > "$LOG"
  if [ -f "$APP" ]; then (cd "$(dirname "$APP")" && bash "$APP" >> "$LOG" 2>&1 < /dev/null); ARC=$?; else ARC=missing; fi
  echo "$(date '+%F %T') fine: codice=$ARC durata=$(( $(date +%s) - T0 ))s" >> "$LOG"
  rm -f /tmp/r36s-store-launch
  RC=0; [ "$CH" = "1" ] && RC=77
fi
pkill -f "gptokeyb -1 R36S Store.sh" 2>/dev/null
pkill -f "gptokeyb.*r36s-store-ui" 2>/dev/null
printf "\033c" > /dev/tty1
stty -F /dev/tty1 echo 2>/dev/null
# codice 77 = qualcosa installato/rimosso: riavvia EmulationStation cosi' l'app appare subito (ultimo passo)
if [ "$RC" -eq 77 ] && [ "$R36S_ENV" = darkos ]; then systemctl restart emulationstation; fi
exit 0
__PAYLOAD__
