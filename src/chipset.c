// Chipset AGA (Alice/Lisa) semplificato: copper, bitplane, sprite, blitter istantaneo, Paula minima, CIA
#include "machine.h"
#include <string.h>
#include <stdlib.h>

uint16_t custom[0x100];
static uint64_t total_lines;
double stereo_sep = 0.7; int led_filter_mode = 1;
int beam_v, beam_h;
uint32_t hle_joy_bits(int port);

#define REG(r) custom[(r) >> 1]
#define FBW 768          // pixel hires; copre x lores 0x58..0x1D8
#define FBH 288          // righe 0x1A..0x139
#define FB_X0 0x58
#define FB_Y0 0x1A
uint32_t fb[FBH][FBW];
/* widescreen sperimentale: righe dello scenario larghe WS_W pixel lores, lette dalla riga di 576 pixel in memoria */
#define WS_MAX 64
int ws_extra;                        /* pixel lores in piu' per lato (0 = spento) */
uint32_t wsfb[FBH][320 + 2 * WS_MAX];
uint8_t ws_ok[FBH];
static uint32_t palette[256];
static int diwhigh_valid;
static uint32_t bplpt[8], sprpt[8], cop1lc, cop2lc;
static uint16_t dmacon, intena, intreq, adkcon;
static int bzero_flag;

// ---------------------------------------------------------------- interrupt
int chipset_ipl(void) {
    if (!(intena & 0x4000)) return 0;
    uint16_t p = intena & intreq & 0x3FFF;
    if (!p) return 0;
    if (p & 0x2000) return 6;
    if (p & 0x1800) return 5;
    if (p & 0x0780) return 4;
    if (p & 0x0070) return 3;
    if (p & 0x0008) return 2;
    return 1;
}
static void set_intreq(uint16_t bits) { intreq |= bits; }

// ---------------------------------------------------------------- CIA
typedef struct { uint8_t pra, prb, ddra, ddrb, icr, icrmask, cra, crb, sdr;
                 uint16_t ta, tb, talatch, tblatch; uint32_t tod, todlatch; int todlatched, todstop; } cia_t;
static cia_t cia[2];   // 0 = CIA-A ($BFE001), 1 = CIA-B ($BFD000)
static double eclk_acc;
static int cd32_mode[2], cd32_shift[2];
static const int cd32_bits[9] = {23, 22, 21, 20, 19, 18, 17, -1, -2};
static void cia_int(int n, uint8_t bit) {
    cia[n].icr |= bit;
    if (cia[n].icrmask & bit) { cia[n].icr |= 0x80; set_intreq(n == 0 ? 0x0008 : 0x2000); }
}
static void cia_tick(int ticks) {
    for (int n = 0; n < 2; n++) {
        cia_t *c = &cia[n];
        int ua = 0;
        if (c->cra & 1) {
            int t = ticks;
            while (t > 0) { if (c->ta >= t) { c->ta -= t; t = 0; } else { t -= c->ta + 1; c->ta = c->talatch; ua++; cia_int(n, 1); if (c->cra & 8) { c->cra &= ~1; break; } } }
        }
        if (c->crb & 1) {
            int t = ((c->crb >> 5) & 3) == 2 ? ua : ticks;   // TB conta gli underflow di TA
            while (t > 0) { if (c->tb >= t) { c->tb -= t; t = 0; } else { t -= c->tb + 1; c->tb = c->tblatch; cia_int(n, 2); if (c->crb & 8) { c->crb &= ~1; break; } } }
        }
    }
}
uint8_t cia_r8(uint32_t a) {
    int n; if ((a & 0x1001) == 0x0001) n = 0; else if ((a & 0x2001) == 0x0000) n = 1; else return 0xFF;
    cia_t *c = &cia[n]; int r = (a >> 8) & 15;
    switch (r) {
    case 0: if (n == 0) { uint8_t v = 0xFC | (c->pra & c->ddra & 3);  // fuochi rilasciati (attivi bassi)
                uint32_t j1 = hle_joy_bits(1), j0 = hle_joy_bits(0);
                if (j1 & (1 << 22)) v &= ~0x80;
                if (j0 & (1 << 22)) v &= ~0x40;
                return v; }
            return (c->pra | ~c->ddra);
    case 1: return c->prb | ~c->ddrb;
    case 2: return c->ddra; case 3: return c->ddrb;
    case 4: return c->ta; case 5: return c->ta >> 8;
    case 6: return c->tb; case 7: return c->tb >> 8;
    case 8: { uint32_t t = c->todlatched ? c->todlatch : c->tod; c->todlatched = 0; return t; }
    case 9: { uint32_t t = c->todlatched ? c->todlatch : c->tod; return t >> 8; }
    case 10: c->todlatched = 1; c->todlatch = c->tod; return c->tod >> 16;
    case 12: return c->sdr;
    case 13: { uint8_t v = c->icr; c->icr = 0; return v; }
    case 14: return c->cra; case 15: return c->crb;
    }
    return 0;
}
void cia_w8(uint32_t a, uint8_t v) {
    int n; if ((a & 0x1001) == 0x0001) n = 0; else if ((a & 0x2001) == 0x0000) n = 1; else return;
    cia_t *c = &cia[n]; int r = (a >> 8) & 15;
    switch (r) {
    case 0: if (n == 0 && (c->ddra & 0x80) && !(c->pra & 0x80) && (v & 0x80) && cd32_mode[1]) cd32_shift[1]++;
            if (n == 0 && (c->ddra & 0x40) && !(c->pra & 0x40) && (v & 0x40) && cd32_mode[0]) cd32_shift[0]++;
            c->pra = v; break;
    case 1: c->prb = v; break;
    case 2: c->ddra = v; break; case 3: c->ddrb = v; break;
    case 4: c->talatch = (c->talatch & 0xFF00) | v; break;
    case 5: c->talatch = (c->talatch & 0xFF) | (v << 8); if (!(c->cra & 1) || (c->cra & 8)) { c->ta = c->talatch; if (c->cra & 8) c->cra |= 1; } break;
    case 6: c->tblatch = (c->tblatch & 0xFF00) | v; break;
    case 7: c->tblatch = (c->tblatch & 0xFF) | (v << 8); if (!(c->crb & 1) || (c->crb & 8)) { c->tb = c->tblatch; if (c->crb & 8) c->crb |= 1; } break;
    case 8: c->tod = (c->tod & 0xFFFF00) | v; break;
    case 9: c->tod = (c->tod & 0xFF00FF) | (v << 8); break;
    case 10: c->tod = (c->tod & 0x00FFFF) | (v << 16); break;
    case 12: c->sdr = v; break;
    case 13: if (v & 0x80) c->icrmask |= v & 0x7F; else c->icrmask &= ~v;
             if (c->icr & c->icrmask & 0x7F) { c->icr |= 0x80; set_intreq(n == 0 ? 0x0008 : 0x2000); } break;
    case 14: if (v & 0x10) c->ta = c->talatch; c->cra = v & ~0x10; break;
    case 15: if (v & 0x10) c->tb = c->tblatch; c->crb = v & ~0x10; break;
    }
}

// ---------------------------------------------------------------- blitter
static inline uint16_t minterm(uint8_t mt, uint16_t a, uint16_t b, uint16_t c) {
    uint16_t r = 0;
    if (mt & 0x01) r |= ~a & ~b & ~c; if (mt & 0x02) r |= ~a & ~b & c;
    if (mt & 0x04) r |= ~a & b & ~c;  if (mt & 0x08) r |= ~a & b & c;
    if (mt & 0x10) r |= a & ~b & ~c;  if (mt & 0x20) r |= a & ~b & c;
    if (mt & 0x40) r |= a & b & ~c;   if (mt & 0x80) r |= a & b & c;
    return r;
}
static uint32_t bltpt[4];   // A B C D
uint64_t stat_blits;
uint64_t stat_blit_cck_frame;
// color clock per parola secondo i canali USE (A=8 B=4 C=2 D=1), come la tabella dell'hardware
static const int blit_cyc[16] = {2,2,2,3,3,3,3,4,2,2,2,3,3,3,4,4};
extern uint64_t now_cck(void);
static uint64_t blit_end; static int blit_irq_pending;
static int blit_speed = -1;    // percentuale; 0 = blitter istantaneo
int blitter_busy_now(void) { return blit_speed && now_cck() < blit_end; }
static void blit_check_done(void) { if (blit_irq_pending && now_cck() >= blit_end) { blit_irq_pending = 0; set_intreq(0x0040); } }
static void do_blit(int h, int w) {
    if (blit_speed < 0) blit_speed = getenv("FS_BLITSPEED") ? atoi(getenv("FS_BLITSPEED")) : 100;
    { int ch = (REG(0x40) >> 8) & 15; int perw = (REG(0x42) & 1) ? 4 : blit_cyc[ch];
      uint64_t dur = (uint64_t)h * w * perw + 4;
      stat_blit_cck_frame += dur;
      if (blit_speed) { uint64_t now = now_cck(); uint64_t start = now > blit_end ? now : blit_end; blit_end = start + dur * 100 / blit_speed; } }
    uint16_t con0 = REG(0x40), con1 = REG(0x42);
    uint8_t mt = con0 & 0xFF;
    int16_t mod[4] = { (int16_t)REG(0x64), (int16_t)REG(0x62), (int16_t)REG(0x60), (int16_t)REG(0x66) };
    uint16_t afwm = REG(0x44), alwm = REG(0x46);
    uint16_t adat = REG(0x74), bdat = REG(0x72), cdat = REG(0x70);
    int zero = 1; stat_blits++;
    { extern uint32_t ww_lo, ww_hi; static int nb; extern uint32_t ww_from; if (ww_hi && frame_no >= ww_from && bltpt[3] >= ww_lo && bltpt[3] < ww_hi && nb < 40) { nb++; fprintf(stderr, "[wb] f%llu blit D=%06x A=%06x B=%06x con0=%04x con1=%04x %dx%d\n", (unsigned long long)frame_no, bltpt[3], bltpt[0], bltpt[1], REG(0x40), REG(0x42), w, h); } }
    if (con1 & 1) { // ------------------------------- line mode
        int ash = con0 >> 12, bsh = con1 >> 12;
        uint32_t cpt = bltpt[2] & 0x1FFFFE; int16_t apt = (int16_t)bltpt[0];
        int sign = (con1 & 0x40) != 0, onedot = 0, sing = (con1 & 2) != 0;
        for (int i = 0; i < h; i++) {
            uint16_t ahold = (adat & afwm) >> ash;
            if (sing && onedot) ahold = 0;
            onedot = 1;
            uint16_t bhold = ((bdat >> bsh) & 1) ? 0xFFFF : 0;
            bsh = (bsh - 1) & 15;
            uint16_t c = mem_r16(cpt);
            uint16_t d = minterm(mt, ahold, bhold, c);
            if (d) zero = 0;
            if (con0 & 0x100) mem_w16(cpt, d);
            if (con0 & 0x800) apt += sign ? (int16_t)REG(0x62) : (int16_t)REG(0x64);
            #define INCX() do { if (++ash == 16) { ash = 0; cpt += 2; } } while (0)
            #define DECX() do { if (ash-- == 0) { ash = 15; cpt -= 2; } } while (0)
            #define INCY() do { cpt += (int16_t)REG(0x60); onedot = 0; } while (0)
            #define DECY() do { cpt -= (int16_t)REG(0x60); onedot = 0; } while (0)
            if (!sign) { if (con1 & 0x10) { if (con1 & 8) DECY(); else INCY(); } else { if (con1 & 8) DECX(); else INCX(); } }
            if (con1 & 0x10) { if (con1 & 4) DECX(); else INCX(); } else { if (con1 & 4) DECY(); else INCY(); }
            sign = apt < 0;
            cpt &= 0x1FFFFE;
        }
        bltpt[0] = (bltpt[0] & 0xFFFF0000) | (uint16_t)apt; bltpt[2] = bltpt[3] = cpt;
        REG(0x40) = (con0 & 0x0FFF) | (ash << 12);
    } else {         // ------------------------------- area mode
        int ash = con0 >> 12, bsh = con1 >> 12, desc = (con1 & 2) != 0;
        int fill = (con1 & 0x18) != 0, efe = (con1 & 0x10) != 0;
        int step = desc ? -2 : 2;
        uint16_t preva = 0, prevb = 0;
        for (int y = 0; y < h; y++) {
            int carry = (con1 >> 2) & 1;
            for (int x = 0; x < w; x++) {
                if (con0 & 0x800) { adat = mem_r16(bltpt[0]); bltpt[0] += step; }
                if (con0 & 0x400) { bdat = mem_r16(bltpt[1]); bltpt[1] += step; }
                if (con0 & 0x200) { cdat = mem_r16(bltpt[2]); bltpt[2] += step; }
                uint16_t a = adat;
                if (x == 0) a &= afwm;
                if (x == w - 1) a &= alwm;
                uint16_t as, bs;
                if (!desc) { as = (((uint32_t)preva << 16) | a) >> ash; bs = (((uint32_t)prevb << 16) | bdat) >> bsh; }
                else { as = (((uint32_t)a << 16) | preva) >> (16 - ash); bs = (((uint32_t)bdat << 16) | prevb) >> (16 - bsh); }
                preva = a; prevb = bdat;
                uint16_t d = minterm(mt, as, bs, cdat);
                if (fill) {
                    uint16_t o = 0;
                    for (int i = 0; i < 16; i++) {
                        int bit = (d >> i) & 1;
                        if (efe) { if (bit) carry ^= 1; o |= carry << i; }
                        else { o |= (carry | bit) << i; if (bit) carry ^= 1; }
                    }
                    d = o;
                }
                if (d) zero = 0;
                if (con0 & 0x100) { mem_w16(bltpt[3], d); bltpt[3] += step; }
            }
            for (int ch = 0; ch < 4; ch++) if (con0 & (0x800 >> ch)) bltpt[ch] += desc ? -mod[ch] : mod[ch];
        }
        REG(0x74) = adat; REG(0x72) = bdat; REG(0x70) = cdat;
    }
    bzero_flag = zero;
    if (blit_speed) blit_irq_pending = 1; else set_intreq(0x0040);
}

// ---------------------------------------------------------------- Paula: DMA audio, interrupt e mixer stereo 44,1 kHz
typedef struct { uint32_t lc, pt; uint16_t len, per, vol; int active, words, byte; double acc; int8_t cur; } aud_t;
static aud_t aud[4];
static FILE *wavf; static double outacc; static uint32_t wav_samples;
int16_t abuf[8192]; int abuf_n;
double fx_gain = 1.6, cd_gain = 0.5;   // effetti Paula / musica CD (regolabili dal frontend)    // campioni del frame corrente (li preleva il frontend)
// ---- audio CD dalle tracce installate (trackNN.bin, 16 bit stereo LE, 2 s di pregap)
extern char hle_datadir[];
static FILE *cdf; static int cd_track, cd_left; static int cd_paused; static double cd_vol = 1.0, cd_vol_target = 1.0, cd_vol_step;
static int16_t cdbuf[4096]; static int cdbuf_n, cdbuf_pos;
static int cd_open(int t) {
    if (cdf) { fclose(cdf); cdf = 0; }
    char path[1200]; snprintf(path, sizeof path, "%s/track%02d.bin", hle_datadir, t);
    cdf = fopen(path, "rb"); if (!cdf) return 0;
    fseek(cdf, 150 * 2352, SEEK_SET); cdbuf_n = cdbuf_pos = 0; cd_track = t; return 1;
}
void amus_track(int track); void amus_pause(int p); int amus_playing(void); void amus_sample(int *l, int *r); void amus_frame(void); void amus_state_loaded(int track, int playing);
void audio_cd_play(int track, int n) {
    amus_track(track > 1 ? track : 0); amus_pause(0);
    if (track <= 1) { if (cdf) fclose(cdf); cdf = 0; return; }
    cd_left = n - 1; cd_paused = 0; cd_open(track);
}
void audio_cd_pause(int p) { cd_paused = p; amus_pause(p); }
void audio_cd_attenuate(int target, int cdframes) {
    cd_vol_target = target / 32767.0; if (cd_vol_target > 1) cd_vol_target = 1;
    double samples = cdframes > 0 ? cdframes * 588.0 : 1;
    cd_vol_step = (cd_vol_target - cd_vol) / samples;
    if (cdframes <= 0) cd_vol = cd_vol_target;
}
static void cd_sample(int *l, int *r) {
    if (amus_playing()) {   /* musica Amiga al posto del CD: il CD va avanti muto (tempi del gioco invariati) */
        int al, ar; amus_sample(&al, &ar);
        if (cdf && !cd_paused) { if (cdbuf_pos >= cdbuf_n) { cdbuf_n = (int)fread(cdbuf, 4, 1024, cdf); cdbuf_pos = 0; if (cdbuf_n <= 0) { if (cd_left > 0) { cd_left--; cd_open(cd_track + 1); } else { fclose(cdf); cdf = 0; } } } else cdbuf_pos++; }
        if (cd_vol != cd_vol_target) { cd_vol += cd_vol_step; if ((cd_vol_step > 0 && cd_vol > cd_vol_target) || (cd_vol_step < 0 && cd_vol < cd_vol_target)) cd_vol = cd_vol_target; }
        double a = (1 + stereo_sep) / 2, b = (1 - stereo_sep) / 2, g = 1.25 * 1.6 / 0.6 * cd_gain * cd_vol;
        *l = (int)((al * a + ar * b) * g); *r = (int)((ar * a + al * b) * g);
        return;
    }
    if (!cdf || cd_paused) return;
    if (cdbuf_pos >= cdbuf_n) {
        cdbuf_n = (int)fread(cdbuf, 4, 1024, cdf); cdbuf_pos = 0;
        if (cdbuf_n <= 0) { if (cd_left > 0) { cd_left--; cd_open(cd_track + 1); } else { fclose(cdf); cdf = 0; } return; }
    }
    if (cd_vol != cd_vol_target) { cd_vol += cd_vol_step; if ((cd_vol_step > 0 && cd_vol > cd_vol_target) || (cd_vol_step < 0 && cd_vol < cd_vol_target)) cd_vol = cd_vol_target; }
    *l = (int)(cdbuf[cdbuf_pos * 2] * cd_vol * cd_gain); *r = (int)(cdbuf[cdbuf_pos * 2 + 1] * cd_vol * cd_gain); cdbuf_pos++;
}
static void wav_open(void) {
    const char *w = getenv("WAV"); if (!w) return;
    wavf = fopen(w, "wb"); uint8_t hdr[44] = {0}; fwrite(hdr, 1, 44, wavf);
}
void wav_close(void) {
    if (!wavf) return;
    uint32_t data = wav_samples * 4; fseek(wavf, 0, SEEK_SET);
    uint8_t hd[44]; memcpy(hd, "RIFF", 4); uint32_t v = 36 + data; memcpy(hd + 4, &v, 4); memcpy(hd + 8, "WAVEfmt ", 8);
    v = 16; memcpy(hd + 16, &v, 4); uint16_t s16 = 1; memcpy(hd + 20, &s16, 2); s16 = 2; memcpy(hd + 22, &s16, 2);
    v = 44100; memcpy(hd + 24, &v, 4); v = 44100 * 4; memcpy(hd + 28, &v, 4); s16 = 4; memcpy(hd + 32, &s16, 2); s16 = 16; memcpy(hd + 34, &s16, 2);
    memcpy(hd + 36, "data", 4); memcpy(hd + 40, &data, 4); fwrite(hd, 1, 44, wavf); fclose(wavf); wavf = 0;
}
static void aud_step(aud_t *ch, int c, double cck) {
    int per = ch->per < 124 ? 124 : ch->per;
    ch->acc += cck;
    while (ch->acc >= per) {
        ch->acc -= per;
        if (++ch->byte == 2) { ch->byte = 0; ch->pt += 2;
            if (--ch->words <= 0) { ch->pt = ch->lc; ch->words = ch->len ? ch->len : 65536; set_intreq(0x80 << c); } }
        ch->cur = (int8_t)chip[(ch->pt + ch->byte) & (CHIP_SIZE - 1)];
    }
}
static void audio_line(void) {
    for (int c = 0; c < 4; c++) {
        aud_t *ch = &aud[c];
        int on = (dmacon & 0x200) && (dmacon & (1 << c));
        if (on && !ch->active) { ch->active = 1; ch->pt = ch->lc; ch->words = ch->len ? ch->len : 65536; ch->byte = 0; ch->acc = 0;
            ch->cur = (int8_t)chip[ch->pt & (CHIP_SIZE - 1)]; set_intreq(0x80 << c); }
        else if (!on) { ch->active = 0; ch->cur = 0; }
    }
    // 227 color clock per riga, campioni d'uscita a 44,1 kHz
    double cck_per_out = 3546895.0 / 44100.0;
    outacc += 44100.0 / (313.0 * 50.0);
    while (outacc >= 1) {
        outacc -= 1;
        for (int c = 0; c < 4; c++) if (aud[c].active) aud_step(&aud[c], c, cck_per_out);
        {
            int l = 0, r = 0;
            for (int c = 0; c < 4; c++) { int v = aud[c].active ? aud[c].cur * (aud[c].vol > 64 ? 64 : aud[c].vol) : 0; if (c == 0 || c == 3) l += v; else r += v; }
            int lo = 0, ro = 0;
            int cl = 0, cr = 0; cd_sample(&cl, &cr);
            { // separazione stereo regolabile (Paula: canali 0/3 a sinistra, 1/2 a destra)
              double a = (1 + stereo_sep) / 2, b = (1 - stereo_sep) / 2;
              double L = l * a + r * b, R = r * a + l * b;
              // filtro audio Amiga: passa-basso ~3,3 kHz acceso quando il LED di alimentazione e' acceso (CIA-A PRA bit 1 = 0)
              if (led_filter_mode && !(cia[0].pra & 2)) {
                  static const double b0 = 0.04249, b1 = 0.08498, b2 = 0.04249, a1 = -1.3420, a2 = 0.5120;
                  static double xl1, xl2, yl1, yl2, xr1, xr2, yr1, yr2;
                  double yl = b0 * L + b1 * xl1 + b2 * xl2 - a1 * yl1 - a2 * yl2; xl2 = xl1; xl1 = L; yl2 = yl1; yl1 = yl; L = yl;
                  double yr = b0 * R + b1 * xr1 + b2 * xr2 - a1 * yr1 - a2 * yr2; xr2 = xr1; xr1 = R; yr2 = yr1; yr1 = yr; R = yr;
              }
              lo = (int)(L * 1.25); ro = (int)(R * 1.25); }
            lo = (int)(lo * fx_gain) + cl; ro = (int)(ro * fx_gain) + cr;
            if (lo > 32767) lo = 32767; if (lo < -32768) lo = -32768; if (ro > 32767) ro = 32767; if (ro < -32768) ro = -32768;
            int16_t o[2] = { (int16_t)lo, (int16_t)ro };
            if (wavf) { fwrite(o, 2, 2, wavf); wav_samples++; }
            if (abuf_n < 4096) { abuf[abuf_n * 2] = o[0]; abuf[abuf_n * 2 + 1] = o[1]; abuf_n++; }
        }
    }
}

// ---------------------------------------------------------------- registri
void custom_w16(uint32_t reg, uint16_t v) {
    reg &= 0x1FE;
    switch (reg) {
    case 0x096: if (v & 0x8000) dmacon |= v & 0x7FFF; else dmacon &= ~v; dmacon &= 0x07FF; return;
    case 0x09A: if (v & 0x8000) intena |= v & 0x7FFF; else intena &= ~v; return;
    case 0x09C: if (v & 0x8000) intreq |= v & 0x7FFF; else intreq &= ~v; return;
    case 0x09E: if (v & 0x8000) adkcon |= v & 0x7FFF; else adkcon &= ~v; return;
    case 0x080: cop1lc = (cop1lc & 0xFFFF) | ((uint32_t)v << 16); break;
    case 0x082: cop1lc = (cop1lc & 0xFFFF0000) | (v & 0xFFFE); break;
    case 0x084: cop2lc = (cop2lc & 0xFFFF) | ((uint32_t)v << 16); break;
    case 0x086: cop2lc = (cop2lc & 0xFFFF0000) | (v & 0xFFFE); break;
    case 0x08E: case 0x090: diwhigh_valid = 0; break;
    case 0x1E4: diwhigh_valid = 1; break;
    case 0x034: if ((v & 0x2000) && !(v & 0x1000)) { if (!cd32_mode[1]) cd32_shift[1] = 0; cd32_mode[1] = 1; } else cd32_mode[1] = 0;
                if ((v & 0x0200) && !(v & 0x0100)) { if (!cd32_mode[0]) cd32_shift[0] = 0; cd32_mode[0] = 1; } else cd32_mode[0] = 0; break;
    case 0x058: { REG(reg) = v; int h = v >> 6, w = v & 63; do_blit(h ? h : 1024, w ? w : 64); return; }
    case 0x05A: REG(0x40) = (REG(0x40) & 0xFF00) | (v & 0xFF); return;
    case 0x05E: { REG(reg) = v; int h = REG(0x5C) & 0x7FFF, w = v & 0x7FF; do_blit(h ? h : 0x8000, w ? w : 0x800); return; }
    default:
        if (reg >= 0x0E0 && reg < 0x100) { int p = (reg - 0xE0) >> 2;
            if (reg & 2) bplpt[p] = (bplpt[p] & 0xFFFF0000) | (v & 0xFFFE); else bplpt[p] = (bplpt[p] & 0xFFFF) | ((uint32_t)v << 16); }
        else if (reg >= 0x120 && reg < 0x140) { int s = (reg - 0x120) >> 2;
            if (reg & 2) sprpt[s] = (sprpt[s] & 0xFFFF0000) | (v & 0xFFFE); else sprpt[s] = (sprpt[s] & 0xFFFF) | ((uint32_t)v << 16); }
        else if (reg >= 0x050 && reg < 0x058) { int ch = (reg - 0x48) >> 2;  // 0x48 C, 0x4C B, 0x50 A, 0x54 D
            if (reg & 2) bltpt[ch == 2 ? 0 : 3] = (bltpt[ch == 2 ? 0 : 3] & 0xFFFF0000) | (v & 0xFFFE);
            else bltpt[ch == 2 ? 0 : 3] = (bltpt[ch == 2 ? 0 : 3] & 0xFFFF) | ((uint32_t)v << 16); }
        else if (reg >= 0x048 && reg < 0x050) { int i = reg < 0x4C ? 2 : 1;
            if (reg & 2) bltpt[i] = (bltpt[i] & 0xFFFF0000) | (v & 0xFFFE); else bltpt[i] = (bltpt[i] & 0xFFFF) | ((uint32_t)v << 16); }
        else if (reg >= 0x180 && reg < 0x1C0) {
            int idx = ((REG(0x106) >> 13) << 5) | ((reg - 0x180) >> 1);
            uint32_t c = palette[idx];
            int r = (v >> 8) & 15, g = (v >> 4) & 15, b = v & 15;
            if (REG(0x106) & 0x200) c = (c & 0xF0F0F0) | (r << 16) | (g << 8) | b;
            else c = (r << 20) | (r << 16) | (g << 12) | (g << 8) | (b << 4) | b;
            palette[idx] = c;
        }
        else if (reg >= 0x0A0 && reg < 0x0E0) { int c = (reg - 0xA0) >> 4; int r = reg & 15;
            if (r == 0) aud[c].lc = (aud[c].lc & 0xFFFF) | ((uint32_t)v << 16);
            else if (r == 2) aud[c].lc = (aud[c].lc & 0xFFFF0000) | (v & 0xFFFE);
            else if (r == 4) aud[c].len = v; else if (r == 6) aud[c].per = v; else if (r == 8) aud[c].vol = v; }
    }
    REG(reg) = v;
    if (reg == 0x088) { extern void copper_jump(uint32_t); copper_jump(cop1lc); }
    if (reg == 0x08A) { extern void copper_jump(uint32_t); copper_jump(cop2lc); }
}

uint16_t custom_r16(uint32_t reg) {
    reg &= 0x1FE;
    switch (reg) {
    case 0x002: blit_check_done(); return dmacon | (bzero_flag ? 0x2000 : 0) | (blitter_busy_now() ? 0x4000 : 0);
    case 0x004: return 0x2200 | ((beam_v >> 8) & 7) | ((frame_no & 1) ? 0x8000 : 0);   // Alice PAL
    case 0x006: return ((beam_v & 0xFF) << 8) | (beam_h & 0xFF);
    case 0x00A: case 0x00C: {
        uint32_t j = hle_joy_bits(reg == 0x00A ? 0 : 1);
        int up = (j >> 3) & 1, down = (j >> 2) & 1, left = (j >> 1) & 1, right = j & 1;
        uint16_t v = 0;
        if (right) v |= 2; if (left) v |= 0x200;
        if (down ^ right) v |= 1; if (up ^ left) v |= 0x100;
        return v; }
    case 0x010: return adkcon;
    case 0x016: { uint16_t v = 0xFF00; uint32_t j1 = hle_joy_bits(1), j0 = hle_joy_bits(0);
        if (cd32_mode[1]) { int k = cd32_shift[1] < 9 ? cd32_bits[cd32_shift[1]] : -1;
            if (k >= 0 && (j1 & (1u << k))) v &= ~0x4000; else if (k == -2) v &= ~0x4000; }
        else if (j1 & (1 << 23)) v &= ~0x4000;
        if (cd32_mode[0]) { int k = cd32_shift[0] < 9 ? cd32_bits[cd32_shift[0]] : -1;
            if (k >= 0 && (j0 & (1u << k))) v &= ~0x0400; else if (k == -2) v &= ~0x0400; }
        else if (j0 & (1 << 23)) v &= ~0x0400;
        return v; }
    case 0x018: return 0x3000;
    case 0x01C: return intena;
    case 0x01E: blit_check_done(); return intreq;
    case 0x07C: return 0x00F8;   // Lisa
    }
    return 0xFFFF;
}

// ---------------------------------------------------------------- copper
static uint32_t cop_pc; static int cop_stopped, cop_waiting; static uint16_t cop_ir1, cop_ir2;
static int cop_h;          // posizione orizzontale del copper (color clock) nella riga corrente
#define LINE_END 0xE2
void copper_jump(uint32_t a) { cop_pc = a; cop_stopped = 0; cop_waiting = 0; }
static int cop_cmp(int v, int h, uint16_t ir1, uint16_t ir2) {
    int vp = ir1 >> 8, hp = ir1 & 0xFE, vm = ((ir2 >> 8) & 0x7F) | 0x80, hm = ir2 & 0xFE;
    int bv = v & 0xFF & vm, bh = h & hm;
    vp &= vm; hp &= hm;
    if (bv > vp) return 1;
    if (bv == vp && bh >= hp) return 1;
    return 0;
}
extern int blitter_busy_now(void);
static void copper_newline(void) { cop_h = cop_h > LINE_END ? cop_h - (LINE_END + 1) : 0; }
// esegue il copper fino alla posizione orizzontale hlimit della riga v
static void copper_run(int v, int hlimit) {
    if (!(dmacon & 0x200) || !(dmacon & 0x80) || cop_stopped) return;
    for (int n = 0; n < 4000; n++) {
        if (cop_waiting) {
            if (cop_h > LINE_END) return;                       // il confronto avverra' sulla riga successiva
            if (!(cop_ir2 & 0x8000) && blitter_busy_now()) { cop_h = hlimit; return; }   // BFD = 0: aspetta anche il blitter
            if (!cop_cmp(v, cop_h, cop_ir1, cop_ir2)) {
                int hp = cop_ir1 & 0xFE;
                if (cop_cmp(v, hp, cop_ir1, cop_ir2) && hp <= hlimit) cop_h = hp;   // si sblocca piu' avanti in questa riga
                else { if (cop_h < hlimit) cop_h = hlimit; return; }
            }
            cop_waiting = 0;
            cop_h += 2;   // risveglio dopo una WAIT: il copper riparte qualche ciclo dopo (idioma $FFDF: la WAIT seguente cade sulla riga 256)
        }
        if (cop_h > hlimit) return;
        uint16_t ir1 = mem_r16(cop_pc), ir2 = mem_r16(cop_pc + 2);
        cop_pc += 4; cop_h += 4;
        if (!(ir1 & 1)) {
            uint16_t r = ir1 & 0x1FE;
            if (r < 0x40) { cop_stopped = 1; return; }
            custom_w16(r, ir2);
        } else if (!(ir2 & 1)) {
            cop_ir1 = ir1; cop_ir2 = ir2; cop_waiting = 1;
        } else {
            if (cop_h <= LINE_END && cop_cmp(v, cop_h, ir1, ir2)) cop_pc += 4;
        }
    }
}

// ---------------------------------------------------------------- display
static int spr_state[8];        // 0 = da leggere pos/ctl, 1 = attesa, 2 = dati, 3 = finito
static uint16_t spr_pos[8], spr_ctl[8];
static uint64_t spr_data[8], spr_datb[8];   // fino a 64 pixel
static void sprite_dma(int v) {
    if (!(dmacon & 0x200) || !(dmacon & 0x20)) return;
    int fm = (REG(0x1FC) >> 2) & 3, words = fm == 0 ? 1 : fm == 3 ? 4 : 2;
    for (int s = 0; s < 8; s++) {
        if (v == 0x19) spr_state[s] = 0;
        if (v < 0x19) continue;
        if (spr_state[s] == 0) {
            spr_pos[s] = mem_r16(sprpt[s]); spr_ctl[s] = mem_r16(sprpt[s] + words * 2);
            sprpt[s] += words * 4;
            spr_state[s] = (spr_pos[s] || spr_ctl[s]) ? 1 : 3;
            continue;
        }
        int vs = (spr_pos[s] >> 8) | ((spr_ctl[s] & 4) << 6), ve = (spr_ctl[s] >> 8) | ((spr_ctl[s] & 2) << 7);
        if (spr_state[s] == 1 && v == vs) spr_state[s] = 2;
        if (spr_state[s] == 2) {
            if (v >= ve) { spr_state[s] = 0; spr_data[s] = spr_datb[s] = 0;
                spr_pos[s] = mem_r16(sprpt[s]); spr_ctl[s] = mem_r16(sprpt[s] + words * 2); sprpt[s] += words * 4;
                spr_state[s] = (spr_pos[s] || spr_ctl[s]) ? 1 : 3;
                int nvs = (spr_pos[s] >> 8) | ((spr_ctl[s] & 4) << 6);
                if (spr_state[s] == 1 && v == nvs) spr_state[s] = 2; else continue;
            }
            uint64_t a = 0, b = 0;
            for (int i = 0; i < words; i++) a = (a << 16) | mem_r16(sprpt[s] + i * 2);
            for (int i = 0; i < words; i++) b = (b << 16) | mem_r16(sprpt[s] + words * 2 + i * 2);
            spr_data[s] = a; spr_datb[s] = b; sprpt[s] += words * 4;
        }
    }
}

static uint8_t linebuf[FBW + 64];   // indici colore per pixel hires
static uint8_t spbuf[FBW + 64];      // colore sprite (0 = trasparente)
static uint8_t sppair[FBW + 64];
uint64_t stat_lines_drawn;
static int norender = -1;
static void render_line(int v) {
    if (norender < 0) norender = getenv("NORENDER") != 0; if (norender) return;
    if (v < FB_Y0 || v >= FB_Y0 + FBH) return;
    uint32_t *out = fb[v - FB_Y0];
    uint16_t con0 = REG(0x100), con1 = REG(0x102), con2 = REG(0x104), con3 = REG(0x106), con4 = REG(0x10C);
    int hstart, hstop, vstart, vstop;
    uint16_t ds = REG(0x08E), de = REG(0x090), dh = REG(0x1E4);
    if (diwhigh_valid) {
        vstart = (ds >> 8) | ((dh & 7) << 8); vstop = (de >> 8) | (((dh >> 8) & 7) << 8);
        hstart = (ds & 0xFF) | ((dh & 0x20) << 3); hstop = (de & 0xFF) | ((dh & 0x2000) >> 5);
    } else {
        vstart = ds >> 8; vstop = (de >> 8) | (((de >> 15) & 1) ? 0 : 0x100);
        hstart = ds & 0xFF; hstop = (de & 0xFF) | 0x100;
    }
    uint32_t col0 = (con3 & 0x20) ? 0 : palette[0];
    for (int x = 0; x < FBW; x++) out[x] = col0;
    memset(linebuf, 0, sizeof linebuf);
    int planes = ((con0 >> 12) & 7) | ((con0 >> 1) & 8); if (planes > 8) planes = 8;
    int hires = (con0 >> 15) & 1, shres = (con0 >> 6) & 1;
    int pxw = shres ? 1 : hires ? 1 : 2;   // larghezza pixel in unita' hires (shres disegnato 1:1 a meta')
    int bpldma = (dmacon & 0x200) && (dmacon & 0x100) && v >= vstart && v < vstop && planes > 0;
    { static int ld = -2; if (ld == -2) ld = getenv("LINEDBG") ? atoi(getenv("LINEDBG")) : -1; if (ld >= 0 && frame_no == (uint64_t)ld && v > 245 && v < 270) fprintf(stderr, "L%d con0=%04x vs=%x ve=%x dma=%d cop_pc=%06x\n", v, con0, vstart, vstop, bpldma, cop_pc); }
    uint32_t pt0[8] = {0};
    if (bpldma) {
        stat_lines_drawn++;
        int fm = REG(0x1FC) & 3, mult = fm == 0 ? 1 : fm == 3 ? 4 : 2;
        int ddfs = REG(0x092) & 0xFC, ddfe = REG(0x094) & 0xFC;
        int res = shres ? 4 : hires ? 2 : 1;
        int block = 8 * mult / res; if (block < 4) block = 4 * mult / (res > 2 ? 2 : 1);
        int nb = ddfe >= ddfs ? (ddfe - ddfs + block - 1) / block + 1 : 1;
        int pixels = nb * block * 2 * res;           // pixel nella risoluzione corrente
        int words = pixels / 16;
        words = (words + mult - 1) / mult * mult;
        int delay1 = (con1 & 15) | (((con1 >> 10) & 3) << 4), delay2 = ((con1 >> 4) & 15) | (((con1 >> 14) & 3) << 4);
        int startx = ddfs * 2 + 17;                  // in pixel lores
        for (int p = 0; p < 8; p++) pt0[p] = bplpt[p];
        uint8_t pix[8][2048 + 128];
        for (int p = 0; p < planes; p++) {
            int dly = (p & 1) ? delay2 : delay1;      // piani pari (1,3,5,7 in HRM) = PF1
            int maskdly = dly * res;                   // ritardo in pixel della risoluzione corrente
            memset(pix[p], 0, sizeof pix[p]);
            for (int w = 0; w < words; w++) {
                uint16_t d = mem_r16(bplpt[p] + w * 2);
                for (int b = 0; b < 16; b++) { int x = w * 16 + b + maskdly; if (x < 2048 + 128) pix[p][x] = (d >> (15 - b)) & 1; }
            }
            bplpt[p] += words * 2 + (int16_t)REG((p & 1) ? 0x10A : 0x108);
        }
        int ham = (con0 & 0x800) != 0, dpf = (con0 & 0x400) != 0;
        int ehb = planes == 6 && !ham && !dpf && !(con2 & 0x200);
        uint32_t hamcol = palette[0];
        static const int pf2of_tab[8] = {0, 2, 4, 8, 16, 32, 64, 128};
        int pf2of = pf2of_tab[(con3 >> 10) & 7];
        uint8_t bplam = con4 >> 8;
        int npx = pixels + 64 * res;
        for (int i = 0; i < npx; i++) {
            // posizione in unita' hires
            int hx = (startx - FB_X0) * 2 + i * 2 / res;
            if (shres && (i & 1)) continue;
            int lx = startx + i / res;                // in lores
            if (lx < hstart || lx >= hstop) continue;
            if (hx < 0 || hx >= FBW) continue;
            uint32_t col;
            if (ham) {
                int idx = 0; for (int p = 0; p < planes; p++) idx |= pix[p][i] << p;
                if (planes == 8) {
                    int ctl = idx & 3, val = idx >> 2;
                    if (ctl == 0) hamcol = palette[val ^ (bplam >> 2) & 63];
                    else if (ctl == 1) hamcol = (hamcol & 0xFFFF03) | ((val << 2) & 0xFC) | (hamcol & 0x03);
                    else if (ctl == 2) hamcol = (hamcol & 0x03FFFF) | ((uint32_t)(val << 2) << 16);
                    else hamcol = (hamcol & 0xFF03FF) | ((uint32_t)(val << 2) << 8);
                    hamcol = (hamcol & ~0xFCFCFC) | (hamcol & 0xFCFCFC);
                } else {
                    int ctl = (idx >> 4) & 3, val = idx & 15;
                    if (ctl == 0) hamcol = palette[val];
                    else if (ctl == 1) hamcol = (hamcol & 0xFFFF00) | (val * 0x11);
                    else if (ctl == 2) hamcol = (hamcol & 0x00FFFF) | ((uint32_t)(val * 0x11) << 16);
                    else hamcol = (hamcol & 0xFF00FF) | ((uint32_t)(val * 0x11) << 8);
                }
                col = hamcol; linebuf[hx] = 1;
            } else if (dpf) {
                int i1 = 0, i2 = 0;
                for (int p = 0; p < planes; p += 2) i1 |= pix[p][i] << (p / 2);
                for (int p = 1; p < planes; p += 2) i2 |= pix[p][i] << (p / 2);
                int pf2pri = (con2 >> 6) & 1;
                int useidx = -1;
                if (pf2pri) { if (i2) useidx = i2 + pf2of; else if (i1) useidx = i1; }
                else { if (i1) useidx = i1; else if (i2) useidx = i2 + pf2of; }
                if (useidx < 0) continue;
                col = palette[(useidx ^ bplam) & 255]; linebuf[hx] = i1 ? 1 : 2;
            } else {
                int idx = 0; for (int p = 0; p < planes; p++) idx |= pix[p][i] << p;
                if (ehb && (idx & 32)) col = (palette[(idx ^ bplam) & 31] >> 1) & 0x7F7F7F;   // Extra Half-Brite
                else col = palette[(idx ^ bplam) & 255];
                linebuf[hx] = idx ? 1 : 0;
                if (!idx) col = palette[bplam & 255];
            }
            out[hx] = col; if (pxw == 2 && hx + 1 < FBW) { out[hx + 1] = col; linebuf[hx + 1] = linebuf[hx]; }
        }
    }
    ws_ok[v - FB_Y0] = 0;
    if (ws_extra && bpldma && planes == 6 && !hires && !shres && !(con0 & 0xC00) && ((pt0[0] % 432) >= 24 && (pt0[0] % 432) < 24 + 72) && pt0[1] == pt0[0] + 72) {
        /* scenario del combattimento: 6 piani interleaved, riga di 72 byte per piano (576 pixel) */
        int camb = (int)(pt0[0] % 432) - 24;                         // byte dal bordo sinistro dello scenario
        int dly = (con1 & 15) | (((con1 >> 10) & 3) << 4);
        int ddfs = REG(0x092) & 0xFC, startx = ddfs * 2 + 17;
        int W = ws_extra, n = 320 + 2 * W;
        int a0 = camb * 8 + (hstart - startx) - dly - W;              // pixel della riga corrispondente al primo della finestra larga
        if (a0 < 0) a0 = 0; if (a0 + n > 576) a0 = 576 - n;           // contro i bordi la finestra si sposta verso l'interno
        int shift = a0 - (camb * 8 + (hstart - startx) - dly - W);
        uint8_t bplam = con4 >> 8; int ehb2 = !(con2 & 0x200);
        uint32_t base = pt0[0] - camb;
        for (int x = 0; x < n; x++) {
            int a = a0 + x, idx = 0;
            for (int p = 0; p < 6; p++) { uint8_t b = chip[(base + p * 72 + (a >> 3)) & (CHIP_SIZE - 1)]; idx |= ((b >> (7 - (a & 7))) & 1) << p; }
            uint32_t col = ehb2 && (idx & 32) ? (palette[(idx ^ bplam) & 31] >> 1) & 0x7F7F7F : palette[(idx ^ bplam) & 255];
            wsfb[v - FB_Y0][x] = col;
        }
        ws_ok[v - FB_Y0] = shift ? 2 : 1;   /* 1: il centro si prende dall'immagine normale, con gli sprite */
    }
    // sprite
    if ((dmacon & 0x220) == 0x220) {
        memset(spbuf, 0, sizeof spbuf);
        int fm = (REG(0x1FC) >> 2) & 3, sw = fm == 0 ? 16 : fm == 3 ? 64 : 32;
        int spres = (con3 >> 6) & 3, spw = spres == 2 || spres == 3 ? 1 : 2;
        int esprm = (con4 >> 4) & 15, osprm = con4 & 15;
        for (int s = 7; s >= 0; s--) {
            if (spr_state[s] != 2) continue;
            int attached = (s & 1) && (spr_ctl[s] & 0x80);
            if (!(s & 1) && (spr_ctl[s + 1] & 0x80) && spr_state[s + 1] == 2) continue;  // disegnato con la coppia
            int hs = ((spr_pos[s] & 0xFF) << 1) | (spr_ctl[s] & 1);
            for (int i = 0; i < sw; i++) {
                int sh = sw - 1 - i;
                int c = ((spr_data[s] >> sh) & 1) | (((spr_datb[s] >> sh) & 1) << 1);
                int color;
                if (attached) {
                    int c0 = ((spr_data[s-1] >> sh) & 1) | (((spr_datb[s-1] >> sh) & 1) << 1);
                    int c4 = c0 | (c << 2); if (!c4) continue;
                    color = (osprm << 4) + c4;
                } else {
                    if (!c) continue;
                    color = (((s & 1) ? osprm : esprm) << 4) + (s >> 1) * 4 + c;
                }
                int hx = (hs - FB_X0) * 2 + i * spw;
                for (int k = 0; k < spw; k++) if (hx + k >= 0 && hx + k < FBW && !spbuf[hx + k]) { spbuf[hx + k] = color; sppair[hx + k] = s >> 1; }
            }
        }
        int pf1p = con2 & 7, pf2p = (con2 >> 3) & 7;
        for (int x = 0; x < FBW; x++) if (spbuf[x]) {
            int pf = linebuf[x];
            int pri = pf == 1 ? pf1p : pf == 2 ? pf2p : 0;
            if (pf && sppair[x] >= pri) continue;
            out[x] = palette[spbuf[x]];
        }
    }
}

// ---------------------------------------------------------------- riga / frame
static int lines_since_cia;
void chipset_line(int line) {
    extern uint64_t line_cck_base;
    line_cck_base = total_lines++ * 227;
    blit_check_done();
    beam_v = line; beam_h = 0;
    copper_newline();
    if (line == 0) { set_intreq(0x0020); copper_jump(cop1lc); cop_h = 0;
        cia[0].tod = (cia[0].tod + 1) & 0xFFFFFF; cia_int(0, 4); }
    cia[1].tod = (cia[1].tod + 1) & 0xFFFFFF;
    sprite_dma(line);
    copper_run(line, 0x34);
    beam_h = 0x40;
    if (line == 0x60 && getenv("SWAPSTAT")) { static uint32_t last; static int sw, fr; fr++; if (bplpt[0] != last && (bplpt[0] < last ? last - bplpt[0] : bplpt[0] - last) > 0x4000) sw++; last = bplpt[0];
        if (fr == 250) { fprintf(stderr, "[swap] f%llu scambi buffer in 250 frame: %d (%.1f immagini/s)\n", (unsigned long long)frame_no, sw, sw / 5.0); sw = fr = 0; } }
    render_line(line);
    copper_run(line, LINE_END);
    beam_h = 0xE2;
    audio_line();
    eclk_acc += 709379.0 / 15625.0;
    int t = (int)eclk_acc; eclk_acc -= t; cia_tick(t);
    (void)lines_since_cia;
}

void chipset_init(void) {
    wav_open();
    memset(custom, 0, sizeof custom);
    cia[0].talatch = cia[0].tblatch = cia[1].talatch = cia[1].tblatch = 0xFFFF;
}

// istantanee PPM
void chipset_frame_done(void) {
    amus_frame();
    if (getenv("CHIPDUMP") && frame_no == (uint64_t)atoi(getenv("CHIPDUMP"))) {
        fprintf(stderr, "dmacon=%04x bplcon0=%04x 1=%04x 2=%04x 3=%04x 4=%04x fmode=%04x diw=%04x/%04x ddf=%04x/%04x cop1=%06x\n", dmacon, REG(0x100), REG(0x102), REG(0x104), REG(0x106), REG(0x10C), REG(0x1FC), REG(0x8E), REG(0x90), REG(0x92), REG(0x94), cop1lc);
        for (int i = 0; i < 8; i++) fprintf(stderr, " spr%d pt=%06x pos=%04x ctl=%04x st=%d\n", i, sprpt[i], spr_pos[i], spr_ctl[i], spr_state[i]);
        for (int i = 0; i < 64; i++) fprintf(stderr, "%s%06x", i % 16 ? " " : "\n pal ", palette[i]); fprintf(stderr, "\n");
        uint32_t pc = getenv("COP2") ? cop2lc : cop1lc; for (int i = 0; i < 2000; i++) { uint16_t a = mem_r16(pc), b = mem_r16(pc + 2); fprintf(stderr, "  cop %06x: %04x %04x\n", pc, a, b); pc += 4; if (a == 0xFFFF && b == 0xFFFE) break; }
    }
    if (getenv("BLITSTAT") && frame_no % 50 == 0 && frame_no) fprintf(stderr, "[blit] f%llu cck/frame ~%llu (frame = 71000 cck)\n", (unsigned long long)frame_no, (unsigned long long)stat_blit_cck_frame);
    stat_blit_cck_frame = 0;
    static FILE *vp; static int v0 = -1, v1;
    if (v0 < 0) { v0 = getenv("VSTART") ? atoi(getenv("VSTART")) : 0; v1 = getenv("VEND") ? atoi(getenv("VEND")) : 0;
#ifndef _WIN32
        if (getenv("VIDEOCMD")) vp = popen(getenv("VIDEOCMD"), "w");
#endif
        }
    if (vp && (int)frame_no >= v0 && (int)frame_no < v1) {
        static uint8_t row[640 * 3];
        for (int y = 0; y < FBH; y++) { for (int x = 0; x < 640; x++) { uint32_t c = fb[y][x + 82]; row[x*3] = c >> 16; row[x*3+1] = c >> 8; row[x*3+2] = c; } fwrite(row, 1, sizeof row, vp); }
    }
#ifndef _WIN32
    if (vp && (int)frame_no == v1) { pclose(vp); vp = 0; }
#endif
    static int every = -1, start = 0;
    if (every < 0) { const char *e = getenv("SNAP"); every = e ? atoi(e) : 0; const char *s = getenv("SNAPSTART"); start = s ? atoi(s) : 0; }
    if (!every || (int)frame_no < start || (frame_no - start) % every) return;
    char name[256]; snprintf(name, sizeof name, "frames/f%05llu.ppm", (unsigned long long)frame_no);
    FILE *f = fopen(name, "wb"); if (!f) return;
    fprintf(f, "P6 %d %d 255\n", FBW, FBH);
    for (int y = 0; y < FBH; y++) for (int x = 0; x < FBW; x++) { uint32_t c = fb[y][x]; fputc(c >> 16, f); fputc(c >> 8, f); fputc(c, f); }
    fclose(f);
}


// primo puntatore bitplane 1 impostato dalla copper list principale (per riconoscere la schermata)
uint32_t chipset_cop1_bpl1pt(void) {
    uint32_t pc = cop1lc, hi = 0, lo = 0; int got = 0;
    for (int i = 0; i < 300; i++) { uint16_t a = mem_r16(pc), b = mem_r16(pc + 2); pc += 4;
        if (a == 0x00E0) { hi = b; got |= 1; } else if (a == 0x00E2) { lo = b; got |= 2; }
        if (got == 3) return (hi << 16) | lo;
        if (a == 0xFFFF && b == 0xFFFE) break; }
    return 0;
}
// scrittura diretta di un registro custom (per riprodurre le operazioni del gioco)
void chipset_poke(uint32_t reg, uint16_t v) { custom_w16(reg, v); }

// ---------------------------------------------------------------- salvataggi istantanei
#define SV(x) do { if (save) fwrite(&(x), sizeof(x), 1, f); else if (fread(&(x), sizeof(x), 1, f) != 1) ok = 0; } while (0)
int chipset_state(FILE *f, int save) {
    int ok = 1;
    SV(custom); SV(total_lines); SV(palette); SV(diwhigh_valid); SV(bplpt); SV(sprpt); SV(cop1lc); SV(cop2lc);
    SV(dmacon); SV(intena); SV(intreq); SV(adkcon); SV(bzero_flag); SV(cia); SV(eclk_acc); SV(cd32_mode); SV(cd32_shift);
    SV(bltpt); SV(blit_end); SV(blit_irq_pending); SV(aud); SV(outacc);
    SV(cop_pc); SV(cop_stopped); SV(cop_waiting); SV(cop_ir1); SV(cop_ir2); SV(cop_h);
    SV(spr_state); SV(spr_pos); SV(spr_ctl); SV(spr_data); SV(spr_datb);
    // audio CD: traccia e posizione
#define SVP(x) do { extern int state_pos32; if (!save && state_pos32) { int32_t t; if (fread(&t, 4, 1, f) != 1) ok = 0; x = t; } else SV(x); } while (0)
    int64_t pos = cdf ? ftell(cdf) : -1; int tr = cd_track;
    SVP(pos); SV(tr); SV(cd_left); SV(cd_paused); SV(cd_vol); SV(cd_vol_target); SV(cd_vol_step);
    if (!save) { if (pos >= 0 && cd_open(tr)) fseek(cdf, pos, SEEK_SET); else { if (cdf) fclose(cdf); cdf = 0; } cdbuf_n = cdbuf_pos = 0; amus_state_loaded(tr, pos >= 0); amus_pause(cd_paused); }
    return ok;
}
