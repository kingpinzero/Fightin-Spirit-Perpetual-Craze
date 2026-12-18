/* setup.c - FightinSpirit-Setup: scegli l'immagine del CD (BIN/CUE), dove installare, la lingua del gioco
 * e il collegamento sul desktop; copia il programma e prende i dati dal tuo CD (install.c).
 * Schema dal setup di Pray for Death: Dead Again, con il tema del menu F1 di Fightin' Spirit. */
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#define STB_TRUETYPE_IMPLEMENTATION
#include "../third/stb_truetype.h"
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include "../third/stb_image.h"
extern const unsigned char art_logo[], art_icon[]; extern const unsigned int art_logo_size, art_icon_size;
static SDL_Texture *logo_tex; static int logo_w, logo_h;
#ifdef _WIN32
#include <windows.h>
#include <commdlg.h>
#include <shlobj.h>
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#define SEP "\\"
#else
#include <unistd.h>
#define MKDIR(p) mkdir(p, 0755)
#define SEP "/"
#endif

extern const unsigned char font_title[], font_body[];
int pdf_extract_jpegs(const char *pdf, const char *outdir, const char *base);
const char *install_from_cue(const char *cue, const char *outdir, void (*progress)(const char *, double));
const char *amiga_import(const char *src, const char *datadir, void (*progress)(const char *, double));
int amiga_probe(const char *src, char *msg, size_t n);

static SDL_Window *win; static SDL_Renderer *ren;
static const int W = 960, H = 880;

/* ---------------------------------------------------------------- font (stb_truetype cotto in una texture) */
typedef struct { SDL_Texture *tex; stbtt_bakedchar ch[224]; float size; int ascent; const unsigned char *ttf; } font_t;
static font_t fonts[8]; static int nfonts;
static font_t *font(const unsigned char *ttf, float size)
{
    for (int i = 0; i < nfonts; i++) if (fonts[i].size == size && fonts[i].ttf == ttf) return &fonts[i];
    if (nfonts == 8) return &fonts[0];
    font_t *f = &fonts[nfonts++];
    unsigned char *bmp = calloc(1, 1024 * 1024);
    stbtt_BakeFontBitmap(ttf, 0, size, bmp, 1024, 1024, 32, 224, f->ch);
    stbtt_fontinfo fi; stbtt_InitFont(&fi, ttf, 0);
    int a, d, g; stbtt_GetFontVMetrics(&fi, &a, &d, &g);
    f->ascent = (int)(a * stbtt_ScaleForPixelHeight(&fi, size));
    uint32_t *rgba = malloc(1024 * 1024 * 4);
    for (int i = 0; i < 1024 * 1024; i++) rgba[i] = 0x00ffffffu | (uint32_t)bmp[i] << 24;
    f->tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, 1024, 1024);
    SDL_UpdateTexture(f->tex, NULL, rgba, 1024 * 4); SDL_SetTextureBlendMode(f->tex, SDL_BLENDMODE_BLEND);
    f->size = size; f->ttf = ttf;
    free(bmp); free(rgba);
    return f;
}
static int next_cp(const char **s)
{
    const unsigned char *p = (const unsigned char *)*s; int c = *p++;
    if (c >= 0xc0 && c < 0xe0 && (*p & 0xc0) == 0x80) c = (c & 0x1f) << 6 | (*p++ & 0x3f);
    else if (c >= 0xe0) { c = '?'; while ((*p & 0xc0) == 0x80) p++; }
    *s = (const char *)p; return c;
}
const char *tr(const char *s); int lang_default(void); extern int ui_lang;
static float text_w(font_t *f, const char *s)
{
    s = tr(s);
    float x = 0, y = 0; stbtt_aligned_quad q;
    while (*s) { int c = next_cp(&s); if (c < 32 || c > 255) c = '?'; stbtt_GetBakedQuad(f->ch, 1024, 1024, c - 32, &x, &y, &q, 1); }
    return x;
}
static void text(font_t *f, float x, float y, const char *s, SDL_Color col)
{
    s = tr(s);
    SDL_SetTextureColorMod(f->tex, col.r, col.g, col.b); SDL_SetTextureAlphaMod(f->tex, col.a);
    float cx = x, cy = y + f->ascent;
    while (*s) {
        int c = next_cp(&s); if (c < 32 || c > 255) c = '?';
        stbtt_aligned_quad q; stbtt_GetBakedQuad(f->ch, 1024, 1024, c - 32, &cx, &cy, &q, 1);
        SDL_Rect src = { (int)(q.s0 * 1024), (int)(q.t0 * 1024), (int)((q.s1 - q.s0) * 1024 + 0.5f), (int)((q.t1 - q.t0) * 1024 + 0.5f) };
        SDL_Rect dst = { (int)q.x0, (int)q.y0, (int)(q.x1 - q.x0 + 0.5f), (int)(q.y1 - q.y0 + 0.5f) };
        SDL_RenderCopy(ren, f->tex, &src, &dst);
    }
}
static void text_fit(font_t *f, float x, float y, float w, const char *s, SDL_Color col)
{
    s = tr(s);
    if (text_w(f, s) <= w) { text(f, x, y, s, col); return; }
    char b[1200]; size_t n = strlen(s), keep = n;
    while (keep > 8) { keep -= 2; size_t h = keep / 3; snprintf(b, sizeof b, "%.*s...%s", (int)h, s, s + n - (keep - h)); if (text_w(f, b) <= w) break; }
    text(f, x, y, b, col);
}
static void text_wrap(font_t *f, float x, float y, float w, const char *s, SDL_Color col, float lh)
{
    s = tr(s);
    char line[600] = ""; const char *p = s;
    while (*p) {
        const char *e = p; while (*e && *e != ' ') e++;
        char trial[700]; snprintf(trial, sizeof trial, "%s%s%.*s", line, line[0] ? " " : "", (int)(e - p), p);
        if (line[0] && text_w(f, trial) > w) { text(f, x, y, line, col); y += lh; snprintf(line, sizeof line, "%.*s", (int)(e - p), p); }
        else snprintf(line, sizeof line, "%s", trial);
        p = *e ? e + 1 : e;
    }
    if (line[0]) text(f, x, y, line, col);
}

/* ---------------------------------------------------------------- colori del menu F1 */
static const SDL_Color BRONZE = { 214, 158, 82, 255 }, BRONZE_D = { 140, 104, 60, 255 }, BLUE = { 70, 140, 255, 255 },
    WHITE = { 232, 234, 245, 255 }, GREY = { 140, 150, 175, 255 }, GOLD = { 255, 206, 110, 255 }, FIRE = { 240, 96, 30, 255 },
    OKC = { 150, 220, 150, 255 }, ERRC = { 255, 120, 100, 255 };
static void fill(int x, int y, int w, int h, SDL_Color c) { SDL_SetRenderDrawColor(ren, c.r, c.g, c.b, c.a); SDL_Rect r = { x, y, w, h }; SDL_RenderFillRect(ren, &r); }
static void frame(int x, int y, int w, int h, SDL_Color c, int t) { fill(x, y, w, t, c); fill(x, y + h - t, w, t, c); fill(x, y, t, h, c); fill(x + w - t, y, t, h, c); }

/* sfondo: notte di temporale, bagliore azzurro in alto, un fulmine; procedurale */
static SDL_Texture *bg;
static void make_background(void)
{
    uint32_t *px = malloc((size_t)W * H * 4); unsigned seed = 77;
    int bolt[64]; int bx = W * 7 / 8; for (int i = 0; i < 64; i++) { seed = seed * 1103515245u + 12345u; bx += (int)((seed >> 16) % 31) - 15; bolt[i] = bx; }
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        seed = seed * 1103515245u + 12345u; float n = (float)((seed >> 16) & 255) / 255.0f;
        float fy = (float)y / H, fx = (float)x / W, glow = fy < 0.3f ? (0.3f - fy) / 0.3f : 0;
        float v = 1.0f - 0.7f * ((fx - 0.5f) * (fx - 0.5f) * 1.4f + (fy - 0.4f) * (fy - 0.4f));
        float r = (8 + 18 * glow * glow) * v + n * 3, g = (12 + 30 * glow * glow) * v + n * 3, b = (30 + 60 * glow * glow) * v + n * 5;
        int seg = y * 64 / H, lx = bolt[seg] + (bolt[seg < 63 ? seg + 1 : seg] - bolt[seg]) * ((y * 64) % H) / H;
        if (fy < 0.55f) { float d = (float)abs(x - lx); float k = (d < 1.5f ? 1.0f : 3.0f / (d * d)) * (1 - fy / 0.55f); r += 140 * k; g += 170 * k; b += 255 * k; }
        px[y * W + x] = 0xff000000u | (uint32_t)(r > 255 ? 255 : r) << 16 | (uint32_t)(g > 255 ? 255 : g) << 8 | (uint32_t)(b > 255 ? 255 : b);
    }
    bg = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, W, H);
    SDL_UpdateTexture(bg, NULL, px, W * 4); free(px);
}

/* ---------------------------------------------------------------- controlli */
static int mx, my, clicked;
static int hit(int x, int y, int w, int h) { return mx >= x && mx < x + w && my >= y && my < y + h; }
static int button(int x, int y, int w, int h, const char *label, int enabled, int big)
{
    int over = enabled && hit(x, y, w, h);
    fill(x, y, w, h, over ? (SDL_Color){ 22, 40, 112, 255 } : enabled ? (SDL_Color){ 14, 22, 58, 255 } : (SDL_Color){ 18, 20, 30, 255 });
    frame(x, y, w, h, enabled ? BRONZE : BRONZE_D, big ? 2 : 1);
    if (big) frame(x + 4, y + 4, w - 8, h - 8, enabled ? BLUE : GREY, 1);
    font_t *f = big ? font(font_title, 32) : font(font_body, 19);
    text(f, x + (w - text_w(f, label)) / 2, y + (h - f->size) / 2 - 1, label, enabled ? (big ? GOLD : WHITE) : GREY);
    return over && clicked;
}
static void field(int x, int y, int w, int h, const char *value, const char *placeholder)
{
    fill(x, y, w, h, (SDL_Color){ 6, 8, 20, 225 }); frame(x, y, w, h, BRONZE_D, 1);
    font_t *f = font(font_body, 18);
    text_fit(f, x + 10, y + (h - 18) / 2 - 1, w - 20, value && value[0] ? value : placeholder, value && value[0] ? WHITE : GREY);
}
static int checkbox(int x, int y, const char *label, int *v, int enabled)
{
    font_t *f = font(font_body, 18);
    int w = 32 + (int)text_w(f, label), over = enabled && hit(x, y, w, 22);
    fill(x, y, 22, 22, (SDL_Color){ 6, 8, 20, 255 }); frame(x, y, 22, 22, enabled ? BRONZE : BRONZE_D, 1);
    if (*v) fill(x + 5, y + 5, 12, 12, enabled ? FIRE : GREY);
    text(f, x + 32, y + 1, label, enabled ? (over ? GOLD : WHITE) : GREY);
    if (over && clicked) { *v = !*v; return 1; }
    return 0;
}
static void header(int x, int y, const char *num, const char *label)
{
    font_t *g = font(font_title, 26);
    text(g, x, y, num, FIRE); text(g, x + 26, y, label, BLUE);
}

/* ---------------------------------------------------------------- finestre di dialogo */
static int pickf(char *out, size_t n, int folder, const char *title, int kind)
{
    title = tr(title);
#ifdef _WIN32
    wchar_t buf[1200] = L"", wt[200]; MultiByteToWideChar(CP_UTF8, 0, title, -1, wt, 200);
    if (folder) {
        CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
        BROWSEINFOW bi = { 0 }; bi.lpszTitle = wt; bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
        PIDLIST_ABSOLUTE id = SHBrowseForFolderW(&bi); int ok = id && SHGetPathFromIDListW(id, buf);
        if (id) CoTaskMemFree(id); CoUninitialize(); if (!ok) return 0;
    } else {
        OPENFILENAMEW o = { 0 }; o.lStructSize = sizeof o; o.lpstrFile = buf; o.nMaxFile = 1200; o.lpstrTitle = wt;
        o.lpstrFilter = kind == 3 ? L"Dischi Amiga (adf)\0*.adf\0Tutti i file\0*.*\0\0" : kind == 1 ? L"Immagini (png, jpg)\0*.png;*.jpg;*.jpeg\0Tutti i file\0*.*\0\0" : kind == 2 ? L"Manuale (pdf, png, jpg)\0*.pdf;*.png;*.jpg;*.jpeg\0Tutti i file\0*.*\0\0" : L"Immagine CD (cue)\0*.cue\0Tutti i file\0*.*\0\0"; o.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
        if (!GetOpenFileNameW(&o)) return 0;
    }
    WideCharToMultiByte(CP_ACP, 0, buf, -1, out, (int)n, NULL, NULL);
    return 1;
#else
    char cmd[600]; snprintf(cmd, sizeof cmd, "zenity --file-selection %s --title=\"%s\" %s 2>/dev/null", folder ? "--directory" : "", title, folder ? "" : kind == 3 ? "--file-filter=\"*.adf *.ADF\"" : kind == 1 ? "--file-filter=\"*.png *.jpg *.jpeg\"" : kind == 2 ? "--file-filter=\"*.pdf *.png *.jpg\"" : "--file-filter=\"*.cue *.CUE\"");
    FILE *p = popen(cmd, "r"); if (!p) return 0;
    char line[1200] = ""; if (!fgets(line, sizeof line, p)) line[0] = 0; pclose(p);
    line[strcspn(line, "\r\n")] = 0; if (!line[0]) return 0;
    snprintf(out, n, "%s", line); return 1;
#endif
}

static int pick(char *out, size_t n, int folder, const char *title) { return pickf(out, n, folder, title, 0); }
/* ---------------------------------------------------------------- stato */
static char exf[4][1200], src[1200], dest[1200], src_info[600], src_err[600], here[1200];
static int src_ok, shortcut = 1, lang = 1, lang_touched;
static char amsrc[1200], am_info[300], am_err[300]; static int am_ok;
static void set_amiga(const char *p)
{
    snprintf(amsrc, sizeof amsrc, "%s", p); am_ok = 0; am_info[0] = am_err[0] = 0;
    char m[300]; int n = amiga_probe(p, m, sizeof m);
    if (n <= 0) { snprintf(am_err, sizeof am_err, "%s", tr(m)); return; }
    int disks = 0; sscanf(m, "%*d|%d", &disks);
    snprintf(am_info, sizeof am_info, tr("Trovate %d musiche degli stage e la loro replay."), n); am_ok = 1;
}
static int existing_install(void)
{
    char p[1400]; snprintf(p, sizeof p, "%s" SEP "FightinSpirit_data" SEP "installed.ok", dest);
    FILE *f = fopen(p, "rb"); if (f) fclose(f); return f != NULL;
}
enum { ST_EDIT, ST_RUN, ST_DONE, ST_FAIL };
static int state = ST_EDIT;
static SDL_mutex *mtx; static float progress; static char lastline[600], fail_msg[700];
static const char *lang_names[] = { "English", "Italiano", "Deutsch" };

static int ends_with(const char *s, const char *e) { size_t a = strlen(s), b = strlen(e); return a >= b && !SDL_strcasecmp(s + a - b, e); }
static void set_source(const char *p)
{
    snprintf(src, sizeof src, "%s", p); src_ok = 0; src_err[0] = src_info[0] = 0;
    if (!ends_with(p, ".cue")) { snprintf(src_err, sizeof src_err, tr("Serve il file .cue dell'immagine del CD (BIN/CUE).")); return; }
    FILE *f = fopen(p, "r"); if (!f) { snprintf(src_err, sizeof src_err, tr("Non riesco ad aprire il file .cue.")); return; }
    char l[1200]; int tracks = 0, files = 0, data = 0;
    while (fgets(l, sizeof l, f)) { if (strstr(l, "TRACK")) { tracks++; if (strstr(l, "MODE1")) data++; } if (strstr(l, "FILE")) files++; }
    fclose(f);
    if (tracks < 2 || !data) { snprintf(src_err, sizeof src_err, tr("Questo .cue non sembra quello di Fightin' Spirit CD32 (%d tracce)."), tracks); return; }
    snprintf(src_info, sizeof src_info, tr("Trovato: immagine del CD con %d tracce (1 dati, %d audio) in %d file."), tracks, tracks - data, files);
    src_ok = 1;
}
static void on_progress(const char *line, double f)
{
    SDL_LockMutex(mtx); progress = (float)(0.05 + 0.9 * f); if (line) snprintf(lastline, sizeof lastline, "%s", line); SDL_UnlockMutex(mtx);
}
static int copy_file(const char *a, const char *b)
{
    FILE *i = fopen(a, "rb"); if (!i) return 0;
    FILE *o = fopen(b, "wb"); if (!o) { fclose(i); return 0; }
    char buf[65536]; size_t n; int ok = 1;
    while ((n = fread(buf, 1, sizeof buf, i)) > 0) if (fwrite(buf, 1, n, o) != n) { ok = 0; break; }
    fclose(i); if (fclose(o)) ok = 0; return ok;
}
static void make_dirs(const char *p)
{
    char t[1200]; snprintf(t, sizeof t, "%s", p);
    for (char *c = t + 1; *c; c++) if (*c == '\\' || *c == '/') { char k = *c; *c = 0; if (!(c[-1] == ':')) MKDIR(t); *c = k; }
    MKDIR(t);
}
static void make_shortcut(const char *exe, const char *dir)
{
#ifdef _WIN32
    char qexe[2400], qdir[2400]; int j = 0;
    for (int i = 0; exe[i] && j < 2390; i++) { if (exe[i] == '\'') qexe[j++] = '\''; qexe[j++] = exe[i]; } qexe[j] = 0; j = 0;
    for (int i = 0; dir[i] && j < 2390; i++) { if (dir[i] == '\'') qdir[j++] = '\''; qdir[j++] = dir[i]; } qdir[j] = 0;
    char cmd[6000];
    snprintf(cmd, sizeof cmd, "powershell -NoProfile -ExecutionPolicy Bypass -Command \"$s=(New-Object -ComObject WScript.Shell).CreateShortcut([Environment]::GetFolderPath('Desktop')+'\\Fightin Spirit CD32.lnk');"
             "$s.TargetPath='%s';$s.WorkingDirectory='%s';$s.IconLocation='%s,0';$s.Save()\"", qexe, qdir, qexe);
    STARTUPINFOA si; PROCESS_INFORMATION pi; memset(&si, 0, sizeof si); si.cb = sizeof si;
    if (CreateProcessA(NULL, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) { WaitForSingleObject(pi.hProcess, 20000); CloseHandle(pi.hProcess); CloseHandle(pi.hThread); }
#else
    /* collegamento nel menu delle applicazioni e sul desktop (.desktop) */
    chmod(exe, 0755);
    const char *home = getenv("HOME"); if (!home) return;
    char d[1600], icon[1400], body[4200];
    snprintf(icon, sizeof icon, "%s/fightin-spirit.png", dir);
    snprintf(body, sizeof body, "[Desktop Entry]\nType=Application\nName=Fightin' Spirit CD32\nComment=Remaster nativo\nExec=\"%s\"\nPath=%s\nIcon=%s\nTerminal=false\nCategories=Game;\n", exe, dir, icon);
    const char *where[2] = { "/.local/share/applications/fightin-spirit.desktop", "/Desktop/fightin-spirit.desktop" };
    for (int i = 0; i < 2; i++) { snprintf(d, sizeof d, "%s%s", home, where[i]); { char dd[1600]; snprintf(dd, sizeof dd, "%s", d); *strrchr(dd, '/') = 0; make_dirs(dd); } FILE *f = fopen(d, "w"); if (f) { fputs(body, f); fclose(f); chmod(d, 0755); } }
#endif
}
static int install_thread(void *u)
{
    (void)u; char a[1400], b[1400]; const char *err = NULL;
#ifdef _WIN32
    static const char *files[] = { "FightinSpirit.exe", "SDL2.dll", "LEGGIMI.txt", "README.txt", "OFL-Anton.txt", "OFL-Barlow.txt" };
#else
    static const char *files[] = { "FightinSpirit", "fightin-spirit.png", "LEGGIMI.txt", "README.txt", "OFL-Anton.txt", "OFL-Barlow.txt" };
#endif
    make_dirs(dest);
    on_progress("Copio il programma...", 0);
    for (int i = 0; i < (int)(sizeof files / sizeof *files) && !err; i++) {
        snprintf(a, sizeof a, "%s%s", here, files[i]); snprintf(b, sizeof b, "%s" SEP "%s", dest, files[i]);
        if (!copy_file(a, b) && i < 2) err = i == 0 ? "Non trovo il programma del gioco accanto al setup, oppure non posso scrivere nella cartella scelta." : "Manca un file accanto al setup (SDL2.dll o l'icona).";
    }
#ifndef _WIN32
    if (!err) { snprintf(b, sizeof b, "%s" SEP "FightinSpirit", dest); chmod(b, 0755); }
#endif
    if (!err && src_ok) {
        snprintf(b, sizeof b, "%s" SEP "FightinSpirit_data", dest); make_dirs(b);
        err = install_from_cue(src, b, on_progress);
    }
    const char *amerr = NULL;
    if (!err && am_ok) {
        snprintf(b, sizeof b, "%s" SEP "FightinSpirit_data", dest);
        amerr = amiga_import(amsrc, b, on_progress);
    }
    if (!err) {
        snprintf(b, sizeof b, "%s" SEP "fs.ini", dest);
        FILE *f = fopen(b, "r");
        if (!f) { f = fopen(b, "w"); if (f) { fprintf(f, "[audio]\nmusic_source=%d\n[sistema]\nlanguage=%d\nui_language=%d\n", am_ok, lang, ui_lang); fclose(f); } }
        else fclose(f);
        { static const char *nm[4] = { "01_Copertina_fronte", "02_Copertina_retro", "03_Disco", "10_Manuale" };
          snprintf(a, sizeof a, "%s" SEP "FightinSpirit_data" SEP "extra", dest);
          for (int k = 0; k < 4; k++) if (exf[k][0]) {
              on_progress("Copio copertina, disco e manuale...", 1); MKDIR(a);
              const char *e = strrchr(exf[k], '.'); if (!e) e = ".jpg";
              if (!SDL_strcasecmp(e, ".pdf")) pdf_extract_jpegs(exf[k], a, nm[k]);
              else { snprintf(b, sizeof b, "%s" SEP "%s%s", a, nm[k], e); copy_file(exf[k], b); }
          } }
#ifdef _WIN32
        if (shortcut) { on_progress("Creo il collegamento sul desktop...", 1); snprintf(a, sizeof a, "%s" SEP "FightinSpirit.exe", dest); make_shortcut(a, dest); }
#else
        if (shortcut) { on_progress("Creo il collegamento...", 1); snprintf(a, sizeof a, "%s" SEP "FightinSpirit", dest); make_shortcut(a, dest); }
#endif
    }
    SDL_LockMutex(mtx);
    if (err) { state = ST_FAIL; snprintf(fail_msg, sizeof fail_msg, "%s", err); }
    else if (amerr) { state = ST_DONE; progress = 1; snprintf(lastline, sizeof lastline, "%s %s", tr("Installato, ma senza musiche Amiga:"), tr(amerr)); }
    else { state = ST_DONE; progress = 1; snprintf(lastline, sizeof lastline, "%s", tr(src_ok ? (am_ok ? "Installato, con le musiche Amiga. I dati vengono dai tuoi dischi: il programma non ne contiene." : "Installato. I dati vengono dal tuo CD: il programma non ne contiene.") : "Aggiornato. Le musiche Amiga si scelgono nel menu F1, scheda AUDIO.")); }
    SDL_UnlockMutex(mtx);
    return 0;
}
static void play(void)
{
#ifdef _WIN32
    char exe[1400]; snprintf(exe, sizeof exe, "%s" SEP "FightinSpirit.exe", dest);
#else
    char exe[1400]; snprintf(exe, sizeof exe, "%s" SEP "FightinSpirit", dest);
#endif
#ifdef _WIN32
    ShellExecuteA(NULL, "open", exe, NULL, dest, SW_SHOWNORMAL);
#else
    char cmd[3000]; snprintf(cmd, sizeof cmd, "cd \"%s\" && \"%s\" >/dev/null 2>&1 &", dest, exe); if (system(cmd)) {}
#endif
}

/* ---------------------------------------------------------------- disegno */
static int draw(void)
{
    int quit = 0;
    SDL_RenderCopy(ren, bg, NULL, NULL);
    frame(14, 14, W - 28, H - 28, BRONZE, 3); frame(21, 21, W - 42, H - 42, BLUE, 1);
    font_t *title = font(font_title, 58), *body = font(font_body, 18), *small = font(font_body, 16);
    if (logo_tex) { int lh = 136, lw = logo_w * lh / logo_h; SDL_Rect r = { (W - lw) / 2, 18, lw, lh }; SDL_RenderCopy(ren, logo_tex, NULL, &r); }
    (void)title;
    const char *sub = "installazione";
    (void)sub;

    /* lingua del setup (e del menu del gioco): IT / EN */
    if (button(W - 54 - 120, 34, 120, 32, ui_lang ? "Italiano" : "English", state == ST_EDIT, 0)) {
        ui_lang = !ui_lang; if (!lang_touched) lang = ui_lang ? 0 : 1;
        if (src[0]) { char t[1200]; snprintf(t, sizeof t, "%s", src); set_source(t); }
    }
    int edit = state == ST_EDIT, x0 = 54, fw = W - 108; char p[1200];
    header(x0, 156, "1", "La tua immagine del CD");
    field(x0, 194, fw - 170, 36, src, "trascina qui il file .cue dell'immagine BIN/CUE del CD32");
    if (button(x0 + fw - 155, 194, 155, 36, "Scegli...", edit, 0) && pick(p, sizeof p, 0, "Immagine del CD di Fightin' Spirit CD32")) set_source(p);
    if (src_err[0]) text_fit(body, x0 + 2, 237, fw, src_err, ERRC); else if (src_info[0]) text_fit(body, x0 + 2, 237, fw, src_info, OKC);

    header(x0, 272, "2", "Dove installarlo");
    field(x0, 310, fw - 170, 36, dest, "");
    if (button(x0 + fw - 155, 310, 155, 36, "Cambia...", edit, 0) && pick(p, sizeof p, 1, "Installa in")) {
        if (ends_with(p, "FightinSpirit")) snprintf(dest, sizeof dest, "%s", p); else snprintf(dest, sizeof dest, "%s" SEP "FightinSpirit", p);
    }

    header(x0, 362, "3", "Opzioni");
    text(body, x0, 404, "Lingua del gioco", WHITE);
    { int lx = x0 + 240, lw = 260;
      fill(lx, 398, lw, 32, (SDL_Color){ 6, 8, 20, 225 }); frame(lx, 398, lw, 32, BRONZE_D, 1);
      text(body, lx + (lw - text_w(body, lang_names[lang])) / 2, 403, lang_names[lang], GOLD);
      if (button(lx - 40, 398, 32, 32, "<", edit, 0)) { lang = (lang + 2) % 3; lang_touched = 1; }
      if (button(lx + lw + 8, 398, 32, 32, ">", edit, 0)) { lang = (lang + 1) % 3; lang_touched = 1; } }
    checkbox(x0, 448, "Collegamento sul desktop", &shortcut, edit);

    header(x0, 492, "4", "Copertina, disco e manuale (facoltativo)");
    { static const char *lab[4] = { "Copertina fronte", "Copertina retro", "Disco", "Manuale (PDF)" };
      int bw = (fw - 160 - 40) / 4;
      for (int k = 0; k < 4; k++) {
          int bx = x0 + k * (bw + 10);
          if (button(bx, 530, bw, 36, lab[k], edit, 0)) { if (exf[k][0]) exf[k][0] = 0; else pickf(exf[k], sizeof exf[k], 0, lab[k], k == 3 ? 2 : 1); }
          if (exf[k][0]) fill(bx + 8, 530 + 14, 8, 8, OKC);
      }
      if (button(x0 + fw - 150, 530, 150, 36, "Hall of Light", 1, 0)) SDL_OpenURL("https://amiga.abime.net/games/view/fightin-spirit#scans");
      char st[1300] = ""; for (int k = 0; k < 4; k++) if (exf[k][0]) { const char *b2 = exf[k] + strlen(exf[k]); while (b2 > exf[k] && b2[-1] != '/' && b2[-1] != '\\') b2--; snprintf(st + strlen(st), sizeof st - strlen(st), "%s%s: %s", st[0] ? "    " : "", tr(lab[k]), b2); }
      if (st[0]) text_fit(small, x0 + 2, 574, fw, st, OKC); }
    header(x0, 668, "5", "Musiche Amiga dei floppy (facoltativo)");
    field(x0, 706, fw - 340, 36, amsrc, "un ADF dei dischi (cerco gli altri accanto) o la cartella WHDLoad");
    if (button(x0 + fw - 325, 706, 155, 36, "ADF...", edit, 0)) { if (amsrc[0]) { amsrc[0] = 0; am_ok = 0; am_info[0] = am_err[0] = 0; } else if (pickf(p, sizeof p, 0, "Un disco di Fightin' Spirit (ADF)", 3)) set_amiga(p); }
    if (button(x0 + fw - 155, 706, 155, 36, "WHDLoad...", edit, 0) && pick(p, sizeof p, 1, "Cartella dell'installazione WHDLoad")) set_amiga(p);
    if (am_err[0]) text_fit(body, x0 + 2, 749, fw, am_err, ERRC); else if (am_info[0]) text_fit(body, x0 + 2, 749, fw, am_info, OKC);
    else if (state == ST_EDIT) text_fit(small, x0 + 2, 750, fw, "Per avere anche le musiche della versione floppy (ECS). Su un gioco gia' installato basta questo: il pulsante diventa AGGIORNA.", GREY);
    int by = H - 98;
    if (state == ST_EDIT) {
        text_wrap(small, x0, 598, fw, "Su Hall of Light (versione CD32): clic destro sull'immagine, \"Salva immagine con nome\". Il manuale e' il PDF multilingua della sezione Manuals (versione AGA, uguale per il CD32). Un clic su un pulsante gia' scelto lo toglie. Si vedono nella scheda EXTRA del menu F1.", GREY, 19);
        int upd = !src_ok && am_ok && existing_install();
        if (button(W / 2 - 150, by, 300, 58, upd ? "AGGIORNA" : "INSTALLA", (src_ok || upd) && dest[0], 1)) {
            state = ST_RUN; progress = 0; lastline[0] = 0; SDL_DetachThread(SDL_CreateThread(install_thread, "install", NULL));
        }
    } else {
        SDL_LockMutex(mtx); float pr = progress; char line[700]; snprintf(line, sizeof line, "%s", state == ST_FAIL ? fail_msg : lastline); int st = state; SDL_UnlockMutex(mtx);
        fill(x0, by, fw, 16, (SDL_Color){ 6, 8, 20, 255 });
        fill(x0, by, (int)(fw * pr), 16, st == ST_FAIL ? (SDL_Color){ 140, 40, 30, 255 } : (SDL_Color){ 230, 120, 30, 255 });
        frame(x0, by, fw, 16, BRONZE_D, 1);
        text_wrap(body, x0, by + 26, fw - 330, line, st == ST_FAIL ? ERRC : st == ST_DONE ? OKC : WHITE, 22);
        if (st == ST_DONE) {
            if (button(W - 54 - 310, by + 28, 150, 46, "Gioca", 1, 0)) { play(); quit = 1; }
            if (button(W - 54 - 150, by + 28, 150, 46, "Chiudi", 1, 0)) quit = 1;
        } else if (st == ST_FAIL) { if (button(W - 54 - 150, by + 28, 150, 46, "Indietro", 1, 0)) state = ST_EDIT; }
    }
    return quit;
}

int main(int argc, char **argv)
{
    (void)argc; (void)argv;
    if (SDL_Init(SDL_INIT_VIDEO) < 0) return 1;
    { char *bp = SDL_GetBasePath(); snprintf(here, sizeof here, "%s", bp ? bp : "./"); if (bp) SDL_free(bp); }
#ifdef _WIN32
    { char pf[MAX_PATH]; if (SHGetFolderPathA(NULL, CSIDL_PROFILE, NULL, 0, pf) == S_OK) snprintf(dest, sizeof dest, "%s\\Games\\FightinSpirit", pf); }
#else
    snprintf(dest, sizeof dest, "%s/Giochi/FightinSpirit", getenv("HOME") ? getenv("HOME") : ".");
#endif
    win = SDL_CreateWindow("Fightin' Spirit CD32 - Setup", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, W, H, 0);
    ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    SDL_EventState(SDL_DROPFILE, SDL_ENABLE);
    mtx = SDL_CreateMutex();
    make_background();
    { int w, h, n; unsigned char *px = stbi_load_from_memory(art_logo, (int)art_logo_size, &w, &h, &n, 4);
      if (px) { logo_tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, w, h); SDL_UpdateTexture(logo_tex, NULL, px, w * 4);
                SDL_SetTextureBlendMode(logo_tex, SDL_BLENDMODE_BLEND); SDL_SetTextureScaleMode(logo_tex, SDL_ScaleModeBest); logo_w = w; logo_h = h; stbi_image_free(px); }
      px = stbi_load_from_memory(art_icon, (int)art_icon_size, &w, &h, &n, 4);
      if (px) { SDL_Surface *sf = SDL_CreateRGBSurfaceWithFormatFrom(px, w, h, 32, w * 4, SDL_PIXELFORMAT_RGBA32); if (sf) { SDL_SetWindowIcon(win, sf); SDL_FreeSurface(sf); } stbi_image_free(px); } }
    ui_lang = getenv("FS_SETUP_LANG") ? atoi(getenv("FS_SETUP_LANG")) : lang_default(); lang = ui_lang ? 0 : 1;
    if (getenv("FS_SETUP_SRC")) set_source(getenv("FS_SETUP_SRC"));
    if (getenv("FS_SETUP_MAN")) snprintf(exf[3], sizeof exf[3], "%s", getenv("FS_SETUP_MAN"));
    if (getenv("FS_SETUP_DEST")) snprintf(dest, sizeof dest, "%s", getenv("FS_SETUP_DEST"));
    if (getenv("FS_SETUP_AMIGA")) set_amiga(getenv("FS_SETUP_AMIGA"));
    int autorun = getenv("FS_SETUP_AUTO") != NULL, frames = 0, run = 1;
    while (run) {
        SDL_Event e; clicked = 0;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) { if (state != ST_RUN) run = 0; }
            else if (e.type == SDL_MOUSEMOTION) { mx = e.motion.x; my = e.motion.y; }
            else if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) { mx = e.button.x; my = e.button.y; clicked = 1; }
            else if (e.type == SDL_DROPFILE) { if (state == ST_EDIT) { if (ends_with(e.drop.file, ".adf")) set_amiga(e.drop.file); else set_source(e.drop.file); } SDL_free(e.drop.file); }
        }
        if (autorun && state == ST_EDIT && (src_ok || (am_ok && existing_install()))) { state = ST_RUN; SDL_DetachThread(SDL_CreateThread(install_thread, "install", NULL)); }
        if (draw()) run = 0;
        frames++;
        if (getenv("FS_SETUP_SHOT") && (frames == 3 || (autorun && (state == ST_DONE || state == ST_FAIL)))) {
            SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, W, H, 32, SDL_PIXELFORMAT_ARGB8888);
            SDL_RenderReadPixels(ren, NULL, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
            SDL_SaveBMP(s, getenv("FS_SETUP_SHOT")); SDL_FreeSurface(s);
            if (!autorun || state == ST_DONE || state == ST_FAIL) run = 0;
        }
        SDL_RenderPresent(ren);
        if (state != ST_RUN) SDL_Delay(15);
    }
    SDL_Quit();
    return 0;
}
