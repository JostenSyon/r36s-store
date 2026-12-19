# Registro delle decisioni e degli errori

Formato: cosa e' successo, perche', cosa abbiamo deciso.

## D1. Un solo file da copiare
Installare lo store deve essere facilissimo. `R36S Store.sh` contiene client, catalogo e app demo e si
auto-estrae. L'utente copia un file in `tools` e basta.

## D2. Catalogo locale prima, GitHub dopo
Per iniziare a provare senza server il catalogo e' dentro il payload (`catalog.json`, percorsi
relativi). Il client e' gia' pronto a leggere l'indice online (`R36S_INDEX` o URL in cima al file).

## D3. Manifest = unico contratto
L'autore compila un file; l'installazione e' sempre uguale. Niente script di installazione per app.

## E1. `tar` come root sulla SD fallisce
Sintomo: "Errore estrazione". Causa: exFAT non permette `chown`; `tar` da root prova a mantenere i
proprietari. Fix: `tar xz --no-same-owner --no-same-permissions -m`.

## E2. Tasti A/B invertiti nel menu
Causa: `gptokeyb` avviato senza `SDL_GAMECONTROLLERCONFIG_FILE` e senza `keys.gptk`. Fix: stessa
procedura di Terminal-Launcher; la scelta A/B dell'utente si legge da `keys.gptk`.

## E3. Utente bloccato in "System Info"
Causa: l'app apriva una finestra `dialog` senza avviare `gptokeyb`. Fix: ogni app con interfaccia
avvia `gptokeyb`, mette un `timeout`, ripulisce alla chiusura. Il validatore ora lo controlla.

## D4. Il tipo `root` esiste solo per OpenHomeNX
Lo zip della release ha percorsi completi (`roms/ports/...`). Il tipo `root` li accetta solo in
`home/ark/`, `roms/ports/`, `roms/tools/`. Per i pacchetti nuovi vale lo standard v1 (`tools`/`ports`).

## D5. La versione installata si legge da un file dell'app (`version_file`)
OpenHomeNX ha un auto-updater: il registro dello store non sa quando l'app si aggiorna da sola. Lo store
legge `version_file` (prima riga) e lo confronta numericamente col catalogo.

## E4. Dati utente persi installando dallo store (errore mio)
Durante un test ho cancellato la cartella di OpenHomeNX, che conteneva anche i dati dell'utente accanto
al binario. Recuperati dal backup. Regola: **prima di cancellare o sovrascrivere, backup e controllo di
cosa contiene la cartella**. Le app devono tenere i dati fuori dallo zip, cosi' un'installazione non li
tocca. Lo store non cancella mai file che non ha installato.

## E5. La release su GitHub non era la versione usata
Lo zip pubblicato (v0.3.7) era in formato legacy e molto piu' vecchio della build locale: installato con
i dati nuovi, andava in errore. Fix lato progetto OpenHomeNX: pubblicare lo zip `--port` e aggiungere
`version.txt` (istruzioni in `NEXT_RELEASE.md` nel loro repo).

## D6. Refresh di EmulationStation
Dopo un'installazione/rimozione, all'uscita il client termina con codice 77 e il launcher esegue
`systemctl restart emulationstation` come ultimo passo.

## D7. Grafica: programma SDL2 in C, client python come motore
Scelta: piccolo programma SDL2 in C che disegna soltanto; installazione/rimozione restano nel client python
(`list-tsv`, `install`, `remove`), cosi' c'e' una sola logica. Input dalla tastiera virtuale di `gptokeyb`
(`keys.gptk`), quindi segue la scelta A/B dell'utente. Fallback automatico al menu `dialog` se la UI non parte.
Stile ispirato a OpenHomeNX (lista a sinistra, scheda a destra, barra tasti).

## D8. Compilazione: nel container Docker (prima sulla console)
Prima si compilava sulla console via SSH (`scripts/build_ui_r36s.sh`): serviva sempre una console con dArkOS
collegata. Ora c'e' un container (`docker/Dockerfile`, `scripts/build_ui_docker.sh`): Debian 12 aarch64 con gcc 12
e SDL2, lo stesso sistema di dArkOS. Il codice e' C e usa solo dichiarazioni minime per image/ttf (`ui/compat/`),
quindi il binario chiede al massimo la glibc 2.34 e gira anche su ZyperOS (glibc 2.42). Si prova sul Mac con le
librerie di Homebrew. La compilazione sulla console resta possibile. Il binario finito viene incluso nel file unico.

## D9. (superata da D11) Protezione "nessun input" nella grafica
Se la grafica parte ma i tasti non arrivano (gptokeyb non raggiunge SDL sotto kmsdrm), l'utente resterebbe
bloccato davanti a uno schermo fermo. Dopo 30 s senza alcun tasto la UI esce con codice 3 e il launcher mostra
il menu `dialog`, la cui via dei tasti e' verificata. Qualsiasi uscita con codice diverso da 0/77 ripiega allo stesso modo.

## E6. Crash di `SDL_RenderReadPixels` sulla SDL della console
La SDL della console (con patch Rockchip/RGA) va in segmentation fault leggendo i pixel dal renderer e non ha il
driver video `dummy`. Per le schermate di prova la UI disegna con un renderer software su una superficie
(`R36S_UI_SHOT`), senza finestra. Drivers disponibili sulla console: KMSDRM e offscreen.

## E7. Sul Mac SDL2_image di Homebrew non si avvia
`libSDL2_image` cerca `libjxl.0.12.dylib` che non e' piu' installata (c'e' la 0.12.0_1 e la 0.13.0 nel Cellar, ma
manca il link). Aggirato solo per le prove con `DYLD_FALLBACK_LIBRARY_PATH` verso una cartella temporanea con i link;
non si e' toccato Homebrew. Non riguarda la console.

## D10. Inglese di default, impostazioni minime, aggiornamento dello store
Pubblico internazionale (R36S) ma l'utente e' italiano: lingua di default inglese, italiano selezionabile. Le impostazioni
sono solo quattro (Lingua, Tema, Aggiorna lo store, Informazioni) in un file di testo semplice letto da UI e client.
L'aggiornamento dello store usa un `store.json` con hash, cosi' vale lo stesso controllo di integrita' delle app. Il file
unico si sostituisce con un rename (non si scrive dentro lo script in esecuzione).
Da fare alla pubblicazione: il client oggi usa il catalogo incluso (`catalog.json`) prima di quello online; va deciso
se invertire l'ordine (online per primo, incluso come ripiego offline) e fissare `ONLINE` in `client/r36s-store.py`.

## D11. Start per le Impostazioni, terminale zittito, guardia "nessun input" tolta
Nella mappa del sistema (`/opt/inttools/keys.gptk`) Start e A sono entrambi `enter` (e Select e B `esc`), quindi lo store non
puo' distinguerli. Il launcher genera `/tmp/r36s-store-keys.gptk` dalla mappa di sistema cambiando solo la riga `start` in `f1`
(stesso schema usato dai launcher di sistema): A/B restano quelli scelti dall'utente. Se la copia fallisce si usa la mappa originale
(Start = Invio, le Impostazioni non sono raggiungibili ma lo store funziona).
Durante l'uso `stty -F /dev/tty1 -echo`: gptokeyb scrive i tasti anche nel terminale, e alla chiusura comparivano sul nero. Echo ripristinato alla fine.
La guardia "nessun tasto" (D9) e' stata **tolta**: scattava anche con l'utente fermo a leggere. Il ripiego sul menu a testo resta solo se la grafica non si avvia (SDL, finestra, font) o va in crash.
La schermata di avvio dura almeno 1,6 s e ridisegna il logo intero ogni 60 ms (con KMS a doppio buffer un solo frame puo' non vedersi, e un secondo `present` senza ridisegnare mostra un buffer indefinito: errore della prima correzione). La UI scrive in `/tmp/r36s-store-ui.log` una riga `splash: logo caricato/NON caricato, N ms, driver X` per la diagnosi.

## D12. Controllo di gptokeyb all'avvio
Il launcher non lancia piu' la grafica "alla cieca": avvia gptokeyb e controlla (fino a 2 s) che il processo sia vivo e che
compaia la tastiera virtuale `Fake Keyboard` in `/proc/bus/input/devices` (sulla console arriva in ~0,3 s). Se fallisce riprova una
volta; se fallisce ancora mostra "Controls not available / Controlli non disponibili" per 5 s ed esce, invece di lasciare una
schermata muta. Non si puo' sapere in anticipo se i tasti arriveranno davvero all'app (si vede solo premendone uno), ma questo
copre il guasto reale: gptokeyb mancante, non avviabile o senza /dev/uinput.
Attenzione ai test via SSH: `pkill -f "gptokeyb -1"` uccide anche la sessione SSH se il comando contiene quel testo (usare i PID).

## D13. Contenuto del catalogo e catalogo online per primo
- Il catalogo di produzione contiene solo app vere: OpenHomeNX e System Info (strumento reale con CPU per core, frequenza,
  temperatura, RAM, swap, GPU, dischi, batteria e rete). Hello Demo e gli altri esempi stanno in `examples/` e
  si includono nel file solo con `make_dist.py --with-demo` (test).
- Lo store **non contiene se stesso**: si aggiorna da Impostazioni -> "Aggiorna lo store" (`store.json`). Due canali per
  aggiornare lo stesso file sarebbero un rischio senza vantaggi.
- Ordine del catalogo: online -> ultima copia scaricata (`~/.r36s-store-cache/index.json`) -> `catalog.json` incluso nel file.
  Gli URL relativi (icone) si risolvono sempre rispetto all'online. Informazioni mostra quale e' in uso.
- Le app locali (`src/*`) entrano nel catalogo online solo quando esiste un URL pubblico dello zip (asset di una Release del
  repo dello store) con il suo manifest in `apps/<id>/`: finche' non c'e', System Info compare solo nel catalogo incluso e
  quindi non nell'elenco online (da sistemare alla pubblicazione).

## E8. App avviata dallo store: si chiude subito? (da verificare)
Segnalato: avviando un'app appena installata da "Avvia", l'utente viene "buttato fuori" e parte il riavvio di ES. Regola voluta:
ES si riavvia solo quando si esce dallo store (o l'app avviata finisce) e c'e' stata un'installazione, mai mentre l'app e' aperta.
Il launcher la rispetta (il riavvio e' l'ultimo passo, dopo che l'app e' terminata), quindi se l'app si chiude subito va capito perche'.
Ipotesi non confermata: tasti rimasti nella coda del terminale (non provata: sulla console nessun processo tiene aperto /dev/tty1).
Diagnosi: il launcher scrive `/tmp/r36s-store-launch.log` (comando, codice di uscita, durata, output dell'app).
Misure gia' prese (innocue): `tcflush` prima di avviare l'app, System Info scarta i tasti all'avvio, regola nello standard pacchetto.

## D14. Aggiornare un'app toglie i file vecchi
Se una versione nuova rinomina o rimuove file (es. System Info.sh -> System Info ++.sh), l'installazione toglie quelli registrati
della versione precedente che il nuovo zip non contiene (e la voce di gamelist con la sua immagine), altrimenti resterebbero
launcher orfani nel menu. Le cartelle si tolgono solo se vuote; i dati utente fuori dallo zip non si toccano.
