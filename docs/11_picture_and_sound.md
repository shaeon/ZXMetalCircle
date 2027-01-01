# Picture and sound

*ZXMetalCircle guide. Index of guides: [docs](README.md). What the emulator is: [README](../README.md).*

## Beeper sound

The beeper (and the loading sound) goes through a speaker model taken from **Fuse** (by Fredrick Meunier: `sound/ula_filter.c`, `speaker_filter.c` and `tv_filter.c`), followed by a filter against the whine of 1-bit routines. The AY does not go through them.

1. **The ULA**: an asymmetric low-pass (rising with 36.5 µs and falling with 68.9 µs), tuned in Fuse by listening to recordings of real machines.
2. **The speaker**, according to the `speaker=` option ("Speaker" in the settings, page 2, applied at once):
   - `auto` (default, as in Fuse): the 16K and 48K sound through their **internal speaker**, and the 128K, +2 and +3 through the **television**. It changes by itself when the machine changes;
   - `beeper`: the 48K's internal speaker, which has no bass (750 Hz high-pass); it sounds thinner, like the real one;
   - `tv`: a television (100 Hz – 10 kHz);
   - `off`: no model (only the DC component is removed): the sound of version 0.55.
3. **Remove the 1-bit whine** (`beeperfilter=1`, "Remove 1-bit whine"): a 4th-order low-pass at 6 kHz. Many speech or multi-channel routines use a 10–20 kHz carrier that is not heard on the real machine; Fuse's model only lowers it by about 13 dB, so this filter stays: with the *We Are Vocoders* demo, the carrier (about 16 kHz) drops by about 50 dB and what is heard below 4 kHz stays the same.

Each model has its own volume compensation (the 48K one removes the bass and would otherwise sound quieter).

## Several cores (Pi 2, 3, 4, 5 and Zero 2 W)

On the 4-core models, each core has its own job:

| Core | What it does |
|---|---|
| 0 | The emulator: menus, USB keyboard and gamepads, network and web, SD card, sound |
| 1 | **Scaling the image** to the screen (the magnification, the scanlines, the huge border). On the Pi 5 its video hardware (HVS) does it and this core is free |
| 2 | The **emulated machine**: the Z80, the ULA, the AY and the peripherals |
| 3 | Free |

This leaves core 0 almost entirely for the network and the card: copies through the web, downloads, esxDOS or the Spectranet no longer have to wait for each frame to be emulated. On the single-core Pi 1 and Zero, everything runs on the same core, as always.

- Core 0 hands each frame to core 2 and looks after the network meanwhile. If in the middle of a frame the machine needs something only core 0 can do (a sector of the esxDOS card or the hard disk, a Spectranet socket, the ZX Net, a SAVE), it asks for it and waits. Menus, loading and snapshots always happen between two frames.
- Core 0 hands over each finished frame and core 1 scales it into the hidden page of the screen; core 0 flips the page as soon as core 1 has finished. If core 1 is still busy with the previous one, that frame is not shown (as when the emulation runs late). The image may arrive up to one frame (20 ms) later. Border or scanline changes pause core 1 for a moment.
- **Alt+D** shows how long each frame takes (out of its 20 ms): **C0**, core 0 without the time it gives to the network; **CPU**, the machine, on core 2; and **Video**, the scaling, on core 1. On the Pi 1 and Zero, core 0's time with everything included.
- `multicore=0` in `cmdline.txt` leaves the image scaling on core 0 (after a restart). The machine always runs on core 2.
- Internally: `src/cores.h` (who does what), `src/cpucore.h` (the machine), `src/videocore.h/.cpp` (the image) and Circle built with `ARM_ALLOW_MULTI_CORE`.

## Speed test

`utils/speedtest.tap` on the SD card is a program to check that the emulator runs at the right speed (the source is in `tools/speedtest`):

- **It measures the t-states of a frame**: 69888 on the 48K, 70908 on the 128K/+2/+2A, within ±2.
- **It shows the elapsed time according to the Spectrum itself** (frames × exact frame length). Every second there is a click and the border changes. Compare it with a stopwatch: after 10 minutes there should not be more than 1 second of difference.
- SPACE measures again.
- It loads on the 48K, 128K, +2 and +2A with `LOAD ""` or the Tape Loader. It does not work on the 16K, because the code goes at 32768.

The help (F1) also shows the real speed measured by the emulator, in frames per second: it should read 50.08 on the 48K and 50.02 on the 128K.

## Snow effect

On the 16K, 48K, 128K and grey +2, if a program leaves the I register pointing at slow memory (between 0x40 and 0x7F; on the 128K and +2 also between 0xC0 and 0xFF with an odd page at the top), the Z80's memory refresh clashes with the ULA's screen fetch and "snow" appears on the picture, as on the real machine. It is emulated with Weiv's phase table (the same as ESPectrum). The +2A/+3 and the clones have no snow. `snow=0` (or "Snow effect" in the settings, page 1, "Model options") turns it off. The crash that snow causes on some real 128Ks is not emulated.

## ULA timing of the 128K and +2

There were 128Ks and +2s with two different timings. On the "early" ones, the interrupt arrives with the first cycle of the frame; on the "late" ones, one cycle before, so everything the ULA does seems to be one cycle later. According to published results from real machines, the 128K usually is early and the grey +2 late, and that is how ZXMetalCircle emulates them. "ULA timing", in the model options of the settings, or `ulatiming=` (`auto`, `early` or `late`) changes it. Only programs that measure exact cycles can tell: in Mark Woodmass's "OUTI Time" the +2 says "Late", and the +2 passes all of Richard and Tim Butler's "Timing Tests - 128K", while the 128K fails the same five as the real ones (4, 17, 18, 26 and 33).

## Image: border and scanlines

**Border sizes** (the same as JSpeccy):

| Border | Image |
| --- | --- |
| None | 256 × 192 |
| Standard | 320 × 240 |
| Full | 352 × 296 (default) |
| Huge | 384 × 304 |

- The emulator always generates the image with the huge border and shows the chosen part. The less border, the bigger the Spectrum screen looks.
- With a small border, the menus enlarge the image to the full border while they are open.
- **Equal pixels** (page 2, `intscale=1`): without scanlines, the image is enlarged to fill the screen and that is hardly ever an integer factor (the full border is ×2.43 at 720p and ×3.65 at 1080p), so some pixels take 2 rows or columns and others 3. With "yes" the largest integer factor that fits is used (×2 at 720p and ×3 at 1080p with the full border; ×4 at 1080p with the standard one) and all pixels come out equal, with a black frame around. With scanlines the factor is already an integer except when it falls below 90 % of the screen (see below); with "Equal pixels" the integer one is used then too. It is "yes" in the factory `cmdline.txt`; without the line (an older `cmdline.txt`) it is "no", as before.
- **The GPU only scales ×2 or ×4**: it stores the scale factor with one bit less (1/3 becomes 0x5554) and with ×3 an extra column appears; it also stretches each axis on its own, so it is only used if the framebuffer divides the display exactly. The rest of the enlargement is done by the CPU (for example ×6 = 3 on the CPU × 2 on the GPU).

**Scanlines**:
- The Raspberry Pi GPU scales the image keeping its aspect ratio. So the framebuffer always has the same aspect ratio as the screen, and each Spectrum pixel takes r × r pixels (r = 2 or 3).
- In each group of r lines, the last one is drawn at half brightness. The GPU then applies an integer scale, so all the scanlines look the same.
- The emulator chooses r and the scale so the image is as big as possible. For example, with the full border:

  | Screen | Visible image |
  | --- | --- |
  | 1920×1080 | 1056×888 |
  | 1920×1200 or 1600×1200 | 1408×1184 |
  | 4K | 2112×1776 |

  The calculation is in `src/videolayout.h` and is checked by `test/host/scanlines_layout_test.cpp`.
- **Size with scanlines**: the biggest integer magnification that fits is used (for example, x5 with the standard border at 1200 lines, which fills the screen). On the Pi 2, 3 and 4, if that magnification leaves the image below 90 % of its size without scanlines, a **fractional magnification at native resolution** is used: each Spectrum line takes 3 or 4 screen lines (or 4 or 5, depending on the case) and the last one is darkened. At those resolutions the difference between lines is hardly noticeable, and the image takes the same space as without scanlines.
  - Examples: the huge border at 1200 lines goes from x3 (76 %) to x3.95 (99 %); at 1080 lines, every border fills the screen.
  - On the Pi 1 and the Zero, with less power, the integer magnifications with a small framebuffer are kept.
  - On the 4-core Pis this scaling runs on core 1 (see "Several cores").
- **Sharpness**: `config.txt` has `scaling_kernel=8`, which makes the GPU enlarge with the nearest-neighbour method. Without that line, the GPU smooths the image when enlarging it and, without scanlines, the letters look blurred. It can be changed from the settings (page 2, "GPU scaling"): **sharp (8)**, nearest neighbour; **soft (6)**, the GPU's own without the line; and **very soft (3)**, sinc without side lobes, closer to a TV set. Together with "HDMI mode" (below), it goes to `config.txt` instead of `cmdline.txt`: the GPU reads it before the emulator starts, so it applies when the Pi restarts, and saving asks whether to restart now. The emulator changes only that line (the first one outside the `[pi3]`, etc. sections; if missing, it adds it before them) and leaves the previous file in `config.bak`. On boot, a value other than 8, 6 or 3 is shown as the closest one. **On the Pi 5** the image is enlarged by the HVS (the display controller) instead of the processor (with scanlines, only horizontally: the processor draws the lines; with the Timex 512-pixel lines, all by the processor): with 8, sharp (nearest pixel); with 6 or 3, filtered. There it applies at once when saving. F1 › System › H says what enlarges it ("Scaling: HVS, sharp", "HVS, filtered" or "CPU").
- If the screen is too small, the emulator says so and does not turn them on. Writing more pixels per frame costs some CPU; on a Pi Zero it may be noticeable.
- **HDMI mode** (settings, page 2): **automatic** (the mode the TV asks for, without `hdmi_group`/`hdmi_mode`); TV modes (`hdmi_group=1`): **1080p 50 Hz**, **720p 50 Hz**, **1080p 60 Hz**, **720p 60 Hz** (`hdmi_mode=31`, `19`, `16` or `4`), **576p 50 Hz** and **480p 60 Hz** in 4:3 (`17` and `2`) and in 16:9 (`18` and `3`), **576i 50 Hz** interlaced in 4:3 and 16:9 (`21` and `22`, for TVs and capture cards that prefer it); and PC monitor modes (`hdmi_group=2`): **800x600**, **1024x768** and **1280x1024** at 60 Hz (`hdmi_mode=9`, `16` and `35`), for 4:3 monitors that don't accept 576p. At 50 Hz the Spectrum's frames match the screen's ones, and some capture cards or screens only behave with one of them. With 576p or 480p the TV mode starts by itself (each pixel in 2 × 2, see "Composite video"); with "Screen refresh" set to follow the machine, 576p 50 Hz and 480p 60 Hz switch to each other on the fly (if the screen has both), and on a PC monitor a custom 50 Hz mode is tried. Saving writes `config.txt` (the previous one stays in `config.hdmi`) and asks whether to restart. It leaves a single `hdmi_group` line and a single `hdmi_mode` line: repeated ones at the top and in `[all]` sections are removed (the firmware keeps the last one, so with two the new mode might not apply); the ones in other sections (`[pi4]`…) are left alone. If `disable_overscan=1` (the factory one) is missing and there is no hand-set `overscan_…` nor `disable_overscan=0`, it is added: without it, in TV modes the firmware leaves a black frame (32 pixels in 576p/576i/480p, 48 in 720p and 1080p) and the picture is no longer pixel-exact. A misspelt line (for example `hmi_mode=16`) is not understood by the firmware and does nothing: it can be deleted by hand. On the next boot a **15-second countdown** asks whether the picture looks right: any key (USB, GPIO or a gamepad) keeps the new mode; if nothing is pressed, because the screen shows nothing, the previous `config.txt` comes back and the Pi restarts. On boot, an `hdmi_group`/`hdmi_mode` not in the list is shown as "automatic", and `hdmi_safe=1` too (saving then removes it, with the countdown). Untested on the Pi 5, whose firmware may ignore these lines.
- **Screen refresh** (settings, page 2, `refresh=` in `cmdline.txt`): changes the screen between 50 and 60 Hz **on the fly**, without restarting and keeping the size. **unchanged** (`0`, if the line is missing) leaves the boot mode; **per machine** (`auto`) puts 60 Hz with the 60 Hz machines (TS2068, TK with the 60 Hz ULA, NTSC ZX81...) and 50 Hz with the others (the Pentagon too); **50 Hz** and **60 Hz** keep it fixed. The factory `cmdline.txt` has `refresh=auto`; an older one, without the line, stays as it was. It is applied at once and again whenever the machine changes (F7, a snapshot of another model, the TK's ULA). On a TV the same-size CEA mode is asked for (1080p 16↔31, 720p 4↔19, 576p/480p...), if the TV lists it in its EDID; on a monitor, a custom mode (`hdmi_cvt`) if the refresh range of its EDID allows it. If it cannot be done the screen stays as it is and the log says why (`refresh:` lines). HDMI sound is restarted after each change. On the Pi 1 to 4 through the firmware's TV service (VCHIQ). On the Pi 5, whose firmware does not have it, the emulator re-times the HDMI itself with BMC64's code (by aminch, from BMA800XL): only between 720p and 1080p at 50 and 60 Hz (CEA 4↔19 and 16↔31), with the same picture. Never after booting with `hdmi_safe=1` (the R recovery).
- **Exact refresh** (settings, page 2, `genlock=`; "yes" in the factory `cmdline.txt`, "no" if the line is missing): with the screen at 50 or 60 Hz, it adjusts the pixel clock so the screen runs at the machine's **exact** rate: 50.08 Hz for the 48K, 50.02 for the 128K, 48.83 for the Pentagon, 60.11 for the TS2068... So every Spectrum frame is one screen frame, with no skipped or repeated frames (perfectly smooth scrolling). The screen is measured and, if the adjustment fits (Pi 1 to 3: ±3 %; Pi 4: −3 % to +0.5 %), the clock moves there in small steps so the screen keeps the signal; if it does not fit (for example a 48K with the screen at 60 Hz), nothing is touched and the log says so. HDMI sound follows the clock, so it plays at its exact pace. It works well with "Screen refresh" set to "per machine". F1 › System shows the rate with hundredths. Some TVs or capture cards may not accept a non-standard rate: if the picture drops, turn it off. F1 › System, **H**: a test screen with the mode, the measured rate, the machine's rate and the EDID; 5 / 6 for 50 / 60 Hz, O / P to move the pixel clock ±0.1 % (up to ±5 %, without the option's limits), 0 to put it back.
- **No picture? Recovery on boot**: holding **R** (USB or GPIO keyboard) for two seconds while the Pi starts removes `hdmi_group`, `hdmi_mode` and the composite video lines from `config.txt` and adds `hdmi_safe=1` (on HDMI) (640×480, which almost every screen shows); the previous file stays in `config.rescate`. With **Shift + R** (CAPS SHIFT + R on the GPIO keyboard), `config.txt` and `cmdline.txt` also go back to the factory ones (copies in `config.rescate` and `cmdline.rescate`), also in safe mode. The activity LED blinks (3 or 6 times) and the Pi restarts; then a screen tells what was done and ENTER opens the settings on "HDMI mode". The R is only looked at during the first seconds after boot.

## Composite video (CRT TV)

Through the composite video output (the 4-pole 3.5 mm jack, TRRS, on the Pis that have it) the firmware always gives a **720 × 576 display in PAL** or **720 × 480 in NTSC**, also in the progressive modes, which output one row out of each two (288 or 240 lines). With that display size (and also with HDMI at 576p or 480p) the emulator switches by itself to a **TV mode**:

- A framebuffer of exactly the display size, which the GPU does not scale, with each Spectrum pixel as 2 × 2. In progressive, one TV line comes out for each Spectrum line, none lost or repeated; in interlaced both rows come out, one in each field.
- 360 × 288 fits in PAL and 360 × 240 in NTSC: the full border loses 4 lines at the top and 4 at the bottom (PAL); in NTSC the standard border remains.
- No scanlines or "Equal pixels" (they are greyed out): the TV already draws its own.
- In NTSC, the menus (296 lines high) do not fit in 240: while one is open they are enlarged as before.

It is chosen in the settings, page 2, **"Video output"** (on restart): **HDMI**, **PAL 288p**, **PAL 576i**, **NTSC 240p** or **NTSC 480i** (the "i" ones, interlaced). It is not available on the Pi 400, 5 or 500, which have no composite without Linux. With composite, "HDMI mode", "Screen refresh" and "Exact refresh" are greyed out and do nothing (PAL or NTSC is set by the firmware at boot), and the 50/60 Hz test in System does not open.

When saving, the restart question also offers **"Sound through the jack and restart"** (the same jack carries the sound: "Sound output" becomes jack (PWM)). On boot with the new output the same 15 s countdown as with "HDMI mode" appears, on the TV: any key keeps it; touching nothing brings the previous output back and the Pi restarts. **R** at boot (see "No picture?" above) also removes everything about composite and goes back to HDMI at 640x480.

What is written in `config.txt` (before the `[pi…]` sections):

```
sdtv_mode=18           # PAL 288p; 2 PAL 576i, 16 NTSC 240p, 0 NTSC 480i
sdtv_aspect=1          # 4:3
hdmi_ignore_hotplug=1  # Pi 0-3: composite even with an HDMI plugged in
enable_tvout=1         # Pi 4: needed (and turns HDMI off); already so on the others
disable_overscan=1     # after the sdtv_ lines (otherwise it has no effect)
```

Going back to **HDMI** removes `sdtv_mode`, `sdtv_aspect`, `hdmi_ignore_hotplug` and `enable_tvout` (only the top ones, not those in sections), and `disable_overscan` stays as it was. An `sdtv_mode` set by hand without `hdmi_ignore_hotplug` or `enable_tvout` (composite only when no HDMI is plugged in) shows as HDMI in the menu and is left alone unless the option is changed.

## Sound

- **Stereo AY**: the three channels are spread between the two speakers, and the centre channel is heard on both sides at half volume. The possible layouts are:
  - **ABC** (default, the most common);
  - **ACB**;
  - **BAC**;
  - **mono**.

  Chosen with `aystereo=` or changed on the fly with F9. With the GPIO12 output the sound is always mono.
- **TurboSound** («TurboSound (2 AY)» in each model's options, or `turbosound=` with the list of models that have it, such as `turbosound=pentagon,128k`; `1` for all of them): NedoPC's card, very common on the Pentagon and also sold for the 128K. It adds a second AY on the same ports: writing FE to 0xFFFD selects the second chip and FF the first one again; the registers (0 to 15) then go to the selected chip. Two-chip PT3 music (Vortex Tracker, NSID_Emu) and many Russian demos play six channels; a program that does not know about it never writes FE or FF as a register, so it keeps sounding through the first chip. Both chips use the F9 layout and are added together. Each model has it fitted or not, like the real card, so the Pentagon can have it and the 128K not. It can go on every model with an AY on the 128K ports (128K, +2, +2A, +3, +3e, Pentagon) and on the 48K ones with the AY interface; not on the Timex 2068, whose AY is on other ports. F1 shows «AY ×2». The .SZX snapshots keep the second chip in a chunk of their own («AY2»; other emulators skip it) and fit TurboSound to their model when loaded; .Z80 and .SNA cannot hold it and the second chip starts from zero.
- **TurboSound FM** («TurboSound FM» in each model's options, or `tsfm=` with the list of models; only with TurboSound fitted): the later NedoPC card with two Yamaha YM2203 instead of two AYs. Each YM2203 has an AY inside (the SSG, emulated by the same AY as always) plus three FM channels with four operators each, so TFM music (TFM Music Maker, the PT3 + FM players) gets twelve channels. Control byte written to 0xFFFD: `11111FSC`, where C picks the chip (1 the first, as on TurboSound), S = 0 makes reads of 0xFFFD return the FM status instead of the AY register, and F = 1 switches FM off; the reset leaves the first chip, AY reads and FM off, so a program that does not know about it hears only the AYs. Registers 0 to 15 go to the AY, from 0x10 upwards to FM. The FM core is [ymfm](https://github.com/aaronsgiles/ymfm) (Aaron Giles, BSD-3-Clause), the one MAME uses, with the clock of the AY; one FM carrier at full level sounds about as loud as one AY channel, and it is centred (the YM2203 is mono). FM timers and the busy flag are not emulated (the players do not use them). It costs CPU: with six FM channels playing, the emulation of a frame takes about 70% longer on the PC, so on a Pi Zero or Pi 1 it may not keep up. F1 shows «TS FM». The .SZX snapshots keep the FM registers in a chunk of their own («TSFM»), after the «AY2» one.
- **Loading sound**: as on the real Spectrum, the tape signal reaches the speaker and the pilot tone and the data can be heard. It is only heard when loading at real speed: in fast mode the emulator runs flat out and goes silent, and in instant mode there is no signal. Turned off with `tapesound=0`.
- **Beeper**: see "Beeper sound" (speaker model and 1-bit whine filter).

- **General Sound** ("General Sound" in "Peripherals", or `gs=` with the memory: `128`, `512`, `1024` or `2048`; off by default): X-Trade's card (1997), with its own **12 MHz Z80**, its ROM (`roms/gs.rom`, ZEsarUX's 1.05a; another one with `romgs=`) and four 8-bit channels with volume; it plays MOD modules and effects sent by the program (many Russian games and demos). It works on **any model**, like a bus card: ports 0xBB (commands and status) and 0xB3 (data), and 0x33 with bit 7 resets it. Memory: 128 KB as shipped, 512 KB with X-Trade's module (the most common) and 1 or 2 MB like the ZX Multisound; its firmware counts it at start-up, and with 2 MB it takes about 8 seconds to be ready. Channels 1 and 2 go left and 3 and 4 right. It uses CPU (its Z80 does about three and a half times the Spectrum's work; on the PC a frame takes a little over twice as long), so **for now it is only in the 64-bit version** (Pi 3, 4 and 5); in the others the option does not show. It is not saved in snapshots.
- **Soundrive** ("Soundrive" in each model's options —F7, the model, SPACE—, with "Soundrive ports" for the mode; or `soundrive=` with the list of models and `sdmode=1` or `2`; off by default): the Russian card with four 8-bit DACs, like four Covox, in stereo: channels A and B go left and C and D right. It was used for sample music and in demos. It was a card for the Russian clones, so it works on the **Pentagons and the Scorpion** (on the Sinclair models, Velesoft explains that only some ports work, because the AY and 7FFD ports are not fully decoded); more models can be added if needed. On the others the option does not show. It is version 1.05, with its two modes (a switch on the card): **mode 1** uses the original Soundrive ports, **0F, 1F, 4F and 5F** (A, B, C and D; the card decodes A0 = 1 and A5 = 0, and A4 and A6 pick the DAC), and **mode 2**, **F1, F3, F9 and FB** (it decodes A0 = 1 and A2 = 0, and A1 and A3 pick the DAC). In mode 2, FB is also the Pentagon Covox port: with both on, both sound. As on the card, few lines are decoded, so other ports write to it too (in mode 1, the Scorpion Covox DD; in mode 2, the divMMC E3 or the General Sound B3). The ports are write-only (the Kempston and Beta 128 1F are read, so they do not clash; with TR-DOS paged in, 1F belongs to the Beta). Reset does not clear the DACs. In .SZX files it goes in a block of ours, `SDRV`.
- **SpecDrum** ("SpecDrum" in each model's options, or `specdrum=` with the list of models; off by default): Cheetah's drum machine, an 8-bit DAC (a ZN428) on **port DF**, write-only, heard on both sides. It was used by its own drum program, with its sound kits on tape. It plugged into Sinclair Spectrums, so it works on the **Sinclair models (16K to +3e) and the TC2048**, as in Fuse; more models can be added if needed. On the others the option does not show. As in Fuse, only the low byte of the port is decoded; it does not clash with the Kempston mouse, which reads DF. In Soundrive mode 1, DF is also its channel D. Reset does not clear the DAC. In .SZX files it goes in the `DRUM` block, Fuse's.

## 128K MIDI out

The 128K, the Spanish 128K, the +2, the +2A, the +3 and the +3e have an RS232/MIDI socket that sends MIDI (output only). The signal is bit 2 of the AY's I/O port (register 14), and the ROM and programs send each byte in software, bit by bit, at 31250 baud (8N1). It is used by 128 BASIC's `PLAY` with the `Y` command (the MIDI channel: `PLAY "Y1cde"` plays on the AY and sends the notes to channel 1), and by programs like ZX MIDI Player.

The emulator watches that line with its exact t-state, rebuilds the bytes like a serial receiver and sends them out of the Pi. It is chosen in "MIDI out" in "Peripherals" (or `midi=`; off by default), only on those models and on the SAM Coupé (on the others it is greyed out), and it applies when the Pi restarts:

- **USB** (`midi=usb`): to the first USB MIDI device plugged in, a synthesizer or a USB-MIDI interface (it can be plugged in with the emulator running). Whole messages are sent (with "running status" filled in).
- **Serial on GPIO14** (`midi=gpio14`, pin 8; on every Pi): the serial port at 31250 baud. No logging through the serial port, which uses that pin.
- **Serial on GPIO8** (`midi=gpio8`, pin 24; only on the Pi 4 and 5, which have more serial ports): it leaves GPIO14 for logging. Not with the +3 keyboard, which uses GPIO8.

For the serial output you need a MIDI socket (5-pin female DIN) and two resistors, as the MIDI specification asks for 3.3 V: from the GPIO pin, a **10 Ω** one to DIN pin **5**; from **3.3 V** (pin 1 or 17), a **33 Ω** one to pin **4**; and pin **2** to ground. The GPIO table is in [03_gpio.md](03_gpio.md).

The **SAM Coupé** has a true MIDI output on its own port (FD): each byte takes 320 µs and an interrupt tells when it is done. What it sends goes out the same way.

## Issue 2/3 and speed

- **Issue 2/3**:
  - on 16K/48K Issue 2 boards, the EAR bit read from port 0xFE is set both by the EAR bit (4) and by the MIC bit (3) of the last OUT. On Issue 3 and later, only by EAR;
  - some old programs, written for Issue 2 boards, only read the keyboard properly in that mode;
  - the default is Issue 3. It is changed with `issue=2` or in the settings (F1, C, page 1, "Model options"), and only affects the 16K and 48K models;
  - .Z80 snapshots save and restore this setting.
- **Speed**:
  - F10 cycles between x1, x2, x4 and x10;
  - above x1, several frames are emulated for each screen frame and the sound is muted;
  - x10 equals a 35 MHz Z80. Whether it is reached depends on the Raspberry Pi: the Pi 3/4 should have power to spare, a Zero may not get there.
