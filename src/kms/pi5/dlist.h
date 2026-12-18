//
// dlist.h
//
// BMA800XL - A bare metal Atari 800XL emulator for Raspberry Pi
// Copyright (C) 2026 aminch <https://github.com/aminch>
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see <https://www.gnu.org/licenses/>.
//
// Taken for ZXMetalCircle from BMC64 (github.com/randyrossi/bmc64,
// commit 1b85f53, src/kms/pi5/dlist.h), only used on the Raspberry Pi 5
// (src/displaymode.cpp: «Frecuencia pantalla» and «Frecuencia exacta»;
// src/pi5plane.cpp: page flipping).
//
// Modified for BMC64 from BMA800XL's src/kms/pi5/dlist.h: planes can be
// blended by per-pixel alpha.
//
// Modified for ZXMetalCircle: a plane can have another pixel format (the
// firmware's framebuffer is RGB565), given as control word 0's format and
// order bits.
//
// Builds the BCM2712 HVS's display list entries: one RGB plane from
// memory, placed and scaled on the screen; and reads the entries of a
// list already in display list memory (the firmware's), to find the
// memory they use.
//
// Pure computation, so tools/pi4kms can test it on a PC.
//

#ifndef BMC64_KMS_PI5_DLIST_H_
#define BMC64_KMS_PI5_DLIST_H_

#include <stdint.h>

namespace kms {

struct Plane {
  uint64_t address;       // first pixel as the HVS sees it (40 bits)
  unsigned pitch;         // bytes per source line
  unsigned src_width, src_height;
  unsigned x, y;          // on the screen
  unsigned width, height; // on the screen
  bool nearest;           // sharp (nearest neighbour) rather than smooth
  bool alpha;             // blended by each pixel's alpha (else opaque)
  uint32_t format;        // ZXMetalCircle: 0 for RGBA8888 in ARGB order (as
                          // BMC64), else control word 0's format and order
                          // bits (FormatBits) to use
};

// ZXMetalCircle: control word 0's pixel format (bits 4:0) and order (14:13).
const uint32_t FormatBits = 0x1F | (3u << 13);

// Where the plane's share of the HVS's memories is.
struct PlaneMemory {
  unsigned upm_handle;    // prefetch buffer handle, 0-31
  unsigned upm_base;      // its start, in 256-byte units
  unsigned lbm;           // line buffer start, in blocks (vertical scaling)
  unsigned kernel;        // filter kernel's word in display list memory
};

// Units of prefetch memory (256 bytes) a plane with PITCH bytes per line
// needs.
unsigned UpmUnitsFor(unsigned pitch);

// Blocks of line buffer memory the plane needs (0 without vertical
// scaling).
unsigned LbmBlocksFor(const Plane &plane);

// Writes the plane's entry and the list's end word to OUT (at least
// MaxWords long), for the HVS's D stepping if STEPPING_D, else C. Returns
// the number of words written, 0 if the plane can't be shown (zero size,
// too big, or shrinking by more than the PPF can).
const unsigned MaxWords = 24;
unsigned BuildList(const Plane &plane, const PlaneMemory &memory, bool stepping_d,
                   uint32_t *out);

// What one entry of an existing list uses.
struct EntryUse {
  unsigned words;         // its length
  bool has_upm;
  unsigned upm_handle, upm_base, upm_units;
  bool has_lbm;
  unsigned lbm, lbm_blocks;
};

// Reads the entry starting at WORDS[0] (AVAILABLE words readable). False
// at the end of the list or if the entry doesn't make sense.
bool ReadEntry(const uint32_t *words, unsigned available, EntryUse *use);

} // namespace kms

#endif
