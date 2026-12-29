# <img src="docs/img/icon-bag.png" width="40" align="center"> R36S Store

**The handheld app store.**

*Italiano: [README.it.md](README.it.md)*

A small app store for the **R36S** handheld (dArkOS/ArkOS and ZyperOS) for **independent homebrew**: apps, tools and original non-commercial games. Ports of existing games are not accepted: PortMaster does that.
Everything lives on GitHub: no server, no domain. The catalog is a static file on GitHub Pages and apps are downloaded from
their authors' own GitHub Releases, checked with a sha256.

## Install

1. Download `R36S-Store.sh` from the [latest store release](https://github.com/JostenSyon/r36s-store/releases/latest/download/R36S-Store.sh).
2. Copy it into the `tools` folder of the SD card (`roms/tools`).
3. On the console open **Tools > R36S Store** (on **ZyperOS**: put it in `Roms/Ports` and open it from **Ports**; it needs no PortMaster). It unpacks itself, downloads the catalog and that's it.

The store updates itself from **Settings** (Start button). It can also add a shortcut in **Ports**.

## Icons

<table>
<tr>
<td align="center"><img src="docs/img/icon-bag.png" width="96" alt="Cardboard bag"><br><sub>Cardboard bag</sub></td>
<td align="center"><img src="docs/img/icon-white.png" width="96" alt="White bag, accent console"><br><sub>White bag</sub></td>
<td align="center"><img src="docs/img/icon-accent.png" width="96" alt="Accent bag, white console"><br><sub>Accent bag</sub></td>
<td align="center"><img src="docs/img/icon-classic.png" width="96" alt="Classic icon"><br><sub>Classic (dArkOS only)</sub></td>
</tr>
</table>

On **ZyperOS** you pick the icon in **Settings**. The white and accent bags are customizable: they follow the accent colour you choose in ZyperOS (shown here in lime). The classic icon is exclusive to dArkOS.

## Screenshots

<table>
<tr>
<td align="center"><img src="docs/img/icon-white.png" width="96" alt="White bag, lime accent"></td>
<td align="center"><img src="docs/img/icon-bag.png" width="96" alt="Cardboard-bag icon"></td>
<td align="center"><img src="docs/img/icon-classic.png" width="96" alt="Classic icon"></td>
</tr>
<tr>
<td align="center"><img src="docs/img/native-white-en.png" width="400" alt="Native ZyperOS white theme"><br><sub>Native ZyperOS white theme, lime accent</sub></td>
<td align="center"><img src="docs/img/cardboard-en.png" width="400" alt="Cardboard theme"><br><sub>Cardboard theme, with the cardboard-bag icon (ZyperOS)</sub></td>
<td align="center"><img src="docs/img/neon-en.png" width="400" alt="Neon theme"><br><sub>Neon theme, with the classic icon (dArkOS)</sub></td>
</tr>
</table>


Themes: Teal, Neon, Cardboard and the native ZyperOS white theme (it follows the system's light/dark setting and accent). On ZyperOS you can also pick the shelf icon in **Settings** (cardboard, white bag, accent bag).

## Publish your app

**What is accepted:** independent, non-commercial homebrew: apps, tools and original games for the R36S. No ports or emulators of existing or commercial games, no ROMs, no BIOS files (PortMaster does that).

**The minimum you need:**
- a public GitHub repo with a license, and a **GitHub Release** with your app as a `.zip`;
- the app already compiled for aarch64 Linux (the store builds nothing);
- in the zip: one `.sh` launcher at the root, and one folder next to it with `icon.png` and `version.txt` (first line = the version);
- a one-line description in English.

Pick a type: `tools` for text/dialog apps (shown in the Tools menu) or `ports` for graphical apps (shown in the Ports menu).

**Then send it, one of two ways:**
- **Easy:** open [Issues > New issue > Submit an app](https://github.com/JostenSyon/r36s-store/issues/new?template=submit-app.yml) and fill in your repo, type and description. A bot builds the entry and opens the pull request for you.
- **By hand:** fork this repository, add `apps/<id>/manifest.json` and `apps/<id>/icon.png`, and open a pull request.

An automatic check runs on it (fields, hash, dangerous paths, suspicious script patterns). If it passes, I try the app on a real R36S and merge it.
About a minute later it is in the store. Approvals are manual for now. Later releases of your app are picked up automatically.

Example zip layout, manifest examples and every detail: **[CONTRIBUTING.md](CONTRIBUTING.md)**. Full package format: **[PACKAGE_SPEC.md](PACKAGE_SPEC.md)**.

## Notes for the maintainer

- Merging to `main` runs `deploy.yml`: it validates everything, builds `index.json` and publishes to GitHub Pages.
- `update-apps.yml` runs every hour: apps with `auto_update` in their manifest are updated from their latest GitHub release.
- Build the single-file store with `python3 scripts/make_dist.py` (output in `dist/`). More in `docs/`.

## License

The store's own code and documentation are under the [GNU GPL v3](LICENSE): free to use, study, modify and share,
but anyone who distributes it (or a modified version), for free or for money, must also publish the source under the same license.
Every app in the catalog keeps its own author's license (shown in the store).
