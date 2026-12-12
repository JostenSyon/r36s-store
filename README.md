# R36S Store

*Italiano: [README.it.md](README.it.md)*

A small app store for the **R36S** handheld (dArkOS/ArkOS) for **homebrew apps and tools** (not games: PortMaster does that).
Everything lives on GitHub: no server, no domain. The catalog is a static file on GitHub Pages and apps are downloaded from
their authors' own GitHub Releases, checked with a sha256.

## Install

1. Download `R36S-Store.sh` from the [latest store release](https://github.com/JostenSyon/r36s-store/releases?q=store-v).
2. Copy it into the `tools` folder of the SD card (`roms/tools`).
3. On the console open **Tools > R36S Store**. It unpacks itself, downloads the catalog and that's it.

The store updates itself from **Settings** (Start button). It can also add a shortcut in **Ports**.

## Add your app

**Easiest:** publish a zip in a GitHub Release, then open *Issues > New issue > Submit an app* and fill in the form. A bot builds the entry for you and opens the pull request.

Or, by hand:

1. Pick a type: `tools` (text apps, shown in Tools) or `ports` (graphical apps, shown in Ports). No games.
2. Publish your app as a zip in a **GitHub Release** of your repo and compute its sha256.
3. Fork this repository, add `apps/<id>/manifest.json` and `apps/<id>/icon.png`, and open a **pull request**.

Details: **[CONTRIBUTING.md](CONTRIBUTING.md)** and the package format in **[PACKAGE_SPEC.md](PACKAGE_SPEC.md)**.

A check runs automatically on the pull request (fields, hash, dangerous paths, suspicious script patterns).
If it passes, the maintainer tries the app on a real R36S and merges. About a minute later it is in the store.

Approvals are manual for now.

## Notes for the maintainer

- Merging to `main` runs `deploy.yml`: it validates everything, builds `index.json` and publishes to GitHub Pages.
- `update-apps.yml` runs every hour: apps with `auto_update` in their manifest are updated from their latest GitHub release.
- Build the single-file store with `python3 scripts/make_dist.py` (output in `dist/`). More in `docs/`.

## License

The store's own code and documentation are under the [GNU GPL v3](LICENSE): free to use, study, modify and share,
but anyone who distributes it (or a modified version), for free or for money, must also publish the source under the same license.
Every app in the catalog keeps its own author's license (shown in the store).
