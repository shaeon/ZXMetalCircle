//
// romlabels.h - Los nombres de las rutinas de la ROM del 48K y del ZX81 (depurador)
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _romlabels_h
#define _romlabels_h

struct TROMLabel
{
	unsigned short nAddress;
	const char *pName;
};

// ordenados por dirección
extern const TROMLabel ROMLabels48[];
extern const unsigned ROMLabels48Count;

// los de la ROM «mejorada» del ZX81 (romlabels81.cpp)
extern const TROMLabel ROMLabels81[];
extern const unsigned ROMLabels81Count;

#endif
