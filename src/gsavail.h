//
// gsavail.h - ¿Hay General Sound en esta versión?
//
// De momento, solo en la de 64 bits (Pi 3, 4 y 5), hasta medir lo que
// cuesta su Z80 a 12 MHz en las demás (y en el PC, para las pruebas)
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _zx_gsavail_h
#define _zx_gsavail_h

#if !defined (AARCH) || AARCH == 64
	#define GS_AVAILABLE	1
#else
	#define GS_AVAILABLE	0
#endif

#endif
