// Frontend del remaster: finestra OpenGL (filtri come Pray for Death: Dead Again), menu F1, pad CD32,
// salvataggi istantanei, installazione dall'immagine CD dell'utente
#include "machine.h"
#include "settings.h"
const char *tr(const char *s); extern int ui_lang;
#include <SDL.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#include "../third/stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../third/stb_image_write.h"
#ifdef _WIN32
#include <windows.h>
#include <commdlg.h>
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#else
#define MKDIR(p) mkdir(p, 0755)
#endif

extern uint32_t fb[288][768];
extern int16_t abuf[]; extern int abuf_n;
extern uint32_t live_joy[2];
extern char hle_savedir[];
extern double fx_gain, cd_gain, stereo_sep; extern int led_filter_mode;
extern uint32_t cheat_flags;
extern int hle_language;
void core_start(const char *dir);
void run_frames(int n);
int machine_state_file(const char *path, int save);
int cdmain_resident_pub(void);
uint32_t chipset_cop1_bpl1pt(void);
int hle_skip_cd_wait(void);
const char *install_from_cue(const char *cue, const char *outdir, void (*progress)(const char *, double));
// gl.c
int gl_init(SDL_Window *w); void gl_set_vsync(int on);
void gl_present(const uint32_t *rgb, int tw, int th, int fw, int fh, const uint32_t *ovl, int ovl_dirty,
                const uint32_t *hd, int hd_on, int hd_y0, int hd_y1);
void gl_screenshot(const char *path);
void gl_layout(int ow, int oh, int fw, int fh, int *vx, int *vy, int *vw, int *vh);
// menu.c
void menu_set_logo(const uint32_t *px, int w, int h);

enum { J_RIGHT = 1 << 0, J_LEFT = 1 << 1, J_DOWN = 1 << 2, J_UP = 1 << 3, J_PLAY = 1 << 17, J_REV = 1 << 18, J_FWD = 1 << 19,
       J_GREEN = 1 << 20, J_YELLOW = 1 << 21, J_RED = 1 << 22, J_BLUE = 1 << 23 };

static SDL_Window *win;
static char datadir[1024];
static int use_gl;
static SDL_Renderer *fb_ren; static SDL_Texture *fb_tex, *fb_ovl; static int fb_ovl_w, fb_ovl_h;   // riserva senza OpenGL 3.3
static int want_quit;

// ---------------------------------------------------------------- installazione (finestra separata e semplice)
static SDL_Window *iwin; static SDL_Renderer *iren;
static void progress(const char *msg, double p) {
    static char last[256];
    if (msg && strcmp(msg, last)) { snprintf(last, sizeof last, "%s", msg); char t[300]; snprintf(t, sizeof t, tr("Fightin' Spirit - installazione: %s"), msg); SDL_SetWindowTitle(iwin, t); }
    SDL_Event e; while (SDL_PollEvent(&e)) if (e.type == SDL_QUIT) exit(0);
    int w, h; SDL_GetRendererOutputSize(iren, &w, &h);
    SDL_SetRenderDrawColor(iren, 10, 14, 34, 255); SDL_RenderClear(iren);
    SDL_Rect frame = { w / 8 - 4, h / 2 - 20, w * 3 / 4 + 8, 40 };
    SDL_SetRenderDrawColor(iren, 214, 158, 82, 255); SDL_RenderFillRect(iren, &frame);
    SDL_Rect bar = { w / 8, h / 2 - 16, w * 3 / 4, 32 };
    SDL_SetRenderDrawColor(iren, 20, 28, 60, 255); SDL_RenderFillRect(iren, &bar);
    bar.w = (int)(bar.w * p);
    SDL_SetRenderDrawColor(iren, 70, 140, 255, 255); SDL_RenderFillRect(iren, &bar);
    SDL_RenderPresent(iren);
}
static int choose_cue(char *out, int n) {
#ifdef _WIN32
    OPENFILENAMEA ofn; memset(&ofn, 0, sizeof ofn); out[0] = 0;
    ofn.lStructSize = sizeof ofn;
    ofn.lpstrFilter = "Immagine CD (*.cue)\0*.cue\0Tutti i file\0*.*\0";
    ofn.lpstrFile = out; ofn.nMaxFile = n;
    ofn.lpstrTitle = tr("Scegli il file .cue di Fightin' Spirit (CD32)");
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    return GetOpenFileNameA(&ofn);
#else
    (void)out; (void)n; return 0;
#endif
}
static void make_shortcut(void) {
#ifdef _WIN32
    char exe[MAX_PATH]; GetModuleFileNameA(NULL, exe, MAX_PATH);
    char dir[MAX_PATH]; strcpy(dir, exe); char *s = strrchr(dir, '\\'); if (s) *s = 0;
    char qexe[2 * MAX_PATH], qdir[2 * MAX_PATH]; int j = 0;
    for (int i = 0; exe[i] && j < (int)sizeof qexe - 2; i++) { if (exe[i] == '\'') qexe[j++] = '\''; qexe[j++] = exe[i]; } qexe[j] = 0; j = 0;
    for (int i = 0; dir[i] && j < (int)sizeof qdir - 2; i++) { if (dir[i] == '\'') qdir[j++] = '\''; qdir[j++] = dir[i]; } qdir[j] = 0;
    char cmd[4096];
    snprintf(cmd, sizeof cmd, "powershell -NoProfile -ExecutionPolicy Bypass -Command \"$s=(New-Object -ComObject WScript.Shell).CreateShortcut([Environment]::GetFolderPath('Desktop')+'\\Fightin Spirit CD32.lnk');"
             "$s.TargetPath='%s';$s.WorkingDirectory='%s';$s.IconLocation='%s,0';$s.Save()\"", qexe, qdir, qexe);
    STARTUPINFOA si; PROCESS_INFORMATION pi; memset(&si, 0, sizeof si); si.cb = sizeof si;
    if (CreateProcessA(NULL, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
        WaitForSingleObject(pi.hProcess, 15000); CloseHandle(pi.hProcess); CloseHandle(pi.hThread); }
#endif
}
static int installed(void) {
    char p[1200]; snprintf(p, sizeof p, "%s/installed.ok", datadir);
    FILE *f = fopen(p, "r"); if (f) { fclose(f); return 1; } return 0;
}
static int run_install(const char *cuearg) {
    iwin = SDL_CreateWindow(tr("Fightin' Spirit CD32 - installazione"), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 720, 240, 0);
    iren = SDL_CreateRenderer(iwin, -1, 0);
    char cue[1024] = "";
    if (cuearg) snprintf(cue, sizeof cue, "%s", cuearg);
    else {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, "Fightin' Spirit CD32",
            tr("Prima esecuzione: scegli il file .cue della tua immagine CD di Fightin' Spirit (CD32).\nI file del gioco vengono copiati nella cartella FightinSpirit_data accanto al programma."), iwin);
        if (!choose_cue(cue, sizeof cue)) {
            SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Fightin' Spirit CD32", tr("Serve l'immagine CD (.cue) per installare il gioco.\nPuoi anche trascinare il .cue sull'eseguibile."), iwin);
            return 0;
        }
    }
    const char *err = install_from_cue(cue, datadir, progress);
    if (err) { SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, tr("Fightin' Spirit CD32 - installazione"), err, iwin); return 0; }
    make_shortcut();
    SDL_DestroyRenderer(iren); SDL_DestroyWindow(iwin); iren = NULL; iwin = NULL;
    return 1;
}

// ---------------------------------------------------------------- logo del gioco (catturato dal titolo)
static uint32_t *logo; static int logo_w, logo_h;
static void logo_path(char *p, size_t n) { snprintf(p, n, "%s/logo.png", datadir); }
static void tribute_menu_logo(void);
static void logo_load(void) {
    /* il logo della remaster (tools/logo.py), originale: niente grafica del gioco */
    extern const unsigned char art_logo[]; extern const unsigned int art_logo_size;
    int w, h, ch; unsigned char *d = stbi_load_from_memory(art_logo, (int)art_logo_size, &w, &h, &ch, 4);
    if (!d) return;
    logo = malloc((size_t)w * h * 4); logo_w = w; logo_h = h;
    for (int i = 0; i < w * h; i++) logo[i] = ((uint32_t)d[i * 4 + 3] << 24) | (d[i * 4] << 16) | (d[i * 4 + 1] << 8) | d[i * 4 + 2];
    stbi_image_free(d);
    tribute_menu_logo();
}
// il titolo (tigre, FIGHTIN', drago, SPIRIT) e' nelle righe 0x2c..0xd8 della bitmap a 5 piani
static void logo_capture(void) {
    static int seen;
    if (logo) return;
    if (!cdmain_resident_pub() || chipset_cop1_bpl1pt() != 0x782d8) { seen = 0; return; }
    if (++seen < 40) return;
    const int y0 = 0x2c - 0x1A, hh = 0x104 - 0x2c, ww = 320;
    unsigned char *png = malloc((size_t)ww * hh * 4);
    logo = malloc((size_t)ww * hh * 4); logo_w = ww; logo_h = hh;
    for (int y = 0; y < hh; y++) for (int x = 0; x < ww; x++) {
        uint32_t c = fb[y0 + y][82 + x * 2];
        int r = (c >> 16) & 255, g = (c >> 8) & 255, b = c & 255;
        // il cielo scuro diventa trasparente, i bordi sfumano
        double lum = (0.3 * r + 0.59 * g + 0.11 * b) / 255.0;
        double a = lum * 3.2; if (a > 1) a = 1;
        double ex = x < 24 ? x / 24.0 : x > ww - 25 ? (ww - 1 - x) / 24.0 : 1, ey = y > hh - 12 ? (hh - 1 - y) / 12.0 : 1;
        a *= ex * ey;
        int al = (int)(a * 255);
        logo[y * ww + x] = ((uint32_t)al << 24) | (r << 16) | (g << 8) | b;
        png[(y * ww + x) * 4] = r; png[(y * ww + x) * 4 + 1] = g; png[(y * ww + x) * 4 + 2] = b; png[(y * ww + x) * 4 + 3] = al;
    }
    char p[1200]; logo_path(p, sizeof p);
    stbi_write_png(p, ww, hh, 4, png, ww * 4);
    free(png);
    tribute_menu_logo();
}

static int title_reached;
// ---------------------------------------------------------------- ritratti dei personaggi (catturati dalla selezione)
#include "moves_data.h"
static uint32_t *port[FS_NFIGHTERS], *plate[FS_NFIGHTERS];
#define PORT_W 114
#define PORT_H 96
#define PLATE_W 97
#define PLATE_H 28
static void port_path(char *p, size_t n, int i, int pl) { snprintf(p, n, "%s/ritratti/%s%02d.png", datadir, pl ? "nome" : "ritratto", i); }
static uint32_t *img_load(const char *p, int ew, int eh) {
    int w, h, ch; unsigned char *d = stbi_load(p, &w, &h, &ch, 4); if (!d) return NULL;
    if (w != ew || h != eh) { stbi_image_free(d); return NULL; }
    uint32_t *o = malloc((size_t)w * h * 4);
    for (int i = 0; i < w * h; i++) o[i] = ((uint32_t)d[i * 4 + 3] << 24) | (d[i * 4] << 16) | (d[i * 4 + 1] << 8) | d[i * 4 + 2];
    stbi_image_free(d); return o;
}
static void ports_load(void) {
    char p[1200];
    for (int i = 0; i < FS_NFIGHTERS; i++) {
        port_path(p, sizeof p, i, 0); port[i] = img_load(p, PORT_W, PORT_H);
        port_path(p, sizeof p, i, 1); plate[i] = img_load(p, PLATE_W, PLATE_H);
        panels_set_art(i, port[i], PORT_W, PORT_H, plate[i], PLATE_W, PLATE_H);
    }
}
static uint32_t *grab(int x0, int y0, int w, int h, int fade) {
    uint32_t bg = fb[2][300] & 0xFFFFFF, *o = malloc((size_t)w * h * 4);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        uint32_t c = fb[y0 + y][x0 + x * 2] & 0xFFFFFF; int a = c == bg ? 0 : 255;
        if (fade && x < 14) a = a * x / 14;
        o[y * w + x] = ((uint32_t)a << 24) | c;
    }
    return o;
}
static void img_save(const char *p, const uint32_t *px, int w, int h) {
    unsigned char *d = malloc((size_t)w * h * 4);
    for (int i = 0; i < w * h; i++) { d[i * 4] = px[i] >> 16; d[i * 4 + 1] = px[i] >> 8; d[i * 4 + 2] = px[i]; d[i * 4 + 3] = px[i] >> 24; }
    stbi_write_png(p, w, h, 4, d, w * 4); free(d);
}
// schermata di selezione: cursore fermo da 20 frame e immagine invariata, il ritratto grande e la targa col nome
static int on_select(void) { return cdmain_resident_pub() && chipset_cop1_bpl1pt() == 0x95de8; }
static void ports_capture(void) {
    static int last = -1, still; static uint32_t lasthash;
    if (!on_select()) { last = -1; return; }
    int cur = chip[FS_ADDR_SELCUR]; if (cur >= FS_NFIGHTERS) return;
    if (cur != last) { last = cur; still = 0; return; }
    uint32_t h = 2166136261u; for (int y = 80; y < 176; y++) for (int x = 48; x < 276; x += 3) h = (h ^ fb[y][x]) * 16777619u;
    if (getenv("FS_DBGP")) fprintf(stderr, "[port] cur=%d h=%08x still=%d\n", cur, h, still);
    if (h != lasthash) { lasthash = h; still = 0; return; }
    if (++still != 20 || port[cur]) return;
    char p[1200]; snprintf(p, sizeof p, "%s/ritratti", datadir); MKDIR(p);
    port[cur] = grab(48, 80, PORT_W, PORT_H, 1); plate[cur] = grab(290, 82, PLATE_W, PLATE_H, 0);
    port_path(p, sizeof p, cur, 0); img_save(p, port[cur], PORT_W, PORT_H);
    port_path(p, sizeof p, cur, 1); img_save(p, plate[cur], PLATE_W, PLATE_H);
    panels_set_art(cur, port[cur], PORT_W, PORT_H, plate[cur], PLATE_W, PLATE_H);
}
// personaggi da mostrare: in selezione il cursore, durante l'incontro i due scelti
static void panels_chars(int *p1, int *p2) {
    *p1 = *p2 = -1;
    if (!title_reached) return;
    if (on_select()) { int c = chip[FS_ADDR_SELCUR]; if (c < FS_NFIGHTERS) *p1 = c; return; }
    if (!cdmain_resident_pub()) { int a = chip[FS_ADDR_P1CHAR], b = chip[FS_ADDR_P2CHAR]; if (a < FS_NFIGHTERS && b < FS_NFIGHTERS) { *p1 = a; *p2 = b; } }
}

// ---------------------------------------------------------------- tributo Perpetual Craze sul titolo
extern const uint32_t tribute_pal[32]; extern const uint8_t tribute_px[256 * 320];
static uint32_t *superlogo; static int super_w = 168, super_h = 46;   // la scritta SUPER del gioco, catturata dal titolo
static int title_visible(void) { return cdmain_resident_pub() && chipset_cop1_bpl1pt() == 0x782d8; }
static int super_on(void) { return chip[0x35e1f + 0x5083] & 1; }
static void super_capture(void) {
    static int seen; char p[1200];
    if (superlogo) return;
    if (!title_visible() || !super_on()) { seen = 0; return; }
    if (++seen < 60) return;
    superlogo = malloc((size_t)super_w * super_h * 4);
    for (int y = 0; y < super_h; y++) for (int x = 0; x < super_w; x++) {
        uint32_t c = fb[40 + y][82 + 96 + x] & 0xFFFFFF;
        int r = c >> 16 & 255, g = c >> 8 & 255, b = c & 255, lum = (r * 3 + g * 6 + b) / 10;
        superlogo[y * super_w + x] = (r > 140 && b <= g + 10 && (r - b > 60 || lum > 200) ? 0xFF000000u : 0) | c;
    }
    { int n = super_w * super_h; int *st = malloc(n * sizeof(int)); uint8_t *seen2 = calloc(n, 1);
      for (int i = 0; i < n; i++) if ((superlogo[i] >> 24) && !seen2[i]) {
          int sp = 0, cnt = 0, *comp = malloc(n * sizeof(int)); st[sp++] = i; seen2[i] = 1;
          while (sp) { int k = st[--sp]; comp[cnt++] = k; int kx = k % super_w, ky = k / super_w;
              for (int d = 0; d < 4; d++) { int xx = kx + (d == 0) - (d == 1), yy = ky + (d == 2) - (d == 3);
                  if (xx < 0 || yy < 0 || xx >= super_w || yy >= super_h) continue; int q = yy * super_w + xx;
                  if ((superlogo[q] >> 24) && !seen2[q]) { seen2[q] = 1; st[sp++] = q; } } }
          if (cnt < 40) for (int j = 0; j < cnt; j++) superlogo[comp[j]] &= 0xFFFFFF;
          free(comp); }
      free(st); free(seen2); }
    // contorno scuro di un pixel intorno alle lettere
    uint32_t *t = malloc((size_t)super_w * super_h * 4); memcpy(t, superlogo, (size_t)super_w * super_h * 4);
    for (int y = 0; y < super_h; y++) for (int x = 0; x < super_w; x++) if (!(t[y * super_w + x] >> 24))
        for (int dy = -2; dy <= 2; dy++) for (int dx = -2; dx <= 2; dx++) {
            int xx = x + dx, yy = y + dy; if (xx < 0 || yy < 0 || xx >= super_w || yy >= super_h) continue;
            if (t[yy * super_w + xx] >> 24) { superlogo[y * super_w + x] = 0xFF200808u; dy = dx = 9; }
        }
    free(t);
    snprintf(p, sizeof p, "%s/super.png", datadir); img_save(p, superlogo, super_w, super_h);
}
static void super_load(void) { char p[1200]; snprintf(p, sizeof p, "%s/super.png", datadir); superlogo = img_load(p, super_w, super_h); }
// immagine del tributo nella zona del logo; sotto, le voci del menu del gioco sopra il mare
static void tribute_apply(uint32_t *pix, int tw) {
    for (int y = 0; y < 256; y++) {
        int r = 18 + y; if (r >= 288) break;
        uint32_t *d = &pix[r * tw];
        for (int x = 0; x < 320; x++) {
            if (r >= 0x104 - 0x1a && (d[2 * x] & 0xFFFFFF) != 0) continue;   // testo del menu
            d[2 * x] = d[2 * x + 1] = tribute_pal[tribute_px[y * 320 + x]];
        }
    }
    if (super_on() && superlogo)
        for (int y = 0; y < super_h; y++) for (int x = 0; x < super_w; x++) {
            uint32_t c = superlogo[y * super_w + x]; if (!(c >> 24)) continue;
            int r = 18 + 60 + y, xx = 2 * 26 + x; if (r < 288) pix[r * tw + xx] = c & 0xFFFFFF;
        }
}
static uint32_t *trib_logo;
static void tribute_menu_logo(void) {
    if (!cfg.tribute) { menu_set_logo(logo, logo_w, logo_h); return; }
    const int h = 206;
    if (!trib_logo) { trib_logo = malloc(320 * h * 4);
        for (int y = 0; y < h; y++) for (int x = 0; x < 320; x++) {
            double ex = x < 16 ? x / 16.0 : x > 303 ? (319 - x) / 16.0 : 1, ey = y > h - 16 ? (h - 1 - y) / 16.0 : 1;
            trib_logo[y * 320 + x] = ((uint32_t)(255 * ex * ey) << 24) | tribute_pal[tribute_px[y * 320 + x]]; } }
    menu_set_logo(trib_logo, 320, h);
}

// ---------------------------------------------------------------- extra: copertine, disco, manuale (cartella extra)
#include <dirent.h>
int extra_is_image(const char *n); int pdf_extract_jpegs(const char *pdf, const char *outdir, const char *base);
static char extra_names[96][256]; static int extra_n;
static uint32_t *extra_px[96]; static int extra_w[96], extra_h[96];
static int cmpstr(const void *a, const void *b) { return strcmp((const char *)a, (const char *)b); }
static void extra_scan(void) {
    char d[1200]; snprintf(d, sizeof d, "%s/extra", datadir);
    DIR *dir = opendir(d); if (!dir) return;
    struct dirent *de; int pdfs = 0;
    while ((de = readdir(dir))) {   // un PDF aggiunto a mano: le pagine si estraggono la prima volta
        size_t l = strlen(de->d_name);
        if (l > 4 && !SDL_strcasecmp(de->d_name + l - 4, ".pdf")) {
            char base[256], chk[1500], pdf[1500]; snprintf(base, sizeof base, "%.*s", (int)(l - 4), de->d_name);
            snprintf(chk, sizeof chk, "%s/%s_p01.jpg", d, base); FILE *t = fopen(chk, "rb");
            if (t) fclose(t); else { snprintf(pdf, sizeof pdf, "%s/%s", d, de->d_name); pdfs += pdf_extract_jpegs(pdf, d, base); }
        }
    }
    rewinddir(dir); (void)pdfs;
    while ((de = readdir(dir)) && extra_n < 96) if (extra_is_image(de->d_name)) snprintf(extra_names[extra_n++], 256, "%s", de->d_name);
    closedir(dir);
    qsort(extra_names, extra_n, 256, cmpstr);
}
int fe_extra_count(void) { return extra_n; }
const char *fe_extra_name(int i) { return i >= 0 && i < extra_n ? extra_names[i] : ""; }
const uint32_t *fe_extra_image(int i, int *w, int *h) {
    if (i < 0 || i >= extra_n) return NULL;
    if (!extra_px[i]) {
        char p[1500]; snprintf(p, sizeof p, "%s/extra/%s", datadir, extra_names[i]);
        int iw, ih, ch; unsigned char *d = stbi_load(p, &iw, &ih, &ch, 4); if (!d) return NULL;
        /* le scansioni enormi si riducono a 2048 righe per tenere bassa la memoria */
        int sc = ih > 2048 ? (ih + 2047) / 2048 : 1, ow = iw / sc, oh = ih / sc;
        uint32_t *o = malloc((size_t)ow * oh * 4);
        for (int y = 0; y < oh; y++) for (int x = 0; x < ow; x++) { const unsigned char *q = d + ((size_t)y * sc * iw + x * sc) * 4; o[y * ow + x] = 0xFF000000u | (q[0] << 16) | (q[1] << 8) | q[2]; }
        stbi_image_free(d); extra_px[i] = o; extra_w[i] = ow; extra_h[i] = oh;
    }
    *w = extra_w[i]; *h = extra_h[i]; return extra_px[i];
}

// ---------------------------------------------------------------- salvataggi istantanei
static void state_path(char *p, size_t n, int slot) { snprintf(p, n, "%s/stato%d.fss", hle_savedir, slot); }
static char slot_info_buf[4][80];
const char *fe_slot_info(int slot) {
    if (slot < 1 || slot > 4) return NULL;
    char p[1200]; state_path(p, sizeof p, slot);
    struct stat st; if (stat(p, &st)) return NULL;
    struct tm *tm = localtime(&st.st_mtime);
    strftime(slot_info_buf[slot - 1], sizeof slot_info_buf[0], tr("salvato il %d/%m alle %H:%M"), tm);
    return slot_info_buf[slot - 1];
}
void fe_save_state(int slot) {
    char p[1200], m[200]; state_path(p, sizeof p, slot);
    if (machine_state_file(p, 1)) snprintf(m, sizeof m, tr("Stato salvato nello slot %d"), slot);
    else snprintf(m, sizeof m, tr("Non riesco a scrivere lo slot %d"), slot);
    menu_message(m);
}
void fe_load_state(int slot) {
    char p[1200], m[200]; state_path(p, sizeof p, slot);
    if (machine_state_file(p, 0)) { snprintf(m, sizeof m, tr("Stato dello slot %d caricato"), slot); if (menu_open) menu_toggle(); }
    else snprintf(m, sizeof m, tr("Lo slot %d e' vuoto"), slot);
    menu_message(m);
}
static char boot_state[1200];
void fe_restart(void) { if (machine_state_file(boot_state, 0)) { if (menu_open) menu_toggle(); } }
void fe_quit(void) { want_quit = 1; }

// ---------------------------------------------------------------- impostazioni -> runtime
static int cur_fullscreen = -1, cur_vsync = -1;
void plat_settings_changed(void) {
    ui_lang = cfg.ui_lang; panels_invalidate();
    tribute_menu_logo();
    fx_gain = 1.6 * cfg.sound / 100.0; cd_gain = 0.6 * cfg.music / 100.0;
    stereo_sep = cfg.stereo / 100.0; led_filter_mode = cfg.ledfilter;
    { extern void amus_set_enabled(int); extern int amus_available(void), amus_enabled; static int warned;
      if (cfg.music_src && !amus_available()) { if (menu_open && !warned) menu_message("Musiche Amiga non installate: importale dai dischi floppy con il setup"); warned = 1; } else warned = 0;
      amus_set_enabled(cfg.music_src); }
    cheat_flags = (cfg.ch_super ? 1 : 0) | (cfg.ch_sd ? 2 : 0) | (cfg.ch_judge ? 4 : 0);
    if (win && cfg.fullscreen != cur_fullscreen) { cur_fullscreen = cfg.fullscreen; SDL_SetWindowFullscreen(win, cfg.fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0); }
    if (cfg.vsync != cur_vsync) { cur_vsync = cfg.vsync; if (use_gl) gl_set_vsync(cfg.vsync); }
    menu_invalidate();
}

// ---------------------------------------------------------------- pausa del gioco
/* Il gioco in pausa non disegna nulla: Play o un tasto riprende, il Blu abbandona l'incontro. La routine di pausa
   aspetta il fotogramma con bsr verso l'attesa del raster; la riconosciamo dall'indirizzo di ritorno sullo stack,
   cercato nel modulo dell'incontro (move.b ..,d0; cmpi.b #$bf,d0; beq; cmpi.b #$e6,d0) a ogni caricamento. */
static int game_paused(void) {
    static uint32_t ret, hash = 1;
    if (cdmain_resident_pub() || !title_reached) return 0;
    uint32_t h = 2166136261u; for (int i = 0; i < 64; i++) h = (h ^ chip[0x2db88 + i]) * 16777619u;
    if (h != hash) { hash = h; ret = 0;
        for (uint32_t a = 0x2db88 + 4; a < 0x2db88 + 0x9000; a += 2)
            if (chip[a] == 0x0c && chip[a + 1] == 0 && chip[a + 2] == 0 && chip[a + 3] == 0xbf && chip[a + 6] == 0x0c && chip[a + 7] == 0 && chip[a + 9] == 0xe6 && chip[a - 4] == 0x10 && chip[a - 3] == 0x3a) { ret = a - 4; break; }
        if (!ret) for (uint32_t a = 0x2db88 + 4; a < 0x2db88 + 0x9000; a += 2)
            if (chip[a] == 0x0c && chip[a + 1] == 0 && chip[a + 2] == 0 && chip[a + 3] == 0xbf && chip[a - 4] == 0x10 && chip[a - 3] == 0x3a) { ret = a - 4; break; } }
    uint32_t sp = cpu.a[7];
    if (!ret || sp + 4 > CHIP_SIZE) return 0;
    uint32_t r = (uint32_t)chip[sp] << 24 | chip[sp + 1] << 16 | chip[sp + 2] << 8 | chip[sp + 3];
    if (getenv("FS_FAKEPAUSE")) return 1;
    if (getenv("FS_DBGPAUSE")) fprintf(stderr, "[pausa] ret=%06x sp=%06x r=%06x pc=%06x\n", ret, sp, r, cpu.pc);
    return r == ret;
}

// ---------------------------------------------------------------- mosse speciali con un tasto
/* la sequenza del manuale (moves_data.h) suonata sul joystick del giocatore, specchiata se guarda a sinistra.
   Lato verso cui guarda: un byte per giocatore (0xFF = destra, 0 = sinistra), che si inverte quando si scavalcano. */
static const uint32_t FACING[2] = { 0x31d22, 0x31f30 };
typedef struct { uint32_t bits[256]; int n, pos; } macro_t;
static macro_t mac[2];
static int in_fight(void) { return !cdmain_resident_pub() && title_reached && chip[FS_ADDR_P1CHAR] < FS_NFIGHTERS && chip[FS_ADDR_P2CHAR] < FS_NFIGHTERS; }
static void mac_add(macro_t *m, uint32_t b, int frames) { while (frames-- > 0 && m->n < 256) m->bits[m->n++] = b; }
static uint32_t dir_bits(int d, int mirror) {
    static const uint32_t t[10] = { 0, J_DOWN | J_LEFT, J_DOWN, J_DOWN | J_RIGHT, J_LEFT, 0, J_RIGHT, J_UP | J_LEFT, J_UP, J_UP | J_RIGHT };
    uint32_t b = t[d];
    if (mirror) b = (b & ~(J_LEFT | J_RIGHT)) | (b & J_LEFT ? J_RIGHT : 0) | (b & J_RIGHT ? J_LEFT : 0);
    return b;
}
static void macro_start(int pl, int move) {     /* pl: 0 = giocatore 1, 1 = giocatore 2; move 1..4 */
    if (move < 1 || move > 4 || !in_fight() || mac[pl].pos < mac[pl].n) return;
    int ch = chip[pl ? FS_ADDR_P2CHAR : FS_ADDR_P1CHAR]; uint8_t fc = chip[FACING[pl]];
    int mirror = fc == 0xFF ? 0 : fc == 0 ? 1 : pl;
    macro_t *m = &mac[pl]; m->n = m->pos = 0;
    uint32_t last = 0;
    for (const char *p = fs_moves[ch].m[move - 1].cmd; *p; p++) {
        if (*p == 'J') { mac_add(m, J_UP, 4); mac_add(m, 0, 14); }
        else if (*p >= '1' && *p <= '9') {
            last = dir_bits(*p - '0', mirror);
            if (p[1] == 'h') { mac_add(m, last, (p[2] - '0') * 50 + 4); p += 2; } else mac_add(m, last, 3);
        } else if (*p == 'F') mac_add(m, last | J_RED, 5);
    }
    mac_add(m, 0, 2);
}
static uint32_t macro_bits(int pl, uint32_t user) {
    if (mac[pl].pos >= mac[pl].n) return user;
    return mac[pl].bits[mac[pl].pos++];
}

// ---------------------------------------------------------------- input
static SDL_GameController *pads[2];
static uint32_t key_bits(const Uint8 *k, int player) {
    uint32_t v = 0;
    if (player == 1) {
        if (k[SDL_SCANCODE_UP]) v |= J_UP; if (k[SDL_SCANCODE_DOWN]) v |= J_DOWN;
        if (k[SDL_SCANCODE_LEFT]) v |= J_LEFT; if (k[SDL_SCANCODE_RIGHT]) v |= J_RIGHT;
        if (k[SDL_SCANCODE_Z]) v |= J_RED; if (k[SDL_SCANCODE_X]) v |= J_BLUE;
        if (k[SDL_SCANCODE_C]) v |= J_YELLOW; if (k[SDL_SCANCODE_V]) v |= J_GREEN;
        if (k[SDL_SCANCODE_A]) v |= J_REV; if (k[SDL_SCANCODE_S]) v |= J_FWD;
        if (k[SDL_SCANCODE_RETURN] || k[SDL_SCANCODE_SPACE]) v |= J_PLAY;
    } else {
        if (k[SDL_SCANCODE_I]) v |= J_UP; if (k[SDL_SCANCODE_K]) v |= J_DOWN;
        if (k[SDL_SCANCODE_J]) v |= J_LEFT; if (k[SDL_SCANCODE_L]) v |= J_RIGHT;
        if (k[SDL_SCANCODE_1]) v |= J_RED; if (k[SDL_SCANCODE_2]) v |= J_BLUE;
        if (k[SDL_SCANCODE_3]) v |= J_YELLOW; if (k[SDL_SCANCODE_4]) v |= J_GREEN;
        if (k[SDL_SCANCODE_5]) v |= J_REV; if (k[SDL_SCANCODE_6]) v |= J_FWD;
        if (k[SDL_SCANCODE_BACKSPACE]) v |= J_PLAY;
    }
    return v;
}
static uint32_t pad_bits(SDL_GameController *c) {
    if (!c) return 0;
    uint32_t v = 0; const int dz = 12000;
    if (SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_DPAD_UP) || SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTY) < -dz) v |= J_UP;
    if (SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_DPAD_DOWN) || SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTY) > dz) v |= J_DOWN;
    if (SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_DPAD_LEFT) || SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTX) < -dz) v |= J_LEFT;
    if (SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_DPAD_RIGHT) || SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTX) > dz) v |= J_RIGHT;
    if (SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_A)) v |= J_RED;
    if (SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_B)) v |= J_BLUE;
    if (SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_X)) v |= J_YELLOW;
    if (SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_Y)) v |= J_GREEN;
    if ((!cfg.mv_lb && SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_LEFTSHOULDER)) || (!cfg.mv_lt && SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 16000)) v |= J_REV;
    if ((!cfg.mv_rb && SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER)) || (!cfg.mv_rt && SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 16000)) v |= J_FWD;
    if (SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_START)) v |= J_PLAY;
    return v;
}
static void open_pads(void) {
    for (int i = 0; i < 2; i++) if (pads[i] && !SDL_GameControllerGetAttached(pads[i])) { SDL_GameControllerClose(pads[i]); pads[i] = 0; }
    for (int j = 0; j < SDL_NumJoysticks(); j++) {
        if (!SDL_IsGameController(j)) continue;
        SDL_JoystickID id = SDL_JoystickGetDeviceInstanceID(j); int used = 0;
        for (int i = 0; i < 2; i++) if (pads[i] && SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pads[i])) == id) used = 1;
        if (used) continue;
        for (int i = 0; i < 2; i++) if (!pads[i]) { pads[i] = SDL_GameControllerOpen(j); break; }
    }
}
// il pad nel menu: croce/levetta = frecce, A = Invio, B = Esc, LB/RB = schede (con ripetizione)
static void pad_menu_nav(void) {
    static Uint32 next_rep[16]; static int held[16];
    static const int map[] = { SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_RETURN, SDL_SCANCODE_ESCAPE, SDL_SCANCODE_PAGEUP, SDL_SCANCODE_PAGEDOWN };
    int st[8] = {0};
    for (int i = 0; i < 2; i++) {
        SDL_GameController *c = pads[i]; if (!c) continue;
        uint32_t b = pad_bits(c);
        st[0] |= !!(b & J_UP); st[1] |= !!(b & J_DOWN); st[2] |= !!(b & J_LEFT); st[3] |= !!(b & J_RIGHT);
        st[4] |= SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_A); st[5] |= SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_B);
        st[6] |= SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_LEFTSHOULDER); st[7] |= SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);
    }
    Uint32 now = SDL_GetTicks();
    for (int k = 0; k < 8; k++) {
        if (st[k] && !held[k]) { held[k] = 1; next_rep[k] = now + 320; menu_key(map[k], 0); }
        else if (st[k] && k < 4 && now >= next_rep[k]) { next_rep[k] = now + 80; menu_key(map[k], 0); }
        else if (!st[k]) held[k] = 0;
        if (!menu_open) { memset(held, 1, sizeof held); break; }   // chiuso con B: non ripassare il tasto al gioco
    }
}
// Back + Start o click della levetta destra aprono/chiudono il menu
static int pad_menu_combo(void) {
    static int was;
    int now = 0;
    for (int i = 0; i < 2; i++) if (pads[i]) {
        if (SDL_GameControllerGetButton(pads[i], SDL_CONTROLLER_BUTTON_BACK) && SDL_GameControllerGetButton(pads[i], SDL_CONTROLLER_BUTTON_START)) now = 1;
        if (SDL_GameControllerGetButton(pads[i], SDL_CONTROLLER_BUTTON_RIGHTSTICK)) now = 1;
    }
    int edge = now && !was; was = now; return edge;
}

// ---------------------------------------------------------------- uscita video
static uint32_t *ovl; static int ovl_w, ovl_h;
static uint32_t gamepix[(640 + 4 * 64) * 288];
static void present(void) {
    int ow, oh;
    if (use_gl) SDL_GL_GetDrawableSize(win, &ow, &oh); else SDL_GetRendererOutputSize(fb_ren, &ow, &oh);
    /* widescreen sperimentale e ritaglio del bordo durante l'incontro */
    extern int ws_extra; extern uint32_t wsfb[288][320 + 2 * 64]; extern uint8_t ws_ok[288];
    int in_fight = !cdmain_resident_pub() && title_reached && chip[FS_ADDR_P1CHAR] < FS_NFIGHTERS && chip[FS_ADDR_P2CHAR] < FS_NFIGHTERS;
    ws_extra = cfg.widescreen && in_fight && use_gl ? 48 : 0;
    int W = 0, any = 0; for (int y = 0; y < 288; y++) any |= ws_ok[y];
    if (ws_extra && any) W = ws_extra;
    int y0 = 0, th = 288; if (cfg.crop && in_fight && use_gl) { y0 = 0x2a - 0x1a; th = 0x134 - 0x2a; }
    int tw = 640 + 4 * W;
    int trib = cfg.tribute && !W && y0 == 0 && title_visible();
    for (int y = 0; y < th; y++) {
        uint32_t *d = &gamepix[y * tw]; int r = y0 + y;
        if (W && ws_ok[r]) {
            for (int x = 0; x < 320 + 2 * W; x++) d[2 * x] = d[2 * x + 1] = wsfb[r][x];
            if (ws_ok[r] == 1) memcpy(d + 2 * W, &fb[r][82], 640 * 4);
        } else {
            for (int x = 0; x < 2 * W; x++) d[x] = d[tw - 1 - x] = 0;
            memcpy(d + 2 * W, &fb[r][82], 640 * 4);
        }
    }
    if (trib) tribute_apply(gamepix, tw);
    int ovl_dirty = 0, vx, vy, vw, vh; gl_layout(ow, oh, tw, th, &vx, &vy, &vw, &vh);
    int p1, p2; panels_chars(&p1, &p2);
    int show_panels = cfg.panels && !menu_open && vx >= ow / 12;
    static int was_menu;
    int banner = !menu_open && game_paused();
    static int was_banner;
    if (banner != was_banner) panels_invalidate();
    if (menu_open || show_panels || banner) {
        if (ow != ovl_w || oh != ovl_h) { free(ovl); ovl = calloc((size_t)ow * oh, 4); ovl_w = ow; ovl_h = oh; menu_invalidate(); panels_invalidate(); }
        if (menu_open) { if (!was_menu) menu_invalidate(); ovl_dirty = menu_render(ovl, ow, oh); }
        else {
            if (was_menu) panels_invalidate();
            if (show_panels) ovl_dirty = panels_render(ovl, ow, oh, vx, vx + vw, p1, p2);
            else if (banner != was_banner || was_menu) { memset(ovl, 0, (size_t)ow * oh * 4); ovl_dirty = 1; }
            if (banner && (ovl_dirty || banner != was_banner)) { pause_banner(ovl, ow, oh, vx, vx + vw, vy, vy + vh); ovl_dirty = 1; }
        }
    }
    was_menu = menu_open; was_banner = banner;
    int use_ovl = menu_open || show_panels || banner;
    if (use_gl) { gl_present(gamepix, tw, th, tw, th, use_ovl ? ovl : NULL, ovl_dirty, NULL, 0, 0, 0); return; }
    // riserva: SDL_Renderer, niente filtri
    SDL_UpdateTexture(fb_tex, NULL, gamepix, tw * 4);
    SDL_Rect dst = { vx, vy, vw, vh };
    SDL_SetRenderDrawColor(fb_ren, 0, 0, 0, 255); SDL_RenderClear(fb_ren);
    SDL_RenderCopy(fb_ren, fb_tex, NULL, &dst);
    if (use_ovl) {
        if (!fb_ovl || fb_ovl_w != ow || fb_ovl_h != oh) { if (fb_ovl) SDL_DestroyTexture(fb_ovl);
            fb_ovl = SDL_CreateTexture(fb_ren, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STREAMING, ow, oh); SDL_SetTextureBlendMode(fb_ovl, SDL_BLENDMODE_BLEND); fb_ovl_w = ow; fb_ovl_h = oh; ovl_dirty = 1; }
        if (ovl_dirty) SDL_UpdateTexture(fb_ovl, NULL, ovl, ow * 4);
        SDL_RenderCopy(fb_ren, fb_ovl, NULL, NULL);
    }
    SDL_RenderPresent(fb_ren);
}
static void screenshot(void) {
    char dir[1200]; snprintf(dir, sizeof dir, "%s/screenshot", datadir); MKDIR(dir);
    time_t t = time(NULL); char name[64]; strftime(name, sizeof name, "fs_%Y%m%d_%H%M%S.bmp", localtime(&t));
    char p[1400]; snprintf(p, sizeof p, "%s/%s", dir, name);
    extern const char *gl_shot_path; static char keep[1400]; snprintf(keep, sizeof keep, "%s", p);
    if (use_gl) { gl_shot_path = keep; present(); }
    char m[200]; snprintf(m, sizeof m, "Screenshot: screenshot/%s", name); menu_message(m);
    SDL_SetWindowTitle(win, m);
}

// ---------------------------------------------------------------- main
int main(int argc, char **argv) {
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER) < 0) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
    char *bp = SDL_GetBasePath();
    snprintf(datadir, sizeof datadir, "%sFightinSpirit_data", bp ? bp : "./");
    if (getenv("FS_DATA")) snprintf(datadir, sizeof datadir, "%s", getenv("FS_DATA"));
    MKDIR(datadir);
    char logp[1200]; snprintf(logp, sizeof logp, "%s/log.txt", datadir);
    if (!getenv("FS_STDERR")) freopen(logp, "w", stderr);
    settings_load(); ui_lang = cfg.ui_lang;
    verbose = getenv("VERBOSE") ? atoi(getenv("VERBOSE")) : 0;

    // installazione alla prima esecuzione (o con un .cue passato / trascinato)
    const char *cuearg = NULL;
    for (int i = 1; i < argc; i++) { const char *a = argv[i]; size_t l = strlen(a); if (l > 4 && !SDL_strcasecmp(a + l - 4, ".cue")) cuearg = a; }
    if ((!installed() || cuearg) && !run_install(cuearg)) return 1;

    // finestra di gioco: OpenGL 3.3 core, altrimenti SDL_Renderer
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3); SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    win = SDL_CreateWindow(tr("Fightin' Spirit CD32 [F1 impostazioni]"), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 1600, 900,
                           SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI | SDL_WINDOW_OPENGL);
    use_gl = win && !getenv("FS_NOGL") && gl_init(win);
    if (!use_gl) {
        if (win) SDL_DestroyWindow(win);
        win = SDL_CreateWindow(tr("Fightin' Spirit CD32 [F1 impostazioni]"), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 1600, 900, SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
        fb_ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED); if (!fb_ren) fb_ren = SDL_CreateRenderer(win, -1, 0);
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
        fb_tex = SDL_CreateTexture(fb_ren, SDL_PIXELFORMAT_RGB888, SDL_TEXTUREACCESS_STREAMING, 640, 288);
        fprintf(stderr, "[video] OpenGL 3.3 non disponibile: uso SDL_Renderer senza filtri\n");
    }

    char saves[1200]; snprintf(saves, sizeof saves, "%s/saves", datadir); MKDIR(saves);
    snprintf(hle_savedir, 1024, "%s", saves);
    hle_language = cfg.lang;
    use_recomp = getenv("FS_INTERP") ? 0 : 1;
    core_start(datadir);
    snprintf(boot_state, sizeof boot_state, "%s/avvio.fss", saves);
    machine_state_file(boot_state, 1);
    extra_scan(); logo_load(); ports_load(); super_load(); tribute_menu_logo();
    plat_settings_changed();

    SDL_AudioSpec want = {0}, have; want.freq = 44100; want.format = AUDIO_S16SYS; want.channels = 2; want.samples = 1024;
    SDL_AudioDeviceID adev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (adev) SDL_PauseAudioDevice(adev, 0);
    open_pads();

    int paused = 0;
    int maxf = getenv("FS_FRAMES") ? atoi(getenv("FS_FRAMES")) : 0, nf = 0;
    const char *autokeys = getenv("FS_KEYS");   // test: "frame:scancode,..."
    Uint64 freq = SDL_GetPerformanceFrequency(), next = SDL_GetPerformanceCounter();
    const double frame_t = 1.0 / 50.0;
    while (!want_quit) {
        if (maxf && ++nf > maxf) break;
        if (maxf && nf == maxf && getenv("FS_SHOT")) { extern const char *gl_shot_path; gl_shot_path = getenv("FS_SHOT"); }
        if (autokeys) { const char *s = autokeys; while (*s) { int f, sc; if (sscanf(s, "%d:%d", &f, &sc) == 2 && f == nf) { if (!menu_key(sc, 0) && sc == SDL_SCANCODE_F1) menu_toggle(); } s = strchr(s, ','); if (!s) break; s++; } }
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) want_quit = 1;
            else if (e.type == SDL_CONTROLLERDEVICEADDED || e.type == SDL_CONTROLLERDEVICEREMOVED) open_pads();
            else if (e.type == SDL_DROPFILE) { SDL_free(e.drop.file); }
            else if (e.type == SDL_KEYDOWN && !e.key.repeat) {
                SDL_Scancode sc = e.key.keysym.scancode;
                int alt = (e.key.keysym.mod & KMOD_ALT) != 0, shift = (e.key.keysym.mod & KMOD_SHIFT) != 0;
                if (sc == SDL_SCANCODE_RETURN && alt) { cfg.fullscreen = !cfg.fullscreen; plat_settings_changed(); continue; }
                if (menu_open) { menu_key(sc, shift); continue; }
                if (sc == SDL_SCANCODE_F1 || sc == SDL_SCANCODE_ESCAPE) menu_toggle();
                else if (sc == SDL_SCANCODE_F2) { cfg.classic = !cfg.classic; settings_save(); SDL_SetWindowTitle(win, tr(cfg.classic ? "Fightin' Spirit CD32 - immagine classica (F2)" : "Fightin' Spirit CD32 - immagine rimasterizzata (F2)")); }
                else if (sc == SDL_SCANCODE_F5) { fe_save_state(cfg.slot); char t[120]; snprintf(t, sizeof t, tr("Fightin' Spirit CD32 - stato salvato nello slot %d (F9 per ricaricarlo)"), cfg.slot); SDL_SetWindowTitle(win, t); }
                else if (sc == SDL_SCANCODE_F9) { fe_load_state(cfg.slot); char t[120]; snprintf(t, sizeof t, tr("Fightin' Spirit CD32 - slot %d caricato"), cfg.slot); SDL_SetWindowTitle(win, t); }
                else if (sc == SDL_SCANCODE_F11) { cfg.fullscreen = !cfg.fullscreen; plat_settings_changed(); settings_save(); }
                else if (sc == SDL_SCANCODE_F12) screenshot();
                else if (sc == SDL_SCANCODE_PAUSE || sc == SDL_SCANCODE_P) paused = !paused;
            }
        }
        if (pad_menu_combo()) menu_toggle();
        if (menu_open) pad_menu_nav();

        // input del gioco: tastiera + pad secondo l'impostazione (G1 = porta 1, G2 = porta 0)
        const Uint8 *ks = SDL_GetKeyboardState(NULL);
        uint32_t p1 = key_bits(ks, 1), p2 = key_bits(ks, 2);
        if (ks[SDL_SCANCODE_LALT] || ks[SDL_SCANCODE_RALT]) p1 &= ~J_PLAY;
        for (int i = 0; i < 2; i++) { int pl = i == 0 ? cfg.pad1 : cfg.pad2; uint32_t b = pad_bits(pads[i]);
            if (pads[i] && (SDL_GameControllerGetButton(pads[i], SDL_CONTROLLER_BUTTON_BACK))) b &= ~J_PLAY;
            if (pl == 1) p1 |= b; else if (pl == 2) p2 |= b; }
        if (menu_open) p1 = p2 = 0;
        /* mosse con un tasto: grilletti, dorsali e tastiera, sul fronte di pressione */
        if (!menu_open && !paused) {
            static uint8_t was[2][4], kw[2][4];
            for (int i = 0; i < 2; i++) { int pl = (i == 0 ? cfg.pad1 : cfg.pad2) - 1; if (!pads[i] || pl < 0 || pl > 1) continue;
                int now[4] = { SDL_GameControllerGetAxis(pads[i], SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 16000, SDL_GameControllerGetAxis(pads[i], SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 16000,
                               SDL_GameControllerGetButton(pads[i], SDL_CONTROLLER_BUTTON_LEFTSHOULDER), SDL_GameControllerGetButton(pads[i], SDL_CONTROLLER_BUTTON_RIGHTSHOULDER) };
                int mv[4] = { cfg.mv_lt, cfg.mv_rt, cfg.mv_lb, cfg.mv_rb };
                for (int k = 0; k < 4; k++) { if (now[k] && !was[i][k] && mv[k]) macro_start(pl, mv[k]); was[i][k] = now[k]; } }
            if (cfg.mv_keys) { static const int kk[2][4] = { { SDL_SCANCODE_Q, SDL_SCANCODE_W, SDL_SCANCODE_E, SDL_SCANCODE_R }, { SDL_SCANCODE_7, SDL_SCANCODE_8, SDL_SCANCODE_9, SDL_SCANCODE_0 } };
                for (int pl = 0; pl < 2; pl++) for (int k = 0; k < 4; k++) { if (ks[kk[pl][k]] && !kw[pl][k]) macro_start(pl, k + 1); kw[pl][k] = ks[kk[pl][k]]; } }
            p1 = macro_bits(0, p1); p2 = macro_bits(1, p2);
        }
        if (getenv("FS_PLAY_AT") && nf >= (uint64_t)atoi(getenv("FS_PLAY_AT")) && nf < (uint64_t)atoi(getenv("FS_PLAY_AT")) + 5) p1 |= J_PLAY;   /* test */
        live_joy[1] = p1; live_joy[0] = p2;
        { extern uint32_t hle_joy_bits(int); static uint32_t prev; uint32_t press = (hle_joy_bits(0) | hle_joy_bits(1)) & (J_RED | J_BLUE | J_PLAY); if (cfg.skip_waits && (press & ~prev)) hle_skip_cd_wait(); prev = press; }

        if (!menu_open && !paused) {
            // salto dell'introduzione: avanti veloce, fuoco automatico, finche' il menu del gioco non e' in memoria
            if (cfg.skip_intro && !title_reached) {
                for (int k = 0; k < 30 && !(cdmain_resident_pub() && chipset_cop1_bpl1pt() == 0x782d8); k++) {
                    uint64_t f = nf * 30 + k;
                    live_joy[1] = p1 | ((!cdmain_resident_pub() && f % 40 < 3) ? J_RED : 0);
                    run_frames(1); abuf_n = 0;
                }
                live_joy[1] = p1;
            }
            // caricamenti veloci: il gioco scompatta i dati a schermo fermo, si va avanti veloce fino alla musica dell'incontro
            { extern int hle_is_loading(void);
              if (cfg.fast_load && title_reached) for (int k = 0; k < 24 && hle_is_loading(); k++) { run_frames(1); abuf_n = 0; } }
            if (cdmain_resident_pub() && chipset_cop1_bpl1pt() == 0x782d8) title_reached = 1;
            run_frames(1);
            ports_capture(); super_capture();
            if (adev && SDL_GetQueuedAudioSize(adev) < 44100 * 4 * 4 / 5) SDL_QueueAudio(adev, abuf, abuf_n * 4);
        } else if (adev) SDL_ClearQueuedAudio(adev);
        abuf_n = 0;
        present();

        // ritmo a 50 Hz (con vsync attivo, il ritmo resta comunque a 50 fotogrammi del gioco al secondo)
        next += (Uint64)(frame_t * freq);
        Uint64 now = SDL_GetPerformanceCounter();
        if (adev && !menu_open && SDL_GetQueuedAudioSize(adev) < 882 * 4 * 2) next = now;
        if (getenv("FS_FAST")) next = now;
        if (now < next) { Uint32 ms = (Uint32)((next - now) * 1000 / freq); if (ms > 1) SDL_Delay(ms - 1); while (SDL_GetPerformanceCounter() < next) {} }
        else if (now - next > freq / 5) next = now;
    }
    fprintf(stderr, "[fine] frame del gioco %llu, menu del gioco in memoria: %d\n", (unsigned long long)frame_no, cdmain_resident_pub());
    settings_save();
    { extern void wav_close(void); wav_close(); }
    SDL_Quit();
    return 0;
}
