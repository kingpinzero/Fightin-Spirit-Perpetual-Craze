/* lang.c - lingua dell'interfaccia (menu, pannelli, pausa, setup): italiano o inglese.
 * I testi sono scritti in italiano nel codice; tr() restituisce la traduzione inglese quando serve.
 * La lingua del GIOCO (testi del CD) e' un'altra impostazione. */
#include <string.h>
#include <SDL.h>
int ui_lang;   /* 0 = italiano, 1 = inglese */

static const char *const T[][2] = {
 /* schede e aiuti */
 { "COMANDI", "CONTROLS" }, { "TRUCCHI", "CHEATS" }, { "SISTEMA", "SYSTEM" },
 { "Tab / LB RB: scheda      Su/Giu: scegli      Sx/Dx: cambia      Invio / A: conferma      F1 / Esc / B: chiudi",
   "Tab / LB RB: tab      Up/Down: select      Left/Right: change      Enter / A: confirm      F1 / Esc / B: close" },
 { "Tab / LB RB: scheda      Frecce: scegli      Invio / A: guarda      F1 / Esc / B: chiudi",
   "Tab / LB RB: tab      Arrows: select      Enter / A: view      F1 / Esc / B: close" },
 { "Frecce: sposta   Invio / A: riduci   Esc / B: indietro", "Arrows: move   Enter / A: zoom out   Esc / B: back" },
 { "Sx/Dx: precedente/successiva   Invio / A: ingrandisci   Esc / B: indietro", "Left/Right: previous/next   Enter / A: zoom in   Esc / B: back" },
 /* valori */
 { "S\xc3\xac", "Yes" }, { "Spento", "Off" }, { "Mossa 1", "Move 1" }, { "Mossa 2", "Move 2" }, { "Mossa 3", "Move 3" }, { "Mossa 4", "Move 4" },
 { "Tasto L / R del CD32", "CD32 L / R button" }, { "Finestra", "Window" }, { "Schermo intero", "Fullscreen" },
 { "4:3 multipli interi", "4:3 integer scale" }, { "Adatta alla finestra", "Fit to window" }, { "Nitido", "Sharp" }, { "Morbido", "Smooth" },
 { "Rimasterizzata", "Remastered" }, { "Classica (1996)", "Classic (1996)" }, { "Fightin' Spirit (originale)", "Fightin' Spirit (original)" },
 { "Perpetual Craze (tributo)", "Perpetual Craze (tribute)" }, { "Automatico (come il CD32)", "Automatic (as on the CD32)" },
 { "Nessuno", "None" }, { "Giocatore 1", "Player 1" }, { "Giocatore 2", "Player 2" },
 /* messaggi del menu */
 { "Premi di nuovo Invio per uscire", "Press Enter again to quit" },
 { "Premi di nuovo Invio per riavviare il gioco dal principio", "Press Enter again to restart the game from the beginning" },
 { "Impostazioni predefinite ripristinate (trucchi, lingua e schermo restano come sono)", "Defaults restored (cheats, languages and screen are kept)" },
 /* VIDEO */
 { "Schermo", "Screen" }, { "Modalit\xc3\xa0", "Mode" }, { "Proporzioni", "Aspect ratio" }, { "Sincronizzazione verticale", "Vertical sync" },
 { "Filtro ed effetti CRT", "Filter and CRT effects" }, { "Filtro", "Filter" }, { "Intensit\xc3\xa0 scanline", "Scanline strength" },
 { "Curvatura (CRT)", "Curvature (CRT)" }, { "Maschera fosfori (CRT)", "Phosphor mask (CRT)" }, { "Bagliore (CRT)", "Glow (CRT)" }, { "Vignettatura (CRT)", "Vignette (CRT)" },
 /* REMASTER */
 { "Immagine", "Picture" }, { "Immagine (F2)", "Picture (F2)" }, { "Logo del titolo", "Title logo" }, { "Incontri", "Fights" },
 { "Pannelli delle mosse ai lati (finestra larga)", "Move panels at the sides (wide window)" },
 { "Widescreen (sperimentale, spegne i pannelli)", "Widescreen (experimental, turns the panels off)" },
 { "Ritaglia il bordo nero sopra l'HUD", "Crop the black border above the HUD" }, { "Tempi", "Timing" },
 { "Salta loghi e introduzione", "Skip logos and intro" }, { "Un tasto salta le attese sulla musica", "A button skips the waits on the music" },
 { "Caricamenti veloci (schermo blu prima dell'incontro)", "Fast loading (blue screen before the fight)" },
 /* AUDIO */
 { "Musica", "Music" }, { "Effetti e voci", "Effects and voices" }, { "Separazione stereo", "Stereo separation" }, { "Filtro audio Amiga", "Amiga audio filter" },
 /* COMANDI */
 { "Il primo pad comanda", "The first pad controls" }, { "Il secondo pad comanda", "The second pad controls" },
 { "Pad CD32 (imposta \"PLY CONTROL\" su CD32 nelle opzioni del gioco)", "CD32 pad (set \"PLY CONTROL\" to CD32 in the game options)" },
 { "Rosso / Blu / Giallo / Verde", "Red / Blue / Yellow / Green" }, { "pad A B X Y   -   tastiera Z X C V   |   1 2 3 4", "pad A B X Y   -   keyboard Z X C V   |   1 2 3 4" },
 { "pad LB RB Start   -   tastiera A S Invio   |   5 6 Backspace", "pad LB RB Start   -   keyboard A S Enter   |   5 6 Backspace" },
 { "Direzioni", "Directions" }, { "croce o levetta   -   frecce   |   I J K L", "d-pad or stick   -   arrows   |   I J K L" },
 { "Menu delle impostazioni", "Settings menu" }, { "F1   -   pad Back + Start o click levetta destra", "F1   -   pad Back + Start or right stick click" },
 { "Mosse speciali con un tasto (le 4 del pannello)", "One-button special moves (the 4 of the panel)" },
 { "Grilletto sinistro (LT)", "Left trigger (LT)" }, { "Grilletto destro (RT)", "Right trigger (RT)" },
 { "Dorsale sinistro (LB)", "Left shoulder (LB)" }, { "Dorsale destro (RB)", "Right shoulder (RB)" }, { "Tastiera: Q W E R  |  7 8 9 0", "Keyboard: Q W E R  |  7 8 9 0" },
 /* TRUCCHI */
 { "Trucchi del gioco (codici della classifica)", "Game cheats (high score codes)" }, { "Codice JUDGE", "JUDGE code" },
 { "Quando si attivano", "When they apply" }, { "nei menu; per spegnerli serve un riavvio", "in the menus; turning them off needs a restart" },
 /* SISTEMA */
 { "Salvataggi istantanei", "Save states" }, { "Salva lo stato (F5)", "Save state (F5)" }, { "Carica lo stato (F9)", "Load state (F9)" },
 { "Lingua", "Language" }, { "Lingua del gioco (al prossimo avvio)", "Game language (on next start)" },
 { "Lingua dell'interfaccia", "Interface language" }, { "Generale", "General" },
 { "Ripristina le impostazioni predefinite", "Restore the defaults" }, { "Riavvia il gioco", "Restart the game" }, { "Esci dal gioco", "Quit the game" },
 { "  (sovrascrive)", "  (overwrites)" }, { "vuoto", "empty" }, { "salvato il %d/%m alle %H:%M", "saved on %d/%m at %H:%M" },
 /* EXTRA */
 { "Nessuna immagine nella cartella FightinSpirit_data\\extra.", "No pictures in the FightinSpirit_data\\extra folder." },
 { "Copertina, disco e manuale si possono scaricare da Hall of Light:", "Box, disc and manual can be downloaded from Hall of Light:" },
 { "amiga.abime.net/games/view/fightin-spirit  (sezioni Scans e Manuals, versione CD32)", "amiga.abime.net/games/view/fightin-spirit  (Scans and Manuals sections, CD32 version)" },
 { "Mettile nella cartella (PNG, JPG o il PDF del manuale) oppure indicale nel setup.", "Put them in the folder (PNG, JPG or the manual's PDF) or pick them in the setup." },
 { "L'ordine segue il nome: 01_copertina.jpg, 02_retro.jpg, 10_manuale.pdf ...", "They are sorted by name: 01_front.jpg, 02_back.jpg, 10_manual.pdf ..." },
 { "Copertina fronte", "Box front" }, { "Copertina retro", "Box back" }, { "Disco", "Disc" }, { "Manuale", "Manual" },
 /* pannelli e pausa */
 { "IN SALTO", "JUMPING" }, { "CONSIGLI", "TIPS" }, { "MOSSE SPECIALI", "SPECIAL MOVES" }, { "GIOCATORE 1", "PLAYER 1" }, { "GIOCATORE 2", "PLAYER 2" }, { "SELEZIONE", "SELECT" },
 { "F1 o Back+Start: menu delle impostazioni.", "F1 or Back+Start: settings menu." }, { "F5 / F9: salva e carica lo stato.", "F5 / F9: save and load the state." },
 { "Pad CD32: nelle opzioni del gioco imposta PLY CONTROL su CD32 per avere tutti i tasti.", "CD32 pad: set PLY CONTROL to CD32 in the game options to get all the buttons." },
 { "Menu Trucchi: Super Fightin' Spirit con Jenshi e Shiro.", "Cheats menu: Super Fightin' Spirit with Jenshi and Shiro." },
 { "Le mosse speciali compaiono qui quando scegli il personaggio.", "The special moves show up here when you pick a fighter." },
 { "Comandi con il personaggio sul lato destro.", "Commands with the fighter on the right side." },
 { "PAUSA", "PAUSE" }, { "Play o un altro tasto: riprendi", "Play or another button: resume" },
 { "Blu (B sul pad Xbox): abbandona l'incontro", "Blue (B on an Xbox pad): quit the fight" }, { "F1: impostazioni", "F1: settings" },
 { "in salto", "while jumping" }, { "si guida: F avanti, 8+F su, 2+F giu", "steer it: F forward, 8+F up, 2+F down" },
 { "Il suo maestro Kamonji e' stato ucciso da Jenshi: entra nel torneo per vendicarlo.", "His master Kamonji was killed by Jenshi: he enters the tournament to avenge him." },
 { "Sconfitto da Jenshi in un vecchio torneo, cerca la rivincita.", "Beaten by Jenshi in an old tournament, he wants a rematch." },
 { "Mercenario dell'Arizona, ingaggiato dalla Yakuza per eliminare Jenshi.", "A mercenary from Arizona, hired by the Yakuza to take Jenshi out." },
 { "Ex allievo di Shuzar: vuole riprendersi il Bastone d'oro di Okkaido rubato da Jenshi.", "A former pupil of Shuzar: he wants back the Golden Staff of Okkaido that Jenshi stole." },
 { "Motociclista, grande amico di Kento ed ex fidanzato di Sheila.", "A biker, Kento's close friend and Sheila's former fiance." },
 { "Ricco impresario, ex capo di un'organizzazione criminale distrutta da Jenshi.", "A rich businessman, once the boss of a crime ring that Jenshi destroyed." },
 { "Maestro della scuola di Orione: si dice che abbia addestrato Jenshi.", "Master of the Orion school: they say he trained Jenshi." },
 { "Agente segreto della CIA, sotto copertura come istruttrice di delfini a Miami.", "A CIA secret agent, undercover as a dolphin trainer in Miami." },
 { "Braccio destro di Jenshi, nato da DNA umano e di tigre nei laboratori Hikawa.", "Jenshi's right hand, made from human and tiger DNA in the Hikawa labs." },
 { "Creatura aggressiva e intelligente, catturata da Jenshi in Amazzonia.", "An aggressive, clever creature that Jenshi captured in the Amazon." },
 { "Ex campione e compagno di Kento alla scuola di Kamonji. Personaggio segreto.", "A former champion, Kento's fellow pupil at Kamonji's school. Secret fighter." },
 { "Capo dell'organizzazione segreta Hikawa e boss finale. Personaggio segreto.", "Head of the secret Hikawa organisation and final boss. Secret fighter." },
 /* messaggi del programma */
 { "Stato salvato nello slot %d", "State saved in slot %d" }, { "Non riesco a scrivere lo slot %d", "Cannot write slot %d" },
 { "Stato dello slot %d caricato", "Slot %d state loaded" }, { "Lo slot %d e' vuoto", "Slot %d is empty" },
 { "Fightin' Spirit CD32 [F1 impostazioni]", "Fightin' Spirit CD32 [F1 settings]" },
 { "Fightin' Spirit CD32 - immagine classica (F2)", "Fightin' Spirit CD32 - classic picture (F2)" },
 { "Fightin' Spirit CD32 - immagine rimasterizzata (F2)", "Fightin' Spirit CD32 - remastered picture (F2)" },
 { "Fightin' Spirit CD32 - stato salvato nello slot %d (F9 per ricaricarlo)", "Fightin' Spirit CD32 - state saved in slot %d (F9 to load it)" },
 { "Fightin' Spirit CD32 - slot %d caricato", "Fightin' Spirit CD32 - slot %d loaded" },
 { "Fightin' Spirit CD32 - installazione", "Fightin' Spirit CD32 - installation" }, { "Fightin' Spirit - installazione: %s", "Fightin' Spirit - installation: %s" },
 { "Scegli il file .cue di Fightin' Spirit (CD32)", "Pick the .cue file of Fightin' Spirit (CD32)" },
 { "Prima esecuzione: scegli il file .cue della tua immagine CD di Fightin' Spirit (CD32).\nI file del gioco vengono copiati nella cartella FightinSpirit_data accanto al programma.",
   "First start: pick the .cue file of your Fightin' Spirit (CD32) CD image.\nThe game files are copied into the FightinSpirit_data folder next to the program." },
 { "Serve l'immagine CD (.cue) per installare il gioco.\nPuoi anche trascinare il .cue sull'eseguibile.", "The CD image (.cue) is needed to install the game.\nYou can also drop the .cue on the program." },
 /* setup */
 { "Serve il file .cue dell'immagine del CD (BIN/CUE).", "The .cue file of the CD image (BIN/CUE) is needed." },
 { "Non riesco ad aprire il file .cue.", "Cannot open the .cue file." },
 { "Questo .cue non sembra quello di Fightin' Spirit CD32 (%d tracce).", "This .cue does not look like Fightin' Spirit CD32 (%d tracks)." },
 { "Trovato: immagine del CD con %d tracce (1 dati, %d audio) in %d file.", "Found: CD image with %d tracks (1 data, %d audio) in %d files." },
 { "Copio il programma...", "Copying the program..." },
 { "Non trovo il programma del gioco accanto al setup, oppure non posso scrivere nella cartella scelta.", "The game program is not next to the setup, or the chosen folder is not writable." },
 { "Manca un file accanto al setup (SDL2.dll o l'icona).", "A file is missing next to the setup (SDL2.dll or the icon)." },
 { "Copio copertina, disco e manuale...", "Copying box, disc and manual..." }, { "Creo il collegamento sul desktop...", "Creating the desktop shortcut..." },
 { "Creo il collegamento...", "Creating the shortcut..." },
 { "Installato. I dati vengono dal tuo CD: il programma non ne contiene.", "Installed. The data comes from your CD: the program contains none." },
 { "La tua immagine del CD", "Your CD image" }, { "trascina qui il file .cue dell'immagine BIN/CUE del CD32", "drop here the .cue file of your CD32 BIN/CUE image" },
 { "Scegli...", "Browse..." }, { "Immagine del CD di Fightin' Spirit CD32", "Fightin' Spirit CD32 CD image" }, { "Dove installarlo", "Where to install it" },
 { "Cambia...", "Change..." }, { "Installa in", "Install into" }, { "Opzioni", "Options" }, { "Lingua del gioco", "Game language" },
 { "Collegamento sul desktop", "Desktop shortcut" }, { "Copertina, disco e manuale (facoltativo)", "Box, disc and manual (optional)" }, { "Manuale (PDF)", "Manual (PDF)" },
 { "Su Hall of Light (versione CD32): clic destro sull'immagine, \"Salva immagine con nome\". Il manuale e' il PDF multilingua della sezione Manuals (versione AGA, uguale per il CD32). Un clic su un pulsante gia' scelto lo toglie. Si vedono nella scheda EXTRA del menu F1.",
   "On Hall of Light (CD32 version): right click on the picture, \"Save image as\". The manual is the multilingual PDF of the Manuals section (AGA version, the same as the CD32 one). Click a chosen button again to clear it. They show up in the EXTRA tab of the F1 menu." },
 { "INSTALLA", "INSTALL" }, { "Gioca", "Play" }, { "Chiudi", "Close" }, { "Indietro", "Back" },
 { "Lingua del setup e del menu", "Setup and menu language" },
 { "xBR (pixel art liscia)", "xBR (smooth pixel art)" }, { "TV composito PAL", "PAL composite TV" },
 /* musiche Amiga (v1.2) */
 { "Musiche degli incontri", "Fight music" }, { "Musica degli stage", "Stage music" }, { "Musiche Amiga", "Amiga music" },
 { "dai tuoi dischi floppy (ADF o WHDLoad), importate con il setup", "from your floppy disks (ADF or WHDLoad), imported by the setup" },
 { "Musiche Amiga non installate: importale dai dischi floppy con il setup", "Amiga music not installed: import it from the floppy disks with the setup" },
 { "Musiche Amiga dei floppy (facoltativo)", "Amiga floppy music (optional)" },
 { "un ADF dei dischi (cerco gli altri accanto) o la cartella WHDLoad", "one ADF of the disks (the others are searched next to it) or the WHDLoad folder" },
 { "Un disco di Fightin' Spirit (ADF)", "A Fightin' Spirit disk (ADF)" }, { "Cartella dell'installazione WHDLoad", "WHDLoad install folder" },
 { "Per avere anche le musiche della versione floppy (ECS). Su un gioco gia' installato basta questo: il pulsante diventa AGGIORNA.", "To also get the music of the floppy (ECS) version. For a game already installed this is enough: the button becomes UPDATE." },
 { "AGGIORNA", "UPDATE" },
 { "Non trovo i dischi di Fightin' Spirit (ADF da 880 KB, o i file di WHDLoad).", "Fightin' Spirit disks not found (880 KB ADF images, or the WHDLoad files)." },
 { "Manca il disco 1 (contiene l'elenco dei file): mettilo nella stessa cartella.", "Disk 1 is missing (it holds the file list): put it in the same folder." },
 { "Manca il disco 2 (motore e replay delle musiche), oppure e' una versione del floppy che non conosco.", "Disk 2 is missing (engine and music replay), or this is a floppy version I don't know." },
 { "Mancano i dischi 3 e 4 (contengono le musiche degli stage).", "Disks 3 and 4 are missing (they hold the stage music)." },
 { "Trovate %d musiche degli stage e la loro replay.", "Found %d stage tunes and their replay routine." },
 { "Installato, ma senza musiche Amiga:", "Installed, but without the Amiga music:" },
 { "Installato, con le musiche Amiga. I dati vengono dai tuoi dischi: il programma non ne contiene.", "Installed, with the Amiga music. The data comes from your disks: the program contains none." },
 { "Aggiornato. Le musiche Amiga si scelgono nel menu F1, scheda AUDIO.", "Updated. The Amiga music is chosen in the F1 menu, AUDIO tab." },
 { "Estraggo la replay delle musiche dal disco 2...", "Extracting the music replay from disk 2..." },
 { "Non posso scrivere le musiche nella cartella del gioco.", "Cannot write the music into the game folder." },
 { "Non sono riuscito a estrarre le musiche dai dischi.", "Could not extract the music from the disks." },
};

const char *tr(const char *s)
{
    if (!ui_lang || !s) return s;
    for (size_t i = 0; i < sizeof T / sizeof T[0]; i++) if (!strcmp(T[i][0], s)) return T[i][1];
    return s;
}

/* lingua di sistema: italiano se la prima lingua preferita e' l'italiano, altrimenti inglese */
int lang_default(void)
{
    SDL_Locale *l = SDL_GetPreferredLocales(); int it = 0;
    if (l) { if (l[0].language && !SDL_strncasecmp(l[0].language, "it", 2)) it = 1; SDL_free(l); }
    return it ? 0 : 1;
}
