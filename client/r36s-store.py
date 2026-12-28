#!/usr/bin/env python3
"""R36S Store: client da console (python3 + dialog, solo libreria standard).

Uso: python3 r36s-store.py            (menu con dialog)
     python3 r36s-store.py list|install ID|remove ID   (da riga di comando)
Variabili: R36S_INDEX (URL indice), R36S_ROOT (prefisso percorsi, per i test).
"""
import hashlib, shutil, io, json, os, subprocess, sys, time, urllib.parse, urllib.request, zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
LOCAL = os.path.join(HERE, "catalog.json")
ONLINE = os.environ.get("R36S_ONLINE") or "https://jostensyon.github.io/r36s-store"  # base pubblica (GitHub Pages)
# Catalogo: R36S_INDEX (prove) altrimenti online; se l'online non risponde, l'ultima copia scaricata; poi catalog.json
# incluso nel file. SOURCE dice quale e' stato usato davvero ("online", "cache" o "built-in").
INDEX = os.environ.get("R36S_INDEX") or (ONLINE + "/index.json")
SOURCE = INDEX
SOURCE_KIND = "online"
ROOT = os.environ.get("R36S_ROOT", "")
CFG = os.path.join(ROOT or os.path.expanduser("~"), ".r36s-store.cfg")  # lang=en|it, theme=0|1 (scritto dalla UI)


def cfg_get(key, default=""):
    try:
        for line in open(CFG):
            k, _, v = line.strip().partition("=")
            if k == key:
                return v
    except OSError:
        pass
    return default


LANG = os.environ.get("R36S_LANG") or cfg_get("lang", "en")


def tr(it, en):
    """Messaggi in italiano o inglese (default: inglese)."""
    return it if LANG == "it" else en


try:
    STORE_VERSION = open(os.path.join(HERE, "store-version.txt")).read().strip() or "0"
except OSError:
    STORE_VERSION = "0"
# ambiente: lo dice il launcher (R36S_ENV); senza, si guarda se c'e' la cartella ZyperOS sulla SD
ENV = os.environ.get("R36S_ENV") or ("zyperos" if os.path.isdir(ROOT + "/mnt/SDCARD/ZyperOS") else "darkos")
ZY = ENV == "zyperos"
STORE_NAME = "R36S Store"   # nome mostrato; i nomi dei file (R36S Store.sh) non cambiano mai
PORTS_DIR = "/mnt/SDCARD/Roms/Ports" if ZY else "/roms/ports"  # su ZyperOS gli "strumenti" vanno nei Ports (non c'e' una cartella Tools)
TOOLS_DIR = PORTS_DIR if ZY else "/opt/system/Tools"
TARGETS = {"tools": TOOLS_DIR, "ports": PORTS_DIR, "root": ""}
WHERE = {"tools": "Ports" if ZY else "Tools", "ports": "Ports", "root": "Ports" if ZY else "Ports / Tools"}
# type "root": lo zip contiene percorsi completi (es. roms/ports/App/...). Si accettano solo questi prefissi.
ROOT_ALLOWED = ("home/ark/", "roms/ports/", "roms/tools/")
PROTECTED = {os.path.normpath(ROOT + "/" + d) for d in ("home", "home/ark", "roms", "roms/ports", "roms/tools")}
STOP = PROTECTED | {os.path.normpath(ROOT + p) for p in (TOOLS_DIR, PORTS_DIR, "/roms/ports", "/roms/tools", "/opt/system", "/opt", "/mnt/SDCARD/Roms")}
PROTECTED |= {os.path.normpath(ROOT + p) for p in (PORTS_DIR, "/mnt/SDCARD/Roms")}
ROOT_PARENTS = {"home", "home/ark", "roms", "roms/ports", "roms/tools"}
STATE = os.path.join(ROOT or os.path.expanduser("~"), ".r36s-store.json")


PROGRESS = bool(os.environ.get("R36S_PROGRESS"))  # la grafica lo attiva: righe "P <percento> <testo>" su stdout


def progress(pct, text):
    if PROGRESS:
        print(f"P {int(pct)} {text}", flush=True)


def get(url, base=None, show=False, timeout=60):
    """Scarica un URL http(s) oppure legge un file locale (percorso relativo al catalogo)."""
    if url.startswith(("http://", "https://")):
        req = urllib.request.Request(url, headers={"User-Agent": "r36s-store"})
        with urllib.request.urlopen(req, timeout=timeout) as r:
            total = int(r.headers.get("Content-Length") or 0)
            buf, got = bytearray(), 0
            while True:
                chunk = r.read(65536)
                if not chunk:
                    break
                buf += chunk
                got += len(chunk)
                if show and total:
                    progress(got * 85 / total, tr("Scarico %.1f / %.1f MB", "Downloading %.1f / %.1f MB") % (got / 1e6, total / 1e6))
            return bytes(buf)
    path = url if os.path.isabs(url) else os.path.join(base or HERE, url)
    return open(path, "rb").read()


def load_state():
    try:
        return json.load(open(STATE))
    except Exception:
        return {}


def save_state(s):
    os.makedirs(os.path.dirname(STATE), exist_ok=True)
    json.dump(s, open(STATE, "w"), indent=1)


_CAT = None


def cache_dir():
    d = os.path.join(ROOT or os.path.expanduser("~"), ".r36s-store-cache")
    os.makedirs(d, exist_ok=True)
    return d


def catalog():
    """Online (con copia in cache) -> ultima copia -> catalogo incluso. Imposta SOURCE/SOURCE_KIND."""
    global _CAT, SOURCE, SOURCE_KIND
    if _CAT is not None:
        return _CAT
    cached = os.path.join(cache_dir(), "index.json")
    tries = [(INDEX, "online")]
    if not os.environ.get("R36S_INDEX"):
        tries += [(cached, "cache"), (LOCAL, "built-in")]
        try:   # una copia scaricata da meno di 5 minuti basta: la UI chiede la lista a ogni cambio di lingua o di app
            # R36S_QUICK (la grafica): la copia in cache va bene a qualsiasi eta', la lista parte subito e il comando 'refresh' la aggiorna dopo
            if os.path.getsize(cached) > 0 and not os.environ.get("R36S_FRESH") and (os.environ.get("R36S_QUICK") or time.time() - os.path.getmtime(cached) < 300):
                tries.insert(0, (cached, "online"))
        except OSError:
            pass
    err = None
    for src, kind in tries:
        try:
            raw = get(src, timeout=2.5 if src.startswith("http") else 6)   # corto: urllib prova uno ad uno gli indirizzi di GitHub e uno che non risponde costerebbe tutto il timeout
            data = json.loads(raw)
            if kind == "online" and src.startswith("http"):
                open(cached, "wb").write(raw)  # per quando la rete manca
            SOURCE, SOURCE_KIND = (INDEX if kind in ("online", "cache") else src), kind  # percorsi relativi: sempre rispetto all'online
            _CAT = {a["id"]: a for a in data["apps"]}
            try:   # la UI legge da qui la provenienza (schermata Informazioni) senza rifare la richiesta di rete
                open(os.path.join(cache_dir(), "source.txt"), "w").write(kind + "\n")
            except OSError:
                pass
            return _CAT
        except Exception as e:
            err = e
    raise RuntimeError(tr("catalogo non disponibile", "catalog unavailable") + f" ({err})")


def desc(a):
    """Descrizione nella lingua scelta: description_<lang> se c'e', altrimenti description (inglese)."""
    return a.get("description_" + LANG) or a["description"]


def resolve(u):
    """URL/percorso assoluto di u, relativo al catalogo usato (SOURCE)."""
    if u.startswith(("http://", "https://")) or os.path.isabs(u):
        return u
    if SOURCE.startswith(("http://", "https://")):
        return urllib.parse.urljoin(SOURCE, u)
    return os.path.join(os.path.dirname(os.path.abspath(SOURCE)), u)


# ---- Controllo di compatibilita': prima di installare, guarda dentro il pacchetto cosa serve e lo confronta con questo sistema ----
LIBDIRS = [d for d in os.environ.get("R36S_LIBDIRS", "").split(":") if d] or [
    "/lib", "/usr/lib", "/lib64", "/usr/lib64", "/usr/local/lib", "/lib/aarch64-linux-gnu", "/usr/lib/aarch64-linux-gnu"]
SKIP_EXT = (".png", ".jpg", ".jpeg", ".gif", ".json", ".txt", ".md", ".ogg", ".mp3", ".wav", ".ttf", ".otf", ".gptk", ".zip", ".squashfs", ".dat", ".bin")
SCRIPT_EXT = (".sh", ".py", ".lua", ".cfg", ".ini")
# cose che esistono solo su dArkOS: uno script che le usa su ZyperOS si blocca o non trova i file
DARK_ONLY = ("/opt/inttools", "/home/ark", "libmali.so")
EM_NAMES = {3: "x86", 8: "MIPS", 20: "PowerPC", 40: "ARM 32 bit", 62: "x86-64", 183: "ARM 64 bit", 243: "RISC-V"}
# CPU di questo sistema (uname) -> tipo di ELF che gira, piu' quello a 32 bit se ha il suo caricatore
SYS_MACHINE = {"aarch64": 183, "arm64": 183, "armv7l": 40, "armv8l": 40, "x86_64": 62, "amd64": 62, "i686": 3, "i386": 3, "riscv64": 243}.get(os.uname().machine)
COMPAT32 = {183: (40, "/lib/ld-linux-armhf.so.3"), 62: (3, "/lib/ld-linux.so.2")}


class CompatWarning(Exception):
    pass


def elf_info(data):
    """(macchina, [librerie richieste]) di un ELF; None se non lo e'. Le librerie solo per i 64 bit little-endian."""
    import struct
    if len(data) < 64 or data[:4] != b"\x7fELF" or data[5] != 1:
        return None
    machine = struct.unpack_from("<H", data, 18)[0]
    if data[4] != 2:
        return machine, None
    phoff, = struct.unpack_from("<Q", data, 32)
    phentsize, phnum = struct.unpack_from("<HH", data, 54)
    loads, dyn = [], None
    for k in range(phnum):
        o = phoff + k * phentsize
        if o + 56 > len(data):
            break
        ptype, _fl, off, vaddr, _pa, filesz = struct.unpack_from("<IIQQQQ", data, o)
        if ptype == 1:
            loads.append((vaddr, off, filesz))
        elif ptype == 2:
            dyn = (off, filesz)

    def to_off(v):
        for va, off, sz in loads:
            if va <= v < va + sz:
                return off + v - va
        return None
    if not dyn:
        return machine, []
    needed, strtab = [], None
    for o in range(dyn[0], min(dyn[0] + dyn[1], len(data) - 15), 16):
        tag, val = struct.unpack_from("<qQ", data, o)
        if tag == 0:
            break
        if tag == 1:
            needed.append(val)
        elif tag == 5:
            strtab = to_off(val)
    if strtab is None:
        return machine, []
    names = []
    for v in needed:
        a = strtab + v
        b = data.find(b"\0", a)
        if a < len(data) and b > a:
            names.append(data[a:b].decode("latin1"))
    return machine, names


def lib_here(name):
    return any(os.path.exists(os.path.join(ROOT + d, name)) for d in LIBDIRS)


def compat_issues(z):
    """Lista di problemi probabili di questo pacchetto su questo sistema (vuota = nessun problema visto)."""
    members = [i for i in z.infolist() if not i.is_dir()]
    bundled = {os.path.basename(i.filename) for i in members}
    missing, other = [], []
    for i in members:
        low = i.filename.lower()
        if i.file_size < 64 or low.endswith(SKIP_EXT):
            continue
        with z.open(i) as f:
            head = f.read(4)
        if head == b"\x7fELF":
            info = elf_info(z.read(i))
            if not info:
                continue
            machine, libs = info
            if SYS_MACHINE and machine != SYS_MACHINE:
                alt = COMPAT32.get(SYS_MACHINE)   # un 32 bit gira solo se il sistema ha il suo caricatore
                if not (alt and machine == alt[0] and os.path.exists(ROOT + alt[1])):
                    other.append(tr("programma per un'altra CPU (%s)", "program for another CPU (%s)") % EM_NAMES.get(machine, machine))
            for n in libs or []:
                if n not in bundled and not lib_here(n) and n not in missing:
                    missing.append(n)
        elif ZY and low.endswith(SCRIPT_EXT) and i.file_size < 400000:
            text = z.read(i).decode("latin1")
            if "zyperos" in text.lower():   # lo script sa gia' di ZyperOS: ha un suo ramo, non e' un problema
                continue
            for needle in DARK_ONLY:
                if needle in text:
                    other.append(tr("usa %s (solo dArkOS) in %s", "uses %s (dArkOS only) in %s") % (needle, os.path.basename(i.filename)))
    out = []
    if missing:
        out.append((tr("manca ", "missing ") if len(missing) == 1 else tr("mancano ", "missing ")) + ", ".join(missing[:2]) + (f" +{len(missing) - 2}" if len(missing) > 2 else ""))
    seen = set()
    for m in other:
        if m not in seen:
            seen.add(m)
            out.append(m)
    return out


def install(app, force=False):
    cached = os.path.join(cache_dir(), f"pkg-{app['sha256']}.zip")   # un'installazione rifatta dopo l'avviso non riscarica
    data = open(cached, "rb").read() if os.path.exists(cached) and hashlib.sha256(open(cached, "rb").read()).hexdigest() == app["sha256"] else None
    if data is None:
        progress(0, tr("Scarico...", "Downloading..."))
        data = get(resolve(app["url"]), show=True)
    progress(86, tr("Controllo il file", "Checking the file"))
    if hashlib.sha256(data).hexdigest() != app["sha256"]:
        raise RuntimeError(tr("hash non corrisponde: installazione annullata", "hash mismatch: installation cancelled"))
    base = (ROOT + TARGETS[app["type"]]) or ROOT or "/"
    os.makedirs(base, exist_ok=True)
    real = os.path.realpath(base)
    z = zipfile.ZipFile(io.BytesIO(data))
    files = []
    for i in z.infolist():
        name = i.filename
        dest = os.path.realpath(os.path.join(base, name))
        if os.path.commonpath([real, dest]) != real or name.startswith("/") or ".." in name.split("/"):
            raise RuntimeError(tr(f"percorso non sicuro: {name}", f"unsafe path: {name}"))
        if app["type"] == "root" and name.rstrip("/") not in ROOT_PARENTS and not name.startswith(ROOT_ALLOWED):
            raise RuntimeError(tr(f"percorso non consentito: {name}", f"path not allowed: {name}"))
        files.append(dest)
    if not force and ENV not in (app.get("tested") or []) and not (ZY and zy_wrapper(app)):   # col nostro launcher per ZyperOS non c'e' niente da avvisare
      # se l'abbiamo provata su questo sistema non c'e' niente da avvisare
        issues = compat_issues(z)
        if issues:
            try:
                open(cached, "wb").write(data)
            except OSError:
                pass
            raise CompatWarning(issues[0] + (f" (+{len(issues) - 1})" if len(issues) > 1 else ""))
    progress(90, tr("Copio i file", "Copying files"))
    z.extractall(base)
    for i, f in zip(z.infolist(), files):
        mode = (i.external_attr >> 16) & 0o777
        if f.endswith(".sh") or (mode & 0o111 and not i.is_dir()):
            os.chmod(f, 0o755)
    if ZY and zy_wrapper(app):
        files += wrap_launcher(app, base)
    progress(97, tr("Aggiorno la lista", "Updating the list"))
    s = load_state()
    old = s.get(app["id"])
    if old:  # aggiornamento: toglie la voce di lista e i file della versione precedente che non esistono piu'
        unregister(old.get("gamelist") or {})
        keep = set(files)
        for f in sorted(old.get("files", []), reverse=True):
            if f in keep:
                continue
            try:
                if os.path.isdir(f):
                    os.rmdir(f)  # solo se vuota
                elif os.path.lexists(f):
                    os.remove(f)
            except OSError:
                pass
    files += zy_port_json(app, base, files)
    info = register(app, base, z)
    s[app["id"]] = {"version": app["version"], "files": files, "gamelist": info}
    save_state(s)
    try:
        os.remove(cached)
    except OSError:
        pass


# launcher per ZyperOS che lo store porta con se (wrapper-<nome>.sh accanto al client). Vale anche se il catalogo online
# non ha ancora le chiavi zyperos_wrapper nel manifest: cosi' l'app e' sempre pronta per ZyperOS, qualunque catalogo si legga.
ZY_WRAPPERS = {"davmp3": ("davmp3", "davmp3/DavMP3.orig.sh")}


def zy_wrapper(app):
    """(nome del wrapper, dove va lo script originale) per questa app su ZyperOS, o None."""
    if app.get("zyperos_wrapper"):
        return app["zyperos_wrapper"], app.get("zyperos_wrapper_orig") or app["launcher"] + ".orig"
    return ZY_WRAPPERS.get(app["id"])


def wrap_launcher(app, base):
    """App fatte per dArkOS che su ZyperOS hanno bisogno di un launcher diverso (manifest: zyperos_wrapper, zyperos_wrapper_orig).
    Lo script originale non si modifica: va in zyperos_wrapper_orig (percorso relativo alla cartella dei Ports) e al suo posto
    si mette il nostro, che a ogni avvio lo legge e lo adatta. Si rifa a ogni installazione e aggiornamento.
    Torna i file creati (finiscono nel registro e li toglie la disinstallazione)."""
    name, orig_rel = zy_wrapper(app)
    src = os.path.join(HERE, f"wrapper-{name}.sh")
    launcher = os.path.join(base, app["launcher"])
    orig = os.path.join(base, orig_rel)
    if not os.path.isfile(src) or not os.path.isfile(launcher):
        raise RuntimeError(tr("launcher per ZyperOS non disponibile: installazione annullata", "ZyperOS launcher not available: installation cancelled"))
    os.makedirs(os.path.dirname(orig), exist_ok=True)
    os.replace(launcher, orig)
    shutil.copyfile(src, launcher)
    os.chmod(launcher, 0o755)
    os.chmod(orig, 0o755)
    return [orig]


def zy_port_json(app, base, files):
    """ZyperOS toglie una porta (X > Elimina gioco) leggendo il port.json di PortMaster nella sua cartella: "items" dice
    lo script e le cartelle da cancellare. Se il pacchetto non ne ha uno lo scriviamo noi, cosi' la porta si elimina
    anche direttamente da ZyperOS. Torna i file creati (finiscono nel registro e li toglie la disinstallazione)."""
    launcher = app.get("launcher")
    if not ZY or app["type"] not in ("tools", "ports") or not launcher or "/" in launcher:
        return []
    top = sorted({os.path.relpath(f, base).split(os.sep)[0] for f in files if os.path.relpath(f, base) != launcher})
    top = [d for d in top if d.lower() not in ("images", "themes", "autoinstall", "portmaster", "libs") and os.path.isdir(os.path.join(base, d))]  # cartelle che sono di tutti non si cancellano
    if not top:
        return []  # script da solo: ZyperOS non ha una cartella dove leggere l'elenco
    for d in top:
        if os.path.isfile(os.path.join(base, d, "port.json")):
            return []  # l'autore l'ha gia' messo
    path = os.path.join(base, top[0], "port.json")
    doc = {"version": 2, "name": os.path.splitext(launcher)[0] + ".zip", "items": [launcher] + [d + "/" for d in top],
           "items_opt": [], "attr": {"title": app["name"], "porter": [STORE_NAME], "desc": desc(app), "inst": "",
                                     "genres": ["homebrew"], "image": {}, "rtr": False, "exp": False, "runtime": None,
                                     "reqs": []}}
    with open(path, "w") as f:
        json.dump(doc, f, indent=2)
    return [path]


def remove(app_id):
    s = load_state()
    unregister(s.get(app_id, {}).get("gamelist") or {})
    for f in sorted(s.get(app_id, {}).get("files", []), reverse=True):
        if os.path.normpath(f) in PROTECTED:
            continue
        try:
            os.remove(f) if os.path.isfile(f) else os.rmdir(f)
        except OSError:
            continue
        # toglie le cartelle rimaste vuote, fermandosi alle cartelle di sistema
        d = os.path.dirname(f)
        while d and os.path.normpath(d) not in STOP:
            try:
                os.rmdir(d)
            except OSError:
                break
            d = os.path.dirname(d)
    s.pop(app_id, None)
    save_state(s)


def _gamelist(base):
    import xml.etree.ElementTree as ET
    gl = os.path.join(base, "gamelist.xml")
    if os.path.exists(gl):
        bak = gl + ".r36s-bak"
        if not os.path.exists(bak):
            open(bak, "wb").write(open(gl, "rb").read())
        return ET, gl, ET.parse(gl)
    return ET, gl, ET.ElementTree(ET.Element("gameList"))


def register(app, base, z):
    """Standard pacchetto v1: copia l'icona in images/ e aggiunge la voce a gamelist.xml.
    Per type "root" il launcher e' un percorso completo (es. roms/ports/App/App.sh): la gamelist
    e' quella della cartella roms/ports o roms/tools che lo contiene."""
    launcher, icon = app.get("launcher"), app.get("icon")
    if app["type"] not in ("tools", "ports", "root") or not launcher:
        return {}
    if app["type"] == "root":
        parts = launcher.split("/")
        if len(parts) < 3 or parts[0] != "roms" or parts[1] not in ("ports", "tools"):
            return {}
        base, rel = os.path.join(base, "roms", parts[1]), "/".join(parts[2:])
    else:
        rel = launcher
    info = {"gamelist": None, "image": None}
    stem = os.path.splitext(os.path.basename(rel))[0]
    ET, gl, tree = _gamelist(base)
    root = tree.getroot()
    for g in root.findall("game"):  # toglie voci vecchie dello stesso percorso o dello stesso nome
        if g.findtext("path") == "./" + rel or g.findtext("name") == app["name"]:
            root.remove(g)
    g = ET.SubElement(root, "game")
    ET.SubElement(g, "path").text = "./" + rel
    ET.SubElement(g, "name").text = app["name"]
    ET.SubElement(g, "desc").text = desc(app)
    ET.SubElement(g, "genre").text = "Homebrew"
    img = os.path.join(base, "images", stem + "-image.png")
    if icon and icon in z.namelist():
        os.makedirs(os.path.dirname(img), exist_ok=True)
        open(img, "wb").write(z.read(icon))
        info["image"] = img  # creata da noi: si cancella alla rimozione
        ET.SubElement(g, "image").text = f"./images/{stem}-image.png"
    elif os.path.exists(img):  # immagine gia' presente (non nostra): si usa ma non si cancella
        ET.SubElement(g, "image").text = f"./images/{stem}-image.png"
    elif icon_path(app):  # lo zip non ha l'icona: si usa quella del catalogo
        os.makedirs(os.path.dirname(img), exist_ok=True)
        open(img, "wb").write(open(icon_path(app), "rb").read())
        info["image"] = img
        ET.SubElement(g, "image").text = f"./images/{stem}-image.png"
    if hasattr(ET, "indent"):
        ET.indent(tree)
    tree.write(gl, encoding="utf-8", xml_declaration=False)
    info["gamelist"], info["launcher"] = gl, rel
    return info


def relang():
    """Dopo un cambio di lingua riscrive la descrizione delle app installate nelle liste di EmulationStation."""
    cat, st, n = catalog(), load_state(), 0
    for id_, rec in st.items():
        info, app = rec.get("gamelist") or {}, cat.get(id_)
        if not app or not info.get("gamelist") or not info.get("launcher") or not os.path.exists(info["gamelist"]):
            continue
        import xml.etree.ElementTree as ET
        tree = ET.parse(info["gamelist"])
        for g in tree.getroot().findall("game"):
            if g.findtext("path") == "./" + info["launcher"]:
                d = g.find("desc")
                if d is None:
                    d = ET.SubElement(g, "desc")
                if d.text != desc(app):
                    d.text = desc(app)
                    n += 1
        if hasattr(ET, "indent"):
            ET.indent(tree)
        tree.write(info["gamelist"], encoding="utf-8", xml_declaration=False)
    print(f"OK:RELANG {n}")


def unregister(info):
    if info.get("gamelist") and os.path.exists(info["gamelist"]):
        import xml.etree.ElementTree as ET
        tree = ET.parse(info["gamelist"])
        for g in tree.getroot().findall("game"):
            if g.findtext("path") == "./" + info["launcher"]:
                tree.getroot().remove(g)
        if hasattr(ET, "indent"):
            ET.indent(tree)
        tree.write(info["gamelist"], encoding="utf-8", xml_declaration=False)
    if info.get("image") and os.path.exists(info["image"]):
        os.remove(info["image"])


def where(app):
    """Testo che spiega dove trovare l'app installata."""
    dove = TARGETS[app["type"]] or "/roms/ports, /roms/tools, /home/ark"
    return tr(f"Dove: {dove}\nAprila da: menu {WHERE[app['type']]}" + ("" if ZY else " di EmulationStation"), f"Location: {dove}\nOpen it from the {WHERE[app['type']]} menu" + ("" if ZY else " in EmulationStation"))


def dialog(*args):
    p = subprocess.run(["dialog", *args], stderr=subprocess.PIPE, text=True)
    return p.returncode, p.stderr.strip()


def installed_version(app, st):
    """Versione installata. Se il manifest ha version_file, vale quello che l'app tiene aggiornato
    da sola (anche col suo auto-updater); altrimenti il registro dello store. None = non installata."""
    vf = app.get("version_file")
    if vf:
        base = (ROOT + TARGETS[app["type"]]) or ROOT or "/"
        try:
            v = open(os.path.join(base, vf)).readline().strip()
            if v:
                return v
        except OSError:
            pass
    if app["id"] not in st:
        return None
    if ZY and app.get("launcher") and "/" not in app["launcher"] and app["type"] in ("tools", "ports"):
        # su ZyperOS l'app si puo' eliminare anche da fuori (X > Elimina gioco): se lo script non c'e' piu' non e' installata
        if not os.path.lexists(os.path.join((ROOT + TARGETS[app["type"]]) or ROOT or "/", app["launcher"])):
            return None
    return st[app["id"]]["version"]


def vkey(v):
    import re
    return tuple(int(x) for x in re.findall(r"\d+", v or "0"))


def label(app, st):
    v = installed_version(app, st)
    if v is None:
        return f"[ ] {app['name']} {app['version']}"
    upd = f" (aggiorna da {v})" if vkey(v) < vkey(app["version"]) else ""
    return f"[x] {app['name']} {app['version']}{upd}"


def menu():
    """Ritorna True se qualcosa e' stato installato/rimosso (serve rinfrescare EmulationStation)."""
    cat, st = catalog(), load_state()
    changed = False
    while True:
        items = [x for a in cat.values() for x in (a["id"], label(a, st))]
        rc, choice = dialog("--backtitle", STORE_NAME + tr("  -  A: scegli   B: esci", "  -  A: select   B: exit"), "--title", tr("App disponibili", "Available apps"), "--ok-label", tr("Apri", "Open"), "--cancel-label", tr("Esci", "Exit"), "--menu", tr("[x] = installata", "[x] = installed"), "20", "62", "12", *items)
        if rc != 0:
            if changed:
                dialog("--infobox", tr("Aggiorno la lista di EmulationStation...\n\nRiparte tra un attimo.", "Refreshing EmulationStation...\n\nIt restarts in a moment."), "7", "50")
            return changed
        a = cat[choice]
        v = installed_version(a, st)
        can_remove = choice in st
        newer = v is not None and vkey(v) < vkey(a["version"])
        args = ["--backtitle", STORE_NAME, "--title", a["name"], "--no-label", tr("Indietro", "Back")]
        if v is None:
            args += ["--yes-label", tr("Installa", "Install")]
        else:
            args += ["--yes-label", tr("Aggiorna", "Update") if newer else tr("Reinstalla", "Reinstall")]
            if can_remove:
                args += ["--extra-button", "--extra-label", tr("Rimuovi", "Remove")]
        info = f"{a['name']} - {a['author']}\n\n{desc(a)}\n\n{where(a)}\n\n"
        info += tr("Non installata.", "Not installed.") if v is None else tr(f"Installata: {v}   Disponibile: {a['version']}", f"Installed: {v}   Available: {a['version']}")
        rc, _ = dialog(*args, "--yesno", info, "18", "60")
        if rc not in (0, 3):
            continue
        try:
            if rc == 3:
                remove(choice)
                changed = True
                dialog("--msgbox", tr("Rimosso.", "Removed."), "6", "30")
            else:
                dialog("--infobox", tr("Scarico e installo...\n\nAttendi, puo' richiedere qualche secondo.", "Downloading and installing...\n\nPlease wait, it may take a few seconds."), "7", "50")
                install(a)
                changed = True
                dialog("--msgbox", tr(f"Installato!\n\n{where(a)}\n\nQuando esci dallo store, EmulationStation si aggiorna da solo e la trovi subito.", f"Installed!\n\n{where(a)}\n\nWhen you leave the store, EmulationStation refreshes by itself and the app is there."), "11", "60")
        except Exception as e:
            dialog("--msgbox", f"{tr('Errore', 'Error')}: {e}", "8", "50")
        st = load_state()


def icon_path(app, download=True):
    """Percorso locale dell'icona del catalogo (icon_url): file locale oppure scaricata in cache (download=False: solo il percorso, il file puo' non esserci ancora)."""
    u = app.get("icon_url")
    if not u:
        return None
    try:
        full = resolve(u)
        if full.startswith(("http://", "https://")):
            dest = os.path.join(cache_dir(), f"{app['id']}-{app['version']}-{app.get('icon_sha', '')}.png")  # versione + impronta: icona nuova = nuovo file, anche con la stessa versione
            if download and not os.path.exists(dest):
                open(dest, "wb").write(get(full, timeout=3))
            return dest
        return full if os.path.exists(full) else None
    except Exception:
        return None


def list_json():
    """Elenco per l'interfaccia grafica: una riga JSON con tutte le app e il loro stato."""
    cat, st = catalog(), load_state()
    out = []
    for a in cat.values():
        v = installed_version(a, st)
        status = "new" if v is None else ("update" if vkey(v) < vkey(a["version"]) else "installed")
        out.append({"id": a["id"], "name": a["name"], "version": a["version"], "installed": v,
                    "status": status, "author": a["author"], "description": desc(a),
                    "type": a["type"], "license": a.get("license", ""), "where": where(a),
                    "removable": a["id"] in st, "icon": icon_path(a), "downloads": a.get("downloads")})
    print(json.dumps(out, ensure_ascii=False))


PORTS_FLAG = os.path.join(ROOT or os.path.expanduser("~"), ".r36s-store-ports")  # yes | no (assente = non ancora chiesto)


def ports_state():
    if ZY:  # su ZyperOS lo store e' gia' in Ports: niente domanda
        return "yes"
    try:
        return open(PORTS_FLAG).read().strip() or "ask"
    except OSError:
        return "ask"


def ports_entry(on):
    """Aggiunge o toglie la voce "R36S Store" in Ports: un piccolo launcher che avvia lo store vero (quello in Tools),
    l'icona in images/ e la voce in gamelist.xml. Lo store resta uno solo, quindi si aggiorna in un posto solo."""
    if ZY:  # su ZyperOS lo store sta gia' in Ports
        return
    base = ROOT + "/roms/ports"
    stub = os.path.join(base, "R36S Store.sh")
    img = os.path.join(base, "images", "R36S Store-image.png")
    ET, gl, tree = _gamelist(base)
    root = tree.getroot()
    for g in root.findall("game"):
        if g.findtext("path") == "./R36S Store.sh":
            root.remove(g)
    if on:
        target = os.environ.get("R36S_SELF", "")
        if not target or not os.path.isfile(target):
            raise RuntimeError(tr("percorso dello store sconosciuto", "store path unknown"))
        q = target.replace("'", "'\\''")
        os.makedirs(base, exist_ok=True)
        with open(stub, "w") as f:
            f.write("#!/bin/bash\n# Collegamento a R36S Store (creato dallo store). Il file vero e' in Tools.\n"
                    f"S='{q}'\n"
                    '[ -x "$S" ] || { printf "R36S Store not found: $S\\n" > /dev/tty1; sleep 4; exit 1; }\n'
                    'exec "$S" "$@"\n')
        os.chmod(stub, 0o755)
        g = ET.SubElement(root, "game")
        ET.SubElement(g, "path").text = "./R36S Store.sh"
        ET.SubElement(g, "name").text = STORE_NAME
        ET.SubElement(g, "desc").text = tr("Installa homebrew e strumenti su R36S con un click.", "Install homebrew and tools on R36S with one click.")
        ET.SubElement(g, "genre").text = "Homebrew"
        icon = os.path.join(HERE, "store-icon.png")
        if os.path.isfile(icon):
            os.makedirs(os.path.dirname(img), exist_ok=True)
            open(img, "wb").write(open(icon, "rb").read())
            ET.SubElement(g, "image").text = "./images/R36S Store-image.png"
    else:
        for f in (stub, img):
            if os.path.exists(f):
                os.remove(f)
    if hasattr(ET, "indent"):
        ET.indent(tree)
    tree.write(gl, encoding="utf-8", xml_declaration=False)
    os.makedirs(os.path.dirname(PORTS_FLAG), exist_ok=True)
    open(PORTS_FLAG, "w").write("yes\n" if on else "no\n")


def store_check():
    """Controllo veloce all'avvio: c'e' uno store piu' nuovo? (OK:NEW <versione> | OK:UPTODATE | OK:NONE se offline)"""
    try:
        url = os.environ.get("R36S_STORE_JSON") or ONLINE + "/store.json"
        info = json.loads(get(url, timeout=2.5))
        print("OK:NEW " + info["version"] if vkey(info["version"]) > vkey(STORE_VERSION) else "OK:UPTODATE " + STORE_VERSION)
    except Exception:
        print("OK:NONE")


def store_update():
    """Aggiorna lo store stesso: legge store.json (version, url, sha256), scarica il nuovo file unico,
    controlla l'hash e lo mette al posto di quello in uso ($R36S_SELF) con un rename (sicuro anche se
    lo script e' in esecuzione: bash tiene aperto il vecchio file)."""
    url = os.environ.get("R36S_STORE_JSON") or ONLINE + "/store.json"
    self_path = os.environ.get("R36S_SELF", "")
    info = json.loads(get(url))
    if vkey(info["version"]) <= vkey(STORE_VERSION):
        print("OK:UPTODATE " + STORE_VERSION)
        return
    if not self_path or not os.path.isfile(self_path):
        raise RuntimeError(tr("percorso dello store sconosciuto", "store path unknown"))
    progress(0, tr("Scarico il nuovo store...", "Downloading the new store..."))
    data = get(info["url"], os.path.dirname(url), show=True)
    if hashlib.sha256(data).hexdigest() != info["sha256"]:
        raise RuntimeError(tr("hash non corrisponde: aggiornamento annullato", "hash mismatch: update cancelled"))
    tmp = self_path + ".new"
    with open(tmp, "wb") as f:
        f.write(data)
    os.chmod(tmp, 0o755)
    os.replace(tmp, self_path)
    print("OK:UPDATED " + info["version"])


def launch_path(a):
    """Percorso completo del launcher se l'app e' installata e il file esiste, altrimenti vuoto."""
    l = a.get("launcher")
    if not l:
        return ""
    f = os.path.join(ROOT + (TARGETS[a["type"]] or "/"), l)
    return f if os.path.isfile(f) else ""


def list_tsv():
    """Come list-json ma una riga per app, campi separati da TAB (per la UI in C, senza parser JSON)."""
    cat, st = catalog(), load_state()
    clean = lambda x: " ".join(str(x if x is not None else "").split())
    apps = list(cat.values())
    icons = {a["id"]: icon_path(a, False) for a in apps}   # le icone non si scaricano qui: la lista parte subito, le scarica il comando 'icons' dopo
    for a in apps:
        v = installed_version(a, st)
        status = "new" if v is None else ("update" if vkey(v) < vkey(a["version"]) else "installed")
        print("\t".join(clean(x) for x in (a["id"], a["name"], a["version"], v or "", status, a["author"],
                                           a["type"], "1" if a["id"] in st else "0", icons[a["id"]] or "",
                                           desc(a), a.get("license", ""), where(a),
                                           launch_path(a) if a["id"] in st else "",
                                           "" if a.get("downloads") is None else str(a["downloads"]),
                                           ",".join(a.get("tested", [])), ",".join(a.get("broken", [])),
                                           a["description"], a.get("description_it") or a["description"])))  # 0 e' un valore vero: non va svuotato


if __name__ == "__main__":
    a = sys.argv[1:]
    if not a:
        sys.exit(77 if menu() else 0)  # 77 = il lanciatore riavvia EmulationStation
    elif a[0] == "list":
        for x in catalog().values():
            print(x["id"], x["version"], "-", desc(x))
    elif a[0] == "compat" and len(a) > 1:   # prova: python3 r36s-store.py compat pacchetto.zip
        found = compat_issues(zipfile.ZipFile(a[1]))
        print("\n".join(found) if found else "ok")
    elif a[0] == "relang":
        try:
            relang()
        except Exception as e:
            print(f"{tr('ERRORE', 'ERROR')}: {e}", file=sys.stderr)
            sys.exit(1)
    elif a[0] == "source":
        catalog()
        print(SOURCE_KIND)
    elif a[0] == "list-tsv":
        list_tsv()
    elif a[0] == "refresh":   # scarica l'indice e lo mette in cache; scrive CHANGED se e' diverso da quello che la lista sta usando
        cached = os.path.join(cache_dir(), "index.json")
        try:
            old = open(cached, "rb").read()
        except OSError:
            old = b""
        # Al boot il Wi-Fi puo' essere ancora in connessione: un solo tentativo da 2,5 s lasciava la lista vecchia fino al riavvio dello store.
        # Prima si aspetta una rotta di rete (la grafica scrive "Mi collego al Wi-Fi..."), poi si scarica (scrive "Scarico il catalogo...") riprovando
        # per 60 s in tutto; la grafica aspetta al massimo 15 s e ricarica la lista quando arriva CHANGED.
        def has_route():
            try:
                return any(l.split()[1:2] == ["00000000"] for l in open("/proc/net/route").read().splitlines()[1:])
            except OSError:
                return True   # non si puo' sapere (non Linux): si prova a scaricare
        deadline = time.time() + 60
        if not has_route():
            print("WIFI", flush=True)
            while not has_route() and time.time() < deadline:
                time.sleep(1)
        print("DOWNLOAD", flush=True)
        raw = None
        while raw is None:
            try:
                raw = get(INDEX, timeout=2.5)
                json.loads(raw)
            except Exception:
                raw = None
                if time.time() + 2 >= deadline:
                    break
                time.sleep(2)
        if raw is None:
            print("FAILED", flush=True)
        elif raw != old:
            open(cached, "wb").write(raw)
            open(os.path.join(cache_dir(), "source.txt"), "w").write("online\n")
            print("CHANGED", flush=True)
        else:
            print("SAME", flush=True)
    elif a[0] == "icons":   # scarica le icone mancanti del catalogo, 3 alla volta (la grafica lo lancia dopo aver mostrato la lista)
        from concurrent.futures import ThreadPoolExecutor
        with ThreadPoolExecutor(max_workers=3) as ex:
            list(ex.map(icon_path, list(catalog().values())))
    elif a[0] == "list-json":
        list_json()
    elif a[0] == "store-check":
        store_check()
    elif a[0] == "ports":
        try:
            if len(a) > 1 and a[1] in ("on", "off"):
                ports_entry(a[1] == "on")
            elif len(a) > 1 and a[1] == "no":  # "non chiedermelo piu'"
                os.makedirs(os.path.dirname(PORTS_FLAG), exist_ok=True)
                open(PORTS_FLAG, "w").write("no\n")
            print("OK:" + ports_state())
        except Exception as e:
            print(f"{tr('ERRORE', 'ERROR')}: {e}", file=sys.stderr)
            sys.exit(1)
    elif a[0] == "store-update":
        try:
            store_update()
        except Exception as e:
            print(f"{tr('ERRORE', 'ERROR')}: {e}", file=sys.stderr)
            sys.exit(1)
    elif a[0] in ("install", "remove"):
        try:
            if a[0] == "install":
                cat = catalog()
                if a[1] not in cat:
                    raise RuntimeError(tr(f"app non trovata: {a[1]}", f"app not found: {a[1]}"))
                install(cat[a[1]], len(a) > 2 and a[2] == "force")
            else:
                remove(a[1])
            print("ok")
        except CompatWarning as e:   # la UI chiede conferma e rilancia con "force"
            print(f"COMPAT:{e}")
            sys.exit(5)
        except Exception as e:  # messaggio breve per l'interfaccia, senza traceback
            print(f"{tr('ERRORE', 'ERROR')}: {e}", file=sys.stderr)
            sys.exit(1)
