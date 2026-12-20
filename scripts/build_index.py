#!/usr/bin/env python3
"""Genera site/index.json (e una pagina minima) da apps/*/manifest.json."""
import datetime, zoneinfo, fnmatch, glob, json, os, html, re, subprocess, time, urllib.error, urllib.request

import shutil


def downloads(m):
    """Somma dei download GitHub dei file dell'app (tutte le release del repo dell'autore). None se non si sa."""
    au = m.get("auto_update") or {}
    mt = re.match(r"https://github\.com/([^/]+/[^/]+)/releases/download/[^/]+/([^/]+)$", m.get("url", ""))
    repo = au.get("repo") or (mt.group(1) if mt else None)
    pattern = au.get("asset") or (mt.group(2) if mt else None)
    if pattern and not au.get("asset") and m.get("version") and m["version"] in pattern:
        pattern = pattern.replace(m["version"], "*")  # sysinfo-1.1.0.zip -> sysinfo-*.zip: conta anche 1.0.0, 1.0.1...
    if not repo or not pattern:
        return None
    out = subprocess.run(["gh", "api", f"repos/{repo}/releases?per_page=100"], capture_output=True, text=True)
    if out.returncode:
        print(f"# download di {m['id']}: non letti ({out.stderr.strip()[:80]})")
        return None
    try:
        return sum(a["download_count"] for r in json.loads(out.stdout) for a in r.get("assets", [])
                   if fnmatch.fnmatch(a["name"], pattern))
    except Exception:
        return None

def previous_index():
    """L'indice gia' pubblicato: da li' si prende il totale dei download, che non deve mai scendere."""
    repo = os.environ.get("GITHUB_REPOSITORY", "JostenSyon/r36s-store")
    url = os.environ.get("R36S_PREV_INDEX") or "https://%s.github.io/%s/index.json" % tuple(repo.split("/"))
    try:
        raw = urllib.request.urlopen(urllib.request.Request(url, headers={"User-Agent": "r36s-store-build"}), timeout=20).read()
        return {a["id"]: a for a in json.loads(raw)["apps"]}
    except Exception as e:
        print(f"# indice precedente non letto ({e}): i download ripartono dal valore di GitHub")
        return {}


def cumulative(gh, old):
    """GitHub azzera il contatore di un file ricaricato e lo toglie se l'autore cancella una release: il totale
    pubblicato invece solo cresce. Si somma quanto GitHub ha contato in piu' dall'ultima volta (se il valore di GitHub
    scende, la differenza e' zero e si riparte dal nuovo valore). "downloads_seen" e' l'ultimo valore letto da GitHub."""
    if not old or old.get("downloads") is None:
        return gh, gh
    total = old["downloads"]
    seen = old.get("downloads_seen", total)
    return total + max(0, gh - seen), gh


PREV = previous_index()
apps = []
os.makedirs("site/icons", exist_ok=True)
for p in sorted(glob.glob("apps/*/manifest.json")):
    m = json.load(open(p))
    ic = os.path.join(os.path.dirname(p), "icon.png")  # icona del catalogo: apps/<id>/icon.png
    if os.path.exists(ic):
        shutil.copy(ic, f"site/icons/{m['id']}.png")
        m["icon_url"] = f"icons/{m['id']}.png"  # relativo all'index.json
    n = downloads(m)
    if n is not None:
        m["downloads"], m["downloads_seen"] = cumulative(n, PREV.get(m["id"]))
    apps.append(m)
json.dump({"version": 1, "apps": apps}, open("site/index.json", "w"), indent=1, ensure_ascii=False)

rows = "".join(
    f"<tr><td>{html.escape(a['name'])}</td><td>{html.escape(a['version'])}</td>"
    f"<td>{html.escape(a['description'])}</td><td>{html.escape(a['author'])}</td></tr>"
    for a in apps
)
open("site/index.html", "w").write(
    "<!doctype html><meta charset=utf-8><meta name=viewport content='width=device-width'>"
    "<title>R36S Store</title><h1>R36S Store</h1>"
    f"<table border=1 cellpadding=6><tr><th>App<th>Version<th>Description<th>Author</tr>{rows}</table>"
    "<p><a href=index.json>index.json</a>"
)
# store.json (versione, URL e hash dell'ultimo store): lo legge "Aggiorna lo store". Si aggiorna a ogni release dello store.
if os.path.exists("store.json"):
    shutil.copy("store.json", "site/store.json")

# ---- storico dei download: site/stats.json (una riga al giorno, nessun commit nel repo) ----
# Il file sta solo sul sito: si legge quello gia' pubblicato, si aggiunge la riga di oggi e si ripubblica.
# Non tocca index.json (quello che legge lo store). Se il vecchio non si riesce a leggere (e non e' un 404), il build
# si ferma: meglio non pubblicare che perdere lo storico.
def previous_stats():
    repo = os.environ.get("GITHUB_REPOSITORY", "JostenSyon/r36s-store")
    url = os.environ.get("R36S_PREV_STATS") or "https://%s.github.io/%s/stats.json" % tuple(repo.split("/"))
    err = None
    for i in range(3):
        try:
            raw = urllib.request.urlopen(urllib.request.Request(url, headers={"User-Agent": "r36s-store-build"}), timeout=20).read()
            d = json.loads(raw)
            return d if isinstance(d, dict) and isinstance(d.get("days"), list) else {"version": 1, "days": []}
        except urllib.error.HTTPError as e:
            if e.code == 404:
                return {"version": 1, "days": []}   # prima volta: ancora nessuno storico
            err = e
        except Exception as e:
            err = e
        time.sleep(3 * (i + 1))
    raise SystemExit(f"stats.json precedente non letto ({err}): non pubblico per non perdere lo storico")


def write_stats(apps):
    stats = previous_stats()
    today = datetime.datetime.now(zoneinfo.ZoneInfo("Europe/Rome")).strftime("%Y-%m-%d")   # il giorno e' quello italiano: la riga del 20 = totali a fine del 20
    row = {"date": today, "downloads": {a["id"]: a["downloads"] for a in apps if a.get("downloads") is not None}}
    days = [d for d in stats["days"] if d.get("date") != today]   # piu' build nello stesso giorno: vale l'ultima
    days.append(row)
    days.sort(key=lambda d: d["date"])
    json.dump({"version": 1, "days": days}, open("site/stats.json", "w"), separators=(",", ":"))
    print(f"stats.json: {len(days)} giorni")


write_stats(apps)
print(f"{len(apps)} app nell'indice")
