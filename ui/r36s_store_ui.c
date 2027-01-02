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
#include <math.h>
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

/* tela logica: 640x480 (4:3: R36S, Brick). Nello stile nativo segue la forma dello schermo come ZyperOS (16:9 piu' larga, 1:1 piu' alta);
 * i due stili classici restano sempre 640x480 al centro, con le bande riempite del colore di fondo. W e H sono la tela in uso. */
static int W = 640, H = 480;
static int phys_w = 640, phys_h = 480;   /* misura vera dello schermo */
static int LW = 640, LH = 480;   /* la tela dello stile nativo per lo schermo di questa console */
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
#define LIGHT_THEME (theme == 2 || theme == 3)   /* temi chiari (Accent e Cartone); 0 verde acqua, 1 neon e 4 grafite sono scuri */
static int look = 0, look_round = 0, zy_look = 0;   /* stile: 0 lista ZyperOS nativa, 1 classico squadrato, 2 classico arrotondato (R36S_LOOK=zyperos|square|round); zy_look = stile nativo; look_round = angoli tondi nel classico */
static void apply_theme(int t);
static void round_fonts(void);
static void canvas_apply(void);
static void apply_look(int l) { look = l < 0 || l > 2 ? 1 : l; zy_look = look == 0; look_round = look == 2; canvas_apply(); round_fonts(); apply_theme(theme); }
#define RGB(r, g, b) ((SDL_Color){r, g, b, 255})

static SDL_Color accent = {172, 78, 46, 255};   /* accent del tema Cartone: terracotta; su ZyperOS quello scelto nel sistema (R36S_ACCENT=r,g,b) */
static SDL_Color mixc(SDL_Color a, SDL_Color b, int pct) {   /* pct% di b su a */
    return RGB((a.r * (100 - pct) + b.r * pct) / 100, (a.g * (100 - pct) + b.g * pct) / 100, (a.b * (100 - pct) + b.b * pct) / 100);
}

static void zy_theme(void);
static SDL_Color C_EDGE, C_BADGE, C_ONACC;
static void round_palette(void);
static void apply_theme(int t) {
    theme = t < 0 || t > 4 ? 1 : t;   /* 0 verde acqua, 1 neon, 2 cartone (accent del sistema), 3 cartone terracotta (solo ZyperOS), 4 grafite (neutro scuro) */
    if (LIGHT_THEME) {
        SDL_Color acc = theme == 3 ? RGB(172, 78, 46) : accent;   /* Cartone: chiaro, sfondo crema, toni di cartone e l'accent per selezione e pulsanti */
        SDL_Color card = RGB(252, 249, 242);
        C_BG = RGB(238, 229, 211); C_CARD = card; C_BORDER = RGB(190, 152, 104);
        C_SEL = mixc(card, acc, 45); C_SELB = mixc(acc, RGB(0, 0, 0), 38);
        C_TEXT = RGB(52, 40, 30); C_DIM = RGB(126, 106, 84); C_BAR = RGB(206, 168, 116);
        C_GOLD = RGB(176, 104, 24); C_GREEN = RGB(52, 128, 62); C_BTN = acc;
        C_BTNT = (acc.r * 299 + acc.g * 587 + acc.b * 114) / 1000 > 140 ? RGB(34, 28, 18) : RGB(252, 246, 236);
    } else if (theme == 4) {   /* Grafite: grigi senza colore, selezione e pulsanti quasi bianchi */
        C_BG = RGB(0x11, 0x13, 0x10); C_CARD = RGB(0x1d, 0x20, 0x1e); C_BORDER = RGB(0x3a, 0x3e, 0x3c); C_SEL = RGB(0x30, 0x34, 0x33);
        C_SELB = RGB(0x96, 0x99, 0x98); C_TEXT = RGB(0xe4, 0xe2, 0xd8); C_DIM = RGB(0x96, 0x99, 0x98); C_BAR = RGB(0x17, 0x19, 0x17);
        C_GOLD = RGB(255, 184, 77); C_GREEN = RGB(120, 214, 140); C_BTN = RGB(0xe4, 0xe2, 0xd8); C_BTNT = RGB(0x11, 0x13, 0x10);
    } else if (!theme) {
        C_BG = RGB(15, 90, 87); C_CARD = RGB(10, 63, 61); C_BORDER = RGB(45, 143, 137); C_SEL = RGB(27, 122, 118);
        C_SELB = RGB(127, 209, 203); C_TEXT = RGB(232, 244, 242); C_DIM = RGB(150, 190, 186); C_BAR = RGB(10, 63, 61);
        C_GOLD = RGB(240, 195, 106); C_GREEN = RGB(120, 214, 140); C_BTN = RGB(217, 234, 232); C_BTNT = RGB(10, 63, 61);
    } else {
        C_BG = RGB(6, 6, 18); C_CARD = RGB(16, 12, 42); C_BORDER = RGB(122, 70, 230); C_SEL = RGB(48, 28, 120);
        C_SELB = RGB(64, 208, 255); C_TEXT = RGB(238, 238, 255); C_DIM = RGB(150, 152, 204); C_BAR = RGB(10, 8, 30);
        C_GOLD = RGB(255, 140, 220); C_GREEN = RGB(84, 224, 255); C_BTN = RGB(230, 230, 255); C_BTNT = RGB(16, 12, 42);
    }
    zy_theme();
    if (look_round) round_palette();
}

/* ---------- lingua e impostazioni ---------- */

enum { T_TAGLINE, T_LOADING, T_WIFI, T_CAT_DL, T_CAT_UPD, T_CHK_UPD, T_SYNCING, T_SYNC, T_INSTALL, T_UPDATE, T_REINSTALL, T_LIST_TITLE, T_APPS_N, T_UPD_1, T_UPD_M, T_UPD_S, T_PORT, T_TOOL, T_APP,
       T_VERSION, T_DEVELOPER, T_STATE, T_NOT_INST, T_INST, T_UPD_NOW, T_LICENSE, T_DOWNLOADS, T_REMOVE, T_LAUNCH, T_NOAPPS,
       T_HINT_LIST, T_HINT_BTN, T_YESNO, T_Q_REMOVE, T_Q_INSTALL, T_Q_UPDATE, T_FILES_DEL, T_IN_PORTS, T_IN_TOOLS,
       T_IN_ES, T_REMOVING, T_INSTALLING, T_REMOVED_OK, T_INSTALLED_OK, T_SEE_ES, T_WRONG, T_CHECK_NET,
       T_SETTINGS, T_LANGUAGE, T_THEME, T_STORE_UPD, T_ABOUT, T_THEME_TEAL, T_THEME_NEON, T_THEME_CARD, T_THEME_CARD2, T_THEME_GRAF, T_HINT_SET,
       T_CHECKING, T_UPTODATE, T_UPDATED, T_ABOUT_VER, T_ABOUT_CAT, T_ABOUT_APPS, T_ABOUT_BUILTIN, T_ABOUT_DESC, T_BYE, T_REFRESHING, T_LAUNCHING, T_SRC_ONLINE, T_SRC_CACHE,
       T_PORTS_ROW, T_YES, T_NO, T_Q_PORTS1, T_Q_PORTS2, T_Q_NEWSTORE1, T_Q_NEWSTORE2, T_CANCEL, T_TESTED, T_Q_UNTESTED, T_Q_UNTESTED2, T_BROKEN, T_BROKEN2, T_Q_COMPAT,
       T_STYLE, T_STYLE_NATIVE, T_STYLE_SQUARE, T_STYLE_ROUND, T_UPDALL, T_Q_UPDALL, T_UPDALL_DESC, T_UPDATING_N, T_UPDALL_OK, T_UPDALL_FAIL,
       T_R_ACTION, T_R_CONFIRM, T_K_SCROLL, T_K_DETAILS, T_K_EXIT, T_K_BACK, T_K_SELECT, T_K_CHANGE, T_K_CANCEL, T_K_OK,
       T_COUNT };

static const char *STR[T_COUNT][2] = {
    [T_TAGLINE] = {"The handheld app store", "Lo store di app per console portatili"},
    [T_LOADING] = {"Loading the catalog...", "Carico il catalogo..."},
    [T_WIFI] = {"Connecting to Wi-Fi...", "Mi collego al Wi-Fi..."},
    [T_CAT_DL] = {"Downloading the catalog...", "Scarico il catalogo..."},
    [T_CAT_UPD] = {"Catalog updated", "Catalogo aggiornato"},
    [T_SYNCING] = {"Syncing the catalog...", "Sincronizzo il catalogo..."},
    [T_SYNC] = {"syncing...", "sync..."},
    [T_CHK_UPD] = {"Checking app updates...", "Controllo gli aggiornamenti..."},
    [T_INSTALL] = {"Install", "Installa"},
    [T_UPDATE] = {"Update", "Aggiorna"},
    [T_REINSTALL] = {"Reinstall", "Reinstalla"},
    [T_LIST_TITLE] = {"Available apps", "App disponibili"},
    [T_APPS_N] = {"%d apps", "%d app"},
    [T_UPD_1] = {"%d update", "%d aggiornamento"},
    [T_UPD_M] = {"%d updates", "%d aggiornamenti"},
    [T_UPD_S] = {"%d upd.", "%d agg."},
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
    [T_THEME_CARD] = {"Accent", "Accent"},
    [T_THEME_CARD2] = {"Cardboard terracotta", "Cartone terracotta"},
    [T_THEME_GRAF] = {"Grafite", "Grafite"},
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
    [T_STYLE] = {"Style", "Stile"},
    [T_STYLE_NATIVE] = {"ZyperOS list", "Lista ZyperOS"},
    [T_STYLE_SQUARE] = {"Classic square", "Classico squadrato"},
    [T_STYLE_ROUND] = {"Classic rounded", "Classico arrotondato"},
    [T_UPDALL] = {"Update all", "Aggiorna tutto"},
    [T_Q_UPDALL] = {"%d apps will be updated", "Si aggiornano %d app"},
    [T_UPDALL_DESC] = {"Updates: %s", "Aggiorna: %s"},
    [T_UPDATING_N] = {"Updating %d of %d", "Aggiorno %d di %d"},
    [T_UPDALL_OK] = {"%d apps updated", "%d app aggiornate"},
    [T_UPDALL_FAIL] = {"%d did not update", "%d non aggiornate"},
    [T_R_ACTION] = {"Action", "Azione"}, [T_R_CONFIRM] = {"Confirm", "Conferma"},
    [T_K_SCROLL] = {"Scroll", "Scorri"},
    [T_K_DETAILS] = {"Details", "Dettagli"},
    [T_K_EXIT] = {"Exit", "Esci"},
    [T_K_BACK] = {"Back", "Indietro"},
    [T_K_SELECT] = {"Select", "Scegli"},
    [T_K_CHANGE] = {"Change", "Cambia"},
    [T_K_CANCEL] = {"Cancel", "Annulla"},
    [T_K_OK] = {"OK", "OK"},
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
    int t = 1, lg = 0, has_theme = 0, lk = -1; /* tema predefinito: neon (su ZyperOS segue il tema del sistema: R36S_THEME_DEFAULT) */
    FILE *fp = fopen(cfg_file(f, sizeof f), "r");
    if (fp) {
        while (fgets(line, sizeof line, fp)) {
            if (!strncmp(line, "lang=it", 7)) lg = 1;
            if (!strncmp(line, "theme=0", 7)) { t = 0; has_theme = 1; }
            if (!strncmp(line, "theme=1", 7)) { t = 1; has_theme = 1; }
            if (!strncmp(line, "theme=2", 7)) { t = 2; has_theme = 1; }
            if (!strncmp(line, "theme=3", 7)) { t = 3; has_theme = 1; }
            if (!strncmp(line, "theme=4", 7)) { t = 4; has_theme = 1; }
            if (!strncmp(line, "look=native", 11)) lk = 0;
            if (!strncmp(line, "look=square", 11)) lk = 1;
            if (!strncmp(line, "look=round", 10)) lk = 2;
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
    if ((e = getenv("R36S_LOOK")) && *e) lk = !strcmp(e, "zyperos") || !strcmp(e, "native") ? 0 : !strncmp(e, "round", 5) ? 2 : 1;   /* l'ambiente vince sul file */
    if (lk < 0) lk = zy_env ? 0 : 1;   /* predefinito: lista nativa su ZyperOS, classico altrove */
    apply_look(lk);
    apply_theme(t);
}

static void save_cfg(void) {
    char f[PATH_MAX];
    FILE *fp = fopen(cfg_file(f, sizeof f), "w");
    if (fp) {
        fprintf(fp, "lang=%s\ntheme=%d\nicon=%s\nlook=%s\n", lang ? "it" : "en", theme, ICON_MODE[icon_style], look == 0 ? "native" : look == 2 ? "round" : "square");
        fclose(fp);
    }
}


/* ---------- utilita' ---------- */

static void set_color(SDL_Color c) { SDL_SetRenderDrawColor(ren, c.r, c.g, c.b, c.a); }

static void canvas_for(int w, int h) {   /* come canvas_for() del Toolbox */
    if (w < 1 || h < 1) { LW = 640; LH = 480; return; }
    if (w * 3 >= h * 4) { LH = 480; LW = (480 * w + h / 2) / h; if (LW < 640) LW = 640; }   /* piu' largo di 4:3 */
    else { LW = 640; LH = (640 * h + w / 2) / w; if (LH < 480) LH = 480; }   /* piu' stretto */
}
static void canvas_apply(void) {
    W = zy_look ? LW : 640; H = zy_look ? LH : 480;
    if (ren) SDL_RenderSetLogicalSize(ren, W, H);
}
static void clear_all(SDL_Color c) {   /* tutto lo schermo, bande comprese, del colore di fondo */
    SDL_RenderSetLogicalSize(ren, 0, 0);
    SDL_SetRenderDrawColor(ren, c.r, c.g, c.b, 255);
    SDL_RenderClear(ren);
    SDL_RenderSetLogicalSize(ren, W, H);
}
static void zrr(int x, int y, int w, int h, int rad, SDL_Color c, int a);
static void zring(int x, int y, int w, int h, int rad, SDL_Color c);
static void fill(int x, int y, int w, int h, SDL_Color c) {
    if (look_round && w >= 10 && h >= 10 && w < W) { zrr(x, y, w, h, 8, c, c.a); return; }   /* classico arrotondato (la barra a tutta larghezza resta dritta) */
    SDL_Rect r = {x, y, w, h};
    set_color(c);
    SDL_RenderFillRect(ren, &r);
}

static void frame(int x, int y, int w, int h, SDL_Color c) {
    if (look_round && w >= 10 && h >= 10 && w < W) { zring(x, y, w, h, 8, c); return; }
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
static const char *g_startmsg = NULL;   /* messaggio della schermata di avvio (stesso per tutta la durata) */
static int splash_bar = 0;   /* 1: sotto il messaggio una barra che scorre (il catalogo si sta caricando) */

/* schermata di avvio e di uscita. dArkOS: sempre su nero, con il logo R36S (l'icona classica e' solo di dArkOS).
 * ZyperOS: l'icona scelta nelle impostazioni (la stessa dello scaffale Ports, busta nel colore giusto) sul colore del tema. */
static void splash(const char *msg) {
    int bag = zy_env && access(ZY_ICON, R_OK) == 0;
    SDL_Color bg = bag ? C_BG : RGB(0, 0, 0);
    SDL_Color c_tag = bag && LIGHT_THEME ? RGB(96, 72, 46) : RGB(150, 152, 204);
    SDL_Color c_msg = bag && LIGHT_THEME ? RGB(150, 112, 70) : RGB(122, 70, 230);
    SDL_Color c_name = bag ? C_TEXT : RGB(238, 238, 255);
    char path[PATH_MAX + 32];
    snprintf(path, sizeof path, "%s", client);
    char *sl = strrchr(path, '/');
    snprintf(sl ? sl + 1 : path, 32, "splash-logo.png");
    clear_all(bg);
    /* il logo si decodifica una volta sola: la schermata di avvio si ridisegna ogni 60 ms e su una console lenta decodificare il PNG ogni volta pesava */
    static SDL_Texture *logo = NULL;
    static int logo_bag = -1;
    if (logo_bag != bag) {
        if (logo) { SDL_DestroyTexture(logo); logo = NULL; }
        SDL_Surface *s = IMG_Load(bag ? ZY_ICON : path);
        if (s) { logo = SDL_CreateTextureFromSurface(ren, s); SDL_FreeSurface(s); if (logo) SDL_SetTextureBlendMode(logo, SDL_BLENDMODE_BLEND); }
        logo_bag = bag;
    }
    splash_ok = logo != NULL;
    if (logo) {
        int side = bag ? 256 : 300;
        SDL_Rect d = {(W - side) / 2, bag ? 70 : 16, side, side};
        SDL_RenderCopy(ren, logo, NULL, &d);
    } else {
        int tw = text_w(f_big, STORE_NAME);
        draw_text(f_big, STORE_NAME, (W - tw) / 2, 150, c_name, 0);
    }
    const char *l1 = L(T_TAGLINE), *l2 = msg;
    draw_text(f_med, l1, (W - text_w(f_med, l1)) / 2, bag ? 358 : 340, c_tag, 0);
    draw_text(f_small, l2, (W - text_w(f_small, l2)) / 2, H - 34, c_msg, 0);
    if (splash_bar) {   /* barra senza percentuale (la rete non dice quanto manca): un tratto che va avanti e indietro */
        int bw = 240, bh = 6, bx = (W - bw) / 2, by = H - 52, seg = 70;
        int ph = (int)(SDL_GetTicks() % 1400), pos = ph < 700 ? ph : 1400 - ph;
        SDL_Rect tr = {bx, by, bw, bh}, sg = {bx + pos * (bw - seg) / 700, by, seg, bh};
        set_color(RGB(c_tag.r / 2 + bg.r / 2, c_tag.g / 2 + bg.g / 2, c_tag.b / 2 + bg.b / 2));
        SDL_RenderFillRect(ren, &tr);
        set_color(c_msg);
        SDL_RenderFillRect(ren, &sg);
    }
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

#define VIS_ROWS (zy_look ? 6 + (H - 480) / 40 : VISIBLE)
typedef struct State State;
static void draw_screen(State *st);
static void draw_progress(const char *title, int pct, const char *text);
static State *g_st;
static App *g_progress_app;   /* app in corso: la pagina di avanzamento mostra la SUA icona e il SUO nome */
static int g_progress_store;  /* 1 mentre si aggiorna lo store: al posto dell'app va lo store, non l'ultima scelta */
static SDL_Texture *about_icon(void);   /* icona dello store (definita piu' avanti, la usa anche zy_progress) */
static FILE *icn_p;   /* aggiornamento del catalogo e delle icone in sottofondo (definito piu' avanti) */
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
        if (r == 0 && splash_bar) { SDL_PumpEvents(); splash(g_startmsg ? g_startmsg : L(T_LOADING)); }   /* controlli all'avvio: la barra continua a muoversi mentre il client lavora */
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

static void load_apps_raw(void) {
    for (int i = 0; i < napp; i++)
        if (apps[i].tex) SDL_DestroyTexture(apps[i].tex);
    napp = 0;
    char cmd[PATH_MAX + 64];
    snprintf(cmd, sizeof cmd, "R36S_QUICK=1 R36S_LANG=%s python3 '%s' list-tsv 2>/dev/null", lang ? "it" : "en", client);
    FILE *p = popen(cmd, "r");
    if (!p) return;
    char line[2048];
    while (napp < MAX_APPS) {
        if (splash_bar) {   /* all'avvio il catalogo puo' venire dalla rete (anche 10 s): intanto la schermata di avvio resta viva */
            struct pollfd pf = {fileno(p), POLLIN, 0};
            int r;
            while ((r = poll(&pf, 1, 60)) == 0) { SDL_PumpEvents(); splash(g_startmsg ? g_startmsg : L(T_LOADING)); }
        }
        if (!fgets(line, sizeof line, p)) break;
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

static void fake_states(void) {
    if (getenv("R36S_UI_FAKE")) {   /* prova: qualche app installata e una aggiornabile, per vedere gli stati */
        for (int i = 0; i < napp; i++) {
            if (!strcmp(getenv("R36S_UI_FAKE"), "all")) { snprintf(apps[i].installed, sizeof apps[i].installed, "0.9"); snprintf(apps[i].status, sizeof apps[i].status, "update"); apps[i].removable = 1; continue; }   /* prova: tutte aggiornabili */
            if (i % 3 == 1) { snprintf(apps[i].installed, sizeof apps[i].installed, "%s", apps[i].version); snprintf(apps[i].status, sizeof apps[i].status, "ok"); apps[i].removable = 1; snprintf(apps[i].launch, sizeof apps[i].launch, "x"); }
            if (i % 3 == 2) { snprintf(apps[i].installed, sizeof apps[i].installed, "0.9"); snprintf(apps[i].status, sizeof apps[i].status, "update"); apps[i].removable = 1; }
            if (i == 0) snprintf(apps[i].tested, sizeof apps[i].tested, "zyperos,darkos");
            if (i == 3 && napp > 5) snprintf(apps[i].desc, sizeof apps[i].desc, "%s %s", apps[3].desc, apps[5].desc);   /* prova: una descrizione lunga (oltre 300 caratteri) fatta di testi veri */
        }
    }
}

/* app con una nuova versione: se ce n'e' almeno una, il tasto X (nella legenda) le aggiorna tutte */
static int count_updates(void) {
    int n = 0;
    for (int i = 0; i < napp; i++) if (apps[i].installed[0] && !strcmp(apps[i].status, "update")) n++;
    return n;
}
/* contatore in alto: "9 app", e se ci sono aggiornamenti "9 app - 1 aggiornamento" quando ci sta nello spazio (maxw pixel), altrimenti solo il numero di app */
static void count_line(char *cnt, size_t sz, TTF_Font *f, int maxw) {
    snprintf(cnt, sz, L(T_APPS_N), napp);
    int u = count_updates();
    if (u <= 0) return;
    char full[96], part[48];
    snprintf(part, sizeof part, L(u == 1 ? T_UPD_1 : T_UPD_M), u);
    snprintf(full, sizeof full, "%s - %s", cnt, part);
    if (text_w(f, full) <= maxw) { snprintf(cnt, sz, "%s", full); return; }
    snprintf(part, sizeof part, L(T_UPD_S), u);   /* non entra: forma corta */
    snprintf(full, sizeof full, "%s - %s", cnt, part);
    if (text_w(f, full) <= maxw) snprintf(cnt, sz, "%s", full);
}
static void load_apps(void) {
    load_apps_raw();
    fake_states();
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
    int dscroll;              /* aspetto ZyperOS, pagina dettaglio: prima riga visibile della descrizione */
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

/* ---------- classico arrotondato: la forma dei temi ZyperOS della vecchia build "Test" ----------
 * Barra in alto con il nome e il badge delle app, pannelli con bordo sottile, righe a pillola nell'accent, scheda con icona
 * e distintivi "Provata su", pulsanti a pillola, legenda con i tasti tondi; font Lexend piccoli. Colori: Beard / Salt & Pepper
 * come ZyperOS; Cartone terracotta con lo sfondo di cartone generato. */
static void r_rrect(int x, int y, int w, int h, int rad, SDL_Color c) { zrr(x, y, w, h, rad, c, 255); }
static void r_box(int x, int y, int w, int h, int rad, SDL_Color fillc, SDL_Color edge) { r_rrect(x, y, w, h, rad, edge); r_rrect(x + 1, y + 1, w - 2, h - 2, rad > 0 ? rad - 1 : 0, fillc); }
static int r_text(TTF_Font *f, const char *s, int x, int cy, SDL_Color c, int anchor) {   /* centrato in verticale su cy; anchor 0 sinistra, 1 centro, 2 destra */
    int w = text_w(f, s), y = cy - TTF_FontHeight(f) / 2;
    return draw_text(f, s, anchor == 1 ? x - w / 2 : anchor == 2 ? x - w : x, y, c, 0);
}
static int r_hint(int x, int cy, const char *key, const char *label) {   /* tasto tondo (pillola per Start) e azione; ritorna la x dopo */
    int kw = strlen(key) > 1 ? 50 : 22;
    r_rrect(x, cy - 11, kw, 22, 11, C_BADGE);
    r_text(f_small, key, x + kw / 2, cy, C_DIM, 1);
    int w = r_text(f_small, label, x + kw + 8, cy, C_DIM, 0);
    return x + kw + 8 + w + 22;
}
static void round_palette(void) {
    int dark = !LIGHT_THEME;
    SDL_Color acc = theme == 0 ? RGB(127, 209, 203) : theme == 1 ? RGB(64, 208, 255) : theme == 3 ? RGB(172, 78, 46) : theme == 4 ? RGB(0xe4, 0xe2, 0xd8) : accent;
    if (dark) { C_BG = RGB(0x11, 0x13, 0x10); C_CARD = RGB(0x1d, 0x20, 0x1e); C_TEXT = RGB(0xe4, 0xe2, 0xd8); C_DIM = RGB(0x96, 0x99, 0x98); C_EDGE = RGB(0x3a, 0x3e, 0x3c); C_BADGE = RGB(0x30, 0x34, 0x33);
                C_GOLD = RGB(255, 184, 77); C_GREEN = RGB(120, 214, 140); }
    else      { C_BG = RGB(0xe6, 0xe4, 0xda); C_CARD = RGB(0xf5, 0xf4, 0xee); C_TEXT = RGB(0x1a, 0x1c, 0x1a); C_DIM = RGB(0x5a, 0x5d, 0x5a); C_EDGE = RGB(0xc9, 0xc7, 0xbc); C_BADGE = RGB(0xd9, 0xd7, 0xcc);
                C_GOLD = RGB(168, 98, 10); C_GREEN = RGB(36, 122, 66); }
    if (theme == 1) { C_BG = RGB(6, 6, 18); C_CARD = RGB(16, 12, 42); C_TEXT = RGB(238, 238, 255); C_DIM = RGB(150, 152, 204); C_EDGE = RGB(82, 50, 168); C_BADGE = RGB(40, 28, 92);   /* Neon: i colori veri (viola, azzurro, rosa), non il grigio */
                      C_GOLD = RGB(255, 140, 220); C_GREEN = RGB(84, 224, 255); }
    if (theme == 0) { C_BG = RGB(9, 52, 50); C_CARD = RGB(15, 76, 73); C_TEXT = RGB(232, 244, 242); C_DIM = RGB(150, 190, 186); C_EDGE = RGB(45, 143, 137); C_BADGE = RGB(24, 100, 96); }   /* Verde acqua: i colori veri anche qui */
    if (theme == 3) { C_BG = RGB(208, 174, 126); C_CARD = RGB(252, 249, 242); C_EDGE = RGB(190, 152, 104); C_BADGE = RGB(228, 214, 188); C_TEXT = RGB(52, 40, 30); C_DIM = RGB(98, 76, 50); }
    C_BORDER = C_EDGE; C_BAR = C_CARD; C_SEL = acc; C_SELB = acc; C_BTN = acc;
    C_ONACC = (acc.r * 299 + acc.g * 587 + acc.b * 114) / 1000 > 140 ? RGB(0x11, 0x13, 0x10) : RGB(252, 246, 236);
    C_BTNT = C_ONACC;
}

/* font piccoli di Lexend (13/15/17/24) come la vecchia build; se Lexend manca, quelli dello store */
static TTF_Font *d_fonts[4], *rf_fonts[4];
static void round_fonts_init(void) {
    d_fonts[0] = f_small; d_fonts[1] = f_norm; d_fonts[2] = f_med; d_fonts[3] = f_big;
    const char *dirs[] = {NULL, "/mnt/SDCARD/ZyperOS", "/mnt/sdcard/ZyperOS", "/roms/ports/ZyperOS", "."};
    char d0[PATH_MAX], pm[PATH_MAX + 16], pt[PATH_MAX + 16];
    const char *fe = getenv("R36S_FONT");
    if (fe && *fe) { snprintf(d0, sizeof d0, "%s", fe); char *sl = strrchr(d0, '/'); if (sl) { *sl = 0; dirs[0] = d0; } }
    static const int sz[4] = {13, 15, 17, 24};
    for (unsigned i = 0; i < sizeof dirs / sizeof *dirs && !rf_fonts[0]; i++) {
        if (!dirs[i]) continue;
        snprintf(pm, sizeof pm, "%s/menu.ttf", dirs[i]); snprintf(pt, sizeof pt, "%s/title.ttf", dirs[i]);
        for (int k = 0; k < 4; k++) rf_fonts[k] = TTF_OpenFont(k >= 2 ? pt : pm, sz[k]);
        if (!rf_fonts[0] || !rf_fonts[1] || !rf_fonts[2] || !rf_fonts[3]) memset(rf_fonts, 0, sizeof rf_fonts);
    }
}
static void round_fonts(void) {
    if (!d_fonts[0]) return;   /* prima che main apra i font: si rifa' dopo */
    TTF_Font **fs = look_round && rf_fonts[0] ? rf_fonts : d_fonts;
    f_small = fs[0]; f_norm = fs[1]; f_med = fs[2]; f_big = fs[3];
}

/* sfondo di cartone generato (solo Cartone terracotta): colore di base + rumore a piu' scale, grana fine, qualche fibra */
static unsigned hash2(int x, int y, unsigned seed) {
    unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u + seed * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}
static float vnoise(float x, float y, unsigned seed) {
    int xi = (int)floorf(x), yi = (int)floorf(y);
    float fx = x - xi, fy = y - yi;
    fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
    float a = (hash2(xi, yi, seed) & 1023) / 1023.f, b = (hash2(xi + 1, yi, seed) & 1023) / 1023.f;
    float c = (hash2(xi, yi + 1, seed) & 1023) / 1023.f, d = (hash2(xi + 1, yi + 1, seed) & 1023) / 1023.f;
    return (a + (b - a) * fx) + ((c + (d - c) * fx) - (a + (b - a) * fx)) * fy;
}
static SDL_Texture *cardboard_tex(SDL_Color base) {
    SDL_Surface *su = SDL_CreateRGBSurfaceWithFormat(0, W, H, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!su) return NULL;
    Uint32 *px = su->pixels;
    int pitch = su->pitch / 4;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            float n = (vnoise(x / 40.f, y / 40.f, 1) - .5f) * 14 + (vnoise(x / 12.f, y / 12.f, 2) - .5f) * 9 + (vnoise(x / 4.f, y / 4.f, 3) - .5f) * 7;
            n += ((int)(hash2(x, y, 4) & 255) - 128) / 128.f * 5;
            int r = base.r + (int)n, g = base.g + (int)(n * .95f), b = base.b + (int)(n * .85f);
            px[y * pitch + x] = 0xff000000u | (Uint32)((r < 0 ? 0 : r > 255 ? 255 : r) << 16) | (Uint32)((g < 0 ? 0 : g > 255 ? 255 : g) << 8) | (Uint32)(b < 0 ? 0 : b > 255 ? 255 : b);
        }
    for (int i = 0; i < 900; i++) {
        int x = hash2(i, 0, 6) % W, y = hash2(i, 1, 6) % H, len = 2 + hash2(i, 2, 6) % 5, horiz = hash2(i, 3, 6) & 1, d = (hash2(i, 4, 6) & 1) ? -14 : 9;
        for (int k = 0; k < len; k++) {
            int xx = x + (horiz ? k : 0), yy = y + (horiz ? 0 : k);
            if (xx >= W || yy >= H) break;
            Uint32 c = px[yy * pitch + xx];
            int r = ((c >> 16) & 255) + d, g = ((c >> 8) & 255) + d, bl = (c & 255) + d;
            px[yy * pitch + xx] = 0xff000000u | (Uint32)((r < 0 ? 0 : r > 255 ? 255 : r) << 16) | (Uint32)((g < 0 ? 0 : g > 255 ? 255 : g) << 8) | (Uint32)(bl < 0 ? 0 : bl > 255 ? 255 : bl);
        }
    }
    SDL_Texture *t = SDL_CreateTextureFromSurface(ren, su);
    SDL_FreeSurface(su);
    return t;
}
static void r_background(void) {
    static SDL_Texture *bg = NULL;
    static int bgkey = -1;
    int key = look_round && theme == 3 ? 1 : 0;
    if (key != bgkey) {
        if (bg) { SDL_DestroyTexture(bg); bg = NULL; }
        if (key) bg = cardboard_tex(C_BG);
        bgkey = key;
    }
    clear_all(C_BG);
    if (bg) SDL_RenderCopy(ren, bg, NULL, NULL);
}

static int primary_index(App *a) { return a->launch[0] ? 1 : 0; }

static void draw_button(int x, int y, int w, const char *label, int primary, int focused) {
    if (look_round) {
        if (focused) r_rrect(x - 2, y - 2, w + 4, 34, 17, C_TEXT);
        r_rrect(x, y, w, 30, 15, primary ? C_BTN : C_BADGE);
        r_text(f_norm, label, x + w / 2, y + 15, primary ? C_BTNT : C_TEXT, 1);
        return;
    }
    SDL_Color bg = primary ? C_BTN : C_CARD;
    fill(x, y, w, 30, bg);
    frame(x, y, w, 30, focused ? C_GOLD : C_SELB);
    if (focused) frame(x + 1, y + 1, w - 2, 28, C_GOLD);
    int tw = text_w(f_norm, label);
    draw_text(f_norm, label, x + (w - tw) / 2, y + 6, primary ? C_BTNT : C_TEXT, 0);
}

/* ---------- aspetto ZyperOS nativo (R36S_LOOK=zyperos) ----------
 * Stesse forme e colori della Toolbox (che segue la ZyperOS nativa): pannello crema (chiaro) o scuro con bordo arrotondato,
 * titolo al centro, filetti, righe da 45 px con il riquadro nell'accent, legenda dei tasti con glifi, barra nell'accent.
 * Temi dello store: Cartone e Cartone terracotta = chiaro; Verde acqua e Neon = scuro. La lingua resta quella dello store. */
static int z_dark = 0;
static TTF_Font *zf_title, *zf_head, *zf_row, *zf_meta, *zf_small, *zf_tiny;   /* title 38 SemiBold, label 34 (zf_head), menu 31, meta 23, support 18, chrome 15: i ruoli nativi a 640x480 */
static SDL_Color Z_BG, Z_PANEL, Z_TEXT, Z_SUB, Z_SOFT, Z_LINE, Z_BADGE, Z_PILL, Z_PILLT, Z_OK, Z_WARN, Z_TRACK, Z_INK, Z_UPD;   /* Z_UPD: arancione dell'aggiornamento disponibile */
#define ZU(n) ((int)((n) * 0.625f + 0.5f))   /* la tela di ZyperOS e' 1024x768: 640x480 = 0,625 px per unita' */
#define ZHEX(v) RGB((v) >> 16, ((v) >> 8) & 255, (v) & 255)
#define ZROWS 6
static int zrows = ZROWS;   /* righe del pannello: 6 piu' quelle che la tela alta puo' contenere */
static int zrow_h = ZU(72), zp_top = 0;   /* altezza riga e y del pannello: la pagina elenco li stringe per far posto alla descrizione */
#define ZROW_H zrow_h

static void zy_theme(void) {
    z_dark = !LIGHT_THEME;
    SDL_Color acc = theme == 0 ? RGB(127, 209, 203) : theme == 1 ? RGB(64, 208, 255) : theme == 3 ? RGB(172, 78, 46) : theme == 4 ? RGB(0xe4, 0xe2, 0xd8) : accent;
    if (z_dark) {   /* Salt & Pepper */
        Z_BG = ZHEX(0x111310); Z_PANEL = ZHEX(0x1d201e); Z_SOFT = ZHEX(0xc3c3ba); Z_TEXT = ZHEX(0xe4e2d8); Z_SUB = ZHEX(0x969998);
        Z_LINE = ZHEX(0x3a3e3c); Z_BADGE = ZHEX(0x303433); Z_OK = ZHEX(0xbef23c); Z_WARN = ZHEX(0xe0705a); Z_TRACK = ZHEX(0x3f4341); Z_INK = ZHEX(0xbef23c); Z_UPD = RGB(255, 150, 40);   /* accent-ink e warning nativi */
    } else {        /* Beard */
        Z_BG = ZHEX(0xe6e4da); Z_PANEL = ZHEX(0xf5f4ee); Z_SOFT = ZHEX(0x3d403e); Z_TEXT = ZHEX(0x1a1c1a); Z_SUB = ZHEX(0x5a5d5a);
        Z_LINE = ZHEX(0xc9c7bc); Z_BADGE = ZHEX(0xd9d7cc); Z_OK = ZHEX(0x476b00); Z_WARN = ZHEX(0xb23f28); Z_TRACK = ZHEX(0xcfcdc2); Z_INK = ZHEX(0x476b00); Z_UPD = RGB(224, 110, 0);
    }
    Z_PILL = acc;
    Z_PILLT = (acc.r * 299 + acc.g * 587 + acc.b * 114) / 1000 > 140 ? ZHEX(0x111310) : ZHEX(0xf5f4ee);
}

/* font di ZyperOS (title.ttf = Lexend SemiBold, menu.ttf = Lexend Regular): accanto a R36S_FONT o nella cartella di sistema; se mancano, quelli dello store */
static TTF_Font *open_font(int size);
static void zy_fonts(void) {
    const char *dirs[] = {NULL, "/mnt/SDCARD/ZyperOS", "/mnt/sdcard/ZyperOS", "/roms/ports/ZyperOS", "."};
    char d0[PATH_MAX], p[PATH_MAX + 16];
    const char *fe = getenv("R36S_FONT");
    if (fe && *fe) { snprintf(d0, sizeof d0, "%s", fe); char *sl = strrchr(d0, '/'); if (sl) { *sl = 0; dirs[0] = d0; } }
    for (unsigned i = 0; i < sizeof dirs / sizeof *dirs && !zf_row; i++) {
        if (!dirs[i]) continue;
        snprintf(p, sizeof p, "%s/title.ttf", dirs[i]); zf_title = TTF_OpenFont(p, 38);
        snprintf(p, sizeof p, "%s/menu.ttf", dirs[i]); zf_head = TTF_OpenFont(p, 34); zf_row = TTF_OpenFont(p, 31); zf_meta = TTF_OpenFont(p, 23); zf_small = TTF_OpenFont(p, 18); zf_tiny = TTF_OpenFont(p, 15);
        if (!zf_title || !zf_head || !zf_row || !zf_meta || !zf_small || !zf_tiny) zf_row = NULL;
    }
    if (!zf_row) {   /* niente Lexend (dArkOS...): lo stesso font di sistema, ma nelle misure native */
        zf_title = open_font(38); zf_head = open_font(34); zf_row = open_font(31); zf_meta = open_font(23); zf_small = open_font(18); zf_tiny = open_font(15);
        if (!zf_title || !zf_head || !zf_row || !zf_meta || !zf_small || !zf_tiny) { zf_title = f_big; zf_head = f_med; zf_row = f_norm; zf_meta = f_norm; zf_small = f_small; zf_tiny = f_small; }
    }
}

/* rettangolo arrotondato con bordi morbidi, tenuto in una texture (si calcola una volta sola) */
typedef struct { int w, h, rad, a, ring; SDL_Color c; SDL_Texture *t; } ZRect;
static ZRect zrc[200];
static int nzrc = 0;
static void zshape(int x, int y, int w, int h, int rad, SDL_Color c, int a, int ring) {
    if (w < 1 || h < 1) return;
    if (rad > w / 2) rad = w / 2;
    if (rad > h / 2) rad = h / 2;
    if (rad <= 0) {
        SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(ren, c.r, c.g, c.b, a);
        SDL_Rect r = {x, y, w, h}, ri = {x + 1, y + 1, w - 2, h - 2};
        if (ring && w > 2 && h > 2) { SDL_Rect t = {x, y, w, 1}, b = {x, y + h - 1, w, 1}, l = {x, y + 1, 1, h - 2}, rr = {x + w - 1, y + 1, 1, h - 2}; SDL_RenderFillRect(ren, &t); SDL_RenderFillRect(ren, &b); SDL_RenderFillRect(ren, &l); SDL_RenderFillRect(ren, &rr); (void)ri; }
        else SDL_RenderFillRect(ren, &r);
        return;
    }
    SDL_Texture *t = NULL;
    for (int i = 0; i < nzrc && !t; i++)
        if (zrc[i].w == w && zrc[i].h == h && zrc[i].rad == rad && zrc[i].a == a && zrc[i].ring == ring && zrc[i].c.r == c.r && zrc[i].c.g == c.g && zrc[i].c.b == c.b) t = zrc[i].t;
    if (!t) {
        SDL_Surface *su = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
        if (!su) return;
        Uint32 *px = su->pixels;
        for (int yy = 0; yy < h; yy++)
            for (int xx = 0; xx < w; xx++) {
                float cx = xx < rad ? rad - xx - 0.5f : xx >= w - rad ? xx - (w - rad) + 0.5f : 0;
                float cy = yy < rad ? rad - yy - 0.5f : yy >= h - rad ? yy - (h - rad) + 0.5f : 0;
                float cov = (cx > 0 && cy > 0) ? rad - sqrtf(cx * cx + cy * cy) + 0.5f : 1;
                cov = cov < 0 ? 0 : cov > 1 ? 1 : cov;
                if (ring) {   /* solo il contorno di 1 px: copertura esterna meno quella del rettangolo ridotto di 1 px */
                    float ic = 0;
                    int ix = xx - 1, iy = yy - 1, iw = w - 2, ih = h - 2, ir = rad - 1;
                    if (ix >= 0 && iy >= 0 && ix < iw && iy < ih) {
                        float cx2 = ix < ir ? ir - ix - 0.5f : ix >= iw - ir ? ix - (iw - ir) + 0.5f : 0;
                        float cy2 = iy < ir ? ir - iy - 0.5f : iy >= ih - ir ? iy - (ih - ir) + 0.5f : 0;
                        ic = (cx2 > 0 && cy2 > 0) ? ir - sqrtf(cx2 * cx2 + cy2 * cy2) + 0.5f : 1;
                        ic = ic < 0 ? 0 : ic > 1 ? 1 : ic;
                    }
                    cov *= 1 - ic;
                }
                px[yy * (su->pitch / 4) + xx] = ((Uint32)(a * cov) << 24) | (c.r << 16) | (c.g << 8) | c.b;
            }
        t = SDL_CreateTextureFromSurface(ren, su);
        SDL_FreeSurface(su);
        if (!t) return;
        SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
        if (nzrc == (int)(sizeof zrc / sizeof *zrc)) { for (int i = 0; i < nzrc; i++) SDL_DestroyTexture(zrc[i].t); nzrc = 0; }
        zrc[nzrc++] = (ZRect){w, h, rad, a, ring, c, t};
    }
    SDL_Rect d = {x, y, w, h};
    SDL_RenderCopy(ren, t, NULL, &d);
}

static void zrr(int x, int y, int w, int h, int rad, SDL_Color c, int a) { zshape(x, y, w, h, rad, c, a, 0); }
static void zring(int x, int y, int w, int h, int rad, SDL_Color c) { zshape(x, y, w, h, rad, c, 255, 1); }

/* testo con il CENTRO verticale in cy; anchor: 0 sinistra, 1 centro, 2 destra */
static int ztext(TTF_Font *f, const char *s, int x, int cy, SDL_Color c, int anchor) {
    if (!s || !*s) return 0;
    int w = text_w(f, s);
    draw_text(f, s, anchor == 1 ? x - w / 2 : anchor == 2 ? x - w : x, cy - TTF_FontHeight(f) / 2, c, 0);
    return w;
}

/* testo a capo (max maxl righe, interlinea lh, "..." se non finisce); ritorna le righe disegnate */
static int zwrap(TTF_Font *f, const char *src, int x, int y, int maxw, int maxl, int lh, SDL_Color c, int center) {
    char buf[700], line[700] = "", word[200];
    snprintf(buf, sizeof buf, "%s", src);
    for (char *q = buf; *q; q++) if (*q == '\n' || *q == '\r') *q = ' ';
    int lines = 0;
    const char *p = buf;
    while (*p && lines < maxl) {
        int n = 0;
        while (*p == ' ') p++;
        while (*p && *p != ' ' && n < (int)sizeof word - 1) word[n++] = *p++;
        word[n] = 0;
        if (!n) break;
        char trial[900];
        snprintf(trial, sizeof trial, "%s%s%s", line, *line ? " " : "", word);
        if (text_w(f, trial) > maxw && *line) {
            if (lines == maxl - 1) {   /* ultima riga e c'e' ancora testo: la riga prende il resto e finisce con "..." */
                char rest[900];
                snprintf(rest, sizeof rest, "%s %s", line, p - n);
                fit(f, rest, maxw);
                ztext(f, rest, x, y + lines * lh + lh / 2, c, center ? 1 : 0);
                return maxl;
            }
            ztext(f, line, x, y + lines * lh + lh / 2, c, center ? 1 : 0);
            lines++;
            snprintf(line, sizeof line, "%s", word);
        } else snprintf(line, sizeof line, "%s", trial);
    }
    if (*line && lines < maxl) {
        if (*p) { size_t l = strlen(line); if (l > 3) strcpy(line + l - 3, "..."); }
        ztext(f, line, x, y + lines * lh + lh / 2, c, center ? 1 : 0);
        lines++;
    }
    return lines;
}

/* divide il testo in righe che stanno in maxw (a capo a parola); ritorna quante (max maxn) */
#define ZL_N 48
static int zlines(TTF_Font *f, const char *src, int maxw, char out[][160], int maxn) {
    char buf[1100], line[160] = "", word[160];
    snprintf(buf, sizeof buf, "%s", src);
    for (char *q = buf; *q; q++) if (*q == '\n' || *q == '\r') *q = ' ';
    int n = 0;
    const char *p = buf;
    for (;;) {
        int k = 0;
        while (*p == ' ') p++;
        while (*p && *p != ' ' && k < (int)sizeof word - 1) word[k++] = *p++;
        word[k] = 0;
        if (!k) break;
        char trial[330];
        snprintf(trial, sizeof trial, "%s%s%s", line, *line ? " " : "", word);
        if (text_w(f, trial) > maxw && *line) {
            if (n < maxn) snprintf(out[n++], 160, "%s", line);
            snprintf(line, sizeof line, "%s", word);
        } else snprintf(line, sizeof line, "%.159s", trial);
    }
    if (*line && n < maxn) snprintf(out[n++], 160, "%s", line);
    return n;
}

/* legenda dei tasti: cerchietto con la lettera (pillola per Start), poi l'azione; il gruppo e' centrato */
static void zlegend(int cy, const char *const *key, const char *const *lab, int n) {
    int total = 0;
    for (int i = 0; i < n; i++) total += (strlen(key[i]) > 1 && strcmp(key[i], "UD") ? 44 : 20) + 8 + text_w(zf_tiny, lab[i]) + (i < n - 1 ? 20 : 0);
    int x = W / 2 - total / 2;
    for (int i = 0; i < n; i++) {
        int kw = strlen(key[i]) > 1 && strcmp(key[i], "UD") ? 44 : 20;   /* glifo 32 u = 20 px; parola chrome 15 px text-soft; 20 px fra hint */
        zrr(x, cy - 10, kw, 20, 10, Z_BADGE, 255);
        if (!strcmp(key[i], "UD")) {   /* su/giu': due triangolini disegnati, come le frecce native */
            set_color(Z_SUB);
            for (int r = 0; r < 4; r++) {
                SDL_Rect u = {x + kw / 2 - r, cy - 7 + r, 2 * r + 1, 1}, d = {x + kw / 2 - r, cy + 6 - r, 2 * r + 1, 1};
                SDL_RenderFillRect(ren, &u); SDL_RenderFillRect(ren, &d);
            }
        } else ztext(zf_tiny, key[i], x + kw / 2, cy, Z_SUB, 1);
        int w = ztext(zf_tiny, lab[i], x + kw + 8, cy, Z_SOFT, 0);
        x += kw + 8 + w + 20;
    }
}

static int zp_x, zp_w, zp_pad, zp_y0, zp_rule, zp_cy;   /* geometria dell'ultimo pannello: riquadro, inizio righe, filetto sopra la legenda, centro della legenda */

/* cornice di una pagina: stessa dimensione e proporzioni della Toolbox (6 righe da 72 unita') */
static void zpanel(const char *title, const char *right) {
    int pad = ZU(56), pw = W - ZU(48) > ZU(976) ? ZU(976) : W - ZU(48), px = (W - pw) / 2, py = zp_top ? zp_top : ZU(96), rad = ZU(28), fr = ZU(3);   /* mai sopra y 96 u = 60 px (tranne l'elenco, che ha il riquadro con la descrizione) */
    int head_h = 34 + pad, co = head_h + pad / 2;   /* banda del titolo = riga del ruolo label (34 px) + pad */
    zrows = ZROWS + (H - 480) / ZROW_H;
    int ph = co + zrows * ZROW_H + (zp_top ? 8 + 2 + 3 * 21 + 14 : pad / 2);
    clear_all(Z_BG);
    for (int k = 3; k >= 1; k--) zrr(px - k, py + 2 + k, pw + 2 * k, ph, rad + k, RGB(0, 0, 0), z_dark ? 20 : 7);
    zrr(px, py, pw, ph, rad, Z_LINE, 255);
    zrr(px + fr, py + fr, pw - 2 * fr, ph - 2 * fr, rad - fr, Z_PANEL, 255);
    char t[96];
    snprintf(t, sizeof t, "%s", title);
    fit(zf_head, t, pw - 2 * pad - 160);
    int ty = py + (head_h - pad / 2) / 2 + 4;
    ztext(zf_head, t, px + pw / 2, ty, Z_SOFT, 1);
    if (right) ztext(zf_small, right, px + pw - pad, ty, Z_SUB, 2);   /* contatore o tipo, meta text-dim a destra del titolo */
    fill(px + pad, py + head_h, pw - 2 * pad, 2, Z_LINE);
    zp_rule = py + co + zrows * ZROW_H;
    zp_x = px; zp_w = pw; zp_pad = pad; zp_y0 = py + co;
    zp_cy = H - 30;   /* centro della legenda: DS_FOOT_Y = 720 u = 450 px, sotto il pannello */
}

/* una riga della lista; dot: 0 niente, 1 verde (installata), 2 avviso (aggiornabile) a sinistra del valore */
static void zrow(int slot, int foc, const char *lab, const char *val, int dot) {
    int y = zp_y0 + slot * ZROW_H, cy = y + ZROW_H / 2;
    if (foc) zrr(zp_x + zp_pad / 2, y, zp_w - zp_pad, ZROW_H, ZU(14), Z_PILL, 255);
    SDL_Color tc = foc ? Z_PILLT : Z_SOFT, vc = foc ? mixc(Z_PILL, Z_PILLT, 72) : Z_SUB;
    int vw = val && *val ? text_w(zf_row, val) : 0;
    char l[96];
    snprintf(l, sizeof l, "%s", lab);
    fit(zf_row, l, zp_w - 2 * zp_pad - vw - (dot ? 26 : 0) - 16);
    ztext(zf_row, l, zp_x + zp_pad, cy, tc, 0);
    if (vw) ztext(zf_row, val, zp_x + zp_w - zp_pad, cy, vc, 2);
    if (dot) {
        int dx = zp_x + zp_w - zp_pad - vw - 18;
        if (foc && dot == 2) { zrr(dx - 2, cy - 7, 14, 14, 7, Z_PILLT, 255); zrr(dx, cy - 5, 10, 10, 5, Z_UPD, 255); }   /* sul riquadro dell'accent: arancione con bordo */
        else zrr(dx, cy - 5, 10, 10, 5, foc ? Z_PILLT : dot == 1 ? Z_OK : Z_UPD, 255);
    }
}

static void zarrow(int cy, int up) {   /* triangolino "c'e' altro" */
    set_color(Z_SUB);
    for (int i = 0; i < 5; i++) { int w = (up ? i : 4 - i) * 2 + 1; SDL_Rect r = {W / 2 - w / 2, cy - 2 + i, w, 1}; SDL_RenderFillRect(ren, &r); }
}

/* tutte le pagine native (elenco, dettaglio, Impostazioni, Informazioni) hanno la stessa cornice: passando da una all'altra il riquadro e il titolo non si spostano */
static void zframe(const char *title, const char *right) {
    zrow_h = 40; zp_top = 14;   /* 6 righe da 40 px + la fascia in basso: tutto in 480 px */
    zpanel(title, right);
}

static void zy_list_page(State *st) {
    char cnt[64];
    count_line(cnt, sizeof cnt, zf_small, 180);
    if (icn_p) { size_t cl = strlen(cnt); snprintf(cnt + cl, sizeof cnt - cl, " - %s", L(T_SYNC)); }   /* aggiornamento del catalogo in sottofondo */
    zframe(STORE_NAME, cnt);
    if (napp <= 0) ztext(zf_row, L(T_NOAPPS), W / 2, zp_y0 + 3 * ZROW_H, Z_SUB, 1);
    for (int r = 0; r < zrows && st->top + r < napp; r++) {
        App *a = &apps[st->top + r];
        char vb[40];
        snprintf(vb, sizeof vb, "%s", a->version);
        if (strlen(vb) > 10 && vb[0] == '2' && vb[1] == '0' && isdigit((unsigned char)vb[2]) && isdigit((unsigned char)vb[3]) && vb[4] == '.')
            memmove(vb, vb + 2, strlen(vb + 2) + 1);   /* versione a data: 2026.12.16-80 -> 26.12.16-80 */
        zrow(r, st->top + r == st->sel, a->name, vb, !a->installed[0] ? 0 : strcmp(a->status, "update") == 0 ? 2 : 1);
    }
    if (st->top > 0) zarrow(zp_y0 - 8, 1);
    if (st->top + zrows < napp) zarrow(zp_rule + 8, 0);
    if (napp > 0) {   /* descrizione dell'app scelta: riquadro fisso sotto l'elenco, 3 righe al massimo, "..." se e' piu' lunga */
        App *a = &apps[st->sel];
        int bx = zp_x + zp_pad, bw = zp_w - 2 * zp_pad;
        fill(bx, zp_rule + 5, bw, 2, Z_LINE);
        zwrap(zf_small, lang && a->desc_it[0] ? a->desc_it : a->desc, bx, zp_rule + 13, bw, 3, 21, Z_SOFT, 0);
    }
    const char *k[4] = {"A", "B", "Start", "X"}, *l[4] = {L(T_K_DETAILS), L(T_K_EXIT), L(T_SETTINGS), L(T_UPDALL)};
    zlegend(zp_cy, k, l, count_updates() ? 4 : 3);
}

static void zy_detail_page(State *st) {
    App *a = &apps[st->sel];
    zframe(a->name, strcmp(a->type, "ports") == 0 ? L(T_PORT) : strcmp(a->type, "tools") == 0 ? L(T_TOOL) : L(T_APP));
    int x0 = zp_x + zp_pad, cw = zp_w - 2 * zp_pad, y0 = zp_y0, isz = 96;
    SDL_Texture *t = icon_of(a);
    SDL_Rect ir = {x0, y0 + 4, isz, isz};
    if (t) SDL_RenderCopy(ren, t, NULL, &ir);
    else {
        zrr(ir.x, ir.y, isz, isz, ZU(28), Z_BADGE, 255);
        char ch[2] = {a->name[0], 0};
        ztext(zf_title, ch, ir.x + isz / 2, ir.y + isz / 2, Z_SOFT, 1);
    }
    int tx = x0 + isz + 18, vx = tx + 126, maxv = x0 + cw - vx, yy = y0 + 14;
    char v[96];
    const char *lab[5];
    char val[5][96];
    SDL_Color vc[5];
    int n = 0;
    lab[n] = L(T_VERSION); snprintf(val[n], 96, "%s", a->version); vc[n++] = Z_TEXT;
    lab[n] = L(T_DEVELOPER); snprintf(val[n], 96, "%s", a->author); vc[n++] = Z_TEXT;
    lab[n] = L(T_STATE);
    snprintf(val[n], 96, "%s", !a->installed[0] ? L(T_NOT_INST) : strcmp(a->status, "update") == 0 ? L(T_UPD_NOW) : L(T_INST));
    vc[n++] = !a->installed[0] ? Z_TEXT : strcmp(a->status, "update") == 0 ? Z_UPD : Z_OK;
    if (in_list(a->broken, cur_env())) { snprintf(val[n - 1], 96, L(T_BROKEN), env_label(cur_env())); vc[n - 1] = Z_WARN; }   /* si sa che non funziona qui: avviso nello stato */
    if (a->license[0]) { lab[n] = L(T_LICENSE); snprintf(val[n], 96, "%s", a->license); vc[n++] = Z_TEXT; }
    if (a->downloads >= 0) { lab[n] = L(T_DOWNLOADS); snprintf(val[n], 96, "%ld", a->downloads); vc[n++] = Z_TEXT; }
    for (int i = 0; i < n; i++, yy += 23) {
        ztext(zf_small, lab[i], tx, yy, Z_SUB, 0);
        snprintf(v, sizeof v, "%s", val[i]);
        fit(zf_small, v, maxv);
        ztext(zf_small, v, vx, yy, vc[i], 0);
    }
    if (a->tested[0]) {   /* sistemi su cui l'abbiamo provata: ZyperOS lime, dArkOS viola */
        ztext(zf_small, L(T_TESTED), tx, yy, Z_SUB, 0);
        int cx = vx;
        static const char *const sys[2] = {"zyperos", "darkos"};
        for (int i = 0; i < 2; i++) {
            if (!in_list(a->tested, sys[i])) continue;
            SDL_Color bg = i == 0 ? RGB(190, 242, 60) : RGB(128, 90, 213), fg = i == 0 ? RGB(17, 19, 16) : RGB(255, 255, 255);
            int tw = text_w(zf_tiny, env_label(sys[i]));
            zrr(cx, yy - 11, tw + 16, 22, 11, bg, 255);
            ztext(zf_tiny, env_label(sys[i]), cx + 8, yy, fg, 0);
            cx += tw + 24;
        }
    }
    int kinds[3], nb = buttons(a, kinds), gap = 10, bw = (cw - (nb - 1) * gap) / nb, bh = 38, by = y0 + zrows * ZROW_H + (8 + 2 + 3 * 21 + 14) - ZU(56) / 2 - bh - 2;   /* in fondo al riquadro, alto come l'elenco */
    int dy = (a->tested[0] ? yy + 12 : yy - 11) + 8;   /* la descrizione sta sotto l'ultima riga e sopra i pulsanti */
    if (dy < y0 + 4 + isz + 8) dy = y0 + 4 + isz + 8;
    static char dl[ZL_N][160];
    int tot = zlines(zf_small, lang && a->desc_it[0] ? a->desc_it : a->desc, cw, dl, ZL_N), vis = (by - 8 - dy) / 22;
    if (vis < 1) vis = 1;
    int scroll = tot > vis;   /* il testo non ci sta tutto: Su/Giu' lo scorrono, una riga per volta */
    if (st->dscroll > tot - vis) st->dscroll = tot - vis;
    if (st->dscroll < 0) st->dscroll = 0;
    for (int i = 0; i < vis && st->dscroll + i < tot; i++) ztext(zf_small, dl[st->dscroll + i], x0, dy + i * 22 + 11, Z_SOFT, 0);
    if (scroll) {   /* barra sottile a destra (traccia + cursore), come nelle liste scorrevoli */
        int tx2 = x0 + cw + 10, th = vis * 22, kh = th * vis / tot < 16 ? 16 : th * vis / tot, ky = dy + (th - kh) * st->dscroll / (tot - vis);
        zrr(tx2, dy, 4, th, 2, Z_TRACK, 255);
        zrr(tx2, ky, 4, kh, 2, Z_SUB, 255);
    }
    for (int i = 0; i < nb; i++) {
        int foc = st->btn == i, bx = x0 + i * (bw + gap);
        const char *lb = kinds[i] == BTN_PRIMARY ? primary_label(a) : kinds[i] == BTN_REMOVE ? L(T_REMOVE) : L(T_LAUNCH);
        zrr(bx, by, bw, bh, ZU(18), foc ? Z_PILL : Z_BADGE, 255);
        ztext(zf_meta, lb, bx + bw / 2, by + bh / 2, foc ? Z_PILLT : kinds[i] == BTN_REMOVE ? Z_WARN : Z_SOFT, 1);   /* chi fa perdere qualcosa: warning a riposo */
    }
    const char *k[3] = {"A", "B", "UD"}, *l[3] = {L(T_K_SELECT), L(T_K_BACK), L(T_K_SCROLL)};
    zlegend(zp_cy, k, l, scroll ? 3 : 2);
}

static void zy_screen(State *st) {
    if (st->focus == 1 && napp > 0) zy_detail_page(st);
    else zy_list_page(st);
}

/* finestra sopra la pagina (conferme, messaggi): scrim (28 % chiaro, 47 % scuro) e un pannello centrato */
static int zp_square = 0, zp_accent = 0;   /* angoli vivi (look.corners = square di ZyperOS) nel popup di sistema */
static void zy_popup(const char *title, int h) {
    int w = 480, x = (W - w) / 2, y = (H - h) / 2, rad = zp_square ? 4 : ZU(28), fr = ZU(3);
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(ren, 0, 0, 0, z_dark ? 120 : 71);
    SDL_Rect all = {0, 0, W, H};
    SDL_RenderFillRect(ren, &all);
    for (int k = 3; k >= 1; k--) zrr(x - k, y + 2 + k, w + 2 * k, h, rad + k, RGB(0, 0, 0), z_dark ? 30 : 12);
    zrr(x, y, w, h, rad, Z_LINE, 255);
    zrr(x + fr, y + fr, w - 2 * fr, h - 2 * fr, rad - fr, Z_PANEL, 255);
    if (title) {
        char t[96];
        snprintf(t, sizeof t, "%s", title);
        fit(zf_head, t, w - 80);
        ztext(zf_head, t, W / 2, y + 40, Z_SOFT, 1);
        fill(x + 36, y + 65, w - 72, zp_accent ? 4 : 2, zp_accent ? Z_PILL : Z_LINE);
    }
}

/* due risposte (B.2): lastre raised affiancate, la sicura (Annulla) a sinistra col cursore; l'altra in warning se fa perdere qualcosa; glifo B prima di Annulla */
static const char *zm_title = NULL, *zm_word = NULL, *zm_name = NULL;   /* il chiamante di confirm() li mette: titolo = azione, parola della risposta, oggetto */
static int zm_kind = 0, zm_sel = 0, zm_lose = 0;
static void zy_modal(const char *l1, const char *l2) {
    if (zm_kind) {
        int h = 220, y = (H - h) / 2, x = (W - 480) / 2 + 26, bw = (480 - 52 - 14) / 2, bh = 42, by = y + h - bh - 26;
        zy_popup(zm_title ? zm_title : l1, h);
        char txt[400];
        snprintf(txt, sizeof txt, "%s%s%s", zm_title && zm_name ? zm_name : "", zm_title && zm_name && l2 && *l2 ? ". " : "", zm_title ? (l2 ? l2 : "") : (l2 ? l2 : ""));
        zwrap(zf_meta, txt, W / 2, y + 80, 410, 3, 28, Z_SUB, 1);
        const char *w[2] = {L(T_K_CANCEL), zm_word ? zm_word : L(T_YES)};
        for (int i = 0; i < 2; i++) {
            int bx = x + i * (bw + 14), foc = zm_sel == i;
            zrr(bx, by, bw, bh, ZU(28), foc ? Z_PILL : Z_BADGE, 255);
            SDL_Color tc = foc ? Z_PILLT : (i == 1 && zm_lose) ? Z_WARN : Z_SOFT;
            int tw = text_w(zf_meta, w[i]), gx = bx + (bw - tw - (i == 0 ? 20 + 8 : 0)) / 2;
            if (i == 0) { zrr(gx, by + bh / 2 - 10, 20, 20, 10, foc ? mixc(Z_PILL, Z_PILLT, 25) : Z_PANEL, 255); ztext(zf_tiny, "B", gx + 10, by + bh / 2, foc ? Z_PILLT : Z_SUB, 1); gx += 28; }
            ztext(zf_meta, w[i], gx, by + bh / 2, tc, 0);
        }
    } else {   /* messaggio: pannello su scrim, B (o A) lo chiude, niente legenda */
        int h = 150, y = (H - h) / 2;
        zy_popup(NULL, h);
        ztext(zf_head, l1, W / 2, y + 52, Z_TEXT, 1);
        if (l2 && *l2) zwrap(zf_meta, l2, W / 2, y + 84, 410, 2, 28, Z_SUB, 1);
    }
}

/* avanzamento: pagina intera su ground come System Update (F.1): titolo label text-soft, barra 11 px track + accent-ink da x 56 a 584 px, sotto testo e percentuale in meta text-dim */
static void zy_progress(const char *title, int pct, const char *text, int cancel_hint) {
    clear_all(Z_BG);
    int xo = (W - 640) / 2, yo = (H - 480) / 2;   /* sulla tela piu' grande la pagina sta al centro (a 640x480 e' 0) */
    ztext(zf_head, title, W / 2, ZU(66) + yo, Z_SOFT, 1);
    if (g_progress_store || g_progress_app) {
        SDL_Texture *t = g_progress_store ? about_icon() : icon_of(g_progress_app);
        SDL_Rect ir = {W / 2 - 48, 92 + yo, 96, 96};
        if (t) SDL_RenderCopy(ren, t, NULL, &ir);
        else zrr(ir.x, ir.y, 96, 96, ZU(28), Z_BADGE, 255);
        char nm[80];
        snprintf(nm, sizeof nm, "%s", g_progress_store ? STORE_NAME : g_progress_app->name);
        fit(zf_title, nm, W - 120);
        ztext(zf_title, nm, W / 2, 222 + yo, Z_TEXT, 1);
    }
    int bx = ZU(90) + xo, bw = ZU(934) - ZU(90), by = ZU(572) + yo, bh = ZU(18);
    zrr(bx, by, bw, bh, bh / 2, Z_TRACK, 255);
    if (pct > 0) zrr(bx, by, bw * pct / 100 < bh ? bh : bw * pct / 100, bh, bh / 2, Z_INK, 255);
    char b[160], pc[8];
    snprintf(b, sizeof b, "%s", text);
    snprintf(pc, sizeof pc, "%d%%", pct);
    fit(zf_meta, b, bw - 90);
    ztext(zf_meta, b, bx, ZU(626) + yo, Z_SUB, 0);
    ztext(zf_meta, pc, bx + bw, ZU(626) + yo, Z_SUB, 2);
    if (cancel_hint) { const char *k[1] = {"B"}, *l[1] = {L(T_K_CANCEL)}; zlegend(H - 30, k, l, 1); }
}

static void rz_screen(State *st) {
    r_background();
    char cnt[64];
    count_line(cnt, sizeof cnt, f_small, W - 14 - (20 + text_w(f_med, STORE_NAME)) - 24 - 14);
    if (icn_p) { size_t cl = strlen(cnt); snprintf(cnt + cl, sizeof cnt - cl, " - %s", L(T_SYNC)); }   /* aggiornamento del catalogo in sottofondo */
    r_text(f_med, STORE_NAME, 20, 24, C_TEXT, 0);
    int cw = text_w(f_small, cnt) + 24;
    r_rrect(W - 14 - cw, 12, cw, 24, 12, C_BADGE);
    r_text(f_small, cnt, W - 14 - cw / 2, 24, C_DIM, 1);
    r_box(8, 44, LIST_W + 12, 400, 15, C_CARD, C_EDGE);
    for (int r = 0; r < VISIBLE && st->top + r < napp; r++) {
        int i = st->top + r, y = LIST_Y + r * ROW_H;
        App *a = &apps[i];
        SDL_Color nc = C_TEXT, vc = C_DIM;
        if (i == st->sel) {
            r_rrect(LIST_X, y, LIST_W, ROW_H - 4, 15, C_SEL);
            if (st->focus == 0) nc = vc = C_ONACC; else r_rrect(LIST_X + 2, y + 2, LIST_W - 4, ROW_H - 8, 13, C_BADGE);
        }
        if (a->installed[0]) {
            SDL_Color dc = strcmp(a->status, "update") == 0 ? RGB(255, 140, 20) : C_GREEN;
            r_rrect(LIST_X + 10, y + 11, 8, 8, 4, nc.r == C_ONACC.r && nc.g == C_ONACC.g && nc.b == C_ONACC.b && st->focus == 0 && i == st->sel && strcmp(a->status, "update") ? C_ONACC : dc);
        }
        char nm[80];
        snprintf(nm, sizeof nm, "%s", a->name);
        fit(f_norm, nm, LIST_W - 32);
        r_text(f_norm, nm, LIST_X + 26, y + 14, nc, 0);
        char vb[40];
        snprintf(vb, sizeof vb, "%s", a->version);
        int vroom = LIST_W - 24 - text_w(f_norm, nm) - 16;
        if (text_w(f_small, vb) > vroom && strlen(vb) > 5 && vb[0] == '2' && vb[1] == '0' && isdigit((unsigned char)vb[2]) && isdigit((unsigned char)vb[3]) && vb[4] == '.')
            memmove(vb, vb + 2, strlen(vb + 2) + 1);
        if (text_w(f_small, vb) > vroom) { char *cut = strrchr(vb, '-'); if (!cut) cut = strrchr(vb, '+'); if (cut && cut != vb) *cut = 0; }
        if (text_w(f_small, vb) <= vroom) r_text(f_small, vb, LIST_X + LIST_W - 10, y + 14, vc, 2);
    }
    if (st->top > 0) r_text(f_small, "<", LIST_X + 40, 432, C_DIM, 1);
    if (st->top + VISIBLE < napp) r_text(f_small, ">", LIST_X + LIST_W - 40, 432, C_DIM, 1);
    if (st->top > 0 || st->top + VISIBLE < napp) r_text(f_small, "...", LIST_X + LIST_W / 2, 430, C_DIM, 1);

    r_box(CARD_X - 4, 44, CARD_W + 8, 400, 15, C_CARD, C_EDGE);
    if (napp > 0) {
        App *a = &apps[st->sel];
        int ix = CARD_X + 14, iy = CARD_Y + 14;
        SDL_Texture *t = icon_of(a);
        SDL_Rect ir = {ix, iy, 128, 128};
        if (t) SDL_RenderCopy(ren, t, NULL, &ir);
        else {
            r_rrect(ix, iy, 128, 128, 20, C_BTN);
            char ch[2] = {a->name[0], 0};
            r_text(f_big, ch, ix + 64, iy + 64, C_BTNT, 1);
        }
        int tx = ix + 128 + 16, ty = iy + 2, maxw = CARD_X + CARD_W - 14 - tx, vcol = 82;
        char nm[80];
        snprintf(nm, sizeof nm, "%s", a->name);
        fit(f_big, nm, maxw);
        draw_text(f_big, nm, tx, ty, C_TEXT, 0);
        draw_text(f_small, strcmp(a->type, "ports") == 0 ? L(T_PORT) : strcmp(a->type, "tools") == 0 ? L(T_TOOL) : L(T_APP), tx, ty + 32, C_DIM, 0);
        char v[96];
        int yy = ty + 58;
        {
            draw_text(f_small, L(T_VERSION), tx, yy, C_DIM, 0);
            snprintf(v, sizeof v, "%s", a->version); fit(f_norm, v, maxw - vcol);
            draw_text(f_norm, v, tx + vcol, yy - 2, C_TEXT, 0);
            yy += 22;
            draw_text(f_small, L(T_DEVELOPER), tx, yy, C_DIM, 0);
            snprintf(v, sizeof v, "%s", a->author); fit(f_norm, v, maxw - vcol);
            draw_text(f_norm, v, tx + vcol, yy - 2, C_TEXT, 0);
            yy += 22;
            draw_text(f_small, L(T_STATE), tx, yy, C_DIM, 0);
            if (!a->installed[0]) snprintf(v, sizeof v, "%s", L(T_NOT_INST));
            else if (strcmp(a->status, "update") == 0) snprintf(v, sizeof v, "%s", L(T_UPD_NOW));
            else snprintf(v, sizeof v, "%s", L(T_INST));
            fit(f_norm, v, maxw - vcol);
            draw_text(f_norm, v, tx + vcol, yy - 2, !a->installed[0] ? C_TEXT : strcmp(a->status, "update") == 0 ? C_GOLD : C_GREEN, 0);
            if (a->license[0]) {
                yy += 22;
                draw_text(f_small, L(T_LICENSE), tx, yy, C_DIM, 0);
                snprintf(v, sizeof v, "%s", a->license); fit(f_norm, v, maxw - vcol);
                draw_text(f_norm, v, tx + vcol, yy - 2, C_TEXT, 0);
            }
            if (a->downloads >= 0) {
                yy += 22;
                draw_text(f_small, L(T_DOWNLOADS), tx, yy, C_DIM, 0);
                snprintf(v, sizeof v, "%ld", a->downloads);
                draw_text(f_norm, v, tx + vcol, yy - 2, C_TEXT, 0);
            }
            if (a->tested[0]) {
                yy += 24;
                draw_text(f_small, L(T_TESTED), tx, yy + 2, C_DIM, 0);
                int cx = tx + vcol;
                static const char *const sys[2] = {"zyperos", "darkos"};
                for (int i = 0; i < 2; i++) {
                    if (!in_list(a->tested, sys[i])) continue;
                    SDL_Color bg = i == 0 ? RGB(190, 242, 60) : RGB(128, 90, 213), fg = i == 0 ? RGB(17, 19, 16) : RGB(255, 255, 255);
                    int tw = text_w(f_small, env_label(sys[i]));
                    r_rrect(cx, yy, tw + 12, 18, 9, bg);
                    r_text(f_small, env_label(sys[i]), cx + 6 + tw / 2, yy + 9, fg, 1);
                    cx += tw + 20;
                }
            }
        }
        int dy = iy + 128 + 22;
        if (yy + 28 > dy) dy = yy + 28;
        draw_wrapped(f_norm, lang && a->desc_it[0] ? a->desc_it : a->desc, CARD_X + 14, dy, CARD_W - 28, (CARD_Y + CARD_H - 52 - dy) / (TTF_FontHeight(f_norm) + 2), C_TEXT);
        int kinds[3], n = buttons(a, kinds);
        int bx = CARD_X + CARD_W - 14, by = CARD_Y + CARD_H - 44;
        for (int i = n - 1; i >= 0; i--) {
            int w = kinds[i] == BTN_PRIMARY ? 120 : 100;
            bx -= w;
            const char *lb = kinds[i] == BTN_PRIMARY ? primary_label(a) : kinds[i] == BTN_REMOVE ? L(T_REMOVE) : L(T_LAUNCH);
            draw_button(bx, by, w, lb, kinds[i] == BTN_PRIMARY, st->focus == 1 && st->btn == i);
            bx -= 8;
        }
    } else draw_text(f_norm, L(T_NOAPPS), CARD_X + 14, CARD_Y + 14, C_TEXT, 0);
    int hx = 20;
    hx = r_hint(hx, H - 18, "A", st->focus == 0 ? L(T_R_ACTION) : L(T_R_CONFIRM));
    hx = r_hint(hx, H - 18, "B", st->focus == 0 ? L(T_K_EXIT) : L(T_K_BACK));
    if (st->focus == 0) { hx = r_hint(hx, H - 18, "Start", L(T_SETTINGS)); if (count_updates()) r_hint(hx, H - 18, "X", L(T_UPDALL)); }
}

static void draw_screen(State *st) {
    if (zy_look) { zy_screen(st); return; }
    if (look_round) { rz_screen(st); return; }
    clear_all(C_BG);

    /* barra in alto (nel tema Cartone: striscia di cartone con la linea tratteggiata da strappare) */
    SDL_Color hd = LIGHT_THEME ? RGB(96, 72, 46) : C_DIM;
    if (LIGHT_THEME) { fill(0, 0, W, 40, C_BAR); dash_h(6, 41, W - 12, RGB(150, 112, 70)); }
    draw_text(f_small, STORE_NAME, 16, 12, hd, 0);
    int tw = text_w(f_med, L(T_LIST_TITLE));
    draw_text(f_med, L(T_LIST_TITLE), (W - tw) / 2, 9, C_TEXT, 0);
    char cnt[64];
    count_line(cnt, sizeof cnt, f_small, W - 16 - (W + text_w(f_med, L(T_LIST_TITLE))) / 2 - 12);
    if (icn_p) { size_t cl = strlen(cnt); snprintf(cnt + cl, sizeof cnt - cl, " - %s", L(T_SYNC)); }   /* aggiornamento del catalogo in sottofondo */
    draw_text(f_small, cnt, W - 16, 12, hd, 1);

    /* lista */
    for (int r = 0; r < VISIBLE && st->top + r < napp; r++) {
        int i = st->top + r, y = LIST_Y + r * ROW_H;
        App *a = &apps[i];
        if (LIGHT_THEME && i != st->sel) dash_h(LIST_X + 4, y + ROW_H - 3, LIST_W - 8, RGB(214, 192, 158));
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
        {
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
        }
        int dy = iy + 128 + 22;   /* la descrizione sta sotto l'ultima riga delle informazioni */
        if (yy + 28 > dy) dy = yy + 28;
        draw_wrapped(f_norm, lang && a->desc_it[0] ? a->desc_it : a->desc, CARD_X + 14, dy, CARD_W - 28, (CARD_Y + CARD_H - 52 - dy) / (TTF_FontHeight(f_norm) + 2), C_TEXT);   /* mai sopra ai pulsanti */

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
    if (LIGHT_THEME) dash_h(6, H - 30, W - 12, RGB(150, 112, 70));
    draw_text(f_small, st->focus == 0 ? L(T_HINT_LIST) : L(T_HINT_BTN),
              14, H - 22, hd, 0);
    if (st->focus == 0 && count_updates()) { char xl[64]; snprintf(xl, sizeof xl, "X: %s", L(T_UPDALL)); draw_text(f_small, xl, W - 14, H - 22, hd, 1); }
}

static void draw_modal(const char *l1, const char *l2) {
    if (zy_look) { zy_modal(l1, l2); return; }
    int w = 420, h = 110, x = (W - w) / 2, y = (H - h) / 2;
    if (look_round) r_box(x, y, w, h, 15, C_CARD, C_EDGE);
    else { fill(x - 3, y - 3, w + 6, h + 6, C_BORDER);
    fill(x, y, w, h, C_CARD); }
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
    if (zy_look) { zy_progress(title, pct, text, g_cancel_hint && pct < CANCEL_UNTIL); present(); return; }
    int w = 420, h = 120, x = (W - w) / 2, y = (H - h) / 2;
    if (look_round) r_box(x, y, w, h, 15, C_CARD, C_EDGE);
    else { fill(x - 3, y - 3, w + 6, h + 6, C_BORDER);
    fill(x, y, w, h, C_CARD); }
    char a[160], b[160];
    snprintf(a, sizeof a, "%s", title);
    snprintf(b, sizeof b, "%s", text);
    fit(f_med, a, w - 30);
    fit(f_small, b, w - 30);
    draw_text(f_med, a, x + 16, y + 14, C_TEXT, 0);
    if (look_round) { r_rrect(x + 16, y + 50, w - 32, 20, 10, C_BADGE); if (pct > 0) r_rrect(x + 16, y + 50, (w - 32) * pct / 100 < 20 ? 20 : (w - 32) * pct / 100, 20, 10, C_SEL); }
    else {
    fill(x + 16, y + 50, w - 32, 20, C_BG);
    frame(x + 16, y + 50, w - 32, 20, C_SELB);
    fill(x + 18, y + 52, (w - 36) * pct / 100, 16, C_GREEN);
    }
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
    zm_sel = zm_lose ? 0 : 1;   /* il cursore parte sull'azione principale; solo quando fa perdere qualcosa (Rimuovi) sta su Annulla, la risposta sicura a sinistra */
    SDL_Event e;
    for (;;) {
        draw_screen(st);
        zm_kind = 1;
        draw_modal(l1, l2);
        zm_kind = 0;
        if (!zy_look) draw_text(f_small, L(T_YESNO), (W - 420) / 2 + 16, (H - 110) / 2 + 84, C_GOLD, 0);
        present();
        if (once) return 0;
        for (int again = 0; !again;) {
            if (!SDL_WaitEvent(&e)) return 0;
            if (e.type == SDL_QUIT) exit(changed ? 77 : 0);
            if (e.type != SDL_KEYDOWN || e.key.repeat) continue;
            SDL_Keycode k = e.key.keysym.sym;
            if (zy_look && (k == SDLK_LEFT || k == SDLK_RIGHT)) { zm_sel = !zm_sel; again = 1; }
            else if (k == SDLK_RETURN || k == SDLK_KP_ENTER) return zy_look ? zm_sel : 1;
            else if (k == SDLK_ESCAPE) return 0;
        }
    }
}

static void update_all(State *st);
static void clamp(State *st);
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
    zm_title = remove_it ? L(T_REMOVE) : upd ? L(T_UPDATE) : L(T_INSTALL); zm_word = zm_title; zm_name = name; zm_lose = remove_it;
    int okc = confirm(st, q, remove_it ? L(T_FILES_DEL) : upd ? vv : strcmp(apps[st->sel].type, "ports") == 0 ? L(T_IN_PORTS) : strcmp(apps[st->sel].type, "tools") == 0 ? L(T_IN_TOOLS) : L(T_IN_ES));
    zm_title = zm_word = zm_name = NULL; zm_lose = 0;
    if (!okc) return;
    g_st = st; g_progress_app = a; g_progress_store = 0;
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
            g_progress_app = NULL;
            draw_screen(st);
            present();
            st->focus = 0;
            return;
        }
    }

    load_apps();
    for (int i = 0; i < napp; i++)
        if (strcmp(apps[i].id, id) == 0) st->sel = i;
    g_progress_app = st->sel >= 0 && st->sel < napp ? &apps[st->sel] : NULL;   /* dopo il reload conta la posizione nuova */
    if (rc == RUN_CANCELLED) {  /* annullato con B: si torna alla lista, niente da dire */
        g_progress_app = NULL;
        draw_screen(st);
        present();
        st->focus = 0;
        return;
    } else if (rc == 0) {
        changed = 1;
        draw_progress(remove_it ? L(T_REMOVING) : L(T_INSTALLING), 100, name);   /* a fine lavoro la barra e' piena, qualunque sia l'ultimo P del client */
        if (!once) SDL_Delay(450);
        draw_screen(st);
        draw_modal(remove_it ? L(T_REMOVED_OK) : L(T_INSTALLED_OK), remove_it ? name : L(T_SEE_ES));
    } else {
        draw_screen(st);
        draw_modal(L(T_WRONG), out[0] ? out : L(T_CHECK_NET));
    }
    present();
    wait_ok();
    g_progress_app = NULL;
    st->focus = 0;
}

/* aggiorna una dopo l'altra tutte le app con una nuova versione */
/* nomi separati da virgole che stanno in "budget" caratteri; i restanti diventano ", +N" (con tante app il testo usciva dal riquadro) */
static void name_list(char *out, size_t outn, char (*nm)[64], int n, int budget) {
    size_t len = 0;
    out[0] = 0;
    for (int k = 0; k < n; k++) {
        size_t add = strlen(nm[k]) + (k ? 2 : 0);
        if (k && len + add > (size_t)budget) { snprintf(out + len, outn - len, ", +%d", n - k); return; }
        if (len + add + 1 >= outn) break;
        len += (size_t)snprintf(out + len, outn - len, "%s%s", k ? ", " : "", nm[k]);
    }
}

static void update_all(State *st) {
    int ids[MAX_APPS], n = 0;
    char idv[MAX_APPS][48], names[MAX_APPS][64];
    for (int i = 0; i < napp; i++)
        if (apps[i].installed[0] && !strcmp(apps[i].status, "update") && n < MAX_APPS) { ids[n] = i; snprintf(idv[n], 48, "%s", apps[i].id); snprintf(names[n], 64, "%s", apps[i].name); n++; }
    if (!n) return;
    char q[160];
    snprintf(q, sizeof q, L(T_Q_UPDALL), n);
    zm_title = L(T_UPDALL); zm_word = L(T_UPDATE); zm_name = NULL; zm_lose = 0;
    char lst[300] = "", dd[360];
    name_list(lst, sizeof lst, names, n, 52);
    snprintf(dd, sizeof dd, STR[T_UPDALL_DESC][lang], lst);
    int sel0 = st->sel;
    int ok = confirm(st, q, dd);
    zm_title = zm_word = NULL;
    if (!ok) return;
    g_st = st;
    int done = 0, failed = 0;
    char out[512], bad[200] = "", badn[MAX_APPS][64]; int nbad = 0;
    for (int k = 0; k < n; k++) {
        st->sel = ids[k];   /* l'icona e il nome nella pagina di avanzamento sono quelli dell'app in corso */
        g_progress_app = &apps[ids[k]]; g_progress_store = 0;
        char title[96], args[128];
        snprintf(title, sizeof title, L(T_UPDATING_N), k + 1, n);
        snprintf(args, sizeof args, "install %s", idv[k]);
        draw_progress(title, 0, names[k]);
        int rc = run_client_c(args, out, sizeof out, title, 0);
        if (rc == 0) { done++; changed = 1; draw_progress(title, 100, names[k]); if (!once) SDL_Delay(200); }
        else { failed++; snprintf(badn[nbad++], 64, "%s", names[k]); }
    }
    load_apps();
    g_progress_app = NULL;
    st->sel = sel0 < napp ? sel0 : 0; st->top = 0; st->focus = 0; clamp(st);
    name_list(bad, sizeof bad, badn, nbad, 40);
    char m1[96], m2[240] = "";
    snprintf(m1, sizeof m1, L(T_UPDALL_OK), done);
    if (failed) snprintf(m2, sizeof m2, "%s: %s", (snprintf(q, sizeof q, L(T_UPDALL_FAIL), failed), q), bad);
    draw_screen(st);
    draw_modal(failed && !done ? L(T_WRONG) : m1, m2);
    present();
    wait_ok();
}

static void panel(int x, int y, int w, int h, const char *title) {
    if (look_round) r_box(x, y, w, h, 15, C_CARD, C_EDGE);
    else { fill(x - 3, y - 3, w + 6, h + 6, C_BORDER);
    fill(x, y, w, h, C_CARD); }
    draw_text(f_med, title, x + 16, y + 12, C_TEXT, 0);
    fill(x + 16, y + 40, w - 32, 1, C_BORDER);
}

/* icona dello store per Informazioni: su ZyperOS quella in uso nel sistema (scelta nelle Impostazioni); altrimenti, o se manca, store-icon.png accanto al client */
static SDL_Texture *about_icon(void) {
    static SDL_Texture *t = NULL;
    static int tried = 0;
    if (tried) return t;
    tried = 1;
    char path[PATH_MAX + 32];
    snprintf(path, sizeof path, "%s", client);
    char *sl = strrchr(path, '/');
    snprintf(sl ? sl + 1 : path, 32, "store-icon.png");
    SDL_Surface *su = zy_env ? IMG_Load(ZY_ICON) : NULL;   /* su ZyperOS: l'icona che il sistema mostra per lo store (col suo accent) */
    if (!su) su = IMG_Load(path);
    if (!su) return NULL;
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");   /* 256 px ridotta a 64: morbida */
    t = SDL_CreateTextureFromSurface(ren, su);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    SDL_FreeSurface(su);
    return t;
}

#define ABOUT_BY "by JostenSyon"
#define ABOUT_LINK "github.com/JostenSyon/r36s-store"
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
    SDL_Texture *ic = about_icon();
    if (zy_look) {   /* come Informazioni della Toolbox: icona, titolo con versione, descrizione, by, link */
        zframe(L(T_ABOUT), NULL);
        int cx = W / 2, y = zp_y0 + 14;
        if (ic) { SDL_Rect d = {cx - 32, y, 64, 64}; SDL_RenderCopy(ren, ic, NULL, &d); }
        y += ic ? 64 + 20 : 20;
        ztext(zf_head, l[0], cx, y, Z_TEXT, 1);
        y += 24;
        int n = zwrap(zf_small, l[1], cx, y, 440, 3, 20, Z_SOFT, 1);
        y += n * 20 + 16;
        ztext(zf_meta, ABOUT_BY, cx, y, Z_TEXT, 1);
        y += 24;
        ztext(zf_small, ABOUT_LINK, cx, y, Z_SUB, 1);
        y += 24;
        ztext(zf_tiny, l[2], cx, y, Z_SUB, 1);
        y += 18;
        ztext(zf_tiny, l[3], cx, y, Z_SUB, 1);
        const char *k[1] = {"A"}, *lg[1] = {L(T_K_OK)};
        zlegend(zp_cy, k, lg, 1);
        present();
        wait_ok();
        return;
    }
    draw_screen(st);
    int w = 580, h = 300, x = (W - w) / 2, y = (H - h) / 2;
    panel(x, y, w, h, L(T_ABOUT));
    int cx = x + w / 2, ty = y + 52;
    if (ic) { SDL_Rect d = {cx - 32, ty, 64, 64}; SDL_RenderCopy(ren, ic, NULL, &d); ty += 72; }
    const char *tx[5] = {l[0], l[1], ABOUT_BY, ABOUT_LINK, l[2]};
    for (int i = 0; i < 6; i++) {
        const char *t = i < 5 ? tx[i] : l[3];
        char b[200];
        snprintf(b, sizeof b, "%s", t);
        fit(f_norm, b, w - 32);
        draw_text(f_norm, b, cx - text_w(f_norm, b) / 2, ty + i * 24, i == 0 ? C_SELB : i == 3 || i >= 4 ? C_DIM : C_TEXT, 0);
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
    g_st = st; g_progress_app = NULL; g_progress_store = 1;   /* il soggetto e' lo store: mai l'app selezionata in lista */
    draw_progress(L(T_CHECKING), 0, "");
    int rc = run_client("store-update", out, sizeof out, L(T_CHECKING));
    g_progress_store = 0;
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
static void clamp(State *st);
static void settings(State *st) {
    int sel = 0;
    for (;;) {
        const char *label[6] = {L(T_LANGUAGE), L(T_THEME), L(T_STYLE), L(T_PORTS_ROW), L(T_STORE_UPD), L(T_ABOUT)};
        const char *val[6] = {lang ? "Italiano" : "English", theme == 4 ? L(T_THEME_GRAF) : theme == 3 ? L(T_THEME_CARD2) : theme == 2 ? L(T_THEME_CARD) : theme ? L(T_THEME_NEON) : L(T_THEME_TEAL),
                              look == 0 ? L(T_STYLE_NATIVE) : look == 2 ? L(T_STYLE_ROUND) : L(T_STYLE_SQUARE), zy_env ? icon_name() : ports_on() ? L(T_YES) : L(T_NO), ">", ">"};
        if (zy_env && !icon_tex) icon_apply();
        if (zy_look) {
            zframe(L(T_SETTINGS), NULL);
            for (int i = 0; i < 6; i++) {
                zrow(i, i == sel, label[i], i < 4 ? val[i] : "", 0);
                if (i == 3 && zy_env && icon_tex) {
                    SDL_Rect d = {zp_x + zp_w - zp_pad - text_w(zf_row, val[i]) - 38, zp_y0 + i * ZROW_H + (ZROW_H - 30) / 2, 30, 30};
                    SDL_RenderCopy(ren, icon_tex, NULL, &d);
                }
            }
            const char *k[2] = {"A", "B"}, *lg[2] = {L(T_K_CHANGE), L(T_K_BACK)};
            zlegend(zp_cy, k, lg, 2);
            present();
            goto zy_settings_input;
        }
        draw_screen(st);
        int w = 470, h = 342, x = (W - w) / 2, y = (H - h) / 2;
        panel(x, y, w, h, L(T_SETTINGS));
        for (int i = 0; i < 6; i++) {
            int ry = y + 52 + i * 40;
            SDL_Color lc = C_TEXT, vc2 = i < 4 ? C_SELB : C_DIM;
            if (i == sel && look_round) { r_rrect(x + 12, ry, w - 24, 34, 17, C_SEL); lc = vc2 = C_ONACC; }
            else if (i == sel) {
                fill(x + 12, ry, w - 24, 34, C_SEL);
                frame(x + 12, ry, w - 24, 34, C_SELB);
            }
            if (look_round && i != sel) vc2 = C_DIM;
            draw_text(f_norm, label[i], x + 24, ry + 8, lc, 0);
            draw_text(f_norm, val[i], x + w - 24, ry + 8, vc2, 1);
            if (i == 3 && zy_env && icon_tex) {
                SDL_Rect d = {x + w - 24 - text_w(f_norm, val[i]) - 34, ry + 1, 32, 32};
                SDL_RenderCopy(ren, icon_tex, NULL, &d);
            }
        }
        draw_text(f_small, L(T_HINT_SET), x + 16, y + h - 26, C_DIM, 0);
        present();
        zy_settings_input:
        if (once) return;
        SDL_Event e;
        if (!SDL_WaitEvent(&e)) return;
        if (e.type == SDL_QUIT) exit(changed ? 77 : 0);
        if (e.type != SDL_KEYDOWN) continue;
        SDL_Keycode k = e.key.keysym.sym;
        int act = (k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_LEFT || k == SDLK_RIGHT) && !e.key.repeat;
        if ((k == SDLK_ESCAPE || k == SDLK_F1) && !e.key.repeat) return;
        if (k == SDLK_UP && sel > 0) sel--;
        else if (k == SDLK_DOWN && sel < 5) sel++;
        else if (act && sel == 0) {
            lang = !lang;
            save_cfg();
            /* riscrive le descrizioni delle app installate nelle liste di ES; se cambia qualcosa ES va riavviato all'uscita */
            char o[128] = "";
            int n = 0;
            if (!zy_env && run_client("relang", o, sizeof o, "") == 0 && sscanf(o, "OK:RELANG %d", &n) == 1 && n > 0) changed = 1;   /* ZyperOS non ha le liste di ES */
            /* la lista non si rilegge: le descrizioni nelle due lingue ci sono gia' */
        }
        else if (act && sel == 1) { {   /* ordine: Grafite, Neon, Verde acqua, Accent, Cartone terracotta (solo ZyperOS) */
                static const int order[5] = {4, 1, 0, 2, 3};
                int n = zy_env ? 5 : 4, at = 0;
                for (int i = 0; i < n; i++) if (order[i] == theme) at = i;
                apply_theme(order[(at + (k == SDLK_LEFT ? n - 1 : 1)) % n]);
            } save_cfg(); }
        else if (act && sel == 2) { apply_look((look + (k == SDLK_LEFT ? 2 : 1)) % 3); save_cfg(); st->top = 0; clamp(st); }   /* stile: nativo, classico squadrato, classico arrotondato */
        else if (act && sel == 3 && zy_env) {
            icon_style = (icon_style + (k == SDLK_LEFT ? 2 : 1)) % 3;
            save_cfg();
            icon_apply();
        }
        else if (act && sel == 3) { set_ports(!ports_on()); }
        else if (act && sel == 4 && (k == SDLK_RETURN || k == SDLK_KP_ENTER)) { store_update(st); }
        else if (act && sel == 5 && (k == SDLK_RETURN || k == SDLK_KP_ENTER)) { about(st); }
    }
}

static void clamp(State *st) {
    if (st->sel < 0) st->sel = 0;
    if (st->sel >= napp) st->sel = napp - 1;
    if (st->sel < 0) st->sel = 0;
    if (st->sel < st->top) st->top = st->sel;
    if (st->sel >= st->top + VIS_ROWS) st->top = st->sel - VIS_ROWS + 1;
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

/* controllo versione dello store in sottofondo */
static int icn_reload = 0, refresh_done = 0;
static FILE *chk_p = NULL;   /* icn_p: scaricamento icone in sottofondo */
static char chk_new[64] = "";
static void icn_poll(void) {
    if (!icn_p) return;
    struct pollfd pf = {fileno(icn_p), POLLIN | POLLHUP, 0};
    if (poll(&pf, 1, 0) <= 0) return;
    char line[64];
    if (fgets(line, sizeof line, icn_p)) {   /* una riga alla volta, senza bloccare: CHANGED = catalogo nuovo dalla rete */
        if (!strncmp(line, "WIFI", 4)) g_startmsg = L(T_WIFI);   /* il client dice a che punto e': in attesa del Wi-Fi, poi scarica */
        if (!strncmp(line, "DOWNLOAD", 8)) g_startmsg = L(T_CAT_DL);
        if (!strncmp(line, "CHANGED", 7)) { icn_reload = 1; g_startmsg = L(T_CAT_UPD); }
        if (!strncmp(line, "SAME", 4) || !strncmp(line, "FAILED", 6)) g_startmsg = L(T_LOADING);
        if (!strncmp(line, "CHANGED", 7) || !strncmp(line, "SAME", 4) || !strncmp(line, "FAILED", 6)) refresh_done = 1;
        return;
    }
    pclose(icn_p);
    icn_p = NULL;
    for (int i = 0; i < napp; i++) if (!apps[i].tex) apps[i].tex_tried = 0;   /* icone arrivate: riprova a caricarle */
}
static void chk_poll(void) {
    if (!chk_p) return;
    struct pollfd pf = {fileno(chk_p), POLLIN, 0};
    if (poll(&pf, 1, 0) <= 0) return;
    char line[200];
    if (fgets(line, sizeof line, chk_p)) {
        line[strcspn(line, "\r\n")] = 0;
        if (!strncmp(line, "OK:NEW ", 7)) snprintf(chk_new, sizeof chk_new, "%s", line + 7);
    }
    pclose(chk_p);
    chk_p = NULL;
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

    if (!getenv("R36S_UI_SHOT") && !getenv("R36S_UI_KEYS")) {
        /* subito, prima ancora della grafica: un processo scarica il catalogo nuovo (poi le icone mancanti) e un altro controlla la versione dello store,
         * mentre qui si prepara lo schermo. Quando arriva la lista il catalogo e' gia' aggiornato (se la rete risponde) */
        char cmd[2 * PATH_MAX + 200];
        snprintf(cmd, sizeof cmd, "python3 '%s' store-check 2>/dev/null", client);
        chk_p = popen(cmd, "r");
        snprintf(cmd, sizeof cmd, "python3 '%s' refresh 2>/dev/null; R36S_QUICK=1 python3 '%s' icons 2>/dev/null", client, client);
        icn_p = popen(cmd, "r");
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
        int pw = 640, ph = 480;
        if (getenv("R36S_UI_PANEL")) sscanf(getenv("R36S_UI_PANEL"), "%dx%d", &pw, &ph);   /* prova: schermo di un'altra misura */
        phys_w = pw; phys_h = ph;
        shot_surf = SDL_CreateRGBSurfaceWithFormat(0, pw, ph, 32, SDL_PIXELFORMAT_ARGB8888);
        ren = shot_surf ? SDL_CreateSoftwareRenderer(shot_surf) : NULL;
        if (!ren) return 3;
    } else {
        Uint32 wf = 0;
#ifndef __APPLE__
        wf = SDL_WINDOW_FULLSCREEN_DESKTOP;
#endif
        win = SDL_CreateWindow(STORE_NAME, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 640, 480, wf);
        if (!win) {
            fprintf(stderr, "SDL_CreateWindow: %s\n", SDL_GetError());
            return 3;
        }
        ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
        if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
        if (!ren) return 3;
    }
    if (!shot) SDL_GetRendererOutputSize(ren, &phys_w, &phys_h);
    canvas_for(phys_w, phys_h);
    canvas_apply();
    fprintf(stderr, "schermo %dx%d, tela nativa %dx%d\n", phys_w, phys_h, LW, LH);
    SDL_ShowCursor(SDL_DISABLE);

    f_small = open_font(12);
    f_norm = open_font(14);
    f_med = open_font(16);
    f_big = open_font(24);
    if (!f_small || !f_norm || !f_med || !f_big) {
        fprintf(stderr, "font non trovato (usa R36S_FONT)\n");
        return 3;
    }

    round_fonts_init();   /* Lexend piccolo per il classico arrotondato */
    zy_fonts();   /* i font ZyperOS servono allo stile nativo (si puo' cambiare nelle Impostazioni); se mancano si usano quelli dello store */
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
    {   /* R36S_UI_POPUP="Titolo|Testo": una finestra nello stile nativo di ZyperOS per 5 s (le app di terzi la usano per avvisare), poi esce */
        const char *pp = getenv("R36S_UI_POPUP");
        if (pp && *pp) {
            char buf[400];
            snprintf(buf, sizeof buf, "%s", pp);
            char *bar = strchr(buf, '|');
            const char *title = buf, *txt = "";
            const char *hint = NULL;
            if (bar) { *bar = 0; txt = bar + 1; char *b2 = strchr((char *)txt, '|'); if (b2) { *b2 = 0; hint = b2 + 1; } }
            apply_look(0);
            {   /* come la finestra di sistema: chiaro o scuro, accent, tono dello sfondo (3 per tema) e angoli scelti in ZyperOS (R36S_* da zy_look.py) */
                static const unsigned GL[3] = {0xe6e4da, 0xe3e3e1, 0xdde2e7}, GD[3] = {0x111310, 0x0e1526, 0x1e2120};
                const char *e = getenv("R36S_THEME_DEFAULT"), *tn = getenv("R36S_TONE"), *cn = getenv("R36S_CORNERS");
                int dark = e && atoi(e) == 1, tone = tn ? atoi(tn) - 1 : 0;
                if (tone < 0 || tone > 2) tone = 0;
                apply_theme(dark ? 1 : 2);   /* 2 = chiaro con l'accent del sistema; 1 = scuro (l'accent lo mettiamo noi sotto) */
                SDL_Color acc = accent;
                unsigned g = dark ? GD[tone] : GL[tone], g0 = dark ? GD[0] : GL[0];
                int d[3] = {(int)((g >> 16) & 255) - (int)((g0 >> 16) & 255), (int)((g >> 8) & 255) - (int)((g0 >> 8) & 255), (int)(g & 255) - (int)(g0 & 255)};
                #define SH(c, k) RGB(((c).r + (int)(d[0] * (k)) < 0 ? 0 : (c).r + (int)(d[0] * (k)) > 255 ? 255 : (c).r + (int)(d[0] * (k))), \
                                     ((c).g + (int)(d[1] * (k)) < 0 ? 0 : (c).g + (int)(d[1] * (k)) > 255 ? 255 : (c).g + (int)(d[1] * (k))), \
                                     ((c).b + (int)(d[2] * (k)) < 0 ? 0 : (c).b + (int)(d[2] * (k)) > 255 ? 255 : (c).b + (int)(d[2] * (k))))
                Z_BG = ZHEX(g); Z_PANEL = SH(Z_PANEL, 0.7f); Z_LINE = SH(Z_LINE, 1); Z_BADGE = SH(Z_BADGE, 1);
                Z_PILL = acc;
                zp_square = cn && !strcmp(cn, "square"); zp_accent = 1;
            }
            Uint32 t0 = SDL_GetTicks();
            do {
                SDL_PumpEvents();
                set_color(Z_BG);
                SDL_RenderClear(ren);
                zy_popup(title, hint ? 300 : 210);
                int ph = hint ? 300 : 210, y0 = (H - ph) / 2;
                zwrap(zf_meta, txt, W / 2, y0 + (hint ? 100 : 92), 420, 3, 28, Z_SUB, 1);
                if (hint) zwrap(zf_small, hint, W / 2, y0 + ph - 100, 420, 4, 22, Z_SUB, 1);   /* il consiglio sta in basso, piu' piccolo */
                SDL_RenderPresent(ren);
                if (shot) { SDL_SaveBMP(shot_surf, shot); return 0; }
                SDL_Delay(100);
            } while (SDL_GetTicks() - t0 < 5000);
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
    splash_bar = 1;
    g_startmsg = L(T_LOADING);   /* come prima: "Carico il catalogo..." per tutto l'avvio */
    splash(g_startmsg);
    while (icn_p && !refresh_done && SDL_GetTicks() - t_splash < 15000) {   /* il catalogo si sta scaricando (di solito meno di 1 s; se il Wi-Fi si sta ancora collegando lo dice): al massimo 15 s, poi parte con la copia salvata e il catalogo nuovo arriva dopo */
        SDL_PumpEvents();
        icn_poll();
        splash(g_startmsg);
        SDL_Delay(50);
    }
    load_apps();
    icn_reload = 0;   /* se e' arrivato prima della lista, la lista lo usa gia' */
    if (getenv("R36S_UI_SHOT") || getenv("R36S_UI_KEYS")) splash_bar = 0;   /* altrimenti la barra resta fino alla fine dei controlli di avvio (si spegne dopo 'ports') */
    if (!getenv("R36S_UI_SHOT") && !getenv("R36S_UI_KEYS")) {
        /* con KMS a doppio buffer un solo frame puo' non arrivare a video (e il buffer dopo il flip e' indefinito):
         * si ridisegna il logo intero ogni 60 ms fino a 1,6 s */
        while (SDL_GetTicks() - t_splash < 1600) {
            SDL_PumpEvents();
            splash(g_startmsg);
            SDL_Delay(60);
        }
    }
    fprintf(stderr, "splash: logo %s, %u ms, driver %s\n", splash_ok ? "caricato" : "NON caricato", SDL_GetTicks() - t_splash, SDL_GetCurrentVideoDriver());
    State st = {0, 0, 0, 0, 0};
    const char *e;
    if ((e = getenv("R36S_UI_SELECT"))) st.sel = atoi(e);
    if ((e = getenv("R36S_UI_FOCUS"))) st.focus = atoi(e);
    if ((e = getenv("R36S_UI_SCROLL"))) st.dscroll = atoi(e);   /* prova: riga da cui parte la descrizione nel dettaglio (999 = in fondo) */
    clamp(&st);

    if (shot && getenv("R36S_UI_SYNC")) icn_p = popen("sleep 3", "r");   /* prova: mostra l'indicatore di aggiornamento */
    if (shot) { /* prova: una schermata su file e basta */
        const char *open_ = getenv("R36S_UI_OPEN");
        once = open_ != NULL;
        if (getenv("R36S_UI_SPLASH")) splash(getenv("R36S_UI_SPLASH")[0] == '2' ? L(T_BYE) : L(T_LOADING));
        else if (open_ && !strcmp(open_, "settings")) settings(&st);
        else if (open_ && !strcmp(open_, "about")) about(&st);
        else if (open_ && !strcmp(open_, "updall")) { update_all(&st); }
        else if (open_ && !strcmp(open_, "confirm")) { zm_title = L(T_INSTALL); zm_word = zm_title; zm_name = "OpenHomeNX"; zm_sel = getenv("R36S_UI_SEL") ? atoi(getenv("R36S_UI_SEL")) : 1; zm_kind = 1; draw_screen(&st); draw_modal("Install OpenHomeNX?", L(T_IN_PORTS)); zm_kind = 0; }
        else if (open_ && !strcmp(open_, "confirm-remove")) { zm_title = L(T_REMOVE); zm_word = zm_title; zm_name = "OpenHomeNX"; zm_lose = 1; zm_sel = 1; zm_kind = 1; draw_screen(&st); draw_modal("Remove OpenHomeNX?", L(T_FILES_DEL)); zm_kind = 0; }
        else if (open_ && !strcmp(open_, "progress")) { g_st = &st; g_progress_store = getenv("R36S_UI_STORE") != NULL; g_progress_app = g_progress_store ? NULL : napp ? &apps[st.sel] : NULL; g_cancel_hint = getenv("R36S_UI_PCT") ? atoi(getenv("R36S_UI_PCT")) < CANCEL_UNTIL : 1; draw_progress(getenv("R36S_UI_TITLE") ? getenv("R36S_UI_TITLE") : L(T_INSTALLING), getenv("R36S_UI_PCT") ? atoi(getenv("R36S_UI_PCT")) : 45, getenv("R36S_UI_TEXT") ? getenv("R36S_UI_TEXT") : "Toolbox"); }
        else if (open_ && !strcmp(open_, "confirm-updall")) { zm_title = L(T_UPDALL); zm_word = L(T_UPDATE); zm_sel = 1; zm_kind = 1; draw_screen(&st); draw_modal("Update all", apps[0].desc); zm_kind = 0; }
        else if (open_ && !strcmp(open_, "done")) { draw_screen(&st); draw_modal(L(T_INSTALLED_OK), L(T_SEE_ES)); }
        else if (open_ && !strcmp(open_, "error")) { draw_screen(&st); draw_modal(L(T_WRONG), L(T_CHECK_NET)); }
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
        char o[200] = "";
        /* prima volta: mettere lo store anche in Ports? */
        o[0] = 0;
        splash_bar = 1;   /* controllo locale, veloce: la barra resta viva */
        int pr = run_client("ports", o, sizeof o, "");
        splash_bar = 0;
        if (pr == 0 && !strncmp(o, "OK:ask", 6)) {
            if (confirm(&st, L(T_Q_PORTS1), L(T_Q_PORTS2))) set_ports(1);
            else run_client("ports no", o, sizeof o, "");
        }
    }
    int run = 1, launching = 0;
    while (run) {
        draw_screen(&st);
        present();
        SDL_Event ev;
        int had_icn = icn_p != NULL;
        icn_poll();
        if (had_icn && !icn_p) continue;   /* finito: si ridisegna subito, senza aspettare un tasto (altrimenti 'sync...' resta finche' non si preme qualcosa) */
        if (icn_reload && st.focus == 0) {   /* catalogo aggiornato in sottofondo: rilegge la lista tenendo la stessa app selezionata */
            icn_reload = 0;
            char keep[64] = "";
            if (st.sel >= 0 && st.sel < napp) snprintf(keep, sizeof keep, "%s", apps[st.sel].id);
            load_apps();
            for (int i = 0; keep[0] && i < napp; i++) if (!strcmp(apps[i].id, keep)) st.sel = i;
            clamp(&st);
            for (int i = 0; i < napp; i++) apps[i].tex_tried = 0;
            continue;
        }
        if (chk_p || icn_p) {
            chk_poll();
            if (chk_new[0] && st.focus == 0) {   /* risposta arrivata: la domanda solo a lista libera (non nel dettaglio) */
                char m[128];
                snprintf(m, sizeof m, L(T_Q_NEWSTORE1), chk_new);
                chk_new[0] = 0;
                if (confirm(&st, m, L(T_Q_NEWSTORE2))) {
                    store_update(&st);
                    exit(changed ? 77 : 0);
                }
                continue;
            }
            if (!SDL_WaitEventTimeout(&ev, 250)) continue;
        } else if (chk_new[0] && st.focus == 0) {
            char m[128];
            snprintf(m, sizeof m, L(T_Q_NEWSTORE1), chk_new);
            chk_new[0] = 0;
            if (confirm(&st, m, L(T_Q_NEWSTORE2))) {
                store_update(&st);
                exit(changed ? 77 : 0);
            }
            continue;
        } else if (!SDL_WaitEvent(&ev)) break;
        do {
            if (ev.type == SDL_QUIT) {
                run = 0;
            } else if (ev.type == SDL_KEYDOWN) {
                SDL_Keycode k = ev.key.keysym.sym;
                int enter = k == SDLK_RETURN || k == SDLK_KP_ENTER;
                if (st.focus == 0) {
                    if (k == SDLK_UP) st.sel--;
                    else if (k == SDLK_DOWN) st.sel++;
                    else if (k == SDLK_PAGEUP) st.sel -= VIS_ROWS;
                    else if (k == SDLK_PAGEDOWN) st.sel += VIS_ROWS;
                    else if (k == SDLK_F1 && !ev.key.repeat) settings(&st); /* Start: il launcher lo mappa su F1 */
                    else if (k == SDLK_x && !ev.key.repeat && count_updates()) update_all(&st);   /* X: aggiorna tutte le app con una nuova versione */
                    else if (k == SDLK_RIGHT && napp > 0 && 1) { st.focus = 1; st.dscroll = 0; st.btn = primary_index(&apps[st.sel]); }
                    else if (enter && napp > 0 && !ev.key.repeat) { if (zy_look) { st.focus = 1; st.dscroll = 0; st.btn = primary_index(&apps[st.sel]); } else do_action(&st, 0); }
                    else if (k == SDLK_ESCAPE && !ev.key.repeat) run = 0;
                } else {
                    int kinds[3], n = buttons(&apps[st.sel], kinds);
                    if (k == SDLK_F1 && !ev.key.repeat) settings(&st);
                    else if (zy_look && k == SDLK_UP) { if (st.dscroll > 0) st.dscroll--; }
                    else if (zy_look && k == SDLK_DOWN) st.dscroll++;   /* il disegno lo ferma all'ultima riga */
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
