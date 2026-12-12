# R36S Store

Store di app per R36S (ArkOS/dArkOS), tutto su GitHub: nessun dominio, nessun server.

Formato dei pacchetti: vedi **[PACKAGE_SPEC.it.md](PACKAGE_SPEC.it.md)** (da dare a chi prepara l'app) e `templates/launcher-port.sh`.

## Aggiungere un'app (per gli autori)

1. Pubblica l'app come **zip in una GitHub Release** del tuo repo.
2. Calcola l'hash: `shasum -a 256 app.zip`
3. Fai una PR che aggiunge **un solo file**: `apps/<id>/manifest.json`

```json
{
  "id": "mia-app",
  "name": "Mia App",
  "version": "1.0.0",
  "description": "Cosa fa, in una riga",
  "author": "tuonome",
  "type": "tools",
  "url": "https://github.com/tuonome/mia-app/releases/download/v1.0.0/mia-app.zip",
  "sha256": "<64 caratteri esadecimali>",
  "license": "MIT",
  "source": "https://github.com/tuonome/mia-app"
}
```

`type` decide dove viene estratto lo zip: `tools` -> `/opt/system/Tools`, `ports` -> `/roms/ports`.
Lo zip contiene gia' la struttura finale (es. `MiaApp.sh` + cartella `miaapp/`).

## Regola per le app con interfaccia

Se lo script usa `dialog` (o qualunque schermata), deve avviare `gptokeyb` con la mappa di
sistema, altrimenti i pulsanti non funzionano e l'utente resta bloccato. Copia le righe di
avvio da `demo/sysinfo/System Info.sh` e metti sempre un `timeout` sulle finestre.

## Cosa controlla l'azione sulla PR

Campi obbligatori, `id` uguale al nome cartella, url https, hash corretto, nessun percorso
pericoloso (`..`, assoluti, symlink), nessun pattern sospetto negli script (`rm -rf /`,
`curl | sh`, `dd of=/dev`...). Se passa, il maintainer legge gli script e fa merge.

## Pubblicazione

Al merge su `main` parte `deploy.yml`: rivalida tutto, genera `index.json` e pubblica su
GitHub Pages. Attiva Pages in *Settings -> Pages -> Source: GitHub Actions*.

## Sulla console

Copia `r36s-store.py` in `/opt/system/Tools` (con un piccolo `.sh` che lo lancia) e imposta
l'URL dell'indice (variabile `R36S_INDEX` o costante in cima al file).

## Licenza

Il codice e la documentazione dello store sono sotto [GNU GPL v3](LICENSE): liberi da usare, studiare, modificare e condividere,
ma chi li distribuisce (anche modificati, gratis o a pagamento) deve pubblicare i sorgenti con la stessa licenza.
Ogni app del catalogo mantiene la licenza del suo autore.
