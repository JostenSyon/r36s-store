# Pacchetto per R36S Store (standard v1)

> Questo documento descrive il formato che ogni app deve rispettare.
> Oltre ai soliti formati di distribuzione, l'app deve essere consegnata anche come
> **pacchetto R36S Store**, fatto esattamente come descritto qui.

Target: console R36S con dArkOS/ArkOS (Linux aarch64, SDL2, schermo 640x480, EmulationStation).
L'app deve essere gia' compilata per **aarch64 Linux**: lo store non compila niente.

## Cosa consegnare (3 file)

1. `<id>-<versione>.zip`: il pacchetto (struttura sotto).
2. `manifest.json`: la scheda dell'app (campi sotto), con l'hash dello zip.
3. Una riga con l'URL finale dello zip (di solito l'asset di una GitHub Release).

## Struttura dello zip

```
<Nome App>.sh          <- launcher, ALLA RADICE dello zip (nome leggibile, e' quello che vede l'utente)
<id>/                  <- tutto il resto dell'app (binari, dati, librerie)
    icon.png           <- icona (obbligatoria)
    ...
```

Regole:
- Niente percorsi assoluti, niente `..`, niente symlink. Solo file dentro lo zip.
- Non scrivere fuori da `<id>/` e dal launcher. Non toccare `gamelist.xml`: lo fa lo store.
- Binari e script devono avere il permesso di esecuzione (bit `x`) dentro lo zip.
- Lo store estrae lo zip in `/opt/system/Tools` (che e' lo stesso di `/roms/tools`) se `type` e' `tools`,
  oppure in `/roms/ports` se `type` e' `ports`. Quindi l'app vive in `<cartella>/<id>/`.
- Se l'app salva impostazioni o salvataggi, devono andare in una cartella **fuori** dallo zip
  (es. `/home/ark/.config/<id>/`), cosi' un aggiornamento non li cancella.

## Aggiornamenti (importante se l'app ha un auto-updater)

Lo store non tiene da solo la versione: **legge `version_file`** sulla console, cioe' il file che l'app
stessa aggiorna. Cosi' se l'app si aggiorna da sola, lo store lo sa e non propone aggiornamenti
sbagliati ne' sovrascrive una versione piu' nuova.

Regole per un auto-updater:
- Deve scaricare **lo stesso zip** del pacchetto store e rispettarne la struttura: estrarre nella
  cartella che contiene il launcher (es. `/roms/ports`), non in `/`. Nessun percorso fuori da
  `<Nome App>.sh` e `<id>/`.
- Dopo l'aggiornamento il `version_file` deve contenere la nuova versione (lo garantisce lo zip stesso).
- Verifica sempre lo sha256 prima di estrarre.
- Se l'app si rilancia da sola dopo l'update (es. exit code 42), il launcher deve **mantenere quel ciclo**:
  aggiungilo al modello senza togliere le altre regole.
- Dati e impostazioni dell'utente restano fuori dallo zip, cosi' non vengono sovrascritti.

## Il launcher

Parti da `templates/launcher-port.sh`. Cose obbligatorie:
- Rientra come root (`exec sudo -- "$0"`) e fa `cd` nella propria cartella `<id>/`
  (mai percorsi fissi tipo `/home/ark/...` per i file dell'app).
- Se l'app usa `dialog` o ha menu da controllare col pad, deve avviare `gptokeyb` con
  `/opt/inttools/keys.gptk` e `SDL_GAMECONTROLLERCONFIG_FILE=/opt/inttools/gamecontrollerdb.txt`
  (sono le righe nel modello). Cosi' i tasti A/B seguono la scelta dell'utente. Senza, l'utente resta bloccato.
- Se l'app legge i tasti dal terminale (dialog, `read`), all'avvio deve scartare i tasti rimasti in coda, perche' possono
  arrivare dallo store (l'A premuto su "Avvia") e chiuderebbe l'app subito. Ad esempio:
  `sleep 0.2; while read -rsn1 -t 0.05 _ < /dev/tty1; do :; done`.
- Ogni finestra `dialog` con `timeout` (es. 60 secondi).
- Alla chiusura ripristina lo schermo (`printf "\033c" > /dev/tty1`) e ferma `gptokeyb` (trap EXIT, come nel modello).
- App grafiche SDL2 su R36S: `SDL_VIDEODRIVER=kmsdrm` e `SDL_VIDEO_EGL_DRIVER=libmali.so` (driver GPU Mali).

## L'icona

- File PNG, valido, **max 512 KB**, consigliato 640x480 o simile (anteprima a schermo intero in ES).
- Percorso nello zip: `<id>/icon.png`.
- Lo store la copia in `images/<Nome App>-image.png` e aggiunge la voce a `gamelist.xml`
  (nome, descrizione, genere "Homebrew"). Alla rimozione toglie voce e immagine.

## manifest.json

```json
{
  "id": "mia-app",
  "name": "Mia App",
  "version": "1.0.0",
  "description": "What it does, in one line (English)",
  "description_it": "Cosa fa, in una riga (facoltativa)",
  "author": "nome-autore",
  "type": "ports",
  "launcher": "Mia App.sh",
  "icon": "mia-app/icon.png",
  "version_file": "mia-app/version.txt",
  "url": "https://github.com/AUTORE/REPO/releases/download/v1.0.0/mia-app-1.0.0.zip",
  "sha256": "<hash sha256 dello zip, 64 caratteri esadecimali>",
  "license": "GPL-3.0",
  "source": "https://github.com/AUTORE/REPO"
}
```

- `description`: **in inglese** (e' la lingua di default dello store), massimo 300 caratteri. `description_it` e' facoltativa:
  se c'e', gli utenti con lo store in italiano vedono quella.
- `id`: solo `a-z`, `0-9`, `-` (2-41 caratteri), uguale al nome della cartella nello zip.
- `type`: sceglie dove compare l'app, ed e' anche la sua categoria nello store:
  - `tools`: strumenti a riga di comando o a menu testuale (`dialog`), che si avviano dal menu Tools
    (es. info di sistema, backup, gestori di file, utility di rete).
  - `ports`: homebrew con interfaccia grafica (SDL2 ecc.), che compaiono nel menu Ports (es. OpenHomeNX).
  Non sono accettati giochi commerciali, emulatori o port di giochi esistenti: per quelli esiste PortMaster. Un gioco originale e non commerciale va bene (tipo `ports`).
- `launcher`: nome esatto del `.sh` alla radice dello zip. `icon`: percorso esatto nello zip.
- `version_file`: file nello zip (di solito `<id>/version.txt`) la cui **prima riga** e' la versione installata.
  Deve essere uguale a `version` del manifest (il validatore lo controlla). Vedi "Aggiornamenti".
- `url`: HTTPS, link diretto allo zip (una GitHub Release va bene).
- Calcolo hash: `shasum -a 256 mia-app-1.0.0.zip` (macOS) o `sha256sum` (Linux).
- Ogni nuova versione = nuovo zip + nuovo hash + `version` aumentata.

## Controllo prima di consegnare

Esegui e riporta l'esito:

```bash
unzip -l <id>-<versione>.zip | head -20     # il .sh e' alla radice, c'e' <id>/icon.png
file <id>/<binario>                          # deve dire: ELF 64-bit ... ARM aarch64
bash -n "<Nome App>.sh"                      # nessun errore di sintassi
python3 scripts/validate.py apps/<id>/manifest.json   # deve stampare OK
```

Il validatore controlla: campi, hash, percorsi pericolosi, launcher e icona presenti,
`dialog` senza `gptokeyb`, pattern sospetti (`rm -rf /`, `curl | sh`, `dd of=/dev`...).

## Cosa NON fare

- Non usare il tipo `root` (zip con percorsi tipo `roms/ports/...`): e' solo per pacchetti vecchi.
- Non chiedere all'utente di eseguire comandi o modificare file a mano dopo l'installazione.
- Non scaricare altro durante l'installazione: tutto deve stare nello zip.
