#!/usr/bin/env python3
"""Legge da ZyperOS (zyperos.db in USERDATA_PATH) l'accent e se il tema e' chiaro o scuro, e scrive due righe da eseguire
nel launcher: export R36S_ACCENT=r,g,b e export R36S_THEME_DEFAULT=2 (chiaro: tema Cartone) oppure 1 (scuro: Neon)."""
import os, sqlite3, time

ACCENTS = {"lime": (190, 242, 60), "green": (94, 224, 138), "teal": (63, 212, 192), "blue": (116, 176, 255),
           "purple": (181, 155, 255), "pink": (255, 148, 200), "red": (255, 122, 112), "orange": (255, 160, 77),
           "yellow": (255, 216, 77), "silver": (211, 213, 207)}


def setting(con, key, default):
    row = con.execute("SELECT value FROM settings WHERE key=?", (key,)).fetchone()
    return row[0] if row and row[0] != "" else default


def main():
    accent, mode = "lime", "light"   # i valori di ZyperOS su un'unita' nuova
    try:
        db = os.path.join(os.environ.get("USERDATA_PATH") or os.environ.get("HOME", ""), "zyperos.db")
        con = sqlite3.connect("file:%s?mode=ro" % db, uri=True, timeout=1)
        accent = setting(con, "look.accent", accent)
        mode = setting(con, "appearance", mode)
        if mode == "auto":   # scuro nelle ore notturne (night.from ... night.until, in minuti dalla mezzanotte)
            frm, until = int(setting(con, "night.from", 1260)), int(setting(con, "night.until", 420))
            t = time.localtime()
            now = t.tm_hour * 60 + t.tm_min
            mode = "dark" if (now >= frm or now < until) else "light"
        con.close()
    except Exception:
        pass
    r, g, b = ACCENTS.get(accent, ACCENTS["lime"])
    print("export R36S_ACCENT=%d,%d,%d" % (r, g, b))
    print("export R36S_THEME_DEFAULT=%d" % (1 if mode == "dark" else 2))


main()
