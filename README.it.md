# <img src="docs/img/icon-bag.png" width="40" align="center"> R36S Store

**Lo store di app per console portatili.**

*English: [README.md](README.md)*

Un piccolo store di app per la console **R36S** (dArkOS/ArkOS e ZyperOS), per **homebrew indipendente**: app, strumenti e giochi originali non commerciali. I port di giochi esistenti non sono accettati: per quelli c'è PortMaster.
Tutto vive su GitHub: nessun server, nessun dominio. Il catalogo è un file statico su GitHub Pages e le app si scaricano
dalle Release GitHub dei loro autori, controllate con sha256.

## Installazione

1. Scarica `R36S-Store.sh` dall'[ultima release dello store](https://github.com/JostenSyon/r36s-store/releases/latest/download/R36S-Store.sh).
2. Copialo nella cartella `tools` della scheda SD (`roms/tools`).
3. Sulla console apri **Tools > R36S Store** (su **ZyperOS**: mettilo in `Roms/Ports` e aprilo da **Ports**; non serve PortMaster). Si decomprime da solo, scarica il catalogo e basta.

Lo store si aggiorna da solo dalle **Impostazioni** (tasto Start). Può anche aggiungere un collegamento in **Ports**.

## Icone

<table>
<tr>
<td align="center"><img src="docs/img/icon-bag.png" width="96" alt="Busta di cartone"><br><sub>Busta di cartone</sub></td>
<td align="center"><img src="docs/img/icon-white.png" width="96" alt="Busta bianca, console accent"><br><sub>Busta bianca</sub></td>
<td align="center"><img src="docs/img/icon-accent.png" width="96" alt="Busta accent, console bianca"><br><sub>Busta accent</sub></td>
<td align="center"><img src="docs/img/icon-classic.png" width="96" alt="Icona classica"><br><sub>Classica (solo dArkOS)</sub></td>
</tr>
</table>

Su **ZyperOS** l'icona si sceglie da **Impostazioni**. La busta bianca e quella accent sono personalizzabili: seguono l'accent scelto in ZyperOS (qui in lime). L'icona classica è esclusiva di dArkOS.

## Screenshot

<table>
<tr>
<td align="center"><img src="docs/img/icon-bag.png" width="96" alt="Icona a busta di cartone"></td>
<td align="center"><img src="docs/img/icon-classic.png" width="96" alt="Icona classica"></td>
<td align="center"><img src="docs/img/icon-white.png" width="96" alt="Busta bianca, accent lime"></td>
</tr>
<tr>
<td align="center"><img src="docs/img/cardboard-it.png" width="400" alt="Tema Cartone"><br><sub>Tema Cartone, con l'icona a busta di cartone (ZyperOS)</sub></td>
<td align="center"><img src="docs/img/neon-it.png" width="400" alt="Tema Neon"><br><sub>Tema Neon, con l'icona classica (dArkOS)</sub></td>
<td align="center"><img src="docs/img/native-white-it.png" width="400" alt="Tema nativo ZyperOS bianco"><br><sub>Tema nativo ZyperOS bianco, accent lime</sub></td>
</tr>
</table>


Temi: Verde acqua, Neon, Cartone e il tema nativo ZyperOS bianco (segue il tema chiaro/scuro e l'accent del sistema). Su ZyperOS l'icona nello scaffale si sceglie dalle **Impostazioni** (cartone, busta bianca, busta nel colore accent).

## Pubblica la tua app

**Cosa è accettato:** homebrew indipendente e non commerciale: app, strumenti e giochi originali per R36S. Niente port o emulatori di giochi esistenti o commerciali, niente ROM, niente BIOS (per quelli c'è PortMaster).

**Il minimo che serve:**
- un repo GitHub pubblico con una licenza, e una **Release GitHub** con l'app in un `.zip`;
- l'app già compilata per Linux aarch64 (lo store non compila nulla);
- nello zip: un launcher `.sh` alla radice e, accanto, una cartella con `icon.png` e `version.txt` (prima riga = la versione);
- una descrizione di una riga in inglese.

Scegli un tipo: `tools` per app testuali/`dialog` (compaiono nel menu Tools) oppure `ports` per app grafiche (compaiono nel menu Ports).

**Poi invia l'app, in uno di due modi:**
- **Facile:** apri [Issues > New issue > Submit an app](https://github.com/JostenSyon/r36s-store/issues/new?template=submit-app.yml) e compila repo, tipo e descrizione. Un bot crea la voce e apre la pull request per te.
- **A mano:** fai un fork di questo repository, aggiungi `apps/<id>/manifest.json` e `apps/<id>/icon.png`, e apri una pull request.

Parte un controllo automatico (campi, hash, percorsi pericolosi, pattern sospetti negli script). Se passa, provo l'app su una vera R36S e faccio il merge.
Circa un minuto dopo è nello store. Per ora le approvazioni sono manuali. Le release successive della tua app vengono rilevate in automatico.

Esempio di zip, esempi di manifest e tutti i dettagli: **[CONTRIBUTING.md](CONTRIBUTING.md)** (in inglese). Formato completo dei pacchetti: **[PACKAGE_SPEC.it.md](PACKAGE_SPEC.it.md)**.

## Note per il maintainer

- Il merge su `main` avvia `deploy.yml`: valida tutto, genera `index.json` e pubblica su GitHub Pages.
- `update-apps.yml` gira ogni ora: le app con `auto_update` nel manifest si aggiornano dalla loro ultima release GitHub.
- Lo store a file singolo si costruisce con `python3 scripts/make_dist.py` (output in `dist/`). Altro in `docs/`.

## Licenza

Il codice e la documentazione dello store sono sotto [GNU GPL v3](LICENSE): liberi da usare, studiare, modificare e condividere,
ma chi li distribuisce (anche modificati, gratis o a pagamento) deve pubblicare i sorgenti con la stessa licenza.
Ogni app del catalogo mantiene la licenza del suo autore (la vedi nello store).
