#!/usr/bin/env python3
"""Crea dist/R36S Store.sh: UN SOLO FILE con dentro client, interfaccia, logo e catalogo di riserva.

Catalogo incluso (usato solo se quello online non risponde): le app di `apps/*/manifest.json` (scaricate online)
piu' i pacchetti locali di `src/*` (es. System Info, costruiti qui). Con `--with-demo` si aggiungono anche
gli esempi di `examples/*` (Hello Demo...), solo per i test: non vanno mai nel file di produzione.

Installazione: copia il file nella cartella "tools" della SD, poi Tools -> R36S Store.
"""
import glob, hashlib, io, json, os, shutil, sys, tarfile, zipfile

STORE_VERSION = "1.5.2"  # versione dello store stesso (client + UI)
WITH_DEMO = "--with-demo" in sys.argv

files = {}  # nome nel tar -> bytes
apps = []


def build_zip(src_dir):
    """Costruisce lo zip di un pacchetto locale (cartella con meta.json, launcher e <id>/icon.png): (id, meta, bytes)."""
    id_ = os.path.basename(src_dir.rstrip("/"))
    meta = json.load(open(os.path.join(src_dir, "meta.json")))
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w", zipfile.ZIP_DEFLATED) as z:
        for dp, dirs, fs in os.walk(src_dir):
            dirs[:] = [d for d in dirs if d != "ui"]  # i sorgenti C della grafica non vanno nel pacchetto
            for f in sorted(fs):
                if f in ("meta.json", "version.txt"):  # la versione la scrive lo store qui sotto, da meta.json
                    continue
                full = os.path.join(dp, f)
                info = zipfile.ZipInfo(os.path.relpath(full, src_dir), date_time=(2026, 1, 1, 0, 0, 0))
                info.external_attr = (0o755 if f.endswith(".sh") else 0o644) << 16
                info.compress_type = zipfile.ZIP_DEFLATED
                z.writestr(info, open(full, "rb").read())
        if id_ == "sysinfo" and os.path.exists("build/sysinfo-ui"):  # la finestra grafica per ZyperOS (compilata in Docker)
            info = zipfile.ZipInfo("sysinfo/sysinfo-ui", date_time=(2026, 1, 1, 0, 0, 0))
            info.external_attr = 0o755 << 16
            info.compress_type = zipfile.ZIP_DEFLATED
            z.writestr(info, open("build/sysinfo-ui", "rb").read())
        if id_ == "toolbox" and os.path.exists("build/toolbox-ui"):  # programma compilato in Docker + script condivisi (accent, tema, icona)
            for arc, path, mode in (("toolbox/toolbox-ui", "build/toolbox-ui", 0o755), ("toolbox/zy_look.py", "ui/assets/zy_look.py", 0o644),
                                    ("toolbox/make_icon.py", "ui/assets/make_icon.py", 0o644), ("toolbox/make_toolbox_icon.py", "ui/assets/make_toolbox_icon.py", 0o644)):
                info = zipfile.ZipInfo(arc, date_time=(2026, 1, 1, 0, 0, 0))
                info.external_attr = mode << 16
                info.compress_type = zipfile.ZIP_DEFLATED
                z.writestr(info, open(path, "rb").read())
        vinfo = zipfile.ZipInfo(f"{id_}/version.txt", date_time=(2026, 1, 1, 0, 0, 0))   # data e permessi fissi: lo zip e' sempre lo stesso
        vinfo.external_attr = 0o644 << 16
        vinfo.compress_type = zipfile.ZIP_DEFLATED
        z.writestr(vinfo, meta["version"] + "\n")  # versione installata, letta dallo store
    return id_, meta, buf.getvalue()


def local_package(src_dir):
    """Aggiunge un pacchetto locale al catalogo incluso (salvo che sia gia' pubblicato in apps/)."""
    id_, meta, data = build_zip(src_dir)
    if os.path.exists(f"apps/{id_}/manifest.json"):
        return  # pubblicata: si usa il manifest di apps/ (zip scaricato dalla release)
    files[f"packages/{id_}.zip"] = data
    files[f"icons/{id_}.png"] = open(os.path.join(src_dir, id_, "icon.png"), "rb").read()
    apps.append({"id": id_, "name": meta["name"], "version": meta["version"], "description": meta["description"],
                 **({"description_it": meta["description_it"]} if "description_it" in meta else {}),
                 "author": meta["author"], "type": meta["type"], "launcher": meta["launcher"],
                 "icon": f"{id_}/icon.png", "version_file": f"{id_}/version.txt", "url": f"packages/{id_}.zip",
                 "sha256": hashlib.sha256(data).hexdigest(), "license": meta["license"], "source": "local",
                 "icon_url": f"icons/{id_}.png"})


for d in sorted(glob.glob("src/*/")):
    local_package(d)
if WITH_DEMO:
    for d in sorted(glob.glob("examples/*/")):
        local_package(d)

for mp in sorted(glob.glob("apps/*/manifest.json")):  # app di terzi, scaricate online
    m = json.load(open(mp))
    ic = os.path.join(os.path.dirname(mp), "icon.png")
    if os.path.exists(ic):  # icona del catalogo (come fa build_index.py per Pages)
        files[f"icons/{m['id']}.png"] = open(ic, "rb").read()
        m["icon_url"] = f"icons/{m['id']}.png"
    apps.insert(0, m)
files["catalog.json"] = json.dumps({"version": 1, "apps": apps}, indent=1).encode()
files["r36s-store.py"] = open("client/r36s-store.py", "rb").read()
files["store-version.txt"] = (STORE_VERSION + "\n").encode()
files["store-icon.png"] = open("ui/assets/icon.png", "rb").read()
files["zy_look.py"] = open("ui/assets/zy_look.py", "rb").read()  # accent e tema chiaro/scuro di ZyperOS
files["make_icon.py"] = open("ui/assets/make_icon.py", "rb").read()  # icona dello store su ZyperOS (accent dell'utente)
files["wrapper-davmp3.sh"] = open("wrappers/davmp3.sh", "rb").read()  # launcher di DavMP3 per ZyperOS (il client lo mette al posto di quello per dArkOS)
files["keys-zyperos.gptk"] = open("ui/assets/keys-zyperos.gptk", "rb").read()  # tasti su ZyperOS
SPLASH = "ui/assets/splash-logo.png"
if os.path.exists(SPLASH):
    files["splash-logo.png"] = open(SPLASH, "rb").read()
UI = "build/r36s-store-ui"  # compilato sulla console con scripts/build_ui_r36s.sh (se manca: solo menu a testo)
if os.path.exists(UI):
    files["r36s-store-ui"] = open(UI, "rb").read()

tb = io.BytesIO()
with tarfile.open(fileobj=tb, mode="w:gz") as t:
    for n, d in files.items():
        ti = tarfile.TarInfo(n); ti.size = len(d); ti.mode = 0o755 if n == "r36s-store-ui" else 0o644
        t.addfile(ti, io.BytesIO(d))
shutil.rmtree("dist", ignore_errors=True); os.makedirs("dist")
os.makedirs("dist/release", exist_ok=True)
for d in sorted(glob.glob("src/*/")):  # zip per le release dei pacchetti: dist/release/<id>-<versione>.zip
    i_, m_, z_ = build_zip(d)
    open(f"dist/release/{i_}-{m_['version']}.zip", "wb").write(z_)
out = "dist/R36S Store.sh"
open(out, "wb").write(open("demo/launcher.sh", "rb").read() + tb.getvalue())
os.chmod(out, 0o755)
print("creato:", out, os.path.getsize(out), "byte;", "app incluse:", ", ".join(a["id"] for a in apps),
      "(con demo)" if WITH_DEMO else "")
# store.json: lo legge "Aggiorna lo store". Va pubblicato accanto a index.json (vedi docs/DEVELOPMENT.md).
# L'URL e' quello dove pubblichi il file (es. asset di una Release del repo dello store): R36S_STORE_URL.
url = os.environ.get("R36S_STORE_URL", "https://USERNAME.github.io/r36s-store/R36S%20Store.sh")
json.dump({"version": STORE_VERSION, "url": url, "sha256": hashlib.sha256(open(out, "rb").read()).hexdigest()},
          open("dist/store.json", "w"), indent=1)
