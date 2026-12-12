# Architettura di R36S Store

Store di app per R36S (dArkOS/ArkOS). Tutto su GitHub: nessun server, nessun dominio.

## Componenti

```
 autore app                      GitHub                              console R36S
 ----------                      ------                              ------------
 zip + manifest.json  --PR-->  apps/<id>/manifest.json
                                 |  (azione: scripts/validate.py)
                                 v  merge su main
                               deploy.yml: validate + build_index.py
                                 v
                               GitHub Pages: index.json  <--------  R36S Store.sh
                               Release dell'autore: zip  <--------   (client + UI)
```

| Parte | File | Cosa fa |
|-------|------|---------|
| Standard pacchetto | `PACKAGE_SPEC.md`, `templates/launcher-port.sh` | Come deve essere fatto uno zip per lo store |
| Manifest | `apps/<id>/manifest.json` | Scheda dell'app: versione, url, sha256, launcher, icona |
| Validatore | `scripts/validate.py` | Controlla manifest e zip (hash, percorsi, script sospetti, launcher, icona) |
| Indice | `scripts/build_index.py` | Genera `site/index.json` e una pagina HTML |
| CI | `.github/workflows/` | `pr.yml` valida le PR, `deploy.yml` pubblica su Pages |
| Client | `client/r36s-store.py` | Scarica, verifica sha256, estrae, registra, rimuove, aggiorna `gamelist.xml` |
| Interfaccia | `ui/r36s_store_ui.c` (SDL2), `client/r36s-store.py` (menu `dialog` di ripiego) | Vedi `docs/UI.md` |
| Distribuzione | `scripts/make_dist.py` -> `dist/R36S Store.sh` | UN solo file: launcher + payload tar.gz con client e catalogo |

## Il file unico `R36S Store.sh`

Si copia in `/roms/tools`. E' uno script bash seguito da un archivio tar.gz in coda
(dopo la riga `__PAYLOAD__`). Ad ogni avvio estrae il payload in `r36s-store/` accanto a se',
avvia `gptokeyb` con la mappa di sistema, lancia il client e, se qualcosa e' cambiato
(exit code 77), riavvia EmulationStation.

## Il client (`client/r36s-store.py`)

Solo libreria standard di python3.

- **Catalogo**: `R36S_INDEX`, altrimenti `catalog.json` accanto allo script (dentro il payload),
  altrimenti l'indice online. Gli URL non http sono percorsi relativi al catalogo.
- **Tipi di pacchetto** (`type`): `tools` -> `/opt/system/Tools`, `ports` -> `/roms/ports`,
  `root` -> zip con percorsi completi, solo `home/ark/`, `roms/ports/`, `roms/tools/`.
- **Installazione**: sha256 -> controllo percorsi -> estrazione -> permessi di esecuzione ->
  registrazione in `gamelist.xml` (voce + icona in `images/`) -> registro `~/.r36s-store.json`.
- **Versione installata**: se il manifest ha `version_file`, vale il file (l'app puo' aggiornarsi
  da sola); altrimenti il registro. Confronto numerico.
- **Rimozione**: cancella i file registrati, toglie la voce di `gamelist.xml`, rimuove le cartelle
  rimaste vuote (mai quelle di sistema).
- **Exit code 77**: qualcosa installato/rimosso -> il launcher riavvia ES.
- **CLI**: `list`, `install ID`, `remove ID` (senza argomenti: menu).

## Icona del catalogo (per la grafica)

Ogni app ha `apps/<id>/icon.png` accanto al manifest: PNG quadrato, consigliato 256x256, max 128 KB.
E' diversa dall'icona nello zip (che serve a EmulationStation): quella del catalogo e' disponibile
**prima** dell'installazione. `build_index.py` la copia in `site/icons/<id>.png` e scrive `icon_url` nell'indice;
`make_dist.py` fa lo stesso nel file unico. Il client la risolve (`icon_path`) e la mette in cache se e' online.

## Interfaccia verso la grafica

`r36s-store.py list-json` stampa una riga JSON con tutte le app: `id, name, version, installed, status
(new|installed|update), author, description, type, license, where, removable, icon`. I comandi
`install ID` e `remove ID` stampano `ok` (exit 0) oppure `ERRORE: ...` su stderr (exit 1).

## Sicurezza

- Hash sha256 obbligatorio e fissato nel catalogo: se lo zip cambia, l'installazione fallisce.
- Percorsi: niente `..`, niente assoluti, niente symlink; `root` solo nelle cartelle consentite.
- Il validatore segnala pattern pericolosi (`rm -rf /`, `curl | sh`, `dd of=/dev`...) e script con
  `dialog` senza `gptokeyb` (utente bloccato). Non sostituisce la lettura degli script da parte
  del maintainer.
- Il pad: tutte le app con interfaccia devono avviare `gptokeyb` con `/opt/inttools/keys.gptk`.

## Roadmap

1. Interfaccia grafica SDL2: prima versione fatta (`docs/UI.md`); da provare sullo schermo vero.
2. Pubblicazione su GitHub Pages e primo catalogo reale.
3. Controlli automatici aggiuntivi sulle PR (opzionale).
4. Ricerca, categorie, screenshot.
