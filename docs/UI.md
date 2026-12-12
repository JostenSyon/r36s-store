# Interfaccia grafica (ui/r36s_store_ui.c)

Programma SDL2 in C (circa 500 righe), 640x480. Disegna soltanto: i dati vengono da
`r36s-store.py list-tsv` e le azioni sono `install ID` / `remove ID` del client. Vedi `docs/DECISIONS.md` (D7, D8).

## Schermata

- In alto: titolo e numero di app. A sinistra la lista (11 righe, scorre); pallino verde = installata,
  oro = aggiornamento disponibile. A destra la scheda: icona 128x128 (da `icon_url`), nome, tipo,
  versione, sviluppatore, stato, licenza, descrizione e pulsanti (Installa/Aggiorna/Reinstalla, Rimuovi).
- In basso la barra dei tasti. Colori e disposizione ispirati a OpenHomeNX.

## Lingua e impostazioni

- Lingua di default: **inglese** (poi italiano). Le stringhe sono in una tabella (`STR`) in `ui/r36s_store_ui.c`
  e in `tr()` nel client (anche il menu `dialog` di ripiego e i messaggi di avanzamento/errore). Le descrizioni delle app
  restano quelle scritte dagli autori nel manifest.
- **Start** apre Impostazioni (e le chiude): Lingua, Tema, Aggiorna lo store, Informazioni (A o Sinistra/Destra cambia).
- Le scelte stanno in `<HOME>/.r36s-store.cfg` (`lang=en|it`, `theme=0|1`), lette sia dalla UI sia dal client.
  `R36S_LANG` e `R36S_THEME` le sovrascrivono (prove).
- "Aggiorna lo store": il client legge `store.json` (`version`, `url`, `sha256`) accanto al catalogo online; se la versione
  e' piu' nuova scarica il nuovo file unico, controlla l'hash e lo sostituisce con un rename su `$R36S_SELF` (il launcher lo
  esporta). Il rename e' sicuro anche con lo script in esecuzione. La versione dello store e' in `store-version.txt` (`STORE_VERSION` in `make_dist.py`).
  `make_dist.py` scrive `dist/store.json` (URL dal `R36S_STORE_URL`, hash incluso).
- Prove: `R36S_UI_OPEN=settings|about` con `R36S_UI_SHOT` salva quelle schermate.

## Temi e schermata di avvio

- Due temi: verde acqua (default) e neon (nero, viola e azzurro, dal logo). In lista **Sinistra** apre Impostazioni, dove si cambia il tema (`R36S_THEME=0|1` per le prove). I colori sono in `apply_theme()`.
- Il logo si mostra anche **in uscita** per 1 s, col messaggio "A presto" (o "Aggiorno EmulationStation..." se e' cambiato qualcosa, "Avvio..." con Avvia).
- All'avvio si mostra `splash-logo.png` (340x340, da `ui/assets/`) su nero con "Carico il catalogo..." per almeno 1,2 s;
  `R36S_UI_SPLASH=1` (o `2` per la versione "uscita") con `R36S_UI_SHOT` salva la schermata di avvio. `ui/assets/icon.png` (256x256) e' l'icona dello store.

## Tasti (arrivano da gptokeyb come tastiera, quindi seguono la scelta A/B dell'utente)

| Dove | Tasto | Azione |
|------|-------|--------|
| Lista | Su/Giu, L1/R1 | scegli app, pagina su/giu |
| Lista | A (Invio) | azione principale (installa / aggiorna / reinstalla) |
| Lista | Destra | passa ai pulsanti (per Rimuovi) |
| Ovunque | Start | Impostazioni (il launcher mappa Start su F1, vedi D11) |
| Pulsanti | (da sinistra) Avvia (solo se installata), azione principale, Rimuovi |
| Pulsanti | Sinistra/Destra | scegli pulsante; A conferma; B o Sinistra torna alla lista |
| Lista | B (Esc) | esce |
| Messaggio | A o B | chiude |

## Codici di uscita (li legge `R36S Store.sh`)

| Codice | Significato | Il launcher |
|--------|-------------|-------------|
| 0 | uscita normale | chiude |
| 77 | installato/rimosso qualcosa | riavvia EmulationStation |
| 78 | "Avvia": la UI ha scritto percorso del launcher e flag "cambiato" in `/tmp/r36s-store-launch` (o `R36S_LAUNCH_FILE`) | chiude gptokeyb, avvia l'app, poi riavvia ES solo se era cambiato qualcosa |
| 3 | grafica non disponibile (video, finestra, font) | ripiega sul menu `dialog` |
| altro (crash) | errore | ripiega sul menu `dialog` |

`R36S_NO_UI=1` forza il menu a testo.

## Variabili per le prove

`R36S_CLIENT` (percorso di `r36s-store.py`), `R36S_ROOT`, `R36S_INDEX`, `R36S_FONT`,
`R36S_UI_SELECT=n` e `R36S_UI_FOCUS=1` (stato iniziale), `R36S_UI_SHOT=file.bmp` (salva una schermata e
esce, senza finestra), `R36S_UI_KEYS="down,enter,enter,esc"` (tasti simulati: up, down, left, right, enter, esc).

## Compilare

- **Mac** (prove): `cc -std=c11 -O2 -Wall -o build/r36s-store-ui-mac ui/r36s_store_ui.c $(pkg-config --cflags --libs sdl2 SDL2_image SDL2_ttf)`
- **Console** (binario vero): `scripts/build_ui_r36s.sh <IP>` compila sulla console via SSH con `gcc` e scarica
  `build/r36s-store-ui`. Usa `ui/compat/SDL_ttf.h` e `SDL_image.h` (dichiarazioni minime: sulla console ci
  sono i `.so.0` ma non gli header). `scripts/make_dist.py` include il binario nel file unico se esiste.

## Limiti noti / prossimi passi

- Durante il download la finestra non risponde (chiamata sincrona al client): c'e' il messaggio "Scarico e installo...".
- Il font e' DejaVu di sistema (sulla console) o Arial (Mac). Da valutare se includerne uno.
- Non ancora: ricerca, categorie, screenshot, scorrimento della descrizione lunga.
- Lo schermo vero (`kmsdrm`) e i tasti reali vanno provati sul dispositivo: dalle prove via SSH si e' verificato
  disegno, font, icone, installazione e rimozione, non la visualizzazione sul display.
