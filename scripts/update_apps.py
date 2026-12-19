#!/usr/bin/env python3
"""Aggiorna i manifest delle app con "auto_update" quando il loro repo ha una release piu' nuova.

Nel manifest:  "auto_update": {"repo": "AUTORE/REPO", "asset": "Nome-port-v*.zip"}
Per ogni app: legge le release del repo, prende la piu' recente (anche pre-release, mai bozze) che ha un file
corrispondente a "asset", scarica lo zip, calcola lo sha256 e legge la versione da version_file (deve coincidere
con il tag). Se e' piu' nuova di quella nel manifest, aggiorna versione, url e sha256. Poi si esegue validate.py.
Se la versione e' la stessa ma l'autore ha ricaricato il file (GitHub dichiara per ogni file il suo sha256, "digest":
senza scaricare nulla si vede che e' diverso da quello nel manifest), aggiorna solo lo sha256.
Stampa le app aggiornate (una per riga: id versione). Con --dry non scrive nulla.
"""
import fnmatch, glob, hashlib, io, json, os, re, subprocess, sys, urllib.request, zipfile

DRY = "--dry" in sys.argv


def ver(v):
    return tuple(int(x) for x in re.findall(r"\d+", v)[:4]) or (0,)


def releases(repo):
    out = subprocess.run(["gh", "api", f"repos/{repo}/releases?per_page=10"], capture_output=True, text=True)
    if out.returncode:
        raise RuntimeError(out.stderr.strip() or "gh api fallito")
    return json.loads(out.stdout)


def main():
    changed = []
    for path in sorted(glob.glob("apps/*/manifest.json")):
        m = json.load(open(path))
        au = m.get("auto_update")
        if not au:
            continue
        repo, pattern = au["repo"], au["asset"]
        prefix = f"https://github.com/{repo}/releases/download/"
        found = None
        for rel in releases(repo):
            if rel.get("draft"):
                continue
            for a in rel.get("assets", []):
                if fnmatch.fnmatch(a["name"], pattern):
                    found = (rel["tag_name"], a)
                    break
            if found:
                break
        if not found:
            print(f"# {m['id']}: nessuna release con un file '{pattern}'", file=sys.stderr)
            continue
        tag, asset = found
        version = re.sub(r"^\D+", "", tag) or tag   # toglie il prefisso non numerico ("v1.2" -> "1.2", "beta-2026.12.16-80" -> "2026.12.16-80")
        url = asset["browser_download_url"]
        digest = (asset.get("digest") or "").removeprefix("sha256:").lower()
        reuploaded = (ver(version) == ver(m["version"]) and url == m["url"] and len(digest) == 64
                      and digest != m["sha256"].lower())   # stessa versione e stesso file, ma l'autore l'ha ricaricato
        if ver(version) <= ver(m["version"]) and not reuploaded:
            print(f"# {m['id']}: gia' aggiornato ({m['version']})", file=sys.stderr)
            continue
        if not url.startswith(prefix):
            print(f"# {m['id']}: url fuori da {prefix}, ignorato", file=sys.stderr)
            continue
        req = urllib.request.Request(url, headers={"User-Agent": "r36s-store-updater"})
        data = urllib.request.urlopen(req, timeout=120).read(50 * 1024 * 1024 + 1)
        vf = m.get("version_file")
        if vf:
            inner = zipfile.ZipFile(io.BytesIO(data)).read(vf).decode().splitlines()[0].strip()
            if ver(inner) != ver(version):
                print(f"# {m['id']}: version.txt dice {inner}, il tag {tag}: ignorato", file=sys.stderr)
                continue
        new_hash = hashlib.sha256(data).hexdigest()
        if reuploaded and new_hash != digest:
            print(f"# {m['id']}: il file scaricato non ha l'hash dichiarato da GitHub: ignorato", file=sys.stderr)
            continue
        m["version"], m["url"], m["sha256"] = version, url, new_hash
        if not DRY:
            json.dump(m, open(path, "w"), indent=2, ensure_ascii=False)
            open(path, "a").write("\n")
        label = f"{m['id']} {version}" + (" (file ricaricato)" if reuploaded else "")
        changed.append(label)
        print(label)
    return changed


if __name__ == "__main__":
    main()
