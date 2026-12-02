//
// widelines.h - Las líneas de 512 píxeles (el modo de 64 columnas de los Timex)
//
// La imagen del Spectrum sigue siendo de 384 x 304 (SCREEN_WIDTH x
// SCREEN_HEIGHT): los menús, F8 y lo demás la usan tal cual. Las líneas en las
// que el papel tiene 512 píxeles se guardan además aquí, con una marca por
// línea; CVideo::Render las toma de aquí en lugar de la imagen normal (donde
// queda una versión reducida, un píxel de cada dos, que es lo que se ve debajo
// de un menú). El borde de esas líneas sigue en la imagen normal.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _zx_widelines_h
#define _zx_widelines_h

#include "machine.h"
#include "palette.h"
#include <circle/types.h>

#define WIDE_WIDTH	512			// el papel, a doble resolución
#define WIDE_LINES	192

struct TWideLines
{
	u8 Wide[SCREEN_HEIGHT];			// 1: la línea y de la imagen es de 512
	TPixel Pixels[WIDE_LINES][WIDE_WIDTH];	// la línea BORDER_TOP + n del papel
};

#endif
