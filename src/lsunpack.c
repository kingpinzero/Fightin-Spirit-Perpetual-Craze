/* lsunpack.c - decompressore dei file Light Shock ([u32 dimensione][u32 compressa][dati], all'indietro).
 * Stessa logica di tools/unpack.py. Restituisce un buffer malloc() o NULL se i dati non tornano. */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef struct { const uint8_t *src; long a2, psz; uint32_t d6; int d7, bad; } lsbits_t;
static unsigned rw(lsbits_t *b) { b->a2 -= 2; if (b->a2 < 0) { if (b->a2 < -8) b->bad = 1; return 0; } return (unsigned)(b->src[b->a2] << 8 | b->src[b->a2 + 1]); }
static int gb(lsbits_t *b)
{
    if (--b->d7) { int c = b->d6 & 1; b->d6 >>= 1; return c; }
    b->d7 = 16; int c = b->d6 & 1; b->d6 >>= 1; b->d6 = (rw(b) << 16) | (b->d6 & 0xffff); return c;
}
static uint32_t rotr(uint32_t x, int r) { return r ? (x >> r) | (x << (32 - r)) : x; }
static uint32_t rotl(uint32_t x, int r) { return r ? (x << r) | (x >> (32 - r)) : x; }
static unsigned getn(lsbits_t *b, int n)
{
    unsigned v = b->d6 & ((1u << n) - 1); b->d6 >>= n; int k = b->d7 - n;
    if (k <= 0) { k += 16; int r = k & 31; b->d6 = rotr(b->d6, r); b->d6 = (b->d6 & 0xffff0000u) | rw(b); b->d6 = rotl(b->d6, r); }
    b->d7 = k & 0xffff; return v;
}
uint8_t *ls_unpack(const uint8_t *data, long avail, uint32_t *out_size)
{
    if (avail < 12) return NULL;
    uint32_t usz = (uint32_t)data[0] << 24 | data[1] << 16 | data[2] << 8 | data[3];
    uint32_t psz = (uint32_t)data[4] << 24 | data[5] << 16 | data[6] << 8 | data[7];
    if (psz < 8 || psz + 8 > (uint32_t)avail || usz < psz || usz > 4u << 20) return NULL;
    uint8_t *out = calloc(1, usz + 0x4400); if (!out) return NULL;
    lsbits_t b = { data + 8, psz, psz, 0, 0, 0 };
    long a1 = usz;
    int d0 = (int)rw(&b); b.a2 -= 4;
    b.d6 = (uint32_t)b.src[b.a2] << 24 | b.src[b.a2 + 1] << 16 | b.src[b.a2 + 2] << 8 | b.src[b.a2 + 3];
    int sh = (16 - d0) & 0xffff; b.d6 = (sh & 63) >= 32 ? 0 : b.d6 >> (sh & 63); b.d7 = d0;
    if (!b.d7) { free(out); return NULL; }
    while (a1 > 0 && !b.bad) {
        if (gb(&b)) { a1--; out[a1] = (uint8_t)getn(&b, 8); continue; }
        int d1, d4;
        if (!gb(&b)) { d1 = 1; d4 = 1; } else if (!gb(&b)) { d1 = 2; d4 = 3; } else if (!gb(&b)) { d1 = 4; d4 = 7; } else { d1 = 8; d4 = 0x17; }
        d4 += (int)getn(&b, d1);
        if (d4 == 0x16) {
            d4 = 14 + (int)(gb(&b) ? getn(&b, 5) : getn(&b, 14));
            if (d4 + 1 > a1) { b.bad = 1; break; }
            for (int i = 0; i <= d4; i++) { a1--; out[a1] = (uint8_t)getn(&b, 8); }
            continue;
        }
        if (d4 > 0x16) d4--;
        long off;
        if (gb(&b)) off = gb(&b) ? (long)getn(&b, 14) + 0x220 : (long)getn(&b, 5);
        else off = (long)getn(&b, 9) + 0x20;
        if (d4 + 1 > a1) { b.bad = 1; break; }
        long a3 = a1 + off; if (a3 > (long)usz + 0x4400) { b.bad = 1; break; }
        for (int i = 0; i <= d4; i++) { a1--; a3--; out[a1] = out[a3]; }
    }
    if (b.bad) { free(out); return NULL; }
    *out_size = usz; return out;
}
