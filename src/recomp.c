// Dispatcher del codice ricompilato: ricerca blocchi, validazione dei byte (overlay), interrupt, verifica in lockstep
#include "rt.h"
#include "m68k.h"
#include <stdlib.h>
#include <string.h>

extern const block_t *all_blocks[];
extern const char *all_block_names[];
int recomp_stopped;

typedef struct { const block_t *b; int32_t next; uint32_t g0, g1; int8_t valid; } slot_t;
static slot_t *slots; static int nslots;
static int32_t *head;           // per indirizzo/2 nella chip
static int ready;
static FILE *missf; static uint8_t *missed;
uint64_t stat_blocks_run, stat_validations, stat_verified, stat_verify_fail, stat_verify_skipped;

static void init(void) {
    ready = 1;
    head = malloc(sizeof(int32_t) * (CHIP_SIZE / 2)); memset(head, 0xFF, sizeof(int32_t) * (CHIP_SIZE / 2));
    int n = 0; for (int i = 0; all_blocks[i]; i++) for (const block_t *b = all_blocks[i]; b->fn; b++) n++;
    slots = calloc(n, sizeof(slot_t));
    for (int i = 0; all_blocks[i]; i++) for (const block_t *b = all_blocks[i]; b->fn; b++) {
        if (b->addr >= CHIP_SIZE) continue;
        slot_t *s = &slots[nslots]; s->b = b; s->valid = -1;
        s->next = head[b->addr >> 1]; head[b->addr >> 1] = nslots++;
    }
    missed = calloc(CHIP_SIZE / 2, 1);
    if (getenv("MISSLOG")) missf = fopen(getenv("MISSLOG"), "a");
    fprintf(stderr, "[recomp] %d blocchi caricati\n", nslots);
}

// blocco valido per pc: i byte in memoria coincidono con quelli tradotti
static const block_t *lookup(uint32_t pc) {
    pc &= 0xFFFFFF;
    if (pc >= CHIP_SIZE || (pc & 1)) return NULL;
    for (int32_t i = head[pc >> 1]; i >= 0; i = slots[i].next) {
        slot_t *s = &slots[i];
        uint32_t end = s->b->addr + s->b->len - 1;
        uint32_t g0 = pagegen[s->b->addr >> 8], g1 = pagegen[end >> 8];
        if (s->valid < 0 || s->g0 != g0 || s->g1 != g1) {
            stat_validations++;
            uint64_t hh = 0xcbf29ce484222325ull; const uint8_t *q = chip + s->b->addr;
            for (uint32_t k = 0; k < s->b->len; k++) hh = (hh ^ q[k]) * 0x100000001b3ull;
            s->valid = hh == s->b->hash;
            s->g0 = g0; s->g1 = g1;
        }
        if (s->valid) return s->b;
    }
    return NULL;
}
int recomp_has_block(uint32_t pc) { if (!ready) init(); return lookup(pc) != NULL; }

// ------------------------------------------------------------------ verifica in lockstep contro Musashi
extern uint8_t wlog_on, io_touched; extern uint32_t wlog[]; extern int nwlog; extern int interp_limit;
static int verify;
static void verify_block(const block_t *b) {
    cpu_t before = cpu;
    uint64_t i0 = stat_instr_recomp;
    nwlog = 0; wlog_on = 1; io_touched = 0;
    b->fn();
    wlog_on = 0;
    int k = (int)(stat_instr_recomp - i0);
    if (io_touched || nwlog > 60000) { stat_verify_skipped++; return; }
    cpu_t after = cpu;
    // valori finali scritti dal ricompilato, poi annulla le scritture
    static uint32_t addrs[1 << 16]; static uint8_t vals[1 << 16]; int n = nwlog;
    for (int i = 0; i < n; i++) { addrs[i] = wlog[i] & 0xFFFFFF; vals[i] = chip[addrs[i]]; }
    for (int i = n - 1; i >= 0; i--) chip[wlog[i] & 0xFFFFFF] = wlog[i] >> 24;
    // stesso tratto con l'interprete
    cpu = before;
    interp_load(); m68k_set_irq(0);
    nwlog = 0; wlog_on = 1;
    interp_limit = k; m68k_execute(100000); interp_limit = -1;
    wlog_on = 0;
    interp_save();
    cpu_t ref = cpu;
    int bad = 0;
    for (int i = 0; i < 8; i++) if (ref.d[i] != after.d[i] || ref.a[i] != after.a[i]) bad = 1;
    if (ref.pc != after.pc || (ref.sr & 0xFF1F) != (after.sr & 0xFF1F)) bad = 1;
    if ((ref.sr & 0x2000) ? ref.usp != after.usp : ref.ssp != after.ssp) bad = 1;
    for (int i = 0; i < n; i++) if (chip[addrs[i]] != vals[i]) bad = 2;
    for (int i = 0; i < nwlog; i++) { uint32_t a = wlog[i] & 0xFFFFFF; int found = 0; for (int j = 0; j < n; j++) if (addrs[j] == a) { found = 1; break; } if (!found) bad = 3; }
    stat_verified++;
    if (bad) {
        stat_verify_fail++;
        if (stat_verify_fail <= 40) {
            fprintf(stderr, "[verifica] blocco %06x (%d istr) diverso (%d)\n", b->addr, k, bad);
            for (int i = 0; i < 8; i++) if (ref.d[i] != after.d[i]) fprintf(stderr, "   D%d ref=%08x rc=%08x\n", i, ref.d[i], after.d[i]);
            for (int i = 0; i < 8; i++) if (ref.a[i] != after.a[i]) fprintf(stderr, "   A%d ref=%08x rc=%08x\n", i, ref.a[i], after.a[i]);
            if (ref.pc != after.pc) fprintf(stderr, "   PC ref=%06x rc=%06x\n", ref.pc, after.pc);
            if (ref.sr != after.sr) fprintf(stderr, "   SR ref=%04x rc=%04x\n", ref.sr, after.sr);
            char buf[100]; uint32_t a = b->addr; for (int i = 0; i < k && i < 30; i++) { int l = m68k_disassemble(buf, a, M68K_CPU_TYPE_68EC020); fprintf(stderr, "     %06x %s\n", a, buf); a += l; }
            fprintf(stderr, "   stato iniziale:"); for (int i = 0; i < 8; i++) fprintf(stderr, " d%d=%x", i, before.d[i]); for (int i = 0; i < 8; i++) fprintf(stderr, " a%d=%x", i, before.a[i]); fprintf(stderr, " sr=%x\n", before.sr);
        }
        // si prosegue con il risultato dell'interprete (gia' in memoria e in cpu)
    }
}

int recomp_run(int budget) {
    if (!ready) { init(); verify = getenv("VERIFY") ? 1 : 0; }
    int used = 0;
    while (used < budget) {
        int ipl = chipset_ipl();
        if (ipl && (ipl > ((cpu.sr >> 8) & 7) || ipl == 7)) { recomp_stopped = 0; cpu_interrupt(ipl); used += 40; }
        if (recomp_stopped) return budget;
        if (hle_is_hle_pc(cpu.pc)) return used ? used : -1;
        { extern uint32_t count_pc; extern uint64_t count_hits; if (cpu.pc == count_pc) count_hits++; }
        const block_t *b = lookup(cpu.pc);
        if (!b) {
            uint32_t pc = cpu.pc & 0xFFFFFF;
            if (missf && pc < CHIP_SIZE && !missed[pc >> 1]) { missed[pc >> 1] = 1; fprintf(missf, "%06x\n", pc); fflush(missf); }
            return used;
        }
        stat_blocks_run++;
        { static int on = -1; static uint32_t f0, f1; static uint32_t *cnt;
          if (on < 0) { on = getenv("BLKCOUNT") != 0; if (on) { sscanf(getenv("BLKCOUNT"), "%u-%u", &f0, &f1); cnt = calloc(CHIP_SIZE / 2, 4); } }
          if (on) { if (frame_no >= f0 && frame_no < f1) cnt[(b->addr & 0x1FFFFF) >> 1]++;
                    if (frame_no == f1 && on == 1) { on = 2; FILE *o = fopen("/tmp/blkcount.txt", "w"); for (int i = 0; i < CHIP_SIZE / 2; i++) if (cnt[i]) fprintf(o, "%06x %u\n", i * 2, cnt[i]); fclose(o); } } }
        extern int recomp_cycles_in_call;
        recomp_cycles_in_call = used;
        if (verify) { verify_block(b); used += 20; }
        else used += b->fn();
        recomp_cycles_in_call = -1;
    }
    return used;
}

void recomp_report(void) {
    if (!ready) return;
    fprintf(stderr, "[recomp] blocchi eseguiti %llu, validazioni %llu", (unsigned long long)stat_blocks_run, (unsigned long long)stat_validations);
    if (verify) fprintf(stderr, ", verificati %llu, saltati (I/O) %llu, DIFFERENZE %llu", (unsigned long long)stat_verified, (unsigned long long)stat_verify_skipped, (unsigned long long)stat_verify_fail);
    fprintf(stderr, "\n");
}
