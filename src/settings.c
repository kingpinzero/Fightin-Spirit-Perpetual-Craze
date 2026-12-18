/* settings.c - impostazioni in fs.ini accanto all'eseguibile */
#include "settings.h"
#include <SDL.h>
#include <stdio.h>
#include <string.h>

settings_t cfg = {
    .fullscreen = 0, .aspect = 0, .filter = 1, .scanline = 50, .curvature = 30,
    .mask = 1, .glow = 1, .vignette = 1, .vsync = 1, .classic = 0,
    .music = 80, .sound = 100, .stereo = 70, .ledfilter = 1,
    .skip_intro = 0, .skip_waits = 1, .fast_load = 1, .panels = 1, .widescreen = 0, .crop = 0, .tribute = 0, .mv_lt = 1, .mv_rt = 2, .mv_lb = 0, .mv_rb = 0, .mv_keys = 1, .lang = 0, .pad1 = 1, .pad2 = 2,
    .ch_super = 0, .ch_sd = 0, .ch_judge = 0, .slot = 1,
};

const settings_t *settings_effective(void)
{
    static settings_t plain;
    if (!cfg.classic) return &cfg;
    plain = cfg; plain.filter = 0; if (plain.aspect == 2) plain.aspect = 0;
    return &plain;
}

static const struct { const char *key; int *val; int lo, hi; } keys[] = {
    { "fullscreen", &cfg.fullscreen, 0, 1 }, { "aspect", &cfg.aspect, 0, 2 }, { "filter", &cfg.filter, 0, 3 },
    { "scanlines", &cfg.scanline, 0, 100 }, { "curvature", &cfg.curvature, 0, 100 }, { "mask", &cfg.mask, 0, 1 },
    { "glow", &cfg.glow, 0, 1 }, { "vignette", &cfg.vignette, 0, 1 }, { "vsync", &cfg.vsync, 0, 1 },
    { "classic", &cfg.classic, 0, 1 }, { "skip_intro", &cfg.skip_intro, 0, 1 }, { "skip_waits", &cfg.skip_waits, 0, 1 }, { "fast_load", &cfg.fast_load, 0, 1 }, { "panels", &cfg.panels, 0, 1 }, { "widescreen", &cfg.widescreen, 0, 1 }, { "crop", &cfg.crop, 0, 1 }, { "tribute", &cfg.tribute, 0, 1 }, { "move_lt", &cfg.mv_lt, 0, 4 }, { "move_rt", &cfg.mv_rt, 0, 4 }, { "move_lb", &cfg.mv_lb, 0, 4 }, { "move_rb", &cfg.mv_rb, 0, 4 }, { "move_keys", &cfg.mv_keys, 0, 1 },
    { "music", &cfg.music, 0, 150 }, { "music_source", &cfg.music_src, 0, 1 }, { "sound", &cfg.sound, 0, 150 }, { "stereo", &cfg.stereo, 0, 100 }, { "amiga_filter", &cfg.ledfilter, 0, 1 },
    { "pad1", &cfg.pad1, 0, 2 }, { "pad2", &cfg.pad2, 0, 2 },
    { "cheat_super", &cfg.ch_super, 0, 1 }, { "cheat_sd_power", &cfg.ch_sd, 0, 1 }, { "cheat_judge", &cfg.ch_judge, 0, 1 },
    { "language", &cfg.lang, 0, 2 }, { "ui_language", &cfg.ui_lang, 0, 1 }, { "slot", &cfg.slot, 1, 4 },
};

static void ini_path(char *out, size_t n)
{
    char *base = SDL_GetBasePath();
    snprintf(out, n, "%sfs.ini", base ? base : "");
    SDL_free(base);
}

void settings_load(void)
{
    extern int lang_default(void);
    cfg.ui_lang = lang_default(); cfg.lang = cfg.ui_lang ? 0 : 1;   /* senza fs.ini: la lingua del sistema */
    char path[1024]; ini_path(path, sizeof path);
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[256];
    while (fgets(line, sizeof line, f)) {
        char k[64]; int v;
        if (sscanf(line, " %63[a-z_0-9] = %d", k, &v) != 2) continue;
        for (size_t i = 0; i < sizeof keys / sizeof *keys; i++)
            if (!strcmp(k, keys[i].key)) *keys[i].val = v < keys[i].lo ? keys[i].lo : v > keys[i].hi ? keys[i].hi : v;
    }
    fclose(f);
}

void settings_save(void)
{
    char path[1024]; ini_path(path, sizeof path);
    FILE *f = fopen(path, "w");
    if (!f) return;
    fprintf(f, "; Fightin' Spirit CD32 - impostazioni (F1 nel gioco)\n[video]\n");
    for (size_t i = 0; i < sizeof keys / sizeof *keys; i++) {
        if (!strcmp(keys[i].key, "classic")) fprintf(f, "[remaster]\n");
        if (!strcmp(keys[i].key, "music")) fprintf(f, "[audio]\n");
        if (!strcmp(keys[i].key, "pad1")) fprintf(f, "[comandi]\n");
        if (!strcmp(keys[i].key, "cheat_super")) fprintf(f, "[trucchi]\n");
        if (!strcmp(keys[i].key, "language")) fprintf(f, "[sistema]\n");
        fprintf(f, "%s = %d\n", keys[i].key, *keys[i].val);
    }
    fclose(f);
}

void plat_settings_changed(void);
void settings_apply(void) { extern int ui_lang; ui_lang = cfg.ui_lang; plat_settings_changed(); }
