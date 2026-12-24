/*
 * R36S Store - interfaccia grafica (SDL2, C).
 *
 * Disegna soltanto: i dati vengono da `r36s-store.py list-tsv`, installazione e rimozione sono
 * `r36s-store.py install|remove ID`. Input dalla tastiera virtuale di gptokeyb (keys.gptk), quindi
 * rispetta la scelta A/B dell'utente: Invio = conferma, Esc = indietro.
 *
 * Codici di uscita: 0 = uscita normale, 77 = qualcosa installato/rimosso (il launcher riavvia
 * EmulationStation), 3 = grafica non disponibile (il launcher ripiega sul menu dialog).
 *
 * Variabili utili per le prove: R36S_CLIENT (percorso di r36s-store.py), R36S_FONT,
 * R36S_UI_SHOT=file.bmp (salva una schermata e esce), R36S_UI_SELECT=n, R36S_UI_FOCUS=1.
 */
/* nome mostrato (una sola riga da cambiare per un rebrand; il nome del file R36S Store.sh NON cambia) */
#include <SDL.h>
#include <SDL_ttf.h>
#include <SDL_image.h>
#include <stdio.h>
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include <libgen.h>
#include <limits.h>
#include <sys/wait.h>
#include <poll.h>
#include <signal.h>
#include <unistd.h>
#include "pad.h"   /* tasti dal pad senza PortMaster (R36S_PAD=1, ZyperOS) */

/* nome mostrato: una sola riga da cambiare per un rebrand (il nome del file R36S Store.sh NON cambia) */
#define STORE_NAME "R36S Store"

#define W 640
#define H 480
#define MAX_APPS 64
#define LIST_X 14
#define LIST_Y 48
#define LIST_W 206
#define ROW_H 34
#define VISIBLE 11
#define CARD_X 234
#define CARD_Y 48
#define CARD_W 392
#define CARD_H 396

typedef struct {
    char id[48], name[64], version[32], installed[32], status[16], author[48], type[16];
    char icon[512], desc[512], desc_it[512], license[64], where[160], launch[512], tested[40], broken[40];
    long downloads; /* -1 se non si sa */
    int removable;
    SDL_Texture *tex;
    int tex_tried;
} App;

static App apps[MAX_APPS];
static int napp = 0;
static char client[PATH_MAX];
static SDL_Renderer *ren;
static TTF_Font *f_small, *f_norm, *f_med, *f_big;
static int changed = 0;

/* Temi: 0 = verde acqua, 1 = neon (default) (nero, viola e azzurro, dal logo). Si cambia con Sinistra
 * nella lista; la scelta e' salvata in <HOME>/.r36s-store-theme. */
static SDL_Color C_BG, C_CARD, C_BORDER, C_SEL, C_SELB, C_TEXT, C_DIM, C_BAR, C_GOLD, C_GREEN, C_BTN, C_BTNT;
static int theme = 0;
#define RGB(r, g, b) ((SDL_Color){r, g, b, 255})

static SDL_Color accent = {172, 78, 46, 255};   /* accent del tema Cartone: terracotta; su ZyperOS quello scelto nel sistema (R36S_ACCENT=r,g,b) */
static SDL_Color mixc(SDL_Color a, SDL_Color b, int pct) {   /* pct% di b su a */
    return RGB((a.r * (100 - pct) + b.r * pct) / 100, (a.g * (100 - pct) + b.g * pct) / 100, (a.b * (100 - pct) + b.b * pct) / 100);
}

static void apply_theme(int t) {
    theme = t < 0 || t > 3 ? 1 : t;   /* 0 verde acqua, 1 neon, 2 cartone (accent del sistema), 3 cartone terracotta (solo ZyperOS) */
    if (theme >= 2) {
        SDL_Color acc = theme == 3 ? RGB(172, 78, 46) : accent;   /* Cartone: chiaro, sfondo crema, toni di cartone e l'accent per selezione e pulsanti */
        SDL_Color card = RGB(252, 249, 242);
        C_BG = RGB(238, 229, 211); C_CARD = card; C_BORDER = RGB(190, 152, 104);
        C_SEL = mixc(card, acc, 45); C_SELB = mixc(acc, RGB(0, 0, 0), 38);
        C_TEXT = RGB(52, 40, 30); C_DIM = RGB(126, 106, 84); C_BAR = RGB(206, 168, 116);
        C_GOLD = RGB(176, 104, 24); C_GREEN = RGB(52, 128, 62); C_BTN = acc;
        C_BTNT = (acc.r * 299 + acc.g * 587 + acc.b * 114) / 1000 > 140 ? RGB(34, 28, 18) : RGB(252, 246, 236);
    } else if (!theme) {
        C_BG = RGB(15, 90, 87); C_CARD = RGB(10, 63, 61); C_BORDER = RGB(45, 143, 137); C_SEL = RGB(27, 122, 118);
        C_SELB = RGB(127, 209, 203); C_TEXT = RGB(232, 244, 242); C_DIM = RGB(150, 190, 186); C_BAR = RGB(10, 63, 61);
        C_GOLD = RGB(240, 195, 106); C_GREEN = RGB(120, 214, 140); C_BTN = RGB(217, 234, 232); C_BTNT = RGB(10, 63, 61);
    } else {
        C_BG = RGB(6, 6, 18); C_CARD = RGB(16, 12, 42); C_BORDER = RGB(122, 70, 230); C_SEL = RGB(48, 28, 120);
        C_SELB = RGB(64, 208, 255); C_TEXT = RGB(238, 238, 255); C_DIM = RGB(150, 152, 204); C_BAR = RGB(10, 8, 30);
        C_GOLD = RGB(255, 140, 220); C_GREEN = RGB(84, 224, 255); C_BTN = RGB(230, 230, 255); C_BTNT = RGB(16, 12, 42);
    }
}

/* ---------- lingua e impostazioni ---------- */

enum { T_TAGLINE, T_LOADING, T_INSTALL, T_UPDATE, T_REINSTALL, T_LIST_TITLE, T_APPS_N, T_PORT, T_TOOL, T_APP,
       T_VERSION, T_DEVELOPER, T_STATE, T_NOT_INST, T_INST, T_UPD_NOW, T_LICENSE, T_DOWNLOADS, T_REMOVE, T_LAUNCH, T_NOAPPS,
       T_HINT_LIST, T_HINT_BTN, T_YESNO, T_Q_REMOVE, T_Q_INSTALL, T_Q_UPDATE, T_FILES_DEL, T_IN_PORTS, T_IN_TOOLS,
       T_IN_ES, T_REMOVING, T_INSTALLING, T_REMOVED_OK, T_INSTALLED_OK, T_SEE_ES, T_WRONG, T_CHECK_NET,
       T_SETTINGS, T_LANGUAGE, T_THEME, T_STORE_UPD, T_ABOUT, T_THEME_TEAL, T_THEME_NEON, T_THEME_CARD, T_THEME_CARD2, T_HINT_SET,
       T_CHECKING, T_UPTODATE, T_UPDATED, T_ABOUT_VER, T_ABOUT_CAT, T_ABOUT_APPS, T_ABOUT_BUILTIN, T_ABOUT_DESC, T_BYE, T_REFRESHING, T_LAUNCHING, T_SRC_ONLINE, T_SRC_CACHE,
       T_PORTS_ROW, T_YES, T_NO, T_Q_PORTS1, T_Q_PORTS2, T_Q_NEWSTORE1, T_Q_NEWSTORE2, T_CANCEL, T_TESTED, T_Q_UNTESTED, T_Q_UNTESTED2, T_BROKEN, T_BROKEN2, T_Q_COMPAT,
       T_COUNT };

static const char *STR[T_COUNT][2] = {
    [T_TAGLINE] = {"The handheld app store", "Lo store di app per console portatili"},
    [T_LOADING] = {"Loading the catalog...", "Carico il catalogo..."},
    [T_INSTALL] = {"Install", "Installa"},
    [T_UPDATE] = {"Update", "Aggiorna"},
    [T_REINSTALL] = {"Reinstall", "Reinstalla"},
    [T_LIST_TITLE] = {"Available apps", "App disponibili"},
    [T_APPS_N] = {"%d apps", "%d app"},
    [T_PORT] = {"Port", "Port"},
    [T_TOOL] = {"Tool", "Strumento"},
    [T_APP] = {"App", "App"},
    [T_VERSION] = {"Version", "Versione"},
    [T_DEVELOPER] = {"Developer", "Sviluppatore"},
    [T_STATE] = {"Status", "Stato"},
    [T_NOT_INST] = {"Not installed", "Non installata"},
    [T_INST] = {"Installed", "Installata"},
    [T_DOWNLOADS] = {"Downloads", "Download"},
    [T_TESTED] = {"Tested on", "Testata su"},
    [T_Q_UNTESTED] = {"Not tested on %s", "Non testata su %s"},
    [T_Q_UNTESTED2] = {"Install anyway?", "Installare comunque?"},
    [T_Q_COMPAT] = {"It may not work on this system", "Potrebbe non funzionare su questo sistema"},
    [T_BROKEN] = {"Does not work on %s", "Non funziona su %s"},
    [T_BROKEN2] = {"It cannot be installed here", "Qui non si puo' installare"},
    [T_UPD_NOW] = {"Update Available", "Aggiornabile"},
    [T_LICENSE] = {"License", "Licenza"},
    [T_REMOVE] = {"Remove", "Rimuovi"},
    [T_LAUNCH] = {"Launch", "Avvia"},
    [T_NOAPPS] = {"No apps in the catalog.", "Nessuna app nel catalogo."},
    [T_HINT_LIST] = {"Up/Down: choose   A: action   Right: buttons   Start: settings   B: exit",
                     "Su/Giu: scegli   A: azione   Destra: pulsanti   Start: impostazioni   B: esci"},
    [T_HINT_BTN] = {"Left/Right: choose    A: confirm    B: back", "Sinistra/Destra: scegli    A: conferma    B: indietro"},
    [T_YESNO] = {"A: Yes      B: Cancel", "A: Si'      B: Annulla"},
    [T_Q_REMOVE] = {"Remove %s?", "Rimuovere %s?"},
    [T_Q_INSTALL] = {"Install %s?", "Installare %s?"},
    [T_Q_UPDATE] = {"Update %s?", "Aggiornare %s?"},
    [T_FILES_DEL] = {"The app's files will be deleted", "I file dell'app vengono cancellati"},
    [T_IN_PORTS] = {"You will find it in Ports", "Lo trovi in Ports"},
    [T_IN_TOOLS] = {"You will find it in Tools", "Lo trovi in Tools"},
    [T_IN_ES] = {"You will find it in EmulationStation", "Lo trovi in EmulationStation"},
    [T_REMOVING] = {"Removing...", "Rimuovo..."},
    [T_INSTALLING] = {"Installing...", "Installo..."},
    [T_REMOVED_OK] = {"Removed", "Rimossa"},
    [T_INSTALLED_OK] = {"Installed", "Installata"},
    [T_SEE_ES] = {"It shows up in EmulationStation when you leave", "Comparirà in EmulationStation quando esci dallo store"},
    [T_WRONG] = {"Something went wrong", "Qualcosa e' andato storto"},
    [T_CHECK_NET] = {"Check the network and try again", "Controlla la rete e riprova"},
    [T_SETTINGS] = {"Settings", "Impostazioni"},
    [T_LANGUAGE] = {"Language", "Lingua"},
    [T_THEME] = {"Theme", "Tema"},
    [T_STORE_UPD] = {"Update the store", "Aggiorna lo store"},
    [T_ABOUT] = {"About", "Informazioni"},
    [T_THEME_TEAL] = {"Teal", "Verde acqua"},
    [T_THEME_NEON] = {"Neon", "Neon"},
    [T_THEME_CARD] = {"Cardboard", "Cartone"},
    [T_THEME_CARD2] = {"Cardboard terracotta", "Cartone terracotta"},
    [T_HINT_SET] = {"Up/Down: choose   A or Left/Right: change   B or Start: back", "Su/Giu: scegli   A o Sinistra/Destra: cambia   B o Start: indietro"},
    [T_CHECKING] = {"Checking for updates...", "Cerco aggiornamenti..."},
    [T_UPTODATE] = {"The store is up to date", "Lo store e' aggiornato"},
    [T_UPDATED] = {"Updated to %s. Open the store again.", "Aggiornato alla %s. Riapri lo store."},
    [T_ABOUT_VER] = {STORE_NAME " %s", STORE_NAME " %s"},
    [T_ABOUT_CAT] = {"Catalog: %s", "Catalogo: %s"},
    [T_ABOUT_APPS] = {"%d apps in the catalog", "%d app nel catalogo"},
    [T_ABOUT_BUILTIN] = {"built into this file", "incluso in questo file"},
    [T_SRC_ONLINE] = {"online", "online"},
    [T_SRC_CACHE] = {"offline (last downloaded copy)", "offline (ultima copia scaricata)"},
    [T_BYE] = {"See you soon", "A presto"},
    [T_REFRESHING] = {"Refreshing EmulationStation...", "Aggiorno EmulationStation..."},
    [T_LAUNCHING] = {"Launching...", "Avvio..."},
    [T_PORTS_ROW] = {"Show in Ports", "Mostra in Ports"},
    [T_YES] = {"Yes", "Si'"},
    [T_NO] = {"No", "No"},
    [T_Q_PORTS1] = {"Show " STORE_NAME " in Ports too?", "Mostrare " STORE_NAME " anche in Ports?"},
    [T_Q_PORTS2] = {"A shortcut is added to the Ports menu", "Si aggiunge un collegamento al menu Ports"},
    [T_Q_NEWSTORE1] = {"Store %s is available", "Disponibile lo store %s"},
    [T_Q_NEWSTORE2] = {"Update now?", "Aggiornare ora?"},
    [T_CANCEL] = {"B: cancel", "B: annulla"},
    [T_ABOUT_DESC] = {"The handheld app store. Homebrew and tools in one click.", "Lo store di app per console portatili. Homebrew e strumenti con un click."},
};

static int lang = 0; /* 0 = English (default), 1 = Italiano */

/* ZyperOS: icona dello store nello scaffale Ports. 0 = cartone, 1 = busta bianca (console nell'accent), 2 = busta nell'accent.
 * L'accent lo prende da ZyperOS (lo disegna make_icon.py, vicino al client). */
#define ZY_ICON_DEFAULT "/mnt/SDCARD/Roms/Ports/images/R36S Store-image.png"
#define ZY_ICON (getenv("R36S_ZY_ICON") ? getenv("R36S_ZY_ICON") : ZY_ICON_DEFAULT)
static int icon_style = 0, zy_env = 0;
static const char *const ICON_MODE[3] = {"kraft", "accent", "bag"};
static SDL_Texture *icon_tex = NULL;

/* Su ZyperOS (R36S_ENV=zyperos, lo dice il launcher) non esistono EmulationStation ne' la cartella Tools:
 * le app stanno tutte in Ports e non c'e' niente da riavviare. Si cambiano solo i testi. */
static void zy_texts(void) {
    const char *e = getenv("R36S_ENV");
    if (!e || strcmp(e, "zyperos")) return;
    STR[T_IN_TOOLS][0] = STR[T_IN_ES][0] = "You will find it in Ports";
    STR[T_IN_TOOLS][1] = STR[T_IN_ES][1] = "Lo trovi in Ports";
    STR[T_SEE_ES][0] = "It will show up in Ports";
    STR[T_SEE_ES][1] = "Comparira' in Ports";
    STR[T_REFRESHING][0] = "Closing...";
    STR[T_REFRESHING][1] = "Chiudo...";
    STR[T_PORTS_ROW][0] = "Store icon";   /* al posto di "Mostra in Ports", che qui non serve */
    STR[T_PORTS_ROW][1] = "Icona dello store";
    zy_env = 1;
}
static char store_version[32] = "0";

/* sistema su cui gira lo store (lo dice il launcher) e se l'app e' stata provata li' */
static const char *cur_env(void) { const char *e = getenv("R36S_ENV"); return e && !strcmp(e, "zyperos") ? "zyperos" : "darkos"; }
static const char *env_label(const char *e) { return !strcmp(e, "zyperos") ? "ZyperOS" : "dArkOS"; }
static int in_list(const char *list, const char *w) {
    size_t n = strlen(w);
    for (const char *p = list; p && *p; ) {
        const char *c = strchr(p, ',');
        size_t l = c ? (size_t)(c - p) : strlen(p);
        if (l == n && !strncmp(p, w, n)) return 1;
        if (!c) break;
        p = c + 1;
    }
    return 0;
}
#define L(id) (STR[id][lang])

static const char *cfg_file(char *buf, size_t n) {
    const char *r = getenv("R36S_ROOT"), *h = getenv("HOME");
    snprintf(buf, n, "%s/.r36s-store.cfg", r && *r ? r : h && *h ? h : "/tmp");
    return buf;
}

/* impostazioni in <HOME>/.r36s-store.cfg: righe lang=en|it e theme=0|1 (lette anche dal client python) */
static void load_cfg(void) {
    char f[PATH_MAX], line[128];
    int t = 1, lg = 0, has_theme = 0; /* tema predefinito: neon (su ZyperOS segue il tema del sistema: R36S_THEME_DEFAULT) */
    FILE *fp = fopen(cfg_file(f, sizeof f), "r");
    if (fp) {
        while (fgets(line, sizeof line, fp)) {
            if (!strncmp(line, "lang=it", 7)) lg = 1;
            if (!strncmp(line, "theme=0", 7)) { t = 0; has_theme = 1; }
            if (!strncmp(line, "theme=1", 7)) { t = 1; has_theme = 1; }
            if (!strncmp(line, "theme=2", 7)) { t = 2; has_theme = 1; }
            if (!strncmp(line, "theme=3", 7)) { t = 3; has_theme = 1; }
            if (!strncmp(line, "icon=bag", 8)) icon_style = 2;
            if (!strncmp(line, "icon=accent", 11)) icon_style = 1;
        }
        fclose(fp);
    }
    const char *e;
    if ((e = getenv("R36S_ACCENT")) && *e) { int r, g, b; if (sscanf(e, "%d,%d,%d", &r, &g, &b) == 3) accent = RGB(r & 255, g & 255, b & 255); }
    if (!has_theme && (e = getenv("R36S_THEME_DEFAULT")) && *e) t = atoi(e);
    if ((e = getenv("R36S_THEME")) && *e) t = atoi(e);
    if ((e = getenv("R36S_LANG")) && *e) lg = !strcmp(e, "it");
    lang = lg;
    apply_theme(t);
}

static void save_cfg(void) {
    char f[PATH_MAX];
    FILE *fp = fopen(cfg_file(f, sizeof f), "w");
    if (fp) {
        fprintf(fp, "lang=%s\ntheme=%d\nicon=%s\n", lang ? "it" : "en", theme, ICON_MODE[icon_style]);
        fclose(fp);
    }
}


/* ---------- utilita' ---------- */

static void set_color(SDL_Color c) { SDL_SetRenderDrawColor(ren, c.r, c.g, c.b, c.a); }

static void fill(int x, int y, int w, int h, SDL_Color c) {
    SDL_Rect r = {x, y, w, h};
    set_color(c);
    SDL_RenderFillRect(ren, &r);
}

static void frame(int x, int y, int w, int h, SDL_Color c) {
    SDL_Rect r = {x, y, w, h};
    set_color(c);
    SDL_RenderDrawRect(ren, &r);
}

/* linea tratteggiata, come lo strappo del cartone */
static void dash_h(int x, int y, int w, SDL_Color c) {
    set_color(c);
    for (int i = 0; i < w; i += 15) { SDL_Rect r = {x + i, y, i + 10 > w ? w - i : 10, 2}; SDL_RenderFillRect(ren, &r); }
}

/* Cache dei testi: lo stesso testo, con lo stesso carattere e colore, si disegna di continuo (a ogni tasto si ridisegna tutto).
 * Crearne la texture ogni volta e' il costo grosso sulla console: qui si tiene l'ultima versione di ogni testo. */
#define TC_N 192
static struct TextCache { TTF_Font *f; SDL_Color c; char s[160]; SDL_Texture *t; int w, h; } tcache[TC_N];
static int tc_next = 0;

static int text_w(TTF_Font *f, const char *s) {
    for (int i = 0; i < TC_N; i++)
        if (tcache[i].t && tcache[i].f == f && !strcmp(tcache[i].s, s)) return tcache[i].w;
    int w = 0, h = 0;
    TTF_SizeUTF8(f, s, &w, &h);
    return w;
}

/* disegna s con l'angolo in alto a sinistra in (x,y); right=1 allinea a destra; ritorna la larghezza */
static int draw_text(TTF_Font *f, const char *s, int x, int y, SDL_Color c, int right) {
    if (!s || !*s) return 0;
    struct TextCache *e = NULL;
    size_t len = strlen(s);
    if (len < sizeof tcache[0].s) {
        for (int i = 0; i < TC_N; i++) {
            struct TextCache *k = &tcache[i];
            if (k->t && k->f == f && k->c.r == c.r && k->c.g == c.g && k->c.b == c.b && k->c.a == c.a && !strcmp(k->s, s)) { e = k; break; }
        }
    }
    if (!e) {
        SDL_Surface *sf = TTF_RenderUTF8_Blended(f, s, c);
        if (!sf) return 0;
        SDL_Texture *t = SDL_CreateTextureFromSurface(ren, sf);
        int w = sf->w, h = sf->h;
        SDL_FreeSurface(sf);
        if (len >= sizeof tcache[0].s) {   /* troppo lungo per la cache: si disegna e basta */
            SDL_Rect d = {right ? x - w : x, y, w, h};
            SDL_RenderCopy(ren, t, NULL, &d);
            SDL_DestroyTexture(t);
            return w;
        }
        e = &tcache[tc_next];
        tc_next = (tc_next + 1) % TC_N;
        if (e->t) SDL_DestroyTexture(e->t);
        e->f = f; e->c = c; e->t = t; e->w = w; e->h = h;
        snprintf(e->s, sizeof e->s, "%s", s);
    }
    SDL_Rect d = {right ? x - e->w : x, y, e->w, e->h};
    SDL_RenderCopy(ren, e->t, NULL, &d);
    return e->w;
}


static int splash_ok = 0; /* 1 se il logo e' stato caricato (per il log) */

/* schermata di avvio e di uscita. dArkOS: sempre su nero, con il logo R36S (l'icona classica e' solo di dArkOS).
 * ZyperOS: l'icona scelta nelle impostazioni (la stessa dello scaffale Ports, busta nel colore giusto) sul colore del tema. */
static void splash(const char *msg) {
    int bag = zy_env && access(ZY_ICON, R_OK) == 0;
    SDL_Color bg = bag ? C_BG : RGB(0, 0, 0);
    SDL_Color c_tag = bag && theme >= 2 ? RGB(96, 72, 46) : RGB(150, 152, 204);
    SDL_Color c_msg = bag && theme >= 2 ? RGB(150, 112, 70) : RGB(122, 70, 230);
    SDL_Color c_name = bag ? C_TEXT : RGB(238, 238, 255);
    char path[PATH_MAX + 32];
    snprintf(path, sizeof path, "%s", client);
    char *sl = strrchr(path, '/');
    snprintf(sl ? sl + 1 : path, 32, "splash-logo.png");
    set_color(bg);
    SDL_RenderClear(ren);
    SDL_Surface *s = IMG_Load(bag ? ZY_ICON : path);
    splash_ok = s != NULL;
    if (s) {
        SDL_Texture *t = SDL_CreateTextureFromSurface(ren, s);
        SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
        int side = bag ? 256 : 300;
        SDL_Rect d = {(W - side) / 2, bag ? 70 : 16, side, side};
        SDL_RenderCopy(ren, t, NULL, &d);
        SDL_DestroyTexture(t);
        SDL_FreeSurface(s);
    } else {
        int tw = text_w(f_big, STORE_NAME);
        draw_text(f_big, STORE_NAME, (W - tw) / 2, 150, c_name, 0);
    }
    const char *l1 = L(T_TAGLINE), *l2 = msg;
    draw_text(f_med, l1, (W - text_w(f_med, l1)) / 2, bag ? 358 : 340, c_tag, 0);
    draw_text(f_small, l2, (W - text_w(f_small, l2)) / 2, H - 34, c_msg, 0);
    SDL_RenderPresent(ren);
}


/* accorcia s con "..." finche' sta in maxw pixel (modifica il buffer) */
static void fit(TTF_Font *f, char *s, int maxw) {
    if (text_w(f, s) <= maxw) return;
    size_t n = strlen(s);
    while (n > 1) {
        n--;
        while (n > 0 && ((unsigned char)s[n] & 0xC0) == 0x80) n--; /* non spezzare un carattere UTF-8 */
        char tmp[600];
        snprintf(tmp, sizeof tmp, "%.*s...", (int)n, s);
        if (text_w(f, tmp) <= maxw) {
            strcpy(s, tmp);
            return;
        }
    }
}

/* testo a capo; ritorna le righe disegnate */
static int draw_wrapped(TTF_Font *f, const char *s, int x, int y, int maxw, int maxlines, SDL_Color c) {
    char line[600] = "", word[200];
    int lines = 0, lh = TTF_FontHeight(f) + 2;
    const char *p = s;
    while (*p && lines < maxlines) {
        int n = 0;
        while (*p == ' ') p++;
        while (*p && *p != ' ' && n < (int)sizeof(word) - 1) word[n++] = *p++;
        word[n] = 0;
        if (!n) break;
        char trial[800];
        snprintf(trial, sizeof trial, "%s%s%s", line, *line ? " " : "", word);
        if (text_w(f, trial) > maxw && *line) {
            draw_text(f, line, x, y + lines * lh, c, 0);
            lines++;
            snprintf(line, sizeof line, "%s", word);
        } else {
            snprintf(line, sizeof line, "%s", trial);
        }
    }
    if (*line && lines < maxlines) {
        if (*p) { /* c'e' ancora testo: segnala il taglio */
            size_t l = strlen(line);
            if (l > 3) strcpy(line + l - 3, "...");
        }
        draw_text(f, line, x, y + lines * lh, c, 0);
        lines++;
    }
    return lines;
}

typedef struct State State;
static void draw_screen(State *st);
static void draw_progress(const char *title, int pct, const char *text);
static State *g_st;
static int g_cancel_hint = 0; /* durante il download si puo' annullare con B (il client non ha ancora scritto nulla) */
#define RUN_CANCELLED (-2)
#define CANCEL_UNTIL 86       /* dall'86% il client controlla e copia i file: non si interrompe piu' */

/* esegue il client; le righe "P <pct> <testo>" muovono la barra, l'ultima altra riga e' il messaggio.
 * Con cancelable, B (Esc) durante il download ferma il client: ritorna RUN_CANCELLED. */
static int run_client_c(const char *args, char *out, size_t outn, const char *title, int cancelable) {
    char cmd[2 * PATH_MAX + 200];
    snprintf(cmd, sizeof cmd, "R36S_PROGRESS=1 R36S_LANG=%s R36S_SELF='%s' python3 '%s' %s 2>&1", lang ? "it" : "en", getenv("R36S_SELF") ? getenv("R36S_SELF") : "", client, args);
    int fd[2];
    if (pipe(fd)) return -1;
    pid_t pid = fork();
    if (pid < 0) { close(fd[0]); close(fd[1]); return -1; }
    if (pid == 0) {
        setsid(); /* gruppo proprio: si ferma tutto insieme */
        dup2(fd[1], 1);
        dup2(fd[1], 2);
        close(fd[0]);
        close(fd[1]);
        execl("/bin/sh", "sh", "-c", cmd, (char *)NULL);
        _exit(127);
    }
    close(fd[1]);
    char buf[4096], line[512];
    size_t n = 0;
    int pct_now = 0, cancelled = 0, eof = 0;
    if (out) out[0] = 0;
    g_cancel_hint = cancelable;
    while (!eof && !cancelled) {
        struct pollfd pf = {fd[0], POLLIN, 0};
        int r = poll(&pf, 1, 80);
        if (r > 0) {
            ssize_t k = read(fd[0], buf, sizeof buf);
            if (k <= 0) { eof = 1; }
            for (ssize_t i = 0; i < k; i++) {
                char c = buf[i];
                if (c == '\n' || c == '\r') {
                    line[n] = 0;
                    n = 0;
                    int pct;
                    if (line[0] == 'P' && line[1] == ' ' && sscanf(line + 2, "%d", &pct) == 1) {
                        const char *t = strchr(line + 2, ' ');
                        pct_now = pct;
                        draw_progress(title, pct, t ? t + 1 : "");
                    } else if (out && line[0]) {
                        snprintf(out, outn, "%s", line);
                    }
                } else if (n < sizeof line - 1) {
                    line[n++] = c;
                }
            }
        }
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (cancelable && pct_now < CANCEL_UNTIL && e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE && !e.key.repeat) cancelled = 1;
        }
    }
    g_cancel_hint = 0;
    if (cancelled) {
        kill(-pid, SIGTERM);
        usleep(150000);
        kill(-pid, SIGKILL);
    }
    close(fd[0]);
    int st = 0;
    waitpid(pid, &st, 0);
    if (cancelled) return RUN_CANCELLED;
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}
static int run_client(const char *args, char *out, size_t outn, const char *title) { return run_client_c(args, out, outn, title, 0); }

/* ---------- dati ---------- */

static void load_apps(void) {
    for (int i = 0; i < napp; i++)
        if (apps[i].tex) SDL_DestroyTexture(apps[i].tex);
    napp = 0;
    char cmd[PATH_MAX + 64];
    snprintf(cmd, sizeof cmd, "R36S_LANG=%s python3 '%s' list-tsv 2>/dev/null", lang ? "it" : "en", client);
    FILE *p = popen(cmd, "r");
    if (!p) return;
    char line[2048];
    while (napp < MAX_APPS && fgets(line, sizeof line, p)) {
        line[strcspn(line, "\r\n")] = 0;
        char *f[18] = {0};
        char *cur = line;
        int k = 0;
        while (k < 18) {
            f[k++] = cur;
            char *t = strchr(cur, '\t');
            if (!t) break;
            *t = 0;
            cur = t + 1;
        }
        if (k < 10) continue;
        App *a = &apps[napp];
        memset(a, 0, sizeof *a);
        snprintf(a->id, sizeof a->id, "%s", f[0]);
        snprintf(a->name, sizeof a->name, "%s", f[1]);
        snprintf(a->version, sizeof a->version, "%s", f[2]);
        snprintf(a->installed, sizeof a->installed, "%s", f[3]);
        snprintf(a->status, sizeof a->status, "%s", f[4]);
        snprintf(a->author, sizeof a->author, "%s", f[5]);
        snprintf(a->type, sizeof a->type, "%s", f[6]);
        a->removable = f[7][0] == '1';
        snprintf(a->icon, sizeof a->icon, "%s", f[8]);
        snprintf(a->desc, sizeof a->desc, "%s", f[9]);
        if (k > 10) snprintf(a->license, sizeof a->license, "%s", f[10]);
        if (k > 11) snprintf(a->where, sizeof a->where, "%s", f[11]);
        if (k > 12) snprintf(a->launch, sizeof a->launch, "%s", f[12]);
        a->downloads = (k > 13 && f[13][0]) ? atol(f[13]) : -1;
        if (k > 14) snprintf(a->tested, sizeof a->tested, "%s", f[14]);
        if (k > 15) snprintf(a->broken, sizeof a->broken, "%s", f[15]);
        if (k > 17) { snprintf(a->desc, sizeof a->desc, "%s", f[16]); snprintf(a->desc_it, sizeof a->desc_it, "%s", f[17]); }   /* le due lingue: il cambio lingua non richiede di rileggere il catalogo */
        napp++;
    }
    pclose(p);
}

static SDL_Texture *icon_of(App *a) {
    if (!a->tex && !a->tex_tried && a->icon[0]) {
        a->tex_tried = 1;
        SDL_Surface *s = IMG_Load(a->icon);
        if (s) {
            a->tex = SDL_CreateTextureFromSurface(ren, s);
            SDL_FreeSurface(s);
        }
    }
    return a->tex;
}

/* ---------- disegno ---------- */

struct State {
    int sel, top, focus, btn; /* focus: 0 = lista, 1 = pulsanti */
};

static const char *primary_label(App *a) {
    if (!a->installed[0]) return L(T_INSTALL);
    return strcmp(a->status, "update") == 0 ? L(T_UPDATE) : L(T_REINSTALL);
}

enum { BTN_LAUNCH, BTN_PRIMARY, BTN_REMOVE };

static int buttons(App *a, int *kinds) {
    int n = 0;
    if (a->launch[0]) kinds[n++] = BTN_LAUNCH;
    kinds[n++] = BTN_PRIMARY;
    if (a->removable) kinds[n++] = BTN_REMOVE;
    return n;
}

static int primary_index(App *a) { return a->launch[0] ? 1 : 0; }

static void draw_button(int x, int y, int w, const char *label, int primary, int focused) {
    SDL_Color bg = primary ? C_BTN : C_CARD;
    fill(x, y, w, 30, bg);
    frame(x, y, w, 30, focused ? C_GOLD : C_SELB);
    if (focused) frame(x + 1, y + 1, w - 2, 28, C_GOLD);
    int tw = text_w(f_norm, label);
    draw_text(f_norm, label, x + (w - tw) / 2, y + 6, primary ? C_BTNT : C_TEXT, 0);
}

static void draw_screen(State *st) {
    set_color(C_BG);
    SDL_RenderClear(ren);

    /* barra in alto (nel tema Cartone: striscia di cartone con la linea tratteggiata da strappare) */
    SDL_Color hd = theme >= 2 ? RGB(96, 72, 46) : C_DIM;
    if (theme >= 2) { fill(0, 0, W, 40, C_BAR); dash_h(6, 41, W - 12, RGB(150, 112, 70)); }
    draw_text(f_small, STORE_NAME, 16, 12, hd, 0);
    int tw = text_w(f_med, L(T_LIST_TITLE));
    draw_text(f_med, L(T_LIST_TITLE), (W - tw) / 2, 9, C_TEXT, 0);
    char cnt[32];
    snprintf(cnt, sizeof cnt, L(T_APPS_N), napp);
    draw_text(f_small, cnt, W - 16, 12, hd, 1);

    /* lista */
    for (int r = 0; r < VISIBLE && st->top + r < napp; r++) {
        int i = st->top + r, y = LIST_Y + r * ROW_H;
        App *a = &apps[i];
        if (theme >= 2 && i != st->sel) dash_h(LIST_X + 4, y + ROW_H - 3, LIST_W - 8, RGB(214, 192, 158));
        if (i == st->sel) {
            fill(LIST_X, y, LIST_W, ROW_H - 4, C_SEL);
            frame(LIST_X, y, LIST_W, ROW_H - 4, st->focus == 0 ? C_SELB : C_BORDER);
        }
        if (a->installed[0]) fill(LIST_X + 8, y + 11, 8, 8, strcmp(a->status, "update") == 0 ? C_GOLD : C_GREEN);
        char nm[80];
        snprintf(nm, sizeof nm, "%s", a->name);
        fit(f_norm, nm, LIST_W - 32);   /* il nome e' sempre intero (se ci sta) */
        draw_text(f_norm, nm, LIST_X + 24, y + 6, C_TEXT, 0);
        /* la versione prende lo spazio che resta: se non ci sta si toglie il suffisso (dopo l'ultimo '-' o '+'), se ancora non ci sta non si mostra (c'e' nel dettaglio) */
        char vb[40];
        snprintf(vb, sizeof vb, "%s", a->version);
        int vroom = LIST_W - 24 - text_w(f_norm, nm) - 16;
        if (text_w(f_small, vb) > vroom && strlen(vb) > 5 && vb[0] == '2' && vb[1] == '0' && isdigit((unsigned char)vb[2]) && isdigit((unsigned char)vb[3]) && vb[4] == '.')
            memmove(vb, vb + 2, strlen(vb + 2) + 1);   /* versione a data: 2026.12.16-80 -> 26.12.16-80 */
        if (text_w(f_small, vb) > vroom) {
            char *cut = strrchr(vb, '-');
            if (!cut) cut = strrchr(vb, '+');
            if (cut && cut != vb) *cut = 0;
        }
        if (text_w(f_small, vb) <= vroom) draw_text(f_small, vb, LIST_X + LIST_W - 8, y + 9, C_DIM, 1);
    }
    if (st->top > 0) draw_text(f_small, "^", LIST_X + LIST_W / 2, LIST_Y - 16, C_DIM, 0);
    if (st->top + VISIBLE < napp) draw_text(f_small, "v", LIST_X + LIST_W / 2, LIST_Y + VISIBLE * ROW_H - 2, C_DIM, 0);

    /* scheda */
    fill(CARD_X, CARD_Y, CARD_W, CARD_H, C_CARD);
    frame(CARD_X, CARD_Y, CARD_W, CARD_H, C_BORDER);
    if (napp > 0) {
        App *a = &apps[st->sel];
        int ix = CARD_X + 14, iy = CARD_Y + 14;
        SDL_Texture *t = icon_of(a);
        SDL_Rect ir = {ix, iy, 128, 128};
        if (t) {
            SDL_RenderCopy(ren, t, NULL, &ir);
        } else {
            fill(ix, iy, 128, 128, C_BTN);
            char ch[2] = {a->name[0], 0};
            int cw = text_w(f_big, ch);
            draw_text(f_big, ch, ix + (128 - cw) / 2, iy + 44, C_BTNT, 0);
        }
        int tx = ix + 128 + 16, ty = iy + 2, maxw = CARD_X + CARD_W - 14 - tx;
        char nm[80];
        snprintf(nm, sizeof nm, "%s", a->name);
        fit(f_big, nm, maxw);
        draw_text(f_big, nm, tx, ty, C_TEXT, 0);
        draw_text(f_small, strcmp(a->type, "ports") == 0 ? L(T_PORT) : strcmp(a->type, "tools") == 0 ? L(T_TOOL) : L(T_APP), tx, ty + 32, C_DIM, 0);
        char v[96];
        int yy = ty + 58;
        draw_text(f_small, L(T_VERSION), tx, yy, C_DIM, 0);
        snprintf(v, sizeof v, "%s", a->version);
        fit(f_norm, v, maxw - 92);
        draw_text(f_norm, v, tx + 92, yy - 2, C_TEXT, 0);
        yy += 22;
        draw_text(f_small, L(T_DEVELOPER), tx, yy, C_DIM, 0);
        snprintf(v, sizeof v, "%s", a->author);
        fit(f_norm, v, maxw - 92);
        draw_text(f_norm, v, tx + 92, yy - 2, C_TEXT, 0);
        yy += 22;
        draw_text(f_small, L(T_STATE), tx, yy, C_DIM, 0);
        if (!a->installed[0]) snprintf(v, sizeof v, "%s", L(T_NOT_INST));
        else if (strcmp(a->status, "update") == 0) snprintf(v, sizeof v, "%s", L(T_UPD_NOW));
        else snprintf(v, sizeof v, "%s", L(T_INST));
        fit(f_norm, v, maxw - 92);
        draw_text(f_norm, v, tx + 92, yy - 2, !a->installed[0] ? C_TEXT : strcmp(a->status, "update") == 0 ? C_GOLD : C_GREEN, 0);
        if (a->license[0]) {
            yy += 22;
            draw_text(f_small, L(T_LICENSE), tx, yy, C_DIM, 0);
            snprintf(v, sizeof v, "%s", a->license);
            fit(f_norm, v, maxw - 92);
            draw_text(f_norm, v, tx + 92, yy - 2, C_TEXT, 0);
        }
        if (a->downloads >= 0) {   /* download dei file su GitHub (di tutti, non solo dello store) */
            yy += 22;
            draw_text(f_small, L(T_DOWNLOADS), tx, yy, C_DIM, 0);
            snprintf(v, sizeof v, "%ld", a->downloads);
            draw_text(f_norm, v, tx + 92, yy - 2, C_TEXT, 0);
        }
        if (a->tested[0]) {   /* etichette dei sistemi su cui l'abbiamo provata: ZyperOS lime, dArkOS viola */
            yy += 24;
            draw_text(f_small, L(T_TESTED), tx, yy + 2, C_DIM, 0);
            int cx = tx + 92;
            static const char *const sys[2] = {"zyperos", "darkos"};
            for (int i = 0; i < 2; i++) {
                if (!in_list(a->tested, sys[i])) continue;
                SDL_Color bg = i == 0 ? RGB(190, 242, 60) : RGB(128, 90, 213), fg = i == 0 ? RGB(17, 19, 16) : RGB(255, 255, 255);
                int tw = text_w(f_small, env_label(sys[i]));
                fill(cx, yy, tw + 14, 18, bg);
                draw_text(f_small, env_label(sys[i]), cx + 7, yy + 1, fg, 0);
                cx += tw + 22;
            }
        }
        int dy = iy + 128 + 22;   /* la descrizione sta sotto l'ultima riga delle informazioni */
        if (yy + 28 > dy) dy = yy + 28;
        draw_wrapped(f_norm, lang && a->desc_it[0] ? a->desc_it : a->desc, CARD_X + 14, dy, CARD_W - 28, 7, C_TEXT);

        /* pulsanti, da sinistra: Avvia, azione principale, Rimuovi */
        int kinds[3], n = buttons(a, kinds);
        int bx = CARD_X + CARD_W - 14, by = CARD_Y + CARD_H - 44;
        for (int i = n - 1; i >= 0; i--) {
            int w = kinds[i] == BTN_PRIMARY ? 120 : 100;
            bx -= w;
            const char *lb = kinds[i] == BTN_PRIMARY ? primary_label(a) : kinds[i] == BTN_REMOVE ? L(T_REMOVE) : L(T_LAUNCH);
            draw_button(bx, by, w, lb, kinds[i] == BTN_PRIMARY, st->focus == 1 && st->btn == i);
            bx -= 8;
        }
    } else {
        draw_text(f_norm, L(T_NOAPPS), CARD_X + 14, CARD_Y + 14, C_TEXT, 0);
    }

    /* barra dei tasti */
    fill(0, H - 28, W, 28, C_BAR);
    if (theme >= 2) dash_h(6, H - 30, W - 12, RGB(150, 112, 70));
    draw_text(f_small, st->focus == 0 ? L(T_HINT_LIST) : L(T_HINT_BTN),
              14, H - 22, hd, 0);
}

static void draw_modal(const char *l1, const char *l2) {
    int w = 420, h = 110, x = (W - w) / 2, y = (H - h) / 2;
    fill(x - 3, y - 3, w + 6, h + 6, C_BORDER);
    fill(x, y, w, h, C_CARD);
    char a[160], b[160];
    snprintf(a, sizeof a, "%s", l1);
    snprintf(b, sizeof b, "%s", l2 ? l2 : "");
    fit(f_med, a, w - 30);
    fit(f_norm, b, w - 30);
    draw_text(f_med, a, x + 16, y + 20, C_TEXT, 0);
    draw_text(f_norm, b, x + 16, y + 56, C_DIM, 0);
}


static void present(void) { SDL_RenderPresent(ren); }

static void draw_progress(const char *title, int pct, const char *text) {
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    draw_screen(g_st);
    int w = 420, h = 120, x = (W - w) / 2, y = (H - h) / 2;
    fill(x - 3, y - 3, w + 6, h + 6, C_BORDER);
    fill(x, y, w, h, C_CARD);
    char a[160], b[160];
    snprintf(a, sizeof a, "%s", title);
    snprintf(b, sizeof b, "%s", text);
    fit(f_med, a, w - 30);
    fit(f_small, b, w - 30);
    draw_text(f_med, a, x + 16, y + 14, C_TEXT, 0);
    fill(x + 16, y + 50, w - 32, 20, C_BG);
    frame(x + 16, y + 50, w - 32, 20, C_SELB);
    fill(x + 18, y + 52, (w - 36) * pct / 100, 16, C_GREEN);
    draw_text(f_small, b, x + 16, y + 82, C_DIM, 0);
    char pc[8];
    snprintf(pc, sizeof pc, "%d%%", pct);
    draw_text(f_small, pc, x + w - 16, y + 82, C_TEXT, 1);
    if (g_cancel_hint && pct < CANCEL_UNTIL) draw_text(f_small, L(T_CANCEL), x + w - 16, y + 20, C_DIM, 1);
    present();
}

static int once = 0; /* prove: le schermate si disegnano una volta e tornano (R36S_UI_OPEN) */

static void wait_ok(void) {
    if (once) return;
    SDL_Event e;
    for (;;) {
        if (!SDL_WaitEvent(&e)) return;
        if (e.type == SDL_QUIT) exit(changed ? 77 : 0);
        if (e.type == SDL_KEYDOWN && !e.key.repeat &&
            (e.key.keysym.sym == SDLK_RETURN || e.key.keysym.sym == SDLK_KP_ENTER || e.key.keysym.sym == SDLK_ESCAPE))
            return;
    }
}

/* ---------- azioni ---------- */

/* chiede conferma: A/Invio = si', B/Esc = no */
static int confirm(State *st, const char *l1, const char *l2) {
    draw_screen(st);
    draw_modal(l1, l2);
    draw_text(f_small, L(T_YESNO), (W - 420) / 2 + 16, (H - 110) / 2 + 84, C_GOLD, 0);
    present();
    if (once) return 0;
    SDL_Event e;
    for (;;) {
        if (!SDL_WaitEvent(&e)) return 0;
        if (e.type == SDL_QUIT) exit(changed ? 77 : 0);
        if (e.type == SDL_KEYDOWN && !e.key.repeat) {
            if (e.key.keysym.sym == SDLK_RETURN || e.key.keysym.sym == SDLK_KP_ENTER) return 1;
            if (e.key.keysym.sym == SDLK_ESCAPE) return 0;
        }
    }
}

static void do_action(State *st, int remove_it) {
    App *a = &apps[st->sel];
    char id[48], name[64], args[128], out[512];
    snprintf(id, sizeof id, "%s", a->id);
    snprintf(name, sizeof name, "%s", a->name);
    snprintf(args, sizeof args, "%s %s", remove_it ? "remove" : "install", id);

    if (!remove_it) {   /* avviso se l'app non e' stata provata su questo sistema, blocco se sappiamo che non va */
        char t1[96];
        if (in_list(a->broken, cur_env())) {
            snprintf(t1, sizeof t1, L(T_BROKEN), env_label(cur_env()));
            draw_screen(st);
            draw_modal(t1, L(T_BROKEN2));
            present();
            wait_ok();
            return;
        }
        if (a->tested[0] && !in_list(a->tested, cur_env())) {
            snprintf(t1, sizeof t1, L(T_Q_UNTESTED), env_label(cur_env()));
            if (!confirm(st, t1, L(T_Q_UNTESTED2))) return;
        }
    }
    char q[160];
    snprintf(q, sizeof q, remove_it ? L(T_Q_REMOVE) : strcmp(apps[st->sel].status, "update") == 0 ? L(T_Q_UPDATE) : L(T_Q_INSTALL), name);
    char vv[96];
    int upd = !remove_it && strcmp(a->status, "update") == 0;
    snprintf(vv, sizeof vv, "%s  ->  %s", a->installed, a->version);   // aggiornamento: dalla versione installata alla nuova
    if (!confirm(st, q, remove_it ? L(T_FILES_DEL) : upd ? vv : strcmp(apps[st->sel].type, "ports") == 0 ? L(T_IN_PORTS) : strcmp(apps[st->sel].type, "tools") == 0 ? L(T_IN_TOOLS) : L(T_IN_ES))) return;
    g_st = st;
    draw_progress(remove_it ? L(T_REMOVING) : L(T_INSTALLING), 0, name);
    int rc = run_client_c(args, out, sizeof out, remove_it ? L(T_REMOVING) : L(T_INSTALLING), !remove_it);
    if (!remove_it && rc == 5 && !strncmp(out, "COMPAT:", 7)) {   /* il controllo di compatibilita' ha trovato problemi: si chiede */
        char why[512];
        snprintf(why, sizeof why, "%s", out + 7);
        if (confirm(st, L(T_Q_COMPAT), why)) {
            snprintf(args, sizeof args, "install %s force", id);
            draw_progress(L(T_INSTALLING), 0, name);
            rc = run_client_c(args, out, sizeof out, L(T_INSTALLING), 1);
        } else {
            draw_screen(st);
            present();
            st->focus = 0;
            return;
        }
    }

    load_apps();
    for (int i = 0; i < napp; i++)
        if (strcmp(apps[i].id, id) == 0) st->sel = i;
    if (rc == RUN_CANCELLED) {  /* annullato con B: si torna alla lista, niente da dire */
        draw_screen(st);
        present();
        st->focus = 0;
        return;
    } else if (rc == 0) {
        changed = 1;
        draw_screen(st);
        draw_modal(remove_it ? L(T_REMOVED_OK) : L(T_INSTALLED_OK), remove_it ? name : L(T_SEE_ES));
    } else {
        draw_screen(st);
        draw_modal(L(T_WRONG), out[0] ? out : L(T_CHECK_NET));
    }
    present();
    wait_ok();
    st->focus = 0;
}

static void panel(int x, int y, int w, int h, const char *title) {
    fill(x - 3, y - 3, w + 6, h + 6, C_BORDER);
    fill(x, y, w, h, C_CARD);
    draw_text(f_med, title, x + 16, y + 12, C_TEXT, 0);
    fill(x + 16, y + 40, w - 32, 1, C_BORDER);
}

static void about(State *st) {
    char l[4][200];
    snprintf(l[0], sizeof l[0], L(T_ABOUT_VER), store_version);
    snprintf(l[1], sizeof l[1], "%s", L(T_ABOUT_DESC));
    char kind[64] = "";
    {   /* la provenienza la scrive il client quando carica il catalogo: nessuna nuova richiesta di rete aprendo Informazioni */
        char sp[PATH_MAX + 64];
        const char *rt = getenv("R36S_ROOT"), *hm = getenv("HOME");
        snprintf(sp, sizeof sp, "%s/.r36s-store-cache/source.txt", rt && *rt ? rt : hm ? hm : "");
        FILE *sf = fopen(sp, "r");
        if (sf) { if (fgets(kind, sizeof kind, sf)) kind[strcspn(kind, "\r\n")] = 0; fclose(sf); }
        else run_client("source", kind, sizeof kind, "");
    }
    snprintf(l[2], sizeof l[2], L(T_ABOUT_CAT), !strcmp(kind, "online") ? L(T_SRC_ONLINE) : !strcmp(kind, "cache") ? L(T_SRC_CACHE) : L(T_ABOUT_BUILTIN));
    snprintf(l[3], sizeof l[3], L(T_ABOUT_APPS), napp);
    draw_screen(st);
    int w = 500, h = 200, x = (W - w) / 2, y = (H - h) / 2;
    panel(x, y, w, h, L(T_ABOUT));
    for (int i = 0; i < 4; i++) {
        fit(f_norm, l[i], w - 32);
        draw_text(f_norm, l[i], x + 16, y + 54 + i * 28, i == 0 ? C_SELB : C_TEXT, 0);
    }
    present();
    wait_ok();
}

/* voce "R36S Store" nel menu Ports (la scrive il client) */
static int ports_cache = -1;
static int ports_on(void) {
    if (ports_cache < 0) {
        char o[64] = "";
        run_client("ports", o, sizeof o, "");
        ports_cache = !strncmp(o, "OK:yes", 6);
    }
    return ports_cache;
}

static void set_ports(int on) {
    char o[200] = "";
    if (run_client(on ? "ports on" : "ports off", o, sizeof o, "") == 0) { changed = 1; ports_cache = on; } /* ES va riavviato all'uscita */
}

static void store_update(State *st) {
    char out[512];
    g_st = st;
    draw_progress(L(T_CHECKING), 0, "");
    int rc = run_client("store-update", out, sizeof out, L(T_CHECKING));
    draw_screen(st);
    if (rc == 0 && !strncmp(out, "OK:UPDATED", 10)) {
        char m[160];
        snprintf(m, sizeof m, L(T_UPDATED), out[10] ? out + 11 : "");
        draw_modal(L(T_STORE_UPD), m);
    } else if (rc == 0) {
        draw_modal(L(T_STORE_UPD), L(T_UPTODATE));
    } else {
        draw_modal(L(T_WRONG), out[0] ? out : L(T_CHECK_NET));
    }
    present();
    wait_ok();
}

static const char *icon_name(void) {
    static const char *const n[3][2] = {{"Cardboard", "Cartone"}, {"White bag", "Busta bianca"}, {"Accent bag", "Busta accent"}};
    return n[icon_style][lang];
}

/* ridisegna l'icona nello scaffale Ports (accent di ZyperOS, variante scelta) e ricarica l'anteprima */
static void icon_apply(void) {
    char cmd[PATH_MAX + 128], gen[PATH_MAX];
    snprintf(gen, sizeof gen, "%s", client);
    char *sl = strrchr(gen, '/');
    snprintf(sl ? sl + 1 : gen, 32, "make_icon.py");
    snprintf(cmd, sizeof cmd, "python3 '%s' '%s' auto %s >/dev/null 2>&1", gen, ZY_ICON, ICON_MODE[icon_style]);
    if (system(cmd) != 0) return;
    if (icon_tex) { SDL_DestroyTexture(icon_tex); icon_tex = NULL; }
    SDL_Surface *sf = IMG_Load(ZY_ICON);
    if (sf) { icon_tex = SDL_CreateTextureFromSurface(ren, sf); SDL_FreeSurface(sf); }
}

/* schermata Impostazioni: lingua, tema, aggiorna lo store, informazioni */
static void settings(State *st) {
    int sel = 0;
    for (;;) {
        draw_screen(st);
        int w = 470, h = 302, x = (W - w) / 2, y = (H - h) / 2;
        panel(x, y, w, h, L(T_SETTINGS));
        const char *label[5] = {L(T_LANGUAGE), L(T_THEME), L(T_PORTS_ROW), L(T_STORE_UPD), L(T_ABOUT)};
        const char *val[5] = {lang ? "Italiano" : "English", theme == 3 ? L(T_THEME_CARD2) : theme == 2 ? L(T_THEME_CARD) : theme ? L(T_THEME_NEON) : L(T_THEME_TEAL), zy_env ? icon_name() : ports_on() ? L(T_YES) : L(T_NO), ">", ">"};
        if (zy_env && !icon_tex) icon_apply();
        for (int i = 0; i < 5; i++) {
            int ry = y + 52 + i * 40;
            if (i == sel) {
                fill(x + 12, ry, w - 24, 34, C_SEL);
                frame(x + 12, ry, w - 24, 34, C_SELB);
            }
            draw_text(f_norm, label[i], x + 24, ry + 8, C_TEXT, 0);
            draw_text(f_norm, val[i], x + w - 24, ry + 8, i < 3 ? C_SELB : C_DIM, 1);
            if (i == 2 && zy_env && icon_tex) {
                SDL_Rect d = {x + w - 24 - text_w(f_norm, val[i]) - 34, ry + 1, 32, 32};
                SDL_RenderCopy(ren, icon_tex, NULL, &d);
            }
        }
        draw_text(f_small, L(T_HINT_SET), x + 16, y + h - 26, C_DIM, 0);
        present();
        if (once) return;
        SDL_Event e;
        if (!SDL_WaitEvent(&e)) return;
        if (e.type == SDL_QUIT) exit(changed ? 77 : 0);
        if (e.type != SDL_KEYDOWN) continue;
        SDL_Keycode k = e.key.keysym.sym;
        int act = (k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_LEFT || k == SDLK_RIGHT) && !e.key.repeat;
        if ((k == SDLK_ESCAPE || k == SDLK_F1) && !e.key.repeat) return;
        if (k == SDLK_UP && sel > 0) sel--;
        else if (k == SDLK_DOWN && sel < 4) sel++;
        else if (act && sel == 0) {
            lang = !lang;
            save_cfg();
            /* riscrive le descrizioni delle app installate nelle liste di ES; se cambia qualcosa ES va riavviato all'uscita */
            char o[128] = "";
            int n = 0;
            if (!zy_env && run_client("relang", o, sizeof o, "") == 0 && sscanf(o, "OK:RELANG %d", &n) == 1 && n > 0) changed = 1;   /* ZyperOS non ha le liste di ES */
            /* la lista non si rilegge: le descrizioni nelle due lingue ci sono gia' */
        }
        else if (act && sel == 1) { { int n = zy_env ? 4 : 3; apply_theme((theme + (k == SDLK_LEFT ? n - 1 : 1)) % n); } save_cfg(); }
        else if (act && sel == 2 && zy_env) {
            icon_style = (icon_style + (k == SDLK_LEFT ? 2 : 1)) % 3;
            save_cfg();
            icon_apply();
        }
        else if (act && sel == 2) { set_ports(!ports_on()); }
        else if (act && sel == 3 && (k == SDLK_RETURN || k == SDLK_KP_ENTER)) { store_update(st); }
        else if (act && sel == 4 && (k == SDLK_RETURN || k == SDLK_KP_ENTER)) { about(st); }
    }
}

static void clamp(State *st) {
    if (st->sel < 0) st->sel = 0;
    if (st->sel >= napp) st->sel = napp - 1;
    if (st->sel < 0) st->sel = 0;
    if (st->sel < st->top) st->top = st->sel;
    if (st->sel >= st->top + VISIBLE) st->top = st->sel - VISIBLE + 1;
}

static TTF_Font *open_font(int size) {
    const char *cand[] = {getenv("R36S_FONT"),
                          "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
                          "/System/Library/Fonts/Supplemental/Arial.ttf",
                          "/System/Library/Fonts/Helvetica.ttc",
                          "/Library/Fonts/Arial.ttf"};
    for (size_t i = 0; i < sizeof cand / sizeof *cand; i++) {
        if (!cand[i] || !*cand[i]) continue;
        TTF_Font *f = TTF_OpenFont(cand[i], size);
        if (f) return f;
    }
    return NULL;
}

static volatile int crash_stage = 0;   /* 0 avvio, 1 caricamento, 2 interfaccia in uso */
/* se il programma cade, una riga in stderr (-> ui.log) dice quale segnale e a che punto; poi launcher.sh scrive crash.log */
static void on_crash(int sig) {
    char m[64];
    int n = snprintf(m, sizeof m, "crash: signal %d, page %d\n", sig, crash_stage);
    if (n > 0) { ssize_t r = write(2, m, (size_t)n); (void)r; }
    _exit(128 + sig);
}

int main(int argc, char **argv) {
    (void)argc;
    signal(SIGSEGV, on_crash); signal(SIGBUS, on_crash); signal(SIGFPE, on_crash); signal(SIGABRT, on_crash); signal(SIGILL, on_crash);
    const char *envc = getenv("R36S_CLIENT");
    if (envc && *envc) {
        snprintf(client, sizeof client, "%s", envc);
    } else {
        char self[PATH_MAX];
        if (!realpath(argv[0], self)) snprintf(self, sizeof self, "%s", argv[0]);
        snprintf(client, sizeof client, "%s/r36s-store.py", dirname(self));
    }

    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 3;
    }
    if (pad_init() < 0) { fprintf(stderr, "pad: nessun controller\n"); SDL_Quit(); return 4; }   /* 4: il launcher ripiega su gptokeyb */
    if (TTF_Init() != 0) return 3;
    IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG);
    const char *shot = getenv("R36S_UI_SHOT");
    SDL_Surface *shot_surf = NULL;
    SDL_Window *win = NULL;
    if (shot) {
        /* prova senza schermo: renderer software che disegna su una superficie (la lettura dei pixel dal
         * renderer della SDL della console va in crash). */
        shot_surf = SDL_CreateRGBSurfaceWithFormat(0, W, H, 32, SDL_PIXELFORMAT_ARGB8888);
        ren = shot_surf ? SDL_CreateSoftwareRenderer(shot_surf) : NULL;
        if (!ren) return 3;
    } else {
        Uint32 wf = 0;
#ifndef __APPLE__
        wf = SDL_WINDOW_FULLSCREEN_DESKTOP;
#endif
        win = SDL_CreateWindow(STORE_NAME, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, W, H, wf);
        if (!win) {
            fprintf(stderr, "SDL_CreateWindow: %s\n", SDL_GetError());
            return 3;
        }
        ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
        if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
        if (!ren) return 3;
    }
    SDL_RenderSetLogicalSize(ren, W, H);
    SDL_ShowCursor(SDL_DISABLE);

    f_small = open_font(12);
    f_norm = open_font(14);
    f_med = open_font(16);
    f_big = open_font(24);
    if (!f_small || !f_norm || !f_med || !f_big) {
        fprintf(stderr, "font non trovato (usa R36S_FONT)\n");
        return 3;
    }

    zy_texts();
    load_cfg();
    crash_stage = 1;
    {   /* R36S_UI_NOTICE: solo un messaggio per 5 s (il launcher lo usa dove non c'e' terminale), poi esce */
        const char *nt = getenv("R36S_UI_NOTICE");
        if (nt && *nt) {
            Uint32 t0 = SDL_GetTicks();
            while (SDL_GetTicks() - t0 < 5000) { SDL_PumpEvents(); splash(nt); SDL_Delay(100); }
            return 0;
        }
    }
    {   /* versione dello store (file accanto al client) */
        char vp[PATH_MAX + 32];
        snprintf(vp, sizeof vp, "%s", client);
        char *sl = strrchr(vp, '/');
        snprintf(sl ? sl + 1 : vp, 32, "store-version.txt");
        FILE *vf = fopen(vp, "r");
        if (vf) {
            if (fgets(store_version, sizeof store_version, vf)) store_version[strcspn(store_version, "\r\n")] = 0;
            fclose(vf);
        }
    }
    Uint32 t_splash = SDL_GetTicks();
    splash(L(T_LOADING));
    load_apps();
    if (!getenv("R36S_UI_SHOT") && !getenv("R36S_UI_KEYS")) {
        /* con KMS a doppio buffer un solo frame puo' non arrivare a video (e il buffer dopo il flip e' indefinito):
         * si ridisegna il logo intero ogni 60 ms fino a 1,6 s */
        while (SDL_GetTicks() - t_splash < 1600) {
            SDL_PumpEvents();
            splash(L(T_LOADING));
            SDL_Delay(60);
        }
    }
    fprintf(stderr, "splash: logo %s, %u ms, driver %s\n", splash_ok ? "caricato" : "NON caricato", SDL_GetTicks() - t_splash, SDL_GetCurrentVideoDriver());
    State st = {0, 0, 0, 0};
    const char *e;
    if ((e = getenv("R36S_UI_SELECT"))) st.sel = atoi(e);
    if ((e = getenv("R36S_UI_FOCUS"))) st.focus = atoi(e);
    clamp(&st);

    if (shot) { /* prova: una schermata su file e basta */
        const char *open_ = getenv("R36S_UI_OPEN");
        once = open_ != NULL;
        if (getenv("R36S_UI_SPLASH")) splash(getenv("R36S_UI_SPLASH")[0] == '2' ? L(T_BYE) : L(T_LOADING));
        else if (open_ && !strcmp(open_, "settings")) settings(&st);
        else if (open_ && !strcmp(open_, "about")) about(&st);
        else if (open_ && !strcmp(open_, "confirm")) confirm(&st, "Install OpenHomeNX?", "You will find it in Ports");
        else draw_screen(&st);
        SDL_RenderPresent(ren);
        SDL_SaveBMP(shot_surf, shot);
        return 0;
    }

    /* prove: R36S_UI_KEYS="down,enter,enter,esc" inserisce questi tasti nella coda eventi */
    const char *keys = getenv("R36S_UI_KEYS");
    if (keys) {
        char buf[256];
        snprintf(buf, sizeof buf, "%s", keys);
        for (char *tok = strtok(buf, ","); tok; tok = strtok(NULL, ",")) {
            SDL_Keycode kc = !strcmp(tok, "up") ? SDLK_UP : !strcmp(tok, "down") ? SDLK_DOWN :
                             !strcmp(tok, "left") ? SDLK_LEFT : !strcmp(tok, "right") ? SDLK_RIGHT :
                             !strcmp(tok, "enter") ? SDLK_RETURN : !strcmp(tok, "f1") ? SDLK_F1 : SDLK_ESCAPE;
            SDL_Event pe;
            SDL_zero(pe);
            pe.type = SDL_KEYDOWN;
            pe.key.keysym.sym = kc;
            SDL_PushEvent(&pe);
        }
    }
    crash_stage = 2;
    if (!getenv("R36S_UI_KEYS")) {
        char o[200] = "", m[128];
        /* nuova versione dello store? (controllo veloce, 3 s al massimo) */
        if (run_client("store-check", o, sizeof o, "") == 0 && !strncmp(o, "OK:NEW ", 7)) {
            snprintf(m, sizeof m, L(T_Q_NEWSTORE1), o + 7);
            if (confirm(&st, m, L(T_Q_NEWSTORE2))) {
                store_update(&st);
                exit(changed ? 77 : 0);
            }
        }
        /* prima volta: mettere lo store anche in Ports? */
        o[0] = 0;
        if (run_client("ports", o, sizeof o, "") == 0 && !strncmp(o, "OK:ask", 6)) {
            if (confirm(&st, L(T_Q_PORTS1), L(T_Q_PORTS2))) set_ports(1);
            else run_client("ports no", o, sizeof o, "");
        }
    }
    int run = 1, launching = 0;
    while (run) {
        draw_screen(&st);
        present();
        SDL_Event ev;
        if (!SDL_WaitEvent(&ev)) break;
        do {
            if (ev.type == SDL_QUIT) {
                run = 0;
            } else if (ev.type == SDL_KEYDOWN) {
                SDL_Keycode k = ev.key.keysym.sym;
                int enter = k == SDLK_RETURN || k == SDLK_KP_ENTER;
                if (st.focus == 0) {
                    if (k == SDLK_UP) st.sel--;
                    else if (k == SDLK_DOWN) st.sel++;
                    else if (k == SDLK_PAGEUP) st.sel -= VISIBLE;
                    else if (k == SDLK_PAGEDOWN) st.sel += VISIBLE;
                    else if (k == SDLK_F1 && !ev.key.repeat) settings(&st); /* Start: il launcher lo mappa su F1 */
                    else if (k == SDLK_RIGHT && napp > 0) { st.focus = 1; st.btn = primary_index(&apps[st.sel]); }
                    else if (enter && napp > 0 && !ev.key.repeat) do_action(&st, 0);
                    else if (k == SDLK_ESCAPE && !ev.key.repeat) run = 0;
                } else {
                    int kinds[3], n = buttons(&apps[st.sel], kinds);
                    if (k == SDLK_F1 && !ev.key.repeat) settings(&st);
                    else if (k == SDLK_LEFT) { if (st.btn > 0) st.btn--; else st.focus = 0; }
                    else if (k == SDLK_RIGHT) { if (st.btn < n - 1) st.btn++; }
                    else if (k == SDLK_ESCAPE && !ev.key.repeat) st.focus = 0;
                    else if (enter && !ev.key.repeat) {
                        int kd = kinds[st.btn];
                        if (kd == BTN_LAUNCH) {
                            /* il launcher dello store avvia l'app dopo aver chiuso la grafica */
                            const char *lf = getenv("R36S_LAUNCH_FILE");
                            FILE *o = fopen(lf && *lf ? lf : "/tmp/r36s-store-launch", "w");
                            if (o) {
                                fprintf(o, "%s\n%d\n", apps[st.sel].launch, changed);
                                fclose(o);
                                run = 0;
                                launching = 1;
                            }
                        } else do_action(&st, kd == BTN_REMOVE);
                    }
                }
                clamp(&st);
            }
        } while (run && SDL_PollEvent(&ev));
    }

    if (!getenv("R36S_UI_SHOT") && !getenv("R36S_UI_KEYS")) {
        /* il logo anche in uscita, col messaggio giusto (copre il momento prima del riavvio di EmulationStation) */
        const char *m = launching ? L(T_LAUNCHING) : changed ? L(T_REFRESHING) : L(T_BYE);
        Uint32 t1 = SDL_GetTicks();
        while (SDL_GetTicks() - t1 < 1000) {
            SDL_PumpEvents();
            splash(m);
            SDL_Delay(60);
        }
    }
    for (int i = 0; i < napp; i++)
        if (apps[i].tex) SDL_DestroyTexture(apps[i].tex);
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    TTF_Quit();
    IMG_Quit();
    SDL_Quit();
    return launching ? 78 : changed ? 77 : 0;
}
