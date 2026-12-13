// AmigaOS emulato ad alto livello: solo quello che usa Fightin' Spirit CD32
#include "machine.h"
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <dirent.h>
#include <ctype.h>

int hle_blocking;
char hle_datadir[1024];
int hle_language;
static uint64_t cd_wait_poll_frame; static uint32_t cd_wait_port;
char hle_savedir[1024];
uint32_t live_joy[2];
#define datadir hle_datadir

// ---------------------------------------------------------------- layout area HLE
enum { L_EXEC, L_DOS, L_GFX, L_INTUI, L_LOCALE, L_LOWLEVEL, L_NV, L_AUDIO, L_CD, L_GENERIC, L_KEYB, L_INPUT, L_TIMER, L_CIAA, L_CIAB, L_POTGO, L_ICON, L_UTIL, NLIBS };
static const char *libnames[NLIBS] = { "exec.library","dos.library","graphics.library","intuition.library","locale.library",
    "lowlevel.library","nonvolatile.library","audio.device","cd.device","generic","keyboard.device","input.device",
    "timer.device","ciaa.resource","ciab.resource","potgo.resource","icon.library","utility.library" };
#define LIB_BASE(i)  (HLE_BASE + 0x10000 + (i) * 0x2000 + 0x1000)
#define STUB_BASE    (HLE_BASE + 0x1000)
#define STUB_INT(l)  (STUB_BASE + (l) * 8)        // livelli 1..7
#define STUB_INTCONT (STUB_BASE + 0x40)
#define STUB_EXIT    (STUB_BASE + 0x48)
#define STUB_CRASH   (STUB_BASE + 0x50)
#define STUB_CALLRET (STUB_BASE + 0x58)
#define EXECBASE     LIB_BASE(L_EXEC)

int hle_is_hle_pc(uint32_t pc) { pc &= 0xFFFFFF; return pc >= HLE_BASE && pc < HLE_BASE + 0x10000 + NLIBS * 0x2000; }

static void hw16(uint32_t a, uint16_t v) { hle[a - HLE_BASE] = v >> 8; hle[a - HLE_BASE + 1] = v; }

// ---------------------------------------------------------------- allocatore memoria chip
typedef struct { uint32_t start, size; } blk_t;
static blk_t freel[256]; static int nfree;
static blk_t used[1024]; static int nused;
static uint32_t mem_alloc(uint32_t size, uint32_t flags) {
    size = (size + 7) & ~7u;
    for (int i = 0; i < nfree; i++) if (freel[i].size >= size) {
        uint32_t a = freel[i].start;
        freel[i].start += size; freel[i].size -= size;
        if (!freel[i].size) { memmove(&freel[i], &freel[i+1], (nfree - i - 1) * sizeof(blk_t)); nfree--; }
        if (flags & 0x10000) memset(chip + a, 0, size);
        used[nused++] = (blk_t){a, size};
        return a;
    }
    fprintf(stderr, "[hle] AllocMem(%u) fallita\n", size);
    return 0;
}
static void mem_free(uint32_t a, uint32_t size) {
    size = (size + 7) & ~7u;
    for (int i = 0; i < nused; i++) if (used[i].start == a) { used[i] = used[--nused]; break; }
    int i = 0; while (i < nfree && freel[i].start < a) i++;
    memmove(&freel[i+1], &freel[i], (nfree - i) * sizeof(blk_t)); freel[i] = (blk_t){a, size}; nfree++;
    for (int j = 0; j < nfree - 1; ) {   // unisci blocchi adiacenti
        if (freel[j].start + freel[j].size == freel[j+1].start) { freel[j].size += freel[j+1].size;
            memmove(&freel[j+1], &freel[j+2], (nfree - j - 2) * sizeof(blk_t)); nfree--; }
        else j++;
    }
}
static uint32_t avail_mem(void) { uint32_t t = 0; for (int i = 0; i < nfree; i++) t += freel[i].size; return t; }
static uint32_t largest_mem(void) { uint32_t t = 0; for (int i = 0; i < nfree; i++) if (freel[i].size > t) t = freel[i].size; return t; }

// ---------------------------------------------------------------- file
static FILE *files[64]; static char filepath[64][1024];
static void readstr(uint32_t a, char *buf, int n) { int i = 0; for (; i < n - 1; i++) { buf[i] = mem_r8(a + i); if (!buf[i]) break; } buf[i] = 0; }
static int find_file(const char *amiga, char *out) {
    const char *p = strrchr(amiga, ':'); p = p ? p + 1 : amiga;
    char rel[256]; snprintf(rel, sizeof rel, "%s", p);
    // componenti separati da '/', confronto case-insensitive
    char cur[1024]; snprintf(cur, sizeof cur, "%s", datadir);
    char *save, *tok = strtok_r(rel, "/", &save);
    while (tok) {
        DIR *d = opendir(cur); if (!d) return 0;
        struct dirent *e; int found = 0;
        while ((e = readdir(d))) if (!strcasecmp(e->d_name, tok)) { strcat(cur, "/"); strcat(cur, e->d_name); found = 1; break; }
        closedir(d); if (!found) return 0;
        tok = strtok_r(NULL, "/", &save);
    }
    strcpy(out, cur); return 1;
}

// LoadSeg da file hunk: seglist in memoria chip, ritorna BPTR
uint32_t hle_loadseg_file(const char *path, uint32_t *first_code) {
    FILE *f = fopen(path, "rb"); if (!f) return 0;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *d = malloc(n); fread(d, 1, n, f); fclose(f);
    #define RL(o) (((uint32_t)d[o]<<24)|(d[o+1]<<16)|(d[o+2]<<8)|d[o+3])
    long p = 0; if (RL(0) != 0x3F3) { free(d); return 0; }
    p = 8; uint32_t nh = RL(p); p += 4; uint32_t first = RL(p), last = RL(p+4); p += 8;
    uint32_t addr[64], size[64]; (void)nh;
    uint32_t prev = 0, seg0 = 0;
    for (uint32_t i = first; i <= last; i++) {
        size[i] = (RL(p) & 0x3FFFFFFF) * 4; p += 4;
        uint32_t m = mem_alloc(size[i] + 8, 0x10000);
        mem_w32(m, size[i] + 8); mem_w32(m + 4, 0);
        addr[i] = m + 8;
        if (prev) mem_w32(prev, (m + 4) >> 2); else seg0 = (m + 4) >> 2;
        prev = m + 4;
    }
    int h = first;
    while (p < n) {
        uint32_t t = RL(p) & 0x3FFFFFFF; p += 4;
        if (t == 0x3E9 || t == 0x3EA) { uint32_t sz = RL(p) * 4; p += 4; memcpy(chip + addr[h], d + p, sz); p += sz; }
        else if (t == 0x3EB) p += 4;
        else if (t == 0x3EC) { for (;;) { uint32_t c = RL(p); p += 4; if (!c) break; uint32_t tg = RL(p); p += 4;
                 for (uint32_t k = 0; k < c; k++) { uint32_t o = RL(p); p += 4; mem_w32(addr[h] + o, mem_r32(addr[h] + o) + addr[tg]); } } }
        else if (t == 0x3F2) h++;
        else if (t == 0x3F0) { for (;;) { uint32_t c = RL(p); p += 4; if (!c) break; p += (c & 0xFFFFFF) * 4 + 4; } }
        else break;
    }
    free(d);
    if (verbose) for (uint32_t i = first; i <= last; i++) fprintf(stderr, "[hle] LoadSeg %s hunk %u @%06x (%u)\n", path, i, addr[i], size[i]);
    if (first_code) *first_code = addr[first];
    return seg0;
}

// ---------------------------------------------------------------- interrupt in stile exec
typedef struct { uint32_t node; } srv_t;
static uint32_t servers[16][16]; static int nservers[16];   // per numero di interrupt (0..15)
static uint32_t intvec[16];                                 // SetIntVector
static uint32_t vblank_ll[8]; static uint32_t vblank_ll_data[8]; static int nvbll;   // lowlevel AddVBlankInt
typedef struct { int level, src, idx, kind; uint32_t save[6]; } intctx_t;
static intctx_t ictx[16]; static int nictx;
static int disable_cnt;

static const int level_of_src[16] = {1,1,1,2,3,3,3,4,4,4,4,5,5,6,7,7};

static void call68k(uint32_t code, uint32_t data, uint32_t ret) {
    cpu.a[1] = data; cpu.a[5] = code; cpu.a[6] = EXECBASE;
    cpu_push32(ret); cpu.pc = code;
}

// sceglie e avvia la gestione della prossima sorgente pendente; ritorna 0 se non ce ne sono
static int int_next_source(intctx_t *c) {
    uint16_t ena = custom_r16(0x1C), req = custom_r16(0x1E);
    if (!(ena & 0x4000)) return 0;
    uint16_t pend = ena & req;
    // priorita' exec dentro il livello: dal bit piu' alto
    for (int s = 15; s >= 0; s--) if (level_of_src[s] == c->level && (pend & (1 << s))) {
        c->src = s; c->idx = 0;
        if (intvec[s]) { c->kind = 1; call68k(mem_r32(intvec[s] + 18), mem_r32(intvec[s] + 14), STUB_INTCONT); return 1; }
        int nll = (s == 5) ? nvbll : 0;
        if (nservers[s] || nll) { c->kind = 2; return 2; }
        custom_w16(0x9C, 1 << s);   // nessun gestore: azzera la richiesta
        return 3;
    }
    return 0;
}
static int int_run_server(intctx_t *c) {
    int s = c->src;
    if (c->idx < nservers[s]) { uint32_t is = servers[s][c->idx++]; call68k(mem_r32(is + 18), mem_r32(is + 14), STUB_INTCONT); return 1; }
    int k = c->idx - nservers[s];
    if (s == 5 && k < nvbll) { c->idx++; call68k(vblank_ll[k], vblank_ll_data[k], STUB_INTCONT); return 1; }
    custom_w16(0x9C, 1 << s);
    return 0;
}
static void int_finish(void) {
    intctx_t *c = &ictx[--nictx];
    cpu.d[0] = c->save[0]; cpu.d[1] = c->save[1]; cpu.a[0] = c->save[2]; cpu.a[1] = c->save[3]; cpu.a[5] = c->save[4]; cpu.a[6] = c->save[5];
    cpu_rte();
}
static void int_loop(intctx_t *c) {
    for (;;) {
        if (c->kind == 2) { if (int_run_server(c)) return; c->kind = 0; continue; }
        int r = int_next_source(c);
        if (r == 0) { int_finish(); return; }
        if (r == 1) return;
        if (r == 2) continue;
    }
}

// ---------------------------------------------------------------- blocchi (WaitTOF, Delay, ...)
static uint64_t block_until; static int blocking_on;
static int block_frames(int n) {
    if (!blocking_on) { blocking_on = 1; block_until = frame_no + (n ? n : 1); }
    if (frame_no >= block_until) { blocking_on = 0; hle_blocking = 0; return 0; }
    hle_blocking = 1; return 1;
}

// ---------------------------------------------------------------- input scriptato
static uint32_t joy_state(int port) {
    // JP_TYPE_GAMECTLR + pulsanti dallo script di input (variabile INPUT: "frame:porta:maschera,...")
    uint32_t v = 0x10000000 | (port < 2 ? live_joy[port] : 0);
    typedef struct { unsigned f0, f1, p, m; } ev_t;
    static ev_t *ev; static int nev = -1, cur;
    if (nev < 0) { nev = 0; const char *s = getenv("INPUT");
        int cap = 0; while (s && *s) { unsigned f0, f1, p, m;
            if (sscanf(s, "%u-%u:%u:%x", &f0, &f1, &p, &m) == 4) { if (nev == cap) { cap = cap ? cap * 2 : 256; ev = realloc(ev, cap * sizeof(ev_t)); } ev[nev++] = (ev_t){f0, f1, p, m}; }
            s = strchr(s, ','); if (s) s++; } }
    while (cur < nev && ev[cur].f1 < frame_no) cur++;     // eventi ordinati per frame
    for (int i = cur; i < nev && ev[i].f0 <= frame_no; i++) if (frame_no <= ev[i].f1 && ev[i].p == (unsigned)port) v |= ev[i].m;
    return v;
}
uint32_t hle_joy_bits(int port) { return joy_state(port); }

// ---------------------------------------------------------------- porte messaggi e IO asincrono
typedef struct { uint32_t port, msg; } qmsg_t;
static qmsg_t mq[256]; static int nmq;
static void put_msg(uint32_t port, uint32_t msg) { if (port && nmq < 256) { mq[nmq++] = (qmsg_t){port, msg}; mem_w8(msg + 8, 7); } }  // NT_REPLYMSG
static uint32_t get_msg(uint32_t port, int remove) {
    for (int i = 0; i < nmq; i++) if (mq[i].port == port) { uint32_t m = mq[i].msg; if (remove) { memmove(&mq[i], &mq[i+1], (nmq - i - 1) * sizeof(qmsg_t)); nmq--; } return m; }
    return 0;
}
static void remove_msg(uint32_t msg) { for (int i = 0; i < nmq; i++) if (mq[i].msg == msg) { memmove(&mq[i], &mq[i+1], (nmq - i - 1) * sizeof(qmsg_t)); nmq--; return; } }
typedef struct { uint32_t ior; uint64_t done_frame; } pio_t;
static pio_t pio[32]; static int npio;
static uint32_t track_bytes[100];
int cd_track_playing; uint64_t cd_track_start;
static void io_complete(uint32_t ior, int err) {
    mem_w8(ior + 31, err);
    for (int i = 0; i < npio; i++) if (pio[i].ior == ior) { pio[i] = pio[--npio]; break; }
    put_msg(mem_r32(ior + 14), ior);
}
static int io_pending(uint32_t ior) { for (int i = 0; i < npio; i++) if (pio[i].ior == ior) return 1; return 0; }
// trucchi del gioco: si applicano solo quando CdMain (menu) e' in memoria
uint32_t cheat_flags;   // bit 0 = Super Fightin' Spirit, bit 1 = Super Deformed Power, bit 2 = "JUDGE"
int cdmain_resident_pub(void);
static int cdmain_resident(void) {
    uint64_t hh = 0xcbf29ce484222325ull; const uint8_t *q = chip + 0x2db88 + 0x46c8;
    for (int k = 0; k < 16; k++) hh = (hh ^ q[k]) * 0x100000001b3ull;
    return hh == 0x3d7bdba1968bc6c1ull;
}
#define CDMAIN_A5 0x35e1fu
static void apply_cheats(void) {
    static int env = -1; if (env < 0) { env = 1; if (getenv("FS_CHEATS")) cheat_flags |= atoi(getenv("FS_CHEATS")); }
    { static int when = -1; if (when < 0) when = getenv("FS_CHEATS_AT") ? atoi(getenv("FS_CHEATS_AT")) : 0; if ((int)frame_no < when) return; }
    if (!cheat_flags || !cdmain_resident()) return;
    if ((cheat_flags & 1) && !(chip[CDMAIN_A5 + 0x5083] & 1)) {
        // stessa routine del codice "VIDEO GIRL" (CdMain 0x5b6e): 12 personaggi, flag Super, ridisegno del titolo
        mem_w16(CDMAIN_A5 + 0x4ca3, 12);
        mem_w8(CDMAIN_A5 + 0x5083, chip[CDMAIN_A5 + 0x5083] | 1);
        mem_w8(CDMAIN_A5 + 0x4c49, 0xFF);
        // se il titolo e' a schermo, disegna la scritta SUPER come CdMain 0x60a8 (blit cookie-cut con i parametri del gioco)
        extern uint32_t chipset_cop1_bpl1pt(void); extern void chipset_poke(uint32_t, uint16_t);
        uint32_t code = 0x2db88;
        uint32_t cpt = mem_r32(code + 0x60c8), bpt = mem_r32(code + 0x60d0), apt = mem_r32(code + 0x60d8), dpt = mem_r32(code + 0x60e0);
        uint32_t scr = chipset_cop1_bpl1pt();
        if (scr && cpt >= scr && cpt < scr + 200 * 300 && dpt == cpt && mem_r16(code + 0x60e8) == 0x2bc5) {
            chipset_poke(0x44, 0xFFFF); chipset_poke(0x46, 0xFFFF);
            chipset_poke(0x64, 0); chipset_poke(0x66, 0x1e); chipset_poke(0x60, 0x1e); chipset_poke(0x62, 0);
            chipset_poke(0x40, 0x0FCA); chipset_poke(0x42, 0);
            chipset_poke(0x48, cpt >> 16); chipset_poke(0x4A, cpt); chipset_poke(0x4C, bpt >> 16); chipset_poke(0x4E, bpt);
            chipset_poke(0x50, apt >> 16); chipset_poke(0x52, apt); chipset_poke(0x54, dpt >> 16); chipset_poke(0x56, dpt);
            chipset_poke(0x58, 0x2bc5);
        }
    }
    if (cheat_flags & 2) mem_w8(CDMAIN_A5 + 0x5084, chip[CDMAIN_A5 + 0x5084] | 0x20);   // "SD POWER"
    if (cheat_flags & 4) mem_w8(CDMAIN_A5 + 0x5094, chip[CDMAIN_A5 + 0x5094] | 0x10);   // "JUDGE"
}
// un tasto salta l'attesa della fine del brano CD (solo nei menu, quando il gioco sta aspettando quel brano)
int hle_skip_cd_wait(void) {
    extern int cdmain_resident_pub(void);
    if (!cd_track_playing || frame_no > cd_wait_poll_frame + 2 || !cdmain_resident_pub()) return 0;
    uint32_t r = cd_track_playing; cd_track_playing = 0;
    io_complete(r, 0);
    extern void audio_cd_play(int, int); audio_cd_play(0, 0);
    return 1;
}
void hle_frame_tick(void) {
    apply_cheats();
    for (int i = 0; i < npio; ) if (frame_no >= pio[i].done_frame) { uint32_t r = pio[i].ior; io_complete(r, 0); if (r == (uint32_t)cd_track_playing) cd_track_playing = 0; } else i++;
}
// caricamento in corso: da Open di un modulo principale fino al brano CD successivo
int hle_loading; uint64_t hle_loading_from;
int hle_is_loading(void) { if (hle_loading && frame_no - hle_loading_from > 1500) hle_loading = 0; return hle_loading; }

// esegue un comando di device; ritorna la durata in frame (0 = immediato)
static uint64_t dev_cmd(uint32_t ior) {
    uint32_t dev = mem_r32(ior + 20); uint16_t cmd = mem_r16(ior + 28);
    mem_w8(ior + 31, 0); mem_w32(ior + 32, mem_r32(ior + 36));
    if (dev == LIB_BASE(L_CD)) {
        if (cmd == 37 || cmd == 6 || cmd == 40) {   // PLAYTRACK / STOP / PAUSE: interrompe il brano in corso
            for (int i = 0; i < npio; i++) { uint32_t o = pio[i].ior; if (mem_r16(o + 28) == 37 && o != ior) { io_complete(o, (uint8_t)-2); i = -1; } }
        }
        if (cmd == 37) {
            uint32_t t0 = mem_r32(ior + 44), n = mem_r32(ior + 36); double sec = 0;
            for (uint32_t t = t0; t < t0 + (n ? n : 1) && t < 100; t++) sec += track_bytes[t] / 176400.0 - 2.0;
            if (verbose) fprintf(stderr, "[%5llu] CD PLAYTRACK %u (+%u) %.1f s\n", (unsigned long long)frame_no, t0, n, sec);
            cd_track_playing = ior; cd_track_start = frame_no; hle_loading = 0;
            extern void audio_cd_play(int track, int ntracks); audio_cd_play(t0, n ? n : 1);
            return (uint64_t)(sec * 50) + 1;
        }
        if (cmd == 40) { extern void audio_cd_pause(int); audio_cd_pause(mem_r32(ior + 36) != 0); }
        if (cmd == 44 && (int32_t)mem_r32(ior + 44) >= 0) { extern void audio_cd_attenuate(int, int); audio_cd_attenuate(mem_r32(ior + 44), mem_r32(ior + 36)); }
        if (cmd == 6) { extern void audio_cd_play(int, int); audio_cd_play(0, 0); }
        if (cmd == 32) { for (int i = 0; i < 64; i += 2) mem_w16(mem_r32(ior + 40) + i, 0); mem_w16(mem_r32(ior + 40) + 0, 2); }  // CD_INFO
    }
    return 0;
}

// ---------------------------------------------------------------- dispatch
static int unknown_logged[NLIBS][512];
static void ret_rts(void) { cpu.pc = cpu_pop32(); }

static void lib_call(int lib, int lvo) {
    uint32_t *d = cpu.d, *a = cpu.a;
    char buf[256], path[1024];
    #define LOG(...) do { if (verbose) { fprintf(stderr, "[%5llu] ", (unsigned long long)frame_no); fprintf(stderr, __VA_ARGS__); } } while (0)
    switch (lib) {
    case L_EXEC: switch (lvo) {
        case 30: { // Supervisor(a5)
            uint32_t ret = cpu_pop32(); uint16_t sr = cpu.sr;
            cpu_set_sr(cpu.sr | 0x2000); cpu_push16(0x20 * 4); cpu_push32(ret); cpu_push16(sr);
            cpu.pc = a[5]; return; }
        case 120: disable_cnt++; custom_w16(0x9A, 0x4000); break;
        case 126: if (--disable_cnt <= 0) { disable_cnt = 0; custom_w16(0x9A, 0xC000); } break;
        case 132: case 138: break;                      // Forbid/Permit
        case 144: { uint16_t old = cpu.sr; uint32_t ret = cpu_pop32(); cpu_set_sr((cpu.sr & ~d[1]) | (d[0] & d[1])); d[0] = old; cpu.pc = ret; return; }
        case 150: { // SuperState: ritorna l'SSP di utente
            uint32_t ret = cpu_pop32(); uint32_t usp = cpu.a[7]; cpu_set_sr(cpu.sr | 0x2000); d[0] = usp; cpu.pc = ret; return; }
        case 156: { uint32_t ret = cpu_pop32(); cpu_set_sr(cpu.sr & ~0x2000); cpu.a[7] = d[0] ? d[0] : cpu.a[7]; cpu.pc = ret; return; }
        case 162: { int n = d[0] & 15; uint32_t old = intvec[n]; intvec[n] = a[1]; d[0] = old;
                    LOG("SetIntVector(%d,%06x)\n", n, a[1]); break; }
        case 168: { int n = d[0] & 15; servers[n][nservers[n]++] = a[1]; char nm[64]; readstr(mem_r32(a[1]+10), nm, 64);
                    LOG("AddIntServer(%d,'%s' code=%06x)\n", n, nm, mem_r32(a[1]+18)); break; }
        case 174: { int n = d[0] & 15; for (int i = 0; i < nservers[n]; i++) if (servers[n][i] == a[1]) { servers[n][i] = servers[n][--nservers[n]]; break; }
                    LOG("RemIntServer(%d)\n", n); break; }
        case 180: break;  // Cause
        case 198: d[0] = mem_alloc(d[0], d[1]); LOG("AllocMem(%u,%x) = %06x\n", d[0] ? 0 : 0, d[1], d[0]); break;
        case 204: d[0] = a[1]; break;
        case 210: mem_free(a[1], d[0]); LOG("FreeMem(%06x,%u)\n", a[1], d[0]); break;
        case 216: d[0] = (d[1] & 0x20000) ? largest_mem() : avail_mem(); break;   // AvailMem
        case 294: d[0] = mem_r32(EXECBASE + 0x114); break;  // FindTask
        case 300: d[0] = 0; break;
        case 306: d[0] = 0; break;   // SetSignal
        case 318: d[0] = d[0]; break; // Wait: ritorna subito i segnali richiesti
        case 324: break;
        case 330: d[0] = 16; break; case 336: break;
        case 366: put_msg(a[0], a[1]); break;                     // PutMsg
        case 372: d[0] = get_msg(a[0], 1);                        // GetMsg
                  if (!d[0] && cd_track_playing && a[0] == mem_r32(cd_track_playing + 14)) { cd_wait_poll_frame = frame_no; cd_wait_port = a[0]; }
                  break;
        case 378: put_msg(mem_r32(a[1] + 14), a[1]); break;       // ReplyMsg
        case 384: d[0] = get_msg(a[0], 0); if (!d[0]) { hle_blocking = 1; return; } hle_blocking = 0; break;  // WaitPort
        case 408: case 552: { readstr(a[1], buf, sizeof buf); d[0] = 0;
            for (int i = 0; i < NLIBS; i++) if (!strcasecmp(buf, libnames[i])) d[0] = LIB_BASE(i);
            LOG("OpenLibrary('%s',%u) = %06x\n", buf, d[0] ? d[0] : 0, d[0]); break; }
        case 414: break;
        case 420: d[0] = 0; break;
        case 444: { readstr(a[0], buf, sizeof buf); int li = L_GENERIC;
            for (int i = 0; i < NLIBS; i++) if (!strcasecmp(buf, libnames[i])) li = i;
            mem_w32(a[1] + 20, LIB_BASE(li)); mem_w32(a[1] + 24, d[0]); mem_w8(a[1] + 31, 0);
            LOG("OpenDevice('%s',%u)\n", buf, d[0]); d[0] = 0; break; }
        case 450: break;
        case 456: case 462: { // DoIO / SendIO
            if (verbose > 1) LOG("%s dev=%06x cmd=%u len=%u data=%06x off=%u\n", lvo == 456 ? "DoIO" : "SendIO", mem_r32(a[1]+20), mem_r16(a[1]+28), mem_r32(a[1]+36), mem_r32(a[1]+40), mem_r32(a[1]+44));
            uint64_t dur = dev_cmd(a[1]);
            if (lvo == 462) { if (dur) pio[npio++] = (pio_t){a[1], frame_no + dur}; else put_msg(mem_r32(a[1] + 14), a[1]); }
            else if (dur) pio[npio++] = (pio_t){a[1], frame_no + dur};   // DoIO lungo: lo completiamo comunque subito per il chiamante
            if (lvo == 456 && dur) { for (int i = 0; i < npio; i++) if (pio[i].ior == a[1]) { pio[i].done_frame = frame_no + dur; } remove_msg(a[1]); }
            d[0] = (int8_t)mem_r8(a[1] + 31); break; }
        case 468: d[0] = io_pending(a[1]) ? 0 : a[1]; break;   // CheckIO
        case 474: if (io_pending(a[1])) { hle_blocking = 1; return; } hle_blocking = 0; remove_msg(a[1]); d[0] = (int8_t)mem_r8(a[1] + 31); break; // WaitIO
        case 480: if (io_pending(a[1])) { io_complete(a[1], (uint8_t)-2); if (a[1] == (uint32_t)cd_track_playing) { cd_track_playing = 0; extern void audio_cd_play(int,int); audio_cd_play(0,0);} } break;   // AbortIO
        case 498: { readstr(a[1], buf, sizeof buf); d[0] = 0; for (int i = 0; i < NLIBS; i++) if (!strcasecmp(buf, libnames[i])) d[0] = LIB_BASE(i);
            LOG("OpenResource('%s') = %06x\n", buf, d[0]); break; }
        case 558: case 564: case 570: break;
        case 576: d[0] = 1; break;
        case 624: case 630: memmove(chip + a[1], chip + a[0], d[0]); break;   // CopyMem
        case 636: case 642: break;
        case 648: d[0] = 0; break;
        case 654: { uint32_t r = mem_alloc(d[0] > 64 ? d[0] : 64, 0x10000); mem_w32(r + 14, a[0]); mem_w16(r + 18, d[0]); d[0] = r; break; }
        case 660: break;
        case 666: d[0] = mem_alloc(64, 0x10000); break;
        case 672: break;
        case 684: { uint32_t r = mem_alloc(d[0] + 8, d[1]); if (r) { mem_w32(r, d[0] + 8); d[0] = r + 8; } else d[0] = 0; break; }
        case 690: if (a[1]) mem_free(a[1] - 8, mem_r32(a[1] - 8)); break;
        default: goto unknown;
        } break;
    case L_DOS: switch (lvo) {
        case 30: { readstr(d[1], buf, sizeof buf); d[0] = 0;
            if (find_file(buf, path)) for (int i = 1; i < 64; i++) if (!files[i]) { files[i] = fopen(path, "rb"); snprintf(filepath[i], 1024, "%s", path); d[0] = i; break; }
            if (!strncmp(buf, "CdEngine", 8) || !strncmp(buf, "CdMain", 6) || !strncmp(buf, "CdEndpart", 9)) { hle_loading = 1; hle_loading_from = frame_no; }
            LOG("Open('%s') = %u\n", buf, d[0]); break; }
        case 36: if (d[1] < 64 && files[d[1]]) { fclose(files[d[1]]); files[d[1]] = 0; } d[0] = 1; break;
        case 42: { FILE *f = d[1] < 64 ? files[d[1]] : 0; uint32_t n = 0;
            if (f) { uint32_t dst = d[2], len = d[3];
                if (dst + len > CHIP_SIZE) len = dst < CHIP_SIZE ? CHIP_SIZE - dst : 0;
                n = fread(chip + dst, 1, len, f); }
            if (verbose > 1) LOG("Read(%u,%06x,%u) = %u\n", d[1], d[2], d[3], n);
            d[0] = f ? n : (uint32_t)-1; break; }
        case 48: d[0] = d[3]; break;
        case 54: case 60: d[0] = 0; break;
        case 66: { FILE *f = d[1] < 64 ? files[d[1]] : 0; if (!f) { d[0] = -1; break; }
            long old = ftell(f); int w = (int32_t)d[3] == -1 ? SEEK_SET : (int32_t)d[3] == 0 ? SEEK_CUR : SEEK_END;
            fseek(f, (int32_t)d[2], w); d[0] = old; break; }
        case 84: { readstr(d[1], buf, sizeof buf); d[0] = find_file(buf, path) ? 1 : 0; LOG("Lock('%s') = %u\n", buf, d[0]); break; }
        case 90: break;
        case 126: d[0] = 0; break;
        case 132: d[0] = 205; break;
        case 150: { readstr(d[1], buf, sizeof buf); d[0] = 0;
            if (find_file(buf, path)) d[0] = hle_loadseg_file(path, NULL);
            LOG("LoadSeg('%s') = %06x\n", buf, d[0] << 2); break; }
        case 156: break;
        case 198: if (block_frames(d[1])) return; break;   // Delay
        default: goto unknown;
        } break;
    case L_GFX: switch (lvo) {
        case 222: LOG("LoadView(%06x)\n", a[1]); break;
        case 228: { extern int blitter_busy_now(void); if (blitter_busy_now()) { hle_blocking = 1; return; } hle_blocking = 0; break; }   // WaitBlit
        case 270: if (block_frames(1)) return; break;       // WaitTOF
        case 402: if (block_frames(1)) return; break;       // WaitBOVP
        case 384: d[0] = beam_v; break;                     // VBeamPos
        case 456: case 462: break;                          // Own/DisownBlitter
        case 888: d[0] = 0x0F; break;                       // SetChipRev
        default: goto unknown;
        } break;
    case L_LOWLEVEL: switch (lvo) {
        case 30: d[0] = joy_state(d[0]); break;                   // ReadJoyPort
        case 36: { extern int hle_language; static const int lang[3] = { 2, 6, 3 };   // LANG_ENGLISH, LANG_ITALIAN, LANG_GERMAN
                   d[0] = getenv("LANG_SEL") ? atoi(getenv("LANG_SEL")) : lang[hle_language % 3]; break; }  // GetLanguageSelection
        case 48: d[0] = 0xFF; break;   // GetKey: nessun tasto
        case 72: d[0] = 0; LOG("SystemControlA\n"); break;
        case 108: vblank_ll[nvbll] = a[0]; vblank_ll_data[nvbll] = a[1]; d[0] = ++nvbll; LOG("AddVBlankInt(%06x)\n", a[0]); break;
        case 114: break;
        case 132: d[0] = 1; break;                                // SetJoyPortAttrsA
        default: goto unknown;
        } break;
    case L_NV: switch (lvo) {
        case 30: { // GetCopyNV(app, item, kill): copia dei dati salvati
            char app[64], item[64], fn[1400]; readstr(a[0], app, 64); readstr(a[1], item, 64);
            for (char *c = app; *c; c++) if (!isalnum((unsigned char)*c)) *c = '_';
            for (char *c = item; *c; c++) if (!isalnum((unsigned char)*c)) *c = '_';
            snprintf(fn, sizeof fn, "%s/%s_%s.nv", hle_savedir, app, item);
            FILE *f = fopen(fn, "rb"); d[0] = 0;
            if (f) { fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
                uint32_t m = mem_alloc(n + 8, 0x10000); if (m) { mem_w32(m, n + 8); if (fread(chip + m + 8, 1, n, f) == (size_t)n) d[0] = m + 8; } fclose(f); }
            LOG("GetCopyNV('%s','%s') = %06x\n", app, item, d[0]); break; }
        case 36: if (a[0]) mem_free(a[0] - 8, mem_r32(a[0] - 8)); break;   // FreeNVData
        case 42: { // StoreNV(app, item, data, length in decine di byte, kill)
            char app[64], item[64], fn[1400]; readstr(a[0], app, 64); readstr(a[1], item, 64);
            for (char *c = app; *c; c++) if (!isalnum((unsigned char)*c)) *c = '_';
            for (char *c = item; *c; c++) if (!isalnum((unsigned char)*c)) *c = '_';
            snprintf(fn, sizeof fn, "%s/%s_%s.nv", hle_savedir, app, item);
            FILE *f = fopen(fn, "wb"); uint32_t n = d[0] * 10;
            if (f) { if (a[2] + n <= CHIP_SIZE) fwrite(chip + a[2], 1, n, f); fclose(f); }
            LOG("StoreNV('%s','%s',%u)\n", app, item, n); d[0] = 0; break; }
        case 54: { uint32_t r = mem_alloc(8, 0x10000); mem_w32(r, 1024); mem_w32(r + 4, 1024); d[0] = r; break; }
        default: d[0] = 0; break;
        } break;
    case L_LOCALE: LOG("locale -%d d0=%x a0=%x a1=%x\n", lvo, d[0], a[0], a[1]); d[0] = 0; break;
    case L_INTUI: d[0] = 0; LOG("intuition -%d\n", lvo); break;
    default:
    unknown:
        if (lvo < 512 && !unknown_logged[lib][lvo]++) fprintf(stderr, "[hle] %s -%d non implementata (d0=%x d1=%x a0=%x a1=%x)\n", libnames[lib], lvo, d[0], d[1], a[0], a[1]);
        d[0] = 0;
    }
    ret_rts();
}

void hle_dispatch(void) {
    uint32_t pc = cpu.pc & 0xFFFFFF;
    if (pc >= STUB_BASE && pc < STUB_BASE + 0x100) {
        if (pc < STUB_INTCONT) {        // ingresso interrupt livello l (frame gia' sullo stack)
            intctx_t *c = &ictx[nictx++];
            c->level = (pc - STUB_BASE) / 8; c->kind = 0;
            c->save[0] = cpu.d[0]; c->save[1] = cpu.d[1]; c->save[2] = cpu.a[0]; c->save[3] = cpu.a[1]; c->save[4] = cpu.a[5]; c->save[5] = cpu.a[6];
            int_loop(c); return;
        }
        if (pc == STUB_INTCONT) { int_loop(&ictx[nictx - 1]); return; }
        if (pc == STUB_EXIT) { fprintf(stderr, "[hle] il programma e' uscito, d0=%d\n", cpu.d[0]); exit(0); }
        fprintf(stderr, "[hle] eccezione/crash: frame sr=%04x pc=%06x fmt=%04x\n", mem_r16(cpu.a[7]), mem_r32(cpu.a[7]+2), mem_r16(cpu.a[7]+6));
        exit(1);
    }
    for (int i = 0; i < NLIBS; i++) {
        uint32_t base = LIB_BASE(i);
        if (pc < base && pc >= base - 0x1000) { lib_call(i, base - pc); return; }
    }
    fprintf(stderr, "[hle] PC sconosciuto %06x\n", pc); exit(1);
}

void hle_init(const char *dir) {
    snprintf(datadir, sizeof datadir, "%s", dir);
    if (!hle_savedir[0]) snprintf(hle_savedir, sizeof hle_savedir, "%s", dir);
    for (int t = 2; t < 100; t++) { char tp[1200]; snprintf(tp, sizeof tp, "%s/track%02d.bin", dir, t);
        FILE *tf = fopen(tp, "rb"); if (!tf) continue; fseek(tf, 0, SEEK_END); track_bytes[t] = (uint32_t)ftell(tf); fclose(tf); }
    { FILE *t = fopen("tracks.txt", "r"); unsigned n, b; while (t && fscanf(t, "%u %u", &n, &b) == 2) if (n < 100 && !track_bytes[n]) track_bytes[n] = b; if (t) fclose(t); }
    // stub e tabelle di salto: "bra.s *" cosi' l'interprete resta fermo sull'indirizzo
    for (uint32_t a = 0; a < 0x10000 + NLIBS * 0x2000; a += 2) { hle[a] = 0x60; hle[a+1] = 0xFE; }
    for (int i = 0; i < NLIBS; i++) { uint32_t b = LIB_BASE(i); memset(hle + (b - HLE_BASE), 0, 0x800); hw16(b + 20, 40); hw16(b + 22, 0); }
    // ExecBase
    uint32_t eb = EXECBASE;
    hw16(eb + 0x128, 0x0003);             // AttnFlags: 68010|68020
    hle[eb + 0x212 - HLE_BASE] = 50;      // VBlankFrequency
    hle[eb + 0x213 - HLE_BASE] = 50;
    // GfxBase: AGA, PAL
    uint32_t gb = LIB_BASE(L_GFX);
    hle[gb + 0xEC - HLE_BASE] = 0x0F; hw16(gb + 206, 4);
    // memoria libera: 0x1000..0x1F0000 (sotto c'e' la tabella vettori, sopra lo stack)
    freel[0] = (blk_t){0x1000, 0x1F0000 - 0x1000}; nfree = 1;
    mem_w32(4, eb);
    for (int v = 2; v < 64; v++) mem_w32(v * 4, STUB_CRASH);
    for (int l = 1; l <= 7; l++) mem_w32(0x60 + l * 4, STUB_INT(l));
    // processo CLI finto
    uint32_t proc = mem_alloc(0x200, 0x10000);
    mem_w8(proc + 8, 13); mem_w32(proc + 0xAC, 1);   // NT_PROCESS, pr_CLI != 0
    // copia su ExecBase->ThisTask (zona HLE)
    hle[eb + 0x114 - HLE_BASE] = proc >> 24; hle[eb + 0x115 - HLE_BASE] = proc >> 16; hle[eb + 0x116 - HLE_BASE] = proc >> 8; hle[eb + 0x117 - HLE_BASE] = proc;
    // carica FSCD
    char path[1024];
    if (!find_file("FSCD", path)) { fprintf(stderr, "FSCD non trovato in %s\n", dir); exit(1); }
    uint32_t entry; hle_loadseg_file(path, &entry);
    memset(&cpu, 0, sizeof cpu);
    cpu.ssp = 0x1FFFF0; cpu.sr = 0x0000; cpu.a[7] = 0x1F8000;
    cpu_push32(STUB_EXIT);
    cpu.a[0] = 0x1F8100; mem_w8(0x1F8100, '\n'); cpu.d[0] = 1;
    cpu.pc = entry;
    fprintf(stderr, "[hle] FSCD caricato, entry %06x\n", entry);
}

int cdmain_resident_pub(void) { return cdmain_resident(); }
// ---------------------------------------------------------------- salvataggi istantanei
#define SV(x) do { if (save) fwrite(&(x), sizeof(x), 1, f); else if (fread(&(x), sizeof(x), 1, f) != 1) ok = 0; } while (0)
#define SVP(x) do { extern int state_pos32; if (!save && state_pos32) { int32_t t; if (fread(&t, 4, 1, f) != 1) ok = 0; x = t; } else SV(x); } while (0)
int hle_state(FILE *f, int save) {
    int ok = 1;
    SV(hle); SV(freel); SV(nfree); SV(used); SV(nused);
    SV(servers); SV(nservers); SV(intvec); SV(vblank_ll); SV(vblank_ll_data); SV(nvbll); SV(ictx); SV(nictx); SV(disable_cnt);
    SV(block_until); SV(blocking_on); SV(hle_blocking); SV(mq); SV(nmq); SV(pio); SV(npio); SV(cd_track_playing); SV(cd_track_start);
    SV(cd_wait_poll_frame); SV(cd_wait_port);
    for (int i = 0; i < 64; i++) {
        int open_ = files[i] != NULL; int64_t pos = files[i] ? ftell(files[i]) : 0;
        SV(open_); SVP(pos);
        if (save) { if (open_) fwrite(filepath[i], 1, 1024, f); }
        else {
            if (files[i]) { fclose(files[i]); files[i] = NULL; }
            if (open_) { if (fread(filepath[i], 1, 1024, f) != 1024) ok = 0; files[i] = fopen(filepath[i], "rb");
                if (!files[i]) { const char *b = filepath[i] + strlen(filepath[i]); while (b > filepath[i] && b[-1] != '/' && b[-1] != '\\') b--;
                    char nm[256], p2[1024]; snprintf(nm, sizeof nm, "%s", b); if (find_file(nm, p2)) { snprintf(filepath[i], 1024, "%s", p2); files[i] = fopen(p2, "rb"); } }
                if (files[i]) fseek(files[i], pos, SEEK_SET); }
        }
    }
    return ok;
}
