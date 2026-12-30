//
// bluealpha.h - El Blue Alpha Sampler del SAM Coupé
//
// Un 8255 con un DAC de 8 bits, en los puertos 7C7F-7F7F (A8 y A9 son el
// registro): A, el dato; B, qué está en marcha (el bit 0 a 0, el DAC; el 1, el
// ADC); C, el reloj en el bit 0 y las señales del modo 2; y el de control. Los
// programas miran el reloj, de 18 kHz, para saber cuándo mandar el siguiente.
// Solo el sonido que sale: grabar no se puede. El DAC suena esté o no en marcha,
// como en SimCoupe y en nuestro core: hay reproductores que no lo encienden.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _zx_bluealpha_h
#define _zx_bluealpha_h

#include <circle/types.h>

class CBlueAlpha
{
public:
	CBlueAlpha (void)			{ Reset (); }

	static boolean IsPort (u16 nPort)	{ return (nPort & 0xFCFF) == 0x7C7F; }

	void Reset (void)
	{
		m_nData = 0;
		m_nEnable = 0xFF;
		m_bReady = m_bHalf = FALSE;
		m_nStart = 0;
	}

	u8 Read (u16 nPort, u64 nNow) const	// (nNow: t-states a 6 MHz)
	{
		switch (nPort >> 8 & 3)
		{
		case 0:		return m_nData;
		case 2:		return (m_bReady ? 0xA0 : 0) | (Half (nNow) ? 0x01 : 0);
		default:	return 0;
		}
	}

	// TRUE si cambia lo que suena
	boolean Write (u16 nPort, u8 nValue, u64 nNow)
	{
		switch (nPort >> 8 & 3)
		{
		case 0:
			m_nData = nValue;
			return TRUE;
		case 1:
			if (IsClockOn () != ((nValue & 3) != 3))	// (parado, se queda como estaba)
			{
				m_bHalf = Half (nNow);
				m_nStart = nNow;
			}
			m_nEnable = nValue;
			return FALSE;
		case 3:
			m_bReady = m_bReady || (nValue & 0xC0) == 0xC0;
			return FALSE;
		default:
			return FALSE;
		}
	}

	u8 GetData (void) const			{ return m_nData; }

	// los snapshots
	boolean IsInUse (void) const		{ return m_nData != 0 || m_nEnable != 0xFF || m_bReady; }
	u8 GetEnable (void) const		{ return m_nEnable; }
	u8 GetFlags (u64 nNow) const		{ return (m_bReady ? 1 : 0) | (Half (nNow) ? 2 : 0); }
	void Set (u8 nData, u8 nEnable, u8 nFlags, u64 nNow)
	{
		m_nData = nData;
		m_nEnable = nEnable;
		m_bReady = (nFlags & 1) != 0;
		m_bHalf = (nFlags & 2) != 0;
		m_nStart = nNow;
	}

private:
	boolean IsClockOn (void) const		{ return (m_nEnable & 3) != 3; }
	boolean Half (u64 nNow) const		// medio periodo: 166 2/3 t-states
	{
		return IsClockOn () && ((nNow - m_nStart) * 3 / 500 & 1) ? !m_bHalf : m_bHalf;
	}

	u8 m_nData, m_nEnable;
	boolean m_bReady;
	boolean m_bHalf;			// el reloj, cuando empezó a andar
	u64 m_nStart;
};

#endif
