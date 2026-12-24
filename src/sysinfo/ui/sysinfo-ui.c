/* System Info++ per ZyperOS: mostra le righe di zyper-report.sh in una finestra SDL (640x480), aggiornate ogni secondo.
 * Tasti (da gptokeyb): Invio/Esc chiudono, sinistra/destra cambiano pagina.
 * Uso: sysinfo-ui <cartella con zyper-report.sh>. Prove: SDL_VIDEODRIVER=dummy SYSINFO_SHOT=file.bmp SYSINFO_PAGE=2 */
#include <SDL.h>
#include <SDL_ttf.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pad.h"   /* tasti dal pad senza PortMaster (R36S_PAD=1, ZyperOS) */

#define W 640   /* misura di base 4:3; la tela vera segue la forma dello schermo (letta dal sistema, vedi main) */
#define H 480
static int LW = W, LH = H;
#define PAGES 2

static SDL_Renderer *ren;
static TTF_Font *font;
static int lh = 20;

static SDL_Color color_of(char c) {
    switch (c) {
    case 'h': return (SDL_Color){255, 255, 255, 255};
    case 'g': return (SDL_Color){110, 230, 120, 255};
    case 'y': return (SDL_Color){250, 210, 80, 255};
    case 'r': return (SDL_Color){255, 100, 90, 255};
    case 'd': return (SDL_Color){130, 170, 190, 255};
    default: return (SDL_Color){225, 225, 225, 255};
    }
}

static void text(const char *s, int x, int y, SDL_Color c) {
    if (!*s) return;
    SDL_Surface *sf = TTF_RenderUTF8_Blended(font, s, c);
    if (!sf) return;
    SDL_Texture *t = SDL_CreateTextureFromSurface(ren, sf);
    SDL_Rect d = {x, y, sf->w, sf->h};
    SDL_RenderCopy(ren, t, NULL, &d);
    SDL_DestroyTexture(t);
    SDL_FreeSurface(sf);
}

static void draw(const char *dir, int page) {
    char cmd[PATH_MAX + 64], line[256];
    snprintf(cmd, sizeof cmd, "bash '%s/zyper-report.sh' %d 2>/dev/null", dir, page);
    SDL_SetRenderDrawColor(ren, 12, 14, 24, 255);
    SDL_RenderClear(ren);
    FILE *p = popen(cmd, "r");
    int y = 10;
    if (p) {
        while (fgets(line, sizeof line, p) && y < LH - 40) {
            line[strcspn(line, "\r\n")] = 0;
            if (strlen(line) < 2) continue;
            SDL_Color c = color_of(line[0]);
            if (line[0] == 'h') {
                text(line + 2, 14, y, c);
                SDL_SetRenderDrawColor(ren, 70, 80, 120, 255);
                SDL_Rect r = {14, y + lh, LW - 28, 1};
                SDL_RenderFillRect(ren, &r);
                y += lh + 8;
            } else {
                text(line + 2, 14, y, c);
                y += lh;
            }
        }
        pclose(p);
    }
    char foot[96];
    snprintf(foot, sizeof foot, "< %d/%d >   A / B: close", page, PAGES);
    text(foot, 14, LH - 28, (SDL_Color){130, 170, 190, 255});
    SDL_RenderPresent(ren);
}

int main(int argc, char **argv) {
    const char *dir = argc > 1 ? argv[1] : ".";
    if (SDL_Init(SDL_INIT_VIDEO) != 0) { fprintf(stderr, "SDL_Init: %s\n", SDL_GetError()); return 3; }   /* 3 = il launcher riprova con un altro driver video */
    if (pad_init() < 0) { fprintf(stderr, "pad: nessun controller\n"); SDL_Quit(); return 4; }
    if (TTF_Init() != 0) return 1;
    int ww = W, wh = H; { const char *pn = getenv("SYSINFO_PANEL"); if (pn) sscanf(pn, "%dx%d", &ww, &wh); }
    SDL_Window *win = SDL_CreateWindow("System Info++", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, ww, wh, getenv("SYSINFO_SHOT") ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
    if (!win) { fprintf(stderr, "window: %s\n", SDL_GetError()); return 3; }
    ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    if (!ren) { fprintf(stderr, "renderer: %s\n", SDL_GetError()); return 3; }
    {   /* la risoluzione si legge dal sistema, mai presupposta: la tela ha la forma dello schermo (piu' larga o piu' alta del 4:3) */
        int sw = W, sh = H;
        const char *pn = getenv("SYSINFO_PANEL");   /* prove: dimensione finta WxH */
        if (!(pn && sscanf(pn, "%dx%d", &sw, &sh) == 2 && sw > 0 && sh > 0) && (SDL_GetRendererOutputSize(ren, &sw, &sh) != 0 || sw < 1 || sh < 1)) { sw = W; sh = H; }
        if ((long)sw * H >= (long)sh * W) { LH = H; LW = (int)((long)H * sw / sh); if (LW < W) LW = W; }
        else { LW = W; LH = (int)((long)W * sh / sw); if (LH < H) LH = H; }
        fprintf(stderr, "schermo %dx%d, tela %dx%d\n", sw, sh, LW, LH);
        SDL_RenderSetLogicalSize(ren, LW, LH);
    }
    SDL_ShowCursor(SDL_DISABLE);
    const char *cand[4] = {getenv("SYSINFO_FONT"), "/mnt/SDCARD/ZyperOS/ppsspp/Inconsolata-Regular.ttf",
                           "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf", "/mnt/SDCARD/ZyperOS/menu.ttf"};
    for (int i = 0; i < 4 && !font; i++)   /* il primo puo' essere NULL: si salta, non si ferma */
        if (cand[i] && cand[i][0]) font = TTF_OpenFont(cand[i], 22);
    if (!font) { fprintf(stderr, "font non trovato\n"); return 1; }
    lh = TTF_FontLineSkip(font) + 1;
    int page = getenv("SYSINFO_PAGE") ? atoi(getenv("SYSINFO_PAGE")) : 1;
    if (page < 1 || page > PAGES) page = 1;
    const char *shot = getenv("SYSINFO_SHOT");
    if (shot) {  /* prova: una schermata (la CPU ha bisogno di due letture) e via */
        draw(dir, page); SDL_Delay(1200); draw(dir, page);
        SDL_Surface *s = SDL_CreateRGBSurface(0, ww, wh, 32, 0xff0000, 0xff00, 0xff, 0xff000000);
        SDL_RenderReadPixels(ren, NULL, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
        SDL_SaveBMP(s, shot);
        return 0;
    }
    Uint32 last = 0;
    int run = 1;
    draw(dir, page);
    last = SDL_GetTicks();
    while (run) {
        SDL_Event e;
        if (SDL_WaitEventTimeout(&e, 250)) {
            if (e.type == SDL_QUIT) break;
            if (e.type == SDL_KEYDOWN && !e.key.repeat) {
                SDL_Keycode k = e.key.keysym.sym;
                if (k == SDLK_ESCAPE || k == SDLK_RETURN || k == SDLK_KP_ENTER) run = 0;
                else if (k == SDLK_LEFT) { page = page == 1 ? PAGES : page - 1; draw(dir, page); last = SDL_GetTicks(); }
                else if (k == SDLK_RIGHT) { page = page == PAGES ? 1 : page + 1; draw(dir, page); last = SDL_GetTicks(); }
            }
        }
        if (SDL_GetTicks() - last >= 1000) { draw(dir, page); last = SDL_GetTicks(); }
    }
    return 0;
}
