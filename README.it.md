<p align="center"><img src="docs/logo.png" alt="Fightin' Spirit - CD32 Remaster - Perpetual Craze tribute" width="640"></p>

<p align="center"><b>Fightin' Spirit CD32, nativo su Windows e Linux.</b><br>
Il picchiaduro cult italiano di Light Shock (1996), la versione Windows che non è mai uscita.<br>
Serve la tua copia del CD: né il repository né le release contengono dati o codice del gioco.</p>

<p align="center"><a href="README.md">Read in English</a></p>

![Un incontro con i pannelli delle mosse](docs/fight.jpg)

<p align="center"><a href="https://www.paypal.com/donate?business=9AU7V4X7P2UEN&no_recurring=0&currency_code=EUR&item_name=To+support+more+projects+and+development+costs.+Anything+helps%2C+even+a+coffee%21+Thanks+from+the+bottom+of+my+heart%21"><img src="https://www.paypalobjects.com/en_US/IT/i/btn/btn_donateCC_LG.gif" alt="Donate with PayPal"></a><br>
<i>Ti piace? Sostieni lo sviluppo di questo e dei progetti futuri con una donazione, anche solo un caffè ☕ Grazie di cuore ❤️</i></p>

## Cos'è

Fightin' Spirit è uscito nel 1996 per Amiga (ECS e AGA) e CD32. Questo progetto lo fa girare in modo nativo su PC: il codice 68020 della versione CD32 viene eseguito dal nostro runtime, con una reimplementazione delle parti di AmigaOS e dell'hardware CD32 che il gioco usa (chipset AGA, copper, blitter, Paula, audio CD, il pad CD32 a 7 tasti). Non c'è un emulatore e non serve una ROM Kickstart.

Il codice del gioco è stato **ricompilato staticamente in C** (68020 → C, una funzione per blocco) e verificato istruzione per istruzione contro un interprete, in parallelo: 0 differenze su 78 milioni di blocchi. La release pubblica esegue lo stesso codice con l'interprete, così gli eseguibili non contengono nulla del gioco; la versione ricompilata puoi costruirla dal tuo CD (vedi sotto). Le due vanno alla stessa velocità e si comportano allo stesso modo.

## Funzioni

- **Il gioco completo**, con la musica del CD, il pad CD32 con tutti i tasti (imposta *PLY CONTROL* su *CD32* nelle opzioni del gioco), tastiera e qualsiasi joypad XInput/SDL, in due giocatori.
- **Menu F1 a tema** (o Back+Start sul pad): filtri video (nitido, morbido, scanline, CRT e CRT Trinitron con curvatura, maschera fosfori, bagliore, xBR per pixel art liscia con o senza scanline, LCD, TV composito PAL), proporzioni, volumi, separazione stereo di Paula e filtro audio Amiga, comandi, trucchi, 4 slot di salvataggio istantaneo, lingua del gioco.
- **Pannelli delle mosse**: su uno schermo 16:9, ai lati le mosse speciali dei due lottatori (nella selezione, di quello sotto il cursore), con i ritratti presi dalla tua copia del gioco.
- **Mosse speciali con un tasto**: grilletti e dorsali (o Q W E R / 7 8 9 0) eseguono le mosse del pannello, specchiate quando il lottatore guarda a sinistra.
- **Widescreen sperimentale** negli incontri: ogni scenario in memoria è largo 576 pixel, lo schermo ne mostrava 320; ora se ne vedono 416.
- **Tributo Perpetual Craze**: una schermata del titolo facoltativa, in omaggio al nome provvisorio del gioco, *Perpetual Craze*. È pixel art originale fatta per questo progetto (320x256, 32 colori, disegnata da `tools/tribute.py`) e del vecchio titolo prende solo il nome.
- **Comodità**: salto di loghi e introduzione, caricamenti veloci, un tasto salta le attese sulla musica CD, **riquadro della pausa** (l'originale si ferma senza mostrare nulla, e un tasto abbandona l'incontro!).
- **Trucchi** dal menu: *Super Fightin' Spirit* (Jenshi Yamamoto e Shiro Asuka; evita anche il blocco della versione CD), *Super Deformed Power*, *JUDGE*.
- **Scheda EXTRA**: copertina fronte e retro, disco e manuale, che il setup può copiare per te.
- **Un vero installer**: gli indichi l'immagine del CD e giochi.
- **Interfaccia in italiano e inglese**, il gioco in inglese, italiano o tedesco.

| | |
|:-:|:-:|
| ![Menu F1](docs/menu.jpg) | ![Tributo Perpetual Craze](docs/tribute.jpg) |
| ![Widescreen](docs/widescreen.jpg) | ![Pausa](docs/pause.jpg) |

## Come si gioca

1. Scarica l'[ultima release](https://github.com/kingpinzero/Fightin-Spirit-Perpetual-Craze/releases) per Windows o Linux ed estraila.
2. Avvia **FightinSpirit-Setup**.
   - Indica il file `.cue` della tua immagine BIN/CUE di Fightin' Spirit CD32.
   - Scegli dove installarlo, la lingua del gioco e il collegamento sul desktop.
   - Se vuoi, dagli le scansioni di copertina, disco e manuale per la scheda EXTRA. Su Hall of Light ci sono quelle del CD32 ([Scans](https://amiga.abime.net/games/view/fightin-spirit#scans): clic destro sull'immagine e "Salva immagine con nome"); il manuale è il PDF multilingua della versione AGA nella sezione *Manuals*, uguale a quello del CD32.
3. Installa, poi Gioca. Il setup copia dalla tua immagine i file del gioco e le tracce audio (circa 560 MB); dopo l'immagine non serve più. Per disinstallare basta cancellare la cartella.

Su Linux servono SDL2 (`libsdl2-2.0-0`) e zenity per le finestre di scelta dei file. Gli eseguibili della release sono compilati su Ubuntu 24.04 (glibc 2.39).

### Lingua

L'interfaccia (setup, menu F1, pannelli delle mosse, riquadro della pausa) è in **italiano o inglese**, il gioco in **inglese, italiano o tedesco**: sono due impostazioni separate.
- Il setup parte nella lingua del sistema; il pulsante in alto a destra la cambia, e la lingua del gioco la segue se non la cambi tu.
- Nel gioco: **F1 → Sistema → Lingua dell'interfaccia** (subito) e **Lingua del gioco** (al prossimo avvio).

### Musiche Amiga

Gli incontri possono avere le musiche della **versione floppy (ECS)** al posto delle tracce del CD. Al punto 5 del setup scegli una delle **tue** immagini ADF (gli altri dischi li cerca nella stessa cartella) o la cartella di un'installazione WHDLoad (sperimentale): il setup estrae le 12 musiche degli stage e la replay originale del floppy (su un gioco già installato il pulsante diventa *AGGIORNA* e il CD non serve). Si cambiano in *F1 → Audio → Musica degli stage*, anche durante un incontro. La replay gira su un contesto 68k e canali Paula tutti suoi: i tempi del gioco non cambiano.

### Comandi

| | Giocatore 1 | Giocatore 2 | Joypad |
|---|---|---|---|
| Direzioni | frecce | I J K L | croce / levetta sinistra |
| Rosso / Blu / Giallo / Verde | Z X C V | 1 2 3 4 | A B X Y |
| L / R | A / S | 5 / 6 | LB / RB |
| Play | Invio / Spazio | Backspace | Start |
| Mosse speciali 1-4 | Q W E R | 7 8 9 0 | LT / RT (LB / RB configurabili) |

F1 o Esc menu · F2 immagine classica / rimasterizzata · F5 / F9 salva / carica lo stato · F11 schermo intero · F12 screenshot · P pausa.

## Compilare

Linux, con gcc, SDL2 e python3:

```sh
make            # FightinSpirit e FightinSpirit-Setup
```

Windows, compilato da Linux con mingw-w64 e il [pacchetto di sviluppo SDL2 per mingw](https://github.com/libsdl-org/SDL/releases):

```sh
make windows SDLW=percorso/SDL2-2.30.x/x86_64-w64-mingw32
```

### Versione ricompilata

Il ricompilatore lavora sulla tua copia: installa prima il gioco con il setup, poi:

```sh
python3 tools/prepare.py percorso/FightinSpirit_data     # scompatta i moduli del gioco in work/unp
FS_ISO=percorso/FightinSpirit_data python3 tools/gen.py  # li traduce in C in gen/
make recomp                                              # oppure: make recomp-windows SDLW=...
```

`gen/` e `work/` contengono codice del gioco: git li ignora e non vanno mai pubblicati. Il codice che il gioco scompatta durante l'introduzione non viene tradotto e resta interpretato.

## Come funziona

- `tools/m68k2c.py` traduce il codice 68020 in C, una funzione per blocco, calcolando i flag solo quando vengono letti. Ogni blocco porta l'hash dei suoi byte: gli overlay caricati allo stesso indirizzo (il gioco alterna a 0x2db88 il menu, i tre motori degli incontri, il logo e il finale) si riconoscono durante l'esecuzione, e il codice non tradotto passa all'interprete [Musashi](https://github.com/kstenerud/Musashi).
- `src/hle.c` sostituisce le librerie di AmigaOS che il gioco chiama (exec, dos, graphics, lowlevel, nonvolatile, cd.device…), con i caricamenti, la memoria di salvataggio del CD32 e i tempi dell'audio CD.
- `src/chipset.c` è il chipset AGA: copper con i tempi orizzontali, bitplane fino a 8 con HAM, EHB e dual playfield, sprite, blitter con tempi realistici (la logica del gioco gira a 25 Hz, come sulla macchina vera), Paula, i CIA e il protocollo seriale del pad CD32.
- `src/frontend.c`, `src/menu.c`, `src/gl.c` sono il remaster: OpenGL 3.3 con lo shader CRT, il menu F1, pannelli, widescreen, tributo e il resto. `src/setup.c` è l'installer.

## Crediti

- **Fightin' Spirit**: Light Shock Software, 1996. Codice Dario Merola, grafica Giacinto Platania, musica Davide Busetta e Marcus Cotterell. Il gioco, il nome e la grafica appartengono ai rispettivi proprietari; il progetto non è affiliato con loro.
- Remaster: **kingpinzero**, con Claude (Anthropic).
- Del nome provvisorio *Perpetual Craze* racconta Massimiliano Calamai nell'intervista su [Retrogaming Planet](https://www.retrogamingplanet.it/amarcord-come-nacque-fightin-spirit-per-amiga/).
- Scansioni e informazioni: [Hall of Light](https://amiga.abime.net/games/view/fightin-spirit).
- Il filtro CRT e la struttura del menu vengono dal nostro [Pray for Death: Dead Again](https://github.com/kingpinzero/DEADAGAIN).

## Ringraziamenti

Un enorme grazie ai tester **Tony Falconeri** e **Luca Panaccione**.

## Altri progetti dello stesso autore

* **[SSF2T DOS Edition Remastered](https://github.com/kingpinzero/SSF2T-DOS-Edition-Remastered)**: il dimenticato *Super Street Fighter II Turbo* per PC CD-ROM del 1995, nativo su Windows
* **[Pray for Death: Dead Again](https://github.com/kingpinzero/DEADAGAIN)**: il picchiaduro DOS del 1996, ricompilato staticamente per Windows e Linux
* **[Gekido Collection](https://github.com/kingpinzero/Gekido-Collection)**: *Gekido: Urban Fighters* (PS1) e *Gekido Advance* (GBA), ricompilati, con launcher ed extra
* **[TOTO: Prism Arts Rally Collection](https://github.com/kingpinzero/TOTO)**: *Rally de Africa* e *Rally de Europe* (PS1), ricompilati per Windows
* **[KZ Release Tracker](https://github.com/kingpinzero/kz-release-tracker)**: una piccola app per Windows che segue le ultime release dei progetti che ti interessano
* **[Dogana](https://github.com/kingpinzero/Dogana)**: una piccola app per Windows che controlla un file scaricato prima di aprirlo, con VirusTotal e i cataloghi No-Intro e Redump

## Licenze

Il codice del progetto è rilasciato con licenza MIT (vedi `LICENSE`).
Codice di terze parti: il core 68000 [Musashi](https://github.com/kstenerud/Musashi) (MIT, Karl Stenerud; modificato) con la sua SoftFloat (John R. Hauser, licenza libera, vedi `Musashi/softfloat`), SDL2 (zlib), stb_image / stb_image_write / stb_truetype (pubblico dominio / MIT), i font Anton e Barlow Semi Condensed (SIL Open Font License, vedi `third/`). Le scritte del logo e del tributo partono da Bungee (David Jonathan Ross) e Knewave (Tyler Finck), entrambi SIL Open Font License; il logo lo disegna `tools/logo.py`.
