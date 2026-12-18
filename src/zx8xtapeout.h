//
// zx8xtapeout.h - El SAVE de verdad del ZX80/ZX81, oído por la salida
//
// Con «SAVE a la SD» en «no» (savetrap=0), el SAVE lo hace la ROM: la señal
// de la cinta sale por la misma línea que la sincronía de la tele (por eso
// salen las rayas) y aquí se escucha. Cada OUT la sube (empieza un pulso) y
// el IN del puerto FE la baja. Un bit son 4 pulsos (0) o 9 (1), unos 1000
// t-states uno detrás de otro (975 en la ROM); entre bit y bit, más de 2500
// t-states de silencio (unos 5400); los bytes, del bit 7 al 0. El bloque
// acaba con un cuarto de segundo sin bits buenos. Lo demás no cuenta: los
// pulsos sueltos de leer el teclado, o los tres de cada cuadro en SLOW
// (separados 100 y 1300 t-states), que no van al paso de los de un bit.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _zx_zx8xtapeout_h
#define _zx_zx8xtapeout_h

#include <circle/types.h>

#define ZX8X_TAPEOUT_MAX	(48 * 1024 + 256)	// lo más grande (48K de RAM y el nombre)
#define ZX8X_PULSE_MIN		700			// t-states entre los pulsos de un bit (975)
#define ZX8X_PULSE_MAX		1300
#define ZX8X_BIT_GAP		2500			// más: el bit ha acabado
#define ZX8X_BLOCK_GAP		800000			// un cuarto de segundo: el bloque ha acabado

class CZX8xTapeOut
{
public:
	CZX8xTapeOut (void);

	void Reset (void);
	void Pulse (u64 nClock);		// empieza un pulso (en t-states)
	// Cada cuadro: TRUE cuando ha acabado un bloque (GetData, GetSize; hasta
	// el siguiente Pulse)
	boolean Poll (u64 nClock);
	const u8 *GetData (void) const		{ return m_Data; }
	unsigned GetSize (void) const		{ return m_nBytes; }
	unsigned GetBadBits (void) const	{ return m_nBadBits; }	// (grupos de pulsos que no eran un bit)

private:
	void EndBit (void);

	u64 m_nLast;			// el último pulso
	unsigned m_nPulses;		// los del bit que se está oyendo
	boolean m_bBadPulse;		// (alguno no iba al paso)
	u64 m_nLastBit;			// cuándo acabó el último bit bueno
	u8 m_nByte;
	unsigned m_nBits;
	unsigned m_nBytes;
	unsigned m_nBadBits;
	boolean m_bDone;
	u8 m_Data[ZX8X_TAPEOUT_MAX];
};

#endif
