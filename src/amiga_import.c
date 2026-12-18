/* amiga_import.c - prende le musiche della versione floppy (ECS) dai tuoi dischi:
 * immagini ADF (o Disk.1..4 di un'installazione WHDLoad) oppure i file gia' estratti (BM0A..., ENG0).
 * Formato dei dischi: traccia = 2 byte di ID + 0x15FE byte di dati, tracce lette nell'ordine
 * 0, 159, 157, ... 1, 158, 156, ... 2; directory sul disco 1 a 0x400 (byte invertiti), voci da 12 byte
 * (nome, disco<<29 | offset, lunghezza in word). File compressi Light Shock.
 * Le musiche (BM0x) hanno i pattern in chiaro e i campioni in ADPCM a 3 bit, decompressi qui come
 * faceva il caricatore del gioco. La replay e' quella del motore del floppy (ENG0). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <ctype.h>
#include <dirent.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#define SEP "\\"
#else
#define MKDIR(p) mkdir(p, 0755)
#define SEP "/"
#endif

uint8_t *ls_unpack(const uint8_t *data, long avail, uint32_t *out_size);
#define ADF_SIZE 901120
#define TRK 0x1600

static uint8_t *disk[8];          /* flussi logici dei dischi 1..4 (indice 0..3) */
static long disk_len[8];
static uint8_t *loose_eng; static uint32_t loose_eng_n;
static uint8_t *loose_bm[26]; static uint32_t loose_bm_n[26];

static uint8_t *read_all(const char *p, long *n)
{
    FILE *f = fopen(p, "rb"); if (!f) return NULL;
    fseek(f, 0, SEEK_END); long s = ftell(f); fseek(f, 0, SEEK_SET);
    if (s <= 0 || s > 8 << 20) { fclose(f); return NULL; }
    uint8_t *b = malloc(s); if (!b || fread(b, 1, s, f) != (size_t)s) { free(b); fclose(f); return NULL; }
    fclose(f); *n = s; return b;
}
static uint8_t *logical(const uint8_t *adf)
{
    uint8_t *o = malloc(160 * (TRK - 2)); int k = 0;
    int order[160]; order[k++] = 0;
    for (int l = 1; l <= 80; l++) order[k++] = 161 - 2 * l;
    for (int i = 0; i < 79; i++) order[k++] = 158 - 2 * i;
    for (int i = 0; i < 160; i++) memcpy(o + i * (TRK - 2), adf + order[i] * TRK + 2, TRK - 2);
    return o;
}
static int dir_ok(const uint8_t *adf)
{
    if (memcmp(adf, "DOS", 3)) return 0;
    for (int i = 0; i < 4; i++) if (!isalnum(adf[0x400 + i] ^ 0xff)) return 0;
    return 1;
}
static uint8_t *disk1_adf;
static void add_image(const uint8_t *a)
{
    if (dir_ok(a)) { if (!disk[0]) { disk[0] = logical(a); disk_len[0] = 160 * (TRK - 2); disk1_adf = malloc(ADF_SIZE); memcpy(disk1_adf, a, ADF_SIZE); } return; }
    int idx = a[0] - 'D';
    if (idx >= 1 && idx <= 3 && a[TRK] == a[0] && a[TRK + 1] == a[1] && !disk[idx]) { disk[idx] = logical(a); disk_len[idx] = 160 * (TRK - 2); }
}
static void add_loose(const char *name, const char *path)
{
    char n[64]; int i = 0; for (; name[i] && i < 63; i++) n[i] = (char)toupper((unsigned char)name[i]); n[i] = 0;
    char *dot = strchr(n, '.'); if (dot) *dot = 0;
    int bm = strlen(n) == 4 && !strncmp(n, "BM0", 3) && n[3] >= 'A' && n[3] <= 'Z';
    if (strcmp(n, "ENG0") && !bm) return;
    long sz; uint8_t *b = read_all(path, &sz); if (!b) return;
    uint32_t un; uint8_t *u = ls_unpack(b, sz, &un);
    if (u) { free(b); b = u; } else un = (uint32_t)sz;
    if (bm) { free(loose_bm[n[3] - 'A']); loose_bm[n[3] - 'A'] = b; loose_bm_n[n[3] - 'A'] = un; }
    else { free(loose_eng); loose_eng = b; loose_eng_n = un; }
}
static int is_dir(const char *p) { struct stat st; return !stat(p, &st) && S_ISDIR(st.st_mode); }
static void scan_dir(const char *d, int depth)
{
    DIR *dh = opendir(d); if (!dh) return;
    struct dirent *e;
    while ((e = readdir(dh))) {
        if (e->d_name[0] == '.') continue;
        char p[2048]; snprintf(p, sizeof p, "%s" SEP "%s", d, e->d_name);
        if (is_dir(p)) { if (depth < 2) scan_dir(p, depth + 1); continue; }
        struct stat st; if (stat(p, &st)) continue;
        if (st.st_size == ADF_SIZE) { long n; uint8_t *a = read_all(p, &n); if (a) { add_image(a); free(a); } }
        else add_loose(e->d_name, p);
    }
    closedir(dh);
}
static void reset(void)
{
    for (int i = 0; i < 8; i++) { free(disk[i]); disk[i] = NULL; }
    free(disk1_adf); disk1_adf = NULL; free(loose_eng); loose_eng = NULL;
    for (int i = 0; i < 26; i++) { free(loose_bm[i]); loose_bm[i] = NULL; }
}
static void gather(const char *src)
{
    reset();
    if (is_dir(src)) { scan_dir(src, 0); return; }
    char d[2048]; snprintf(d, sizeof d, "%s", src);
    char *s1 = strrchr(d, '/'), *s2 = strrchr(d, '\\'); char *s = s1 > s2 ? s1 : s2;
    if (s) { *s = 0; scan_dir(d[0] ? d : SEP, 0); } else scan_dir(".", 0);
    long n; uint8_t *a = read_all(src, &n); if (a) { if (n == ADF_SIZE) add_image(a); free(a); }
}
/* file dalla directory del disco 1 (o tra quelli sciolti) */
static uint8_t *get_file(const char *id, uint32_t *n)
{
    if (!strcmp(id, "ENG0") && loose_eng) { uint8_t *c = malloc(loose_eng_n); memcpy(c, loose_eng, loose_eng_n); *n = loose_eng_n; return c; }
    if (!strncmp(id, "BM0", 3) && loose_bm[id[3] - 'A']) { int k = id[3] - 'A'; uint8_t *c = malloc(loose_bm_n[k]); memcpy(c, loose_bm[k], loose_bm_n[k]); *n = loose_bm_n[k]; return c; }
    if (!disk1_adf) return NULL;
    for (int i = 0; i < 0x400 - 12; i += 12) {
        uint8_t e[12]; for (int j = 0; j < 12; j++) e[j] = disk1_adf[0x400 + i + j] ^ 0xff;
        if (!isalnum(e[0])) break;
        if (memcmp(e, id, 4)) continue;
        uint32_t a = (uint32_t)e[4] << 24 | e[5] << 16 | e[6] << 8 | e[7], l = (uint32_t)e[8] << 24 | e[9] << 16 | e[10] << 8 | e[11];
        int dk = (a >> 29) & 3; uint32_t off = a & 0x0fffffff;
        if (!disk[dk] || off + l * 2 > (uint32_t)disk_len[dk]) continue;   /* la stessa voce puo' stare su piu' dischi */
        uint8_t *u = ls_unpack(disk[dk] + off, (long)l * 2, n);
        if (u) return u;
    }
    return NULL;
}
static int s16(int x) { x &= 0xffff; return x & 0x8000 ? x - 0x10000 : x; }
/* ADPCM a 3 bit della routine di caricamento delle musiche (8 campioni ogni 3 byte) */
static void adpcm3(const uint8_t *src, long nbytes, uint8_t *out)
{
    uint32_t d1 = 0, d2 = 5; int d3 = 0; long i = 0, o = 0;
    #define STEP() do { uint32_t c = d1; int d4 = (int)((d2 & 0xffff) >> 1); \
        if (c & 2) { d4 += (int)d2; if (c & 1) { d4 += 2 * (int)d2; d2 = (d2 & 0xffff) * 0x6607; } else { d4 += (int)d2; d2 = (d2 & 0xffff) * 0x4d14; } } \
        else { if (c & 1) { d4 += (int)d2; d2 = (d2 & 0xffff) * 0x3a9f; } else d2 = (d2 & 0xffff) * 0x399a; } \
        if (c & 4) { d4 = -d4; } d3 = s16(d3 + d4); d2 = (d2 + 0x2000) >> 14; \
        int v = d3 >> 6; out[o++] = (uint8_t)(v > 127 ? 127 : v < -128 ? -128 : v); } while (0)
    #define ROLB(n) d1 = (d1 & ~0xffu) | ((((d1 & 0xff) << (n)) | ((d1 & 0xff) >> (8 - (n)))) & 0xff)
    #define ROLW(n) d1 = (d1 & ~0xffffu) | ((((d1 & 0xffff) << (n)) | ((d1 & 0xffff) >> (16 - (n)))) & 0xffff)
    for (long n = nbytes; n > 0; n -= 3) {
        d1 = (d1 & ~0xffu) | src[i++]; ROLB(3); STEP(); ROLB(3); STEP();
        d1 = (d1 & ~0xffffu) | ((d1 << 2) & 0xffff);
        d1 = (d1 & ~0xffu) | src[i++]; ROLW(9); STEP(); ROLW(3); STEP(); ROLW(3); STEP();
        d1 = (d1 & ~0xffffu) | ((d1 & 0xffff) >> 7);
        d1 = (d1 & ~0xffu) | src[i++]; ROLW(10); STEP(); ROLW(3); STEP(); ROLW(3); STEP();
    }
}
/* il motore del floppy: replay a $2800, init a +0x1196, play a +0x1352 */
static int replay_ok(const uint8_t *e, uint32_t n)
{
    static const uint8_t init_sig[] = { 0x48, 0xe7, 0xff, 0xfe, 0x2a, 0x4e }, play_sig[] = { 0x48, 0x56, 0x49, 0xee, 0x00, 0xd0 };
    return n > 0x1800 && !memcmp(e + 0x1196, init_sig, 6) && !memcmp(e + 0x1352, play_sig, 6);
}
static int write_file(const char *p, const uint8_t *b, long n) { FILE *f = fopen(p, "wb"); if (!f) return 0; int ok = fwrite(b, 1, n, f) == (size_t)n; if (fclose(f)) ok = 0; return ok; }

/* quante musiche si trovano; 0 se manca qualcosa (msg spiega cosa) */
int amiga_probe(const char *src, char *msg, size_t n)
{
    gather(src);
    uint32_t en; uint8_t *eng = get_file("ENG0", &en);
    int ok_eng = eng && replay_ok(eng, en); free(eng);
    int count = 0;
    for (int k = 0; k < 26; k++) { char id[5] = { 'B', 'M', '0', (char)('A' + k), 0 }; uint32_t bn; uint8_t *b = get_file(id, &bn); if (b) count++; free(b); }
    int have = 0; for (int i = 0; i < 4; i++) have += disk[i] != NULL;
    if (!ok_eng || !count) {
        if (!have && !loose_eng && !count) snprintf(msg, n, "Non trovo i dischi di Fightin' Spirit (ADF da 880 KB, o i file di WHDLoad).");
        else if (!disk[0] && !loose_eng) snprintf(msg, n, "Manca il disco 1 (contiene l'elenco dei file): mettilo nella stessa cartella.");
        else if (!ok_eng) snprintf(msg, n, "Manca il disco 2 (motore e replay delle musiche), oppure e' una versione del floppy che non conosco.");
        else snprintf(msg, n, "Mancano i dischi 3 e 4 (contengono le musiche degli stage).");
        return 0;
    }
    snprintf(msg, n, "%d|%d", count, have);
    return count;
}

const char *amiga_import(const char *src, const char *datadir, void (*progress)(const char *, double))
{
    static char err[300]; char m[300];
    if (!amiga_probe(src, m, sizeof m)) { snprintf(err, sizeof err, "%s", m); return err; }
    char dir[2048], p[2200]; snprintf(dir, sizeof dir, "%s" SEP "amiga", datadir); MKDIR(dir);
    if (progress) progress("Estraggo la replay delle musiche dal disco 2...", 0.96);
    uint32_t en; uint8_t *eng = get_file("ENG0", &en);
    snprintf(p, sizeof p, "%s" SEP "replay.bin", dir);
    if (!write_file(p, eng, en)) { free(eng); reset(); return "Non posso scrivere le musiche nella cartella del gioco."; }
    free(eng);
    int done = 0;
    for (int k = 0; k < 26; k++) {
        char id[5] = { 'B', 'M', '0', (char)('A' + k), 0 }; uint32_t bn; uint8_t *b = get_file(id, &bn);
        if (!b) continue;
        uint32_t hl = (uint32_t)b[0] << 8 | b[1], x = (uint32_t)b[2] << 8 | b[3];
        if (hl < 0x20 || hl > bn || hl + x * 3 > bn + 2) { free(b); continue; }
        long out_n = (hl - 4) + (long)x * 8 + 8;
        uint8_t *o = calloc(1, out_n + 16);
        memcpy(o, b + 4, hl - 4); adpcm3(b + hl, (long)x * 3, o + hl - 4);
        snprintf(p, sizeof p, "%s" SEP "%s.bin", dir, id);
        if (write_file(p, o, (hl - 4) + (long)x * 8)) done++;
        free(o); free(b);
        if (progress) { char l[120]; snprintf(l, sizeof l, "Musica Amiga %s", id); progress(l, 0.96 + 0.04 * k / 26); }
    }
    reset();
    if (!done) return "Non sono riuscito a estrarre le musiche dai dischi.";
    return NULL;
}
