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
    char icon[512], desc[512], license[64], where[160], launch[512];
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

static void apply_theme(int t) {
    theme = t ? 1 : 0;
    if (!theme) {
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
       T_SETTINGS, T_LANGUAGE, T_THEME, T_STORE_UPD, T_ABOUT, T_THEME_TEAL, T_THEME_NEON, T_HINT_SET,
       T_CHECKING, T_UPTODATE, T_UPDATED, T_ABOUT_VER, T_ABOUT_CAT, T_ABOUT_APPS, T_ABOUT_BUILTIN, T_ABOUT_DESC, T_BYE, T_REFRESHING, T_LAUNCHING, T_SRC_ONLINE, T_SRC_CACHE,
       T_PORTS_ROW, T_YES, T_NO, T_Q_PORTS1, T_Q_PORTS2, T_Q_NEWSTORE1, T_Q_NEWSTORE2,
       T_COUNT };

static const char *STR[T_COUNT][2] = {
    [T_TAGLINE] = {"Homebrew and tools for R36S", "Homebrew e strumenti per R36S"},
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
    [T_HINT_SET] = {"Up/Down: choose   A or Left/Right: change   B or Start: back", "Su/Giu: scegli   A o Sinistra/Destra: cambia   B o Start: indietro"},
    [T_CHECKING] = {"Checking for updates...", "Cerco aggiornamenti..."},
    [T_UPTODATE] = {"The store is up to date", "Lo store e' aggiornato"},
    [T_UPDATED] = {"Updated to %s. Open the store again.", "Aggiornato alla %s. Riapri lo store."},
    [T_ABOUT_VER] = {"R36S Store %s", "R36S Store %s"},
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
    [T_Q_PORTS1] = {"Show R36S Store in Ports too?", "Mostrare R36S Store anche in Ports?"},
    [T_Q_PORTS2] = {"A shortcut is added to the Ports menu", "Si aggiunge un collegamento al menu Ports"},
    [T_Q_NEWSTORE1] = {"Store %s is available", "Disponibile lo store %s"},
    [T_Q_NEWSTORE2] = {"Update now?", "Aggiornare ora?"},
    [T_ABOUT_DESC] = {"Install homebrew and tools on R36S with one click.", "Installa homebrew e strumenti su R36S con un click."},
};

static int lang = 0; /* 0 = English (default), 1 = Italiano */
static char store_version[32] = "0";
#define L(id) (STR[id][lang])

static const char *cfg_file(char *buf, size_t n) {
    const char *r = getenv("R36S_ROOT"), *h = getenv("HOME");
    snprintf(buf, n, "%s/.r36s-store.cfg", r && *r ? r : h && *h ? h : "/tmp");
    return buf;
}

/* impostazioni in <HOME>/.r36s-store.cfg: righe lang=en|it e theme=0|1 (lette anche dal client python) */
static void load_cfg(void) {
    char f[PATH_MAX], line[128];
    int t = 1, lg = 0; /* tema predefinito: neon */
    FILE *fp = fopen(cfg_file(f, sizeof f), "r");
    if (fp) {
        while (fgets(line, sizeof line, fp)) {
            if (!strncmp(line, "lang=it", 7)) lg = 1;
            if (!strncmp(line, "theme=0", 7)) t = 0;
            if (!strncmp(line, "theme=1", 7)) t = 1;
        }
        fclose(fp);
    }
    const char *e;
    if ((e = getenv("R36S_THEME")) && *e) t = atoi(e);
    if ((e = getenv("R36S_LANG")) && *e) lg = !strcmp(e, "it");
    lang = lg;
    apply_theme(t);
}

static void save_cfg(void) {
    char f[PATH_MAX];
    FILE *fp = fopen(cfg_file(f, sizeof f), "w");
    if (fp) {
        fprintf(fp, "lang=%s\ntheme=%d\n", lang ? "it" : "en", theme);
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

static int text_w(TTF_Font *f, const char *s) {
    int w = 0, h = 0;
    TTF_SizeUTF8(f, s, &w, &h);
    return w;
}

/* disegna s con l'angolo in alto a sinistra in (x,y); right=1 allinea a destra; ritorna la larghezza */
static int draw_text(TTF_Font *f, const char *s, int x, int y, SDL_Color c, int right) {
    if (!s || !*s) return 0;
    SDL_Surface *sf = TTF_RenderUTF8_Blended(f, s, c);
    if (!sf) return 0;
    SDL_Texture *t = SDL_CreateTextureFromSurface(ren, sf);
    SDL_Rect d = {right ? x - sf->w : x, y, sf->w, sf->h};
    int w = sf->w;
    SDL_RenderCopy(ren, t, NULL, &d);
    SDL_DestroyTexture(t);
    SDL_FreeSurface(sf);
    return w;
}


static int splash_ok = 0; /* 1 se il logo e' stato caricato (per il log) */

/* schermata di avvio: sempre su nero, come il logo */
static void splash(const char *msg) {
    char path[PATH_MAX + 32];
    snprintf(path, sizeof path, "%s", client);
    char *sl = strrchr(path, '/');
    snprintf(sl ? sl + 1 : path, 32, "splash-logo.png");
    set_color(RGB(0, 0, 0));
    SDL_RenderClear(ren);
    SDL_Surface *s = IMG_Load(path);
    splash_ok = s != NULL;
    if (s) {
        SDL_Texture *t = SDL_CreateTextureFromSurface(ren, s);
        SDL_Rect d = {(W - 300) / 2, 16, 300, 300};
        SDL_RenderCopy(ren, t, NULL, &d);
        SDL_DestroyTexture(t);
        SDL_FreeSurface(s);
    } else {
        int tw = text_w(f_big, "R36S Store");
        draw_text(f_big, "R36S Store", (W - tw) / 2, 150, RGB(238, 238, 255), 0);
    }
    const char *l1 = L(T_TAGLINE), *l2 = msg;
    draw_text(f_med, l1, (W - text_w(f_med, l1)) / 2, 340, RGB(150, 152, 204), 0);
    draw_text(f_small, l2, (W - text_w(f_small, l2)) / 2, H - 34, RGB(122, 70, 230), 0);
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

/* esegue il client; le righe "P <pct> <testo>" muovono la barra, l'ultima altra riga e' il messaggio */
static int run_client(const char *args, char *out, size_t outn, const char *title) {
    char cmd[2 * PATH_MAX + 200];
    snprintf(cmd, sizeof cmd, "R36S_PROGRESS=1 R36S_LANG=%s R36S_SELF='%s' python3 '%s' %s 2>&1", lang ? "it" : "en", getenv("R36S_SELF") ? getenv("R36S_SELF") : "", client, args);
    FILE *p = popen(cmd, "r");
    if (!p) return -1;
    char line[512];
    if (out) out[0] = 0;
    while (fgets(line, sizeof line, p)) {
        line[strcspn(line, "\r\n")] = 0;
        int pct;
        if (line[0] == 'P' && line[1] == ' ' && sscanf(line + 2, "%d", &pct) == 1) {
            const char *t = strchr(line + 2, ' ');
            draw_progress(title, pct, t ? t + 1 : "");
            SDL_PumpEvents();
        } else if (out && line[0]) {
            snprintf(out, outn, "%s", line);
        }
    }
    int st = pclose(p);
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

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
        char *f[14] = {0};
        char *cur = line;
        int k = 0;
        while (k < 14) {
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

    /* barra in alto */
    draw_text(f_small, "R36S Store", 16, 12, C_DIM, 0);
    int tw = text_w(f_med, L(T_LIST_TITLE));
    draw_text(f_med, L(T_LIST_TITLE), (W - tw) / 2, 9, C_TEXT, 0);
    char cnt[32];
    snprintf(cnt, sizeof cnt, L(T_APPS_N), napp);
    draw_text(f_small, cnt, W - 16, 12, C_DIM, 1);

    /* lista */
    for (int r = 0; r < VISIBLE && st->top + r < napp; r++) {
        int i = st->top + r, y = LIST_Y + r * ROW_H;
        App *a = &apps[i];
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
        int dy = iy + 128 + 22;   /* la descrizione sta sotto l'ultima riga delle informazioni */
        if (yy + 28 > dy) dy = yy + 28;
        draw_wrapped(f_norm, a->desc, CARD_X + 14, dy, CARD_W - 28, 7, C_TEXT);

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
    draw_text(f_small, st->focus == 0 ? L(T_HINT_LIST) : L(T_HINT_BTN),
              14, H - 22, C_DIM, 0);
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

    char q[160];
    snprintf(q, sizeof q, remove_it ? L(T_Q_REMOVE) : strcmp(apps[st->sel].status, "update") == 0 ? L(T_Q_UPDATE) : L(T_Q_INSTALL), name);
    char vv[96];
    int upd = !remove_it && strcmp(a->status, "update") == 0;
    snprintf(vv, sizeof vv, "%s  ->  %s", a->installed, a->version);   // aggiornamento: dalla versione installata alla nuova
    if (!confirm(st, q, remove_it ? L(T_FILES_DEL) : upd ? vv : strcmp(apps[st->sel].type, "ports") == 0 ? L(T_IN_PORTS) : strcmp(apps[st->sel].type, "tools") == 0 ? L(T_IN_TOOLS) : L(T_IN_ES))) return;
    g_st = st;
    draw_progress(remove_it ? L(T_REMOVING) : L(T_INSTALLING), 0, name);
    int rc = run_client(args, out, sizeof out, remove_it ? L(T_REMOVING) : L(T_INSTALLING));

    load_apps();
    for (int i = 0; i < napp; i++)
        if (strcmp(apps[i].id, id) == 0) st->sel = i;
    if (rc == 0) {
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
    run_client("source", kind, sizeof kind, "");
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

/* schermata Impostazioni: lingua, tema, aggiorna lo store, informazioni */
static void settings(State *st) {
    int sel = 0;
    for (;;) {
        draw_screen(st);
        int w = 470, h = 302, x = (W - w) / 2, y = (H - h) / 2;
        panel(x, y, w, h, L(T_SETTINGS));
        const char *label[5] = {L(T_LANGUAGE), L(T_THEME), L(T_PORTS_ROW), L(T_STORE_UPD), L(T_ABOUT)};
        const char *val[5] = {lang ? "Italiano" : "English", theme ? L(T_THEME_NEON) : L(T_THEME_TEAL), ports_on() ? L(T_YES) : L(T_NO), ">", ">"};
        for (int i = 0; i < 5; i++) {
            int ry = y + 52 + i * 40;
            if (i == sel) {
                fill(x + 12, ry, w - 24, 34, C_SEL);
                frame(x + 12, ry, w - 24, 34, C_SELB);
            }
            draw_text(f_norm, label[i], x + 24, ry + 8, C_TEXT, 0);
            draw_text(f_norm, val[i], x + w - 24, ry + 8, i < 3 ? C_SELB : C_DIM, 1);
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
            if (run_client("relang", o, sizeof o, "") == 0 && sscanf(o, "OK:RELANG %d", &n) == 1 && n > 0) changed = 1;
            load_apps();
        }
        else if (act && sel == 1) { apply_theme(!theme); save_cfg(); }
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

int main(int argc, char **argv) {
    (void)argc;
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
        win = SDL_CreateWindow("R36S Store", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, W, H, wf);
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

    load_cfg();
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
