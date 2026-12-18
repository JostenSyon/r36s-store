#!/usr/bin/env python3
"""Aggiorna i manifest delle app con "auto_update" quando il loro repo ha una release piu' nuova.

Nel manifest:  "auto_update": {"repo": "AUTORE/REPO", "asset": "Nome-port-v*.zip"}
Per ogni app: legge le release del repo, prende la piu' recente (anche pre-release, mai bozze) che ha un file
corrispondente a "asset", scarica lo zip, calcola lo sha256 e legge la versione da version_file (deve coincidere
con il tag). Se e' piu' nuova di quella nel manifest, aggiorna versione, url e sha256. Poi si esegue validate.py.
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
        if ver(version) <= ver(m["version"]):
            print(f"# {m['id']}: gia' aggiornato ({m['version']})", file=sys.stderr)
            continue
        url = asset["browser_download_url"]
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
        m["version"], m["url"], m["sha256"] = version, url, hashlib.sha256(data).hexdigest()
        if not DRY:
            json.dump(m, open(path, "w"), indent=2, ensure_ascii=False)
            open(path, "a").write("\n")
        changed.append(f"{m['id']} {version}")
        print(f"{m['id']} {version}")
    return changed


if __name__ == "__main__":
    main()
