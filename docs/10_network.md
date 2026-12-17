# Network

*ZXMetalCircle guide. Index of guides: [docs](README.md). What the emulator is: [README](../README.md).*

## Network: WiFi, web server and time

**Models**: WiFi on the Raspberry Pi 3, 3B+, 3A+, 4, 400, Zero W and Zero 2 W, and **in testing on the Pi 5 and 500** (Circle warns that on the Pi 5 WiFi may be unstable with an HDMI display at the same time; its firmware, `brcmfmac43455-sdio.raspberrypi,5-model-b.*`, is also in `firmware`). The Pis with a network socket (1B, 2B, 3B, 4, 5) can also use cable, as can a USB network adapter supported by Circle. With `net=auto` WiFi is used if there is any network saved in `wpa_supplicant.conf`; to force cable, `net=eth`.

**Setting up the WiFi from the Pi**: Alt+F1 (or F1 and then C), page 7 "Network and time", and ENTER on **"WiFi network"**:
1. The Pi looks for the networks around it (a few seconds) and lists them **from strongest to weakest signal**: the name, the signal (**good** in green, **fair** in yellow, **weak** in red) and whether it has a **password**, is **open** or is already **saved**; the connected one is marked with `*`. Below them, the saved networks that are not in range ("no signal"), **"Other network (hidden)..."** to type the name of a hidden network (exactly: case matters) and **"Search again"**. It also searches if the Pi started with cable or without network: then it starts just the WiFi chip to search. Only 2.4 GHz networks are listed.
2. Choose a new network and type its **password** (if it is open, it is saved straight away) (8 to 63 characters; empty if the network is open). It is shown while typing, so you can check it; **TAB** hides it or shows it again. Capitals with Shift or CAPS SHIFT; symbols with Ctrl or SYMBOL SHIFT, as on the Spectrum: besides the ones for file names, `* ? / : < >` (SS + B, C, V, Z, R, T) and, in extended mode, `| \` (S, D).
3. **"Saved. Restart to connect"**: **Restart now** or **Later**. The network just saved is the first one, the highest priority. If "Network" was set to "cable" or "no", it changes to "automatic" (and is saved when restarting).

On a saved network, ENTER gives **Connect** (it becomes the first one and asks whether to restart), **Change the password** (it starts with the current one, to fix it) and **Forget this network**; its password is shown at the top. Up to 8 networks. **"WiFi country"** (below) says the country where it is used, because it changes the allowed channels: at first, the one of the language (Spain for Spanish, United Kingdom for English). None of this happens by itself: it is opened from the menu. The WiFi chip firmware is already in the SD card's `firmware` folder.

**By hand**: `wpa_supplicant.conf` can also be written on the SD card (there is an example, `wpa_supplicant.conf.ejemplo`). Only 2.4 GHz networks with WPA/WPA2 work. The Pi keeps whatever was written by hand that it does not understand (comments, `proto=`, `bssid=`...) and, when saving, leaves the previous one as `wpa_supplicant.conf.bak`. If the file has an error (an unclosed network, for example), it does not touch it and says so.

At boot, the connection is made in the background and the help (F1, "Network:" line) says which step it is at: **looking for** the network, **connecting** to it, **connected, waiting for IP** or the network **rejects the password** (this is also shown at the bottom as soon as it happens). When it is ready, a message with the address appears, for example `WiFi http://192.168.1.50`. If it has not connected after two minutes, the notice "No WiFi yet: still trying, or restart" is shown once: it keeps trying by itself, and if it does not manage, restarting the Pi usually fixes it. The F1 line is kept up to date while the help is open, too.

**If it does not connect**: set **"WiFi log"** (page 7) to "yes", or `wifilog=1` in `cmdline.txt`, and restart. From that boot on, `SD:/wifi-diag.txt` records (appended to whatever is there) every connection attempt, the disconnections and their reason, whether the network rejects the password, what the WiFi chip reports (why an attempt fails and its firmware events) and the state shown in F1, each line with the seconds since boot. With "detailed" (`wifilog=2`) everything wpa_supplicant does inside is recorded too (which networks it sees in each scan and why it picks or skips each one), and, for each scan of the chip, how many results it got. The file never goes over 4 MB; when you are done, set it back to "no".

**Long operations**: the network and the emulation share core 0, so while a large file (from 32 KB) is read or written through the web page, or ZXDB is searched or downloaded from (HTTPS), the emulation stops for a moment. Meanwhile a notice is shown at the bottom, for example "Network: sending game.tap (512 KB)" or "Network: downloading from ZXDB...".

**Web server**: open that address in the PC's or phone's browser. From there you can:
- browse the folders of the SD card;
- **load** a file into the Spectrum **by clicking its name**: it does the same as choosing it in the Pi's file browser (tape, snapshot, cartridge, microdrive, +3 disk or hard disk). Files the emulator cannot load are shown without a link. A hard disk (`.hdf`, `.img`, `.vhd`, `.raw`) asks for confirmation, because mounting it restarts the Spectrum;
- **see what is inside a ZIP** by clicking its name, and **load** the file you want from it by clicking its name (without choosing it on the Pi's screen). Disks and microdrive cartridges from a ZIP are extracted to `tmp`, as from the Pi; if one is already there, the Pi's screen asks whether to use it or overwrite it;
- **download** any file, whatever its size (for example your saved games, snapshots, microdrive cartridges or a hard disk image): it is sent in chunks as it is read from the card;
- **upload** several files at once to the current folder, with no size limit (FAT32's: 4 GB per file). Each file is written to the card as it arrives, under another name, and only takes its own name once it has arrived whole: if it is cut off, nothing is left half-written. While it uploads, a box shows which file it is on, how much of the total has gone, the speed and the time left (also in the tab title), with a button to cancel; on a phone it sits at the bottom. Files can also be **dropped** on the area below the button. On the Pi, «Red: guardando…» shows the progress at the bottom. Without JavaScript, uploads work as before, without the box;
- **rename** files and folders;
- **move** files and folders: "move" marks it, you go to the destination folder and click "Paste here" (or "Cancel"). It is instant, because nothing is copied: it just changes folder;
- **replace** a file with another one you choose on your computer (it asks for confirmation);
- **edit** text files (`.txt`, `.pok`, `.cfg`, `.ini`, `.md`…, up to 256 KB) right in the page: see below;
- **delete** files and empty folders (it asks for confirmation) and **create folders**.

On a phone, each row's actions appear when you tap **⋮** (tapping elsewhere closes the menu); on a computer, they are shown in the row.

**What cannot be touched from the web page** (it cannot be renamed, moved, replaced or deleted):
- **What the emulator is using**: a +3 disk or a microdrive cartridge that is inserted, the mounted hard disk (by default, `hdd/esxdos.img`) and the inserted tape if SAVEs go to the SD card. It is shown as "in use": eject it first.
- **System files**, shown as "protected": the boot files in the root (kernels, firmware, `config.txt`, `cmdline.txt`...), the folders the emulator uses (`roms`, `saves`, `snaps`, `descargas`, `joysticks`, `hdd`..., although their contents can be changed, for example to add your ROMs or delete saved games) and everything in `overlays`, `firmware`, `certs`, `locales` and `update`. If you need to change any of that from the web page (for example, to upload a kernel), set **"System files" to "unprotected"** on page 9 of the settings (or `webprotect=0`): then you can, but every operation on a system file asks for confirmation. That option can only be changed on the Pi itself, not from the web page. What is in use stays protected anyway.


**The debugger.** With **«Debugger via web»** set to «yes» (page 9, `debugweb=`; «no» by default, at once, only on the Pi), «Debugger» appears at the top (Spectrum models and the ZX80/ZX81; not the cartridge ZX81+). At the top, «Pause» and «Resume» (the same as the Pause key on the Pi) and, while paused, «Step» (one instruction), «Step over» (like «Step», but a CALL, RST, DJNZ, LDIR and the other repeating ones, or HALT, run in full and it stops at the next instruction), «Step out» (up to the RET leaving the current routine) and «Advance one frame» (up to the end of the frame, then it stops again). With **«Step over interrupts»** ticked (the default), if an interrupt (INT or NMI) arrives during a step it runs until it returns to the next instruction instead of stopping at 0038 or 0066. Beside them, the model, the frame, the t-state with its screen line and column, the interrupt mode and MEMPTR. Below:
- **Registers**, including the alternate ones, and the flags one by one; in yellow, what changed since the last stop. **Memory and paging**: what is in each 16 KB area (ROM, RAM bank, the screen, or divMMC and the like on top) and, on 128K and +3 models, 7FFD and 1FFD.
- **Disassembly** around the PC (highlighted), with the names of the 48K ROM routines (those of «The Complete Spectrum ROM Disassembly» by Ian Logan and Frank O'Hara, also with the 128K and +3 BASIC ROM) and of the system variables. The box takes an address, a register or a name (`KEY-INPUT`); `PC` follows the PC again.
- **Stack**: the last 16 values from SP; those that are a CALL return say so (with the routine name), those that might be an RST return carry question marks and the rest (PUSHes) are shown as they are. Below, the call chain.
- **Memory** in hex and text, from an address, a register or a name; on 128K models, also from a RAM bank.
- **What the CPU sees**: the disassembly, memory, stack and history show what the Z80 reads, also with the divMMC, Spectranet or Multiface over the ROM (reading it from here does not page the divMMC or touch the Spectranet; the Spectranet's W5100 shows as FF). In «Memory and paging», each area says what is there, in 8 KB pieces (or 4 KB with the Spectranet) when they differ: RAM n (screen), ROM n, no memory (the 16K's upper part, reads FF), Multiface ROM and RAM, divMMC ROM and its RAM with the bank (and whether it is read-only), TR-DOS ROM, Interface 1 ROM, Interface 2 cartridge, LEC, Timex Dock and EXROM, ProfROM and the Spectranet's pages. The 48K ROM names only appear when that ROM is what is seen.
- **Breakpoints** (up to 16): clicking left of a disassembly line sets or clears one (a red ●); they can also be typed below, as an address, a register or a ROM name and, optionally, `:bank` so it only stops with that bank paged in (`C000:4`: RAM bank 4; in 0000-3FFF it is the ROM number) or with what covers the ROM: `:mf` (Multiface), `:div` (divMMC), `:trdos`, `:if1`, `:if2`, `:snet`, `:lec`, `:dock`, `:exrom` (`0066:mf`: only with the Multiface paged in). When one is reached the machine stops right before that instruction, even in the middle of a frame, and the top says «Stopped at breakpoint …». Double-clicking a line is «run to here».
- **Watches** (up to 8): stop when the program reads or writes memory (an address or `from-to`, names allowed) or uses a port, input, output or both (`FE`: low byte only; `7FFD`: whole; `7FFD&8002`: the mask bits). It stops right after the instruction that did it; the top says what happened («Write to 5C08 = 42 (by 10B5)») and that instruction is outlined in the disassembly. Reads count data reads, not the code being executed (breakpoints are for that).
- **Conditions and counter**: a breakpoint or a watch can have a condition (a register, `A`, `HL`, `IX`…, or in watches `V`, the value read or written; with `&mask` if needed; `=`, `!=`, `<`, `>`, `<=` or `>=`; and a hex number: `A=05`, `HL>=4000`, `V&10=10`) and «every» how many times to stop (`10`: the tenth time, the twentieth…). The list shows how many times it matched. Setting the same point again changes its condition.
- **Stop at a frame line** (up to 4): a line and a column (in t-states, as shown at the top); it stops before the first instruction starting at that moment or right after, every frame. Below, it says on which line the paper starts on that model (64 on the 48K). Useful for border and raster effects: seeing what the program does while the ULA draws that line.
- **History** (below the stack): with «Keep» ticked, it records the last 256 instructions the program goes through (without repeating the same one in a row: HALT, LDIR…) and, while paused, shows them with the current one last. Useful to see where it came from when it lands somewhere odd through a JP or JR, which leave nothing on the stack. While ticked, the debugger checks every instruction (somewhat slower).
- **AY registers** (below the memory): for each channel, the period, the note (`la4` = 440 Hz) and its frequency, the volume (or «env») and whether tone and noise are on; the noise period, the envelope (period, shape and frequency) and the 16 registers, with the selected one marked. With TurboSound, both chips and which one is active.
- **Ports used**: with «Log» ticked, every distinct port the program reads or writes (up to 64): how many inputs and outputs, the last value, the instruction that last used it and what it is: what really answers in the emulator with what it has enabled (ULA, Kempston, AY, 7FFD/1FFD/EFF7 paging, divMMC, Beta 128, the Scorpion turbo, the CMOS clock, «nothing» when nobody answers…). The ◉ sets a watch on that port. «Clear» starts again. Useful, for example, to find where a game reads the joystick and through which port.
- **Memory map**: with «Collect» ticked, a picture of the 64 KB (one dot per byte, 256 per row) showing what the program read (green), wrote (red) or executed (blue) in the last frame; with «Accumulate», since it was ticked (or since «Clear»). Hovering shows the address, its name and what was done; a click shows it in the memory (and in the disassembly if it is code). Reads include the instruction bytes other than the opcode.
- **Changing** while paused: click a register to type another value, a flag to toggle it, or a memory byte (several can be typed in a row, `3E 05 C9`; it then moves on to the next one). It is written as the Z80 would: the ROM does not change.
- **Symbols…**: a file with your program's names (`.sym`, `.map`…: `NAME EQU value`, `NAME = value`, `NAME: value` or `value NAME`, as produced by sjasmplus, pasmo or z88dk). The names appear in the disassembly, stack and memory and can be typed in the boxes; they take precedence over the ROM ones. It stays in the browser for next time; the × removes it.
- **Save block…** in the memory: from an address and a number of bytes (hex, up to 64 KB; with a bank selected, from that bank) to a file on your computer.
- Clicking an address shows it in the disassembly and the memory (with Shift, only in the memory).
- Keys (outside text boxes): **G** resume, **P** pause, **S** step, **N** step over, **U** step out, **F** advance one frame, **B** breakpoint at the PC; also F5, F10, F11 and Shift+F11 as in other debuggers.
- **Pentagon and Scorpion**: «Memory and paging» also shows the Pentagon 1024 EFF7. With turbo (7 MHz), t-states, line and column are still the ULA ones (3.5 MHz), and the top line says so.
- **ZX80 and ZX81**: the same, with their own things: in «Memory and paging», the ROM, its mirror, low RAM (8K-16K), RAM, the RAM mirror and the QS UDG RAM; at the top, whether it is in SLOW or FAST; the ZX81 system variable names (`D_FILE`, `FRAMES`…; with the 8K ROM); ports with what they do (`FE`: keyboard and VSYNC start; `FD` and `FE` turn the NMI on and off; ZON X, Chroma, ZX Printer); and, when the PC is in the display file (above 8000 with bit 6 clear), a note that the ULA feeds the Z80 a NOP. In SLOW there is an NMI on every line: with «Step over interrupts» the step does not go into it.
While stopped in the middle of a frame, the Pi screen shows the last full frame and there is no sound. With the read-only web you can look (and save blocks), but not stop, step, set breakpoints or watches, or change anything. Setting «Debugger via web» to «no» clears the breakpoints, watches and lines, and turns off the history, the ports used and the memory map.

**The log.** With **«Log via web»** set to «yes» (settings page 9, `weblog=`; «no» by default, at once, only on the Pi), «Log» appears at the top: what the emulator logs (the same as on the serial port or in `registro.txt` with `logsd=`), since boot and live, every second; it scrolls down by itself unless you have scrolled up to read. Warnings are yellow and errors pink. «Pause» freezes it (the Pi keeps logging; what is missing arrives when you resume), the text box filters (`web`, `tape`, `ukbd`…), «Warnings and errors only», «Word wrap», «Clear» (the page only) and «Download» (everything kept, as `registro.txt`, without colours). The last 256 KB are kept: if something was lost, a grey line says so. It uses the same password as the rest and also works with the read-only web. It may include the IP, the WiFi network name or the files you load, never passwords.

**Settings.** «Settings», at the top of the file page, has the same pages as F1, C (on a phone, in a ☰ menu), each option in a list or, the IP and the time server, to type in. «Model options» goes at the end of «Machine», with those of the chosen model, and the model is chosen from a single list with all of them (grouped by brand; those without their ROM cannot be chosen). Greyed out, as on the Pi, what is not used with the current choices; with `*`, what applies when the Pi restarts. «Apply» makes the changes as from the menu (each one at once, when possible) without saving them: they are lost when the Pi restarts. «Apply and save» also saves them to `cmdline.txt` (and the GPU scaling and HDMI mode to `config.txt`), like G; the previous one is kept as `cmdline.bak`. While there are applied changes not saved (made on the web, in the menu or with keys), a notice with «Save» appears at the top. In «Machine», if the machine running now is not the «Model at boot» (because a snapshot, a hard disk… was loaded), it says which one is running and which file set it.
- If the settings are open on the Pi with unsaved changes, nothing changes and you are warned: save or discard them first. Before showing them, if the Pi has no pending changes, `cmdline.txt` is read again (in case it was changed with the editor). Unsaved changes made with keys (F4, F6…) are saved too, as with G.
- The web page's own options (web page, password, system files, settings and editing via web) are shown but cannot be changed from it: only on the Pi, so nobody can open it up from the network. With `web=ro` they can be seen, but nothing changes.
- **«Settings via web»** (page 9, `webconfig=`): «yes» (default) or «no» (no link or page). At once, only on the Pi.
- A new emulator option shows up here by itself: the page is built from the same table as the Pi's settings.

**The text editor.** «edit», in a text file's actions, opens it in the page. «Save» (or Ctrl+S) writes it as it was: in the same encoding (UTF-8, or Latin-1 in old `.pok` files; what does not fit in Latin-1 becomes `?`) and with the same line endings (Windows CRLF ones are kept). «Word wrap» breaks long lines on screen (nothing changes when saving) and «Show line breaks» marks each break with ↵ and the end of the file with ▪, so you can tell whether you pressed ENTER; the browser remembers how you leave them. If you leave with unsaved changes, the browser warns you.
- `cmdline.txt` is a single line: it is shown wrapped so it fits, and if you type a line break you are warned and it becomes a space when saving. When saved, its options are checked as at boot, and unknown ones are reported (for example «scanline=1»). It applies when the Pi restarts.
- System files (`cmdline.txt`, `config.txt`…) can only be edited with «System files» set to «unprotected»; otherwise they open to be viewed. When saved, the previous one is kept as `.bak` (`cmdline.bak`, `config.bak`): if the Pi does not boot, you can go back to it from a computer.
- **«Edit text via web»** (settings page 9, `webedit=`): «yes» (default), «view only» («view» instead of «edit», and the text cannot be changed) or «no» (neither). It changes at once, only on the Pi itself. With `web=ro` files can only be viewed.
- Saving does not need JavaScript; the ↵ marks, word wrap and Ctrl+S do.

Uploads are first written to a temporary file, and only replace the existing one when they finish: if something fails halfway, the original is not lost. And everything that changes something carries a security code that only the page itself knows, so that another web page cannot do it through a hidden link: if you ever see "Request expired", reload the page (it happens, for example, after restarting the Pi).

It also announces itself on the local network (mDNS) as the "ZXMetalCircle" web service.

**Protecting the page** (F1, C, page 9, or in `cmdline.txt`):
- `web=0` turns it off completely (the server is not even started); in F1 the network line says "(web off)".
- `web=ro` makes it **read-only**: you can browse the SD card, download files, search ZXDB and load a game, but not upload, delete, rename, move, replace, create folders or download from ZXDB to the SD card (those options do not even appear).
- `webpass=` sets a **password** (in the settings it is typed with lowercase letters and numbers, and shown as `********`). The page asks for it once and then creates a random session key that goes into the links and forms (Circle's web server gives no access to cookies or to the browser's password). The keys are lost when the Pi is switched off; after 5 failed attempts you have to wait 30 s. It is not encrypted (HTTP): it protects you from curious people on your network, not from someone eavesdropping.

**Time**: taken by NTP from `pool.ntp.org`, or from the server set in `ntp=` (settings, page 7, "Time server"; "automatic" is `pool.ntp.org`): a name or an IP, for example your router or a time server on your own network. It applies after a restart; the log says which one is used ("NTP server: ..."). The files you save (SAVE, snapshots, microdrives) carry the real date and time. The zone is set with `tz=` (settings, page 7, "Time zone": every zone from UTC-12 to UTC+14) and summer time automatically: European with `dst=1` ("Europe"), or the one of the United States and Canada with `dst=us` ("US/Canada", for example Dallas: UTC-6 and "US/Canada"); with `dst=on` ("always") one hour is always added and with `dst=0` ("no"), never.

**Zero W**: it has a single core, so the WiFi takes time from the emulation. When connecting (WPA encryption is costly) and while uploading or downloading files there may be short glitches in picture or sound; the Spectrum does not fall behind, because the emulator skips frames if needed. At rest it is not noticeable. Booting with WiFi on a Zero W shows a warning.

## Searching and downloading programs (HTTPS)

The emulator's web page has a search box: you type a title and it searches **ZXDB**, Spectrum Computing's database, through the ZXInfo API.
- Only Spectrum programs are shown: no ZX81, SAM Coupé, etc.
- For each one the best available file is chosen, in this order: TZX, TAP, Z80, SNA, SZX, DSK, CSW…
- With "**download and load**", the emulator fetches it from spectrumcomputing.co.uk, unzips it if it comes as a ZIP, saves it in the **`descargas`** (downloads) folder of the SD card and loads it into the Spectrum. If needed, it changes model, for example to the +3 for a `.DSK`.

**Also from the emulator itself**, without the web page: in the file browser (F1 and ENTER), with a network, the line **"Search the internet (ZXDB)"** appears at the top of the SD card's root, and **F3** goes straight to it from any folder.
1. Type the title, or part of it, with letters, numbers and spaces: no hyphens or dots are needed (for *R-Type*, `R TYPE` is enough).
2. A list with the results appears: title, year, publisher and file format. Those without a file in ZXDB say so.
3. Choosing one downloads and loads it, as with "download and load" on the web page, and it stays in the `descargas` folder for next time. ESC in the list starts another search; ESC while typing goes back to the browser.

**How it works**:
- `src/download/httpsclient.cpp` is an HTTP/1.1 client with redirects and chunked responses.
- **Mbed TLS 3.6** (`third_party/mbedtls`, Apache-2.0 licence) encrypts the connection with TLS 1.2. Its configuration is in `zxmc_config.h`: ECDHE/RSA, AES-GCM, ChaCha20.
- `src/download/zxinfo.cpp` parses the JSON with **jsmn** (MIT) and unzips the ZIPs with the emulator's own decompressor.
- Connections are made in a Circle task with a 128 KB stack, so the Spectrum keeps running meanwhile.

**Certificates**: the server's certificate is checked against Mozilla's root authority list, in `certs/cacert.pem` on the SD card. The expiry date is not checked, because Mbed TLS was built without a clock. With `tlsverify=0` nothing is checked; use it only if it fails because of a certificate and you trust the network.

**Tested**: on the PC, with the same files and normal sockets, search and download work against the real servers (Manic Miner, Head over Heels…). Also used on the Pi.

## TNFS servers (Spectranet) in the file browser

With the network running, the root of the browser (F1) has a first entry **`[Internet (TNFS)]`**:
- Inside are the Spectrum TNFS servers from `SD:/tnfs.txt`: by default tnfs.markround.com (more than 16,000 programs), vexed4.alioth.net, tnfs.millhill.org and tnfs.bytedelight.com.
- They are browsed like folders of the SD card.
- When you choose a file, it is downloaded to **`SD:/descargas/<server>/`** and loaded like any other: tape, snapshot, `.DSK`…

**How it works**:
- TNFS is the Spectranet's network file system: UDP, port 16384.
- `src/tnfs.cpp` implements the reading part: MOUNT, OPENDIR/READDIR, STAT, OPEN/READ/CLOSE and UMOUNT, with retries and respecting the minimum time the server asks for.
- So that long lists do not take long, it uses **OPENDIRX/READDIRX**, which return many entries per datagram and whether they are folders. If the server does not know them, it uses the classic method and asks with STAT only about what has no file extension.
- While talking to the server, the menu shows "Connecting…", "Reading the list…" or "Downloading…".

The emulated **Spectranet** (see its section) lets the Spectrum use these servers directly too.

**Tested**: on the PC, the client against the reference server `tnfsd`:
- listing of the root and of subfolders, with READDIRX and with the classic method;
- STAT of files and folders;
- byte-for-byte identical download of a 128 KB `.DSK`;
- names with spaces, and errors.

Also used on the Pi.
