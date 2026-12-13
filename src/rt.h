// Supporto per il codice C generato dal ricompilatore 68k->C
#pragma once
#include "machine.h"

#define D cpu.d
#define A cpu.a
typedef struct { uint32_t x, n, z, v, c; } cc_t;

static inline void cc_load(cc_t *c) { uint16_t s = cpu.sr; c->x = (s >> 4) & 1; c->n = (s >> 3) & 1; c->z = (s >> 2) & 1; c->v = (s >> 1) & 1; c->c = s & 1; }
static inline void cc_save(const cc_t *c) { cpu.sr = (cpu.sr & 0xFF00) | (c->x << 4) | (c->n << 3) | (c->z << 2) | (c->v << 1) | c->c; }
static inline uint16_t cc_sr(const cc_t *c) { return (cpu.sr & 0xFF00) | (c->x << 4) | (c->n << 3) | (c->z << 2) | (c->v << 1) | c->c; }

extern uint8_t wlog_on;
// percorso veloce per la RAM chip, il resto (custom, CIA, HLE) passa dalle funzioni generiche
static inline uint32_t RD8(uint32_t a) { a &= 0xFFFFFF; if (a < CHIP_SIZE) return chip[a]; return mem_r8(a); }
static inline uint32_t RD16(uint32_t a) { a &= 0xFFFFFF; if (a < CHIP_SIZE - 1) return (chip[a] << 8) | chip[a + 1]; return mem_r16(a); }
static inline uint32_t RD32(uint32_t a) { a &= 0xFFFFFF; if (a < CHIP_SIZE - 3) return ((uint32_t)chip[a] << 24) | (chip[a+1] << 16) | (chip[a+2] << 8) | chip[a+3]; return mem_r32(a); }
static inline void WR8(uint32_t a, uint32_t v) { a &= 0xFFFFFF; if (a < CHIP_SIZE && !wlog_on) { pagegen[a >> 8]++; chip[a] = v; return; } mem_w8(a, v); }
static inline void WR16(uint32_t a, uint32_t v) { a &= 0xFFFFFF; if (a < CHIP_SIZE - 1 && !wlog_on) { pagegen[a >> 8]++; chip[a] = v >> 8; chip[a+1] = v; return; } mem_w16(a, v); }
static inline void WR32(uint32_t a, uint32_t v) { a &= 0xFFFFFF; if (a < CHIP_SIZE - 3 && !wlog_on) { pagegen[a >> 8]++; chip[a] = v >> 24; chip[a+1] = v >> 16; chip[a+2] = v >> 8; chip[a+3] = v; return; } mem_w32(a, v); }

#define CPI 7     // cicli stimati per istruzione (68EC020 senza cache dati)
extern uint64_t stat_instr_recomp;
extern int recomp_stopped;
#define RET(pc_, k) do { cc_save(&cc); cpu.pc = (pc_); stat_instr_recomp += (k); return (k) * CPI; } while (0)
#define RETX(k)     do { stat_instr_recomp += (k); return (k) * CPI; } while (0)
#define EXC(vec, pc_, k) do { cc_save(&cc); cpu_exception((vec), (pc_)); RETX(k); } while (0)
#define EXC2(vec, pc_, ipc, k) do { cc_save(&cc); cpu_exception2((vec), (pc_), (ipc)); RETX(k); } while (0)
void cpu_exception2(int vec, uint32_t ret_pc, uint32_t instr_pc);
#define SUPER (cpu.sr & 0x2000)

static inline uint32_t SX8(uint32_t v) { return (uint32_t)(int32_t)(int8_t)v; }
static inline uint32_t SX16(uint32_t v) { return (uint32_t)(int32_t)(int16_t)v; }

#define MSK(s) ((s) == 1 ? 0xFFu : (s) == 2 ? 0xFFFFu : 0xFFFFFFFFu)
#define MSB(s) ((s) == 1 ? 0x80u : (s) == 2 ? 0x8000u : 0x80000000u)
#define BITS(s) ((s) * 8)

static inline void f_nz(cc_t *c, int s, uint32_t r) { r &= MSK(s); c->n = (r & MSB(s)) != 0; c->z = r == 0; }
static inline uint32_t f_logic(cc_t *c, int s, uint32_t r) { r &= MSK(s); c->n = (r & MSB(s)) != 0; c->z = r == 0; c->v = 0; c->c = 0; return r; }
static inline uint32_t op_add(cc_t *c, int s, uint32_t src, uint32_t dst) {
    uint32_t m = MSK(s), b = MSB(s); src &= m; dst &= m;
    uint64_t r64 = (uint64_t)src + dst; uint32_t r = r64 & m;
    c->c = c->x = r64 > m; c->v = ((~(src ^ dst)) & (src ^ r) & b) != 0; c->n = (r & b) != 0; c->z = r == 0; return r;
}
static inline uint32_t op_sub(cc_t *c, int s, uint32_t src, uint32_t dst) {
    uint32_t m = MSK(s), b = MSB(s); src &= m; dst &= m;
    uint32_t r = (dst - src) & m;
    c->c = c->x = src > dst; c->v = ((src ^ dst) & (r ^ dst) & b) != 0; c->n = (r & b) != 0; c->z = r == 0; return r;
}
static inline void op_cmp(cc_t *c, int s, uint32_t src, uint32_t dst) {
    uint32_t m = MSK(s), b = MSB(s); src &= m; dst &= m;
    uint32_t r = (dst - src) & m;
    c->c = src > dst; c->v = ((src ^ dst) & (r ^ dst) & b) != 0; c->n = (r & b) != 0; c->z = r == 0;
}
static inline uint32_t op_addx(cc_t *c, int s, uint32_t src, uint32_t dst) {
    uint32_t m = MSK(s), b = MSB(s); src &= m; dst &= m;
    uint64_t r64 = (uint64_t)src + dst + c->x; uint32_t r = r64 & m;
    c->c = c->x = r64 > m; c->v = ((~(src ^ dst)) & (src ^ r) & b) != 0; c->n = (r & b) != 0; if (r) c->z = 0; return r;
}
static inline uint32_t op_subx(cc_t *c, int s, uint32_t src, uint32_t dst) {
    uint32_t m = MSK(s), b = MSB(s); src &= m; dst &= m;
    uint64_t t = (uint64_t)src + c->x; uint32_t r = (dst - (uint32_t)t) & m;
    c->c = c->x = t > dst; c->v = ((src ^ dst) & (r ^ dst) & b) != 0; c->n = (r & b) != 0; if (r) c->z = 0; return r;
}
static inline uint32_t op_neg(cc_t *c, int s, uint32_t dst) { return op_sub(c, s, dst, 0); }
static inline uint32_t op_negx(cc_t *c, int s, uint32_t dst) { return op_subx(c, s, dst, 0); }

static inline int cond(const cc_t *c, int cc) {
    switch (cc) {
    case 0: return 1; case 1: return 0;
    case 2: return !c->c && !c->z; case 3: return c->c || c->z;
    case 4: return !c->c; case 5: return c->c;
    case 6: return !c->z; case 7: return c->z;
    case 8: return !c->v; case 9: return c->v;
    case 10: return !c->n; case 11: return c->n;
    case 12: return c->n == c->v; case 13: return c->n != c->v;
    case 14: return !c->z && c->n == c->v; default: return c->z || c->n != c->v;
    }
}

// shift/rotate: cnt gia' ridotto mod 64 per i registri
static inline uint32_t op_shift(cc_t *c, int s, int kind, int left, uint32_t v, int cnt) {
    uint32_t m = MSK(s), b = MSB(s); int bits = BITS(s); v &= m;
    if (kind == 0) { // ASx
        if (cnt == 0) { c->c = 0; c->v = 0; f_nz(c, s, v); return v; }
        if (left) {
            uint32_t r; int cc_;
            if (cnt >= bits) { r = 0; cc_ = cnt == bits ? v & 1 : 0; c->v = v != 0; }
            else { r = (v << cnt) & m; cc_ = (v >> (bits - cnt)) & 1;
                   uint32_t top = v >> (bits - cnt - 1); uint32_t all = (cnt + 1 >= 32) ? 0xFFFFFFFFu : ((1u << (cnt + 1)) - 1);
                   c->v = !(top == 0 || top == all); }
            c->c = c->x = cc_; f_nz(c, s, r); return r;
        } else {
            int neg = (v & b) != 0; uint32_t r; int cc_;
            if (cnt >= bits) { r = neg ? m : 0; cc_ = neg; }
            else { int32_t sv = (int32_t)(v << (32 - bits)) >> (32 - bits); r = (uint32_t)(sv >> cnt) & m; cc_ = (v >> (cnt - 1)) & 1; }
            c->c = c->x = cc_; c->v = 0; f_nz(c, s, r); return r;
        }
    }
    if (kind == 1) { // LSx
        c->v = 0;
        if (cnt == 0) { c->c = 0; f_nz(c, s, v); return v; }
        uint32_t r; int cc_;
        if (left) { if (cnt > bits) { r = 0; cc_ = 0; } else { cc_ = (v >> (bits - cnt)) & 1; r = cnt == bits ? 0 : (v << cnt) & m; } }
        else { if (cnt > bits) { r = 0; cc_ = 0; } else { cc_ = (v >> (cnt - 1)) & 1; r = cnt == bits ? 0 : v >> cnt; } }
        c->c = c->x = cc_; f_nz(c, s, r); return r;
    }
    if (kind == 2) { // ROXx
        c->v = 0; uint32_t x = c->x;
        for (int i = 0; i < cnt; i++) {
            if (left) { uint32_t o = (v & b) != 0; v = ((v << 1) | x) & m; x = o; }
            else { uint32_t o = v & 1; v = (v >> 1) | (x ? b : 0); x = o; }
        }
        c->x = x; c->c = x; f_nz(c, s, v); return v;
    }
    // ROx
    c->v = 0;
    if (cnt == 0) { c->c = 0; f_nz(c, s, v); return v; }
    int k = cnt % bits; uint32_t r = v;
    if (k) r = left ? ((v << k) | (v >> (bits - k))) & m : ((v >> k) | (v << (bits - k))) & m;
    c->c = left ? r & 1 : (r & b) != 0;
    f_nz(c, s, r); return r;
}

// bitfield (68020)
static inline uint64_t bf_getmem(uint32_t ea, int32_t off, int w, uint32_t *base) {
    uint32_t a = ea + (off >> 3); int bo = off & 7; *base = a;
    uint64_t v = 0; for (int i = 0; i < 5; i++) v = (v << 8) | mem_r8(a + i);
    return (v >> (40 - bo - w)) & ((1ull << w) - 1);
}
static inline void bf_putmem(uint32_t ea, int32_t off, int w, uint32_t val) {
    uint32_t a = ea + (off >> 3); int bo = off & 7;
    uint64_t v = 0; for (int i = 0; i < 5; i++) v = (v << 8) | mem_r8(a + i);
    uint64_t msk = ((1ull << w) - 1) << (40 - bo - w);
    v = (v & ~msk) | (((uint64_t)val << (40 - bo - w)) & msk);
    for (int i = 4; i >= 0; i--) { mem_w8(a + i, v & 0xFF); v >>= 8; }
}
static inline uint32_t rotl32(uint32_t v, int k) { k &= 31; return k ? (v << k) | (v >> (32 - k)) : v; }
static inline uint32_t bf_getreg(uint32_t r, int32_t off, int w) {
    uint32_t t = rotl32(r, off & 31); return w == 32 ? t : t >> (32 - w);
}
static inline uint32_t bf_putreg(uint32_t r, int32_t off, int w, uint32_t val) {
    uint32_t t = rotl32(r, off & 31);
    uint32_t msk = w == 32 ? 0xFFFFFFFFu : (((1u << w) - 1) << (32 - w));
    t = (t & ~msk) | ((w == 32 ? val : val << (32 - w)) & msk);
    return rotl32(t, 32 - (off & 31));
}

typedef int (*blockfn_t)(void);
typedef struct { uint32_t addr, len; uint64_t hash; blockfn_t fn; } block_t;
