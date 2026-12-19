#!/bin/bash
# System Info++ su ZyperOS: scrive la pagina $1 (1 = hardware, 2 = ZyperOS) come righe "<codice> testo".
# Codici: h titolo, n normale, d tenue, g verde, y giallo, r rosso. La grafica (sysinfo-ui) le disegna in colore.
PAGE=${1:-1}
SD=/mnt/SDCARD
ZY=$SD/ZyperOS
STAT=/tmp/sysinfo-stat

bar() {  # percentuale, larghezza -> [####....]
  awk -v p="$1" -v w="$2" 'BEGIN{ if(p>100)p=100; if(p<0)p=0; n=int(p*w/100); s=""; for(i=0;i<w;i++) s=s (i<n?"#":"."); printf "[%s]", s }'
}
col() { if [ "$1" -ge 85 ]; then echo r; elif [ "$1" -ge 60 ]; then echo y; else echo g; fi; }
human() { awk -v k="$1" 'BEGIN{ if (k>=1048576) printf "%.1f GB", k/1048576; else printf "%d MB", k/1024 }'; }
rd() { cat "$1" 2>/dev/null | head -1; }

uptime_txt() { local up d h m; up=$(cut -d. -f1 /proc/uptime); d=$((up/86400)); h=$((up%86400/3600)); m=$((up%3600/60)); printf 'up %dd %02d:%02d' $d $h $m; }

page_hw() {
  echo "h HARDWARE                                $(uptime_txt)"
  # CPU: percentuale per core dalla differenza con la lettura precedente
  local cur; cur=$(awk '/^cpu[0-9]* /{t=0;for(i=2;i<=9;i++)t+=$i; print $1, t, $5+$6}' /proc/stat)
  local prev; prev=$(cat "$STAT" 2>/dev/null)
  printf '%s\n' "$cur" > "$STAT"
  local line name t i pt pi p tot
  local -a PCT; local n=0
  while read -r name t i; do
    pt=$(printf '%s\n' "$prev" | awk -v n="$name" '$1==n{print $2}'); pi=$(printf '%s\n' "$prev" | awk -v n="$name" '$1==n{print $3}')
    if [ -n "$pt" ] && [ "$t" -gt "$pt" ]; then p=$(( ( (t-pt) - (i-pi) ) * 100 / (t-pt) )); else p=0; fi
    if [ "$name" = cpu ]; then tot=$p; else PCT[n++]=$p; fi
  done <<< "$cur"
  local freq temp gv
  freq=$(rd /sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq); freq=$(( ${freq:-0} / 1000 ))
  temp=$(rd /sys/class/thermal/thermal_zone0/temp); temp=$(( ${temp:-0} / 1000 ))
  gv=$(rd /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor)
  echo "$(col "$tot") CPU  $(bar "$tot" 20) $(printf '%3d' "$tot")%  $([ "$freq" -gt 0 ] && echo "$freq MHz  ")$([ "$temp" -gt 0 ] && echo "$temp C")"
  local i2
  for ((i2=0; i2<n; i2+=2)); do
    echo "$(col "${PCT[i2]}") c$i2 $(bar "${PCT[i2]}" 10) $(printf '%3d' "${PCT[i2]}")%   c$((i2+1)) $(bar "${PCT[i2+1]:-0}" 10) $(printf '%3d' "${PCT[i2+1]:-0}")%"
  done
  [ -n "$gv" ] && echo "d Governor $gv   Load $(cut -d' ' -f1-3 /proc/loadavg)" || echo "d Load $(cut -d' ' -f1-3 /proc/loadavg)"
  echo "n "
  local mt ma st sf mu su
  mt=$(awk '/^MemTotal/{print $2}' /proc/meminfo); ma=$(awk '/^MemAvailable/{print $2}' /proc/meminfo)
  st=$(awk '/^SwapTotal/{print $2}' /proc/meminfo); sf=$(awk '/^SwapFree/{print $2}' /proc/meminfo)
  mu=$((mt-ma)); su=$((st-sf))
  echo "$(col $((mu*100/mt))) RAM  $(bar $((mu*100/mt)) 20) $(printf '%3d' $((mu*100/mt)))%  $(human $mu) / $(human $mt)"
  [ "${st:-0}" -gt 0 ] && echo "$(col $((su*100/st))) SWAP $(bar $((su*100/st)) 20) $(printf '%3d' $((su*100/st)))%  $(human $su) / $(human $st)"
  local kt ku
  read -r kt ku < <(df -Pk "$SD" 2>/dev/null | awk 'NR==2{print $2, $3}')
  [ -n "$kt" ] && echo "$(col $((ku*100/kt))) SD   $(bar $((ku*100/kt)) 20) $(printf '%3d' $((ku*100/kt)))%  $(human $ku) / $(human $kt)"
  echo "n "
  local bd=/sys/class/power_supply/battery bat bst bv bc
  bat=$(rd $bd/capacity); bst=$(rd $bd/status)
  if [ -n "$bat" ]; then
    local bc2=g; [ "$bat" -lt 15 ] && bc2=r; [ "$bat" -ge 15 ] && [ "$bat" -lt 35 ] && bc2=y
    echo "$bc2 BAT  $(bar "$bat" 20) $(printf '%3d' "$bat")%  $bst"
    bv=$(rd $bd/voltage_now); bc=$(rd $bd/current_now)
    [ -n "$bv" ] && echo "d      $((bv/1000000)).$(printf '%02d' $((bv%1000000/10000))) V  $(( ${bc:-0} / 1000 )) mA"
  fi
  local net
  net=$(ip -4 -o addr show 2>/dev/null | awk '$2!="lo"{split($4,a,"/"); printf "%s %s  ", $2, a[1]}')
  echo "n NET  ${net:-no network}"
}

# board: la riga zy_board= di r36s-boot.txt, sulla partizione di avvio (FAT). Se non e' montata la si monta in sola lettura
# per un attimo; se manca, il nome della scheda che dice il kernel (device-tree compatible).
# nome del chip Wi-Fi (solo il nome, es. RTL8723BU): dall'id USB se lo conosciamo, altrimenti dal driver, altrimenti dal nome del dispositivo
chip_name() {  # $1 = id vendor:product, $2 = driver, $3 = nome dichiarato dal dispositivo
  case "$1" in
    0bda:b720|0bda:b711|0bda:b728) echo RTL8723BU ;;
    0bda:8179|0bda:8176|0bda:8178) echo RTL8188EU ;;
    0bda:8176|0bda:817b) echo RTL8188CU ;;
    0bda:c811|0bda:c812) echo RTL8811CU ;;
    0bda:f72b) echo RTL8733BU ;;
    *) if [ -n "$2" ] && [ "$2" != driver ]; then echo "$2"; else echo "${3:-adapter}"; fi ;;
  esac
}
wifi_chip() {
  local d n drv u prod id
  for n in /sys/class/net/*/wireless; do
    [ -d "$n" ] || continue
    d=$(dirname "$n"); drv=$(basename "$(readlink -f "$d/device/driver" 2>/dev/null)")
    u=$(readlink -f "$d/device" 2>/dev/null); u=$(dirname "$u")   # dall'interfaccia al dispositivo USB
    prod=$(cat "$u/product" 2>/dev/null); id="$(cat "$u/idVendor" 2>/dev/null):$(cat "$u/idProduct" 2>/dev/null)"
    chip_name "$id" "$drv" "$prod"; return
  done
  for d in /sys/bus/usb/devices/[0-9]*-[0-9]*; do
    [ -f "$d/idVendor" ] || continue
    ls "$d":*/ > /dev/null 2>&1 || continue
    chip_name "$(cat "$d/idVendor"):$(cat "$d/idProduct")" "" "$(cat "$d/product" 2>/dev/null)"; return
  done
}

board_name() {
  local f b m d
  for f in /tmp/zyperos-boot/r36s-boot.txt /mnt/*/r36s-boot.txt /boot/r36s-boot.txt; do
    [ -f "$f" ] && b=$(sed -n 's/^[[:space:]]*zy_board=\(.*\)/\1/p' "$f" | head -1) && [ -n "$b" ] && { echo "$b"; return; }
  done
  m=/tmp/sysinfo-boot; mkdir -p "$m"
  for d in /dev/mmcblk0p1 /dev/mmcblk0p2 /dev/mmcblk1p1 /dev/mmcblk1p2; do
    [ -b "$d" ] || continue
    if mount -t vfat -o ro,noatime,nosuid,nodev "$d" "$m" 2>/dev/null; then
      b=$(sed -n 's/^[[:space:]]*zy_board=\(.*\)/\1/p' "$m/r36s-boot.txt" 2>/dev/null | head -1)
      umount "$m" 2>/dev/null
      [ -n "$b" ] && { echo "$b"; return; }
    fi
  done
  tr '\0' ' ' < /proc/device-tree/compatible 2>/dev/null | sed 's/ *$//'
}

page_zy() {
  echo "h ZYPEROS                                 $(uptime_txt)"
  local ver minv latest lf
  ver=$(rd $ZY/VERSION); minv=$(rd $ZY/MIN-SYSTEM)
  lf=${XDG_CACHE_HOME:-/tmp}/sysinfo-zyper-latest
  latest=$(rd "$lf")
  echo "n Version   ${ver:-?}"
  if [ -z "$latest" ]; then echo "d Latest    (checking... needs Wi-Fi)"
  elif [ "$latest" = "$ver" ]; then echo "g Latest    $latest  - up to date"
  else
    local newest; newest=$(printf '%s\n%s\n' "$ver" "$latest" | sort -V | tail -1)
    if [ "$newest" = "$latest" ]; then echo "y Latest    $latest  - UPDATE AVAILABLE"; else echo "g Latest    $latest  - you are ahead"; fi
  fi
  local model board panel wifi bt
  model=$(tr -d '\0' < /proc/device-tree/model 2>/dev/null)
  echo "n Device    ${model:-unknown}"
  board=$(tr ' ' '\n' < /proc/cmdline 2>/dev/null | sed -n 's/^zyperos\.board=//p' | head -1)   # ZyperOS passa la board al kernel
  [ -z "$board" ] && board=$(board_name)
  [ -n "$board" ] && echo "n Board     $board"
  if [ -n "$USERDATA_PATH" ] && [ -f "$USERDATA_PATH/boot.env" ]; then
    wifi=$(sed -n "s/^WIFI='\(.*\)'/\1/p" "$USERDATA_PATH/boot.env"); bt=$(sed -n "s/^BLUETOOTH='\(.*\)'/\1/p" "$USERDATA_PATH/boot.env")
    # tre casi: driver attivo (hci), chip presente ma senza driver (interfaccia USB classe e0 = wireless/Bluetooth), niente
    local btdev="not found" ifc
    if ls /sys/class/bluetooth/hci* > /dev/null 2>&1; then btdev="ready ($(ls /sys/class/bluetooth | head -1))"
    else
      for ifc in /sys/bus/usb/devices/*:*/bInterfaceClass; do
        [ "$(cat "$ifc" 2>/dev/null)" = e0 ] && { btdev="chip found, no driver"; break; }
      done
    fi
    echo "n Wi-Fi     $([ "$wifi" = 1 ] && echo on || echo off)   $(wifi_chip)"
    echo "n Bluetooth $btdev"
  fi
  local lang; lang=$(rd "${USERDATA_PATH:-/nonexistent}/language"); [ -n "$lang" ] && echo "n Language  $lang"
  local fb; fb=$(rd /sys/class/graphics/fb0/virtual_size); [ -n "$fb" ] && echo "n Screen    ${fb/,/x}"
  echo "n "
  echo "n Linux     $(uname -sr) $(uname -m)"
  echo "d Build     $(uname -v | sed -E 's/^#[0-9]+ (SMP )?(PREEMPT )?//; s/ UTC//')"
  echo "n System    $(. /etc/os-release 2>/dev/null; echo "${OS_NAME:-ZyperOS} on ${PRETTY_NAME:-Linux}")"
  echo "d Host      $(uname -n)"
  if [ -d "$SD/Roms/Ports/PortMaster" ]; then echo "n PortMaster  installed"
  else echo "d PortMaster  not installed"; fi
}

case "$PAGE" in 2) page_zy ;; *) page_hw ;; esac
