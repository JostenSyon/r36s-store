# Publishing an app on R36S Store

Only **independent homebrew** (apps, tools and original non-commercial games). Ports of existing games go to PortMaster. You do not need to touch the store's code.

## Requirements at a glance
- **What is accepted:** independent, non-commercial homebrew: apps, tools and original games for the R36S. No ports or emulators of existing or commercial games, no ROMs, no BIOS files (PortMaster does that).
- **Your repo:** public, with a license, and a GitHub Release with the app as a `.zip`.
- **Already compiled** for aarch64 Linux: the store builds nothing.
- **Type:** `tools` = text/dialog apps (Tools menu), `ports` = graphical apps (Ports menu).
- **A one-line English description** (max 300 characters). An Italian one is optional.
- **The app is tried on a real R36S** by the maintainer before it is accepted.

What the zip looks like (example, an app called "My App" with id `my-app`):

```
My App.sh              <- the launcher, at the root (this is the name users see)
my-app/
    icon.png           <- optional (preview in EmulationStation)
    version.txt        <- optional (first line: 1.0.0)
    my-app-binary      <- everything else
```

Real examples to read:
- [`apps/sysinfo/manifest.json`](apps/sysinfo/manifest.json): a **tools** app (text screen), in the standard format. Copy this one.
- [`apps/openhomenx/manifest.json`](apps/openhomenx/manifest.json): a graphical app that shows up in **Ports**. It uses the older `root` layout, so use its fields as a reference but not its zip paths: follow the structure above.

## 1. Prepare the zip
Follow [PACKAGE_SPEC.md](PACKAGE_SPEC.md). In short:
- a launcher `.sh` at the root of the zip;
- your files in a folder `<id>/`. `icon.png` and `version.txt` (first line = the version) are optional but nice to have: without `version.txt` the store uses the release tag as the version;
- choose the type: `tools` (text/dialog apps, shown in the Tools menu) or `ports` (graphical apps, shown in the Ports menu).

## 2. Publish the zip
Create a **GitHub Release** in your own public repo (the repo needs a license) and attach the zip.
Never replace a file under a tag that is already in the store: publish a new release instead.

## 3. Submit it

### Easiest: the form
Open **Issues > New issue > Submit an app** and fill in: repository, type, a one-line English description (optional: Italian description, zip name).
A bot reads your release, generates everything else (id, version, hash, launcher, icon, license), checks it and opens the pull request for you.
If something is wrong it comments on your issue with what to fix; edit the issue and it checks again.
No fork, no JSON, no hashes.

### Or by hand: a pull request
1. Fork this repository.
2. Add `apps/<id>/manifest.json` and `apps/<id>/icon.png` (see `apps/sysinfo/` for an example, fields in [PACKAGE_SPEC.md](PACKAGE_SPEC.md)).
   `description` is in English (max 300 characters); `description_it` is optional. Hash: `shasum -a 256 your-app.zip`.
3. Check it locally: `python3 scripts/validate.py apps/<id>/manifest.json`.
4. Open the pull request. The same automatic check runs on it.

## 4. Review
The maintainer tests the app on a real R36S and merges. The catalog updates by itself about a minute later.

## Updating your app
Just publish a new GitHub release (with the new version in `version.txt`). The store looks at your latest release every hour
and updates the entry by itself (`auto_update`, set up for you by the form). For apps added by hand, add `auto_update` to the manifest or send a pull request.
