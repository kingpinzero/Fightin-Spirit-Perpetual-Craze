<p align="center"><img src="docs/logo.png" alt="Fightin' Spirit - CD32 Remaster - Perpetual Craze tribute" width="640"></p>

<p align="center"><b>Fightin' Spirit CD32, native on Windows and Linux.</b><br>
The Italian cult fighting game by Light Shock (1996), the Windows version that never came out.<br>
Bring your own copy of the CD: no game data or game code is in this repository or in the releases.</p>

<p align="center"><a href="README.it.md">Leggi in italiano</a></p>

![A fight with the move panels](docs/fight.jpg)

<p align="center"><a href="https://www.paypal.com/donate?business=9AU7V4X7P2UEN&no_recurring=0&currency_code=EUR&item_name=To+support+more+projects+and+development+costs.+Anything+helps%2C+even+a+coffee%21+Thanks+from+the+bottom+of+my+heart%21"><img src="https://www.paypalobjects.com/en_US/IT/i/btn/btn_donateCC_LG.gif" alt="Donate with PayPal"></a><br>
<i>Enjoying it? Support the development of this and future projects with a donation, even just a coffee ☕ Thank you from the bottom of my heart ❤️</i></p>

## What it is

Fightin' Spirit came out in 1996 for Amiga (ECS and AGA) and CD32. This project makes it run natively on a PC: the 68020 code of the CD32 release is executed by our own runtime, with a reimplementation of the parts of AmigaOS and of the CD32 hardware (AGA chipset, copper, blitter, Paula, CD audio, the 7-button CD32 pad) that the game uses. There is no emulator and no Kickstart ROM to provide.

The game code was **statically recompiled to C** (68020 → C, one function per basic block) and verified instruction by instruction against an interpreter in lockstep: 0 differences over 78 million blocks. The public release runs the same code through the interpreter core, so that the binaries contain nothing from the game; you can build the recompiled version yourself from your own CD (see below). The two run at the same speed and behave the same.

## Features

- **The full game** with CD music, the CD32 pad with all its buttons (set *PLY CONTROL* to *CD32* in the game options), keyboard and any XInput/SDL gamepad, two players.
- **An F1 menu themed on the game** (or Back+Start on the pad): video filters (sharp, smooth, scanlines, CRT and CRT Trinitron with curvature, phosphor mask, glow, xBR smooth pixel art with or without scanlines, LCD, PAL composite TV), aspect ratio, volumes, Paula stereo separation and the Amiga audio filter, controls, cheats, 4 save-state slots, the game language.
- **Move panels**: on a 16:9 screen, both sides show the special moves of the two fighters (of the one under the cursor on the select screen), with the portraits taken from your copy of the game.
- **One-button special moves**: triggers and shoulder buttons (or Q W E R / 7 8 9 0) play the moves of the panel, mirrored when the fighter faces left.
- **Experimental widescreen** in the fights: each stage is 576 pixels wide in memory, the screen showed 320; you now see 416.
- **Perpetual Craze tribute**: an optional title screen that pays homage to the game's pre-release name, *Perpetual Craze*. It is original pixel art made for this project (320x256, 32 colours, drawn by `tools/tribute.py`) and takes only the name from the old title.
- **Quality of life**: skip logos and intro, fast loading, one button skips the waits on the CD music, a **pause box** (the original pauses without showing anything, and one button quits the fight!).
- **Cheats** from the menu: *Super Fightin' Spirit* (Jenshi Yamamoto and Shiro Asuka; it also avoids the freeze of the CD version), *Super Deformed Power*, *JUDGE*.
- **EXTRA tab**: box front and back, disc and manual, which the setup can copy for you.
- **A real installer**: point it at your CD image and play.
- **English and Italian interface**, the game in English, Italian or German.

| | |
|:-:|:-:|
| ![F1 menu](docs/menu.jpg) | ![Perpetual Craze tribute](docs/tribute.jpg) |
| ![Widescreen](docs/widescreen.jpg) | ![Pause box](docs/pause.jpg) |

## How to play

1. Download the [latest release](https://github.com/kingpinzero/Fightin-Spirit-Perpetual-Craze/releases) for Windows or Linux and unpack it.
2. Run **FightinSpirit-Setup**.
   - Point it at the `.cue` file of your Fightin' Spirit CD32 image (BIN/CUE).
   - Choose where to install it, the game language and the desktop shortcut.
   - Optionally, give it the box, disc and manual scans for the EXTRA tab. Hall of Light has the CD32 ones ([Scans](https://amiga.abime.net/games/view/fightin-spirit#scans), right click on the picture and save it); the manual is the multilingual PDF of the AGA version in the *Manuals* section, the same as the CD32 one.
3. Install, then Play. The setup copies the game files and the CD audio tracks from your image (about 560 MB); after that the image is no longer needed. To uninstall, delete the folder.

Linux needs SDL2 (`libsdl2-2.0-0`) and zenity for the file dialogs. The release binaries are built on Ubuntu 24.04 (glibc 2.39).

### Language

The interface (setup, F1 menu, move panels, pause box) is in **English or Italian**, and the game itself in **English, Italian or German**: two separate settings.
- The setup starts in your system language; the button at its top right switches it, and the game language follows it unless you change it.
- In the game: **F1 → System → Interface language** (applied at once) and **Game language** (on the next start).

### Amiga music

Fights can play the music of the **floppy (ECS) version** instead of the CD tracks. At step 5 of the setup pick one of **your** ADF images (the other disks are found in the same folder) or a WHDLoad install folder (experimental): the setup extracts the 12 stage tunes and the original floppy replay routine (on an existing install the button becomes *UPDATE* and no CD is needed). Switch with *F1 → Audio → Stage music*, even mid-fight. The replay runs on its own 68k context and Paula channels, so the game timing is untouched.

### Controls

| | Player 1 | Player 2 | Gamepad |
|---|---|---|---|
| Directions | arrows | I J K L | d-pad / left stick |
| Red / Blue / Yellow / Green | Z X C V | 1 2 3 4 | A B X Y |
| L / R | A / S | 5 / 6 | LB / RB |
| Play | Enter / Space | Backspace | Start |
| Special moves 1-4 | Q W E R | 7 8 9 0 | LT / RT (LB / RB configurable) |

F1 or Esc menu · F2 classic / remastered picture · F5 / F9 save / load state · F11 fullscreen · F12 screenshot · P pause.

## Building

Linux, with gcc, SDL2 and python3:

```sh
make            # FightinSpirit and FightinSpirit-Setup
```

Windows, cross-compiled with mingw-w64 and the [SDL2 mingw development package](https://github.com/libsdl-org/SDL/releases):

```sh
make windows SDLW=path/to/SDL2-2.30.x/x86_64-w64-mingw32
```

### Recompiled build

The recompiler works on your own copy: install the game with the setup first, then:

```sh
python3 tools/prepare.py path/to/FightinSpirit_data     # unpacks the game modules into work/unp
FS_ISO=path/to/FightinSpirit_data python3 tools/gen.py  # translates them to C in gen/
make recomp                                             # or: make recomp-windows SDLW=...
```

`gen/` and `work/` contain game code: they are ignored by git and must never be published. The code the game unpacks at run time for its intro is not translated and is interpreted.

## How it works

- `tools/m68k2c.py` translates the 68020 code to C, one function per basic block, with condition codes computed only when they are read. Every block carries a hash of its bytes: overlays loaded at the same address (the game swaps its main menu, its three fight engines, the logo and the ending at 0x2db88) are told apart at run time, and code not translated falls back to the [Musashi](https://github.com/kstenerud/Musashi) interpreter.
- `src/hle.c` replaces the AmigaOS libraries the game calls (exec, dos, graphics, lowlevel, nonvolatile, cd.device…), with loading, the CD32 save memory and the CD audio timing.
- `src/chipset.c` is the AGA chipset: copper with horizontal timing, bitplanes up to 8 with HAM, EHB and dual playfield, sprites, a blitter with realistic timing (the game runs its logic at 25 Hz, as on the real machine), Paula, the CIAs and the serial protocol of the CD32 pad.
- `src/frontend.c`, `src/menu.c`, `src/gl.c` are the remaster: OpenGL 3.3 with the CRT shader, the F1 menu, panels, widescreen, tribute and the rest. `src/setup.c` is the installer.

## Credits

- **Fightin' Spirit**: Light Shock Software, 1996. Code Dario Merola, graphics Giacinto Platania, music Davide Busetta and Marcus Cotterell. The game, its name and its graphics belong to their owners; this project is not affiliated with them.
- Remaster: **kingpinzero**, with Claude (Anthropic).
- The pre-release name *Perpetual Craze* is told by Massimiliano Calamai in an interview on [Retrogaming Planet](https://www.retrogamingplanet.it/amarcord-come-nacque-fightin-spirit-per-amiga/).
- Scans and information: [Hall of Light](https://amiga.abime.net/games/view/fightin-spirit).
- The CRT filter and the menu structure come from our [Pray for Death: Dead Again](https://github.com/kingpinzero/DEADAGAIN).

## Thanks

A huge thank you to the testers **Tony Falconeri** and **Luca Panaccione**.

## More projects by the same author

* **[SSF2T DOS Edition Remastered](https://github.com/kingpinzero/SSF2T-DOS-Edition-Remastered)**: the forgotten 1995 PC CD-ROM *Super Street Fighter II Turbo*, native on Windows
* **[Pray for Death: Dead Again](https://github.com/kingpinzero/DEADAGAIN)**: the 1996 DOS fighting game, statically recompiled for Windows and Linux
* **[Gekido Collection](https://github.com/kingpinzero/Gekido-Collection)**: *Gekido: Urban Fighters* (PS1) and *Gekido Advance* (GBA), recompiled, with a launcher and extras
* **[TOTO: Prism Arts Rally Collection](https://github.com/kingpinzero/TOTO)**: *Rally de Africa* and *Rally de Europe* (PS1), recompiled for Windows
* **[KZ Release Tracker](https://github.com/kingpinzero/kz-release-tracker)**: a tiny Windows app that follows the latest releases of the projects you care about
* **[Dogana](https://github.com/kingpinzero/Dogana)**: a tiny Windows app that checks a downloaded file before you open it, with VirusTotal and the No-Intro and Redump catalogues

## Licenses

The code of this project is released under the MIT license (see `LICENSE`).
Third-party code: [Musashi](https://github.com/kstenerud/Musashi) 68000 core (MIT, Karl Stenerud; patched) with its SoftFloat (John R. Hauser, free license, see `Musashi/softfloat`), SDL2 (zlib), stb_image / stb_image_write / stb_truetype (public domain / MIT), the fonts Anton and Barlow Semi Condensed (SIL Open Font License, see `third/`). The lettering of the logo and of the tribute screen starts from Bungee (David Jonathan Ross) and Knewave (Tyler Finck), both SIL Open Font License; the logo is drawn by `tools/logo.py`.
