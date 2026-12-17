//
// zx8xtapeout.cpp - El SAVE de verdad del ZX80/ZX81, oído por la salida
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "zx8xtapeout.h"

CZX8xTapeOut::CZX8xTapeOut (void)
{
	Reset ();
}

void CZX8xTapeOut::Reset (void)
{
	m_nLast = 0;
	m_nPulses = 0;
	m_bBadPulse = FALSE;
	m_nLastBit = 0;
	m_nByte = 0;
	m_nBits = 0;
	m_nBytes = 0;
	m_nBadBits = 0;
	m_bDone = FALSE;
}

void CZX8xTapeOut::Pulse (u64 nClock)
{
	if (m_bDone)
	{
		Reset ();			// (el bloque de antes ya se ha recogido)
	}
	if (m_nPulses > 0)
	{
		u64 nGap = nClock - m_nLast;
		if (nGap > ZX8X_BIT_GAP)
		{
			EndBit ();
		}
		else if (nGap < ZX8X_PULSE_MIN || nGap > ZX8X_PULSE_MAX)
		{
			m_bBadPulse = TRUE;	// (no es el paso de un bit)
		}
	}
	m_nPulses++;
	m_nLast = nClock;
}

void CZX8xTapeOut::EndBit (void)
{
	unsigned n = m_nPulses;
	m_nPulses = 0;
	int nBit = m_bBadPulse ? -1 : n >= 3 && n <= 5 ? 0 : n >= 7 && n <= 11 ? 1 : -1;
	m_bBadPulse = FALSE;
	if (nBit < 0)
	{
		if (m_nBytes > 0 || m_nBits > 0)
		{
			m_nBadBits++;		// (a mitad de un bloque: se cuenta y se salta)
		}
		return;				// (si no, un pulso suelto: el teclado)
	}
	m_nLastBit = m_nLast;
	m_nByte = (u8) ((m_nByte << 1) | nBit);
	if (++m_nBits == 8)
	{
		if (m_nBytes < ZX8X_TAPEOUT_MAX)
		{
			m_Data[m_nBytes++] = m_nByte;
		}
		m_nBits = 0;
		m_nByte = 0;
	}
}

boolean CZX8xTapeOut::Poll (u64 nClock)
{
	if (m_bDone)
	{
		return FALSE;
	}
	if (m_nPulses > 0 && nClock - m_nLast > ZX8X_BIT_GAP)
	{
		EndBit ();
	}
	if (m_nBytes > 0 && nClock - m_nLastBit > ZX8X_BLOCK_GAP)
	{
		m_bDone = TRUE;			// (un trozo de byte al final se pierde, como en la cinta)
		return TRUE;
	}
	if (m_nBytes == 0 && m_nBits > 0 && nClock - m_nLastBit > ZX8X_BLOCK_GAP)
	{
		Reset ();			// unos bits sueltos, sin un byte: nada
	}
	return FALSE;
}
