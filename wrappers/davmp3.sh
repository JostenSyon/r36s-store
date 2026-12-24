#!/bin/bash
# DavMP3 su ZyperOS: avvolge il launcher originale (davmp3/DavMP3.orig.sh, che e' per dArkOS) senza modificarlo.
# Il launcher originale viene copiato in /tmp e riscritto a ogni avvio (percorsi /home/ark -> cartella sulla SD),
# e i comandi di dArkOS (sudo, systemctl, systemd-run) sono sostituiti da finti che non toccano il sistema.
HERE="$(cd "$(dirname "$0")" && pwd)"
APP="$HERE/davmp3"
ORIG="$APP/DavMP3.orig.sh"
ZH="$APP/zyper-home"                     # HOME di DavMP3 al posto di /home/ark (il sistema e' in sola lettura)
DT=/mnt/SDCARD/ZyperOS/portmaster/device.txt
[ -r "$ORIG" ] || { echo "DavMP3.orig.sh missing" >&2; exit 1; }
mkdir -p "$ZH/.local/share/DavMP3" "$ZH/.emulationstation"
chmod 755 "$APP/davmp3" "$APP/davmp3d" "$APP/davmp3ctl" 2>/dev/null
# ---- tasti: la riga SDL della console (ZyperOS la da' in device.txt) diventa controls.cfg di DavMP3 (numeri dei tasti) ----
LINE=""; [ -r "$DT" ] && LINE=$( . "$DT" > /dev/null 2>&1; printf '%s' "${PM_SDL_LINE:-}" )
CTL="$ZH/.local/share/DavMP3/controls.cfg"
if [ -n "$LINE" ]; then
  printf '%s\n' "$LINE" | tr ',' '\n' | awk -F: '
    function n(v) { return (v ~ /^b[0-9]+$/) ? substr(v, 2) : "" }   # solo pulsanti (hat e assi non lo sono)
    function ax(v) { return (v ~ /^a[0-9]+$/) ? substr(v, 2) : "" }
    { v = n($2) }
    $1=="a"{print "a=" v} $1=="b"{print "b=" v} $1=="x"{print "x=" v} $1=="y"{print "y=" v}
    $1=="leftshoulder"{print "l1=" v} $1=="rightshoulder"{print "r1=" v}
    $1=="lefttrigger"{print "l2=" v} $1=="righttrigger"{print "r2=" v}
    $1=="dpup"{print "up=" v} $1=="dpdown"{print "down=" v} $1=="dpleft"{print "left=" v} $1=="dpright"{print "right=" v}
    $1=="back"{print "select=" v} $1=="start"{print "start=" v}
    $1=="leftstick"{print "l3=" v} $1=="rightstick"{print "r3=" v}
    $1=="leftx"{print "axis_lx=" ax($2)} $1=="righty"{print "axis_ry=" ax($2)}
  ' | grep -E '^[a-z0-9_]+=[0-9]+$' > "$CTL.new" && { echo "config_version=2"; cat "$CTL.new"
    # i tasti che questa console non ha (o che non sono un pulsante); la croce a "hat" si lascia a DavMP3, che sa leggerla vanno su un numero che non esiste: altrimenti
    # DavMP3 userebbe il suo numero predefinito, che su un'altra console puo' essere il pulsante di un altro comando (fn=16 era "destra")
    for N in a b x y l1 r1 l2 r2 select start l3 r3 fn; do grep -q "^$N=" "$CTL.new" || echo "$N=99"; done
  } > "$CTL"; rm -f "$CTL.new"
fi
# ---- impostazioni: musica sulla SD (se l'utente non l'ha gia' scelta); il log serve a capire se qualcosa non va ----
SET="$ZH/.local/share/DavMP3/settings.ini"
[ -f "$SET" ] || printf 'music_dir=/mnt/SDCARD/Music\nplaylists_dir=/mnt/SDCARD/Music/playlists\n' > "$SET"
# un es_music.orig rimasto dall'ultima volta farebbe saltare l'avviso del prossimo Minimize
rm -f "$ZH/.local/share/DavMP3/es_music.orig"
export ZY_STORE="$HERE/r36s-store"
# ---- finti comandi di dArkOS ----
SH=/tmp/davmp3-shim; rm -rf "$SH"; mkdir -p "$SH"
cat > "$SH/sudo" <<'S'
#!/bin/sh
while [ $# -gt 0 ]; do case "$1" in -u|-g) shift 2 ;; -n|-E|-H|-S|--) shift ;; *) break ;; esac; done
[ "$1" = bash ] && [ "$2" = -c ] && exit 0   # perfnorm e simili: non si toccano governor e audio del sistema
exec "$@"
S
cat > "$SH/systemctl" <<'S'
#!/bin/sh
exit 0
S
cat > "$SH/systemd-run" <<'S'
#!/bin/sh
WD=/
while [ $# -gt 0 ]; do
  case "$1" in
    -E) export "$2"; shift 2 ;;
    --working-directory=*) WD="${1#*=}"; shift ;;
    --quiet|--collect|--no-block|--unit=*|--uid=*|--gid=*|--scope|--) shift ;;
    *) break ;;
  esac
done
case "$1" in *es-music.sh) [ "$2" = false ] && "$(dirname "$0")/zy-notice"; exit 0 ;; esac   # il launcher lo chiama al Minimize per spegnere la musica di EmulationStation: su ZyperOS non c'e', si ricorda di spegnere quella del menu
cd "$WD" 2>/dev/null
setsid "$@" > /dev/null 2>&1 < /dev/null &   # sessione propria: ZyperOS, quando la porta finisce (Minimize), termina tutto il suo gruppo, motore compreso
exit 0
S
# avviso al Minimize: DavMP3 continua a suonare anche durante i giochi; si ricorda per 5 s in una finestra con l'aspetto di sistema
# (accent, chiaro/scuro, tono e angoli di ZyperOS) fatta dalla UI dello Store; senza Store non fa nulla
cat > "$SH/zy-notice" <<'S'
#!/bin/sh
UD="${USERDATA_PATH:-/mnt/SDCARD/.userdata/r36s}"
[ -x "$ZY_STORE/r36s-store-ui" ] || exit 0
LG=en; for LF in "$UD/language" /mnt/SDCARD/.userdata/*/language; do
  [ -f "$LF" ] && { case "$(head -1 "$LF" | tr -d '\r\n ')" in it*) LG=it ;; esac; break; }
done
BGM=$(sqlite3 -readonly "$UD/zyperos.db" "select value from settings where key='bgm'" 2>/dev/null)   # musica di sottofondo del sistema: se e' accesa si suggerisce di spegnerla
if [ "$LG" = it ]; then
  MSG="DavMP3 in sottofondo|Suona anche mentre giochi. Per fermarla: Esci da DavMP3."
  [ "$BGM" = on ] && MSG="$MSG|Consiglio: per evitare che si sovrapponga alla musica di sistema, spegnila da Audio > Musica del menu > Disattivo."
else
  MSG="DavMP3 keeps playing|Plays while you game too. To stop: Exit DavMP3."
  [ "$BGM" = on ] && MSG="$MSG|Tip: to avoid overlap with the system music, turn it off in Audio > Menu Music > Off."
fi
for F in /mnt/SDCARD/ZyperOS/menu.ttf /mnt/SDCARD/ZyperOS/title.ttf; do [ -r "$F" ] && FONT="$F" && break; done
[ -f "$ZY_STORE/zy_look.py" ] && eval "$(USERDATA_PATH="$UD" python3 "$ZY_STORE/zy_look.py" 2>/dev/null)"   # accent, chiaro/scuro, tono e angoli scelti in ZyperOS
R36S_ENV=zyperos R36S_LANG=$LG R36S_FONT="$FONT" R36S_UI_POPUP="$MSG" "$ZY_STORE/r36s-store-ui" > /dev/null 2>&1 < /dev/null
exit 0
S
# il pgrep di BusyBox con -x confronta il percorso intero: il motore parte come /tmp/davmp3d, quindi "pgrep -x davmp3d" non lo trovava mai
# (il launcher credeva il motore spento e saltava il Minimize)
cat > "$SH/pgrep" <<'S'
#!/bin/sh
[ "$*" = "-x davmp3d" ] && exec /usr/bin/pgrep -x /tmp/davmp3d
exec /usr/bin/pgrep "$@"
S
chmod 755 "$SH"/*
# ---- copia del launcher originale con i percorsi di dArkOS riscritti ----
RUN=/tmp/davmp3-run.sh
sed -e "s#/home/ark#$ZH#g" \
    -e "s#^APP=.*#APP=\"$APP\"#" \
    -e 's#^perfnorm_quiet$#:#' \
    -e 's#SDL_VIDEODRIVER=KMSDRM#SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-kmsdrm}#' \
    -e 's#/dev/tty1#/dev/null#g' \
    "$ORIG" > "$RUN"
export PATH="$SH:$PATH" DAVMP3_NO_ROUTE=1   # il motore non cambia il percorso audio (Playback Path): lo gestisce ZyperOS
exec bash "$RUN" "$@"
