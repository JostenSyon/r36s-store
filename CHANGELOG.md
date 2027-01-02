# Changelog

## Toolbox 1.3.0
- **Device report** (About, X tenuto 3,5 secondi): scrive un file di testo in `toolbox/report/` con modello, kernel, schermo, impostazioni di avvio, chip Wi-Fi e Bluetooth, servizi e come e' stata installata la Toolbox (store o a mano). Serve per aiutare chi ha una console che non conosciamo. Non viene inviato niente da solo, e nel file non ci sono password, nomi Wi-Fi, indirizzi MAC o IP, numeri di serie o nomi di dispositivi accoppiati.
- Download: https://github.com/JostenSyon/toolbox/releases/tag/v1.3.0

## Toolbox 1.2.0 e Pulso 36 1.0.0.2
- **Toolbox, pagina Battery**: carica, stato, tensione, corrente e potenza, grafico della tensione dell'ultima ora e un registro della batteria (una riga al minuto sulla SD, anche a Toolbox chiusa). Chi lo spegne lo spegne; il CSV non si cancella mai.
- **Toolbox, pagina Services**: cosa gira ora, con un pallino verde o rosso (Bluetooth audio, Battery log e i servizi nativi di ZyperOS). A tenuto per riavviare i nostri.
- **Toolbox, pagina Autostart**: cosa parte con la console, con Repair e Restore last valid e una copia di sicurezza di `launch.sh` prima di ogni modifica.
- **Pulso 36**: il registro della batteria ora si installa su ZyperOS, parte con la console anche a Pulso chiuso, legge tensione e corrente reali e mostra Charging. E' lo stesso servizio della Toolbox (una sola copia sulla console).
- Download: https://github.com/JostenSyon/toolbox/releases/tag/v1.2.0 e https://github.com/JostenSyon/pulso36/releases/tag/v1.0.0.2.

## Toolbox 1.1.0 (la release ora e' nel repo della Toolbox)
- **Audio Bluetooth**: dalla pagina Bluetooth si installa e si disinstalla il driver passo per passo, con barra di avanzamento. Cuffie, scelta del codec e musica di prova. I tasti volume muovono anche il volume delle cuffie dentro le porte. Serve un riavvio per finire (tenendo premuto A).
- **Menu a schede** (L1/R1): Toolbox, Test e Hardware.
- Il pacchetto e il codice stanno in https://github.com/JostenSyon/toolbox (release `v1.1.0`); lo store scarica da li.

## Toolbox 1.0.0 (nuova app nel catalogo)
- Per ZyperOS (R36S, cloni e altre console): finestra nello stile di ZyperOS, con accent, chiaro/scuro, tono dello sfondo e angoli scelti nelle impostazioni del sistema.
- **LED**: trova da solo i LED, prova i colori (rosso, blu o verde, entrambi) e rimette al sistema il controllo alla fine. Il colore della tua luce (verde o blu) si salva in `r36s-boot.txt` (`zy_light=`), cosi' MENU > LED Lights > Color lo mostra giusto, senza togliere la SD.
- **Prove**: audio (toni morbidi a basso volume), schermo (tinte, sfumatura, barre, griglia, scacchiera a un pixel) e tasti (croce, A/B/X/Y, spalle, stick con i valori; B tenuto per uscire).
- **Cambio schermo e board** (`r36s-boot.txt`): elenca i pannelli e le board (R36S di serie, R36XX, motore, RGB20S, R46H e tutte le clone) e mostra in grigio quelle che non corrispondono. Una copia dell'originale resta accanto al file. Le voci non in grigio chiedono una conferma semplice; per quelle in grigio serve tenere premuto A per 3 secondi, perche' possono impedire l'avvio della console.
- Si installa dallo store (tipo `tools`, non va su dArkOS). Le scelte sono in `toolbox/toolbox.cfg`.

## Store 1.5.5
- **Lista ZyperOS: pagine che non si spostano**: elenco, dettaglio, Impostazioni e Informazioni hanno ora la stessa cornice, con il titolo sempre alla stessa altezza (prima aprendo un'app o le Impostazioni il riquadro scendeva); nel dettaglio la descrizione ha piu' righe.
- **Catalogo**: FixMaster segnata come provata su ZyperOS.
- **Tema Grafite**: neutro scuro, senza colore d'accento, in tutti gli stili (lista ZyperOS, classico quadrato e arrotondato).
- **Neon e Verde acqua nello stile arrotondato** ora usano i loro colori veri invece del grigio.
- L'indicatore "sync..." accanto al numero di app sparisce da solo quando l'aggiornamento in sottofondo finisce (prima restava finche' non si premeva un tasto).

## Store 1.5.4
- **Pagina di avanzamento**: quando si aggiorna lo store, la barra (`Checking for updates...` e download) non mostra piu' l'icona e il nome dell'app selezionata in lista: mostra l'icona e il nome dello store. Installazione, rimozione e "Aggiorna tutto" continuano a mostrare l'app in corso.

## Store 1.5.3
- **Il catalogo nuovo si scarica a ogni avvio, anche se il Wi-Fi arriva in ritardo**: prima c'era un solo tentativo da 2,5 secondi, e se il Wi-Fi si stava ancora collegando restava la lista vecchia (le app appena pubblicate non comparivano). Ora la schermata di avvio dice "Mi collego al Wi-Fi...", poi "Scarico il catalogo..." e infine "Catalogo aggiornato"; riprova per circa 60 secondi, aspetta al massimo 15 secondi e poi parte con la lista salvata, che si ricarica da sola quando il catalogo arriva.
- **In alto, accanto al numero di app, quello degli aggiornamenti** ("9 app - 1 aggiornamento"; nella grafica ZyperOS, dove lo spazio e' poco, "9 app - 1 agg.").

## Store 1.5.2
- **Tasti sulle console senza mappa** (TrimUI Brick, Brick Pro, Smart Pro, Smart Pro S, Pixel 2): se PortMaster non da' una mappa SDL per il pad, lo store usa quella che ZyperOS stesso documenta (A b0, B b1, X b2, Y b3, spalle b4/b5, L2/R2 b6/b7, Select b8, Start b9, croce fatta di tasti). Prima il pad poteva restare senza mappa e lo store senza tasti. Le altre console non cambiano.

## Store 1.5.1
- **DavMP3 su ZyperOS**: lo store lo installa gia' pronto per ZyperOS (versione 1.1.1). Lo script originale dell'autore resta intatto in `davmp3/DavMP3.orig.sh` e al suo posto si mette un launcher dello store che a ogni avvio lo adatta (tasti dalla console, musica sulla SD, audio, Minimize con la musica che continua anche durante i giochi) e al Minimize mostra un avviso nello stile di sistema. Si rifa a ogni aggiornamento e sparisce con la rimozione; su dArkOS non cambia niente. Nei manifest: `zyperos_wrapper` e `zyperos_wrapper_orig`.
- DavMP3 torna a essere segnato come provato su ZyperOS; l'aggiornamento automatico cerca il nuovo nome del file (`davmp3-arm64-ports-build.zip`).

## Store 1.5.0
- **Fix TrimUI Brick**: lo store non partiva sulla Brick. Su ZyperOS ora usa il driver video che il sistema sceglie per ogni console (`pvrfb` sulla Brick, `kmsdrm` sull'R36S); se SDL non parte riprova con `kmsdrm` e poi col default. Non scrive piu' su `/dev/tty1` se non c'e' (la Brick non ha terminale: il messaggio "Installa prima PortMaster" lo disegna la finestra).
- **crash.log**: se lo store si chiude male su ZyperOS scrive `crash.log` nella sua cartella (il precedente diventa `crash.log.1`) con versione, console, driver provati, librerie mancanti e ultime righe del log. Si puo' mandare cosi' com'e', senza dati personali. Se il programma cade, in `ui.log` resta la riga `crash: signal N`.
- **Grafica nativa ZyperOS**: tre stili (lista ZyperOS, classico quadrato, classico arrotondato) e quattro temi (Teal, Neon, Accent di sistema, Cartone terracotta). Il nome resta R36S Store.
- Pagina dettaglio: le descrizioni lunghe scorrono con Su/Giu; pallino arancione per gli aggiornamenti.
- **Aggiorna tutto** sul tasto X, mostrato nella legenda quando c'e' un'app da aggiornare.
- **Informazioni**: ora ha l'icona dello store, il titolo con la versione, la descrizione, "by JostenSyon" e il link github.com/JostenSyon/r36s-store, come nelle altre nostre app (nei tre stili).
- **Schermi di altra forma**: nello stile lista ZyperOS la tela segue lo schermo come in ZyperOS (16:9 piu' larga, 1:1 piu' alta con piu' righe; il pannello resta al centro, largo al massimo 610 px). Sul 4:3 (R36S, Brick) nulla cambia. I due stili classici restano 640x480 al centro, con le bande del colore di fondo. Provato nell'emulatore e in Docker a 1024x768, 1280x720 e 720x720; su una console con schermo 16:9 o quadrato non ancora provato.
- **Avvio molto piu' veloce**: sulla R36S il catalogo poteva volerci 25 secondi, perche' GitHub risponde su piu' indirizzi e uno che non risponde faceva aspettare tutto il timeout (6 s per l'indice, 8 s per ogni icona, una alla volta). Ora il catalogo nuovo si scarica subito in un processo a parte mentre si prepara lo schermo (al massimo 3 s di attesa, con la barra viva), i timeout sono corti (2,5-3 s), la lista parte dalla copia salvata se la rete non risponde e le icone mancanti si scaricano dopo, in sottofondo, solo se mancano o sono cambiate ("sync..." accanto al conteggio). Il controllo della nuova versione dello Store non blocca piu' l'avvio: la domanda, se serve, arriva a lista aperta.
- **Avvio**: durante il caricamento del catalogo (dalla rete, anche 10 secondi) la schermata di avvio resta viva con una barra che scorre, invece dello schermo nero.
- **Avvisi nello stile di sistema** (`R36S_UI_POPUP="Titolo|Testo|Consiglio"`): una finestra di 5 secondi che le app (per ora DavMP3) possono far apparire; segue chiaro/scuro, accent, tono dello sfondo e angoli scelti in ZyperOS; il consiglio, in piccolo, e' facoltativo.
- Provato in Docker aarch64 con una Brick simulata; su una Brick vera non ancora provato.

## Store 1.4.6
- **Controllo di compatibilita' sulla console**: prima di installare un'app che non abbiamo provato su questo sistema, lo store guarda dentro il pacchetto: le librerie che servono ai programmi e se questo sistema le ha, la CPU per cui sono compilati e gli script che usano cose solo di dArkOS. Se trova problemi lo dice ("Potrebbe non funzionare su questo sistema") e si puo' installare comunque. Le app gia' provate sul tuo sistema non ricevono l'avviso.
- Nuovo slogan: "The handheld app store" (schermata di avvio e di uscita, Informazioni, README).
- ZyperOS: la schermata di avvio e di uscita mostra l'icona scelta nelle impostazioni (la busta, nel colore giusto) sul colore del tema, piu' centrata; l'icona classica R36S resta solo su dArkOS.
- Piu' veloce: i testi si disegnano da una cache (scorrimento della lista fluido), il cambio lingua e' immediato (le descrizioni nelle due lingue arrivano insieme), il cambio icona e' piu' rapido e "Informazioni" si apre subito.
- Il catalogo scaricato da meno di 5 minuti non viene riscaricato a ogni comando.
- OpenHomeNX 0.3.9.2 e' ora provata anche su ZyperOS.

## Store 1.4.5
- **ZyperOS**: lo store ora parte anche su ZyperOS (R36S). Il launcher riconosce l'ambiente, legge i tasti direttamente dal pad (A conferma, B indietro, Start impostazioni, L1/R1 pagina) con la mappatura di ZyperOS stesso, usa il font di sistema e installa le app in Roms/Ports. **Non serve PortMaster.** Su ZyperOS i testi parlano di Ports (non di EmulationStation/Tools). Su dArkOS non cambia nulla.
- ZyperOS: nelle impostazioni c'e' "Icona dello store" (cartone, busta bianca, busta nel colore accent) con anteprima; l'icona nello scaffale Ports prende l'accent scelto in ZyperOS.
- Nel dettaglio di ogni app, le etichette dei sistemi su cui l'abbiamo provata (ZyperOS verde lime, dArkOS viola). Se un'app non e' stata provata sul tuo sistema, prima di installarla lo store avvisa; se sappiamo che non funziona, non si installa. Lo stato lo scriviamo noi nel catalogo (`tested`, `broken`): gli sviluppatori non devono fare niente.
- ZyperOS: lo store scrive il `port.json` che serve a ZyperOS per eliminare un'app direttamente (X > Elimina gioco), e se la elimini da li' non resta come installata nello store.
- Nuovo tema **Cartone** (chiaro, sfondo crema, toni di cartone). Su ZyperOS usa l'accent scelto nel sistema e, finche' non scegli un tema, segue il tema chiaro/scuro di ZyperOS (chiaro: Cartone, scuro: Neon). Su ZyperOS c'e' anche **Cartone terracotta**, con l'accent fisso in tinta col cartone.
- Durante il download di un'app, B annulla l'installazione (non resta niente a meta').
- Se l'icona di un'app cambia senza cambiare versione, lo store la riscarica (prima restava quella vecchia in cache).
- Un contatore di download a 0 ora si vede (prima restava nascosto).
- Anche **System Info++ 1.2.1** (nel catalogo) legge i tasti dal pad e non richiede piu' PortMaster su ZyperOS.
- Compilazione dell'interfaccia in un container Docker (`scripts/build_ui_docker.sh`), senza console collegata.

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
