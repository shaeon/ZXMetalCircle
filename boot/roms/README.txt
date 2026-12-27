roms FOLDER
===========

(English version of LEEME.txt.)

Only the ZX Spectrum 16K/48K and 128K ROMs are built into the emulator, so
it always boots. All the others are loaded from this folder at power-on. If
one is missing (or has a different size), the machine or peripheral that
needs it becomes unavailable: the rest keeps working. At boot the warning
"Missing ROMs: ..." appears with the list.

The Sinclair and Amstrad ROMs are distributed with Amstrad's permission for
use in emulators; the +3e ones, with Garry Lancaster's permission. The
Multiface ROMs are (c) Romantic Robot. esxDOS belongs to Papaya Dezign
(https://esxdos.org), for non-commercial use. The Spectranet firmware is by Dylan Smith (MIT licence).
The ZX81 emulator (ZX81+) is by Paul Farrow, www.fruitcake.plus.com, and is
included with his permission. The ZX81 ROM (by Sinclair Research, written by
Nine Tiles) is included as in EightyOne, sz81, ZEsarUX and the other ZX81
emulators.


1) ROMS THAT COME WITH ZXMETALCIRCLE
------------------------------------

 File            Size         What it is for       If it is missing...
 --------------  -----------  -------------------  ---------------------------
 48es.rom        16384 bytes  Spanish ZX          F7: "(ROM missing)".
                              Spectrum+            model=48kes: the 48K.

 128es.rom       32768 bytes  Spanish ZX          F7: "(ROM missing)".
                              Spectrum 128K        model=128kes: the 48K.
                                                   Snapshots: on the 128K.

 plus2.rom       32768 bytes  Grey ZX Spectrum +2  F7: "(ROM missing)".
                                                   model=plus2 boots the 48K.
                                                   +2 snapshots: on the 128K.

 plus3-41.rom    65536 bytes  ZX Spectrum +2A, +3  Without the one of its
 plus3-40.rom                 (4.1 English, 4.0    version, F7 says "(ROM
 plus3-es.rom                 English and Spanish  missing)", model= boots the
                              ROMs; chosen in      48K, there are no .DSK
                              each one's "ROM      disks (the browser and the
                              version":            web warn "The +3 ROM is
                              plus2aver=,          missing") and snapshots go
                              plus3ver=)           to the 128K (+2A ones may
                                                   not work). If the default
                                                   version's one is missing
                                                   (4.1 on the +2A, 4.0 on the
                                                   +3), plus2a.rom / plus3.rom
                                                   (the old names) are used.

 plus3e-es.rom   65536 bytes  ZX Spectrum +3e      No +3e and no hard disk
 plus3e-en.rom                (ZXMMC version,      (.vhd .img .raw .hdf).
                              Spanish/English)     The one for the language
                                                   chosen with p3elang=es
                                                   (default) or p3elang=en is
                                                   used. One language is
                                                   enough.

 tk90x-v1.rom    16384 bytes  Microdigital TK90X   No TK90X.
 tk90x-v2-es.rom              (originals v1 and v2 The one chosen with tkrom=
 tk90x-v2-br.rom              and Rodolfo Guerra's and tklang= is used.
 tk90x-v3-XX.rom              v3 in 17 languages)
 tk95-es.rom     16384 bytes  Microdigital TK95    No TK95.
 tk95-br.rom

 inves.rom       16384 bytes  Inves Spectrum+      F7: "(ROM missing)".
                              (Investronica)       model=inves: the 48K.

 tc2048.rom      16384 bytes  Timex TC2048         F7: "(ROM missing)".
                                                   model=tc2048: the 48K.

 ts2068.rom      24576 bytes  TC2068 and TS2068    F7: "(ROM missing)".
                              (HOME + EXROM)       model=tc2068: the 48K.

 uk2086.rom      24576 bytes  Unipolbrit           F7: "(ROM missing)".
                              Komputer 2086        model=uk2086: the 48K.

 pentagon.rom    32768 bytes  Pentagon 128         F7: "(ROM missing)".
                                                   model=pentagon: the 48K.

 scorpion.rom    65536 bytes  Scorpion ZS-256      F7: "(ROM missing)".
                                                   model=scorpion: the 48K.

 trdos.rom       16384 bytes  Beta 128 TR-DOS      The Pentagon has no disk
                              5.04T (Pentagon)     (no .TRD or .SCL).

 if1.rom          8192 bytes  Interface 1 (v2)     No Interface 1: no
                                                   microdrives (.mdr .mdv,
                                                   Alt+N), RS232, ZX Net or
                                                   LEC's CP/M.

 esxmmc.bin       8192 bytes  esxDOS 0.9.0 for     The divMMC cannot be
                              the divMMC           connected.

 esxdos/          folder      esxDOS system        The esxDOS card is not
                              (SYS and BIN) for    brought up to date by
                              this version         itself on a new version.

 spectranet.rom 131072 bytes  Spectranet flash     The Spectranet cannot be
                                                   connected.

 zx81.rom        16384 bytes  Paul Farrow's ZX81   No ZX81+ (F7) and .P
                              emulator (ZX81+      programs cannot be loaded.
                              v3.13, on the 128K)

 zx81-ed3.rom     8192 bytes  Sinclair ZX81        F7: "(ROM missing)".
                              (3rd edition)
 zx81-ed2.rom     8192 bytes  ZX81, 2nd and 1st    The 3rd is used.
 zx81-ed1.rom                 edition (zx81rom=)

 zx80.rom         4096 bytes  Sinclair ZX80        F7: "(ROM missing)".

 samcoupe.rom    32768 bytes  SAM Coupe            F7: "(ROM missing)".
 samatom.rom     32768 bytes  SAM Coupe            With the Atom Lite, B-DOS
                              (Atom Lite)          boots from a floppy.
 masterdos.bin   15750 bytes  SAM Coupe            Its disks without DOS do not boot.

If you delete one by mistake, it is in the ZXMetalCircle zip (roms folder
of zxcircle-sd.zip).


2) ROMS YOU CAN ADD YOURSELF
----------------------------

 Multiface ROMs (c) Romantic Robot:

   mf1.rom       8192 bytes   Multiface One (16K/48K)
   mf128.rom     8192 bytes   Multiface 128 (128K and +2)
   mfplus3.rom   8192 bytes   Multiface 3 (+2A, +3 and +3e); mf3.rom also works

   Without them, F5 does a plain NMI.

 Jupiter Ace ROM (rights held by Andrews UK Limited):

   jupiterace.rom   8192 bytes   Jupiter Ace (F7, "Other")

   It is on the ROMs page of the Jupiter Ace Archive:
      https://jupiter-ace.co.uk/roms.html
   Download "ACE ROM 8K" (jupiter_ace_rom.zip), unzip it, rename the ROM
   file to that name and copy it here. The two separate 4K files and the
   Deep Thought ROMs (DOS and BOOT) will not do.
   CRC32: e5b1f5f6. Without it, F7 shows "(ROM missing)".

 Your own ROMs, instead of the included ones:

   48.rom       16384 bytes   for the 16K and 48K
   128.rom      32768 bytes   for the 128K (ROM 0 + ROM 1 one after the other)
   plus3e.rom   65536 bytes   for the +3e; if it exists, it takes priority
                              over plus3e-es.rom and plus3e-en.rom

   The 64 KB ROMs are the four banks (0, 1, 2 and 3) one after the other;
   the 32 KB ones, banks 0 and 1.


3) OTHER NAMES
--------------

In cmdline.txt you can name another file in this folder for each machine:
rom48=  rom128=  rom128es=  romplus2=  romplus2a=  romplus3=  romplus3e=
rominves=  romif1=
For example, to use the same ROM as in the zxp3 core for MiST:

   romplus3e=zxp3.rom

The +3e needs the ROM version for the ZXMMC interface ("mmc"), which is
the one ZXMetalCircle emulates.

The tape loading and saving traps (instant loading, SAVE to the SD card)
only work if the ROM has the standard routines in place.


4) WHERE THEY COME FROM
-----------------------

 plus3-es.rom  Spanish +2A/+3 ROM from ZEsarUX (p2as.rom). CRC32: 0ade13f8.
             The 4.0 and 4.1 ones are the same as ZEsarUX's p2a40.rom and
             p2a41.rom (CRC32: 96e3c17a and be0d9ec4).
 48es.rom    Spanish ZX Spectrum+ ROM (Investronica, 1985) from ZEsarUX
             (48es.rom). CRC32: f051746e.
 128es.rom   Spanish 128K ROMs 0 and 1 (V:2) from ZEsarUX (128s.rom), by
             Cesar Hernandez. CRC32: 453d86b2 (ROM 0), 6010e796 (ROM 1).
 inves.rom   Inves Spectrum+ ROM from ZEsarUX (inves.rom). CRC32: 8ff7a4d1.
 tc2048.rom  Timex TC2048 ROM from Fuse (tc2048.rom). CRC32: f1b5fa67.
 ts2068.rom  TS2068 ROM from Fuse: tc2068-0.rom (HOME, CRC32 bf44ec3f) and
             tc2068-1.rom (EXROM, CRC32 ae16233a) one after the other. The
             same in MAME, ZEsarUX and Kyp's core. CRC32: 48004230.
 zx81-ed3.rom  ZX81 ROM, 3rd edition (the last one, the one almost all
             machines have), as in EightyOne (zx81.edition3.rom), sz81 and
             81-libretro (zx81.rom). CRC32: 4b1dd6eb. The 2nd and 1st,
             from EightyOne (zx81.edition2.rom and zx81.edition1.rom):
             CRC32 522c37b8 and fcbbd617.
 zx80.rom    ZX80 ROM (4K) from EightyOne and sz81. CRC32: 4c7fc597.
 samatom.rom  SAM Coupe ROM 3.0 that boots from the Atom Lite hard disk
             (AL BOOT 2.2), by Edwin Blink, who allows distributing his
             software (www.worldofsam.org/copyrights/edwin-blink). Same
             as SimCoupe's atomlite.rom. CRC32: 9cf316a8.
 masterdos.bin MasterDOS 2.3, the SAM Coupe DOS, by Dr Andy Wright, who allows
             distributing his SAM titles
             (www.worldofsam.org/copyrights/andy-wright). CRC32: 4bdb743d.
 samcoupe.rom SAM Coupe ROM 3.0, by Dr Andy Wright, who allows distributing
             it (github.com/simonowen/samrom, GPL 2, with its source
             code). CRC32: e535c25d.
 uk2086.rom  Unipolbrit Komputer 2086 ROM from MAME: uk2086_h.rom (HOME,
             CRC32 5ddc0ca2, "wersja 1.2") and ts2068_x.rom (the TS2068
             EXROM, CRC32 ae16233a) one after the other. CRC32: 74cc2d78.
             The HOME alone (16 KB) also works: the EXROM is taken from
             ts2068.rom.
 pentagon.rom  Pentagon 128 ROM, the one in MAME, ZEsarUX (pentagon.rom) and
             ESPectrum: 128p-0.rom (128 BASIC with the Pentagon menu and the
             TR-DOS entry, CRC32 124ad9e0) and 128p-1.rom (48 BASIC, CRC32
             b96a36be) one after the other. CRC32: aa1ce4bd. Its copyright
             is unclear; the other emulators include it.
 trdos.rom   TR-DOS 5.04T (Technology Research, 1986, for the Beta 128), the
             one in ZEsarUX (gb_rom_4_trdos_504t). CRC32: e212d1e0. Like the
             Pentagon's, its copyright is unclear; the other emulators
             include it. Any other 16 KB one works (romtrdos=).
 scorpion.rom  Scorpion ZS-256 ROM 2.95, the one in ZEsarUX
             (scorpion_2.95.rom): 128 BASIC, 48 BASIC, the service monitor
             and the Scorpion's TR-DOS, 16 KB each, one after the other.
             CRC32: 0c6c1ef6. Its copyright is unclear; the other emulators
             include it. The Scorpion uses its own TR-DOS, not trdos.rom.
             ZEsarUX's 2.3j also works (romscorpion=).
 gs.rom        General Sound ROM 1.05a (Stinger, 1997; fixes by psb and
             Evgeny Muchkin, 2007), ZEsarUX's gs105a.rom, 32 KB.
             CRC32: 1cd490c6. Its copyright is unclear; the other emulators
             include it. Only with gs= (64-bit version).
 opense.rom    OpenSE BASIC 3.2.1 (Andrew Owen, Source Solutions, 2011-2020;
             now maintained by Chris Smith), a free ROM for the 16K and 48K
             (GPL-2 or later; the source code is at
             https://zxdesign.itch.io/opense and in Debian's opense-basic
             package, where this one comes from). CRC32: ecae4c34. Chosen in
             "ROM" of the 48K options (rom48=opense.rom). Commands are typed
             letter by letter. The tape traps work.
 zx48k_hsp.rom ZX48k_HSP v0.1 by ruijtunes (2026), the 48K ROM
             with new, faster and more accurate routines (SQR, CIRCLE, DRAW,
             EXP, LN, SIN/COS/TAN, RND, addition, multiplication...),
             corrections of errors of the 1982 ROM and an editor where
             commands are typed letter by letter (ENTER turns the words into
             commands). Unmodified, as published by its author at
             https://github.com/ruijtunes/ZX_ROM-New-routines-Fast-Accurate
             (release v0.1, ZX48k_HSP.rom). CRC32: 0297cb34. Its new
             routines are CC BY-NC 4.0: it may be shared for free, crediting
             the author, but NOT sold: if you sell cards, kits or devices
             with this SD card, remove zx48k_hsp.rom and zx48k_hsp.txt or ask
             the author for permission. The notice, the credits and the full
             license are in zx48k_hsp.txt, which always goes with the ROM. No
             warranty; its author tested it in emulators. Chosen in "ROM" of
             the 48K options (rom48=zx48k_hsp.rom). The tape traps and esxDOS
             work.
 profrom.rom   Scorpion ProfROM 4.01 (MOA, 1997), the first 256 KB of
             Unreal Speccy's scorp_prof401.rom: four sets of the Scorpion's
             four ROMs. CRC32: 520f4c15. Its copyright is unclear; the other
             emulators include it. Only with scorpprof=1.
