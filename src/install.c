// Installazione dall'immagine CD dell'utente (.cue + .bin): estrae la traccia dati ISO9660 e copia le tracce audio
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <ctype.h>
#ifdef _WIN32
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#else
#include <sys/stat.h>
#define MKDIR(p) mkdir(p, 0755)
#endif

typedef struct { char file[1024]; int track; int audio; int sector; } cuetrk_t;

static void dirname_of(const char *p, char *out) {
    strcpy(out, p); char *s1 = strrchr(out, '/'), *s2 = strrchr(out, '\\');
    char *s = s1 > s2 ? s1 : s2; if (s) *s = 0; else strcpy(out, ".");
}

// copia la traccia dati MODE1/2352 o MODE1/2048 in memoria (2048 byte per settore)
static uint8_t *read_data_track(const char *path, int secsize, long *nsec) {
    FILE *f = fopen(path, "rb"); if (!f) return NULL;
    fseek(f, 0, SEEK_END); long n = ftell(f) / secsize; fseek(f, 0, SEEK_SET);
    uint8_t *iso = malloc(n * 2048), *sec = malloc(secsize);
    for (long i = 0; i < n; i++) {
        if (fread(sec, 1, secsize, f) != (size_t)secsize) break;
        memcpy(iso + i * 2048, sec + (secsize == 2352 ? 16 : 0), 2048);
    }
    fclose(f); free(sec); *nsec = n; return iso;
}

static int extract_dir(const uint8_t *iso, long nsec, uint32_t lba, uint32_t size, const char *outdir, int depth) {
    int files = 0;
    if (depth > 8 || (long)lba >= nsec) return 0;
    const uint8_t *buf = iso + (size_t)lba * 2048;
    for (uint32_t i = 0; i < size; ) {
        uint8_t l = buf[i];
        if (!l) { i = (i / 2048 + 1) * 2048; continue; }
        const uint8_t *r = buf + i;
        uint32_t el = r[2] | r[3] << 8 | r[4] << 16 | (uint32_t)r[5] << 24;
        uint32_t sz = r[10] | r[11] << 8 | r[12] << 16 | (uint32_t)r[13] << 24;
        int fl = r[25], nl = r[32];
        if (!(nl == 1 && (r[33] == 0 || r[33] == 1))) {
            char name[256]; int k = 0;
            for (int j = 0; j < nl && r[33 + j] != ';'; j++) name[k++] = r[33 + j];
            name[k] = 0;
            char path[2048]; snprintf(path, sizeof path, "%s/%s", outdir, name);
            if (fl & 2) { MKDIR(path); files += extract_dir(iso, nsec, el, sz, path, depth + 1); }
            else if ((long)el * 2048 + sz <= nsec * 2048) {
                FILE *o = fopen(path, "wb"); if (o) { fwrite(iso + (size_t)el * 2048, 1, sz, o); fclose(o); files++; }
            }
        }
        i += l;
    }
    return files;
}

static int copy_file(const char *src, const char *dst, void (*progress)(const char *, double), double p0, double p1) {
    FILE *a = fopen(src, "rb"); if (!a) return 0;
    FILE *b = fopen(dst, "wb"); if (!b) { fclose(a); return 0; }
    fseek(a, 0, SEEK_END); long n = ftell(a); fseek(a, 0, SEEK_SET);
    static char buf[1 << 20]; long done = 0; size_t r;
    while ((r = fread(buf, 1, sizeof buf, a)) > 0) { fwrite(buf, 1, r, b); done += r; if (progress && n) progress(NULL, p0 + (p1 - p0) * done / n); }
    fclose(a); fclose(b); return 1;
}

// ritorna 0 se ok, altrimenti un messaggio d'errore
const char *install_from_cue(const char *cue, const char *outdir, void (*progress)(const char *, double)) {
    FILE *f = fopen(cue, "r"); if (!f) return "Non riesco ad aprire il file .cue";
    char base[1024]; dirname_of(cue, base);
    cuetrk_t t[100]; int nt = 0; char curfile[1024] = "", line[2048];
    while (fgets(line, sizeof line, f)) {
        char *p = line; while (isspace((unsigned char)*p)) p++;
        if (!strncmp(p, "FILE", 4)) {
            char *q1 = strchr(p, '"'), *q2 = q1 ? strrchr(p, '"') : 0;
            if (q1 && q2 > q1) { *q2 = 0; snprintf(curfile, sizeof curfile, "%s/%s", base, q1 + 1); }
        } else if (!strncmp(p, "TRACK", 5) && nt < 100) {
            int n = atoi(p + 6); t[nt].track = n; strcpy(t[nt].file, curfile);
            t[nt].audio = strstr(p, "AUDIO") != NULL;
            t[nt].sector = strstr(p, "/2048") ? 2048 : 2352; nt++;
        }
    }
    fclose(f);
    if (nt < 2 || t[0].audio) return "Il .cue non sembra quello di Fightin' Spirit CD32";
    MKDIR(outdir);
    if (progress) progress("Estraggo la traccia dati...", 0.0);
    long nsec; uint8_t *iso = read_data_track(t[0].file, t[0].sector, &nsec);
    if (!iso) return "Non trovo il file della traccia 1 accanto al .cue";
    const uint8_t *pvd = iso + 16 * 2048;
    if (memcmp(pvd + 1, "CD001", 5)) { free(iso); return "La traccia 1 non e' un ISO9660 valido"; }
    const uint8_t *root = pvd + 156;
    uint32_t rl = root[2] | root[3] << 8 | root[4] << 16 | (uint32_t)root[5] << 24;
    uint32_t rs = root[10] | root[11] << 8 | root[12] << 16 | (uint32_t)root[13] << 24;
    int nf = extract_dir(iso, nsec, rl, rs, outdir, 0);
    free(iso);
    char chk[2048]; snprintf(chk, sizeof chk, "%s/FSCD", outdir);
    FILE *c = fopen(chk, "rb"); if (!c) return "Nel CD manca FSCD: non e' Fightin' Spirit CD32?"; fclose(c);
    (void)nf;
    int na = 0; for (int i = 0; i < nt; i++) if (t[i].audio) na++;
    int k = 0;
    for (int i = 0; i < nt; i++) if (t[i].audio) {
        char dst[2048], msg[128]; snprintf(dst, sizeof dst, "%s/track%02d.bin", outdir, t[i].track);
        snprintf(msg, sizeof msg, "Copio la traccia audio %d di %d...", k + 1, na);
        if (progress) progress(msg, 0.1 + 0.9 * k / na);
        if (!copy_file(t[i].file, dst, progress, 0.1 + 0.9 * k / na, 0.1 + 0.9 * (k + 1) / na)) return "Non riesco a copiare una traccia audio";
        k++;
    }
    char ok[2048]; snprintf(ok, sizeof ok, "%s/installed.ok", outdir);
    FILE *o = fopen(ok, "w"); if (o) { fprintf(o, "%s\n", cue); fclose(o); }
    if (progress) progress("Fatto", 1.0);
    return NULL;
}

/* ------------------------------------------------------------------ extra: copertine, disco, manuali */
#include <dirent.h>
static int is_ext(const char *n, const char *e) { size_t a = strlen(n), b = strlen(e); if (a < b) return 0; for (size_t i = 0; i < b; i++) if (tolower((unsigned char)n[a - b + i]) != e[i]) return 0; return 1; }
int extra_is_image(const char *n) { return is_ext(n, ".png") || is_ext(n, ".jpg") || is_ext(n, ".jpeg"); }
/* i manuali scansionati in PDF contengono una JPEG per pagina: le estrae come <base>_p01.jpg ... */
int pdf_extract_jpegs(const char *pdf, const char *outdir, const char *base)
{
    FILE *f = fopen(pdf, "rb"); if (!f) return 0;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *d = malloc(n + 1); if (!d || fread(d, 1, n, f) != (size_t)n) { fclose(f); free(d); return 0; } fclose(f);
    int pages = 0;
    for (long i = 0; i + 10 < n; i++) {
        if (memcmp(d + i, "DCTDecode", 9)) continue;
        long s = i; while (s + 6 < n && memcmp(d + s, "stream", 6)) s++;
        if (s + 6 >= n) break;
        s += 6; if (d[s] == '\r') s++; if (d[s] == '\n') s++;
        long e = s; while (e + 9 < n && memcmp(d + e, "endstream", 9)) e++;
        if (e + 9 >= n) break;
        long len = e - s; while (len > 0 && (d[s + len - 1] == '\n' || d[s + len - 1] == '\r')) len--;
        if (len > 4 && d[s] == 0xFF && d[s + 1] == 0xD8) {
            char p[2048]; snprintf(p, sizeof p, "%s/%s_p%02d.jpg", outdir, base, ++pages);
            FILE *o = fopen(p, "wb"); if (o) { fwrite(d + s, 1, len, o); fclose(o); }
        }
        i = e + 9;
    }
    free(d); return pages;
}
/* copia in outdir le immagini di srcdir e le pagine dei PDF; ritorna quante */
int extra_import(const char *srcdir, const char *outdir)
{
    DIR *dir = opendir(srcdir); if (!dir) return 0;
#ifdef _WIN32
    _mkdir(outdir);
#else
    mkdir(outdir, 0755);
#endif
    struct dirent *de; int cnt = 0;
    while ((de = readdir(dir))) {
        char a[2048], b[2048]; snprintf(a, sizeof a, "%s/%s", srcdir, de->d_name);
        if (extra_is_image(de->d_name)) { snprintf(b, sizeof b, "%s/%s", outdir, de->d_name); if (copy_file(a, b, NULL, 0, 0)) cnt++; }
        else if (is_ext(de->d_name, ".pdf")) {
            char base[512]; snprintf(base, sizeof base, "%s", de->d_name); base[strlen(base) - 4] = 0;
            cnt += pdf_extract_jpegs(a, outdir, base);
        }
    }
    closedir(dir); return cnt;
}
