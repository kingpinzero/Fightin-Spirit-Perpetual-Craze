// Fightin' Spirit CD32 - runtime per ricompilazione statica (proof of concept)
#pragma once
#include <stdint.h>
#include <stdio.h>

#define CHIP_SIZE   0x200000u
#define HLE_BASE    0x00F00000u   // area "ROM" finta: librerie, stub, dispatcher interrupt
#define HLE_SIZE    0x00080000u

typedef struct {
    uint32_t d[8], a[8];
    uint32_t pc;
    uint16_t sr;
    uint32_t usp, ssp;   // registro inattivo (a[7] e' sempre quello attivo)
    uint32_t vbr, cacr;
} cpu_t;

extern cpu_t cpu;
extern uint8_t chip[CHIP_SIZE];
extern uint8_t hle[HLE_SIZE];
extern uint64_t frame_no;
extern int verbose;

// accesso memoria (big endian, mappa CD32 semplificata)
uint32_t mem_r8(uint32_t a);
uint32_t mem_r16(uint32_t a);
uint32_t mem_r32(uint32_t a);
void mem_w8(uint32_t a, uint32_t v);
void mem_w16(uint32_t a, uint32_t v);
void mem_w32(uint32_t a, uint32_t v);

// chipset
void custom_w16(uint32_t reg, uint16_t v);
uint16_t custom_r16(uint32_t reg);
void cia_w8(uint32_t a, uint8_t v);
uint8_t cia_r8(uint32_t a);
void chipset_init(void);
void chipset_line(int line);      // copper + rendering della riga
int  chipset_ipl(void);           // livello interrupt richiesto
void chipset_frame_done(void);
extern uint16_t custom[0x100];
extern int beam_v, beam_h;

// HLE
void hle_init(const char *datadir);
int  hle_is_hle_pc(uint32_t pc);
void hle_dispatch(void);          // esegue la funzione HLE corrispondente a cpu.pc
uint32_t hle_loadseg_file(const char *path, uint32_t *seglist);
extern int hle_blocking;          // la CPU e' ferma su una chiamata bloccante (WaitTOF...)

// supporto CPU comune
void cpu_set_sr(uint16_t sr);     // gestisce lo scambio degli stack
void cpu_push32(uint32_t v);
void cpu_push16(uint16_t v);
uint32_t cpu_pop32(void);
uint16_t cpu_pop16(void);
void cpu_exception(int vec, uint32_t ret_pc); // frame formato 0 (68020)
void cpu_rte(void);
void cpu_exception2(int vec, uint32_t ret_pc, uint32_t instr_pc);
void cpu_interrupt(int level);
extern uint32_t pagegen[CHIP_SIZE >> 8];

// motori di esecuzione
void interp_load(void);   // cpu -> Musashi
void interp_save(void);   // Musashi -> cpu
int  interp_run(int cycles);
int  recomp_run(int cycles);      // ritorna cicli usati; 0 se non puo' eseguire cpu.pc
extern int use_recomp;
extern uint64_t stat_instr_recomp, stat_instr_interp;
