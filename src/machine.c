// Memoria, stato CPU comune, collegamento all'interprete Musashi e ciclo principale
#include "machine.h"
#include "m68k.h"
#include <stdlib.h>
#include <string.h>

cpu_t cpu;
uint8_t chip[CHIP_SIZE];
uint8_t hle[HLE_SIZE];
uint64_t frame_no;
int verbose;
int use_recomp;
uint64_t stat_instr_recomp, stat_instr_interp;
uint64_t page_hits[512];

// ---------------------------------------------------------------- memoria
uint8_t io_touched;
int interp_active;
static inline int is_custom(uint32_t a) { return (a & 0xFFF000) == 0xDFF000; }
static inline int is_cia(uint32_t a) { return (a & 0xFF0000) == 0xBF0000; }

uint32_t mem_r8(uint32_t a) {
    a &= 0xFFFFFF;
    if (a < CHIP_SIZE) return chip[a];
    if (a >= HLE_BASE && a < HLE_BASE + HLE_SIZE) return hle[a - HLE_BASE];
    io_touched = 1;
    if (is_cia(a)) return cia_r8(a);
    if (is_custom(a)) { uint16_t v = custom_r16(a & 0x1FE); return (a & 1) ? (v & 0xFF) : (v >> 8); }
    return 0;
}
uint32_t mem_r16(uint32_t a) {
    a &= 0xFFFFFF;
    if (a < CHIP_SIZE - 1) return (chip[a] << 8) | chip[a + 1];
    if (is_custom(a)) { io_touched = 1; return custom_r16(a & 0x1FE); }
    return (mem_r8(a) << 8) | mem_r8(a + 1);
}
uint32_t mem_r32(uint32_t a) {
    a &= 0xFFFFFF;
    if (a < CHIP_SIZE - 3) return ((uint32_t)chip[a] << 24) | (chip[a+1] << 16) | (chip[a+2] << 8) | chip[a+3];
    return (mem_r16(a) << 16) | mem_r16(a + 2);
}
uint32_t pagegen[CHIP_SIZE >> 8];
uint8_t wlog_on; uint32_t wlog[1 << 16]; int nwlog;
uint32_t ww_lo, ww_hi, ww_from; int ww_n;
#define WLOG(a, n) do { if ((a) >= ww_lo && (a) < ww_hi && ww_n < 400000 && frame_no >= ww_from) { ww_n++; fprintf(stderr, "[ww] f%llu scrittura %06x pc=%06x\n", (unsigned long long)frame_no, (a), m68k_get_reg(NULL, M68K_REG_PPC)); } pagegen[(a) >> 8]++; if (wlog_on && nwlog < (1 << 16) - 4) for (int i_ = 0; i_ < (n); i_++) wlog[nwlog++] = ((a) + i_) | ((uint32_t)chip[(a) + i_] << 24); } while (0)
void mem_w8(uint32_t a, uint32_t v) {
    a &= 0xFFFFFF;
    if (a < CHIP_SIZE) { WLOG(a, 1); chip[a] = v; return; }
    io_touched = 1;
    if (is_cia(a)) { cia_w8(a, v); return; }
    if (is_custom(a)) { // scrittura byte sui registri custom: replica sul word (come l'hardware reale)
        custom_w16(a & 0x1FE, (v & 0xFF) | ((v & 0xFF) << 8)); return; }
    if (a >= HLE_BASE && a < HLE_BASE + HLE_SIZE) { hle[a - HLE_BASE] = v; return; }
}
void mem_w16(uint32_t a, uint32_t v) {
    a &= 0xFFFFFF;
    if (a < CHIP_SIZE - 1) { WLOG(a, 2); chip[a] = v >> 8; chip[a+1] = v; return; }
    io_touched = 1;
    if (is_custom(a)) { custom_w16(a & 0x1FE, v); return; }
    mem_w8(a, v >> 8); mem_w8(a + 1, v);
}
void mem_w32(uint32_t a, uint32_t v) {
    a &= 0xFFFFFF;
    if (a < CHIP_SIZE - 3) { WLOG(a, 4); chip[a] = v >> 24; chip[a+1] = v >> 16; chip[a+2] = v >> 8; chip[a+3] = v; return; }
    mem_w16(a, v >> 16); mem_w16(a + 2, v);
}

// callback Musashi
extern int amus_active; unsigned amus_r8(unsigned), amus_r16(unsigned), amus_r32(unsigned); void amus_w8(unsigned, unsigned), amus_w16(unsigned, unsigned), amus_w32(unsigned, unsigned);
unsigned int m68k_read_memory_8(unsigned int a) { if (amus_active) return amus_r8(a); return mem_r8(a); }
unsigned int m68k_read_memory_16(unsigned int a) { if (amus_active) return amus_r16(a); return mem_r16(a); }
unsigned int m68k_read_memory_32(unsigned int a) { if (amus_active) return amus_r32(a); return mem_r32(a); }
unsigned int m68k_read_disassembler_8(unsigned int a) { return mem_r8(a); }
unsigned int m68k_read_disassembler_16(unsigned int a) { return mem_r16(a); }
unsigned int m68k_read_disassembler_32(unsigned int a) { return mem_r32(a); }
void m68k_write_memory_8(unsigned int a, unsigned int v) { if (amus_active) { amus_w8(a, v); return; } mem_w8(a, v); }
void m68k_write_memory_16(unsigned int a, unsigned int v) { if (amus_active) { amus_w16(a, v); return; } mem_w16(a, v); }
void m68k_write_memory_32(unsigned int a, unsigned int v) { if (amus_active) { amus_w32(a, v); return; } mem_w32(a, v); }

// ---------------------------------------------------------------- CPU comune
void cpu_set_sr(uint16_t sr) {
    int olds = cpu.sr & 0x2000, news = sr & 0x2000;
    if (olds && !news) { cpu.ssp = cpu.a[7]; cpu.a[7] = cpu.usp; }
    else if (!olds && news) { cpu.usp = cpu.a[7]; cpu.a[7] = cpu.ssp; }
    cpu.sr = sr & 0xF71F;
}
void cpu_push32(uint32_t v) { cpu.a[7] -= 4; mem_w32(cpu.a[7], v); }
void cpu_push16(uint16_t v) { cpu.a[7] -= 2; mem_w16(cpu.a[7], v); }
uint32_t cpu_pop32(void) { uint32_t v = mem_r32(cpu.a[7]); cpu.a[7] += 4; return v; }
uint16_t cpu_pop16(void) { uint16_t v = mem_r16(cpu.a[7]); cpu.a[7] += 2; return v; }
void cpu_exception(int vec, uint32_t ret_pc) {
    uint16_t oldsr = cpu.sr;
    cpu_set_sr((cpu.sr | 0x2000) & ~0xC000);
    cpu_push16(vec * 4);          // formato 0, offset vettore
    cpu_push32(ret_pc);
    cpu_push16(oldsr);
    cpu.pc = mem_r32(cpu.vbr + vec * 4);
}
void cpu_exception2(int vec, uint32_t ret_pc, uint32_t instr_pc) {
    uint16_t oldsr = cpu.sr;
    cpu_set_sr((cpu.sr | 0x2000) & ~0xC000);
    cpu_push32(instr_pc);
    cpu_push16(0x2000 | (vec * 4));
    cpu_push32(ret_pc);
    cpu_push16(oldsr);
    cpu.pc = mem_r32(cpu.vbr + vec * 4);
}
void cpu_interrupt(int level) {
    uint16_t oldsr = cpu.sr;
    cpu_set_sr(((cpu.sr | 0x2000) & ~0xC700) | (level << 8));
    cpu_push16((24 + level) * 4);
    cpu_push32(cpu.pc);
    cpu_push16(oldsr);
    cpu.pc = mem_r32(cpu.vbr + (24 + level) * 4);
}
void cpu_rte(void) {
    uint16_t sr = cpu_pop16();
    uint32_t pc = cpu_pop32();
    uint16_t fmt = cpu_pop16();
    if ((fmt >> 12) == 2) cpu.a[7] += 4;   // formato 2 (trap/chk) ha un long in piu'
    cpu.pc = pc;
    cpu_set_sr(sr);
}

// ---------------------------------------------------------------- interprete
static int interp_stop;
extern int m68k_hook_abort;
int interp_limit = -1;
uint32_t count_pc = 0xFFFFFFFF; uint64_t count_hits;          // per la verifica: numero esatto di istruzioni
int recomp_has_block(uint32_t pc);
void mach_instr_hook(unsigned int pc) {
    if (amus_active) return;
    if (interp_limit >= 0) { if (interp_limit == 0) { m68k_hook_abort = 1; return; } interp_limit--; return; }
    if (hle_is_hle_pc(pc)) { interp_stop = 1; m68k_hook_abort = 1; return; }
    if (use_recomp && recomp_has_block(pc)) { m68k_hook_abort = 1; return; }
    stat_instr_interp++;
    { extern uint32_t count_pc; extern uint64_t count_hits; if (pc == count_pc) count_hits++; }
    { extern uint64_t page_hits[]; page_hits[(pc & 0x1FFFFF) >> 12]++; }
    static int watch = -1; if (watch < 0) watch = getenv("WATCHLO") != 0;
    if (watch) { static uint32_t lo, hi; static uint64_t lastf = ~0ull; if (!lo) { lo = strtoul(getenv("WATCHLO"),0,16); hi = strtoul(getenv("WATCHHI"),0,16); }
        if (pc >= lo && pc < hi && frame_no / 100 != lastf) { lastf = frame_no / 100; fprintf(stderr, "[watch] f%llu pc=%06x\n", (unsigned long long)frame_no, pc); } }
    static long tr=-1; if (tr<0) tr = getenv("TRACEF") ? atol(getenv("TRACEF")) : 0;
    static int left = -1; if (left < 0) left = getenv("TRACEN") ? atoi(getenv("TRACEN")) : 4000;
    if (tr && frame_no >= (uint64_t)tr && left > 0) { left--; char b[100]; m68k_disassemble(b, pc, M68K_CPU_TYPE_68EC020);
        fprintf(stderr, "T %06x %-30s d0=%08x d3=%08x a6=%06x a1=%06x a3=%06x sr=%04x\n", pc, b, m68k_get_reg(NULL,M68K_REG_D0), m68k_get_reg(NULL,M68K_REG_D3), m68k_get_reg(NULL,M68K_REG_A6), m68k_get_reg(NULL,M68K_REG_A1), m68k_get_reg(NULL,M68K_REG_A3), m68k_get_reg(NULL,M68K_REG_SR)); }
}
void interp_load(void) {
    m68k_set_reg(M68K_REG_SR, cpu.sr);
    m68k_set_reg(M68K_REG_USP, (cpu.sr & 0x2000) ? cpu.usp : cpu.a[7]);
    m68k_set_reg(M68K_REG_ISP, (cpu.sr & 0x2000) ? cpu.a[7] : cpu.ssp);
    for (int i = 0; i < 8; i++) m68k_set_reg(M68K_REG_D0 + i, cpu.d[i]);
    for (int i = 0; i < 7; i++) m68k_set_reg(M68K_REG_A0 + i, cpu.a[i]);
    m68k_set_reg(M68K_REG_VBR, cpu.vbr);
    m68k_set_reg(M68K_REG_PC, cpu.pc);
}
void interp_save(void) {
    for (int i = 0; i < 8; i++) cpu.d[i] = m68k_get_reg(NULL, M68K_REG_D0 + i);
    for (int i = 0; i < 8; i++) cpu.a[i] = m68k_get_reg(NULL, M68K_REG_A0 + i);
    cpu.sr = m68k_get_reg(NULL, M68K_REG_SR);
    if (cpu.sr & 0x2000) cpu.usp = m68k_get_reg(NULL, M68K_REG_USP);
    else cpu.ssp = m68k_get_reg(NULL, M68K_REG_ISP);
    cpu.vbr = m68k_get_reg(NULL, M68K_REG_VBR);
    cpu.pc = m68k_get_reg(NULL, M68K_REG_PC);
}
int interp_run(int cycles) {
    if (getenv("TRACEF") && frame_no >= (uint64_t)atol(getenv("TRACEF")) && frame_no < (uint64_t)atol(getenv("TRACEF"))+1) fprintf(stderr, "run pc=%06x ipl=%d cyc=%d\n", cpu.pc, chipset_ipl(), cycles);
    interp_load();
    m68k_set_irq(chipset_ipl());
    interp_stop = 0;
    interp_active = 1;
    int used = m68k_execute(cycles);
    interp_active = 0;
    interp_save();
    return used > 0 ? used : 1;
}

// ---------------------------------------------------------------- ciclo principale
#define LINES_PER_FRAME 313
#define CYCLES_PER_LINE 908   // 68EC020 a 14,18 MHz: 4 cicli CPU per color clock, 227 cck/riga

void core_start(const char *dir) {
    m68k_init(); m68k_set_cpu_type(M68K_CPU_TYPE_68EC020); m68k_pulse_reset();
    chipset_init(); hle_init(dir);
}
int line_cycles_done; int recomp_cycles_in_call = -1;
uint64_t line_cck_base;
int m68k_cycles_run(void);
// tempo corrente in color clock (per blitter, letture del raggio)
uint64_t now_cck(void) {
    int c = line_cycles_done;
    if (recomp_cycles_in_call >= 0) c += recomp_cycles_in_call;
    else if (interp_active) c += m68k_cycles_run();
    return line_cck_base + c / 4;
}
void run_frames(int nframes) {
    for (int f = 0; f < nframes; f++) {
        for (int line = 0; line < LINES_PER_FRAME; line++) {
            chipset_line(line);
            int budget = CYCLES_PER_LINE;
            while (budget > 0) {
                line_cycles_done = CYCLES_PER_LINE - budget;
                if (hle_is_hle_pc(cpu.pc)) {
                    hle_dispatch();
                    if (hle_blocking) break;
                    budget -= 40;
                    continue;
                }
                // interrupt (gestiti qui per il motore ricompilato; Musashi li gestisce da se')
                int used = 0;
                if (use_recomp) used = recomp_run(budget);
                if (used < 0) continue;
                if (!used) used = interp_run(budget);
                budget -= used;
            }
        }
        chipset_frame_done();
        { extern void hle_frame_tick(void); hle_frame_tick(); }
#ifndef FRONTEND
        if (getenv("PROFILE")) { extern void profile_frame(void); profile_frame(); }
#endif
        if (getenv("DBGPC") && frame_no >= (uint64_t)atoi(getenv("DBGPC")) && frame_no % 20 == 0) { fprintf(stderr, "vec64-7c:"); for (int i=0x64;i<0x80;i+=4) fprintf(stderr," %06x", mem_r32(i)); fprintf(stderr," vbr=%x op=%04x\n", cpu.vbr, mem_r16(cpu.pc)); }
        if (getenv("DBGPC") && frame_no >= (uint64_t)atoi(getenv("DBGPC")) && frame_no % 20 == 0) fprintf(stderr, "[pc] f%llu pc=%06x sr=%04x a7=%06x blk=%d ipl=%d d0=%x\n", (unsigned long long)frame_no, cpu.pc, cpu.sr, cpu.a[7], hle_blocking, chipset_ipl(), cpu.d[0]);
        frame_no++;
    }
}

#ifndef FRONTEND
int main(int argc, char **argv) {
    const char *dir = argc > 1 ? argv[1] : "iso";
    int nframes = argc > 2 ? atoi(argv[2]) : 300;
    if (getenv("WWATCH")) { sscanf(getenv("WWATCH"), "%x-%x", &ww_lo, &ww_hi); ww_from = getenv("WWFROM") ? atoi(getenv("WWFROM")) : 0; }
    verbose = getenv("VERBOSE") ? atoi(getenv("VERBOSE")) : 0;
    use_recomp = getenv("RECOMP") ? atoi(getenv("RECOMP")) : 0;
    if (getenv("COUNTPC")) count_pc = strtoul(getenv("COUNTPC"), 0, 16);
    m68k_init();
    m68k_set_cpu_type(M68K_CPU_TYPE_68EC020);
    m68k_pulse_reset();
    chipset_init();
    hle_init(dir);
    { extern int machine_state_file(const char *, int);
      if (getenv("STATELOAD")) { if (!machine_state_file(getenv("STATELOAD"), 0)) fprintf(stderr, "caricamento stato fallito\n"); }
      if (getenv("STATESAVE_AT")) { int at = atoi(getenv("STATESAVE_AT")); run_frames(at - (int)frame_no); if (!machine_state_file(getenv("STATESAVE"), 1)) fprintf(stderr, "salvataggio fallito\n"); } }
    if ((int)frame_no < nframes) run_frames(nframes - (int)frame_no);
    if (getenv("PROFILE")) { for (int i=0;i<512;i++) if (page_hits[i]*1000 > stat_instr_interp) fprintf(stderr, "[page] %05x %5.1f%%\n", i<<12, 100.0*page_hits[i]/stat_instr_interp); }
    if (getenv("COUNTPC")) fprintf(stderr, "COUNT %llu\n", (unsigned long long)count_hits);
    if (getenv("DUMPMEM")) { FILE *f = fopen(getenv("DUMPMEM"), "wb"); fwrite(chip, 1, CHIP_SIZE, f); fclose(f); }
    if (getenv("PEEK")) { uint32_t a = strtoul(getenv("PEEK"),0,16); fprintf(stderr, "PEEK %06x = %08x %08x\n", a, mem_r32(a), mem_r32(a+4)); }
    if (getenv("DIS")) { void dbg_dis(uint32_t,int); dbg_dis(strtoul(getenv("DIS"),0,16), 40); }
    { extern void recomp_report(void); if (use_recomp) recomp_report(); extern void wav_close(void); wav_close(); }
    fprintf(stderr, "frame %llu, istruzioni ricompilate %llu, interpretate %llu\n",
            (unsigned long long)frame_no, (unsigned long long)stat_instr_recomp, (unsigned long long)stat_instr_interp);
    return 0;
}
#endif
void dbg_dis(uint32_t a, int n) { char b[100]; for (int i = 0; i < n; i++) { int l = m68k_disassemble(b, a, M68K_CPU_TYPE_68EC020); fprintf(stderr, "D %06x %s\n", a, b); a += l; } }

// ---------------------------------------------------------------- salvataggi istantanei
int chipset_state(FILE *f, int save); int hle_state(FILE *f, int save);
extern int recomp_stopped;
#define STATE_MAGIC 0x46533332u   /* "FS32" */
#define STATE_VERSION 2
int state_pos32;   /* stati v1 salvati su Windows: posizioni dei file a 32 bit */
int machine_state_file(const char *path, int save) {
    FILE *f = fopen(path, save ? "wb" : "rb"); if (!f) return 0;
    int ok = 1; uint32_t magic = STATE_MAGIC, ver = STATE_VERSION;
    #define SV(x) do { if (save) fwrite(&(x), sizeof(x), 1, f); else if (fread(&(x), sizeof(x), 1, f) != 1) ok = 0; } while (0)
    SV(magic); SV(ver);
    if (!save && (magic != STATE_MAGIC || ver < 1 || ver > STATE_VERSION)) { fclose(f); return 0; }
    state_pos32 = !save && ver == 1 && (sizeof(long) == 4 || getenv("FS_STATE_W32"));
    SV(cpu); SV(chip); SV(frame_no); SV(recomp_stopped); SV(line_cck_base);
    if (!chipset_state(f, save)) ok = 0;
    if (!hle_state(f, save)) ok = 0;
    fclose(f);
    if (!save) for (int i = 0; i < (CHIP_SIZE >> 8); i++) pagegen[i] += 7;   // invalida le validazioni dei blocchi
    return ok;
}
