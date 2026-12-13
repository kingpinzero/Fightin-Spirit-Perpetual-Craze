/* Mosse speciali di Fightin' Spirit, nell'ordine interno del gioco (lettera dei file CharA..CharL = indice).
   Fonti: manuale originale Light Shock / neo 1995-96 (indici 0-9); Giant Bomb per Shiro Asuka e Jenshi Yamamoto
   (non presenti nel manuale), bio dal sito Giant Bomb e dalle schede del gioco.
   Notazione tastierino numerico, personaggio rivolto a destra:
     1 giu-sinistra 2 giu 3 giu-destra 4 sinistra 6 destra 7 su-sinistra 8 su 9 su-destra
     F = fuoco (pugno o calcio), J = in salto, h1/h2 = tieni premuto 1/2 secondi.
   Memoria (indirizzi fissi, FSCD hunk 3 a 0x195e58):
     0x195eee = personaggio del giocatore 1, 0x195eef = giocatore 2 (durante l'incontro)
     CdMain a5 + 0x4c56 (0x3aa75) = cursore nella selezione personaggi */
#pragma once
typedef struct { const char *name, *cmd, *note; } move_t;
typedef struct { const char *fighter, *fullname, *bio; move_t m[4]; } fighter_moves_t;

#define FS_ADDR_P1CHAR   0x195eee
#define FS_ADDR_P2CHAR   0x195eef
#define FS_ADDR_SELCUR   0x3aa75
#define FS_NFIGHTERS     12

static const fighter_moves_t fs_moves[FS_NFIGHTERS] = {
 /* 0 A */ { "KENTO", "Kento Sazaki", "Il suo maestro Kamonji e' stato ucciso da Jenshi: entra nel torneo per vendicarlo.",
    { { "Dragon Ball", "2 1 4+F", 0 }, { "Dragon Breath", "6 4 6+F", 0 }, { "Hyper Kick", "4h1 6+F", 0 }, { "Power Blow", "2 3 6+F", 0 } } },
 /* 1 B */ { "TONG LEE", "Tong Lee", "Sconfitto da Jenshi in un vecchio torneo, cerca la rivincita.",
    { { "Dread Tiger", "2 1 4+F", 0 }, { "Flying Blast", "J 2 1 4+F", "in salto" }, { "Burning Blade", "2 3 2+F", 0 }, { "Burning Uppercut", "4h1 6+F", 0 } } },
 /* 2 C */ { "BURKE", "Burke Mortlock", "Mercenario dell'Arizona, ingaggiato dalla Yakuza per eliminare Jenshi.",
    { { "Fire Boom", "2 1 4+F", 0 }, { "Scorpion Fist", "4h1 6+F", 0 }, { "Mirror Shade", "2 3 6+F", 0 }, { "Spinning Uppercut", "6 4 6+F", 0 } } },
 /* 3 D */ { "YURI", "Yuri Hishimoto", "Ex allievo di Shuzar: vuole riprendersi il Bastone d'oro di Okkaido rubato da Jenshi.",
    { { "Dragon Uppercut", "6 2 3 6+F", 0 }, { "Dragon Roll", "6 4 6+F", 0 }, { "Hurricane Blade", "2 1 4+F", 0 }, { "Chain Smash", "4h1 6+F", 0 } } },
 /* 4 E */ { "ERIC", "Eric Windsor", "Motociclista, grande amico di Kento ed ex fidanzato di Sheila.",
    { { "Wave Blaster", "2 1 4+F", 0 }, { "Death Smash", "4 1 2 3 6+F", 0 }, { "Shock Kick", "2h2 6+F", 0 }, { "Hyper Hawk", "J 6 4 6+F", "in salto" } } },
 /* 5 F */ { "LORENTZ", "Lorents O'Donnel", "Ricco impresario, ex capo di un'organizzazione criminale distrutta da Jenshi.",
    { { "Mortal Puma", "6 4 6+F", 0 }, { "Fast Kick", "4 1 2+F", 0 }, { "Energy Blast", "4h1 6+F", 0 }, { "Puma Assault", "2h1 8+F", 0 } } },
 /* 6 G */ { "SHUZAR", "Shuzar", "Maestro della scuola di Orione: si dice che abbia addestrato Jenshi.",
    { { "Cobra Fire", "4 6 3 2+F", 0 }, { "Rings Fire", "4h1 6+F", 0 }, { "Body Attack", "6 4 6+F", 0 }, { "Monkey Attack", "2 1 4+F", 0 } } },
 /* 7 H */ { "SHEILA", "Sheila Nash", "Agente segreto della CIA, sotto copertura come istruttrice di delfini a Miami.",
    { { "Dolphin Spirit", "6 3 2 1 4+F", 0 }, { "Sea Wave", "2h1 8+F", 0 }, { "Sea Star", "4 1 2+F", "si guida: F avanti, 8+F su, 2+F giu" }, { "Sea Storm Kick", "4 6 4+F", 0 } } },
 /* 8 I */ { "RHAJANG", "Rhajang", "Braccio destro di Jenshi, nato da DNA umano e di tigre nei laboratori Hikawa.",
    { { "Wharlus Breath", "2 1 4+F", 0 }, { "Tiger Claw", "1h1 3+F", 0 }, { "Wharlus Attack", "6 4 6+F", 0 }, { "Wharlus Spin", "2h1 3 6+F", 0 } } },
 /* 9 J */ { "YADON", "Yadon", "Creatura aggressiva e intelligente, catturata da Jenshi in Amazzonia.",
    { { "Caox Flame", "4h1 6+F", 0 }, { "Crunch Run", "6 3 2 1 4+F", 0 }, { "Reptile Soul", "6 3 2 3 6+F", 0 }, { "Flying Caox Flame", "J 2 3 6+F", "in salto" } } },
 /* 10 K */ { "SHIRO", "Shiro Asuka", "Ex campione e compagno di Kento alla scuola di Kamonji. Personaggio segreto.",
    { { "Burning Tiger", "J 6 4 6+F", "in salto" }, { "Hell Flame", "2 3 6+F", 0 }, { "Rolling Blade", "1h2 6+F", 0 }, { "Crazy Blade", "4 6 4 1 2+F", 0 } } },
 /* 11 L */ { "JENSHI", "Jenshi Yamamoto", "Capo dell'organizzazione segreta Hikawa e boss finale. Personaggio segreto.",
    { { "Fatal Destiny", "2 1 4+F", 0 }, { "Dragon Soul", "4h2 6 4+F", 0 }, { "Demon Sword", "2 1 4 1 2 3 6+F", 0 }, { "Thundersword", "4 1 2 3 6+F", 0 } } },
};
