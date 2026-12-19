# Sviluppo: come costruire, provare e pubblicare

Requisiti sul Mac: python3, `zip`, `git`. Per la grafica: SDL2, SDL2_image, SDL2_ttf (`brew install`),
`pkg-config`. Per compilare l'interfaccia per le console: Docker Desktop acceso (nessuna console collegata).

## Costruire il file da copiare sulla SD

```bash
python3 scripts/make_dist.py        # crea dist/R36S Store.sh (ignorato da git)
```

## Provare il client sul Mac (radice finta)

```bash
T=$(mktemp -d); N=$(awk '/^__PAYLOAD__$/{print NR+1; exit}' "dist/R36S Store.sh")
mkdir -p $T/tools && tail -n +$N "dist/R36S Store.sh" | tar xz -C $T/tools
cd $T/tools && R36S_ROOT=$T/sd python3 r36s-store.py list
R36S_ROOT=$T/sd python3 r36s-store.py install sysinfo && R36S_ROOT=$T/sd python3 r36s-store.py remove sysinfo
```

`R36S_ROOT` sposta tutti i percorsi di sistema sotto una cartella di prova. `R36S_INDEX` cambia il catalogo.

## Costruire il file dello store

- `python3 scripts/make_dist.py` -> `dist/R36S Store.sh` (produzione: app di `apps/` e pacchetti locali di `src/`) e
  `dist/store.json`. Con `--with-demo` aggiunge gli esempi di `examples/` (solo prove).
- Un pacchetto locale e' una cartella `src/<id>/` con `meta.json`, il launcher alla radice e `<id>/icon.png`.
- `scripts/make_icons.py` rigenera l'icona di System Info.
- **Toolbox** (`src/toolbox/`): programma SDL in `ui/toolbox_ui.c` (compilato da `scripts/build_ui_docker.sh`), launcher `Toolbox.sh`, icona generata da `ui/assets/make_toolbox_icon.py`. `make_dist.py` mette nello zip anche `zy_look.py`, `make_icon.py` e `make_toolbox_icon.py` da `ui/assets/`. Lo zip della release esce in `dist/release/toolbox-<versione>.zip` ed e' sempre identico (date e permessi fissi). Prove senza console: `TOOLBOX_PAGE=menu|buttons|screen|ledcolor|board|dtb|audio|about`, `TOOLBOX_SHOT=file.bmp`, `TOOLBOX_BOOT=<cartella con r36s-boot.txt e overlays/>`, `TOOLBOX_SYSROOT=<cartella finta di /sys>`.

## Grafica: compilare e provare

Vedi `docs/UI.md`. In breve: `scripts/build_ui_docker.sh` compila nel container (`docker/Dockerfile`: aarch64, Debian 12 come dArkOS, glibc 2.34 al massimo, quindi gira anche su ZyperOS) e mette il binario in `build/`, poi `python3 scripts/make_dist.py`. In alternativa `scripts/build_ui_r36s.sh <IP>` compila sulla console dArkOS.
Prova senza schermo: `R36S_UI_KEYS="down,enter,enter,esc" ./build/r36s-store-ui-mac` e `R36S_UI_SHOT=file.bmp`.
Sul Mac, se SDL2_image non parte per `libjxl`, vedi `docs/DECISIONS.md` E7.

## Validare un manifest

```bash
python3 scripts/validate.py apps/<id>/manifest.json
R36S_ALLOW_LOCAL=1 python3 scripts/validate.py ...   # permette http://127.0.0.1 per prove locali
```

## Mettere lo store sulla console (SSH con chiave)

```bash
scp -i ~/.ssh/<chiave> "dist/R36S Store.sh" ark@<IP>:/roms/tools/
```

## Regole per non fare danni (dagli errori in `docs/DECISIONS.md`)

- Prima di cancellare/sovrascrivere sulla console: guarda cosa c'e' e fai un backup.
- Mai password in script o documenti. L'accesso e' a chiave.
- Ogni app con interfaccia usa `gptokeyb` e un `timeout`.
- Prova sempre su radice finta (`R36S_ROOT`) prima della console.
- Un commit per cambiamento logico; aggiorna `CHANGELOG.md` e, se cambia una scelta, `docs/DECISIONS.md`.
