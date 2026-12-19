/* menu.c - menu delle impostazioni (F1), disegnato alla risoluzione della finestra.
 *
 * Stesso schema del menu di Pray for Death: Dead Again e SSF2T DOS Edition Remastered
 * (pannello traslucido, schede, titoli di sezione, riga evidenziata, valori  <  valore  >),
 * con il tema di Fightin' Spirit: notte da temporale, cornice in bronzo come "SPIRIT",
 * linea azzurra dei fulmini, scheda attiva nel rosso-oro di "FIGHTIN'" e il logo vero del
 * gioco (catturato dal titolo la prima volta che compare). Il gioco e' in pausa col menu aperto. */
#include "settings.h"
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "../third/stb_truetype.h"

extern const unsigned char font_title[], font_body[];
int menu_open;
static int dirty = 1, tab, sel, top;
static char msg[256];
void menu_message(const char *m) { snprintf(msg, sizeof msg, "%s", m); dirty = 1; }

/* logo del gioco (RGBA non premoltiplicato), impostato dal frontend */
static const uint32_t *logo_px; static int logo_w, logo_h;
void menu_set_logo(const uint32_t *px, int w, int h) { logo_px = px; logo_w = w; logo_h = h; dirty = 1; }

enum { TAB_VIDEO, TAB_REMASTER, TAB_AUDIO, TAB_CONTROLS, TAB_CHEATS, TAB_EXTRA, TAB_SYSTEM, TAB_COUNT };
static const char *tab_names[TAB_COUNT] = { "VIDEO", "REMASTER", "AUDIO", "COMANDI", "TRUCCHI", "EXTRA", "SISTEMA" };
static const char *s_help = "Tab / LB RB: scheda      Su/Giu: scegli      Sx/Dx: cambia      Invio / A: conferma      F1 / Esc / B: chiudi";

enum { IT_HDR, IT_CHOICE, IT_PERC, IT_ACTION, IT_INFO };
typedef struct {
    int type;
    const char *label;
    int *val;
    const char *const *choices;
    int nchoices;
    void (*action)(void);
    int lo, hi, step;
    const char *info;
} item_t;

static const char *const c_noyes[] = { "No", "S\xc3\xac" };
static const char *const c_move[] = { "Spento", "Mossa 1", "Mossa 2", "Mossa 3", "Mossa 4" };
static const char *const c_move_lr[] = { "Tasto L / R del CD32", "Mossa 1", "Mossa 2", "Mossa 3", "Mossa 4" };
static const char *const c_screen[] = { "Finestra", "Schermo intero" };
static const char *const c_aspect[] = { "4:3", "4:3 multipli interi", "Adatta alla finestra" };
static const char *const c_filter[] = { "Nitido", "Morbido", "Scanline", "CRT", "xBR (pixel art liscia)", "xBR + scanline", "LCD", "TV composito PAL", "CRT Trinitron" };
static const char *const c_picture[] = { "Rimasterizzata", "Classica (1996)" };
static const char *const c_tribute[] = { "Fightin' Spirit (originale)", "Perpetual Craze (tributo)" };
static const char *const c_musicsrc[] = { "CD audio", "Amiga (floppy)" };
static const char *const c_led[] = { "Spento", "Automatico (come il CD32)" };
static const char *const c_lang[] = { "English", "Italiano", "Deutsch" };
static const char *const c_uilang[] = { "Italiano", "English" };
static const char *const c_player[] = { "Nessuno", "Giocatore 1", "Giocatore 2" };
static const char *const c_slot[] = { "1", "2", "3", "4" };
static int slot_idx;

/* azioni fornite dal frontend */
void fe_save_state(int slot); void fe_load_state(int slot); void fe_restart(void); void fe_quit(void);
const char *fe_slot_info(int slot);
static void act_save(void) { cfg.slot = slot_idx + 1; fe_save_state(cfg.slot); }
static void act_load(void) { cfg.slot = slot_idx + 1; fe_load_state(cfg.slot); }
static int quit_armed, restart_armed;
static void act_quit(void) { if (!quit_armed) { quit_armed = 1; menu_message("Premi di nuovo Invio per uscire"); return; } settings_save(); fe_quit(); }
static void act_restart(void) { if (!restart_armed) { restart_armed = 1; menu_message("Premi di nuovo Invio per riavviare il gioco dal principio"); return; } restart_armed = 0; settings_save(); fe_restart(); }
static void act_defaults(void)
{
    settings_t d = cfg;
    d.aspect = 0; d.filter = 1; d.scanline = 50; d.curvature = 30; d.mask = 1; d.glow = 1; d.vignette = 1; d.vsync = 1; d.classic = 0;
    d.music = 80; d.sound = 100; d.stereo = 70; d.ledfilter = 1; d.skip_intro = 0; d.skip_waits = 1; d.fast_load = 1; d.panels = 1; d.pad1 = 1; d.pad2 = 2;
    cfg = d; menu_message("Impostazioni predefinite ripristinate (trucchi, lingua e schermo restano come sono)");
}

#define CHOICES(arr) arr, (int)(sizeof arr / sizeof *arr)
static const item_t items_video[] = {
    { IT_HDR, "Schermo" },
    { IT_CHOICE, "Modalit\xc3\xa0", &cfg.fullscreen, CHOICES(c_screen) },
    { IT_CHOICE, "Proporzioni", &cfg.aspect, CHOICES(c_aspect) },
    { IT_CHOICE, "Sincronizzazione verticale", &cfg.vsync, CHOICES(c_noyes) },
    { IT_HDR, "Filtro ed effetti CRT" },
    { IT_CHOICE, "Filtro", &cfg.filter, CHOICES(c_filter) },
    { IT_PERC, "Intensit\xc3\xa0 scanline", &cfg.scanline, .lo = 0, .hi = 100, .step = 5 },
    { IT_PERC, "Curvatura (CRT)", &cfg.curvature, .lo = 0, .hi = 100, .step = 5 },
    { IT_CHOICE, "Maschera fosfori (CRT)", &cfg.mask, CHOICES(c_noyes) },
    { IT_CHOICE, "Bagliore (CRT)", &cfg.glow, CHOICES(c_noyes) },
    { IT_CHOICE, "Vignettatura (CRT)", &cfg.vignette, CHOICES(c_noyes) },
};
static const item_t items_remaster[] = {
    { IT_HDR, "Immagine" },
    { IT_CHOICE, "Immagine (F2)", &cfg.classic, CHOICES(c_picture) },
    { IT_CHOICE, "Logo del titolo", &cfg.tribute, CHOICES(c_tribute) },
    { IT_HDR, "Incontri" },
    { IT_CHOICE, "Pannelli delle mosse ai lati (finestra larga)", &cfg.panels, CHOICES(c_noyes) },
    { IT_CHOICE, "Widescreen (sperimentale, spegne i pannelli)", &cfg.widescreen, CHOICES(c_noyes) },
    { IT_CHOICE, "Ritaglia il bordo nero sopra l'HUD", &cfg.crop, CHOICES(c_noyes) },
    { IT_HDR, "Tempi" },
    { IT_CHOICE, "Salta loghi e introduzione", &cfg.skip_intro, CHOICES(c_noyes) },
    { IT_CHOICE, "Un tasto salta le attese sulla musica", &cfg.skip_waits, CHOICES(c_noyes) },
    { IT_CHOICE, "Caricamenti veloci (schermo blu prima dell'incontro)", &cfg.fast_load, CHOICES(c_noyes) },
};
static const item_t items_audio[] = {
    { IT_HDR, "Volume" },
    { IT_PERC, "Musica", &cfg.music, .lo = 0, .hi = 150, .step = 10 },
    { IT_PERC, "Effetti e voci", &cfg.sound, .lo = 0, .hi = 150, .step = 10 },
    { IT_HDR, "Musiche degli incontri" },
    { IT_CHOICE, "Musica degli stage", &cfg.music_src, CHOICES(c_musicsrc) },
    { IT_INFO, "Musiche Amiga", .info = "dai tuoi dischi floppy (ADF o WHDLoad), importate con il setup" },
    { IT_HDR, "Paula" },
    { IT_PERC, "Separazione stereo", &cfg.stereo, .lo = 0, .hi = 100, .step = 10 },
    { IT_CHOICE, "Filtro audio Amiga", &cfg.ledfilter, CHOICES(c_led) },
};
static const item_t items_controls[] = {
    { IT_HDR, "Joypad" },
    { IT_CHOICE, "Il primo pad comanda", &cfg.pad1, CHOICES(c_player) },
    { IT_CHOICE, "Il secondo pad comanda", &cfg.pad2, CHOICES(c_player) },
    { IT_HDR, "Pad CD32 (imposta \"PLY CONTROL\" su CD32 nelle opzioni del gioco)" },
    { IT_INFO, "Rosso / Blu / Giallo / Verde", .info = "pad A B X Y   -   tastiera Z X C V   |   1 2 3 4" },
    { IT_INFO, "L / R / Play", .info = "pad LB RB Start   -   tastiera A S Invio   |   5 6 Backspace" },
    { IT_INFO, "Direzioni", .info = "croce o levetta   -   frecce   |   I J K L" },
    { IT_INFO, "Menu delle impostazioni", .info = "F1   -   pad Back + Start o click levetta destra" },
    { IT_HDR, "Mosse speciali con un tasto (le 4 del pannello)" },
    { IT_CHOICE, "Grilletto sinistro (LT)", &cfg.mv_lt, CHOICES(c_move) },
    { IT_CHOICE, "Grilletto destro (RT)", &cfg.mv_rt, CHOICES(c_move) },
    { IT_CHOICE, "Dorsale sinistro (LB)", &cfg.mv_lb, CHOICES(c_move_lr) },
    { IT_CHOICE, "Dorsale destro (RB)", &cfg.mv_rb, CHOICES(c_move_lr) },
    { IT_CHOICE, "Tastiera: Q W E R  |  7 8 9 0", &cfg.mv_keys, CHOICES(c_noyes) },
};
static const item_t items_cheats[] = {
    { IT_HDR, "Trucchi del gioco (codici della classifica)" },
    { IT_CHOICE, "Super Fightin' Spirit (VIDEO GIRL)", &cfg.ch_super, CHOICES(c_noyes) },
    { IT_CHOICE, "Super Deformed Power (SD POWER)", &cfg.ch_sd, CHOICES(c_noyes) },
    { IT_CHOICE, "Codice JUDGE", &cfg.ch_judge, CHOICES(c_noyes) },
    { IT_INFO, "Quando si attivano", .info = "nei menu; per spegnerli serve un riavvio" },
};
static const item_t items_system[] = {
    { IT_HDR, "Salvataggi istantanei" },
    { IT_CHOICE, "Slot", &slot_idx, CHOICES(c_slot) },
    { IT_ACTION, "Salva lo stato (F5)", .action = act_save },
    { IT_ACTION, "Carica lo stato (F9)", .action = act_load },
    { IT_HDR, "Lingua" },
    { IT_CHOICE, "Lingua dell'interfaccia", &cfg.ui_lang, CHOICES(c_uilang) },
    { IT_CHOICE, "Lingua del gioco (al prossimo avvio)", &cfg.lang, CHOICES(c_lang) },
    { IT_HDR, "Generale" },
    { IT_ACTION, "Ripristina le impostazioni predefinite", .action = act_defaults },
    { IT_ACTION, "Riavvia il gioco", .action = act_restart },
    { IT_ACTION, "Esci dal gioco", .action = act_quit },
};
static const item_t items_extra[] = { { IT_INFO, "" } };
static const struct { const item_t *it; int n; } tabs[TAB_COUNT] = {
    { CHOICES(items_video) }, { CHOICES(items_remaster) }, { CHOICES(items_audio) },
    { CHOICES(items_controls) }, { CHOICES(items_cheats) }, { CHOICES(items_extra) }, { CHOICES(items_system) },
};
static int selectable(const item_t *it) { return it->type != IT_HDR && it->type != IT_INFO; }
static void first_selectable(void)
{
    sel = 0; top = 0;
    while (sel < tabs[tab].n && !selectable(&tabs[tab].it[sel])) sel++;
}
void menu_invalidate(void) { dirty = 1; }
void menu_toggle(void)
{
    menu_open = !menu_open; dirty = 1; msg[0] = 0; quit_armed = restart_armed = 0;
    slot_idx = cfg.slot - 1; if (slot_idx < 0 || slot_idx > 3) slot_idx = 0;
    if (menu_open) first_selectable(); else settings_save();
}
/* ------------------------------------------------------------- scheda EXTRA: copertine, disco, manuale */
int fe_extra_count(void); const char *fe_extra_name(int i); const uint32_t *fe_extra_image(int i, int *w, int *h);
static int ex_sel, ex_view, ex_zoom, ex_top; static double ex_px = 0.5, ex_py = 0;
#define EX_COLS 6
static int extra_key(int sc)
{
    int n = fe_extra_count();
    if (ex_view) {
        switch (sc) {
        case SDL_SCANCODE_ESCAPE: case SDL_SCANCODE_BACKSPACE: ex_view = 0; return 1;
        case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: ex_zoom = !ex_zoom; ex_px = 0.5; ex_py = 0; return 1;
        case SDL_SCANCODE_LEFT: if (ex_zoom) { ex_px -= 0.12; if (ex_px < 0) ex_px = 0; } else { ex_sel = (ex_sel + n - 1) % n; } return 1;
        case SDL_SCANCODE_RIGHT: if (ex_zoom) { ex_px += 0.12; if (ex_px > 1) ex_px = 1; } else { ex_sel = (ex_sel + 1) % n; } return 1;
        case SDL_SCANCODE_UP: if (ex_zoom) { ex_py -= 0.1; if (ex_py < 0) ex_py = 0; } return 1;
        case SDL_SCANCODE_DOWN: if (ex_zoom) { ex_py += 0.1; if (ex_py > 1) ex_py = 1; } return 1;
        default: return 1;
        }
    }
    if (!n) return 0;
    switch (sc) {
    case SDL_SCANCODE_LEFT: if (ex_sel > 0) ex_sel--; return 1;
    case SDL_SCANCODE_RIGHT: if (ex_sel < n - 1) ex_sel++; return 1;
    case SDL_SCANCODE_UP: if (ex_sel >= EX_COLS) ex_sel -= EX_COLS; return 1;
    case SDL_SCANCODE_DOWN: if (ex_sel + EX_COLS < n) ex_sel += EX_COLS; else ex_sel = n - 1; return 1;
    case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: ex_view = 1; ex_zoom = 0; return 1;
    default: return 0;
    }
}
int menu_key(int sc, int shift)
{
    if (!menu_open) return 0;
    const item_t *its = tabs[tab].it; int n = tabs[tab].n;
    const item_t *it = &its[sel];
    int changed = 0;
    if (sc != SDL_SCANCODE_RETURN && sc != SDL_SCANCODE_KP_ENTER) quit_armed = restart_armed = 0;
    msg[0] = 0;
    if (tab == TAB_EXTRA && extra_key(sc)) { dirty = 1; return 1; }
    switch (sc) {
    case SDL_SCANCODE_ESCAPE: case SDL_SCANCODE_F1: menu_toggle(); return 1;
    case SDL_SCANCODE_TAB: tab = (tab + (shift ? TAB_COUNT - 1 : 1)) % TAB_COUNT; first_selectable(); break;
    case SDL_SCANCODE_PAGEUP: tab = (tab + TAB_COUNT - 1) % TAB_COUNT; first_selectable(); break;
    case SDL_SCANCODE_PAGEDOWN: tab = (tab + 1) % TAB_COUNT; first_selectable(); break;
    case SDL_SCANCODE_UP: case SDL_SCANCODE_DOWN: {
        int d = sc == SDL_SCANCODE_UP ? -1 : 1, s = sel;
        do { s = (s + d + n) % n; } while (!selectable(&its[s]) && s != sel);
        sel = s; break;
    }
    case SDL_SCANCODE_LEFT: case SDL_SCANCODE_RIGHT: case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: {
        int d = sc == SDL_SCANCODE_LEFT ? -1 : 1;
        if (it->type == IT_CHOICE) { *it->val = (*it->val + d + it->nchoices) % it->nchoices; changed = 1; }
        else if (it->type == IT_PERC) { int v = *it->val + d * it->step; *it->val = v < it->lo ? it->lo : v > it->hi ? it->hi : v; changed = 1; }
        else if (it->type == IT_ACTION && sc != SDL_SCANCODE_LEFT && sc != SDL_SCANCODE_RIGHT) { it->action(); changed = 1; }
        break;
    }
    default: return 1;
    }
    if (it->val == &slot_idx) cfg.slot = slot_idx + 1;
    if (changed && it->val == &cfg.widescreen && cfg.widescreen) cfg.panels = 0;
    if (changed && it->val == &cfg.panels && cfg.panels) cfg.widescreen = 0;
    if (changed) settings_apply();
    dirty = 1;
    return 1;
}

/* ------------------------------------------------------------- drawing */
typedef struct { uint32_t *px; int w, h; } canvas_t;   /* RGBA, straight alpha */

static void put(canvas_t *c, int x, int y, int r, int g, int b, int a)
{
    if (x < 0 || y < 0 || x >= c->w || y >= c->h || a <= 0) return;
    uint8_t *d = (uint8_t *)&c->px[y * c->w + x];
    int da = d[3], dw = da * (255 - a) / 255, oa = a + dw;
    if (oa <= 0) return;
    d[0] = (uint8_t)((r * a + d[0] * dw) / oa); d[1] = (uint8_t)((g * a + d[1] * dw) / oa);
    d[2] = (uint8_t)((b * a + d[2] * dw) / oa); d[3] = (uint8_t)oa;
}
static void rect(canvas_t *c, int x, int y, int w, int h, int r, int g, int b, int a)
{
    for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) put(c, i, j, r, g, b, a);
}

static stbtt_fontinfo f_title, f_body;
static int fonts_ok;
static void fonts_init(void)
{
    if (fonts_ok) return;
    stbtt_InitFont(&f_title, font_title, stbtt_GetFontOffsetForIndex(font_title, 0));
    stbtt_InitFont(&f_body, font_body, stbtt_GetFontOffsetForIndex(font_body, 0));
    fonts_ok = 1;
}

static int utf8_next(const char **s)
{
    const unsigned char *p = (const unsigned char *)*s; int c = *p++;
    if (c >= 0xf0) { c = (c & 7) << 18 | (p[0] & 63) << 12 | (p[1] & 63) << 6 | (p[2] & 63); p += 3; }
    else if (c >= 0xe0) { c = (c & 15) << 12 | (p[0] & 63) << 6 | (p[1] & 63); p += 2; }
    else if (c >= 0xc0) { c = (c & 31) << 6 | (p[0] & 63); p += 1; }
    *s = (const char *)p; return c;
}

/* font size in pixels = the em, as GDI's CreateFont(-px) in the original menu */
typedef struct { stbtt_fontinfo *f; float scale; int asc, line; } font_t;
static font_t font(stbtt_fontinfo *f, int px)
{
    font_t r = { f, stbtt_ScaleForMappingEmToPixels(f, (float)px), 0, 0 };
    int a, d, g; stbtt_GetFontVMetrics(f, &a, &d, &g);
    r.asc = (int)(a * r.scale + 0.5f); r.line = (int)((a - d) * r.scale + 0.5f);
    return r;
}
const char *tr(const char *s);
static int text_w(font_t f, const char *s)
{
    s = tr(s);
    float x = 0; int prev = 0;
    while (*s) {
        int c = utf8_next(&s), adv, lsb;
        if (prev) x += stbtt_GetCodepointKernAdvance(f.f, prev, c) * f.scale;
        stbtt_GetCodepointHMetrics(f.f, c, &adv, &lsb); x += adv * f.scale; prev = c;
    }
    return (int)(x + 0.5f);
}
/* coverage mask of a string; the caller frees it */
static uint8_t *text_mask(font_t f, const char *s, int pad, int *bw, int *bh)
{
    *bw = text_w(f, s) + pad * 2 + 4; *bh = f.line + pad * 2 + 4;
    uint8_t *m = calloc((size_t)*bw * *bh, 1);
    float x = (float)(pad + 1); int prev = 0;
    while (*s) {
        int c = utf8_next(&s), adv, lsb, x0, y0, x1, y1;
        if (prev) x += stbtt_GetCodepointKernAdvance(f.f, prev, c) * f.scale;
        stbtt_GetCodepointHMetrics(f.f, c, &adv, &lsb);
        float sx = x - (int)x;
        stbtt_GetCodepointBitmapBoxSubpixel(f.f, c, f.scale, f.scale, sx, 0, &x0, &y0, &x1, &y1);
        int gw = x1 - x0, gh = y1 - y0;
        if (gw > 0 && gh > 0) {
            uint8_t *g = malloc((size_t)gw * gh);
            stbtt_MakeCodepointBitmapSubpixel(f.f, g, gw, gh, gw, f.scale, f.scale, sx, 0, c);
            int ox = (int)x + x0, oy = pad + 1 + f.asc + y0;
            for (int j = 0; j < gh; j++) for (int i = 0; i < gw; i++) {
                int X = ox + i, Y = oy + j;
                if (X < 0 || Y < 0 || X >= *bw || Y >= *bh) continue;
                int v = m[Y * *bw + X] + g[j * gw + i]; m[Y * *bw + X] = (uint8_t)(v > 255 ? 255 : v);
            }
            free(g);
        }
        x += adv * f.scale; prev = c;
    }
    return m;
}

enum { FLAT, FLAME, BLOOD, STORM };
/* text with its top left corner at (x, y); returns the width */
static int text(canvas_t *c, font_t f, const char *s, int x, int y, int style, int r, int g, int b)
{
    s = tr(s);
    int pad = style != FLAT ? f.line / 14 + 2 : 1, bw, bh;
    uint8_t *m = text_mask(f, s, pad, &bw, &bh);
#define COV(i, j) ((i) < 0 || (j) < 0 || (i) >= bw || (j) >= bh ? 0 : m[(j) * bw + (i)])
    int ox = x - pad - 1, oy = y - pad - 1;
    if (style == BLOOD) {
        /* the game's own red lettering ("Ready to Die", "Fight!"): bright red
         * fading to dark blood, a black edge and a shadow */
        int ol = f.line / 30 > 1 ? f.line / 30 : 1, sh = ol + 1;
        for (int j = 0; j < bh + sh; j++) for (int i = 0; i < bw + sh; i++) { int a = COV(i - sh, j - sh); if (a) put(c, ox + i, oy + j, 0, 0, 0, a * 3 / 4); }
        for (int j = -ol; j < bh + ol; j++) for (int i = -ol; i < bw + ol; i++) {
            int a = 0;
            for (int dj = -ol; dj <= ol && a < 255; dj++) for (int di = -ol; di <= ol; di++) {
                if (di * di + dj * dj > ol * ol + ol) continue;
                int v = COV(i + di, j + dj); if (v > a) a = v;
            }
            if (a) put(c, ox + i, oy + j, 25, 0, 0, a);
        }
        int top = pad + 1 + f.line / 6, bot = pad + 1 + f.line * 5 / 6;
        for (int j = 0; j < bh; j++) {
            double t = bot > top ? (double)(j - top) / (bot - top) : 0; if (t < 0) t = 0; if (t > 1) t = 1;
            int R = (int)(255 - 90 * t), G = (int)(70 - 62 * t), B = (int)(50 - 42 * t);
            for (int i = 0; i < bw; i++) { int a = COV(i, j); if (a) put(c, ox + i, oy + j, R, G, B, a); }
        }
    } else if (style == FLAME) {
        int ol = f.line / 26 > 1 ? f.line / 26 : 1, sh = ol + 1;
        for (int j = 0; j < bh + sh; j++) for (int i = 0; i < bw + sh; i++) { int a = COV(i - sh, j - sh); if (a) put(c, ox + i, oy + j, 0, 0, 0, a * 3 / 5); }
        for (int j = -ol; j < bh + ol; j++) for (int i = -ol; i < bw + ol; i++) {
            int a = 0;
            for (int dj = -ol; dj <= ol && a < 255; dj++) for (int di = -ol; di <= ol; di++) {
                if (di * di + dj * dj > ol * ol + ol) continue;
                int v = COV(i + di, j + dj); if (v > a) a = v;
            }
            if (a) put(c, ox + i, oy + j, 60, 12, 0, a);
        }
        int top = pad + 1 + f.line / 6, bot = pad + 1 + f.line * 5 / 6;
        for (int j = 0; j < bh; j++) {
            double t = bot > top ? (double)(j - top) / (bot - top) : 0; if (t < 0) t = 0; if (t > 1) t = 1;
            int R, G, B;   /* pale yellow -> gold -> orange -> red */
            if (t < 0.35) { double k = t / 0.35; R = 255; G = (int)(250 - 40 * k); B = (int)(170 - 130 * k); }
            else if (t < 0.7) { double k = (t - 0.35) / 0.35; R = 255; G = (int)(210 - 90 * k); B = (int)(40 - 25 * k); }
            else { double k = (t - 0.7) / 0.3; R = (int)(255 - 35 * k); G = (int)(120 - 80 * k); B = (int)(15 + 5 * k); }
            for (int i = 0; i < bw; i++) { int a = COV(i, j); if (a) put(c, ox + i, oy + j, R, G, B, a); }
        }
    } else if (style == STORM) {
        /* azzurro dei fulmini del titolo: bianco -> azzurro -> blu, bordo blu notte */
        int ol = f.line / 30 > 1 ? f.line / 30 : 1;
        for (int j = -ol; j < bh + ol; j++) for (int i = -ol; i < bw + ol; i++) {
            int a = 0;
            for (int dj = -ol; dj <= ol && a < 255; dj++) for (int di = -ol; di <= ol; di++) { int v = COV(i + di, j + dj); if (v > a) a = v; }
            if (a) put(c, ox + i, oy + j, 4, 10, 40, a);
        }
        int top = pad + 1 + f.line / 6, bot = pad + 1 + f.line * 5 / 6;
        for (int j = 0; j < bh; j++) {
            double t = bot > top ? (double)(j - top) / (bot - top) : 0; if (t < 0) t = 0; if (t > 1) t = 1;
            int R = (int)(225 - 170 * t), G = (int)(240 - 110 * t), B = 255;
            for (int i = 0; i < bw; i++) { int a = COV(i, j); if (a) put(c, ox + i, oy + j, R, G, B, a); }
        }
    } else {
        for (int j = 0; j < bh; j++) for (int i = 0; i < bw; i++) { int a = COV(i, j); if (a) put(c, ox + i, oy + j, r, g, b, a); }
    }
#undef COV
    free(m);
    return bw - pad * 2 - 4;
}


static void item_value(const item_t *it, char *v, size_t n)
{
    v[0] = 0;
    if (it->type == IT_CHOICE) { int k = *it->val; if (k < 0 || k >= it->nchoices) k = 0; snprintf(v, n, "%s", tr(it->choices[k])); }
    else if (it->type == IT_PERC) snprintf(v, n, "%d%%", *it->val);
}

static void ex_caption(int i, char *o, size_t n)
{
    const char *s = fe_extra_name(i); while (*s >= '0' && *s <= '9') s++; while (*s == '_' || *s == '-' || *s == ' ') s++;
    size_t k = 0; for (; *s && *s != '.' && k + 1 < n; s++) o[k++] = *s == '_' ? ' ' : *s; o[k] = 0;
    /* didascalie dei file messi dal setup, nella lingua dell'interfaccia */
    static const char *pre[] = { "Copertina fronte", "Copertina retro", "Disco", "Manuale" };
    for (int i = 0; i < 4; i++) { size_t l = strlen(pre[i]);
        if (!strncmp(o, pre[i], l) && (o[l] == 0 || o[l] == ' ')) { char t[256]; snprintf(t, sizeof t, "%s%s", tr(pre[i]), o + l); snprintf(o, n, "%s", t); break; } }
}
/* immagine ARGB, porzione (sx0,sy0,sw,sh) scalata in (x0,y0,w,h), media su piu' campioni per le riduzioni forti */
static void blit_sub(canvas_t *c, const uint32_t *px, int iw, int ih, double sx0, double sy0, double sw, double sh, int x0, int y0, int w, int h)
{
    int ss = (int)(sw / w + 0.5); if (ss < 1) ss = 1; if (ss > 4) ss = 4;
    for (int y = 0; y < h; y++) {
        if (y0 + y < 0 || y0 + y >= c->h) continue;
        for (int x = 0; x < w; x++) {
            if (x0 + x < 0 || x0 + x >= c->w) continue;
            int r = 0, g = 0, b = 0;
            for (int j = 0; j < ss; j++) for (int i = 0; i < ss; i++) {
                int sx = (int)(sx0 + (x + (i + 0.5) / ss) * sw / w), sy = (int)(sy0 + (y + (j + 0.5) / ss) * sh / h);
                if (sx < 0) sx = 0; if (sy < 0) sy = 0; if (sx >= iw) sx = iw - 1; if (sy >= ih) sy = ih - 1;
                uint32_t q = px[sy * iw + sx]; r += (q >> 16) & 255; g += (q >> 8) & 255; b += q & 255;
            }
            int k = ss * ss; uint8_t *d = (uint8_t *)&c->px[(y0 + y) * c->w + x0 + x];
            d[0] = r / k; d[1] = g / k; d[2] = b / k; d[3] = 255;
        }
    }
}
static void gallery(canvas_t *c, int x0, int y0, int w, int h, double u)
{
    int n = fe_extra_count();
    font_t fi = font(&f_body, (int)(2.6 * u)), fs = font(&f_body, (int)(2.2 * u));
    if (!n) {
        const char *l[] = { "Nessuna immagine nella cartella FightinSpirit_data\\extra.",
            "Copertina, disco e manuale si possono scaricare da Hall of Light:",
            "amiga.abime.net/games/view/fightin-spirit  (sezioni Scans e Manuals, versione CD32)",
            "Mettile nella cartella (PNG, JPG o il PDF del manuale) oppure indicale nel setup.",
            "L'ordine segue il nome: 01_copertina.jpg, 02_retro.jpg, 10_manuale.pdf ..." };
        for (int i = 0; i < 5; i++) text(c, fi, l[i], x0, y0 + (int)(4 * u) + i * (fi.line + (int)(1.5 * u)), FLAT, i == 2 ? 255 : 214, i == 2 ? 206 : 222, i == 2 ? 110 : 240);
        return;
    }
    int cw = w / EX_COLS, th = (int)(cw * 1.22), ch = th + fs.line + (int)(1.5 * u), rows = h / ch; if (rows < 1) rows = 1;
    int r = ex_sel / EX_COLS; if (r < ex_top) ex_top = r; if (r >= ex_top + rows) ex_top = r - rows + 1;
    for (int k = 0; k < rows * EX_COLS; k++) {
        int i = ex_top * EX_COLS + k; if (i >= n) break;
        int cx = x0 + (k % EX_COLS) * cw, cy = y0 + (k / EX_COLS) * ch, bw = cw - (int)(2 * u), bh = th - (int)(1 * u);
        int iw, ih; const uint32_t *px = fe_extra_image(i, &iw, &ih);
        if (i == ex_sel) rect(c, cx - (int)(0.8 * u), cy - (int)(0.8 * u), bw + (int)(1.6 * u), bh + (int)(1.6 * u), 240, 196, 110, 255);
        rect(c, cx, cy, bw, bh, 6, 8, 20, 255);
        if (px) { double k2 = (double)iw / ih > (double)bw / bh ? (double)bw / iw : (double)bh / ih; int dw = (int)(iw * k2), dh = (int)(ih * k2);
                  blit_sub(c, px, iw, ih, 0, 0, iw, ih, cx + (bw - dw) / 2, cy + (bh - dh) / 2, dw, dh); }
        char cap[128]; ex_caption(i, cap, sizeof cap);
        text(c, fs, cap, cx, cy + bh + (int)(0.6 * u), FLAT, i == ex_sel ? 255 : 190, i == ex_sel ? 214 : 196, i == ex_sel ? 130 : 220);
    }
}
static void viewer(canvas_t *c, double u)
{
    int W = c->w, H = c->h, n = fe_extra_count();
    rect(c, 0, 0, W, H, 2, 3, 10, 245);
    int iw, ih; const uint32_t *px = fe_extra_image(ex_sel, &iw, &ih);
    font_t fi = font(&f_body, (int)(2.6 * u));
    int aw = W - (int)(4 * u), ah = H - (int)(9 * u);
    if (px) {
        double k = (double)iw / ih > (double)aw / ah ? (double)aw / iw : (double)ah / ih; if (ex_zoom) k *= 2.2;
        double sw = aw / k, sh = ah / k; if (sw > iw) sw = iw; if (sh > ih) sh = ih;
        double sx = (iw - sw) * ex_px, sy = (ih - sh) * ex_py;
        int dw = (int)(sw * k), dh = (int)(sh * k);
        blit_sub(c, px, iw, ih, sx, sy, sw, sh, (W - dw) / 2, (int)(2 * u) + (ah - dh) / 2, dw, dh);
    }
    char cap[160], l[300]; ex_caption(ex_sel, cap, sizeof cap);
    snprintf(l, sizeof l, "%s   (%d / %d)      %s", cap, ex_sel + 1, n, ex_zoom ? "Frecce: sposta   Invio / A: riduci   Esc / B: indietro" : "Sx/Dx: precedente/successiva   Invio / A: ingrandisci   Esc / B: indietro");
    text(c, fi, l, (W - text_w(fi, l)) / 2, H - (int)(5.5 * u), FLAT, 230, 230, 240);
}

int menu_render(uint32_t *out, int W, int H)
{
    static int lw, lh;
    if (!dirty && lw == W && lh == H) return 0;
    dirty = 0; lw = W; lh = H;
    fonts_init();
    memset(out, 0, (size_t)W * H * 4);
    canvas_t c = { out, W, H };
    double u = H / 100.0; if (W / 150.0 < u) u = W / 150.0;
    int pw = (int)(140 * u), ph = (int)(90 * u); if (pw > W - 8) pw = W - 8;
    int px = (W - pw) / 2, py = (H - ph) / 2;
    /* sfondo: il gioco oscurato, blu verso i bordi */
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        double dx = (x - W / 2.0) / (W / 2.0), dy = (y - H / 2.0) / (H / 2.0), r = dx * dx * 0.6 + dy * dy; if (r > 1) r = 1;
        put(&c, x, y, 0, (int)(6 * r), (int)(28 * r), 150 + (int)(50 * r));
    }
    /* pannello: notte da temporale, bagliore azzurro in alto */
    for (int y = py; y < py + ph; y++) {
        double t = (double)(y - py) / ph, g = t < 0.22 ? (0.22 - t) / 0.22 : 0;
        rect(&c, px, y, pw, 1, (int)(10 + 20 * g * g), (int)(13 + 32 * g * g), (int)(32 - 10 * t + 60 * g * g), 240);
    }
    /* cornice in bronzo con la linea azzurra dei fulmini, borchie agli angoli */
    int gl = (int)(0.35 * u) + 1, in = gl + (int)(0.5 * u) + 1;
    rect(&c, px, py, pw, gl, 214, 158, 82, 255); rect(&c, px, py + ph - gl, pw, gl, 214, 158, 82, 255);
    rect(&c, px, py, gl, ph, 214, 158, 82, 255); rect(&c, px + pw - gl, py, gl, ph, 214, 158, 82, 255);
    rect(&c, px + in, py + in, pw - 2 * in, 1, 70, 140, 255, 255); rect(&c, px + in, py + ph - in - 1, pw - 2 * in, 1, 70, 140, 255, 255);
    rect(&c, px + in, py + in, 1, ph - 2 * in, 70, 140, 255, 255); rect(&c, px + pw - in - 1, py + in, 1, ph - 2 * in, 70, 140, 255, 255);
    {
        int rr = (int)(1.1 * u) + 2;
        int cx[4] = { px, px + pw - 1, px, px + pw - 1 }, cy[4] = { py, py, py + ph - 1, py + ph - 1 };
        for (int k = 0; k < 4; k++)
            for (int j = -rr; j <= rr; j++) for (int i = -rr; i <= rr; i++) {
                double d = sqrt((double)i * i + j * j);
                if (d > rr + 0.5) continue;
                int a = d > rr - 0.5 ? (int)(255 * (rr + 0.5 - d)) : 255;
                if (d > rr - 1.6 * (u / 4 + 1)) put(&c, cx[k] + i, cy[k] + j, 226, 172, 92, a);
                else put(&c, cx[k] + i, cy[k] + j, 40, 90 + (int)(80 * (1 - d / rr)), 220, a);
            }
    }
    /* titolo: il logo del gioco, oppure la scritta */
    int title_h = (int)(17.5 * u);
    if (logo_px && logo_w > 0) {
        int lh2 = title_h, lw2 = (int)((double)logo_w * lh2 / logo_h);
        if (lw2 > pw * 0.62) { lw2 = (int)(pw * 0.62); lh2 = (int)((double)logo_h * lw2 / logo_w); }
        int lx = px + (pw - lw2) / 2, ly = py + (int)(1.2 * u) + (title_h - lh2) / 2;
        for (int y = 0; y < lh2; y++) for (int x = 0; x < lw2; x++) {
            double sx = (x + 0.5) * logo_w / lw2 - 0.5, sy = (y + 0.5) * logo_h / lh2 - 0.5;
            int x0 = (int)sx, y0 = (int)sy; double fx = sx - x0, fy = sy - y0;
            if (x0 < 0) { x0 = 0; fx = 0; } if (y0 < 0) { y0 = 0; fy = 0; }
            int x1 = x0 + 1 < logo_w ? x0 + 1 : x0, y1 = y0 + 1 < logo_h ? y0 + 1 : y0;
            double acc[4] = {0};
            const uint32_t q[4] = { logo_px[y0 * logo_w + x0], logo_px[y0 * logo_w + x1], logo_px[y1 * logo_w + x0], logo_px[y1 * logo_w + x1] };
            const double wq[4] = { (1 - fx) * (1 - fy), fx * (1 - fy), (1 - fx) * fy, fx * fy };
            for (int k = 0; k < 4; k++) { double a = (q[k] >> 24) / 255.0 * wq[k]; acc[0] += ((q[k] >> 16) & 255) * a; acc[1] += ((q[k] >> 8) & 255) * a; acc[2] += (q[k] & 255) * a; acc[3] += a; }
            if (acc[3] > 0.003) put(&c, lx + x, ly + y, (int)(acc[0] / acc[3]), (int)(acc[1] / acc[3]), (int)(acc[2] / acc[3]), (int)(acc[3] * 255));
        }
    } else {
        font_t ft = font(&f_title, (int)(7.5 * u));
        const char *t = "FIGHTIN' SPIRIT";
        text(&c, ft, t, px + (pw - text_w(ft, t)) / 2, py + (int)(3.5 * u), FLAME, 0, 0, 0);
    }
    font_t fs = font(&f_body, (int)(2.2 * u));
    const char *sub = "CD32 remaster";
    text(&c, fs, sub, px + pw - (int)(3 * u) - text_w(fs, sub), py + (int)(2.4 * u), FLAT, 150, 160, 195);
    /* schede */
    int tsz = (int)(3.6 * u), tw, gap = (int)(3.5 * u);
    font_t fTab;
    for (;;) {
        fTab = font(&f_title, tsz);
        tw = 0; for (int i = 0; i < TAB_COUNT; i++) tw += text_w(fTab, tab_names[i]);
        if (tw + gap * (TAB_COUNT - 1) <= pw - 6 * u || tsz <= 10) break;
        tsz--;
    }
    int tx = px + (pw - (tw + gap * (TAB_COUNT - 1))) / 2, ty = py + (int)(20.0 * u);
    for (int i = 0; i < TAB_COUNT; i++) {
        const char *nm = tab_names[i];
        int wdt = text_w(fTab, nm);
        if (i == tab) {
            text(&c, fTab, nm, tx, ty, FLAME, 0, 0, 0);
            rect(&c, tx, ty + tsz * 5 / 4 + (int)(0.6 * u), wdt, (int)(0.45 * u) + 1, 226, 172, 92, 255);
        } else text(&c, fTab, nm, tx, ty, FLAT, 140, 152, 190);
        tx += wdt + gap;
    }
    int ly = ty + tsz * 5 / 4 + (int)(1.9 * u);
    rect(&c, px + (int)(3 * u), ly, pw - (int)(6 * u), 1 + (int)(0.12 * u), 50, 90, 190, 255);
    /* voci */
    const item_t *its = tabs[tab].it; int n = tabs[tab].n;
    if (tab == TAB_EXTRA) gallery(&c, px + (int)(6 * u), ly + (int)(3.0 * u), pw - (int)(10 * u), py + ph - (int)(8 * u) - ly - (int)(3 * u), u);
    else {
    int y0 = ly + (int)(2.0 * u), y1 = py + ph - (int)(7.5 * u);
    int rowh = (int)(5.0 * u);
    if (n * rowh > y1 - y0) rowh = (y1 - y0) / n;
    if (rowh < (int)(3.4 * u)) rowh = (int)(3.4 * u);
    int lines = (y1 - y0) / rowh;
    if (sel < top) top = sel;
    if (sel >= top + lines) top = sel - lines + 1;
    if (top < 0) top = 0;
    int isz = rowh * 56 / 100; if (isz > (int)(2.9 * u)) isz = (int)(2.9 * u);
    font_t fi = font(&f_body, isz);
    int lx = px + (int)(6 * u), rx = px + pw - (int)(6 * u);
    for (int k = 0; k < lines && top + k < n; k++) {
        int i = top + k; const item_t *it = &its[i];
        int y = y0 + k * rowh, ty2 = y + (rowh - fi.line) / 2;
        if (it->type == IT_HDR) {
            font_t fg = font(&f_title, isz * 11 / 10);
            int hw = text(&c, fg, it->label, lx - (int)(2 * u), y + (rowh - fg.line) / 2, STORM, 0, 0, 0);
            int lx2 = lx - (int)(2 * u) + hw + (int)(1.5 * u);
            if (lx2 < rx) rect(&c, lx2, y + rowh / 2, rx + (int)(2 * u) - lx2, 1, 50, 90, 190, 200);
            continue;
        }
        int s = i == sel;
        if (s) {
            rect(&c, lx - (int)(3 * u), y + rowh / 10, rx - lx + (int)(6 * u), rowh - rowh / 5, 22, 40, 112, 235);
            rect(&c, lx - (int)(3 * u), y + rowh / 10, (int)(0.6 * u) + 1, rowh - rowh / 5, 240, 196, 110, 255);
        }
        int info = it->type == IT_INFO;
        text(&c, fi, it->label, lx, ty2, FLAT, s ? 255 : info ? 170 : 214, s ? 255 : info ? 180 : 222, s ? 255 : info ? 205 : 240);
        if (info && it->info) {
            text(&c, fi, it->info, rx - text_w(fi, it->info), ty2, FLAT, 150, 165, 200);
            continue;
        }
        char v[128]; item_value(it, v, sizeof v);
        if (it->type == IT_ACTION && it->action == act_load) { const char *si = fe_slot_info(slot_idx + 1); snprintf(v, sizeof v, "%s", si ? si : tr("vuoto")); }
        if (it->type == IT_ACTION && it->action == act_save) { const char *si = fe_slot_info(slot_idx + 1); snprintf(v, sizeof v, "slot %d%s", slot_idx + 1, si ? tr("  (sovrascrive)") : ""); }
        if (v[0]) {
            char str[200];
            if (it->type == IT_ACTION) snprintf(str, sizeof str, "%s", v);
            else snprintf(str, sizeof str, "\xe2\x80\xb9  %s  \xe2\x80\xba", v);
            text(&c, fi, str, rx - text_w(fi, str), ty2, FLAT, s ? 255 : 236, s ? 226 : 196, s ? 150 : 118);
        }
    }
    }
    if (tab == TAB_EXTRA && ex_view) { viewer(&c, u); return 1; }
    const char *help = msg[0] ? msg : tab == TAB_EXTRA ? "Tab / LB RB: scheda      Frecce: scegli      Invio / A: guarda      F1 / Esc / B: chiudi" : s_help;
    font_t fh = font(&f_body, (int)(2.3 * u));
    int hw = text_w(fh, help);
    if (hw > pw - 4 * u) { fh = font(&f_body, (int)(2.3 * u * (pw - 4 * u) / hw)); hw = text_w(fh, help); }
    text(&c, fh, help, px + (pw - hw) / 2, py + ph - (int)(5.0 * u), FLAT, msg[0] ? 255 : 150, msg[0] ? 214 : 162, msg[0] ? 130 : 198);
    return 1;
}

/* ------------------------------------------------------------- pannelli laterali con le mosse */
#include "moves_data.h"
static const uint32_t *art_port[FS_NFIGHTERS], *art_plate[FS_NFIGHTERS];
static int art_pw, art_ph, art_lw, art_lh, pan_dirty = 1;
void panels_set_art(int i, const uint32_t *port, int pw, int ph, const uint32_t *plate, int lw, int lh)
{ if (i < 0 || i >= FS_NFIGHTERS) return; art_port[i] = port; art_plate[i] = plate; art_pw = pw; art_ph = ph; art_lw = lw; art_lh = lh; pan_dirty = 1; }
void panels_invalidate(void) { pan_dirty = 1; }

/* immagine ARGB scalata (bilineare, alfa premoltiplicata), eventualmente specchiata */
static void blit_img(canvas_t *c, const uint32_t *px, int iw, int ih, int x0, int y0, int w, int h, int mirror)
{
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        double sx = (x + 0.5) * iw / w - 0.5, sy = (y + 0.5) * ih / h - 0.5;
        if (mirror) sx = iw - 1 - sx;
        int xa = (int)floor(sx), ya = (int)floor(sy); double fx = sx - xa, fy = sy - ya;
        double acc[4] = {0};
        for (int k = 0; k < 4; k++) {
            int xx = xa + (k & 1), yy = ya + (k >> 1); if (xx < 0) xx = 0; if (yy < 0) yy = 0; if (xx >= iw) xx = iw - 1; if (yy >= ih) yy = ih - 1;
            uint32_t q = px[yy * iw + xx]; double wq = ((k & 1) ? fx : 1 - fx) * ((k >> 1) ? fy : 1 - fy), a = (q >> 24) / 255.0 * wq;
            acc[0] += ((q >> 16) & 255) * a; acc[1] += ((q >> 8) & 255) * a; acc[2] += (q & 255) * a; acc[3] += a;
        }
        if (acc[3] > 0.003) put(c, x0 + x, y0 + y, (int)(acc[0] / acc[3]), (int)(acc[1] / acc[3]), (int)(acc[2] / acc[3]), (int)(acc[3] * 255));
    }
}
static void frame_box(canvas_t *c, int px, int py, int pw, int ph, double u)
{
    for (int y = py; y < py + ph; y++) {
        double t = (double)(y - py) / ph, g = t < 0.18 ? (0.18 - t) / 0.18 : 0;
        rect(c, px, y, pw, 1, (int)(10 + 20 * g * g), (int)(13 + 32 * g * g), (int)(32 - 10 * t + 60 * g * g), 235);
    }
    int gl = (int)(0.5 * u) + 1, in = gl + (int)(0.7 * u) + 1;
    rect(c, px, py, pw, gl, 214, 158, 82, 255); rect(c, px, py + ph - gl, pw, gl, 214, 158, 82, 255);
    rect(c, px, py, gl, ph, 214, 158, 82, 255); rect(c, px + pw - gl, py, gl, ph, 214, 158, 82, 255);
    rect(c, px + in, py + in, pw - 2 * in, 1, 70, 140, 255, 255); rect(c, px + in, py + ph - in - 1, pw - 2 * in, 1, 70, 140, 255, 255);
    rect(c, px + in, py + in, 1, ph - 2 * in, 70, 140, 255, 255); rect(c, px + pw - in - 1, py + in, 1, ph - 2 * in, 70, 140, 255, 255);
    int rr = (int)(1.6 * u) + 2, cx[4] = { px, px + pw - 1, px, px + pw - 1 }, cy[4] = { py, py, py + ph - 1, py + ph - 1 };
    for (int k = 0; k < 4; k++) for (int j = -rr; j <= rr; j++) for (int i = -rr; i <= rr; i++) {
        double d = sqrt((double)i * i + j * j); if (d > rr + 0.5) continue;
        int a = d > rr - 0.5 ? (int)(255 * (rr + 0.5 - d)) : 255;
        if (d > rr - 1.6 * (u / 3 + 1)) put(c, cx[k] + i, cy[k] + j, 226, 172, 92, a);
        else put(c, cx[k] + i, cy[k] + j, 40, 90 + (int)(80 * (1 - d / rr)), 220, a);
    }
}
/* freccia nel tasto: dir come il tastierino numerico */
static void arrow_icon(canvas_t *c, int x, int y, int s, int dir)
{
    static const double ang[10] = { 0, 135, 90, 45, 180, 0, 0, -135, -90, -45 };
    double a = ang[dir] * M_PI / 180, ca = cos(a), sa = sin(a), r = s / 2.0, cx = x + r, cy = y + r;
    for (int j = 0; j < s; j++) for (int i = 0; i < s; i++) {
        int bg = 0, fg = 0;
        for (int q = 0; q < 9; q++) {
            double px = i + (q % 3 + 0.5) / 3 - r, py = j + (q / 3 + 0.5) / 3 - r;
            double ex = fabs(px) - r * 0.62, ey = fabs(py) - r * 0.62; double d = sqrt((ex > 0 ? ex * ex : 0) + (ey > 0 ? ey * ey : 0));
            if (d < r * 0.36) bg++;
            double ux = (px * ca + py * sa) / r, uy = (-px * sa + py * ca) / r;   /* nel sistema della freccia (verso destra) */
            if ((ux > -0.62 && ux < 0.08 && fabs(uy) < 0.15) || (ux >= 0.08 && ux < 0.62 && fabs(uy) < (0.62 - ux) * 0.9)) fg++;
        }
        if (bg) put(c, (int)cx - (int)r + i, (int)cy - (int)r + j, 40, 30, 22, bg * 255 / 9);
        if (fg) put(c, (int)cx - (int)r + i, (int)cy - (int)r + j, 236, 190, 110, fg * 255 / 9);
    }
}
static void fire_icon(canvas_t *c, int x, int y, int s)
{
    double r = s / 2.0;
    for (int j = 0; j < s; j++) for (int i = 0; i < s; i++) {
        double dx = i + 0.5 - r, dy = j + 0.5 - r, d = sqrt(dx * dx + dy * dy);
        if (d > r) continue;
        int a = d > r - 1 ? (int)(255 * (r - d)) : 255;
        double h = 1 - sqrt((dx + r * 0.35) * (dx + r * 0.35) + (dy + r * 0.35) * (dy + r * 0.35)) / r; if (h < 0) h = 0;
        put(c, x + i, y + j, 200 + (int)(55 * h), 30 + (int)(150 * h * h), 25 + (int)(120 * h * h), a);
    }
}
/* comando: "J 2 1 4+F", "4h1 6+F"; mirror = personaggio rivolto a sinistra */
static int draw_cmd(canvas_t *c, font_t fs, const char *cmd, int x, int y, int s, int mirror, int maxw)
{
    int x0 = x, gap = s / 5;
    for (const char *p = cmd; *p; ) {
        if (*p == ' ') { p++; continue; }
        if (*p == 'J') { const char *t = "IN SALTO"; int w = text_w(fs, t) + s / 2;
            rect(c, x, y + s / 8, w, s * 3 / 4, 70, 140, 255, 200); text(c, fs, t, x + s / 4, y + (s - fs.line) / 2, FLAT, 255, 255, 255); x += w + gap; p++; continue; }
        if (*p == 'F') { fire_icon(c, x, y, s); x += s + gap; p++; continue; }
        if (*p == '+') { text(c, fs, "+", x, y + (s - fs.line) / 2, FLAT, 220, 220, 230); x += text_w(fs, "+") + gap; p++; continue; }
        if (*p >= '1' && *p <= '9') {
            int d = *p - '0'; if (mirror) { static const int mr[10] = { 0, 3, 2, 1, 6, 5, 4, 9, 8, 7 }; d = mr[d]; }
            arrow_icon(c, x, y, s, d); x += s; p++;
            if (*p == 'h') { char t[8]; snprintf(t, sizeof t, "%cs", p[1]); text(c, fs, t, x + 1, y + s - fs.line, FLAT, 255, 210, 120); x += text_w(fs, t) + 2; p += 2; }
            x += gap; continue;
        }
        p++;
    }
    (void)maxw; return x - x0;
}
/* testo a capo sulle parole; ritorna la y finale */
static int wrap(canvas_t *c, font_t f, const char *s, int x, int y, int w, int ymax, int r, int g, int b)
{
    s = tr(s);
    char line[256] = ""; const char *p = s;
    while (*p) {
        const char *e = p; while (*e && *e != ' ') e++;
        char trial[256]; snprintf(trial, sizeof trial, "%s%s%.*s", line, *line ? " " : "", (int)(e - p), p);
        if (text_w(f, trial) > w && *line) { if (y + f.line > ymax) return y; text(c, f, line, x, y, FLAT, r, g, b); y += f.line; line[0] = 0; continue; }
        snprintf(line, sizeof line, "%s", trial); p = *e ? e + 1 : e;
    }
    if (*line && y + f.line <= ymax) { text(c, f, line, x, y, FLAT, r, g, b); y += f.line; }
    return y;
}
static int panel_one(canvas_t *c, int px, int py, int pw, int ph, int ch, int mirror, const char *who, int sp)
{
    double u = pw / 100.0; if (ph / 170.0 < u) u = ph / 170.0;
    if (c->w) frame_box(c, px, py, pw, ph, u);
    int ix = px + (int)(7 * u), iw = pw - (int)(14 * u), y = py + (int)(6 * u), ymax = py + ph - (int)(6 * u);
    font_t fh = font(&f_title, (int)(9.5 * u)), fb = font(&f_body, (int)(7.2 * u)), fs = font(&f_body, (int)(5.6 * u)), fn = font(&f_title, (int)(15 * u));
    text(c, fs, who, ix, y, FLAT, 150, 170, 210); y += fs.line + (int)(2 * u);
    if (ch < 0) {
        if (logo_px) { int lw = iw, lh = logo_h * lw / logo_w; blit_img(c, logo_px, logo_w, logo_h, ix, y, lw, lh, 0); y += lh + (int)(6 * u); }
        text(c, fh, "CONSIGLI", ix, y, STORM, 0, 0, 0); y += fh.line + (int)(1.5 * u);
        rect(c, ix, y, iw, 1, 70, 140, 255, 200); y += (int)(4 * u);
        static const char *tips[] = { "F1 o Back+Start: menu delle impostazioni.", "F5 / F9: salva e carica lo stato.",
            "Pad CD32: nelle opzioni del gioco imposta PLY CONTROL su CD32 per avere tutti i tasti.",
            "Menu Trucchi: Super Fightin' Spirit con Jenshi e Shiro.", "Le mosse speciali compaiono qui quando scegli il personaggio." };
        for (int i = 0; i < 5; i++) { y = wrap(c, fb, tips[i], ix, y, iw, ymax, 225, 225, 235); y += (int)(4 * u) + sp; }
        return y;
    }
    const fighter_moves_t *f = &fs_moves[ch];
    if (art_port[ch]) {
        int w = iw, h = (int)(w * (double)art_ph / art_pw * 0.94);
        blit_img(c, art_port[ch], art_pw, art_ph, ix, y, w, h, mirror); y += h + (int)(1 * u);
    }
    text(c, fn, f->fighter, ix, y, FLAME, 0, 0, 0); y += fn.line + (int)(0.5 * u);
    text(c, fs, f->fullname, ix, y, FLAT, 255, 210, 120); y += fs.line + (int)(5 * u);
    y += sp;
    text(c, fh, "MOSSE SPECIALI", ix, y, STORM, 0, 0, 0); y += fh.line + (int)(1.5 * u);
    rect(c, ix, y, iw, 1, 70, 140, 255, 200); y += (int)(4 * u);
    int s = (int)(9.5 * u);
    for (int i = 0; i < 4; i++) {
        const move_t *m = &f->m[i];
        text(c, fb, m->name, ix, y, FLAT, 240, 240, 245); y += fb.line + (int)(1 * u);
        draw_cmd(c, fs, m->cmd, ix, y, s, mirror, iw); y += s + (int)(1.5 * u);
        if (m->note) { y = wrap(c, fs, m->note, ix, y, iw, ymax, 150, 190, 255); }
        y += (int)(4.5 * u) + sp;
    }
    rect(c, ix, y, iw, 1, 214, 158, 82, 160); y += (int)(4 * u);
    y = wrap(c, fs, f->bio, ix, y, iw, ymax - (mirror ? fs.line * 2 : 0), 190, 195, 215);
    if (mirror) { wrap(c, fs, "Comandi con il personaggio sul lato destro.", ix, ymax - fs.line * 2, iw, ymax, 120, 140, 180); y += fs.line * 2; }
    return y;
}
/* due passate: misura su una tela vuota, poi distribuisce lo spazio libero */
static void panel_fit(canvas_t *c, int px, int py, int pw, int ph, int ch, int mirror, const char *who)
{
    canvas_t dry = { c->px, 0, 0 };
    int end = panel_one(&dry, px, py, pw, ph, ch, mirror, who, 0);
    int free_ = py + ph - (int)(ph * 0.04) - end, n = ch < 0 ? 5 : 5;
    int sp = free_ > 0 ? free_ / n : 0; if (sp > ph / 25) sp = ph / 25;
    panel_one(c, px, py, pw, ph, ch, mirror, who, sp);
}
int panels_render(uint32_t *out, int W, int H, int gx0, int gx1, int p1, int p2)
{
    static int lw, lh, l1 = -9, l2 = -9, lg0, lg1;
    if (!pan_dirty && lw == W && lh == H && p1 == l1 && p2 == l2 && gx0 == lg0 && gx1 == lg1) return 0;
    pan_dirty = 0; lw = W; lh = H; l1 = p1; l2 = p2; lg0 = gx0; lg1 = gx1;
    fonts_init();
    memset(out, 0, (size_t)W * H * 4);
    canvas_t c = { out, W, H };
    int side = gx0, m = side / 22 + 2, pw = side - 2 * m, ph = H - 2 * m;
    if (pw > ph * 0.62) pw = (int)(ph * 0.62);
    panel_fit(&c, (side - pw) / 2, m, pw, ph, p1, 0, p2 >= 0 ? "GIOCATORE 1" : p1 >= 0 ? "SELEZIONE" : "FIGHTIN' SPIRIT CD32");
    panel_fit(&c, gx1 + (W - gx1 - pw) / 2, m, pw, ph, p2, p2 >= 0, p2 >= 0 ? "GIOCATORE 2" : "REMASTER");
    return 1;
}

/* ------------------------------------------------------------- riquadro della pausa (il gioco non ne disegna) */
void pause_banner(uint32_t *out, int W, int H, int gx0, int gx1, int gy0, int gy1)
{
    fonts_init();
    canvas_t c = { out, W, H };
    int gw = gx1 - gx0, pw = gw * 56 / 100, ph = (gy1 - gy0) * 34 / 100;
    int px = gx0 + (gw - pw) / 2, py = gy0 + (gy1 - gy0 - ph) / 2;
    double u = pw / 100.0;
    frame_box(&c, px, py, pw, ph, u);
    font_t ft = font(&f_title, (int)(14 * u)), fb = font(&f_body, (int)(4.6 * u));
    int tw = text_w(ft, "PAUSA"); text(&c, ft, "PAUSA", px + (pw - tw) / 2, py + (int)(4 * u), FLAME, 0, 0, 0);
    static const char *l[3] = { "Play o un altro tasto: riprendi", "Blu (B sul pad Xbox): abbandona l'incontro", "F1: impostazioni" };
    int y = py + (int)(6 * u) + ft.line;
    for (int i = 0; i < 3; i++) { int w = text_w(fb, l[i]); text(&c, fb, l[i], px + (pw - w) / 2, y, FLAT, i == 1 ? 255 : 225, i == 1 ? 190 : 228, i == 1 ? 120 : 240); y += fb.line + (int)(1.2 * u); }
}
