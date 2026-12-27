# SAM Coupé snapshots (`.ssn`)

We know of no snapshot format shared by SAM Coupé emulators, so ZXMetalCircle has its own, **`.ssn`** (*SAM snapshot*). This guide says how to use it and what is inside, so that anyone can read or write it from another program.

## Using it

- **F8** saves the SAM as it is into `snaps/`, named after the disk in drive 1: `snaps/game_001.ssn`, `_002`… (or `snap_001.ssn` without a disk).
- **It loads** like the others: from the browser, the web or a ZIP, also from another machine (it switches to the SAM), and with `autorun=`. If the memory is not the same (256K, 512K or the external one), it changes to the snapshot's.
- **It does not save while the disk drive is running**: it says "Wait for the disk drive to stop". That takes about two seconds from the last access.
- **Disks are not inside, only their names.** When saving, whatever was written to them is first stored in their files. When loading, the disks it had are put back in, and the drives that were empty stay empty. If one is no longer on the SD card, it says so ("Its disk is missing: …") and goes on without it. The contents are not checked: if the game has written to the disk since, the snapshot will see the disk as it is now.
- Pressed keys, the mouse and the tape are not saved.

## The file

All numbers are stored low byte first. Numbers have no sign except where stated. Times are 6 MHz t-states.

**Header** (16 bytes):

| Byte | Size | What it is |
| --- | --- | --- |
| 0 | 8 | `SAMSNAP` and 1Ah |
| 8 | 1 | major version: 1 |
| 9 | 1 | minor version: 0 |
| 10 | 6 | zero |

Then come **the blocks**, one after another. Each starts with 8 bytes: its name (4 letters) and the size of its data (4 bytes, not counting these 8).

**The rules**, so that today's programs can read tomorrow's files:

- A block that is not known is skipped.
- A block may be longer than this guide says: the rest is ignored. New things are always added at the end of a block or in a new block, and the minor version goes up.
- The major version only goes up if an older program could not understand the file. A file with a higher major version is not loaded.
- The order does not matter, except for the last one, which is always `CRC `.
- `MACH`, `Z80 `, `ASIC`, every `RAM ` page and `CRC ` must be there. Without the others, that part is left as after a reset.

### `CREA`: who made it

The program's name and version, in ASCII, with no final 0. For information only.

### `MACH`: the machine (8 bytes)

| Byte | Size | What it is |
| --- | --- | --- |
| 0 | 2 | internal RAM, in KB: 256 or 512 |
| 2 | 1 | external RAM, in MB: 0 to 4 |
| 3 | 1 | zero |
| 4 | 4 | CRC-32 of the ROM (32 KB). For information only |

### `Z80 `: the processor (30 bytes)

| Byte | Size | What it is |
| --- | --- | --- |
| 0 | 2 each | AF, BC, DE, HL, AF', BC', DE', HL', IX, IY, SP, PC, MEMPTR (WZ) |
| 26 | 1 | I |
| 27 | 1 | R |
| 28 | 1 | interrupt mode: 0, 1 or 2 |
| 29 | 1 | bit 0, IFF1; bit 1, IFF2; bit 2, stopped at a HALT (PC is the next address); bit 3, EI has just been executed |

If it is saved between a DD or FD prefix and its instruction, PC and R are those of the prefix.

### `ASIC`: video, paging and ports (38 bytes)

| Byte | Size | What it is |
| --- | --- | --- |
| 0 | 4 | t-state of the frame (0 to 119808; 0 is the start of the frame interrupt) |
| 4 | 1 | LMPR (port FA) |
| 5 | 1 | HMPR (FB) |
| 6 | 1 | VMPR (FC), without bit 7 |
| 7 | 1 | BORDER (FE, last value written) |
| 8 | 1 | LINE (F9, last value written) |
| 9 | 1 | LEPR (80h) |
| 10 | 1 | HEPR (81h) |
| 11 | 1 | ATTR (FF) kept when the screen was turned off |
| 12 | 1 | HPEN (1F8) kept when the screen was turned off |
| 13 | 1 | bits 0-3, frames since FLASH last changed; bit 4, FLASH is inverted |
| 14 | 16 | CLUT (F8): the 16 colours, 0 to 127 |
| 30 | 4 | time left for the ASIC to wake up after a reset (0: awake) |
| 34 | 4 | time left for the byte going out through MIDI, until another can be sent (0: none) |

### `SAA `: the sound, the SAA1099 (88 bytes)

Times in this block are chip cycles, at 8 MHz (4 for every 3 t-states), and are signed.

| Byte | Size | What it is |
| --- | --- | --- |
| 0 | 4 | how far the chip has got, from the start of the frame (it may be slightly negative) |
| 4 | 1 | the selected register (0-31) |
| 5 | 1 | bit 0, sound on (register 28, bit 0); bit 1, stopped (register 28, bit 1) |
| 6 | 1 | register 20: channels with tone |
| 7 | 1 | register 21: channels with noise |
| 8 | 6 × 9 | the six channels (below) |
| 62 | 2 × 9 | the two noise generators (below) |
| 80 | 2 × 4 | the two envelopes (below) |

Each **channel** (9 bytes): its volume register; the tone being played; the last tone written; the octave being played (bits 0-2) and the last one written (bits 4-6); a byte with the level of the wave (bit 0), whether a tone or octave is waiting for it to change (bit 1) and whether only the octave comes in at that change (bit 2); and, in 4 bytes, the time left until the level changes.

Each **noise generator** (9 bytes): its source (0, 31.25 kHz; 1, 15.6; 2, 7.8; 3, the tone of channel 0 or 3); the shift register (4 bytes; bit 0 is what is heard); and the time left until the next step (4 bytes; with source 3, it is stopped).

Each **envelope** (4 bytes): what it is doing now, with the bits of its register (24 or 25); a byte with whether it has ended (bit 0), whether another value is waiting (bit 1) and whether it is in the second half of the wave (bit 2); the position, 0 to 15; and the waiting value.

### `FDC `: a drive's controller (8 bytes; one per drive)

| Byte | What it is |
| --- | --- |
| 0 | the drive: 0 or 1 |
| 1 | track register |
| 2 | sector register |
| 3 | data register |
| 4 | the error bits of the status (3 to 6, and 2) |
| 5 | bit 0, the last command was a head movement; bit 1, it was moving inwards |
| 6 | the track the head is on |
| 7 | the side |

Always at rest: with no command under way and the motor off.

### `DISK`: the disk in a drive

A byte with the drive (0 or 1), another one set to 0 and, up to the end, the path of the file from the root of the SD card, in UTF-8, with no final 0 (`games/sam/game.mgt`). With no path: a new disk, formatted and empty. A drive without a `DISK` block is empty.

### `ATOM`: the hard disk

Only if it had an Atom Lite: a byte with its selected register (the last value written to port F5), another one set to 0 and the path of the image, as in `DISK`. The contents of the hard disk are not in the snapshot. Programs that do not know this block can skip it.

### `SID `: the SID (148 bytes)

Only if the program has used it. The 25 registers, 0 to 24, and 7 bytes set to 0; then, as 4-byte numbers: the last value written and the cycles it has left, and for each voice: the accumulator, the noise shift register, the envelope counter and its period, the exponential counter and its period, the envelope level, its phase (0 attack, 1 decay and sustain, 2 release) and whether it is held at zero (1). They are reSID's.

### `BLUE`: the Blue Alpha Sampler (4 bytes)

Only if it has been used: the last data, the last value of port B, the flags (bit 0, ready; bit 1, the clock) and a 0.

### `RAM `: a 16 KB page

A byte with the page (0 to 31; 0 to 15 with 256K), another with how it is stored (0, as is; 1, compressed with zlib, RFC 1950) and the data.

### `XRAM`: a page of the external memory

Same as `RAM `, with pages 0 to 63 for each MB (up to 255). It is the one LEPR and HEPR see. If any is missing, it is left as at power-on.

### `CRC `: the end (4 bytes)

The CRC-32 (the one used in ZIP files) of everything before this block, from the first byte of the file. If it does not match, the file is cut short or damaged and is not loaded.

## Reading it from Python

```python
import struct, zlib

d = open('game_001.ssn', 'rb').read()
assert d[:8] == b'SAMSNAP\x1a' and d[8] == 1
pos, ram = 16, {}
while pos < len(d):
    name, size = d[pos:pos + 4], struct.unpack_from('<I', d, pos + 4)[0]
    data = d[pos + 8:pos + 8 + size]
    if name == b'RAM ':
        ram[data[0]] = zlib.decompress(data[2:]) if data[1] else data[2:]
    elif name == b'CRC ':
        assert struct.unpack('<I', data)[0] == zlib.crc32(d[:pos])
    elif name == b'Z80 ':
        print('PC = %04X' % struct.unpack_from('<H', data, 22))
    pos += 8 + size
```

In the emulator's code it is in `src/samstate.cpp`.
