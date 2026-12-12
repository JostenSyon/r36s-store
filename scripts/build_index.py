#!/usr/bin/env python3
"""Genera site/index.json (e una pagina minima) da apps/*/manifest.json."""
import glob, json, os, html

import shutil
apps = []
os.makedirs("site/icons", exist_ok=True)
for p in sorted(glob.glob("apps/*/manifest.json")):
    m = json.load(open(p))
    ic = os.path.join(os.path.dirname(p), "icon.png")  # icona del catalogo: apps/<id>/icon.png
    if os.path.exists(ic):
        shutil.copy(ic, f"site/icons/{m['id']}.png")
        m["icon_url"] = f"icons/{m['id']}.png"  # relativo all'index.json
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
print(f"{len(apps)} app nell'indice")
