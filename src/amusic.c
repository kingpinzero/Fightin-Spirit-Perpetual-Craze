/* amusic.c - musiche Amiga (versione floppy) al posto delle tracce CD degli stage.
 * La replay originale del floppy (FightinSpirit_data/amiga/replay.bin, presa dai tuoi dischi dal setup)
 * gira su un secondo contesto Musashi con 1 MB di memoria tutta sua e quattro canali Paula separati:
 * il gioco non se ne accorge. play una volta per frame (50 Hz, come l'interrupt VBL del floppy);
 * i due interrupt del timer CIA-B (accensione del DMA e puntatori di loop) si eseguono subito dopo. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "m68k.h"

extern char hle_datadir[];
int amus_active;                 /* 1 mentre gira la CPU della musica: le callback di memoria vengono qui */
int amus_enabled;                /* opzione "Musica: Amiga" */
static int available = -1;       /* replay.bin presente */
static uint8_t *ram;             /* 1 MB */
#define RAM_MASK 0xFFFFF
#define BASE 0x2800
#define MODADDR 0x75800
#define SENTINEL 0x400
static uint8_t *ctx_game, *ctx_mus;
static int cur;                  /* lettera del modulo in esecuzione, 0 = fermo */
static int paused;

typedef struct { uint32_t lc, pt; uint16_t len, per, vol; int on, words, byte; double acc; int8_t c; } mch_t;
static mch_t ch[4];
static uint16_t mdmacon;

/* traccia CD -> modulo del floppy. Le tracce degli stage sono 6 + lettera (A..L), lo stage S e' la 24.
 * Sul floppy non ci sono gli stage J e K: K usa la musica di I (come lo sfondo), J quella di K. */
static int letter_for_track(int t)
{
    if (t >= 6 && t <= 17) { int l = 'A' + t - 6; if (l == 'J') return 'K'; if (l == 'K') return 'I'; return l; }
    if (t == 24) return 'S';
    return 0;
}

static void cw(uint32_t a, uint16_t v)
{
    int r = a & 0x1FE;
    if (r == 0x96) {
        uint16_t old = mdmacon;
        if (v & 0x8000) mdmacon |= v & 0x7FFF; else mdmacon &= ~v;
        for (int i = 0; i < 4; i++) {
            int now = (mdmacon >> i) & 1, was = (old >> i) & 1;
            if (now && !was) { ch[i].pt = ch[i].lc; ch[i].words = ch[i].len ? ch[i].len : 65536; ch[i].byte = 0; ch[i].acc = 0; ch[i].c = (int8_t)ram[ch[i].pt & RAM_MASK]; }
            ch[i].on = now;
        }
        return;
    }
    if (r >= 0xA0 && r < 0xE0) {
        mch_t *h = &ch[(r - 0xA0) >> 4];
        switch (r & 15) {
        case 0: h->lc = (h->lc & 0xFFFF) | ((uint32_t)v << 16); break;
        case 2: h->lc = (h->lc & 0xFFFF0000) | (v & 0xFFFE); break;
        case 4: h->len = v; break;
        case 6: h->per = v; break;
        case 8: h->vol = v > 64 ? 64 : v; break;
        }
    }
}
unsigned amus_r8(unsigned a) { a &= 0xFFFFFF; if (a <= RAM_MASK) return ram[a]; if (a == 0xBFDD00) return 1; return 0; }   /* CIA-B ICR: timer A scaduto */
unsigned amus_r16(unsigned a) { return amus_r8(a) << 8 | amus_r8(a + 1); }
unsigned amus_r32(unsigned a) { return amus_r16(a) << 16 | amus_r16(a + 2); }
void amus_w8(unsigned a, unsigned v) { a &= 0xFFFFFF; if (a <= RAM_MASK) ram[a] = (uint8_t)v; }
void amus_w16(unsigned a, unsigned v) { a &= 0xFFFFFF; if (a >= 0xDFF000 && a < 0xDFF200) { cw(a, (uint16_t)v); return; } amus_w8(a, v >> 8); amus_w8(a + 1, v); }
void amus_w32(unsigned a, unsigned v) { amus_w16(a, v >> 16); amus_w16(a + 2, v & 0xFFFF); }

static void enter(void) { m68k_get_context(ctx_game); m68k_set_context(ctx_mus); amus_active = 1; }
static void leave(void) { amus_active = 0; m68k_get_context(ctx_mus); m68k_set_context(ctx_game); }
static int run_until_sentinel(int chunks)
{
    for (int i = 0; i < chunks; i++) { if (m68k_get_reg(NULL, M68K_REG_PC) == SENTINEL) return 1; m68k_execute(200); }
    return m68k_get_reg(NULL, M68K_REG_PC) == SENTINEL;
}
static int call(uint32_t pc)
{
    m68k_set_reg(M68K_REG_SR, 0x2700);
    uint32_t sp = 0x7000 - 4; amus_w32(sp, SENTINEL);
    m68k_set_reg(M68K_REG_ISP, sp); m68k_set_reg(M68K_REG_SP, sp); m68k_set_reg(M68K_REG_PC, pc);
    return run_until_sentinel(2000);
}
static void irq(uint32_t pc)
{
    m68k_set_reg(M68K_REG_SR, 0x2700);
    uint32_t sp = 0x7000 - 8; amus_w16(sp, 0x2700); amus_w32(sp + 2, SENTINEL); amus_w16(sp + 6, 0x0078);
    m68k_set_reg(M68K_REG_ISP, sp); m68k_set_reg(M68K_REG_SP, sp); m68k_set_reg(M68K_REG_PC, pc);
    run_until_sentinel(200);
}

int amus_available(void)
{
    if (!hle_datadir[0]) return 0;
    if (available < 0) {
        char p[1300]; snprintf(p, sizeof p, "%s/amiga/replay.bin", hle_datadir);
        FILE *f = fopen(p, "rb"); available = f != NULL; if (f) fclose(f);
    }
    return available;
}
static long load(const char *name, uint32_t at, uint32_t max)
{
    char p[1300]; snprintf(p, sizeof p, "%s/amiga/%s", hle_datadir, name);
    FILE *f = fopen(p, "rb"); if (!f) return -1;
    long n = (long)fread(ram + at, 1, max, f); fclose(f); return n;
}
static void stop(void) { cur = 0; memset(ch, 0, sizeof ch); mdmacon = 0; }
static int start(int letter)
{
    if (!amus_available()) return 0;
    if (!ram) { ram = malloc(RAM_MASK + 1); ctx_game = malloc(m68k_context_size()); ctx_mus = malloc(m68k_context_size()); if (!ram || !ctx_game || !ctx_mus) return 0; }
    memset(ram, 0, RAM_MASK + 1);
    char name[16]; snprintf(name, sizeof name, "BM0%c.bin", letter);
    if (load("replay.bin", BASE, 0x10000) < 0x1800 || load(name, MODADDR, RAM_MASK + 1 - MODADDR) <= 0) { available = 0; return 0; }
    for (int v = 8; v < 0x400; v += 4) amus_w32(v, SENTINEL);   /* eccezioni impreviste: si torna subito */
    ram[SENTINEL] = 0x60; ram[SENTINEL + 1] = 0xFE;             /* bra.s * */
    memset(ch, 0, sizeof ch); mdmacon = 0;
    m68k_get_context(ctx_game);
    static int ctx_made; if (!ctx_made) { m68k_get_context(ctx_mus); ctx_made = 1; }
    m68k_set_context(ctx_mus); amus_active = 1;
    m68k_set_reg(M68K_REG_VBR, 0); m68k_set_irq(0);
    for (int r = 0; r < 8; r++) { m68k_set_reg(M68K_REG_D0 + r, 0); if (r < 7) m68k_set_reg(M68K_REG_A0 + r, 0); }
    m68k_set_reg(M68K_REG_A4, MODADDR); m68k_set_reg(M68K_REG_A6, 0xDFF000); m68k_set_reg(M68K_REG_D2, 1);
    int ok = call(BASE + 0x1196);
    if (getenv("AMUS")) fprintf(stderr, "[amus] init pc=%06x sr=%04x\n", m68k_get_reg(NULL, M68K_REG_PC), m68k_get_reg(NULL, M68K_REG_SR));
    leave();
    cur = ok ? letter : 0;
    return ok;
}
static void tick(void)
{
    enter();
    m68k_set_reg(M68K_REG_A6, 0xDFF000); m68k_set_reg(M68K_REG_D0, 0x40); m68k_set_reg(M68K_REG_D1, 1);
    int ok = call(BASE + 0x1352);
    for (int k = 0; ok && k < 2; k++) { uint32_t v = amus_r32(0x78); if (v > BASE && v < BASE + 0x10000) { amus_w32(0x78, SENTINEL); irq(v); } }
    /* BM0K (stage di Lorentz) finisce con un salto alla posizione -2, ma la replay scrive solo il byte basso: +2 fa 0x100
     * invece di 0 e il brano prosegue nel nulla (rumore, poi blocco). Se si esce dalla lista si torna all'inizio. */
    if (ok && amus_r16(BASE + 0x1522) == 0x5456) {
        uint32_t list = amus_r32(BASE + 0x16FE); unsigned pos = amus_r16(BASE + 0x1702), len = amus_r16(list - 4);
        if (len && pos >= len) { pos &= 0xFF; amus_w16(BASE + 0x1702, pos < len ? pos : 0); }
    }
    leave();
    if (!ok) stop();
}

/* ---- dal resto dell'emulatore */
static int want_track;           /* traccia CD richiesta dal gioco (0 = nessuna) */
/* il gioco chiede una traccia: 1 se la suona la musica Amiga (allora il CD resta muto) */
void amus_track(int track)
{
    want_track = track;
    if (!amus_enabled && getenv("AMUS") && amus_available()) amus_enabled = 1;
    int l = amus_enabled ? letter_for_track(track) : 0;
    if (!l) { stop(); return; }
    if (l == cur) return;            /* stessa musica (il gioco ripete la traccia finita): continua */
    if (!start(l)) stop();
    if (getenv("AMUS")) fprintf(stderr, "[amus] traccia %d -> BM0%c %s\n", track, l, cur ? "ok" : "FALLITO");
}
void amus_pause(int p) { paused = p; }
int amus_playing(void) { return cur != 0; }
/* cambio dell'opzione dal menu: passa subito da CD ad Amiga e viceversa */
void amus_set_enabled(int on)
{
    if (on && !amus_available()) on = 0;
    if (on == amus_enabled) return;
    amus_enabled = on;
    int t = want_track; amus_track(0); want_track = t;
    if (on && t) amus_track(t);
}
/* a fine frame */
void amus_frame(void) { if (cur && !paused) tick(); }
/* un campione a 44,1 kHz (valori Paula, come i canali del gioco) */
void amus_sample(int *l, int *r)
{
    *l = *r = 0;
    if (!cur || paused) return;
    const double cck = 3546895.0 / 44100.0;
    for (int i = 0; i < 4; i++) {
        mch_t *h = &ch[i]; if (!h->on) continue;
        int per = h->per < 124 ? 124 : h->per;
        h->acc += cck;
        while (h->acc >= per) {
            h->acc -= per;
            if (++h->byte == 2) { h->byte = 0; h->pt += 2; if (--h->words <= 0) { h->pt = h->lc; h->words = h->len ? h->len : 65536; } }
            h->c = (int8_t)ram[(h->pt + h->byte) & RAM_MASK];
        }
        int v = h->c * h->vol;
        if (i == 0 || i == 3) *l += v; else *r += v;
    }
}
/* salvataggi istantanei: si riparte dall'inizio della musica dello stage */
void amus_state_loaded(int track, int playing) { stop(); want_track = playing ? track : 0; if (playing) amus_track(track); }
