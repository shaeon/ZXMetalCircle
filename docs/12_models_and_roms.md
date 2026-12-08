# Models and ROMs

*ZXMetalCircle guide. Index of guides: [docs](README.md). What the emulator is: [README](../README.md).*

## Spanish ZX Spectrum+

The Spectrum+ that Investrónica sold in Spain from 1985: Sinclair's (Issue 6A board), assembled there with the Spanish keyboard (with the Ñ) and the translated 48K ROM, with messages in Spanish ("PREPARE LA CINTA Y PULSE ENTER", "NEXT SIN FOR"...). It is the same ROM as the Spanish 128K's 48 BASIC and the Inves', with "© 1982 Sinclair Research Ltd" at boot. Everything else is a 48K: the same timings, contention and snow. Choose it with F7 (Sinclair family, "48ES") or with `model=48kes`; its ROM is `roms/48es.rom`.

- **Snapshots**: saved as 48K. A 48K one is loaded into the Spanish Spectrum+ if it is the current model, and otherwise into the 48K.
- The LEC memory works as on the 48K. The PC keyboard's Ñ is not emulated (nor on the Spanish 128K).

## Spanish ZX Spectrum 128K

The first Spectrum 128 was made for Spain (Investrónica, 1985), a year before the English one. The hardware and its timings are those of the English 128K; what changes are the ROMs: it boots straight into 128K BASIC, without the English menu, with a full-screen editor, messages in Spanish, the Ñ and the peseta sign, and its own commands (`EDIT`, `RENUM`, `DELETE`, `WIDTH`; `SPECTRUM` goes to 48K BASIC). Choose it with F7 (Sinclair family, "128ES") or with `model=128kes`; its ROM is `roms/128es.rom`.

- **Snapshots**: no format tells the Spanish 128K apart, so it is saved as a 128K. A 128K snapshot loads on the Spanish one if that is the current model, and otherwise on the English 128K.
- **TZX tapes**: if the hardware info block (0x33) says it does not run on the Spanish 128K, you are asked whether to switch model, as with the others.
- The numeric keypad it came with is not emulated (nor the English one's). Paul Farrow's ZX81 switches to the English 128K.

## Inves Spectrum+

The Inves Spectrum+ (Investrónica, 1986) is a Spanish 48K built without Sinclair's ULA: instead it has its own Texas Instruments chip (TAHC10) that does the same job its own way. On the outside it is a Spectrum+ with the 48K ROM of the Spanish 128K ("< Sistema preparado >" instead of Sinclair's ©). Choose it with F7 (Investrónica family) or with `model=inves`; its ROM is `roms/inves.rom`.

What is emulated, from imd.guru's logic analyser measurements and what ZEsarUX and pico-spec-inves do:

- **No contention**: the CPU never waits for the picture, neither in memory nor on the ports. Programs that rely on contention for their border or multicolour effects look shifted, as on the real machine.
- **Picture timings**: 3,546,900 Hz clock, 228 t-states per line and 311 lines (70,908 per frame, 50.02 per second). The interrupt comes 212 t-states before the first screen fetch and lasts 36. The 59 top border lines are those at the end of the previous frame: border effects in that area show one frame early.
- **64 KB of RAM**: what is written to 0000-3FFF goes to a RAM under the ROM (reads see the ROM). The RAM starts with FF at even addresses and 00 at odd ones.
- **OUT to port 254**: the value that arrives is the OUT value ANDed with the RAM byte at the port's address (below 0x4000, the RAM under the ROM). Some programs change the border colour this way by accident, as on the real machine.
- **Speaker**: MIC and speaker combined with XOR (both at 1 sounds like neither).
- **Reading port 254**: like an Issue 3, with bits 5 and 7 at 1. There is no floating bus: ports nobody answers give FF. The Kempston joystick answers on any port with A5 = 0.
- **Interrupts**: on accepting each one, the chip writes FF at address I:R, with R already incremented (in IM 1 and IM 2). Programs that point I at the ROM do not notice (it goes to the RAM under it).
- **Bright error** ("Bright error" option, in the model options, or `invesbright=1`; off by default): on the real machine, the first pixel of a cell with bright black ink or paper, to the right of a cell without bright, comes out blue. Only ZEsarUX versions up to 2022 had it, and it is emulated with their rule, which is approximate.
- **Snapshots**: no format tells it apart; a 48K snapshot loads on the Inves if that is the current model, and otherwise on the 48K. They are saved as 48K. In TZX files, the 0x33 block recognises it (code 0x1E).

## Timex TC2048

The Timex Computer 2048 (Timex of Portugal, 1984) is a 48K with Timex's SCLD chip instead of the ULA and the 48K ROM. Choose it with F7 (Timex family) or with `model=tc2048`; its ROM is `roms/tc2048.rom`. It is a 48K with what makes it different: port 254 fully decoded, no floating bus (free ports read 255), the built-in Kempston joystick (A5 = 0), the SCLD's timing (the screen starts 15 t-states earlier) and port 255: bit 6 turns the interrupt off and bits 0-5 choose the video mode. The modes are the second screen (at 0x6000), extended colour (one attribute per 8 × 1 pixels, at 0x6000) and **512 × 192 for 64-column text**, in two colours chosen with bits 3-5, with the border in the paper colour; programs that change mode halfway down the screen show both. The 512-pixel lines are shown at full resolution (with a Timex the picture is prepared for them), and under the menus they are seen at half width. ULAplus is not used on it. Snapshots: .Z80 and .SZX save the model and the video mode (as Fuse does: hardware 14 in .Z80, machine 8 and the SCLD block in .SZX); .SNA cannot, so a program in another mode comes back in the normal one. 48K snapshots load on it when it is the chosen model, and a TC2048 snapshot without `tc2048.rom` loads on the 48K. The peripherals of the 48K work on it as on the 48K (divMMC, Interface 1, Multiface, LEC, Spectranet, Interface 2 cartridges); the Kempston mouse works when the joystick is not the Kempston, whose port is the built-in joystick's. The Multiface and esxDOS draw their screens in the normal mode, so over a 64-column program they look scrambled, as on the real machine.

## Timex TC2068

The Timex Computer 2068 (Timex of Portugal, 1985) has the same SCLD as the TC2048 (with its video modes) and a 24 KB ROM: 16 KB HOME, with a different BASIC, and 8 KB EXROM, with the tape routines. Choose it with F7 (Timex family) or with `model=tc2068`; its ROM is `roms/ts2068.rom`, the TS2068's (no dump of a Portuguese TC2068 ROM is known: Fuse, MAME, ZEsarUX and Kyp's core all use this one). Port 244 swaps each 8 KB block of memory for the cartridge (DOCK) or the EXROM, according to bit 7 of port 255. Instant and fast tape loading and instant saving work with its ROM (the traps are in the EXROM). It has an AY sound chip on ports 245 and 246 (at 1.75 MHz) and two joysticks read through it: choose «Timex» as the joystick (for one or both players). **.DCK cartridges** load from the file browser, the web or a ZIP like any other file (with another model, it switches to the TC2068): the machine resets and starts what the cartridge brings, whether it replaces the ROM (Time Word, the Spectrum emulator cartridge) or goes in the DOCK bank (Crazy Bugs). F11 removes it, and F1 shows its name. Snapshots are saved like Fuse's: .Z80 as hardware 15 (with ports 244 and 255) and .SZX as machine 9, with the cartridge inside; with a cartridge inserted, F8 always saves SZX, since the other formats cannot hold it. Interface 1, Multiface, LEC and Spectranet depend on the Spectrum ROM, so they do not work with the 2068 ROM: they stay chosen (greyed out in the settings) and come back when you switch to another model. **The divMMC does work** with the 2068 ROM: esxDOS 0.9.0 has a version for the TC2068 (by Hugo Pinto, `roms/esxmmc2068.bin`), used instead of the normal one; with the "Spectrum cartridge" the normal one is used. It needs `/SYS/TC2068.KO` on the card (it comes with the esxDOS system copied into the image). NMI (F5) opens its browser, as on the Spectrum. Without that file, there is no divMMC with the 2068 ROM. With its own ROM many Spectrum games do not load, as on the real machine; owners used a cartridge with the Spectrum ROM. **«Spectrum cartridge»** in its model options (`spectrumcart=1`) is that cartridge, the one TMX Portugal sold (dumped by José Luis Sánchez: it is exactly the TC2048 ROM, so it needs `roms/tc2048.rom`): the machine resets and starts as a Spectrum 48K, with fast and instant tape loading and divMMC, Interface 1, Multiface, LEC and Spectranet available again. It stays in the slot while there is no other cartridge: a .DCK replaces it, and when you remove that one with F11, it comes back. A .DCK with the Spectrum ROM (like TMX's) also brings the peripherals back.

### Timex: silent loading and the 2068 keyboard

**Silent loading.** On a Spectrum you hear the tape while loading because the ULA uses the same pin for the tape input (EAR) and the speaker, so the signal leaks into the sound. Timex's SCLD keeps them apart, and the TC2048, TC2068 and TS2068 load in silence. For fidelity the emulator does the same: on the Timex models the tape is not heard (neither a file nor a real cassette), and «Hear loading» (`tapesound`) is greyed out; it comes back when you switch to another model. Loading still shows on the border stripes.

**The 2068 keyboard.** The 2068 ROM keeps all the 48K keywords on the same keys and adds six, taking the place of symbols (they use the same codes): in extended mode with SYMBOL SHIFT, **A** FREE (instead of ~), **F** ON ERR ({), **G** SOUND (}), **P** RESET (©) and **S** STICK (|); **DELETE** is Backspace (CAPS SHIFT + 0) with the K cursor, at the start of a statement (elsewhere it deletes, as usual). Alt+K shows them with the 2068 ROM (not with the «Spectrum cartridge», which is a 48K). The TC2048 has the 48K's keyboard and BASIC.

## Timex Sinclair 2068

The Timex Sinclair 2068 (Timex, United States, 1983) is the TC2068 for American TVs: the same machine, the same ROM (`roms/ts2068.rom`) and everything described above for the TC2068 (DOCK/EXROM, AY, Timex joysticks, .DCK cartridges, snapshots and the «Spectrum cartridge»), but at 60 Hz, with Fuse's timings: 3.528 MHz clock, 262 lines of 224 t-states (60.1 frames per second) and only 24 lines of border above the paper and 25 below; the lines the picture has and the machine does not are painted with the border colour, as on the TK at 60 Hz. The AY runs at 1.764 MHz. Choose it with F7 (Timex family) or with `model=ts2068`. Snapshots: .Z80 as hardware 128 and .SZX as machine 12, like Fuse. On a 50 Hz screen it judders now and then, like the TK at 60 Hz.

## Unipolbrit Komputer 2086

The Komputer 2086 (Unipolbrit, Poland, 1986) is the TC2068 made in Poland: PAL at 3.5 MHz, the same SCLD, AY, DOCK/EXROM, .DCK cartridges and «Spectrum cartridge» (it came with a Spectrum emulator cartridge). Its ROM is Timex's with another welcome message («Unipolbrit 2086 - model 1986», «wersja 1.2»), and it has a single Timex joystick port: in place of the second one it has a printer port (not emulated), so the second joystick does not exist. Choose it with F7 (Timex family) or with `model=uk2086`. Its ROM is `roms/uk2086.rom`, MAME's (`uk2086_h.rom`, CRC32 5ddc0ca2) with the TS2068 EXROM behind it; the 16 KB HOME alone also works (the EXROM is then taken from `ts2068.rom`). Snapshots are saved as TC2068 (no format has a UK2086); in .SZX always with its ROM, and loaded on the UK2086 they stay on it.

## Microdigital TK90X and TK95

Microdigital's TK90X and TK95 (Brazil) were ZX Spectrum 48K clones. Choose them with F7 or with `model=tk90x` / `model=tk95`.

- **ULA** (`tkula=`): Microdigital's at 50 Hz (Uruguay; default), Microdigital's at 60 Hz (Brazil) or the original Ferranti one (the first exported TK90X). The picture timings and the clock change (about 3.58 MHz with Microdigital's).
- **TK90X ROM** (`tkrom=`): Rodolfo Guerra's v3 (default), or the original v1 (the most widespread) and v2. The TK95 always has v2.
- **ROM language** (`tklang=`): "automatic" follows the menu language. The originals only have Spanish and Portuguese: v1 has both in the same ROM and chooses at boot with a diode fitted to the TK90X sold in Brazil (the emulator simulates it with Portuguese); v2 and the TK95 have one ROM per language. v3 comes in 17 languages.
- **Port 254**: on the TK, bits 5 and 7 are not connected and give whatever is on the data bus (the byte the ULA is reading from video memory, or 1 when it is not reading); with the diode of the Brazilian TK90X, bit 7 is 0. Some games that read this port without masking those bits do not work on a real TK, nor here.

**Rodolfo Guerra's v3 ROM** (2021, unofficial) is the result of three years of work starting from v1, the most consistent one, adding what v2 brought. It is the most compatible TK ROM to date and includes, among many other improvements: native turbo loading at 4000 baud (without losing normal loading: the ROM detects which one is on the tape), an improved BASIC editor and faster keyboard reading. To gain space each ROM has a single language, hence one for each of the 17. All its features are described in the manuals (in Spanish, English and Portuguese) on his page: https://sites.google.com/view/rodolfoguerra . In the emulator, turbo loading should work with real tape loading, which plays the tape at its own speed; instant and fast loading only speed up normal loading for now.

## Pentagon 128

The Pentagon 128 (USSR, 1991) is the most widespread Russian Spectrum clone: a 128K made by hobbyists that was copied all over the country. Choose it with F7 (brand "Russian", number 6, "P128") or with `model=pentagon`. What sets it apart from Sinclair's 128K, and is emulated:

- **Its timings**: 3.5 MHz, 224 T per line and 320 lines: 71680 T per frame, **48.83 frames a second** (20480 us; as in ESPectrum, the real clock; Fuse runs it at 3.584 MHz to get 50). The 36 T INT comes at the start of vertical blanking, 16 lines earlier than on the Spectrum; then 64 border lines, 192 of paper and 48 of border below (in the image, the last 8 lines of the bottom border, which do not exist, are drawn in the border colour).
- **The border changes on any t-state** (2 pixels), not every 8 pixels like Sinclair's ULA, with ESPectrum's timing (calibrated with demos): an OUT to port FE shows the new colour from the next t-state, with the first pixel of the border line 3 T after the screen fetch (Fuse puts the first pixel at 17988).
- **Covox** (model option "Covox", `covox=`, off by default): the common 8-bit DAC on port FB (A0-A7, as in Fuse), heard together with the AY on both sides; Russian demos and music players use it. .SZX saves it (Fuse's COVX block) and a Pentagon .SZX that carries it turns it on.
- **No contention** (no slow memory), **no snow** and **no floating bus**: video memory sits behind a latch, so unowned ports return FF, as on the stock Pentagon.
- **Port FF** (model option "Port FF", `pentff=`): many Pentagons had the **"port #FF" mod**, a latch that lets port FF read the attribute being drawn (FF in the border). Some 48K games that synchronise with the picture that way need it: the original Arkanoid hangs without it and Arkanoid II and Short Circuit misbehave (hence the "Pentagon fix" versions). By default "FF (stock)"; with "attributes (mod)" those games work. Clones and emulators disagree (Fuse gives the floating bus on FF, ESPectrum and ZEsarUX on every port, MiSTer FF), so it is a choice. It changes without a reset. With TR-DOS paged in, port FF belongs to the Beta 128.
- **Port 7FFD**: as on the 128K, it answers with A15 = 0 and A1 = 0 (an `OUT (#FD),A` with bit 7 of A at 0 too), with the bit 5 lock; the same in Fuse, ESPectrum and ZEsarUX.
- The 128K paging (7FFD, with the bit 5 lock) and the AY at 1.75 MHz.
- **Its ROM** (`roms/pentagon.rom`, the one in MAME, ZEsarUX and ESPectrum): 128 BASIC with the Pentagon menu (Tape Loader, 128 BASIC, Calculator, 48 BASIC and TR-DOS) and 48 BASIC. Its copyright is unclear; the other emulators include it and so do we (if a problem ever comes up, it is removed).
- **Snapshots**: .z80 with hardware 9 and .SZX with machine 7. A 128K one loaded with the Pentagon selected stays on the Pentagon (most Russian 128K .SNA files are Pentagon ones).

### Pentagon 512

The **Pentagon 512** (F7, "Russian" brand, "P512", or `model=pentagon512`) is the same Pentagon with **512 KB of RAM**: 32 banks of 16 KB. Bits 6 and 7 of port 7FFD select the banks above 128 KB (they are bits 3 and 4 of the bank number, as in Fuse); bit 5 still locks the port and the screen is still in bank 5 or 7. It uses the Pentagon 128's ROM (the same option, `rompentagon=`) and has the same Beta 128.

- Some demos and programs need it, such as **Bad Apple 512**: on the Pentagon 128 bits 6 and 7 do nothing, the data overwrite each other and picture and sound come out broken, just as on the real machine. On the 512 it looks right.
- **Snapshots**: only **.SZX** (machine 13, as in Fuse); .z80 and .SNA have no room for 512 KB, so F8 saves .SZX even if another format is chosen. A 128K or Pentagon 128 one loaded with the 512 selected stays on the 512.
- **It boots into Gluk** (see "The Gluk service ROM" below), like the post-1996 512s; with "Boot: Pentagon menu" in its options, into the menu, like the 128.

### Pentagon 1024

The **Pentagon 1024** (F7, "Russian" brand, "P1024", or `model=pentagon1024`) is the Pentagon 1024SL v2.2, with **1 MB of RAM**: 64 banks of 16 KB. It is emulated as in Fuse, MiSTer and Xpeccy (where they disagree, as MiSTer and Xpeccy):

- **Bit 5 of 7FFD is bit 5 of the bank** (with bits 6 and 7, as on the 512), so in 1 MB mode it **does not lock** the port. 7FFD is decoded like the 128's (without A14, as MiSTer and Xpeccy; Fuse needs A14), so a 128 program's `OUT (#FD)` works too.
- **Port EFF7** (written even when 7FFD is locked, as in MiSTer and Xpeccy; Fuse does not allow it):
  - **bit 2, 128K mode**: bit 5 of 7FFD locks again and no longer counts for the bank, as on a 128;
  - **bit 3**: **RAM 0 instead of the ROM** (0000-3FFF, writable);
  - **bit 0, 16 colours**: the screen in pages 4 and 5 (or 6 and 7 with the second screen), each byte two pixels: ink and bright (bits 0-2 and 6) and paper and flash (bits 3-5 and 7), colours 8-15 being the bright ones. The 8 pixels of a cell come from page 4, page 5, page 4 + 0x2000 and page 5 + 0x2000.
  - A reset sets it back to 0 (1 MB mode, ROM, no 16 colours).
- **128K programs**: many set bit 5 to lock paging (the menu's 48 BASIC does), and in 1 MB mode that changes the bank at C000, as on the real machine. They usually work anyway; if one fails, run it on the Pentagon 128 or 512.
- **Snapshots**: only **.SZX** (machine 14, as in Fuse; EFF7 goes in the place of 1FFD, as in Fuse). A 128K or Pentagon 128 one loaded with the 1024 selected stays on the 1024, in EFF7's 128K mode (bit 5 locks, as on the machine that saved it).
- **It boots into Gluk**, like the 512; its BASIC ROMs are the Pentagon 128's.
- **CMOS clock** (bit 7 of EFF7; as in Xpeccy and Unreal Speccy, 0xDFF7 selects the register and 0xBFF7 reads or writes it): the КР512ВИ1, the Soviet MC146818, with 64 bytes. The time is the Pi's (from the internet, with the time zone in the settings) plus whatever difference a program sets when it changes the time, so Gluk shows the date and time under its menu. BCD or binary, 24 or 12 hours, the SET bit to change the time and the "update ended" flag (UF) of register C once a second; the day of the week is a counter of its own that starts with 1 = Monday, as Gluk counts it. No interrupts (they do not reach the Z80 on the Pentagon). What the battery keeps (the 50 bytes of memory, where Gluk keeps its settings, the control registers and the time difference) is saved in `saves/pentagon1024.cmos` a few seconds after it changes; without internet time the clock carries on from the time it had when it was saved. A new clock comes with byte 0x11 = AA, which Gluk reads as "clock in use"; its key 9 switches it to "NO CMOS" and back.
- **7 MHz turbo** (bit 4 of EFF7): the 1024SL has a turbo switch on the board, which here is the model option «Turbo 7 MHz» (`pentturbo=`, off by default). With it on, bit 4 of EFF7 at 0 puts the Z80 at 7 MHz and at 1 back at 3.5 MHz, as in Xpeccy and Unreal Speccy (which turns it off for good). Only the CPU goes faster: the frame, the screen, the interrupt, the AY, the beeper, the tape and the disk keep their 3.5 MHz timing, so a program gets twice the instructions per frame. Since a reset sets EFF7 to 0, with the switch on everything starts at 7 MHz until a program writes bit 4 at 1 (Gluk writes 0 when it reads the clock); programs made for 3.5 MHz may run too fast, and tape loading at real speed fails, as on the machine. F1 shows «turbo 7 MHz» next to the model.

### The Gluk service ROM

The post-1996 Pentagon 512 and 1024 carry **Gluk** ("Mr Gluk Reset Service"), a power-on menu: **GLUK BOOT** (lists the files of the disk in A: and starts the one you choose, even if the disk has no `boot`), **trdos**, **48k basic**, **128k menu** and other utilities. Move with Shift + cursors (or CAPS SHIFT + 5-8 on the GPIO keyboard) and ENTER.

- **The ROM** is 6.61 (`roms/gluk.rom`, 16 KB, the one in MiSTer and Unreal Speccy Portable). It can be replaced in the settings (peripheral ROMs, "Gluk ROM") or with `romgluk=`. Without it, they boot to the Pentagon menu.
- **How it shows**, as in MiSTer, Xpeccy and Unreal Speccy: with TR-DOS in (the Beta 128's DOS signal), bit 4 of 7FFD selects Gluk (0) or TR-DOS (1). Reset sets the DOS signal, so Gluk starts; when TR-DOS is left (outside the ROM) the usual ROMs come back.
- **"Boot"** in the 512 and 1024 options (`gluk=`): **Gluk (service)** (default) or **Pentagon menu**. It applies at the next reset.
- Opening a .TRD from the browser still does the reset that goes straight into TR-DOS and starts its `boot`.

### Beta 128 and TR-DOS

The Pentagon has the **Beta 128** built in: Technology Research's disk interface with the **TR-DOS** system. Most Russian software comes on **.TRD** disks (the whole disk image) or **.SCL** (the files one after another, smaller).

**On the 48K and 128K too**, as in ESPectrum: the Beta 128 was also sold as an interface for the Sinclair machines. Model option «Beta 128 (TR-DOS)» (`beta128=`, off by default) on the 16K, 48K, Spanish 48K, TK90X, TK95, 128K, Spanish 128K and +2: TR-DOS pages in the same way, when 48 BASIC is selected (always on the 48K ones, ROM 1 on the 128K ones). Not on the +2A/+3/+3e (other paging; ESPectrum does not allow it either), the Timex machines (their port FF), the Inves or the ZX81. Everything below applies to them too: opening a .TRD boots it on that model, A: to D: in Alt+U, Alt+F and Alt+E, saving and snapshots; a .SZX with the B128 block loaded on one of them turns the Beta 128 on for its model. There is no Pentagon menu to enter TR-DOS from: on the 48K, `RANDOMIZE USR 15616`; on the 128K, from 48 BASIC (or USR 0) the same.

- **The TR-DOS ROM** is 5.04T (`roms/trdos.rom`, the one in ZEsarUX). It can be replaced with another 16 KB one in the settings (peripheral ROMs, "TR-DOS ROM") or with `romtrdos=`. Without it, the Pentagon works but has no disk.
- **How it pages in**: TR-DOS replaces the ROM when the program jumps to 3D00-3DFF with 48 BASIC selected, and goes away when it returns to RAM (4000 onwards), as on the real machine. That is how the Pentagon menu's **TR-DOS option** and programs' `RANDOMIZE USR 15619: REM : command` work.
- **At power-on and with a normal reset** (F12) you get the Pentagon menu, as on the machine.
- **Opening a .TRD or .SCL** from the browser (F1, ENTER) puts it in drive **A:** and does a **reset into TR-DOS**, which starts the disk's `boot` program (as Fuse does). If the model has no Beta 128 (neither the Pentagon nor a 48K/128K with `beta128=`), it switches to the Pentagon. From the units screen (Alt+U) a disk can go into any of the four drives, **A:** to **D:**, without a reset (C: and D: only appear with the Beta 128 and only take .TRD and .SCL). In TR-DOS the drive is changed with `*"C"` and the prompt becomes `C>`.
- **To enter TR-DOS**, as on the machine: reset (F12) and **TR-DOS** in the Pentagon menu (move down with Shift + cursor down, or CAPS SHIFT + 6 on the GPIO keyboard, and ENTER; the cursors alone belong to the joystick when one uses them). It leaves you at TR-DOS's `A>` prompt, where its commands are typed (LIST to see the disk, RUN "name" to load, etc.).
- **Saving**: what TR-DOS writes to a .TRD is saved to its file on the SD card a few seconds after the disk is used (and when it is ejected or changed). .SCL files are **read-only**, as in ESPectrum. **Alt+F** inserts a new formatted disk (80 tracks, two sides), saved as `saves/disk_NNN.trd` when written; **Alt+E** ejects the disks.
- The controller is ESPectrum's **WD1793** (by Juan Carlos González Amestoy and Víctor Iborra, MIT), with its real timings (head steps of 6 to 30 ms and the disk's rotation); with "Accelerated disk" (`diskaccel=1`) the emulator runs faster while the disk is in use, changing nothing for the program.
- **Snapshots**: if TR-DOS is paged in, it is saved in the .SNA (its byte) and the .SZX (B128 block, as in Fuse); .z80 has no room for it.

## Scorpion ZS-256

The Scorpion ZS-256 (Leningrad, 1991) is, after the Pentagon, the best-known Russian clone: a 128K with **256 KB of RAM**, a 64 KB ROM with a **service monitor** and the **Beta 128 built in**. Choose it with F7 ("Russian" brand, number 6, "ZS256") or with `model=scorpion` (or `zs256`). It is emulated as in ZEsarUX and Xpeccy:

- **256 KB of RAM**: 16 banks of 16 KB. Port **7FFD** is the 128K one (bits 0-2, the bank at C000; bit 3, the screen; bit 4, the ROM; bit 5 locks it) and port **1FFD** adds: bit 0 puts RAM 0 in place of the ROM, bit 1 puts in the monitor and bit 4 adds 8 to the bank at C000. Locking 7FFD does not lock 1FFD. The ports are decoded as in ZEsarUX (7FFD: A15 at 0, A14 at 1, A12 at 1, A5 at 1 and A2-A0 at 101; 1FFD, the same with A14 at 0).
- **Its timings**: the 48K ones (224 t-states per line, 312 lines, 69888 per frame), **no contention** and a 36 t-state INT, as in ZEsarUX.
- **Its ROM** (`roms/scorpion.rom`, ZEsarUX's 2.3j, 64 KB): 128 BASIC with its menu (128 TR-DOS, 128 BASIC, Calculator, 48 BASIC, 48 TR-DOS), 48 BASIC, the monitor and its TR-DOS. It is the one ZEsarUX uses for the ZS-256; the later 2.95 (the Turbo+ one) stops when booting a disk, in ZEsarUX as well, because it waits for hardware the ZS-256 does not have. Another 64 KB one can be set in its options (F7, 6, 4 and SPACE) or with `romscorpion=`. Without it, F7 marks it "(ROM missing)". Its copyright is unclear; the other emulators include it.
- **The Beta 128 is built in**, with the TR-DOS in its ROM (page 3; `trdos.rom` is not needed). TR-DOS comes in as on the Pentagon (at 3D00-3DFF with 48 BASIC paged in) when 1FFD has neither the monitor nor RAM 0 in. Everything in "Beta 128 and TR-DOS" applies too: .TRD and .SCL, A: to D: in Alt+U, Alt+F, Alt+E and saving. Disks are booted with **128 TR-DOS** in its menu (or 48 TR-DOS).
- **Unowned ports** return the attribute being drawn (FF in the border), like ZEsarUX's floating bus.
- **Snapshots**: .z80 with hardware 10 (the 16 pages and 1FFD) and .SZX with machine 10, as in Fuse; .SNA has no room for 256 KB, so F8 saves it as .SZX when .SNA is chosen. A 128K one loaded with the Scorpion on stays on the Scorpion. TZX tapes that say they are for the "ZS Scorpion 256" choose it.
- **The MAGIC button** (F5, or the GPIO keyboard's NMI button): opens the **service monitor** ("Shadow service monitor": continue the program with 0, the memory monitor, screen printing, disk utilities...). As in ZEsarUX, the NMI waits until the Z80 reads an instruction from RAM; then the monitor is paged in and entered. So with the program sitting in ROM (in 48 BASIC, waiting for a key) it does not come in until it goes out to RAM; in games and in 128 BASIC, at once. The Scorpion has no Multiface: the NMI belongs to MAGIC, except with the divMMC or the Spectranet, which use it for their own thing (F5 then opens the esxDOS browser or the Spectranet menu). F1 says so: "NMI: MAGIC (F5)".
- **Covox** on port **DD** (the same model option "Covox", `covox=`, that is on FB on the Pentagons), as in ZEsarUX; .SZX saves it the same way.
- **Its Kempston**: port 1F (A0 at 1, A5-A7 at 0) returns 0 when the Kempston joystick is not chosen, as in ZEsarUX (its monitor reads it).
- **TurboSound** (and TurboSound FM) and the **divMMC/divIDE** work too. With esxDOS, 3D00-3DFF belongs to the divMMC, as in ZEsarUX: the Scorpion's 48 BASIC calls there, esxDOS boots and it stays in 48 BASIC (not the Scorpion menu), and TR-DOS does not come in; for disks, go without the divMMC.
- **Not yet**: ProfROM, the SMUC hard disk and the Turbo+.


## Sinclair ZX81 and ZX80

**In progress** (phases Z1 and Z2 of the ZX80/ZX81 plan): the real ZX81 and ZX80, as machines of their own and not inside a Spectrum. F7, brand 7 "ZX80/ZX81": "Sinclair ZX80" (F7, 7, 1, or `model=zx80`), "Sinclair ZX80 (ROM 8K)" (F7, 7, 2, `model=zx80-8k`) and "Sinclair ZX81" (F7, 7, 3, `model=zx81`).

- **The ZX80** (1980) has no NMI generator: there is only FAST mode, and the picture goes away while it computes, as on the real one. Its picture comes from some flip-flops driven by the INT and the IN/OUT on port FE (emulated as in picozx81). With its 4K ROM (`roms/zx80.rom`, EightyOne's, CRC32 4c7fc597: its integer BASIC, with the keywords on other keys) or with the 8K one, the ZX81's, which Sinclair sold to fit in it ("ROM 8K": the ZX81 BASIC, but without SLOW). The ZX81 has the 3rd edition ROM (`roms/zx81-ed3.rom`, the one almost every ZX81 has, included as in EightyOne, sz81 and ZEsarUX) and 16K of RAM.

- **The CPU makes the picture**, as on the real one: the ULA feeds NOPs to the Z80 while it "executes" the screen and takes each character's pattern from the ROM, with the syncs that drive the NMI on every line (SLOW mode) and the INT. It is emulated cycle by cycle, with the TV that looks for the syncs (picozx81's, which comes from sz81 and EightyOne), so the FAST mode flicker and the high resolution tricks come out by themselves. While it computes in FAST mode (or the ZX80 when a key is pressed) there is no sync and the screen stays grey, as on a CRT TV. You see a TV's area, with the usual 32x24 where the Spectrum's paper is.
- **Model options** (settings, page 1, "Model options"; or in `cmdline.txt`), the same for the ZX81 and the ZX80:
  - **ROM edition** (`zx81rom=3|2|1`; not on the 4K ZX80): the 3rd (default, the one almost every ZX81 has), the 2nd or the 1st (1981, with the floating point bugs). All three are included (`roms/zx81-ed1.rom`, `-ed2` and `-ed3`).
  - **Memory** (`zx81ram=`): 16K (default, with the RAM pack), 1K (as it came), 2K, 3K, 4K, 32K or 48K. With less than 16K the RAM repeats up to 0x7FFF, as on the real one; with 32K and 48K RAMTOP has to be lowered by hand, as back then.
  - **Frequency (link)** (`zx81hz=50|60`): the board link the ROM reads (bit 6 of port FE). At 60 Hz (the American TS1000) it makes 262 lines instead of 310 and, in SLOW mode, it runs slower, as the real one does (it has fewer margin lines to compute in).
  - **Frames per second** (`zx81fps=smooth|exact`): "exactly 50/60" (default: 1.3 % slower at 50 Hz, without jerks) or "the ZX81's" (at its 3.25 MHz: 50.65 or 59.93 frames per second, with an occasional skip on a 50 or 60 Hz screen).
  - **High resolution and graphics boards** (phase Z4a, as in picozx81, sz81 and EightyOne): **WRX high resolution** (`zx81wrx=auto|1|0`: with the I register outside the ROM, each character's pattern comes from RAM, from I:R; "automatic" only turns it on with 2K or less, as picozx81 does), **RAM at 8K-16K** (`zx81lowram=1`: RAM at 0x2000-0x3FFF, used by some WRX programs), **M1NOT** (`zx81m1not=1`, with 32K or 48K: code can run at 0x8000-0xBFFF) and **Graphics** (`zx81chr=`): **CHR$128** (128 characters in the low RAM, with an odd I; it brings the low RAM) or Quicksilva's **QS UDG** (1K of RAM at 0x8400 that replaces the ROM characters; the real board had a switch, here it turns on when something is written to it, as in sz81). Pseudo high resolution needs nothing: it works as it is. M1NOT only shows up with 32K or 48K and without the QS UDG; F8 saves the low RAM and the QS UDG RAM.
  - **Sound** (phase Z4b; the ZX81 had none: an AY on a board was added): **ZON X-81** from Bi-Pak (`zx81sound=zonx`: ports 0xBF/0xCF/0xDF select the register and 0x0F/0x1F write it, at 1.625 MHz) or **Quicksilva** (`zx81sound=qs`: in memory, 0x7FFF selects and 0x7FFE writes, at 812.5 kHz), in mono like the real boards. And the **TV sound** (`zx81tv=1`): the VSYNC is heard through the TV speaker, as on a real TV; some programs make music with it, and in normal use it is a steady buzz. These two options don't restart the machine.
  - **ZX Printer** (phase Z5a, `zx81printer=1`; it doesn't restart the machine either): Sinclair's spark printer, on port FB, with the timing of Fuse (which comes from Ian Collier's xz80). `LPRINT`, `LLIST`, `COPY` (the top 22 lines of the screen) and programs that drive it directly print dots, 256 per line, so graphics come out too. What is printed stays on the "paper" (also after a reset) until **F11 tears it off**: it is saved as `SD:/printer/print_001.png` (then 002...) and, if text can be recognised (the ROM characters, normal or inverse, as Fuse does; the block graphics as Unicode quadrants), also as `print_001.txt`. The paper is also torn off by itself when it runs out (2048 dot lines, 256 text lines) and when you go back to the Spectrum. The files can be downloaded from the web page. In F1, F11 says "Tear off paper (printer)".
  - **Colour: Chroma 81 / Chroma 80** (phase Z5b, `zx81chroma=1`), Paul Farrow's interface, as picozx81 does it: programs switch it on through port 7FEF (bit 5 on, bit 4 the mode, bits 0-3 the border). Each character gets a colour byte (ink in the low half, paper in the high half, with the Spectrum's 16 colours): in mode 1 from the "attribute file" (the address the character is run at, D_FILE + 0x8000), in mode 0 per character, from the table at 0xC000. What the CPU doesn't draw takes the border colour. It brings its own memory: with it, 48K and RAM at 8K-16K (the Memory and RAM at 8K-16K lines are hidden). F8 saves its mode (`[COLOUR]`, as EightyOne does).
  
  Each change is a change on the board: the ZX81 starts again.
- **Keyboard**: the same 40 keys. GPIO and Recreated ZX work as they are (SYMBOL SHIFT is the ZX81's "."). On USB: Shift is SHIFT, Enter NEWLINE, Backspace RUBOUT, the cursors SHIFT + 5-8, Esc BREAK and Ctrl the full stop. The PC's symbols (phase Z4c) go to the SHIFT key where the ZX81 has them: `,` `;` `:` `+` `-` `*` `/` `<` `>` `?`, the `.` key is the full stop and `'` gives `"` (on the ZX80, `"` and `*` are on other keys, and they follow it). Tab and Caps Lock do nothing (the ZX81 has neither extended mode nor CAPS LOCK). The **joystick**: Sinclair, Cursor and QAOP press their keys, as on the Spectrum; Kempston, Fuller and Timex, which are ports the ZX81 doesn't have, go to the cursor keys (5-8 and 0, like Cursor), the ones most ZX81 games use (as picozx81 does). Alt+K shows it.
- **Programs** (phase Z3): the ZX81's `.p`, `.81` and `.p81` and the ZX80's `.o` and `.80`, from the browser (F1), the web page or a ZIP, also from a Spectrum: it switches to the right machine (the ZX81, or the 4K ZX80 for `.o` files; with the 8K ROM ZX80 in use, a `.p` stays on it) and the program is loaded at once, as if LOAD had just been done (as picozx81 does). That program becomes the "tape in the deck": `LOAD ""` loads it again (and `LOAD` on the ZX80, which has no names). `LOAD "NAME"` looks for `name.p` in that program's folder and in `saves`; `SAVE "NAME"` writes `saves/name.p` (the ZX80, `saves/zx80prog.o`, or the name in a `REM SAVE "name"` in the program, as picozx81 does). As in ZXpand and picozx81, `LOAD "file;32768"` loads a file's bytes at that address and `SAVE "file;32768,100"` saves 100 bytes from there. With Paul Farrow's ZX81+ running, a `.p` goes to it, as before.
- **Real loading** (phase Z3b): with F6 (or "Tape loading: real", `tape=normal`), `LOAD` is done by the ROM reading the tape signal, as on the real one: with its stripes on the screen, its sound (the TV's, with "Hear loading") and its time (about 25 s per KB). The signal is made from the program as picozx81 does (4 or 9 pulses of 150 µs per bit), with the requested name in front. Choosing a program in the browser puts the tape in: then `LOAD ""` (or `LOAD` on the ZX80) and NEWLINE. With instant (or fast) loading, as before. `SAVE` is always instant.
- **Programs that don't start by themselves and listings that hang** (they are not emulator bugs: the real ZX81 does the same):
  - A .P is the ZX81's memory as it was saved, with its system variables, and when loading finishes the ROM carries on from where it was saved (the NXTLIN variable, at 0x4029). If it was saved from inside the program (for example, `9000 SAVE "GAME": GOTO 10`), it starts by itself; if it was saved with a `SAVE` typed by hand, you get `0/0` and have to type `RUN` (or whatever its instructions say, such as `RAND USR 16514`). The MiSTer and MiST cores, EightyOne, picozx81 and sz81 behave the same: none of them adds the `RUN`.
  - Many programs keep their machine code in a very long `REM` line, often line 0. On `LIST`, the ROM tries to show those bytes as if they were BASIC and with some of them it gets stuck in an endless loop (or fills the screen with garbage and stops with `5/0`). To list the rest of the program, use `LIST` with a line number after the code's (for example, `LIST 10`).
- **ZX81 TZX tapes** (block 0x19, generalized data, as made by EightyOne and the TZX Vault), with the ZX81 or the ZX80 in use: the name and the program are taken out and loaded like a `.p81`, instantly or with the signal.
- **Snapshots** (phase Z3c): F8 saves the state in `snaps/` as a `.z81`, EightyOne's text format (the CPU, the NMI and the ULA's line, the memory and whether it runs at 60 Hz). A `.z81` (from here or from EightyOne) loads from the browser, the web page or a ZIP, also from a Spectrum: it switches to the ZX81, the ZX80 or the 8K ROM ZX80, as it says, with its memory and Hz. EightyOne's advanced options (other ROMs, the high resolution boards, M1NOT) are ignored.
- **For now**: no WAV files. F5 opens the browser (the ZX81 has no user NMI). What only the Spectrum has (tapes, NMI, AY, cartridges, pokes, peripherals) says "Not with the ZX81" and is greyed out in the settings.

## ZX81+ on the 128K (Paul Farrow's emulator)

Paul Farrow's **ZX81+** (http://www.fruitcake.plus.com) is a ZX81 emulator for the Spectrum 128 that fits in an Interface 2 cartridge. It comes in `roms/zx81.rom` (version 3.13) with his permission. It is the same one the ZX Spectrum Next and ESPectrum include.

- **Start it**: F7, brand "ZX80/ZX81", "ZX81+ on the 128K (Paul Farrow)" (F7, 7, 4). The emulator switches to the 128K if needed (it only works on the 128K and the grey +2), inserts the cartridge and the ROM's menu appears: choose the RAM (1K, 4K, 16K or 32K), the ZX81 tape loader or the copy menu. To start in it when the Pi boots, choose ZX81+ in **Model** (page 1 of the settings, or `model=zx81plus`; it used to be `model=zx81`, which is now the real ZX81). `zx81.rom` is not a Spectrum ROM: it is never offered as the 16K/48K ROM.
- **.P programs**: load them like any other file, from the browser (F1) or from the web page, also inside a ZIP. As in ESPectrum, and as Paul Farrow explains for emulators, the emulator chooses "32K RAM", types `PAUSE 5000` and, during the pause, copies the program to address 16393. It takes about 6 seconds; then type `RUN` (R and ENTER) if the program does not start by itself.
- **Back to the Spectrum**: F11 (remove the cartridge) or F7 and a model.
- **Keyboard** (`zx81kbd=`, settings page 4): the original ZX81 layout (default) or the one in Paul Farrow's ROM, with symbols and graphics moved to look like the 128's. With the ZX81 running, `PRINT USR 8255` and `PRINT USR 8252` switch between them. Alt+K shows the PC keys: Shift is SHIFT, Enter NEWLINE, Backspace RUBOUT, the cursors SHIFT + 5-8, Esc BREAK and Ctrl the full stop. The PC's symbol keys (`,`, `-`, `+`...) do not work: use SHIFT + the key, as on the ZX81.
- **Limits** (of the emulator itself): programs that use interrupt mode 2, that change the I register to a value between 64 and 127, or that read port 254 without masking the EAR and 50/60 Hz bits do not work. Paul Farrow's list of incompatible programs, with patches for some, is on his page.

## ROMs

Only the **16K/48K and 128K** ROMs are built into the kernel, so the emulator always boots. The others are loaded at power-on from the **`roms`** folder of the SD card, where they come included:

| File | Size | Machine or peripheral |
| --- | --- | --- |
| `48es.rom` | 16 KB | Spanish Spectrum+ |
| `128es.rom` | 32 KB | Spanish 128K |
| `inves.rom` | 16 KB | Inves Spectrum+ |
| `tc2048.rom` | 16 KB | Timex TC2048 |
| `ts2068.rom` | 24 KB | Timex TC2068 and TS2068 (HOME + EXROM) |
| `uk2086.rom` | 24 KB | Unipolbrit Komputer 2086 (HOME + EXROM) |
| `pentagon.rom` | 32 KB | Pentagon 128 |
| `scorpion.rom` | 64 KB | Scorpion ZS-256 (with its TR-DOS) |
| `trdos.rom` | 16 KB | Beta 128 TR-DOS 5.04T (Pentagon: .TRD and .SCL disks) |
| `gluk.rom` | 16 KB | Gluk 6.61, the service ROM of the Pentagon 512 and 1024 |
| `plus2.rom` | 32 KB | Grey +2 |
| `plus3-41.rom`, `plus3-40.rom`, `plus3-es.rom` | 64 KB | +2A and +3 (and .DSK disks): the 4.1 English, 4.0 English and Spanish ROMs; chosen in each one's "ROM version" (`plus2aver=`, `plus3ver=`) |
| `plus3e-es.rom` / `plus3e-en.rom` | 64 KB | +3e (and hard disk); chosen with `p3elang=` |
| `if1.rom` | 8 KB | Interface 1 (microdrives, RS232, ZX Net, LEC's CP/M) |
| `mf1.rom`, `mf128.rom`, `mfplus3.rom` | 8 KB | Multiface One, 128 and 3 (F5); without them, F5 does a plain NMI |
| `esxmmc.bin` | 8 KB | esxDOS 0.9.0 for the divMMC (`divmmc=esxdos`) |
| `esxide.bin` | 8 KB | esxDOS 0.9.0 for the divIDE (`divmmc=divide`) |
| `esxmmc2068.bin`, `esxide2068.bin` | 8 KB | esxDOS 0.9.0 for the TC2068 (divMMC and divIDE), with the 2068 ROM |
| `spectranet.rom` | 128 KB | Spectranet flash with the firmware installed (`spectranet=1`) |
| `zx81-ed3.rom`, `zx81-ed2.rom`, `zx81-ed1.rom` | 8 KB | Sinclair ZX81 (and ZX80 with the 8K ROM): 3rd, 2nd and 1st edition |
| `zx80.rom` | 4 KB | Sinclair ZX80 |
| `zx81.rom` | 16 KB | Paul Farrow's ZX81+, on the 128K (F7 and .P programs) |

**If one is missing** (or has the wrong size), whatever needs it becomes unavailable and the rest works:
- F7 shows it with "(ROM missing)" in red and does not let you choose it;
- `model=` boots on the 48K;
- the browser and the web page warn when loading a `.DSK`, a hard disk image or a microdrive;
- snapshots for that machine load on the 128K, with a warning.

At boot, "Missing ROMs: …" appears. Everything is explained in `roms/README.txt`, in case someone deletes a ROM by mistake.

**Your own ROMs**: `48.rom` and `128.rom` replace the ones built into the kernel, and `plus3e.rom` takes priority over the per-language +3e ones. If the ROM of the default +2A or +3 version is missing, `plus2a.rom` or `plus3.rom` is used (the old names: 4.1 and 4.0). Each model's ROM can also be chosen in its options (F1, C, page 1, "Model options"). With `rom48=`, `rom128=`, `rom128es=`, `romplus2=`, `romplus2a=`, `romplus3=`, `romplus3e=`, `rominves=` and `romif1=` you can name another file in the folder (for example `romplus3e=zxp3.rom`). The tape traps only work if the ROM has the standard routines in place.
