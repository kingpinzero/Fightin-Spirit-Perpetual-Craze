# Fightin' Spirit CD32 - native remaster
#   make                 Linux: FightinSpirit + FightinSpirit-Setup (68020 interpreted, no game code inside)
#   make windows         Windows: FightinSpirit.exe + FightinSpirit-Setup.exe (mingw-w64, SDLW = SDL2 mingw dev package)
#   make recomp          Linux, statically recompiled: needs gen/*.c made from YOUR copy (see README, "Recompiled build")
#   make recomp-windows  the same for Windows
#   make headless        fs_interp / fs_recomp: command-line runners for testing and verification
CC      ?= gcc
CFLAGS   = -O2 -Wall -Wno-unused-function -Wno-misleading-indentation -Wno-parentheses -Isrc -IMusashi
SDLCF    = `sdl2-config --cflags`
SDLLIB   = `sdl2-config --libs`
MUS      = Musashi/m68kcpu.o Musashi/m68kops.o Musashi/m68kdasm.o Musashi/softfloat.o
CORE     = src/machine.o src/hle.o src/chipset.o src/amusic.o src/profile.o
FESRC    = src/frontend.c src/install.c src/settings.c src/menu.c src/gl.c src/fonts_data.c src/tribute_data.c src/setup_art.c src/lang.c
GEN      = $(patsubst %.c,%.o,$(wildcard gen/*.c))

all: FightinSpirit FightinSpirit-Setup

Musashi/m68k%.o: Musashi/m68k%.c
	$(CC) -O2 -w -IMusashi -c $< -o $@
Musashi/softfloat.o: Musashi/softfloat/softfloat.c
	$(CC) -O2 -w -IMusashi -c $< -o $@
src/%.o: src/%.c src/machine.h
	$(CC) $(CFLAGS) -c $< -o $@
gen/%.o: gen/%.c src/rt.h src/machine.h
	$(CC) -O1 -w -Isrc -c $< -o $@
src/machine_fe.o: src/machine.c src/machine.h
	$(CC) $(CFLAGS) -DFRONTEND -c $< -o $@

FightinSpirit: $(FESRC) src/machine_fe.o src/hle.o src/chipset.o src/amusic.o src/recomp_stub.o $(MUS)
	$(CC) -O2 -w -Isrc -IMusashi $(SDLCF) -DFRONTEND $(FESRC) src/machine_fe.o src/hle.o src/chipset.o src/amusic.o src/recomp_stub.o $(MUS) $(SDLLIB) -lm -o $@
FightinSpirit-recomp: $(FESRC) src/machine_fe.o src/hle.o src/chipset.o src/amusic.o src/recomp.o $(GEN) $(MUS)
	$(CC) -O2 -w -Isrc -IMusashi $(SDLCF) -DFRONTEND $(FESRC) src/machine_fe.o src/hle.o src/chipset.o src/amusic.o src/recomp.o $(GEN) $(MUS) $(SDLLIB) -lm -o $@
FightinSpirit-Setup: src/setup.c src/setup_art.c src/install.c src/fonts_data.c src/lang.c src/amiga_import.c src/lsunpack.c
	$(CC) -O2 -w -Isrc $(SDLCF) $^ $(SDLLIB) -lm -o $@
recomp: FightinSpirit-recomp

headless: fs_interp fs_recomp
fs_interp: $(CORE) src/recomp_stub.o $(MUS)
	$(CC) -o $@ $^ -lm
fs_recomp: $(CORE) src/recomp.o $(GEN) $(MUS)
	$(CC) -o $@ $^ -lm

# ---- Windows (mingw-w64)
WCC     ?= x86_64-w64-mingw32-gcc
WINDRES ?= x86_64-w64-mingw32-windres
SDLW    ?= SDL2-mingw/x86_64-w64-mingw32
WFLAGS   = -O2 -Isrc -IMusashi -I$(SDLW)/include/SDL2 -DFRONTEND -Dmain=SDL_main
WLIBS    = -L$(SDLW)/lib -lmingw32 -lSDL2main -lSDL2 -mwindows -lcomdlg32 -lole32 -static-libgcc
WMUS     = wbuild/m68kcpu.o wbuild/m68kops.o wbuild/m68kdasm.o wbuild/softfloat.o
WFE      = wbuild/frontend.o wbuild/install.o wbuild/machine.o wbuild/hle.o wbuild/chipset.o wbuild/amusic.o wbuild/settings.o wbuild/menu.o wbuild/gl.o wbuild/fonts_data.o wbuild/tribute_data.o wbuild/setup_art.o wbuild/lang.o
WGEN     = $(patsubst gen/%.c,wbuild/gen_%.o,$(wildcard gen/*.c))
wbuild/gen_%.o: gen/%.c src/rt.h src/machine.h
	@mkdir -p wbuild; $(WCC) -O1 -w -Isrc -c $< -o $@
wbuild/%.o: src/%.c src/machine.h src/rt.h src/settings.h
	@mkdir -p wbuild; $(WCC) $(WFLAGS) -w -c $< -o $@
wbuild/m68k%.o: Musashi/m68k%.c
	@mkdir -p wbuild; $(WCC) -O2 -w -IMusashi -c $< -o $@
wbuild/softfloat.o: Musashi/softfloat/softfloat.c
	@mkdir -p wbuild; $(WCC) -O2 -w -IMusashi -c $< -o $@
wbuild/icon.o: win/icon.rc win/icon.ico
	@mkdir -p wbuild; $(WINDRES) --include-dir win win/icon.rc -O coff -o $@

windows: FightinSpirit.exe FightinSpirit-Setup.exe
FightinSpirit.exe: $(WFE) wbuild/recomp_stub.o $(WMUS) wbuild/icon.o
	$(WCC) -o $@ $^ $(WLIBS)
FightinSpirit-recomp.exe: $(WFE) wbuild/recomp.o $(WGEN) $(WMUS) wbuild/icon.o
	$(WCC) -o $@ $^ $(WLIBS)
recomp-windows: FightinSpirit-recomp.exe
FightinSpirit-Setup.exe: src/setup.c src/setup_art.c src/install.c src/fonts_data.c src/lang.c src/amiga_import.c src/lsunpack.c wbuild/icon.o
	$(WCC) -O2 -Isrc -I$(SDLW)/include/SDL2 -w -o $@ $^ $(WLIBS) -lshell32 -luuid

clean:
	rm -rf wbuild src/*.o gen/*.o Musashi/*.o FightinSpirit FightinSpirit-recomp FightinSpirit-Setup fs_interp fs_recomp *.exe
.PHONY: all recomp recomp-windows windows headless clean
