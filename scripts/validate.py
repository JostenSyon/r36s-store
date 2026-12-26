#!/usr/bin/env python3
"""Validate apps/*/manifest.json (or the files given as arguments).

Checks: fields, allowed paths, zip download, sha256, dangerous paths, suspicious script patterns.
Exits with code 1 if anything is wrong.
"""
import hashlib, json, os, re, sys, urllib.request, zipfile, io, glob

TYPES = {"tools", "ports", "root"}
ROOT_ALLOWED = ("home/ark/", "roms/ports/", "roms/tools/")
ROOT_PARENTS = {"home", "home/ark", "roms", "roms/ports", "roms/tools"}
MAX_ZIP = 50 * 1024 * 1024
SYSTEMS = {"darkos", "zyperos"}
REQUIRED = ["id", "name", "version", "description", "author", "type", "url", "sha256", "license", "source"]
ID_RE = re.compile(r"^[a-z0-9][a-z0-9-]{1,40}$")
SUSPICIOUS = [
    (r"rm\s+-rf\s+(/|~|\$HOME)(\s|$)", "rm -rf on root/home"),
    (r"(curl|wget)[^\n|]*\|\s*(ba)?sh", "download piped into a shell"),
    (r"\bmkfs\b", "mkfs"),
    (r"\bdd\b[^\n]*of=/dev/", "dd onto a device"),
    (r"base64\s+(-d|--decode)[^\n]*\|\s*(ba)?sh", "base64 piped into a shell"),
    (r"/etc/(passwd|shadow)", "access to passwd/shadow"),
    (r"\bnc\s+-[a-z]*e\b", "netcat -e"),
]
# Eccezioni per le app di chi cura lo store. Valgono solo tutte insieme: id, file dentro lo zip, tipo di avviso E zip preso
# da una release del suo repo (dove pubblica solo lui). Un'altra app, o lo stesso id con un url diverso, resta segnalata.
TRUSTED = {
    "zmigrate": {   # formatta la nuova scheda nello slot 2: mkfs e' il suo mestiere
        "url": r"https://github\.com/JostenSyon/ZMigrate/releases/download/v\d+(\.\d+)*/zmigrate-\d+(\.\d+)*\.zip",
        "allow": {("zmigrate/migrate_worker.py", "mkfs")},
    },
}


def trusted(m, name, why):
    t = TRUSTED.get(m["id"])
    return bool(t) and re.fullmatch(t["url"], m["url"]) is not None and (name, why) in t["allow"]


def fetch(url):
    local_ok = os.environ.get("R36S_ALLOW_LOCAL") == "1" and url.startswith("http://127.0.0.1")
    if not (url.startswith("https://") or local_ok):
        raise ValueError("url must be https")
    req = urllib.request.Request(url, headers={"User-Agent": "r36s-store-validator"})
    with urllib.request.urlopen(req, timeout=60) as r:
        data = r.read(MAX_ZIP + 1)
    if len(data) > MAX_ZIP:
        raise ValueError("zip oltre 50 MB")
    return data


def check(path):
    errs = []
    try:
        m = json.load(open(path))
    except Exception as e:
        return [f"invalid JSON: {e}"]
    for k in REQUIRED:
        if not isinstance(m.get(k), str) or not m[k].strip():
            errs.append(f"missing or empty field: {k}")
    for k, v in m.items():  # descrizioni tradotte (facoltative): description_it, ...
        if k.startswith("description_") and (not isinstance(v, str) or not v.strip() or len(v) > 300):
            errs.append(f"{k}: must be non-empty text, max 300 characters")
    for k in ("tested", "broken"):  # sistemi su cui l'abbiamo provata / sappiamo che non va (li scrive chi cura il catalogo)
        v = m.get(k, [])
        if not isinstance(v, list) or any(x not in SYSTEMS for x in v):
            errs.append(f"{k}: a list with only {sorted(SYSTEMS)}")
    if isinstance(m.get("description"), str) and len(m["description"]) > 300:
        errs.append("description: max 300 characters")
    if errs:
        return errs
    if not ID_RE.match(m["id"]):
        errs.append("id: only a-z 0-9 - (2-41 characters)")
    if os.path.basename(os.path.dirname(path)) != m["id"]:
        errs.append("the folder name must be the same as the id")
    if m["type"] not in TYPES:
        errs.append(f"type must be one of {sorted(TYPES)}")
    if not re.fullmatch(r"[0-9a-f]{64}", m["sha256"]):
        errs.append("invalid sha256")
    ic = os.path.join(os.path.dirname(path), "icon.png")
    if os.path.exists(ic):
        raw = open(ic, "rb").read()
        if raw[:8] != b"\x89PNG\r\n\x1a\n" or len(raw) > 128 * 1024:
            errs.append("apps/<id>/icon.png: must be a valid PNG, max 128 KB (256x256 recommended)")
    else:
        errs.append("missing apps/<id>/icon.png (catalog icon, PNG 256x256, max 128 KB)")
    if errs:
        return errs
    try:
        data = fetch(m["url"])
    except Exception as e:
        return [f"download failed: {e}"]
    if hashlib.sha256(data).hexdigest() != m["sha256"]:
        errs.append("sha256 does not match the downloaded zip")
        return errs
    try:
        z = zipfile.ZipFile(io.BytesIO(data))
    except Exception as e:
        return [f"invalid zip: {e}"]
    for i in z.infolist():
        n = i.filename
        if n.startswith("/") or ".." in n.split("/") or "\\" in n:
            errs.append(f"dangerous path in the zip: {n}")
        if m["type"] == "root" and n.rstrip("/") not in ROOT_PARENTS and not n.startswith(ROOT_ALLOWED):
            errs.append(f"path outside the folders allowed for type root: {n}")
        if (i.external_attr >> 16) & 0o170000 == 0o120000:
            errs.append(f"symlink in the zip: {n}")
        if i.is_dir() or i.file_size > 5_000_000:
            continue
        raw = z.read(i)
        if b"\0" in raw[:1024]:
            continue  # binary: declared but not scanned
        txt = raw.decode("utf-8", "ignore")
        # only a real "dialog --xxx" call needs gptokeyb: apps that read the pad themselves (SDL) are not affected
        if n.endswith(".sh") and re.search(r"(?m)^[^#\n]*\bdialog\s+--", txt) and "gptokeyb" not in txt:
            errs.append(f"{n}: calls dialog without gptokeyb (the buttons would not work, see PACKAGE_SPEC.md)")
        for pat, why in SUSPICIOUS:
            if re.search(pat, txt) and not trusted(m, n, why):
                errs.append(f"{n}: suspicious ({why})")
    names = z.namelist()
    vf = m.get("version_file")
    if vf:
        if vf not in names:
            errs.append(f"version_file not found in the zip: {vf}")
        else:
            first = z.read(vf).decode("utf-8", "ignore").splitlines()[:1]
            if not first or first[0].strip() != m["version"]:
                errs.append(f"version_file: the first line must be {m['version']} (same as the manifest)")
    if m["type"] == "root" and m.get("launcher") and m["launcher"] not in names:
        errs.append("launcher (root): path not found in the zip")
    if m["type"] in ("tools", "ports"):
        L = m.get("launcher")
        if L:
            if "/" in L or not L.endswith(".sh") or L not in names:
                errs.append("launcher: must be a .sh at the root of the zip")
        else:
            errs.append("missing launcher field (package standard v1)")
        ic = m.get("icon")
        if ic:
            if ic not in names or not ic.endswith(".png"):
                errs.append("icon: .png file not found in the zip")
            else:
                raw = z.read(ic)
                if raw[:8] != b"\x89PNG\r\n\x1a\n" or len(raw) > 512 * 1024:
                    errs.append("icon: not a valid PNG or larger than 512 KB")
    if not any(i.filename.endswith(".sh") for i in z.infolist()):
        errs.append("warning: no .sh file in the zip (intended?)")
    return errs


def main():
    paths = sys.argv[1:] or sorted(glob.glob("apps/*/manifest.json"))
    bad = 0
    for p in paths:
        errs = check(p)
        print(("FAIL " if errs else "OK   ") + p)
        for e in errs:
            print("   -", e)
        bad += bool(errs)
    sys.exit(1 if bad else 0)


main()
