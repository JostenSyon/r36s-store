# R36S Store package format (standard v1)

*Italiano: [PACKAGE_SPEC.it.md](PACKAGE_SPEC.it.md)*

R36S Store is a store for **independent homebrew** (apps, tools and original non-commercial games) for the R36S running dArkOS/ArkOS
(Linux aarch64, SDL2, 640x480 screen, EmulationStation).
It is **not** for ports or emulators of existing games: PortMaster already does that very well.

Everything must be **already compiled for aarch64 Linux**: the store builds nothing.

## 1. Pick a type

The `type` field decides where the app is installed and where it shows up on the console:

| type    | What it is                                                              | Where it goes             | Shows up in |
|---------|-------------------------------------------------------------------------|---------------------------|-------------|
| `tools` | Command-line or text-menu (`dialog`) utilities: system info, backups, file managers, network tools | `/opt/system/Tools` (= `/roms/tools`) | **Tools** menu |
| `ports` | Graphical homebrew apps (SDL2 etc.), e.g. a save manager                | `/roms/ports`             | **Ports** menu |

Rule of thumb: text on the terminal = `tools`, its own graphical window = `ports`.
Commercial games, emulators of games and ports of existing games are not accepted. An original, non-commercial game is fine: it is a `ports` app.

## 2. What to deliver

1. `<id>-<version>.zip`: the package (structure below), published as a **GitHub Release** asset.
2. A pull request adding `apps/<id>/manifest.json` and `apps/<id>/icon.png` to this repository (see [CONTRIBUTING.md](CONTRIBUTING.md)).

## 3. Zip structure

```
<App Name>.sh          <- launcher, AT THE ROOT of the zip (a readable name: it is what the user sees)
<id>/                  <- everything else (binaries, data, libraries)
    icon.png           <- icon shown in EmulationStation (optional)
    version.txt        <- first line = the version (optional, see "Updates")
    ...
```

Rules:
- No absolute paths, no `..`, no symlinks.
- Do not write outside `<id>/` and the launcher. Do not touch `gamelist.xml`: the store does it.
- Binaries and scripts must have the execute bit inside the zip.
- User settings and saves go **outside** the zip (e.g. `/home/ark/.config/<id>/`), so an update never deletes them.
- Do not ask users to run commands or edit files by hand after installing, and do not download anything during install: everything must be in the zip.

## 4. The launcher

Start from `templates/launcher-port.sh`. What matters:
- Re-run as root (`exec sudo -- "$0"`) and `cd` to your own `<id>/` folder (no fixed paths such as `/home/ark/...` for the app's files).
- **If the app uses `dialog` or reads keys from the terminal**, it must start `gptokeyb` with
  `/opt/inttools/keys.gptk` and `SDL_GAMECONTROLLERCONFIG_FILE=/opt/inttools/gamecontrollerdb.txt`
  (the lines are in the template). Otherwise the buttons do nothing and the user is stuck.
  **If your app reads the gamepad by itself** (for example a native SDL2 app using SDL_GameController), you do not need `gptokeyb`.
- Apps that read keys from the terminal should discard queued keys at start (the A press used to launch them can still be waiting):
  `sleep 0.2; while read -rsn1 -t 0.05 _ < /dev/tty1; do :; done`.
- Put a `timeout` on every `dialog` window (e.g. 60 s).
- On exit restore the screen (`printf "\033c" > /dev/tty1`) and stop `gptokeyb` (trap EXIT, as in the template).
- Graphical SDL2 apps on the R36S: `SDL_VIDEODRIVER=kmsdrm` and `SDL_VIDEO_EGL_DRIVER=libmali.so` (Mali GPU driver).

## 5. Icons

There are two, and both are PNG:
- **Catalog icon**: `apps/<id>/icon.png` in your pull request. Valid PNG, **max 128 KB**, 256x256 recommended. Shown in the store.
- **App icon**: `<id>/icon.png` inside the zip. Valid PNG, **max 512 KB**, around 640x480 recommended (full-screen preview in EmulationStation).
  The store copies it to `images/<App Name>-image.png` and adds the entry to `gamelist.xml` (name, description, genre "Homebrew"). Uninstalling removes both.

## 6. manifest.json

```json
{
  "id": "my-app",
  "name": "My App",
  "version": "1.0.0",
  "description": "What it does, in one line (English)",
  "description_it": "Cosa fa, in una riga (optional)",
  "author": "your-github-name",
  "type": "ports",
  "launcher": "My App.sh",
  "icon": "my-app/icon.png",
  "version_file": "my-app/version.txt",
  "url": "https://github.com/YOU/REPO/releases/download/v1.0.0/my-app-1.0.0.zip",
  "sha256": "<sha256 of the zip, 64 hex characters>",
  "license": "GPL-3.0",
  "source": "https://github.com/YOU/REPO"
}
```

Required: `id`, `name`, `version`, `description`, `author`, `type`, `launcher`, `url`, `sha256`, `license`, `source`.
Optional: `description_<lang>` (e.g. `description_it`), `icon`, `version_file`, `auto_update`.

- `description`: **in English** (the default language of the store), max 300 characters. Other languages are optional (`description_it`): users whose store is in that language see them.
- `id`: only `a-z`, `0-9`, `-` (2-41 characters); it must be the same as the folder name `apps/<id>/` and the folder inside the zip.
- `launcher`: exact name of the `.sh` at the root of the zip. `icon`: exact path inside the zip.
- `version_file`: file in the zip (usually `<id>/version.txt`) whose **first line** is the installed version. It must equal `version` (the validator checks it). See "Updates".
- `url`: HTTPS, direct link to the zip (a GitHub Release asset is fine). Always point to a **specific version**, never to `latest`.
- Hash: `shasum -a 256 my-app-1.0.0.zip` (macOS) or `sha256sum` (Linux).
- Never replace a file under a tag already in the store: publish a new version instead.
- `auto_update` (optional): `{"repo": "YOU/REPO", "asset": "my-app-*.zip"}`. The store checks your latest GitHub release every hour and updates the manifest by itself.
  The zip must contain a `version_file` equal to the release tag without the `v`.

## 7. Updates

The store does not keep the installed version by itself: it **reads `version_file` on the console**, the file your app updates.
So if your app updates itself, the store knows and does not suggest wrong updates.

Rules for a built-in updater:
- Download **the same zip** as the store package and keep its structure: extract next to the launcher, not into `/`.
- Always verify the sha256 before extracting.
- If the app restarts itself after updating (e.g. exit code 42), the launcher must keep that loop.
- User data stays outside the zip.

## 8. Check before you send the pull request

```bash
unzip -l my-app-1.0.0.zip | head -20         # the .sh is at the root and <id>/icon.png exists
file my-app/<binary>                          # must say: ELF 64-bit ... ARM aarch64
bash -n "My App.sh"                           # no syntax errors
python3 scripts/validate.py apps/my-app/manifest.json   # must print OK
```

The validator checks: fields, hash, dangerous paths, launcher and icons present, `dialog` calls without `gptokeyb`,
suspicious patterns (`rm -rf /`, `curl | sh`, `dd of=/dev`...). It does **not** require any particular graphics library.
The same checks run automatically on your pull request. The maintainer then reads the scripts, tries the app on a real R36S and merges.

## Please do not

- Use the `root` type (zip with paths like `roms/ports/...`): it is only kept for old packages.
- Include ROMs, BIOS files, commercial game data or anything you do not have the right to distribute.
