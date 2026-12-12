#!/usr/bin/env python3
"""Turn an "Submit an app" issue into apps/<id>/manifest.json + icon.png.

Usage: submit_app.py <event.json>   (the GitHub issue event). Prints one JSON line to stdout:
  {"ok": true, "id": "...", "version": "..."}  or  {"ok": false, "message": "what to fix"}
The issue text is untrusted: it is only parsed here, never put in a shell command.
Everything else (id, version, hash, launcher, icon, license, author) is read from the developer's GitHub release.
"""
import fnmatch, hashlib, io, json, os, re, subprocess, sys, urllib.request, zipfile

ID_RE = re.compile(r"^[a-z0-9][a-z0-9-]{1,40}$")
REPO_RE = re.compile(r"^[A-Za-z0-9._-]{1,100}/[A-Za-z0-9._-]{1,100}$")
MAX_ZIP = 50 * 1024 * 1024


class Problem(Exception):
    pass


def fields(body):
    out, key = {}, None
    for line in (body or "").replace("\r", "").split("\n"):
        if line.startswith("### "):
            key = line[4:].strip()
            out[key] = ""
        elif key is not None:
            out[key] += line + "\n"
    return {k: ("" if v.strip() == "_No response_" else v.strip()) for k, v in out.items()}


def gh_json(path):
    r = subprocess.run(["gh", "api", path], capture_output=True, text=True)
    if r.returncode:
        raise Problem(f"cannot read {path.split('?')[0]} on GitHub (is the repository public?)")
    return json.loads(r.stdout)


def build(body, dest="apps"):
    f = fields(body)
    repo = f.get("GitHub repository", "").strip()
    typ = f.get("Type", "").strip()
    desc = " ".join(f.get("Description (English, one line)", "").split())
    desc_it = " ".join(f.get("Description in Italian (optional)", "").split())
    pattern = f.get("Zip file name (optional)", "").strip() or "*.zip"
    if not REPO_RE.match(repo):
        raise Problem("GitHub repository must look like `owner/name`.")
    if typ not in ("tools", "ports"):
        raise Problem("Type must be `tools` or `ports`.")
    if not (1 <= len(desc) <= 300):
        raise Problem("The English description must be between 1 and 300 characters.")
    if len(desc_it) > 300:
        raise Problem("The Italian description must be at most 300 characters.")
    if not re.fullmatch(r"[A-Za-z0-9._*?\[\]-]{1,100}", pattern):
        raise Problem("Zip file name may only contain letters, digits, `.`, `_`, `-` and `*`.")

    info = gh_json(f"repos/{repo}")
    lic = (info.get("license") or {}).get("spdx_id")
    if not lic or lic == "NOASSERTION":
        raise Problem("Your repository has no recognised license. Add a LICENSE file and try again.")
    found = None
    for rel in gh_json(f"repos/{repo}/releases?per_page=10"):
        if rel.get("draft"):
            continue
        zips = [a for a in rel.get("assets", []) if fnmatch.fnmatch(a["name"], pattern) and a["name"].endswith(".zip")]
        if len(zips) > 1:
            raise Problem(f"Release `{rel['tag_name']}` has several zip files; fill in the *Zip file name* field.")
        if zips:
            found = (rel["tag_name"], zips[0])
            break
    if not found:
        raise Problem("No GitHub release with a matching `.zip` file was found. Publish the zip as a release asset first.")
    tag, asset = found
    url = asset["browser_download_url"]
    if not url.startswith(f"https://github.com/{repo}/releases/download/"):
        raise Problem("The zip must be a release asset of that repository.")
    req = urllib.request.Request(url, headers={"User-Agent": "r36s-store-submit"})
    data = urllib.request.urlopen(req, timeout=120).read(MAX_ZIP + 1)
    if len(data) > MAX_ZIP:
        raise Problem("The zip is larger than 50 MB.")
    try:
        z = zipfile.ZipFile(io.BytesIO(data))
    except zipfile.BadZipFile:
        raise Problem("The file is not a valid zip.")
    names = z.namelist()
    launchers = [n for n in names if n.endswith(".sh") and "/" not in n]
    if len(launchers) != 1:
        raise Problem("The zip must contain exactly one `.sh` launcher at its root (see PACKAGE_SPEC.md).")
    dirs = sorted({n.split("/")[0] for n in names if "/" in n})
    if len(dirs) != 1 or not ID_RE.match(dirs[0]):
        raise Problem("The zip must contain exactly one folder at its root, named like the app id (a-z, 0-9, `-`).")
    aid = dirs[0]
    icon_name = f"{aid}/icon.png"
    if icon_name not in names:
        raise Problem(f"`{icon_name}` is missing in the zip (the app icon is required).")
    vf = f"{aid}/version.txt"
    if vf in names:
        version = (z.read(vf).decode("utf-8", "ignore").splitlines() or [""])[0].strip()
    else:
        raise Problem(f"`{vf}` is missing in the zip (its first line must be the version).")
    if not re.fullmatch(r"[0-9][0-9A-Za-z.+-]{0,30}", version):
        raise Problem("The first line of `version.txt` must be a version like `1.0.0`.")
    if os.path.exists(os.path.join(dest, aid)):
        raise Problem(f"An app with id `{aid}` already exists in the store. Updates are handled by `auto_update` or a pull request.")

    from PIL import Image
    im = Image.open(io.BytesIO(z.read(icon_name)))
    im.thumbnail((256, 256))
    buf = io.BytesIO()
    im.save(buf, "PNG", optimize=True)
    if len(buf.getvalue()) > 128 * 1024:
        im = im.convert("P", palette=Image.ADAPTIVE, colors=128)
        buf = io.BytesIO()
        im.save(buf, "PNG", optimize=True)
    if len(buf.getvalue()) > 128 * 1024:
        raise Problem("The icon is too complex to shrink under 128 KB; use a simpler PNG.")

    name = launchers[0][:-3]
    pat = asset["name"].replace(version, "*") if version in asset["name"] else asset["name"]
    man = {"id": aid, "name": name, "version": version, "description": desc}
    if desc_it:
        man["description_it"] = desc_it
    man.update({"author": repo.split("/")[0], "type": typ, "launcher": launchers[0], "icon": icon_name,
                "version_file": vf, "url": url, "sha256": hashlib.sha256(data).hexdigest(), "license": lic,
                "source": f"https://github.com/{repo}", "auto_update": {"repo": repo, "asset": pat}})
    os.makedirs(os.path.join(dest, aid))
    with open(os.path.join(dest, aid, "manifest.json"), "w") as fh:
        json.dump(man, fh, indent=2, ensure_ascii=False)
        fh.write("\n")
    with open(os.path.join(dest, aid, "icon.png"), "wb") as fh:
        fh.write(buf.getvalue())
    return aid, version


def main():
    body = json.load(open(sys.argv[1]))["issue"]["body"]
    try:
        aid, version = build(body)
        print(json.dumps({"ok": True, "id": aid, "version": version}))
    except Problem as e:
        print(json.dumps({"ok": False, "message": str(e)}))
    except Exception as e:  # never leak a traceback with user text
        print(json.dumps({"ok": False, "message": f"Unexpected error while reading your release ({type(e).__name__})."}))


if __name__ == "__main__":
    main()
