//
// deflate.h - Compresor zlib (RFC 1950 y 1951) sencillo y rápido
//
// Busca repeticiones con una tabla de la última vez que salió cada grupo de
// tres bytes y las escribe con los códigos fijos del formato: comprime algo
// menos que zlib, y lo lee cualquier descompresor (el de aquí, inflate.h). Se
// usa para la memoria de los snapshots del SAM Coupé.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _zx_deflate_h
#define _zx_deflate_h

#include <circle/types.h>

// Los bytes comprimidos, o 0 si no caben en pDest (nLength, hasta 32768)
unsigned ZlibDeflate (const u8 *pSource, unsigned nLength, u8 *pDest, unsigned nMax);

#endif
