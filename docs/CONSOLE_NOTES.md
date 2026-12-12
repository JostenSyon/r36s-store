# Note sulla console (verificate sul dispositivo)

Dispositivo di prova: R36S con **dArkOS** (Debian 13, kernel 4.4.189, aarch64). IP di rete locale
variabile: usare quello mostrato dalla console.

- **Schermo**: framebuffer 640x480. RAM 895 MB. CPU ARM.
- **Software presente**: python 3.13, `dialog`, `sudo`, `gcc` 12 (niente `g++`), `libSDL2` (con header e
  `.so`), e le librerie **`libSDL2_image`, `libSDL2_ttf`, `SDL2_gfx`, `SDL2_mixer`, `SDL2_net`** (solo i `.so.0`:
  mancano gli header e i file `.pc` di image/ttf), `libfreetype`, `libpng`, `libjpeg`. Font: DejaVu in
  `/usr/share/fonts/truetype/dejavu/`. **Assenti**: pygame, pysdl2.
  (Errore corretto: una prima verifica con l'elenco troncato aveva fatto credere che SDL2_image/ttf mancassero.)
- **Compilare sulla console**: `gcc` + header SDL2 ci sono; per image/ttf si usano dichiarazioni minime
  (`ui/compat/`) e si linka il `.so.0` direttamente.
- **Filesystem `/roms`**: exFAT, partizione `mmcblk0p3`. **Non distingue maiuscole/minuscole**
  (`OpenHomeNX` e `openhomenx` sono la stessa cartella) e **non supporta `chown`**.
- **`/roms/tools` e `/opt/system/Tools`** sono la stessa cartella. I tool appaiono nel menu Tools.
- **Gamepad**: gli script girano come `ark`, rientrano come root con `exec sudo -- "$0"`. I tasti
  funzionano solo se si avvia `/opt/inttools/gptokeyb -c /opt/inttools/keys.gptk` con
  `SDL_GAMECONTROLLERCONFIG_FILE=/opt/inttools/gamecontrollerdb.txt`. La scelta A/B dell'utente sta in
  `keys.gptk` (la cambia `/usr/local/bin/b_swap.sh`): leggerla da li', mai fissare la mappa a mano.
- **Schermo testo**: output su `/dev/tty1`; pulire con `printf "\033c" > /dev/tty1`.
- **Refresh di EmulationStation**: `systemctl restart emulationstation` (lo usano anche PortMaster e
  ThemeGallery), da fare come ultima azione dello script.
- **`gamelist.xml`**: in `/roms/ports` e `/roms/tools`, con `<game><path>./X.sh</path><name>..`; le
  immagini in `images/<nome>-image.png`. Il menu Tools non mostra le icone, Ports si.
- **Rete**: la console raggiunge GitHub (verificato con `curl`).
- **Accesso SSH**: utente `ark`; si usa una chiave SSH (installata una volta con `ssh-copy-id`).
  La password non va scritta in script ne' in questi documenti.
