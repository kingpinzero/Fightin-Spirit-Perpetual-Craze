FIGHTIN' SPIRIT CD32 - Perpetual Craze Edition, version 1.3
===========================================================
Native Windows and Linux remaster of the Light Shock fighting game (1996).
The program contains no game data and no game code: everything is read from
YOUR CD image (.cue + .bin).

FEATURES
- The full game with CD music, the 7-button CD32 pad (set PLY CONTROL to CD32
  in the game options), keyboard and gamepads.
- F1 menu with video filters (scanlines, CRT, xBR, LCD, PAL composite), audio options, controls,
  cheats, EXTRA tab, save states (4 slots), interface and game language.
- Side panels with the special moves of both fighters (16:9 window).
- One-button special moves (triggers, shoulders, Q W E R / 7 8 9 0).
- Experimental widescreen in the fights, crop of the black border.
- Original title logo or "Perpetual Craze" (the game's pre-release name).
- Skip logos, intro, loading and the waits on the CD music.
- Pause box (the original pauses without showing anything: a button resumes,
  Blue quits the fight).
- Cheats: Super Fightin' Spirit (Jenshi and Shiro), SD Power, JUDGE.

INSTALLATION
1. Unpack the zip and run FightinSpirit-Setup.exe.
2. Pick the .cue file of your Fightin' Spirit CD32 BIN/CUE image (or drop it
   on the window), the install folder, the game language and, if you like,
   the desktop shortcut.
3. Install, then Play. The setup copies the program and takes the game files
   and the audio tracks from your CD (about 560 MB): neither the setup nor the
   program contain game data. After the install the CD image is not needed.
   FightinSpirit.exe alone also asks for the .cue on its first start and
   installs the data next to itself.
   To uninstall, delete the folder.

AMIGA MUSIC (floppy version)
  Fights can use the music of the floppy (ECS) version instead of the CD
  tracks. You need YOUR disks: the 4 ADF images (pick one at step 5 of the
  setup, the others are searched in the same folder) or the folder of a
  WHDLoad install (experimental). The setup extracts the 12 stage tunes and their original
  replay routine; for a game already installed step 5 is enough (the button
  becomes UPDATE, no CD needed).
  Choose it in F1 > Audio > Stage music: CD audio or Amiga (floppy), even in
  the middle of a fight. The tunes play with the floppy replay on a separate
  processor and Paula; volume and stereo separation follow the menu. The
  floppy has no own tune for stages J and K: K uses I's, J uses K's. Intro,
  menus and endings stay the CD ones.

LANGUAGE
  The setup starts in the Windows language (Italian or English); the button
  at the top right switches it. There are two separate languages:
  - interface language (setup, F1 menu, panels, pause box): Italian or
    English, in F1 > System > Interface language, applied at once;
  - game language (the texts on the CD): English, Italian or German, chosen in
    the setup or in F1 > System > Game language, on the next start.

LINUX (64 bit)
  Unpack the Linux .tar.gz and run ./FightinSpirit-Setup. It needs SDL2
  (package libsdl2-2.0-0) and zenity for the file dialogs; built on Ubuntu
  24.04 (glibc 2.39 or later). The setup creates the shortcut in the
  applications menu and on the desktop.

BOX, DISC AND MANUAL (EXTRA tab of the F1 menu)
  In the setup (step 4) you can pick the box front and back, the disc scan and
  the manual. The CD32 scans are on Hall of Light,
  https://amiga.abime.net/games/view/fightin-spirit (Scans section: right
  click on the picture, "Save image as"); the manual is the multilingual PDF
  of the Manuals section (AGA version, the same as the CD32 one).
  They can also be added later in the FightinSpirit_data\extra folder (PNG,
  JPG or PDF; they are sorted by file name).

CONTROLS (CD32 pad)
                 Player 1             Player 2
  Directions     arrows               I J K L
  Red            Z                    1
  Blue           X                    2
  Yellow         C                    3
  Green          V                    4
  L / R          A / S                5 / 6
  Play (start)   Enter or Space       Backspace
  Special moves  Q W E R              7 8 9 0

  XInput/SDL gamepads: A=red  B=blue  X=yellow  Y=green  LB/RB=L/R
  Start=Play, LT/RT special moves 1 and 2, d-pad or left stick. In F1 >
  Controls you choose which player each pad controls. In the game options set
  "PLY1/PLY2 CONTROL" to CD32 to get all the buttons.

F1 MENU (settings)
  F1 or Esc, or Back+Start / right stick click on the pad.
  Tab / LB RB: tab   Up/Down: select   Left/Right: change   Enter / A: confirm
  The game pauses while the menu is open. The settings are kept in fs.ini
  next to the program.

HOTKEYS
  F1 / Esc         settings menu
  F2               classic / remastered picture
  F5 / F9          save / load state (slot chosen in the menu)
  F11 or Alt+Enter fullscreen
  F12              screenshot (FightinSpirit_data\screenshot folder)
  P or Pause       pause

FILES
  FightinSpirit_data\log.txt     log (useful if something goes wrong)
  FightinSpirit_data\saves\      CD32 saves and save states (stato1..4.fss)
  fs.ini                         F1 menu settings

HOW IT WORKS
The AGA chipset, Paula, the CIAs, the CD32 pad and the parts of AmigaOS the
game uses are reimplemented by the program. The game's 68020 code runs on the
release's interpreter (Musashi); the version statically recompiled to C can
be built from your own CD (see the README on GitHub).

ORIGINAL CHEATS (entered as the name in the high score table)
  "VIDEO GIRL"  Super Fightin' Spirit (two more fighters)
  "SD POWER"    Super Deformed Power
  "JUDGE"       (in the game's code table)
  "CHEATER "    (with the trailing space) ending sequence
  Or: in the options highlight EXIT and hold right until the screen flashes
  (Super mode). Super mode also avoids the known freeze of the CD32 version.

KNOWN LIMITS
- The image must be a .cue with one .bin file per track (like the Redump
  dumps). Single-.bin images are not supported.

CREDITS
  Fightin' Spirit (c) 1996 Light Shock Software / neo Software.
  SDL2 - Simple DirectMedia Layer (zlib license), https://libsdl.org
  Fonts Anton and Barlow Semi Condensed (SIL Open Font License, OFL-*.txt)
  CRT filters and menu structure from the Pray for Death: Dead Again remaster
  Musashi 68000 emulator (c) Karl Stenerud.
  Testing: a huge thank you to Tony Falconeri and Luca Panaccione.
