# Settings

*ZXMetalCircle guide. Index of guides: [docs](README.md). What the emulator is: [README](../README.md).*

## `cmdline.txt` options

On the SD card, the `cmdline.hlp` file (`cmdline-en.hlp` in English) explains all the options and their possible values. Most of them can also be changed in the emulator's settings (F1, C).

All the options go on a single line:

| Option | Values | Default |
| --- | --- | --- |
| `model=` | `16k`, `48k`, `128k`, `plus2`, `plus2a`, `plus3`, `plus3e`, `tk90x`, `tk95`, `zx80`, `zx80-8k` (Sinclair ZX80, with its 4K ROM or with the 8K one), `zx81` (Sinclair ZX81), `zx81plus` (Paul Farrow's ZX81+, on the 128K), `ace` (Jupiter Ace; its ROM is not included: guide 12), `sam` (SAM Coupé: guide 12) | `128k` |
| `autorun=` | A file on the SD loaded at power-on (path from the root; with spaces, in quotes); see «Loading something at power-on and kiosk mode» | (nothing) |
| `kiosk=` | `1`: kiosk mode (no menus; see below), `0` | `0` |
| `kioskidle=` | In kiosk mode, idle minutes before loading the autorun again: `0` (no), `2`, `5`, `10`, `30` | `0` |
| `tkula=` | TK90X and TK95 ULA: `50` (Microdigital at 50 Hz: Uruguay), `60` (Microdigital at 60 Hz: Brazil) or `ferranti` (the first export units; 48K timings) | `50` |
| `tkrom=` | TK90X ROM: `v3` (Rodolfo Guerra's, the most compatible), `v1` (original, the most widespread) or `v2` (original; the TK95 always has it). Applied at once: with a TK, it restarts with the new ROM | `v3` |
| `tkturbo=` | `1` (with the TK90X and the v3 ROM: standard tape blocks play with the v3 turbo timings, about 4000 baud, and load about 2.6 times faster with fast or real loading; v1 and v2 cannot read them), `0` (the usual timings) | `0` |
| `tklang=` | Language of the TK90X and TK95 ROM: `auto` (the menu's), `es`, `en`, `pt`, `ca`, `cs`, `de`, `eo`, `eu`, `gl`, `it`, `nl`, `no`, `pl`, `ro`, `ru`, `sv`, `vl`. The originals only have Spanish and Portuguese (other languages use Spanish): v1 chooses with the diode of the Brazilian TK90X (bit 7 of port 254 at 0 gives Portuguese), v2 and the TK95 with their Spanish or Brazilian ROM. v3 has all 17. Applied at once | `auto` |
| `updboot=` | `1`: check for a new version the first time there is network. Also on page 10 of the settings | `0` |
| `updkeep=` | Packages kept in `update/`: `2` (the installed one and the previous one) or `all` | `2` |
| `updconfig=` | On update, the configuration files: `keep` (kept; the new one is left as `.nuevo`) or `new` (the new one is used; yours is kept as `.bak`) | `keep` |
| `tape=` | `flash` (instant), `fast`, `normal` (real). With instant loading, if the tape has blocks for a custom loader (turbo, tones, pulses...), the whole tape is loaded by pulses, as with fast | `flash` |
| `tapeaccel=` | `1` (accelerate known loaders), `0` | `1` |
| `diskaccel=` | `1` (+3, +3e, TR-DOS and SAM Coupé: accelerated emulation while the disk drive is in use; copy protections are not affected; in the menu, "Accelerate floppies", in their options), `0` | `0` |
| `plus2aver=`, `plus3ver=` | ROM version of the +2A and +3: `41` (4.1 English), `40` (4.0 English), `es` (Spanish); `roms/plus3-41.rom`, `plus3-40.rom` or `plus3-es.rom` is used | `41` on the +2A, `40` on the +3 |
| `joystick=` | `none`, `kempston`, `fuller`, `sinclair1`, `sinclair2`, `cursor`, `qaop`, `timex` | `kempston` |
| `sounddev=` | `sndhdmi`, `sndpwm`, `sndusb` (Pi 4/400), `none` | `sndhdmi` |
| `speaker=` | `auto`, `beeper`, `tv`, `off` (beeper speaker model) | `auto` |
| `beeperfilter=` | `1` (removes the 1-bit whine), `0` | `1` |
| `recreated=` | `0` (never), `auto` (through a USB cable it is recognised when connected; otherwise, automatic detection), `1` (every USB keyboard is a Recreated) | `auto` |
| `logifn=` | `1`: on the Logitech K400 Plus keyboard (with its Unifying receiver), F1-F12 without pressing Fn (the media functions then need Fn), like the Logitech Options setting; the keyboard forgets it when it sleeps; the emulator asks the receiver for its connection notices and sends it again when the keyboard wakes up and links (and with the first key after 3 seconds without any), retrying if the keyboard answers with an error. The device number comes from that notice (the first paired one until then). In the menu, "K400 Plus F keys" | `0` |
| `logsd=` | Log on the SD (page 7, applied at once): `1` appends the log (the same as the serial port gives with `logdev=ttyS1`) to `SD:/registro.txt` once a second, up to 4 MB per boot; `2` also writes every USB keyboard report (modifiers and keys) and everything coming from the Logitech receiver. To send the log without a serial adapter | `0` |
| `cursors=` | `both` ("automatic": with a joystick, joystick only, and Shift + cursor key is the Spectrum's cursor key; on the ZX81 and ZX80 with Kempston, Fuller or Timex, both; on the SAM Coupé, keys), `keys` (keys only), `joystick` (joystick only). Alt+F4 switches them | `both` |
| `tabkey=` | Tab: `ext` (EXTENDED MODE) or `fire` (fire, with a keyboard joystick) | `ext` |
| `winkeys=` | Windows keys: `fire`, `ext` or `none` (nothing) | `fire` |
| `rctrlkey=` | Right Ctrl: `ss` (SYMBOL SHIFT), `fire` or `ext` | `ss` |
| `altgrkey=` | AltGr: `fire` or `alt` (Alt for the shortcuts) | `fire` |
| `joystick2=` | Player 2 joystick: same values as `joystick=`; it cannot be player 1's, nor Cursor with Sinclair 1 | `none` |
| `pad1=` | Player 1 gamepad: `auto` (connection order) or a specific gamepad, by its model and USB port (`vendor:product@port`, for example `045e:028e@1-1.3`; see guide 04) | `auto` |
| `pad2=` | Player 2 gamepad, likewise | `auto` |
| `padextra=` | The other gamepads: `p1` or `p2` (they join that player) or `menu` (menus only) | `p1` |
| `f5=` | `nmi` (F5 = NMI, Alt+F5 = files), `files` (F5 = files, Alt+F5 = NMI) | `nmi` |
| `aystereo=` | `abc`, `acb`, `bac`, `mono` | `abc` |
| `tapesound=` | `1` (loading is heard), `0` (silent) | `1` |
| `volume=` | `0` to `100`, in steps of 10 (also Alt+ + / Alt+ -; Alt+0 mutes) | `100` |
| `border=` | `none`, `standard`, `full`, `huge` | `full` |
| `scanlines=` | `1` (on), `0` | `0` |
| `intscale=` | `1` (equal pixels: integer scaling, with a frame; also with scanlines), `0` (fill the screen) | `0` (the factory `cmdline.txt` has `1`) |
| `pureblack=` | `1` (pure black also in the 16K/48K palette), `0` | `0` |
| `indicators=` | `1` (the D, H, M1-M8 and recording dot at the top of the picture), `0` (none of them; the keyboard extended-mode icon is still shown) | `1` |
| `multicore=` | `1` (image scaling on core 1, Pi 2/3/4), `0` | `1` |
| `issue=` | `3` (Issue 3), `2` (Issue 2, only affects the 16K/48K) | `3` |
| `covox=` | `0` or `1`: the Covox of the Pentagons and the Scorpion, an 8-bit DAC on port FB (DD on the Scorpion) that sounds with the AY. In the settings, «Covox» in the model's options | `0` |
| `pentturbo=` | `0` or `1`: Pentagon 1024, the board's turbo switch; with `1`, bit 4 of port EFF7 at 0 puts the CPU at 7 MHz (frame, screen and sound stay at 3.5 MHz). In the settings, «Turbo 7 MHz» in the model's options | `0` |
| `scorpturbo=` | `0` or `1`: the Scorpion ZS-256 Turbo+: reading port 7FFD runs the CPU at 7 MHz and reading 1FFD brings it back to 3.5 MHz. In the settings, «Turbo+ (7 MHz)» in the model's options | `0` |
| `scorpprof=` | `0` or `1`: the Scorpion with ProfROM 4.01 (`roms/profrom.rom`, another one with `romprof=`). In the settings, «ProfROM» in the model's options | `0` |
| `smuc=` | `0` or `1`: the Scorpion's SMUC: the mounted hard disk over IDE, its clock and its EEPROM, on the TR-DOS ports. In the settings, «SMUC (hard disk)» in the model's options | `0` |
| `pentff=` | `0` (Pentagon: port FF returns FF, like the stock machine), `1` (with the "port #FF" mod: it returns the attribute being drawn; for the original Arkanoid and other games that read it) | `0` |
| `gluk=` | `1` (Pentagon 512 and 1024 boot into the Gluk service ROM, `roms/gluk.rom`), `0` (into the Pentagon menu). Another Gluk ROM: `romgluk=` | `1` |
| `ay48=` | `1` (AY interface on the 16K, 48K, 48ES, TK90X and TK95, on the 128K ports: 0xFFFD and 0xBFFD, like the Melodik; the 128K music of the 48K games that have it), `0` | `0` |
| `tkmem=` | `1` (TKMEM-128 on the TK90X and TK95: 128 KB through port 7FFD, see [12_models_and_roms.md](12_models_and_roms.md)), `0` | `0` |
| `tkshadow=` | `1` (with the TKMEM-128, bit 3 of 7FFD shows bank 7 as on the 128K: **not on the real board**, for games such as La abadía del crimen), `0` (as the real one) | `0` |
| `turbosound=` | the models fitted with TurboSound, separated by commas (`pentagon,128k`; the `model=` names), `1` (every model that can have it) or `0` (none). TurboSound: a second AY on the 128K ports, selected by writing FE to 0xFFFD and the first one again with FF; six-channel music. On the models with an AY on those ports and on the 48K ones with the AY interface; in the settings, «TurboSound (2 AY)» in each model's options | `0` |
| `beta128=` | the models fitted with the **Beta 128** (TR-DOS, .TRD and .SCL disks), with the same names as `turbosound=`, `1` (all that can: 16K, 48K, 48ES, TK90X, TK95, 128K, 128ES and +2) or `0`. As in ESPectrum; the Pentagon always has it. In the settings, «Beta 128 (TR-DOS)» in each model's options | `0` |
| `tsfm=` | the models whose TurboSound is the **TurboSound FM** (two YM2203: each one adds three FM channels to its AY), with the same names as `turbosound=`, `1` or `0`. It only counts on models that have TurboSound; in the settings, «TurboSound FM» in each model's options. It costs CPU: on a Pi Zero or Pi 1 it may not keep up | `0` |
| `speed=` | `1`, `2`, `4`, `10` | `1` |
| `ulaplus=` | `1` (ULAplus available), `0` (disabled) | `1` |
| `snow=` | `1` (16K, 48K, 128K and +2 snow effect, like the real machine), `0` (no snow) | `1` |
| `ulatiming=` | `auto` (128K, early; grey +2, late), `early`, `late`: when the interrupt arrives on the 128K and +2 | `auto` |
| `lang=` | `es` (Spanish), `en` (English), `pt` (European Portuguese), `pt-br` (Brazilian Portuguese), `ru` (Russian) or any other language in `locales/` | `es` |
| `net=` | `auto` (WiFi if there is any network saved in `wpa_supplicant.conf`, otherwise cable), `wifi`, `eth`, `0` | `auto` |
| `tz=` | time offset in minutes (60 = mainland Spain, 0 = UK and Canary Islands, -360 = Dallas or Chicago, -300 = New York); in the menu, every zone in use from UTC-12 to UTC+14, also the half-hour and 45-minute ones | `60` |
| `dst=` | `1` (automatic, European summer time: from the last Sunday of March to the last Sunday of October), `us` (automatic, United States and Canada: from the second Sunday of March to the first Sunday of November, at 2:00 local time), `on` (always, one hour ahead) or `0` (never) | `1` |
| `ip=`, `mask=`, `gw=`, `dns=` | fixed IP (without `ip=`, DHCP is used) | — |
| `ntp=` | time server: a name or an IP (for example your router or one on your network) | `pool.ntp.org` |
| `tcpwin=` | The TCP receive window in 1460-byte segments: `10` (Circle's), `20`, `30` or `44` (64 KB, the largest). With the largest, uploads through the web are somewhat faster (see «Measuring the speed» in guide 10); on restart | `44` |
| `lec=` | `1` (LEC memory connected; on the 128K models it is used from 48 BASIC), `0` | `0` |
| `if1=` | `auto` (connects when a microdrive is inserted), `1` (always), `0` (never) | `auto` |
| `rs232=`, `zxnet=` | `1`, `0` (Interface 1 RS232 and ZX Net) | `1` |
| `divmmc=` | `0`, `esxdos` (divMMC), `divide` (divIDE: the same disk over IDE, ROM `roms/esxide.bin`) | `0` |
| `esxdir=` | folder imported into the esxDOS card, `0` for none | `esxdos_i` |
| `spectranet=` | `1`, `0` | `0` |
| `gs=` | `0`, `128`, `512`, `1024`, `2048`: the General Sound with that much memory in KB, on any model (64-bit version only). Its ROM, `roms/gs.rom`; another one with `romgs=`. In the settings, «General Sound» in «Peripherals» | `0` |
| `midi=` | `usb`, `gpio14` or `gpio8` (Pi 4 and 5): MIDI out of the 128K, +2, +2A, +3, +3e and SAM Coupé (see [11_picture_and_sound.md](11_picture_and_sound.md)); "MIDI out" in "Peripherals"; when the Pi restarts | `0` |
| `soundrive=` | the models fitted with the **Soundrive 1.05**, with the same names as `turbosound=`, `1` (all that can: the Pentagons and the Scorpion) or `0`. In the settings, "Soundrive" in each model's options | `0` |
| `sdmode=` | `1` (ports 0F, 1F, 4F and 5F) or `2` (F1, F3, F9 and FB): the Soundrive switch. In the model options, "Soundrive ports" | `1` |
| `specdrum=` | the models fitted with the Cheetah **SpecDrum** (an 8-bit DAC on port DF), with the same names as `turbosound=`, `1` (all that can: the Sinclair models and the TC2048) or `0`. In the settings, "SpecDrum" in each model's options | `0` |
| `savefmt=` | `tap`, `tzx` (format of SAVE recordings) | `tap` |
| `snapformat=` | `z80`, `sna`, `szx` (F8 format) | `z80` |
| `savetrap=` | `1` (SAVE writes to `saves/` on the SD card), `0` (disabled; on the ZX80/ZX81 and the Jupiter Ace, SAVE is done by the ROM (on the ZX80/ZX81, with its stripes) and nothing is stored: see guide 12) | `1` |
| `zx81save=` | ZX80/ZX81 and Jupiter Ace, with `savetrap=1`: `flash` (SAVE straight to the SD card), `real` (the ROM's SAVE, with its stripes and sound and taking as long as on the real machine, listened to and stored in `saves/` all the same). Version 1.15's `zx81savesd=1` (with `savetrap=0`) still stores it | `flash` |
| `multiface=` | `1` (active if its ROM is on the SD card), `0` (disabled) | `1` |
| `gpioaudio=` | `1` (with `sounddev=sndpwm`, audio also comes out of GPIO12, in mono), `0` | `1` |
| `gpiokbd=` | `48`, `plus3` (GPIO keyboard type), `0` (none) | `48` (`0` on the 26-pin Pi 1 A and B) |
| `zx81rom=`, `zx81ram=`, `zx81hz=`, `zx81fps=`, `zx81wrx=`, `zx81lowram=`, `zx81m1not=`, `zx81chr=`, `zx81sound=`, `zx81tv=`, `zx81vhold=`, `zx81tapemsg=`, `zx81printer=`, `zx81chroma=` | ZX81 and ZX80 options (see guide 12): ROM edition (`3`, `2`, `1`), memory (`16`, `1`, `2`, `3`, `4`, `32`, `48`), 50/60 Hz link (`50`, `60`), pace (`smooth`, `exact`), WRX (`auto`, `1`, `0`), RAM at 8K-16K (`0`, `1`), M1NOT (`0`, `1`) graphics board (`none`, `chr128`, `qsudg`), sound board (`none`, `zonx`, `qs`) TV sound (`0`, `1`) vertical hold (`auto`, `fixed`), real loading messages (`0`, `1`) ZX Printer (`0`, `1`) and Chroma (`0`, `1`) | `3`, `16`, `50`, `smooth`, `auto`, `0`, `0`, `none`, `none`, `0`, `auto`, `0` (`1` in the factory one), `0`, `0` |
| `aceram=` | Jupiter Ace memory (guide 12): `0` (3K, standard), `16` (19K), `32` (35K) or `48` (51K) | `0` |
| `samram=` | SAM Coupé memory (guide 12): `512` or `256` (KB) | `512` |
| `samext=` | SAM Coupé external RAM (guide 12): `0` (none) or `1` to `4` (MB) | `0` |
| `samhdd=` | SAM Coupé (guide 12): the image for the Atom Lite, its hard disk, from the root of the SD card (`hdd/sam.hdf`), or `none` | `none` |
| `samsid=` | SAM Coupé (guide 12): the SID chip, `6581`, `8580` or `0` (none) | `6581` |
| `samblue=` | SAM Coupé (guide 12): the Blue Alpha Sampler, `1` or `0` | `1` |
| `samdos=` | SAM Coupé (guide 12): disks without a DOS boot with MasterDOS (`1`) or say «No DOS», as on the real machine (`0`) | `1` |
| `acesound=` | What is heard on the Jupiter Ace: `speaker` (its speaker, as on the real machine), `mic` (the tape output: what a cassette would record) or `both` | `speaker` |
| `zx81kbd=` | `zx81` (original ZX81 layout), `128` (the 128-style layout of Paul Farrow's ROM) | `zx81` |
| `mousesens=` | USB mouse sensitivity (Kempston Mouse, or the SAM Coupé's), from `10` to `200` in steps of 10 (%): `100` is the movement as is; lower, slower | `100` |
| `logdev=` | `ttyS1` (messages through the serial port) | |

If the chosen sound device fails, the emulator automatically tries the other one.

## Languages

The emulator is in **Spanish** (the main language, built into the program), **English**, **Portuguese** (Brazilian and European) and **Russian**. Choose it with `lang=en` in `cmdline.txt` or in "Emulator language" on page 1 of the settings (F1, C), where the change is seen at once and saved with G. It is the language of the emulator's menus; the language of the TK90X and TK95 ROM is separate, in their model options (`tklang=`). The web page changes too.

- The translations are in the `locales/` folder of the SD card (visible in the web page, so they can be downloaded and uploaded): one file per language, `en.json`, with the Spanish text as the key and its translation as the value. If a translation is missing (or empty, `""`), the Spanish text is shown.
- `es.json` is only a reference: the full list of texts, for anyone who wants to translate into another language. To add one, copy `en.json` to, for example, `fr.json`, change `"_idioma"` to `"Français"` and translate the values: the emulator finds it by itself and it appears in the settings.
- The menus have the European letters: accents, diaeresis, ñ, ç, ¡¿, «», €, æ, ø, ß, the most common Central European ones (č, š, ž, ł, ő…) and the Russian **Cyrillic** (А-Я, а-я, Ё, ё): those that look like a Latin letter come from the ROM and the rest are drawn in the ROM's style.
- **Russian**: it is a first translation made with the help of an AI; if you speak Russian and see something odd, change `ru.json` and send it to us. With the menu in Russian, the TK90X with the v3 ROM and `tklang=auto` starts with its Russian ROM, and the WiFi country, if none was chosen, is Russia. File names with Russian letters (or from any language) show properly in the file browser and on the web page; when copied to esxDOS they are turned into Latin letters (Ёлка → Elka).
- The documentation is in Spanish and English: `README_es.md` / `README.md`, `cmdline.hlp` / `cmdline-en.hlp`, and the `LEEME.txt` / `README.txt` files. The log (`logdev=`) stays in Spanish.

**Keeping the translations up to date** (for developers): every text shown on screen is written in Spanish inside `T ("…")`, or inside `N_ ("…")` in tables (and translated with `T ()` when used). `build.sh` runs `tools/i18n/actualizar.py`, which:
- rebuilds `locales/es.json`;
- adds the new texts, untranslated, to the other languages;
- keeps the ones no longer used as `"_huerfano|text"` (in case the Spanish only changed slightly);
- warns about what is missing and about translations whose `%u`, `%s`… do not match the Spanish. It only warns: the build carries on.

## Settings in the emulator

From the help screen (F1), the **C** key opens the settings: ten pages with the `cmdline.txt` options that can be changed without editing the file. Options that are not used with the current choices are shown in grey and the cursor skips them: they cannot be changed until they make sense again (for example, after choosing another model): for example, the Issue 2/3 keyboard outside the 16K and 48K, the +3e language and hard disk on the other models, the SAVE format without SAVE to the SD card, or the netmask, gateway and DNS with automatic IP.

| Page | Options |
| --- | --- |
| 1 Machine | language, **brand**, model, **model options** (see below), speed, ULAplus |
| 2 Video and sound | border, scanlines, equal pixels, GPU scaling* and HDMI mode* (in `config.txt`, see [11_picture_and_sound.md](11_picture_and_sound.md)), screen refresh (50/60 Hz on the fly), exact refresh, AY sound, volume, speaker, remove 1-bit whine, sound output*, sound on GPIO12* |
| 3 Tapes and saving | loading mode, hear loading, SAVE to the SD card, SAVE format, SAVE mode (ZX80/ZX81 and Ace), F8 format, drive indicators |
| 4 Keyboard | F5 / Alt+F5, Recreated ZX, GPIO keyboard*, ZX81 keyboard, mouse sensitivity (greyed out with no mouse or when the Kempston is the joystick's) |
| 5 Joysticks and pads | players 1 and 2 joysticks, each player's gamepad, extra gamepads, PC cursor keys, keyboard fire, gamepad buttons, test gamepads (see [04_usb_gamepads.md](04_usb_gamepads.md)) |
| 6 Peripherals | Spectranet, esxDOS interface (divMMC or divIDE), import into esxDOS*, LEC memory, Interface 1, Multiface, RS232*, ZX Net*, real cassette*, invert cassette*, cassette GPIO* |
| 7 Network and time | network*, WiFi network and WiFi country (saved in `wpa_supplicant.conf` and used after a restart, see [10_network.md](10_network.md)), time zone*, summer time*, fixed IP*, mask*, gateway*, DNS*, time server*, check HTTPS*, WiFi log* |
| 8 Peripheral ROMs | Interface 1 ROM*, TR-DOS ROM* (Beta 128), Gluk ROM* (Pentagon 512 and 1024), esxDOS ROM* and Spectranet flash* (those in the `roms` folder with the right size), changes from the Pi (F2 in the file browser) |
| 9 Web server | web page* (yes, read-only or no) and its password*, system files (protected or not), settings via web (yes or no), edit text via web (yes, view only or no), log via web (no or yes) and debugger via web (no or yes) |
| 10 Update | check and install, saved package, check at boot, saved packages, settings on update; restart and turn off the Pi, safe picture and factory settings |

- **The machine running now and «Model at boot»** (page 1): «Model at boot» is the one in `cmdline.txt` (`model=`); changing it also changes the machine now. Loading a snapshot, hard disk or cartridge of another model changes the machine running now but not that option (so it is not saved by accident): then «Now: 48K (from manic.z80)» appears under the title, with two lines explaining it at the bottom. F7 changes both.
- **Brand and model** (page 1): "Brand" is that of the chosen model (Sinclair, Amstrad, Microdigital, Investrónica, Timex, Pentagon, ZX80/ZX81). With left and right, "Brand" moves to the next brand with its first model, and "Model" moves between the models of the same brand. ENTER on "Brand" opens the same chooser as F7, with the brands and their models; ENTER on "Model" goes straight to the models of its brand, where 0 takes you to the brands (ESC goes back to the settings).
- **Model options** (page 1): ENTER opens a screen with the options that only the model chosen in "Model" has (the title says which), and ESC goes back to page 1. The line shows "ENTER: 48K", or "no options" in grey on the ZX81. PgUp and PgDn do not reach this screen, which is not one more page; G and R work the same. The first line is the model's **ROM** (those in the `roms` folder with the right size). The `cmdline.txt` options keep their names:
  - **16K and 48K**: ROM (the same for both), Issue 2/3 keyboard, AY interface, TurboSound and TurboSound FM (with the AY interface), Beta 128, snow effect and pure black;
  - **Spanish Spectrum+ (48ES)**: ROM, AY interface, TurboSound and TurboSound FM (with the AY interface), Beta 128 and snow effect;
  - **128K, Spanish 128K and +2**: ROM, TurboSound (and TurboSound FM), Beta 128 and snow effect;
  - **+2A**: ROM, ROM version (4.1 English, 4.0 English or Spanish) and TurboSound (and TurboSound FM);
  - **+3**: ROM, ROM version, TurboSound (and TurboSound FM) and accelerate floppies;
  - **Pentagon 128, 512 and 1024**: ROM, TurboSound (and TurboSound FM), boot (Gluk; 512 and 1024 only), port FF, Covox, 7 MHz turbo (1024 only) and accelerate floppies (the Beta 128);
  - **+3e**: ROM, TurboSound (and TurboSound FM), +3e language, boot hard disk and accelerate floppies;
  - **TK90X and TK95**: TK ULA, TK90X ROM, its ROM language, AY interface, TurboSound and TurboSound FM (with the AY interface) and Beta 128;
  - **Inves**: ROM and bright error.
- If the chosen model did not start because its ROM was missing, choosing one in its options that is there (or a version that is there) switches to it.
- Up and down to choose; **left and right** (or ENTER) to change the value; **PgUp and PgDn** (or Tab) to change page.
- Also with the cursor keys: from the first option, **up** moves to the title; there **left and right** change page (the bar stays on the title), **ENTER** opens the list of pages to go straight to one, and **down** goes back to the options.
- **For options with more than two values** (language, model, border, tape loading, joysticks, time zone...), **ENTER opens the whole list**, with the current value highlighted: choose with the cursor keys (or the key shown in front: 1-9, 0 for the tenth and A to Z for the next ones, in lists of up to 36) and ENTER to go back to the settings; ESC goes back without changing it. The arrows still go one by one. In two-value options (yes/no), ENTER switches to the other one.
- **IP addresses are typed in**: ENTER on "Fixed IP", "Network mask", "Gateway" or "DNS server" and type the digits and dots (also on the numeric keypad); Backspace deletes, DEL empties it (automatic, with DHCP), ENTER accepts it if it is a valid IP and ESC leaves it as it was. "Time server" is typed the same way, also with letters and the hyphen (SYMBOL SHIFT + J on the GPIO keyboard): a name or an IP; DEL leaves it "automatic" (`pool.ntp.org`).
- The ROM and hard disk lists only show files without spaces in their names (`cmdline.txt` separates options with spaces).
- Changes apply **at once**, except those marked with `*`, which need the Pi to be restarted.
- **The ROMs** (16K/48K, 128K, Spanish 128K, +2, +2A, +3, +3e, Inves, Interface 1 and esxDOS), the +2A and +3 ROM version and the +3e language also apply at once: the new one is loaded and, if the Spectrum is using it (the running model, or the Interface 1 or divMMC connected), the Spectrum is reset with it; otherwise it is used when switching to that model or connecting the peripheral. The same goes for the hard disk at startup (it is mounted straight away), the time zone, summer time, "Check HTTPS" and "Invert cassette". The Spectranet flash still needs a Pi restart: it is only used the first time, after which the Spectranet uses its saved copy (`spectranet.flash`).
- **G** saves the values in `cmdline.txt`. It keeps the file's other options (`hdd=`, `ip=`, `logdev=`…) and their order, changes the ones already there and adds those that are not at their default value. It leaves a copy in `cmdline.bak` first.
- **R** restarts the Raspberry Pi. It asks for confirmation ("No" is the highlighted option) and, if there are unsaved changes, offers to save them first. Before restarting, everything pending is saved: +3 disks, microdrive cartridges, the Spectranet flash, what esxDOS wrote and the RS232 output.
- The settings show what is in `cmdline.txt` (read again when opened if there are no pending changes, in case it was changed from the web page), plus whatever is changed with the keys: F4, F6, F7, F9, F10, Alt+B, Alt+S and the peripherals (Alt+T/X/L). So G also saves those changes. What changes by itself, such as the model when loading a 128K snapshot, does not go into the settings, so it is not saved by accident. If something is unsaved, the screen says so.

## Loading something at power-on and kiosk mode

- **Load at startup** (`autorun=`, page 1): a file on the SD (the path from the root: `autorun=juegos/manic.z80`; if it has spaces, in quotes: `autorun="juegos/Manic Miner.tap"`) loaded by itself at power-on, after 2 seconds, as if chosen in the browser. Choose it in the browser: **F2** on the file, «Load at startup»; it is saved to `cmdline.txt` at once (with quotes if needed) if there were no other changes. **To remove it**: F2 on that same file, «Don't load it at startup», or F2 on any other one, «Don't load anything at startup»; in the settings, ENTER or DEL on «Load at startup»; on the web, leave it empty.
  - A **snapshot** or a **program** (`.z80`, `.sna`, `.szx`, `.p`, `.ace`, `.z81`, `.256`…): loaded as is, with its model.
  - A **Spectrum tape** (`.tap`, `.tzx`, `.pzx`, `.csw`, `.wav`): inserted, the machine is reset and the load is typed by itself: `LOAD ""` on the 48K ones (also the Timex, TK and Inves); ENTER in the menu of the 128K, +2, +2A, +3 and +3e (the loader is the first entry); on the Spanish 128K, which has no menu, a key and `load ""` in its editor. On the Pentagons and the Scorpion it is only inserted (their menu is different). It follows «Tape loading» as set (instant, fast or real).
  - A **Jupiter Ace tape**: «load name», the name of its first header (if it is bytes, it is only inserted).
  - If the file is not there, a warning is shown and it starts as usual. **Holding K** at power-on (when it is about to load, after 2 seconds) skips it.
- **Kiosk mode** (`kiosk=1`, page 1, on restart): to leave the emulator at an exhibition or in a cabinet. No menus or emulator keys: only **reset** (F12, Alt+R or the button; it loads «Load at startup» again, or resets if there is nothing), **pause** and the **volume** remain. The web becomes read-only, without the settings or the debugger, and no messages appear on screen.
  - **Leaving it**: holding **K for 2 seconds** in the first seconds after power-on turns it off until restart (and, if nothing has loaded yet, nothing loads); or remove `kiosk=1` from `cmdline.txt` on the PC. Shift + R at power-on (factory settings) also removes it.
  - **Idle: reload** (`kioskidle=`, 2, 5, 10 or 30 minutes; kiosk only: greyed out without it): if nobody touches the keyboard, the gamepads or the joystick for that long, «Load at startup» is loaded again, ready for the next person.

## Hiding files: excluir.txt

`excluir.txt`, in the root of the SD card, says which files and folders are **not shown** in the file browser (F1) or the web page. It comes ready to hide what the Raspberry Pi needs to boot: `bootcode.bin`, `start*.elf`, `fixup*.dat`, the `kernel*.img` files (which would otherwise appear in the browser as hard disk images), `armstub*.bin`, the `*.dtb` files, and the `firmware` and `certs` folders.

Format, one entry per line (anything after `#` is ignored):
- If it ends in **`/` or `\`**, it is a **folder**; otherwise, a file.
- If it **starts** with `/` or `\`, it is a path from the root of the SD card (it can have several folders: `/games/old/`); otherwise, it applies to that name in any folder.
- The wildcards `*` and `?` are allowed, and it is not case-sensitive.

The file is read again every time the browser opens, so changes (including those made from the web page) apply without restarting.

## Misspelt options in cmdline.txt

A misspelt value in `cmdline.txt` (for example `sounddev=sndpwn`) gives no error: the emulator uses the default value. At boot, ZXMetalCircle checks the file and shows a warning on screen for about 10 seconds ("sounddev=sndpwn not valid"; with "(+N)" if there are more problems). It also warns about options that do not exist and about a `cmdline.txt` with more than one line (the Raspberry Pi only reads the first). All problems are written to the log (`logdev=ttyS1`).
