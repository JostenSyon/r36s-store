/* Toolbox: finestra nello stile di ZyperOS (prova dell'aspetto, 640x480).
 * Legge dall'ambiente (lo prepara zy_look.py): R36S_ACCENT=r,g,b  R36S_THEME_DEFAULT=1 (scuro) o 2 (chiaro)
 * R36S_CORNERS=rounded|square.  Prove: TOOLBOX_SHOT=file.bmp salva la schermata e esce; TOOLBOX_SELECT=n.
 * Tasti: Su/Giu scelgono, Invio = A, Esc = B (esce). */
#include <SDL.h>
#include <SDL_ttf.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { Uint8 r, g, b; } Col;
static SDL_Renderer *R;
static TTF_Font *F_TITLE, *F_ROW, *F_SMALL;
static int dark = 0, rounded = 1;
static Col accent = {190, 242, 60};
static Col C_BG, C_PANEL, C_TEXT, C_SUB, C_LINE, C_PILL, C_PILLTEXT, C_BADGE;

/* Colori e forme di ZyperOS (DESIGN.md: 3.2 ruoli, 6 forma). La tela di ZyperOS e' 1024x768 "unita'"; qui 640x480 = 0,625 px per unita'. */
#define U(n) ((int)((n) * 0.625f + 0.5f))
#define HEX(v) ((Col){(v) >> 16, ((v) >> 8) & 255, (v) & 255})
static Col C_EDGE;

static void theme(void) {
    if (dark) {   /* Salt & Pepper */
        C_BG = HEX(0x111310); C_PANEL = HEX(0x1d201e); C_TEXT = HEX(0xe4e2d8); C_SUB = HEX(0x969998);
        C_LINE = HEX(0x3a3e3c); C_EDGE = HEX(0x3a3e3c); C_BADGE = HEX(0x303433);
    } else {      /* Beard */
        C_BG = HEX(0xe6e4da); C_PANEL = HEX(0xf5f4ee); C_TEXT = HEX(0x1a1c1a); C_SUB = HEX(0x5a5d5a);
        C_LINE = HEX(0xc9c7bc); C_EDGE = HEX(0xc9c7bc); C_BADGE = HEX(0xd9d7cc);
    }
    C_PILL = accent; C_PILLTEXT = HEX(0x111310);   /* accent: il riempimento della riga scelta; sopra, on-accent */
}

/* rettangolo pieno con angoli arrotondati e bordi morbidi (copertura per pixel agli angoli) */
static void rrect(int x, int y, int w, int h, int rad, Col c, int alpha) {
    if (!rounded) rad = 0;
    if (rad > w / 2) rad = w / 2;
    if (rad > h / 2) rad = h / 2;
    SDL_SetRenderDrawBlendMode(R, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(R, c.r, c.g, c.b, alpha);
    SDL_Rect a = {x + rad, y, w - 2 * rad, h}, b = {x, y + rad, rad, h - 2 * rad}, d = {x + w - rad, y + rad, rad, h - 2 * rad};
    SDL_RenderFillRect(R, &a); SDL_RenderFillRect(R, &b); SDL_RenderFillRect(R, &d);
    for (int j = 0; j < rad; j++)
        for (int i = 0; i < rad; i++) {
            float dx = rad - i - 0.5f, dy = rad - j - 0.5f, dist = sqrtf(dx * dx + dy * dy);
            float cov = rad - dist + 0.5f;
            if (cov <= 0) continue;
            if (cov > 1) cov = 1;
            SDL_SetRenderDrawColor(R, c.r, c.g, c.b, (Uint8)(alpha * cov));
            SDL_RenderDrawPoint(R, x + i, y + j); SDL_RenderDrawPoint(R, x + w - 1 - i, y + j);
            SDL_RenderDrawPoint(R, x + i, y + h - 1 - j); SDL_RenderDrawPoint(R, x + w - 1 - i, y + h - 1 - j);
        }
}

static int text(TTF_Font *f, const char *s, int x, int y, Col c, int anchor) { /* anchor: 0 sinistra, 1 centro, 2 destra */
    SDL_Color sc = {c.r, c.g, c.b, 255};
    SDL_Surface *su = TTF_RenderUTF8_Blended(f, s, sc);
    if (!su) return 0;
    SDL_Texture *t = SDL_CreateTextureFromSurface(R, su);
    int w = su->w, h = su->h;
    SDL_Rect d = {anchor == 1 ? x - w / 2 : anchor == 2 ? x - w : x, y - h / 2, w, h};
    SDL_RenderCopy(R, t, NULL, &d);
    SDL_DestroyTexture(t); SDL_FreeSurface(su);
    return w;
}

static void hint(int *x, int y, const char *key, const char *label) { /* cerchietto con la lettera, poi l'azione */
    rrect(*x, y - 11, 22, 22, 11, C_BADGE, 255);   /* cerchietto del tasto: raised */
    text(F_SMALL, key, *x + 11, y, C_SUB, 1);
    int w = text(F_SMALL, label, *x + 30, y, C_SUB, 0);
    *x += 30 + w + 22;
}

static const char *ROWS[][2] = {{"LED test", "Color"}, {"Audio test", "Both sides"}, {"Screen and buttons", ""}, {"Change DTB", "Same screen"}};
#define NROWS 4

static void draw(int sel) {
    SDL_SetRenderDrawColor(R, C_BG.r, C_BG.g, C_BG.b, 255);
    SDL_RenderClear(R);
    int px = 40, py = 40, pw = 560, ph = 400, rad = U(28), fr = U(3);
    for (int k = 4; k >= 1; k--) rrect(px - k, py + 2 + k, pw + 2 * k, ph, rad + k, (Col){0, 0, 0}, dark ? 26 : 9);          /* ombra del pannello */
    rrect(px, py, pw, ph, rad, C_EDGE, 255);                                          /* bordo: edge, 3 unita' */
    rrect(px + fr, py + fr, pw - 2 * fr, ph - 2 * fr, rad - fr, C_PANEL, 255);        /* superficie */
    text(F_TITLE, "Toolbox", px + pw / 2, py + 40, C_TEXT, 1);
    SDL_SetRenderDrawColor(R, C_LINE.r, C_LINE.g, C_LINE.b, 255);
    SDL_Rect ln = {px + 28, py + 72, pw - 56, U(3)}; SDL_RenderFillRect(R, &ln);      /* filetto del titolo: edge */
    int y0 = py + 92, rh = 50;
    for (int i = 0; i < NROWS; i++) {
        int y = y0 + i * (rh + 4);
        Col tc = C_TEXT, vc = C_SUB;   /* testo: text; valori: text-dim */
        if (i == sel) { rrect(px + 16, y, pw - 32, rh, U(14), C_PILL, 255); tc = vc = C_PILLTEXT; }
        text(F_ROW, ROWS[i][0], px + 36, y + rh / 2, tc, 0);
        text(F_ROW, ROWS[i][1], px + pw - 36, y + rh / 2, vc, 2);
    }
    int fx = px + 56, fy = py + ph - 34;
    hint(&fx, fy, "A", "Open"); hint(&fx, fy, "B", "Close");
    SDL_RenderPresent(R);
}

int main(void) {
    const char *a = getenv("R36S_ACCENT");
    if (a) { int r, g, b; if (sscanf(a, "%d,%d,%d", &r, &g, &b) == 3) accent = (Col){r, g, b}; }
    const char *t = getenv("R36S_THEME_DEFAULT"); dark = t && atoi(t) == 1;
    const char *c = getenv("R36S_CORNERS"); rounded = !(c && !strcmp(c, "square"));
    theme();
    if (SDL_Init(SDL_INIT_VIDEO) || TTF_Init()) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 3; }
    const char *shot = getenv("TOOLBOX_SHOT");
    SDL_Window *w = SDL_CreateWindow("Toolbox", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 640, 480, shot ? SDL_WINDOW_HIDDEN : 0);
    R = SDL_CreateRenderer(w, -1, shot ? SDL_RENDERER_SOFTWARE : 0);
    /* i font sono quelli di ZyperOS (menu.ttf = Lexend Regular, title.ttf = Lexend SemiBold): si usano dal sistema */
    const char *dirs[] = {getenv("TOOLBOX_FONTS"), "/mnt/SDCARD/ZyperOS", "/mnt/sdcard/ZyperOS", "/roms/ports/ZyperOS", "."};
    char p[512];
    for (unsigned i = 0; i < sizeof dirs / sizeof *dirs && !F_ROW; i++) {
        if (!dirs[i]) continue;
        snprintf(p, sizeof p, "%s/title.ttf", dirs[i]); F_TITLE = TTF_OpenFont(p, 30);
        snprintf(p, sizeof p, "%s/menu.ttf", dirs[i]);  F_ROW = TTF_OpenFont(p, 22); F_SMALL = TTF_OpenFont(p, 18);
    }
    if (!F_ROW) { /* altri sistemi (dArkOS): un font qualunque, ma l'aspetto resta quello di ZyperOS */
        const char *fb = "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf";
        F_TITLE = TTF_OpenFont(fb, 30); F_ROW = TTF_OpenFont(fb, 22); F_SMALL = TTF_OpenFont(fb, 18);
    }
    if (!F_TITLE || !F_ROW || !F_SMALL) { fprintf(stderr, "font non trovato\n"); return 3; }
    int sel = getenv("TOOLBOX_SELECT") ? atoi(getenv("TOOLBOX_SELECT")) : 0;
    draw(sel);
    if (shot) {
        SDL_Surface *s = SDL_CreateRGBSurface(0, 640, 480, 32, 0xFF0000, 0xFF00, 0xFF, 0xFF000000);
        SDL_RenderReadPixels(R, NULL, s->format->format, s->pixels, s->pitch);
        SDL_SaveBMP(s, shot);
        return 0;
    }
    for (SDL_Event e;;) {
        if (!SDL_WaitEvent(&e)) break;
        if (e.type == SDL_QUIT) break;
        if (e.type == SDL_KEYDOWN) {
            if (e.key.keysym.sym == SDLK_ESCAPE) break;
            if (e.key.keysym.sym == SDLK_UP) sel = (sel + NROWS - 1) % NROWS;
            if (e.key.keysym.sym == SDLK_DOWN) sel = (sel + 1) % NROWS;
        }
        draw(sel);
    }
    return 0;
}
