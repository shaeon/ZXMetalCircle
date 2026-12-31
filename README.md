# ZXMetalCircle

[*Leer en español*](README_es.md)

*The Spanish README (`README_es.md`) is the reference; if they differ, it is the one that is up to date. Change history (in Spanish): [`CHANGELOG.md`](CHANGELOG.md).*

**Usage guides** (building, writing programs and saving to tape, GPIO pins, USB gamepads...): the [`docs`](docs/README.md) folder.

(The project was first called ZXCircle: the files and the code keep that name.)

Bare-metal ZX Spectrum emulator (16K to +3e) for the Raspberry Pi, written in C++ on top of Rene Stange's [Circle](https://github.com/rsta2/circle) library.

It does not need Linux: the Pi boots straight into the emulator from the SD card.

Author: **Shaeon (Carlos Palmero)**, © 2026.

## Thanks

- To **José Luis Sánchez**, for **JSpeccy** and **ZXBaremulator**, which inspired this project, and for **z80cpp**, the Z80 CPU it uses.
- To **Rene Stange**, for the **Circle** library, on which the whole emulator is built.
- To the **RetroWiki** group (https://www.retrowiki.es), for their help and for keeping the community alive.
- To **Jordi** (https://jbinary.itch.io), for his advice about the Spectrum.
- To **Víctor Iborra (EremusOne)**, for **ESPectrum** (https://github.com/EremusOne/ESPectrum), the Spectrum emulator for ESP32.
- To **Rodolfo Guerra**, for the TK90X v3 ROMs in 17 languages, included with his permission, and for his help with the TK90X and TK95 (https://sites.google.com/view/rodolfoguerra).
- To **Paul Farrow** (http://www.fruitcake.plus.com), for his ZX81 emulator for the Spectrum 128 (ZX81+), included with his permission.

The licence and the credits can also be seen in the emulator itself: F1 and then **A**.

## Credits and origin of the code

- **Interface 1 ZX Net network**: a translation of SpectRusty's (© 2020-2022 Rafal Michalski, LGPL 3 or later). **RS232**: based on Fuse's (Gergely Szász, GPL 2 or later).
- **Beeper speaker model**: from Fuse (Fredrick Meunier: `ula_filter.c`, `speaker_filter.c`, `tv_filter.c`, GPL 2 or later).
- **Loader acceleration**: adapted from Fuse (Philip Kendall and others: `loader.c`, `loader_detector.c`, GPL 2 or later).
- **Instant loading and tapes**: the LD-BYTES trap and the registers it leaves follow Fuse (`tape_traps.c`); the polarity of TZX blocks follows libspectrum, and the TZX format its specification (<https://worldofspectrum.net/TZXformat.html>); the PZX format follows the pzxtools specification (Patrik Rak).
- **Protected disks**: the weak area of the +3 Speedlock follows SAMdisk (Simon Owen, MIT, `IsSpectrumSpeedlockTrack`); CRC errors in the header and the weak stretch of sectors with several copies follow Fuse (`disk.c`).
- **Spectranet** © Dylan Smith (https://spectrum.alioth.net), firmware under the MIT licence; the card emulation is based on Fuse's (Philip Kendall and others, GPL v2 or later).
- **esxDOS 0.9.0** © 2005-2026 Papaya Dezign (https://esxdos.org): ROM and system files, unmodified, for non-commercial use.
- **Mbed TLS** 3.6 (Apache-2.0), **jsmn** (MIT, Serge Zaitsev), **ZXInfo API** (api.zxinfo.dk) and **Spectrum Computing** (ZXDB). **Mozilla** root certificate list (MPL-2.0).
- **Multiface ROMs** © Romantic Robot UK Ltd (`roms/mf1.rom`, `mf128.rom`, `mfplus3.rom`).
- **ZX81+** © Paul Farrow (http://www.fruitcake.plus.com): ZX81 emulator for the Spectrum 128 as an Interface 2 cartridge, version 3.13 (`roms/zx81.rom`), unmodified, included with his permission; the way of loading .P files follows ESPectrum.
- **+3e ROMs** by Garry Lancaster (https://worldofspectrum.org/zxplus3e/), version 1.43 for the ZXMMC; free distribution with Amstrad's permission.
- **zxp3** by Kyp (https://github.com/Kyp069/zxp3) and **MiST** (`sd_card.v`): reference for the ZXMMC and the SD card.
- **MAME** (https://github.com/mamedev/mame): uPD765 controller and floppy PLL (BSD-3-Clause, Olivier Galibert); the .DSK reading and the MFM track generation follow its code. Licence text in `third_party/mame/LICENSE`.
- **WD1793** (the Pentagon's Beta 128 controller, `src/wd1793.cpp`): ESPectrum's, © 2017 Juan Carlos González Amestoy, adapted to ESPectrum by Víctor Iborra (MIT); here with the disks in memory. The TR-DOS paging follows Fuse.
- **ZX81 and ZX80**: the ULA (the picture made by the CPU, the NMI and its wait states, and the TV that looks for the syncs) is picozx81's (Ian Jordan, https://github.com/ikjordan/picozx81, GPL 2 or later), which comes from sz81/z81 (Russell Marks and others) and EightyOne (Michael D. Wynne and others); ported to z80cpp. The ZX81 ROMs (1st, 2nd and 3rd edition) and the ZX80 one (© Sinclair Research, written by Nine Tiles) are included as in those emulators.
- **ymfm** (https://github.com/aaronsgiles/ymfm): the FM part of the YM2203 for TurboSound FM (BSD-3-Clause, Aaron Giles), in `third_party/ymfm` with its licence text.
- **reSID** (by Dag Lem, GPL 2 or later; the copy at https://github.com/simonowen/resid): the SAM Coupé's SID, in `third_party/resid`, unmodified.
- **HDMI mode switching on the Pi 5**: `src/kms` from BMC64 (Randy Rossi, https://github.com/randyrossi/bmc64), written by aminch for BMA800XL (GPL 3); also used to flip pages. Small additions marked in the files (the firmware's pixel format, `Hvs::Replace`).
- **Z80 CPU**: [z80cpp](https://github.com/jsanchezv/z80cpp) by José Luis Sánchez (GPL 3), in `third_party/z80cpp`, from its develop branch (December 2026: the new prefix decoding and breakpoints by address), with the execution in a template to avoid virtual calls, an idea by José Hernández (https://github.com/doraemoncito/z80cpp).
- **ULA, contention, floating bus, paging and AY-3-8912**: ported to C++ from José Luis Sánchez's [JSpeccy](https://github.com/jsanchezv/JSpeccy).
- **ROMs**: JSpeccy's (Spectrum and Interface 1); the Spanish Spectrum+, Spanish 128K, Spanish +2A/+3, Inves Spectrum+ and Pentagon 128 ones and TR-DOS 5.04T, ZEsarUX's (César Hernández; the Pentagon's, also in MAME and ESPectrum, and TR-DOS have an unclear copyright); the Gluk 6.61 service ROM of the Pentagon 512 and 1024 (Mr Gluk), the one in Unreal Speccy Portable and MiSTer (same situation); ZEsarUX's Scorpion ZS-256 2.95 ROM and the Scorpion ProfROM 4.01 (MOA), the one in Unreal Speccy (same situation); the General Sound 1.05a ROM (Stinger, 1997, with the 2007 fixes), the one in ZEsarUX (same situation). Amstrad allows the Spectrum ROMs to be distributed for use in emulators.
- **Jupiter Ace**: the interrupt mode 2 bus value (the two video RAMs, ORed) and the half-readable character RAM follow Pedro Gimeno's research (Retrocomputing Stack Exchange, question 20350); `tools/jtap2sptap.py` is his (CC0, public domain), tidied up.
- **SAM Coupé**: the timing and behaviour of the ASIC follow [SimCoupe](https://github.com/simonowen/simcoupe), by Simon Owen, Dave Laundon and Allan Skillman (GPL 2 or later). Its sound chip, the SAA1099, behaves after [SAASound](https://github.com/stripwax/SAASound), by Dave Hooper and Simon Owen. Its ROM 3.0, by Dr Andy Wright, who allows distributing it, is the one in the [samrom](https://github.com/simonowen/samrom) repository (GPL 2, with its source code). MasterDOS 2.3 is also his, and he [allows distributing it](https://www.worldofsam.org/copyrights/andy-wright). The Atom Lite ROM (AL BOOT 2.2) and B-DOS are by Edwin Blink, who [allows distributing](https://www.worldofsam.org/copyrights/edwin-blink) his software.
- **Circle**: Rene Stange (GPL 3). The Circle fix for DHCP with a wrong UDP checksum comes from **MetalNext**, by David Crespo (GPL 3).

## AI assistance and resources

Parts of this emulator were developed with the assistance of Claude (Anthropic), used for code, tests, debugging and documentation. Access to Claude was provided by Advanced Computer Trading, S.L. (actsl.com), which also authorises the publication of this work under the license below. All design decisions, integration, testing on real hardware and final review were carried out by the author, Shaeon (Carlos Palmero).

## License

Copyright (C) 2026 Shaeon (Carlos Palmero).

This program is free software: you can redistribute it and/or modify it under the terms of the **GNU General Public License** as published by the Free Software Foundation, either **version 3** of the License, or (at your option) any later version. See [LICENSE](LICENSE).

Version 3 is required because the Circle library and z80cpp are licensed under the GPL v3. Third-party code keeps its own copyright notices and licenses, all compatible with the GPL v3: Fuse (GPL v2 or later), SpectRusty (LGPL v3 or later), MAME uPD765 and floppy PLL (BSD-3-Clause), ymfm (BSD-3-Clause), reSID (GPL v2 or later), Mbed TLS (Apache-2.0), jsmn (MIT), Spectranet firmware (MIT).

The ROMs and system files distributed with the emulator are not covered by the GPL and belong to their respective owners: the Sinclair and Amstrad ROMs are distributed with Amstrad's permission for use in emulators; the +3e ROMs with Garry Lancaster's permission; Paul Farrow's ZX81 emulator with his permission, as long as the emulator is not sold; esxDOS (Papaya Dezign) for non-commercial use; the LEC CP/M by Jiří Lamač, free for non-profit use with credit. The Raspberry Pi firmware and the WiFi firmware are downloaded by `build.sh` and keep their own licences (`LICENCE.broadcom` and the files in `firmware/`).

## Disclaimer

This project is provided **"as is", without warranty of any kind**, express or implied, including but not limited to the warranties of merchantability and fitness for a particular purpose. In no event shall the authors or contributors be liable for any claim, damages or other liability arising from the use of this software, of the hardware it runs on, or of any connected equipment (including anything wired to the GPIO pins). Use it at your own risk.

ZX Spectrum and Sinclair are trademarks of their respective owners; Raspberry Pi is a trademark of Raspberry Pi Ltd. This project is not affiliated with or endorsed by them.

## Status (version 1.17)

Done:

- 16K, 48K, Spanish Spectrum+, 128K, Spanish 128K, +2 (grey), +2A, +3 and +3e models, with JSpeccy's timings.
- Investrónica's Inves Spectrum+: no contention, its own frame timings (imd.guru's logic analyser measurements), RAM under the ROM, the OUT to port 254 ANDed with memory and the other quirks of its TAHC10 chip (see guide 12).
- Spec256 (in F7, "Other"): 48K and 128K games in 256 colours with no attribute clash, with Alberto Conde's `.256`, the classic Spec256 and EmuZWin package (`.GFX` + `.SNA` + `.CFG` + `.B00`…) or EmuZWin's `.ezx`, with their backgrounds and colour mixing; F8 saves them as a `.256` (see guide 12; the games do not come with the emulator).
- Jupiter Ace (in F7, "Other"): its own machine, with Forth, from 3K to 51K, its `.tap` and `.tzx` tapes (instant or real), SAVE to the SD card and its `.ace` snapshots. Its ROM is not included: it is at <https://jupiter-ace.co.uk/roms.html> ("ACE ROM 8K") and is copied as `roms/jupiterace.rom` (see guide 12).
- SAM Coupé (in F7, "Other"): its own machine, with 256K or 512K (and up to 4 MB external), the four screen modes (including the 512 x 192 one), its 128 colours and its BASIC. With its disks (`.mgt`, `.sad` and `.dsk`), also for writing and formatting, `.sbt` programs, its hard disk (Atom Lite), its stereo sound (SAA1099), the SID and the Blue Alpha Sampler, the mouse, both joysticks, MIDI out, its tapes (also SAVE to the SD card) and its `.ssn` snapshots (see guide 12).
- Timex TC2048, TC2068, Timex Sinclair 2068 and Unipolbrit Komputer 2086: the SCLD's video modes (second screen, 8×1 colour and 512-pixel high resolution), the AY and Timex joysticks of the 2068, .DCK cartridges (DOCK, EXROM and HOME), snapshots with their video mode, silent loading as on the real machines and the 2068's own keyboard (see guide 12).
- Pentagon 128, 512 and 1024, the most widespread Russian clone: its timings (71680 T, 48.83 frames a second), no contention, port FF stock or with the "port #FF" mod, 512 KB on the 512 and 1 MB with port EFF7, 16 colours, the CMOS clock and the 7 MHz turbo on the 1024, Covox, its ROM with the Pentagon menu and its **Beta 128 with TR-DOS** (also on the 48K and 128K, as in ESPectrum): .TRD and .SCL disks that boot when opened and saving to the disk (see guide 12).
- Scorpion ZS-256, the other big Russian clone (in F7, with the Pentagons under "Russian"): 256 KB with port 1FFD, its 64 KB ROM with the service monitor and its built-in Beta 128 with its own TR-DOS, the MAGIC button (F5) with the service monitor, Covox on DD, no contention; optionally the Turbo+ (7 MHz), ProfROM 4.01 and the SMUC hard disk interface.
- Microdigital TK90X and TK95, the Brazilian 48K clones, with Rodolfo Guerra's v3 ROMs in 17 languages; optionally the TKMEM-128 memory expansion (8 banks of 16 KB through port 7FFD, without the 128 ROM) and an AY interface on the 128K ports (also on the 16K, 48K and Spanish Spectrum+), so 48K games with 128K music play it (see guide 12).
- Memory and I/O contention, floating bus and 0x7FFD reads on the 128K (English and Spanish).
- Full border and screen redrawn according to the t-state, so multicolour and border effects work.
- ULAplus: 64-colour mode, including palette changes in mid-frame.
- **Snow effect** on the 16K, 48K, 128K (English and Spanish) and grey +2, as on the real machine (Weiv's phase table): with the I register in slow memory, the Z80's refresh disturbs the ULA's screen fetch. `snow=0` turns it off.
- Selectable border size (none, standard, full, huge) and scanlines.
- Beeper and AY-3-8912 at 48 kHz, through HDMI or the 3.5 mm jack (PWM). The AY has selectable stereo (ABC, ACB, BAC or mono), and TurboSound (two AYs, six channels), TurboSound FM (two YM2203, twelve channels) and, in the 64-bit version, the General Sound (its own 12 MHz Z80, MOD modules, up to 2 MB) are optional. The beeper goes through a speaker model taken from Fuse.
- Digital sound cards, each one on the models that had it: Covox (Pentagon and Scorpion), Soundrive 1.05 (four 8-bit DACs in stereo, Pentagon and Scorpion) and Cheetah's SpecDrum (Sinclair models and TC2048).
- MIDI Out of the 128K, Spanish 128K, +2, +2A, +3 and +3e (`PLAY "Y..."` and the programs that use it) and of the SAM Coupé, to a USB MIDI device or to the serial port on the GPIO at 31250 baud (see guides 03 and 11).
- Loading sound: the tape signal is heard through the speaker, as on the real Spectrum.
- Issue 2 or Issue 3 keyboard and emulation speed x1, x2, x4 or x10.
- TAP, TZX, PZX and CSW tapes with three loading modes:
  - **instant**: trap in the ROM's LD-BYTES, as in Fuse: at 0x0562 (it works whether the routine is entered at 0x0556 or straight half-way, as Ocean's Cabal loader does). It leaves the registers as the ROM does (the same as Fuse's `tape_traps.c`) and returns through SA/LD-RET, which restores the border and enables interrupts;
  - **fast**: real pulse loading at top speed, with the stripes visible;
  - **real**: pulse loading at normal speed.
- **Model**: if a TZX says in its hardware info block (0x33) that it does not run on the current model, on inserting it you are asked whether to switch to one where it runs (for example, from 128K to 48K).
- **"Turbo" blocks with ROM timings**: they also load instantly, as in JSpeccy.
- **Block browser (F3)**: lists what is on the tape, like Fuse's: the ROM headers ("Program:", "Bytes:" with name, address and length) and their data, the turbo blocks, tones, pulses and pauses, and in another colour what helps to find your way in a multiload: the TZX texts and groups ("Level 2") and the "STOP THE TAPE" blocks. The ">" marks where the tape is. ENTER leaves it stopped at the start of the chosen block: instant loading reads from there, and in fast or real mode it starts by itself when the program reads it. Home and End go to the first and last block.
- **TZX as in Fuse (libspectrum)**: the first pulse of a block that follows a pause, or at the start of the tape, is low level (this matters to loaders that measure each bit as low plus high level, such as Basil the Great Mouse Detective's); a pause of 0 does not change the level; stop blocks (0x20 with pause 0, and 0x2A on the 16K and 48K) stop the tape, but the loader can start it again, because multiloads use them between levels; at the end of the tape, it cannot.
- **Loader acceleration** (`tapeaccel=1`, default), adapted from Fuse (`loader.c` and `loader_detector.c`, by Philip Kendall, GPL 2 or later): in fast loading, and in blocks instant loading cannot take, if the loop waiting for each tape edge is a known one (the ROM's and its copies in RAM, Microprose, Alkatraz, Digital Integration, the search loaders), during the data the edge is brought forward and the registers are left as if the loop had found it. Pilot tone and sync pulses are emulated normally. It also works with many turbo loaders. With Cabal (Ocean, 128K) in fast loading, the emulated frames drop from 31,031 to 12,455; with a test tape with a standard and a turbo block, from 4,710 to 2,213, with no wrong bytes (`test/host/accel`).
- Automatic tape start and stop.
- TZX:
  - signal blocks: 0x10 (standard), 0x11 (turbo), 0x12 (tone), 0x13 (pulses), 0x14 (pure data), 0x15 (direct recording), 0x18 (CSW, uncompressed or Z-RLE) and 0x19 (generalised data);
  - control blocks: 0x20 (pause/stop), 0x23 (jump), 0x24/0x25 (loops), 0x26/0x27 (call sequence and return), 0x28 (select), 0x2A (stop if 48K), 0x2B (level) and the informative ones;
  - with a **0x28** block (tapes with several parts or versions), the tape stops and a list appears to choose what to load: cursor keys and ENTER, or the option's number; ESC carries on with the next block;
  - non-standard blocks are always loaded by pulses, even if instant loading is selected;
  - a block with no pause followed by a stop, or at the end of the tape, ends with its final edge and 1 ms, so the loader can read the last bit (*Shadow of the Beast*, *Astro Marine Corps*);
  - the deprecated blocks 0x34 (emulation info) and 0x40 (snapshot), from format revisions up to 1.13, are recognised and skipped;
  - format specification (revision 1.20): <https://worldofspectrum.net/TZXformat.html>.
- Standalone .CSW files (versions 1 and 2, RLE and Z-RLE).
- .PZX files (Perfect ZX Tape): pulses (PULS), data with its initial level (DATA), pauses (PAUS), texts (BRWS) and stops (STOP). They keep the real polarity of the signal, which TZX does not: some loaders need it (Forbidden Planet). Data blocks with ROM timings also load instantly.
- **Polarity**: in the block browser (F3), the **P** key inverts the tape signal. It is for TZX files that have it the wrong way round (with Forbidden Planet's, the loader slips half a bit and never finishes). It goes back to normal when another tape is inserted.
- **Tape block editing**: in the block browser (F3), F2 copies, moves, deletes and renames blocks (a header goes with its data), also into another tape (TAP and TZX are converted only when nothing is lost). Changes stay in memory until saved; saving over the same file keeps the original as `.bak`. Not for TZX files with jumps or loops, CSW or PZX.
- Interface 2 cartridges (.ROM).
- **Sinclair ZX81 and ZX80** (4K and 8K ROM), emulated for real (not on a Spectrum), with picozx81's ULA (F7, brand ZX80/ZX81; see guide 12):
  - the three ZX81 ROM editions, 1K to 48K of RAM, 50 or 60 Hz;
  - .P, .81, .P81, .O and .80 programs from the browser, the web page or a ZIP, with instant or real loading, and SAVE to the SD card;
  - .Z81 snapshots (EightyOne's format) with F8;
  - high resolution (WRX, LowRAM, CHR$128, Quicksilva UDG) and colour with Paul Farrow's Chroma 81 / Chroma 80;
  - sound: ZON X-81 and Quicksilva cards, or the TV sound of the VSYNC;
  - ZX Printer: F11 tears off the paper and saves it as PNG and text;
  - the USB keyboard's symbols typed as on the ZX81 and ZX80, and a grey screen in FAST mode, as on a TV set.
- ZX81+, Paul Farrow's ZX81 emulator (on the 128K): F7, or loading a .P program from the browser or the web page.
- Interface 1 with up to 8 microdrives (.MDR and .MDV cartridges, read and write), RS232 and ZX Net network.
- 528 KB LEC memory expansion (48K, and from 48 BASIC on the 128K models), with which LEC's CP/M 2.2 on microdrives works (included in `cpm/`).
- Saving with SAVE: the blocks saved by the ROM go to .TAP files in the SD card's `saves` folder.
- Snapshots: .Z80 (versions 1, 2 and 3), .SNA (48K and 128K), .SZX and .SP loading; saving as .Z80 v3, .SNA or .SZX with F8.
- Recording of the tape signal (MIC output) with Alt+W, for programs with their own saving routines.
- Spectrum +3 with disk drive: .DSK disks (standard and extended, with protections: weak sectors, Speedlock, long tracks, CRC errors) and 720K disks (the drive becomes a 3.5" one by itself), with MAME's uPD765 controller.
- Spectrum +3e (Garry Lancaster's ROMs) with a hard disk on a ZXMMC card: .VHD, .IMG, .RAW and .HDF images.
- divMMC with esxDOS 0.9.0: its card is an image (`hdd/esxdos.img`) and whatever is left in the `esxdos_i` folder is copied into it; divMMC ports on the +3e; on the TC2068 with its ROM, esxDOS's TC2068 version. Or a divIDE (`divmmc=divide`) with the same disk as IDE master.
- Spectranet network card, with the official firmware.
- Your own ROMs for any machine (`roms` folder of the SD card). OpenSE BASIC 3.2.1, a free ROM, is included as an alternative ROM for the 16K and 48K, and ZX48k_HSP by ruijtunes, the 48K ROM with faster and more accurate routines (CC BY-NC 4.0: not for sale; see `roms/README.txt`).
- Network over WiFi or cable: web server to manage the SD card from a browser, with the emulator settings and a text editor (`cmdline.txt`, `.pok`…) (it can be turned off, made read-only or protected with a password), time by NTP, and search and download of programs from ZXDB over HTTPS, from the web page or from the emulator's own file browser (F3).
- Settings screens in the emulator (F1, C), with saving to `cmdline.txt` and Pi restart. F7 chooses the model by brand (Sinclair, Amstrad, Investrónica, Timex, Microdigital...), and each model has its own options (its ROM, among them).
- WiFi network chosen from the Pi itself (settings, page 7), with a list of the nearby networks by signal strength and the connection step on screen.
- System screen (F1, S): Pi model and RAM, CPU and temperature (with undervoltage and throttling warnings), screen, sound, version and SD card. The time now shows the seconds everywhere.
- Menus and web page in Spanish, English, Portuguese and Russian (more languages can be added without recompiling).
- On the 4-core Pis, the emulated machine runs on one core, the image scaling on another, and the network, the card, USB and sound on another.
- The GPU's scaling filter can be chosen in the settings: sharp, smooth or very smooth (`scaling_kernel` in `config.txt`).
- SD card file browser with folders and jump by letter; when reopened, the cursor stays on the last file chosen. With F2: rename, delete, create folders, copy and move (with a progress bar), protected like the web page (`filechanges=0` turns it off).
- **Pokes and cheats**: Alt+C lists the game's pokes from a .POK file (in `pokes/`, or downloaded from ZXDB when there is network), and Alt+O enters a POKE by hand.
- **Booting from a USB stick without a microSD card**: the first USB disk becomes `SD:`. A card reader also works with the card in any slot (the first one with a card is used), and while it is being searched for the screen says so.
- Hot-plug USB keyboard. On the Logitech K400 Plus, F1-F12 can work without the Fn key (settings, page 4).
- Tape input from a real cassette player, through a GPIO (with a comparator) or a USB sound card (Pi 4/400), with recording to .TZX (Alt+G).
- Real Spectrum keyboard and two Atari joysticks through GPIO, with pastbytes' wiring for ZXBaremulator: 48K, Spectrum+, 128 and grey +2 keyboards (8 × 5) or the +2A/+2B/+3 one (13 × 11), chosen with `gpiokbd=` (see below).
- Kempston, Fuller, Sinclair 1/2, Cursor/AGF/Protek and QAOPSpaceM joysticks, used with USB gamepads or the keyboard's cursor keys. Kempston is decoded by A5 only, like the original interface, so it also works with games that do not read port 0x1F (Las Tres Luces de Glaurung, Silent Shadow).
- Hot-plug USB gamepads (up to 4):
  - with a known mapping: PS3, PS4 DualShock, Xbox 360, Xbox One, Switch Pro and 8BitDo;
  - generic HID gamepads, including Mayflash adapters in DirectInput mode;
  - "Test gamepads" screen (settings, page 5), to see each button as the Spectrum gets it.
- Kempston mouse (with wheel, like the Kempston Mouse Turbo) using a USB mouse.
- Recreated ZX Spectrum USB keyboard in the game layer (Layer A): through a cable it is recognised when connected (VID:PID), otherwise by automatic detection.
- Multiface One (48K), Multiface 128 (128K) and Multiface 3 (+2A). Triggered with F5 or with the GPIO NMI button.
- **Note**: F5 does the NMI, which the Multiface, the divMMC (the esxDOS browser) or the Spectranet answer. If none is connected (for instance, with the Multiface turned off), F5 opens the emulator's file browser: on the real machine an NMI nobody answers resets the 48K (its ROM jumps to 0) and does nothing on the 128K. Up to 1.13 it was sent anyway and the 48K reset.
- **Debugger in the web page** (`debugweb=1`): pause, steps (with "Step over interrupts"), breakpoints and watchpoints with conditions and a counter, disassembly with the names of the ROM routines, memory, stack, AY registers, the ports used and what answers each one, and the screen viewer; also on the ZX80/ZX81. And the **log** on the web (`weblog=1`) or on the SD (`logsd=1`).
- **Picture**: HDMI or **composite video** (PAL or NTSC) through the four-pole jack; "HDMI mode" with 1080p, 720p, 576p and 480p at 50 or 60 Hz; the screen at 50 or 60 Hz on the fly, with "Exact refresh" so it keeps pace with the Spectrum; "Equal pixels" (integer scaling with a black frame); and, if there is no picture, holding **R** for two seconds at power-on recovers it.
- **Loading something at power-on** (a snapshot, or a tape whose load is typed by itself) and **kiosk mode**, with no menus, which loads it again after some minutes without playing (settings, page 1; see guide 5).
- **Restarting and shutting down the Pi** from the settings (page 10) and from the web, and a **reset button** on the GPIO.
- Options in `cmdline.txt`.

**RS232** (`FORMAT "t";9600`, `OPEN #4;"t"`, `PRINT #4`, `INPUT #4`, and `OPEN #3;"t"` so that `LPRINT` and `LLIST` go through it):
- The Pi acts as a terminal on **TCP port 2323**: connect from the PC with `telnet Pi-IP 2323`, `nc IP 2323` or PuTTY in "Raw" mode. What the Spectrum sends comes out there, and what you type reaches it.
- If nobody is connected, the output is appended to `saves/rs232.txt` on the SD card: so `LLIST` with `OPEN #3;"t"` "prints" the listing to a file.
- It is emulated as in Fuse: the IF1 ROM sends and reads the bits one by one through port 0xF7, and the bytes are rebuilt by counting accesses, regardless of the chosen speed. The IF1 always sees a ready terminal (DTR).

**ZX Net network** (`FORMAT "n";1`, `SAVE *"n";2`, `LOAD *"n";1`, `OPEN #4;"n";2`…):
- The Pis running ZXMetalCircle on the same local network form a Spectrum network: packets travel over **UDP on port 5050**, by broadcast.
- The emulation is SpectRusty's (Rafal Michalski, LGPL 3), translated to C++: it recognises each byte of the packets (8-byte header and up to 255 data bytes) by the timing of the accesses to port 0xF7 and sends them whole; the UDP format is SpectRusty's, so it should also talk to it.
- `rs232=0` and `zxnet=0` disable them (also in the settings, peripherals page). The Interface 1 must be connected (`if1=1`).

**Tested on the PC**: a program with `FORMAT "t";9600`, `OPEN #4;"t"`, `PRINT #4;"HOLA RS232"` and `INPUT #4;a$` sends "HOLA RS232" + CR + LF and receives "ZX OK"; and two emulated Spectrums joined in memory pass a program with `SAVE *"n";2` on station 1 and `LOAD *"n";1` on station 2. TCP and UDP still have to be tested on the Pi.

## Building

How to set up the compiler on Linux or Windows and generate the SD card: [docs/01_building.md](docs/01_building.md).

## 32 and 64 bits

The same code is built for 32 bits (AArch32) and 64 bits (AArch64). `config.txt` picks the kernel for each model:

- **Pi 1, Zero and Pi 2**: 32 bits.
- **Pi 3, Zero 2 W, 4 and 400**: 64 bits. The 32-bit kernels are also on the SD card: to use them, set `arm_64bit=0` and the 32-bit kernel in the `[pi3]`, `[pi02]` or `[pi4]` section of `config.txt` (the file itself explains the lines).
- **Pi 5 and 500**: 64 bits (Circle does not support 32 bits on them). Differences from the other models:
  - **Page flipping by the HVS**: the Pi 5 firmware does not flip pages (`SetVirtualOffset`) and showed all of them, one above the other and small. The emulator shows the right page itself through the HVS (the display controller), with code from BMC64 (`src/kms`), so there is triple buffering as on the Pi 1 to 4. If that cannot be done, a single page is used and some tearing may be seen.
  - **The HVS scales the image**: the Pi 5's GPU does not scale the framebuffer as on the other models, so the emulator leaves the image at its own size and the HVS enlarges it to the display, sharp or filtered as set in "GPU scaling". With scanlines, the CPU draws the lines (the normal one and the dark one) at the Spectrum's width and the HVS enlarges only horizontally; the Timex 512-pixel lines are enlarged by the CPU.
  - **Sound through HDMI0** (the connector next to the power input): Circle's HDMI sound does not work on HDMI1. With no jack, PWM goes out through GPIO12 and GPIO13, which are GPIO keyboard lines, so it is only used with `gpiokbd=0` (before, on HDMI1, PWM made the keyboard look as if it were typing by itself).
  - No multi-core yet: the image is scaled on core 0.

**No tearing**: on the Pi 1 to 4 the image is drawn with triple buffering (three pages that take turns), so it is never drawn into the page being shown or the one about to be shown, and no tearing is seen at normal speed. At x2 speed or more some may be seen. On the Pi 5 the HVS flips the pages (see above).

**Smooth scrolling**: the Spectrum produces 50 frames per second and many screens run at 60 Hz, so some frames last longer than others and scrolling judders. By default, "Screen refresh" sets the screen to the machine's rate (`refresh=auto`) and "Exact refresh" fine-tunes it (`genlock=1`). If the screen does not accept that, choose another mode in "HDMI mode", with F1, C, page 2 (for example, 1080p or 720p at 50 Hz), without editing `config.txt`.

Both versions have the same Spectrum features. In 64 bits the code is somewhat larger and the compiler has more registers to optimise the Z80 with; to compare speeds there is `bench=1` in `cmdline.txt`, which measures how long each frame takes to emulate on the 48K, 128K, +3 and TC2048 (with 1.13, on a 64-bit Pi 3B: 3.8 ms the 48K and 4.4 ms the 128K and +3, out of the 20 ms of a frame) and saves it to `SD:/medida.txt`.

**Testing in QEMU**: `QEMU=1 ./build.sh "1 3-64"` leaves in `qemu/` kernels built with `ZX_QEMU` (no sound, because QEMU does not emulate HDMI or PWM and Circle hangs when trying, and a fixed IP for QEMU's user network). The Pi Zero is tested in 32 bits (`qemu-system-arm -M raspi0 -bios qemu/kernel.img`, no options) and the Pi 3 in 64 bits (`qemu-system-aarch64 -M raspi3b -kernel qemu/kernel8.img`, with the `cmdline.txt` options in `-append`). Those kernels do not go on the SD card.

- **Tested**: in QEMU (32-bit Pi Zero and 64-bit Pi 3) and on real Raspberry Pis: Pi 1 (also the 26-pin one), Pi 3, Pi 4, Pi 5 and 500.

## Installing

1. Format an SD card as FAT32.
2. Copy the whole content of `sdcard/` (or of the release's `ZXMetalCircle-x.xx-sd.zip`) onto it.
3. Also copy your `.TAP` files, organised in folders as you like.
4. Connect a USB keyboard and an HDMI screen, and power on the Pi.

**To update** to a new version, copy the contents of `sdcard/` over your SD card. The kernels, `config.txt`, `cmdline.txt` and the help files are replaced, and your games, `saves/`, `snaps/`, `descargas/` and the esxDOS card (`hdd/esxdos.img`, which new versions do not include) are not touched. If you have your own changes in `cmdline.txt` (or for the WiFi), keep a copy first and put them back.

## Usage guides

Everything about how to use the emulator is in the [`docs`](docs/README.md) folder, in English and Spanish:

| # | Guide | Contents |
| --- | --- | --- |
| 01 | [Building](docs/01_building.md) | building on Linux and Windows (WSL), testing in QEMU |
| 02 | [Writing programs and saving to tape](docs/02_basic_and_tape.md) | BASIC programs, `SAVE` to the SD card, loading them |
| 03 | [GPIO pins](docs/03_gpio.md) | pins, real keyboard and joysticks through GPIO, real cassette |
| 04 | [Joysticks and USB gamepads](docs/04_usb_gamepads.md) | two players, which gamepad belongs to whom, button profiles |
| 05 | [Settings](docs/05_settings.md) | `cmdline.txt` options, the settings (F1, C), languages, `excluir.txt` |
| 06 | [Keyboard and mouse](docs/06_keyboard_and_mouse.md) | keys, simultaneous keys, diagnostics, Recreated ZX, Kempston mouse |
| 07 | [Files and tapes](docs/07_files_and_tapes.md) | drives, ZIP files, snapshots, Interface 2 cartridges |
| 08 | [Disks](docs/08_disks.md) | +3 and .DSK disks, +3e and hard disk, divMMC and divIDE with esxDOS |
| 09 | [Peripherals](docs/09_peripherals.md) | Spectranet, Interface 1 and Microdrives, LEC and CP/M, Multiface, ULAplus |
| 10 | [Network](docs/10_network.md) | WiFi, web server and time, searching and downloading programs, TNFS |
| 11 | [Picture and sound](docs/11_picture_and_sound.md) | border and scanlines, sound, Issue 2/3 and speed, several cores |
| 12 | [Models and ROMs](docs/12_models_and_roms.md) | Spanish Spectrum+ and 128K, Inves, Timex, TK90X and TK95, Pentagon, Scorpion, ZX81 and ZX80, the ROMs |
| 13 | [Updating the emulator](docs/13_updating.md) | updating from GitHub (page 10 of the settings) |
| 14 | [SAM Coupé snapshots](docs/14_sam_snapshot.md) | how to use them and the `.ssn` format inside |

## Structure

```
Boot and kernel
src/main.cpp         entry point (creates the kernel and starts it)
src/kernel.*         boot, main loop, audio sync, function keys
src/kernel*.cpp      the rest of the kernel by topic: tape, files, pokes, gamepads (and "Test
                     gamepads"), ZX81, Spectrum, system, WiFi, updating, HDMI mode, screen
                     refresh rate, logging to the SD card, K400 Plus and bench=1
src/factory.S        factory config.txt and cmdline.txt (recovery with Shift+R)
src/version.h        emulator version

Machines
src/machine.h        models and their timings; machinebase.h: what the kernel sees of a machine
src/spectrum.*       the Spectrum: joins memory, ULA, ports and peripherals
src/zxmemory.*       RAM, ROMs and paging
src/ula.*            ULA (and the +2A/+3 Gate Array, the TK ULA): picture, contention, floating bus
src/pagers.*         peripherals that page memory
src/timexdock.*      Timex .DCK cartridges
src/cmos.*           Pentagon 1024 CMOS clock
src/zx81.*           Paul Farrow's ZX81+ (the ZX81 on a 128K)
src/zx81machine.*    real ZX81 and ZX80 (picozx81's ULA)
src/samcoupe.*       SAM Coupé (after SimCoupe)
src/samstate.cpp     its snapshots (.ssn)
src/samtape.cpp      its tapes
src/deflate.*        zlib compressor
src/saa1099.*        SAM's SAA1099 sound chip (after SAASound)
src/wd1772.*         WD1772 floppy disk controller
src/rawfloppy.*      raw floppy disks (.MGT, .SAD and .DSK)
src/zxprinter.*      ZX Printer
src/palette.h        Spectrum and ULAplus colours (RGB565)
src/roms.S           embedded ROMs

Sound
src/ay8912.*         AY-3-8912 (and TurboSound's two)
src/tsfm.*           TurboSound FM (two YM2203, with ymfm)
src/gsound.*         General Sound (its own 12 MHz Z80); gsavail.h: which builds have it
src/audiomixer.*     samples (beeper, AY, DACs) per t-state, speaker model
src/midiout.*        128K MIDI Out (USB or serial)

Tapes and files
src/tape.*           TAP/TZX/PZX/CSW tape (pulses, instant loading and blocks)
src/tapedeck.*       what the Spectrum does with the tape (traps, acceleration, start and stop)
src/snapshot.*       .Z80/.SNA/.SZX/.SP snapshots
src/filetypes.*      what each extension is (for the browser, the web page and ZIP files)
src/inflate.*        zlib decompressor (CSW Z-RLE blocks and .SZX pages)
src/zipfile.*        ZIP file reader (central directory, deflate and CRC)
src/pokfile.*        pokes from .POK files and typed by hand
src/filecopy.*       copying in chunks, without stopping the emulator
src/exclusions.*     files and folders that are not shown (SD:/excluir.txt)

Disks
src/plus3disk.*      +3 disk drive (wrapper around MAME's code)
src/beta128.*        Beta 128 with TR-DOS; wd1793.*: its controller (ESPectrum's)
src/divmmc.*         divMMC and divIDE
src/ata.*            IDE disk (divIDE and SMUC)
src/smuc.*           Scorpion SMUC
src/sdcard.*         SD card in SPI mode (+3e ZXMMC and divMMC)
src/harddisk.*       hard disk image in a file (VHD, IMG, HDF) with fast seek
src/esxfolder.*      esxDOS card (image) and import from the esxdos_i folder

Network and peripherals
src/interface1.*     Interface 1, microdrives (.MDR and .MDV) and RS232
src/zxnet.*          Interface 1 ZX Net network (from SpectRusty)
src/if1link.*        RS232 (TCP 2323) and ZX Net (UDP 5050) over the Pi's network
src/spectranet.*     Spectranet (flash, W5100); snetcircle.*: its sockets on Circle
src/network.*        network: WiFi/cable, NTP, summer time, mDNS
src/wificonfig.*     saved WiFi networks (wpa_supplicant's file)
src/webdaemon.*      own HTTP server, in chunks and with 4 workers
src/webserver.*      the web page to manage the SD card and the text editor; webfiles.*: its rules for files and text
src/tnfs.*           TNFS client (read); tnfsbrowser.*: TNFS servers in the file browser
src/download/        HTTPS client and ZXDB search; circleglue.* joins Mbed TLS with Circle
src/updater.*        updating from a GitHub release; updatefs.*: its files on the SD card

Keyboards, gamepads and cassette
src/hostinput.*      gathers the USB keyboards and dispatches what arrives
src/zxkeyboard.*     USB keyboard -> Spectrum matrix and joysticks
src/recreated.*      Recreated ZX Spectrum keyboard (game layer, by VID:PID or detection)
src/gpiokeyboard.*   real keyboard, joysticks and buttons through GPIO
src/padassign.*      which gamepad belongs to each player; padprofile.*: what each button does
src/usbport.*        each device's USB port ("1-1.3")
src/earinput.*       EAR input from a real cassette; earsource.*: GPIO with a comparator or USB card

Picture and display
src/video.*          framebuffer with triple buffering and text drawing (UTF-8, European letters)
src/videolayout.h    framebuffer size for scanlines; widelines.h: the Timex 512-pixel lines
src/cores.h          who does what on each core; cpucore.h: the machine, on core 2 (Pi 2 to 5)
src/videocore.*      image scaling on core 1 (Pi 2/3/4)
src/displaymode.*    HDMI mode and pixel clock on the fly (Pi 1-4 through the firmware, Pi 5 with src/kms)
src/displaychoose.*  which mode to ask for to run at 50 or 60 Hz, and the EDID
src/pi5plane.*       page flipping and image scaling by the HVS on the Pi 5
src/kms/             Pi 5 HVS and modes (from BMC64)
src/configtxt.*      changes to config.txt

Menus and settings
src/menu.*           file browser, help, settings and credits screens
src/settings.*       settings screens (F1, C) and saving to cmdline.txt
src/optcheck.*       checks cmdline.txt and warns about unknown options or values
src/i18n.*           languages (locales/*.json)

Libraries, tools and tests
third_party/z80cpp/  José Luis Sánchez's Z80
third_party/mame/    MAME's uPD765 and PLL, compatibility layer, .DSK images
third_party/ymfm/    ymfm (YM2203 FM, TurboSound FM)
third_party/resid/   reSID (the SAM Coupé's SID)
third_party/mbedtls/ Mbed TLS 3.6 (zxmc_config.h: reduced configuration)
tools/i18n/          actualizar.py: keeps the translations up to date
tools/circle/        patches build.sh applies to Circle
tools/jtap2sptap.py  Jupiter Ace .tap to the Spectrum format and back (Pedro Gimeno, CC0)
test/host/           tests on the PC (the ones GitHub Actions runs)
```
