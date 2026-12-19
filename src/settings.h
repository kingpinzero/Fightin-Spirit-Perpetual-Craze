/* settings.h - impostazioni (fs.ini accanto all'eseguibile) e menu F1, stesso schema di Pray for Death: Dead Again */
#pragma once
#include <stdint.h>

typedef struct {
    int fullscreen;   /* 0 finestra, 1 schermo intero */
    int aspect;       /* 0 4:3, 1 4:3 multipli interi, 2 adatta */
    int filter;       /* 0 nitido, 1 morbido, 2 scanline, 3 CRT, 4 xBR, 5 xBR+scanline, 6 LCD, 7 composito PAL, 8 CRT Trinitron */
    int scanline, curvature;
    int mask, glow, vignette, vsync;
    int classic;      /* F2: immagine originale, senza filtri */
    int music, sound; /* volumi, % (0..150) */
    int music_src;    /* musica degli incontri: 0 CD, 1 Amiga (floppy, se importata dal setup) */
    int stereo;       /* separazione stereo di Paula, % */
    int ledfilter;    /* filtro audio Amiga: 0 spento, 1 automatico (come il CD32) */
    int skip_intro;   /* salta loghi e introduzione fino al titolo */
    int skip_waits; int fast_load; int panels; int widescreen; int crop; int tribute; int mv_lt, mv_rt, mv_lb, mv_rb, mv_keys;   /* un tasto salta le attese sulla musica CD */
    int ui_lang;      /* lingua dell'interfaccia: 0 italiano, 1 inglese */
    int lang;         /* lingua del gioco: 0 inglese, 1 italiano, 2 tedesco (al prossimo avvio) */
    int pad1, pad2;   /* giocatore del primo / secondo pad: 0 nessuno, 1, 2 */
    int ch_super, ch_sd, ch_judge;   /* trucchi del gioco */
    int slot;         /* slot dei salvataggi istantanei 1..4 */
} settings_t;

extern settings_t cfg;
const settings_t *settings_effective(void);
void settings_load(void);
void settings_save(void);
void settings_apply(void);

/* menu.c */
extern int menu_open;
void menu_toggle(void);
int  menu_key(int sdl_scancode, int shift);
int  menu_render(uint32_t *rgba, int w, int h);
void menu_invalidate(void);
void panels_set_art(int i, const uint32_t *port, int pw, int ph, const uint32_t *plate, int lw, int lh);
void panels_invalidate(void);
void pause_banner(uint32_t *rgba, int w, int h, int gx0, int gx1, int gy0, int gy1);
int  panels_render(uint32_t *rgba, int w, int h, int gx0, int gx1, int p1, int p2);
void menu_message(const char *m);
