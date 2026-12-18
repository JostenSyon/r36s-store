# Changelog

## Store 1.4.4
- Nel dettaglio di ogni app compare il numero di download dei suoi file su GitHub (si aggiorna ogni giorno; conta anche i download fatti fuori dallo store).
- Lista app piu' larga: il nome e' sempre intero e la versione si accorcia se serve (es. 2026.12.16-80 -> 26.12.16).
- Versione, licenza e sviluppatore non escono piu' dallo schermo: se il testo e' lungo si accorcia con "...". La licenza puo' essere piu' lunga.
- Nuova app nel catalogo: Free Hunt 1943.
- Lo script degli aggiornamenti automatici toglie i prefissi non numerici dai tag delle release (beta-2026.12.16-80 -> 2026.12.16-80).

## Store 1.4.3
- Quando un'app ha un aggiornamento, lo stato dice solo "Aggiornabile" (prima la versione lunga usciva dallo schermo).
- La domanda "Aggiornare ...?" mostra anche la versione installata e quella nuova (es. 1.0 -> 1.0.0.1).
- Testo italiano piu' chiaro dopo l'installazione: "Comparira' in EmulationStation quando esci dallo store".
- Nuova app nel catalogo: Pulso 36 (fork con traduzione italiana).

## Store 1.4.2
- Se lo zip di un'app non ha l'icona, per EmulationStation si usa quella del catalogo.
- Per gli autori: `icon.png` e `version.txt` nello zip sono facoltativi (senza `version.txt` si usa il tag della release).
- Nuova app nel catalogo: DavMP3.

## Store 1.4.1
- Il tema neon e' ora quello predefinito (chi ha gia' scelto un tema lo mantiene).

## Store 1.4.0
- Voce "R36S Store" anche in Ports: all'avvio chiede una volta (si cambia in Impostazioni > Mostra in Ports). In Ports c'e' solo un collegamento che avvia lo store vero (quello in Tools), con icona e voce in gamelist.xml.
- All'avvio controlla (3 s al massimo) se c'e' uno store piu' nuovo e propone di aggiornarlo.
- Aggiornamento automatico delle app: `auto_update` nel manifest + workflow orario (`update-apps.yml`, `scripts/update_apps.py`). Attivo per OpenHomeNX.

## Non rilasciato
- Client: comando `list-json`, errori brevi da CLI, icona del catalogo (`apps/<id>/icon.png` -> `icon_url`).
- Validatore: richiede e controlla l'icona del catalogo (PNG, max 128 KB).
- OpenHomeNX 0.3.8: manifest aggiornato al pacchetto port (`roms/ports/OpenHomeNX.sh` + `roms/ports/openhomenx/`, con `version.txt`). Provato in radice finta con lo zip locale (hash e layout ok); la release GitHub v0.3.8 va ancora pubblicata.
- Descrizioni in due lingue: `description` in inglese + `description_it` facoltativa (client, validatore, standard pacchetto); UI: conferma e "nessuna app" ora tradotte.
- **System Info ++** 1.0.0 (rilascio con la numerazione ripartita da 1.0; prima era "System Info" 1.1.0): rinominato; aggiunge governor CPU (con min/max), governor GPU e DMC, scheduler disco, versione del sistema (Debian + build dArkOS) e data del kernel. Client: aggiornando un'app, i file e la voce di lista della versione precedente che non esistono piu' vengono tolti.
- "Avvia": svuotata la coda di input prima dell'app e registro di diagnosi `/tmp/r36s-store-launch.log` (causa dell'uscita immediata ancora da verificare, vedi E8).
- **Catalogo**: demo fuori dalla produzione (`examples/`, `--with-demo`); catalogo online per primo con cache e copia inclusa; Informazioni mostra la fonte.
- **System Info** vero (`src/sysinfo`): CPU totale e per core, frequenza, temperatura, load, GPU, RAM, swap, dischi, batteria, rete, in tempo reale; icona propria. Store 1.2.0.
- Il logo anche in uscita, con messaggio (A presto / Aggiorno EmulationStation... / Avvio...).
- Launcher: controlla che gptokeyb parta e crei la tastiera virtuale (riprova una volta, poi avvisa ed esce).
- Start apre le Impostazioni (mappa gptokeyb dedicata, Start su F1), tasti non piu' visibili sul terminale alla chiusura, guardia "nessun input" rimossa (il ripiego su dialog resta solo se la grafica non parte), schermata di avvio con doppio present.
- Lingua (inglese di default, italiano) e schermata Impostazioni: Lingua, Tema, Aggiorna lo store, Informazioni. Client: `store-update`, `tr()`; `dist/store.json`.
- UI: tema neon (dal logo) con scelta salvata, schermata di avvio con logo; `ui/assets/` con icona e logo dello store.
- UI: pulsante **Avvia** per le app installate (`list-tsv` ha la colonna 13 con il percorso del launcher; la UI esce con 78 e il launcher dello store avvia l'app).
- UI: conferma prima di installare/rimuovere e barra di avanzamento (il client emette `P <pct> <testo>` con `R36S_PROGRESS=1`).
- **Interfaccia grafica SDL2** (`ui/`): lista a sinistra, scheda a destra con icona, installa/aggiorna/rimuovi,
  protezione "nessun input" e ripiego automatico sul menu a testo; compilazione sulla console (`scripts/build_ui_r36s.sh`).
- Client: `list-tsv`; launcher: avvia la grafica e ripiega su `dialog`.
- Documentazione: `docs/UI.md`, decisioni D7-D9 ed errori E6-E7.

## Stato di partenza (commit iniziale)
- Client da console con menu `dialog`: installa, aggiorna, rimuove.
- Standard pacchetto v1, validatore, indice, workflow GitHub.
- Tipi `tools`, `ports`, `root`; icona + `gamelist.xml`; `version_file`; refresh di EmulationStation.
- App demo (Hello Demo, System Info) e OpenHomeNX nel catalogo.
