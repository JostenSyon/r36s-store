#!/bin/bash
# System Info++ (R36S Store). dArkOS: schermo di testo; ZyperOS: finestra grafica con due pagine.
# Dettagli dArkOS: CPU (totale e per core), frequenza, temperatura, governor (CPU/GPU/DMC) e scheduler
# disco, RAM, swap, GPU, dischi, batteria, rete, sistema, build e kernel, aggiornati ogni secondo. Si chiude con A o B. Schermo testo 64x24 (tty1).
# ---- ZyperOS: finestra grafica (sysinfo/sysinfo-ui) con due pagine: hardware e ZyperOS (versione, aggiornamenti, board). Tasti: gptokeyb di PortMaster ----
if [ -d /mnt/SDCARD/ZyperOS ] && [ "${SYSINFO_ONCE:-}" != "1" ]; then
  D="$(cd "$(dirname "$0")" && pwd)/sysinfo"
  chmod 755 "$D/sysinfo-ui" "$D"/*.sh 2>/dev/null   # i file copiati via rete possono non avere il permesso di esecuzione
  # Tasti: li legge la finestra stessa dal pad (SDL), senza PortMaster. La mappatura della console la da' ZyperOS in
  # ZyperOS/portmaster/device.txt (PM_SDL_LINE); se manca vale quella di SDL.
  L=""
  [ -r /mnt/SDCARD/ZyperOS/portmaster/device.txt ] && L=$( . /mnt/SDCARD/ZyperOS/portmaster/device.txt > /dev/null 2>&1; printf '%s' "${PM_SDL_LINE:-}" )
  printf '%s\n' "$L" > /tmp/gamecontrollerdb.txt
  export SDL_GAMECONTROLLERCONFIG_FILE=/tmp/gamecontrollerdb.txt R36S_PAD=1
  bash "$D/zyper-check-update.sh" > /dev/null 2>&1 &   # ultima versione di ZyperOS da GitHub, in cache un'ora
  # video: il driver lo sceglie ZyperOS per ogni console (device.sh: pvrfb sulla Brick, kmsdrm sull'R36S); kmsdrm solo se nessuno l'ha impostato.
  # Se SDL non parte (uscita 3) si prova con gli altri, poi con quello di default di SDL.
  ZY_DRV="${SDL_VIDEODRIVER:-}"; TRIED=""
  for DRV in "${SDL_VIDEODRIVER:-kmsdrm}" kmsdrm "-"; do
    case " $TRIED " in *" $DRV "*) continue ;; esac
    TRIED="$TRIED $DRV"
    if [ "$DRV" = "-" ]; then unset SDL_VIDEODRIVER; else export SDL_VIDEODRIVER="$DRV"; fi
    "$D/sysinfo-ui" "$D" < /dev/null > "$D/ui.log" 2>&1
    RC=$?
    [ "$RC" = 3 ] || break
  done
  # se si e' chiuso male scrive crash.log (ultimo + .1): si puo' mandare cosi', senza dati personali
  if [ "$RC" != 0 ]; then
    CRASH="$D/crash.log"; [ -f "$CRASH" ] && mv -f "$CRASH" "$CRASH.1"
    {
      echo "System Info++ crash report"
      echo "date: $(date '+%F %T')"
      echo "version: $(head -1 "$D/version.txt" 2>/dev/null)"
      echo "exit code: $RC$( [ "$RC" -gt 128 ] 2>/dev/null && echo " (signal $((RC - 128)): $(kill -l $((RC - 128)) 2>/dev/null))" )"
      echo "device: $(. /mnt/SDCARD/ZyperOS/portmaster/device.txt > /dev/null 2>&1; printf '%s' "${PM_NAME:-unknown}") ($(uname -m), kernel $(uname -r))"
      echo "video drivers tried:$TRIED (system said: '${ZY_DRV:-}')"
      echo "gamecontroller line: $( [ -s /tmp/gamecontrollerdb.txt ] && echo present || echo missing )"
      echo "--- missing libraries"
      if command -v ldd > /dev/null 2>&1; then ldd "$D/sysinfo-ui" 2>&1 | grep -i "not found" || echo none; else echo "(no ldd)"; fi
      echo "--- ui.log (last 40 lines)"; tail -n 40 "$D/ui.log" 2>/dev/null
      echo "--- kernel (last relevant lines)"
      dmesg 2> /dev/null | grep -iE 'segfault|sysinfo-ui|killed process|out of memory|drm|pvr|mali|fb[0-9]|sdl' | tail -n 15
    } > "$CRASH" 2>&1
  fi
  exit 0
fi
if [ "${SYSINFO_ONCE:-}" != "1" ] && [ "$(id -u)" -ne 0 ]; then exec sudo -- "$0" "$@"; fi
export TERM=linux
OUT="${SYSINFO_OUT:-/dev/tty1}"
IN="${SYSINFO_IN:-/dev/tty1}"
NAME="$(basename "$0")"
if [ "${SYSINFO_ONCE:-}" != "1" ]; then
  export SDL_GAMECONTROLLERCONFIG_FILE="/opt/inttools/gamecontrollerdb.txt"
  chmod 666 /dev/uinput 2>/dev/null
  pgrep -f gptokeyb > /dev/null && pkill -9 -f gptokeyb
  # stessa mappa dei tasti del sistema: A e B chiudono comunque
  /opt/inttools/gptokeyb -1 "$NAME" -c /opt/inttools/keys.gptk > /dev/null 2>&1 &
  trap 'pkill -f "gptokeyb -1 $NAME" 2>/dev/null; stty -F /dev/tty1 echo 2>/dev/null; printf "\033[?25h\033c" > /dev/tty1' EXIT
  stty -F /dev/tty1 -echo 2>/dev/null
  printf "\033c\033[?25l" > "$OUT"
  # scarta i tasti rimasti in coda (es. l'A premuto per avviare l'app) o si chiuderebbe subito
  sleep 0.2; while read -rsn1 -t 0.05 _ < "$IN"; do :; done
fi

E=$'\033'
C_OK="$E[32m"; C_MID="$E[33m"; C_BAD="$E[31m"; C_DIM="$E[36m"; C_OFF="$E[0m"; C_B="$E[1m"

# barra [####......] di larghezza $2 per la percentuale $1, colorata (verde/giallo/rosso)
bar() {
  local pct=$1 w=$2 n i s="" col
  [ "$pct" -gt 100 ] && pct=100
  [ "$pct" -lt 0 ] && pct=0
  n=$(( pct * w / 100 ))
  if [ "$pct" -ge 85 ]; then col=$C_BAD; elif [ "$pct" -ge 60 ]; then col=$C_MID; else col=$C_OK; fi
  for ((i = 0; i < w; i++)); do if [ $i -lt $n ]; then s+="#"; else s+="."; fi; done
  printf "[%s%s%s]" "$col" "$s" "$C_OFF"
}

# lettura di /proc/stat: totale e inattivo per cpu, cpu0..cpuN
declare -a PT PI
read_stat() {  # riempie T[] e I[]
  T=(); I=()
  local name u n s i io irq sirq st rest idx
  while read -r name u n s i io irq sirq st rest; do
    case "$name" in cpu) idx=0 ;; cpu[0-9]*) idx=$(( ${name#cpu} + 1 )) ;; *) continue ;; esac
    T[$idx]=$(( u + n + s + i + io + irq + sirq + st ))
    I[$idx]=$(( i + io ))
  done < /proc/stat
}

human() { awk -v k="$1" 'BEGIN{ if (k>=1048576) printf "%.1f GB", k/1048576; else printf "%d MB", k/1024 }'; }

read_stat; PT=("${T[@]}"); PI=("${I[@]}")
KERNEL="$(uname -sr) $(uname -m)"
# sistema e build (statici): Debian + versione completa, build di dArkOS (file .VERSION), data di compilazione del kernel
OSNAME=$(. /etc/os-release 2>/dev/null; echo "${PRETTY_NAME:-Linux}${DEBIAN_VERSION_FULL:+ ($DEBIAN_VERSION_FULL)}")
BUILD=$(cat /home/ark/.config/.VERSION 2>/dev/null | head -1)
KBUILD=$(uname -v | sed -E 's/^#[0-9]+ (SMP )?(PREEMPT )?//; s/ UTC//')
HOST=$(uname -n)
IOSCHED=$(sed -E 's/.*\[([^]]*)\].*/\1/' /sys/block/mmcblk0/queue/scheduler 2>/dev/null)

frame() {
  local i dt di
  read_stat
  local -a P
  for i in "${!T[@]}"; do
    dt=$(( T[i] - PT[i] )); di=$(( I[i] - PI[i] ))
    if [ "$dt" -gt 0 ]; then P[i]=$(( (dt - di) * 100 / dt )); else P[i]=0; fi
  done
  PT=("${T[@]}"); PI=("${I[@]}")

  local freq temp gov gpu up d h m load mt ma st sf
  freq=$(( $(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq 2>/dev/null || echo 0) / 1000 ))
  temp=$(( $(cat /sys/class/thermal/thermal_zone0/temp 2>/dev/null || echo 0) / 1000 ))
  gpu=$(( $(cat /sys/class/devfreq/*gpu*/cur_freq 2>/dev/null | head -1 || echo 0) / 1000000 ))
  up=$(cut -d. -f1 /proc/uptime); d=$((up / 86400)); h=$(( up % 86400 / 3600 )); m=$(( up % 3600 / 60 ))
  load=$(cut -d' ' -f1-3 /proc/loadavg)
  mt=$(awk '/^MemTotal/{print $2}' /proc/meminfo); ma=$(awk '/^MemAvailable/{print $2}' /proc/meminfo)
  st=$(awk '/^SwapTotal/{print $2}' /proc/meminfo); sf=$(awk '/^SwapFree/{print $2}' /proc/meminfo)
  local mu=$(( mt - ma )) su=$(( st - sf ))

  {
    printf "${E}[H"
    printf "%s SYSTEM INFO++%s%*s\033[K\n" "$C_B" "$C_OFF" 38 "$(printf 'up %dd %02d:%02d' $d $h $m)"
    printf "%s----------------------------------------------------------------%s\033[K\n" "$C_DIM" "$C_OFF"
    printf " CPU  %s %3d%%  %4d MHz  %d C\033[K\n" "$(bar "${P[0]}" 22)" "${P[0]}" "$freq" "$temp"
    printf "  c0 %s %3d%%   c1 %s %3d%%\033[K\n" "$(bar "${P[1]:-0}" 11)" "${P[1]:-0}" "$(bar "${P[2]:-0}" 11)" "${P[2]:-0}"
    printf "  c2 %s %3d%%   c3 %s %3d%%\033[K\n" "$(bar "${P[3]:-0}" 11)" "${P[3]:-0}" "$(bar "${P[4]:-0}" 11)" "${P[4]:-0}"
    local gv gmin gmax ggov dgov
    gv=$(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor 2>/dev/null)
    gmin=$(( $(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_min_freq 2>/dev/null || echo 0) / 1000 ))
    gmax=$(( $(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_max_freq 2>/dev/null || echo 0) / 1000 ))
    ggov=$(cat /sys/class/devfreq/*gpu*/governor 2>/dev/null | head -1)
    dgov=$(cat /sys/class/devfreq/dmc/governor 2>/dev/null | head -1)
    printf " Gov  CPU %s  (%d-%d MHz)\033[K\n" "${gv:-n/a}" "$gmin" "$gmax"
    printf " GPU  %d MHz  %s   DMC %s\033[K\n" "$gpu" "${ggov:-n/a}" "${dgov:-n/a}"
    printf " Load %s   IO sched %s\033[K\n" "$load" "${IOSCHED:-n/a}"
    printf "\033[K\n"
    printf " RAM  %s %3d%%  %s / %s\033[K\n" "$(bar $(( mu * 100 / mt )) 22)" $(( mu * 100 / mt )) "$(human $mu)" "$(human $mt)"
    if [ "$st" -gt 0 ]; then
      printf " SWAP %s %3d%%  %s / %s\033[K\n" "$(bar $(( su * 100 / st )) 22)" $(( su * 100 / st )) "$(human $su)" "$(human $st)"
    fi
    local mnt kb_t kb_u
    for mnt in /roms /; do
      read -r kb_t kb_u < <(df -Pk "$mnt" 2>/dev/null | awk 'NR==2{print $2, $3}')
      [ -n "$kb_t" ] && printf " %-6s%s %3d%%  %s / %s\033[K\n" "$mnt" "$(bar $(( kb_u * 100 / kb_t )) 22)" $(( kb_u * 100 / kb_t )) "$(human "$kb_u")" "$(human "$kb_t")"
    done
    printf "\033[K\n"
    local bat bst
    bat=$(cat /sys/class/power_supply/battery/capacity 2>/dev/null || cat /sys/class/power_supply/*/capacity 2>/dev/null | head -1)
    bst=$(cat /sys/class/power_supply/battery/status 2>/dev/null)
    if [ -n "$bat" ]; then printf " BAT  %s %3d%%  %s\033[K\n" "$(bar "$bat" 22)" "$bat" "$bst"; fi
    local bd="/sys/class/power_supply/battery" bv bc bh led lsv
    bv=$(cat $bd/voltage_now 2>/dev/null); bc=$(cat $bd/current_now 2>/dev/null); bh=$(cat $bd/health 2>/dev/null)
    if [ -n "$bv" ]; then printf "      %d.%02d V  %d mA  %s\033[K\n" $(( bv / 1000000 )) $(( bv % 1000000 / 10000 )) $(( bc / 1000 )) "${bh:-n/a}"; fi
    led=$(cat /sys/class/gpio/gpio77/value 2>/dev/null); lsv=$(systemctl is-active batt_led 2>/dev/null)
    if [ -n "$led" ]; then printf " LED  %s  (gpio77, batt_led: %s)\033[K\n" "$([ "$led" = 1 ] && echo on || echo off)" "${lsv:-n/a}"; fi
    local net
    net=$(ip -4 -o addr show 2>/dev/null | awk '$2!="lo"{split($4,a,"/"); printf "%s %s  ", $2, a[1]}')
    printf " NET  %s\033[K\n" "${net:-no network}"
    printf " OS   %s\033[K\n" "$OSNAME"
    printf " Build dArkOS %s   (%s)\033[K\n" "${BUILD:-n/a}" "$HOST"
    printf " Kern %s  [%s]\033[K\n" "$KERNEL" "$KBUILD"
    printf "\033[K\n%s A / B: close%s\033[K\033[J" "$C_DIM" "$C_OFF"
  } > "$OUT"
}

if [ "${SYSINFO_ONCE:-}" = "1" ]; then sleep 1; frame; echo; exit 0; fi
while true; do
  frame
  # il secondo di attesa e' anche l'intervallo di misura della CPU; un tasto (A o B) chiude
  if read -rsn1 -t 1 k < "$IN"; then
    # A = Invio (stringa vuota), B = Esc da solo. Le frecce arrivano come Esc + [ + lettera: si ignorano.
    if [ -z "$k" ]; then break; fi
    if [ "$k" = $'\e' ]; then
      read -rsn2 -t 0.05 rest < "$IN" || rest=""
      [ -z "$rest" ] && break
    fi
  fi
done
