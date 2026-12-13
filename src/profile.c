// profilazione: trova dove il gioco carica i moduli di codice
#include "machine.h"
#include <string.h>
#include <stdlib.h>
#define _GNU_SOURCE
typedef struct { char name[64]; int off; uint8_t sig[32]; int size; uint32_t bases[16]; int nb; } modsig_t;
static modsig_t mods[64]; static int nmods, loaded;
void *memmem(const void *, size_t, const void *, size_t);
void profile_frame(void) {
    if (!loaded) { loaded = 1; FILE *f = fopen("modules.txt", "r"); char hex[80];
        while (f && fscanf(f, "%63s %d %64s %d", mods[nmods].name, &mods[nmods].off, hex, &mods[nmods].size) == 4) {
            for (int i = 0; i < 32; i++) { unsigned b; sscanf(hex + i * 2, "%2x", &b); mods[nmods].sig[i] = b; } nmods++; }
        if (f) fclose(f); }
    for (int m = 0; m < nmods; m++) {
        uint8_t *p = chip;
        while ((p = memmem(p, chip + CHIP_SIZE - p, mods[m].sig, 32))) {
            uint32_t base = (p - chip) - mods[m].off; int known = 0;
            for (int i = 0; i < mods[m].nb; i++) if (mods[m].bases[i] == base) known = 1;
            if (!known && mods[m].nb < 16) { mods[m].bases[mods[m].nb++] = base;
                fprintf(stderr, "[mod] %s base=%06x frame=%llu\n", mods[m].name, base, (unsigned long long)frame_no);
                FILE *o = fopen("module_bases.txt", "a"); fprintf(o, "%s %06x\n", mods[m].name, base); fclose(o);
                char sn[128]; snprintf(sn, sizeof sn, "snaps/%s_%06x.bin", mods[m].name, base); FILE *sf = fopen(sn, "wb"); if (sf) { fwrite(chip, 1, CHIP_SIZE, sf); fclose(sf); } }
            p++;
        }
    }
}
