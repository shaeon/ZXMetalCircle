//
// gsound.cpp - General Sound, la tarjeta de sonido de X-Trade (1997)
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "gsound.h"
#include "cpuinline.h"
#include <circle/util.h>

// Un canal a todo volumen: (muestra - 128) * 63 / 2, unos ±4000 (algo más
// que un canal del AY); dos por lado
#define GS_SHIFT	1

CGeneralSound::CGeneralSound (void)
:	m_CPU (this),
	m_nRAMKB (0),
	m_nPageMask (0),
	m_pROM (new u8[GS_ROM_SIZE]),
	m_bROM (FALSE),
	m_pRAM (0),
	m_nHostClock (3500000),
	m_nCycles (0),
	m_nBaseCycles (0),
	m_nBaseTstates (0),
	m_bBase (FALSE),
	m_nNextINT (GS_INT_CYCLES),
	m_bINT (FALSE),
	m_nFrameStart (0),
	m_nFrameTstates (69888),
	m_nSlot (0)
{
	memset (m_pROM, 0xFF, GS_ROM_SIZE);
	memset (m_Trash, 0xFF, sizeof m_Trash);
	m_CPU.clearBreakPoints ();		// (sin trampas: z80cpp no avisa nunca)
	Configure (0);
}

CGeneralSound::~CGeneralSound (void)
{
	delete [] m_pRAM;
	delete [] m_pROM;
}

void CGeneralSound::Configure (unsigned nRAMKB)
{
	if (nRAMKB != 128 && nRAMKB != 512 && nRAMKB != 1024 && nRAMKB != 2048)
	{
		nRAMKB = 0;
	}
	if (nRAMKB != m_nRAMKB)
	{
		delete [] m_pRAM;
		m_pRAM = nRAMKB != 0 ? new u8[nRAMKB * 1024] : 0;
		if (m_pRAM != 0)
		{
			memset (m_pRAM, 0, nRAMKB * 1024);
		}
		m_nRAMKB = nRAMKB;
		m_nPageMask = nRAMKB / 32 - 1;
	}
	Reset ();
}

void CGeneralSound::SetROM (const u8 *pROM)
{
	m_bROM = pROM != 0;
	if (pROM != 0)
	{
		memcpy (m_pROM, pROM, GS_ROM_SIZE);
	}
	Reset ();
}

void CGeneralSound::Reset (void)
{
	m_CPU.reset ();
	m_bINT = FALSE;
	m_nNextINT = m_nCycles + GS_INT_CYCLES;
	m_nCommand = 0;
	m_nDataIn = 0;
	m_nDataOut = 0;
	m_nStatus = 0x7E;
	for (unsigned i = 0; i < 4; i++)
	{
		m_Volume[i] = 0;
		m_Sample[i] = 0x80;
	}
	m_nLeft = m_nRight = 0;

	m_pRead[0] = m_pROM;
	m_pWrite[0] = 0;
	if (m_pRAM != 0)
	{
		m_pRead[1] = m_pWrite[1] = m_pRAM;	// los primeros 16 KB de la RAM
	}
	else
	{
		m_pRead[1] = m_Trash;
		m_pWrite[1] = 0;
	}
	SetPage (0);
}

// La página de 32 KB de 0x8000-0xFFFF
void CGeneralSound::SetPage (u8 nValue)
{
	m_nPage = nValue;
	unsigned nPage = nValue & m_nPageMask;
	if (nPage == 0 || m_pRAM == 0)
	{
		m_pRead[2] = m_pROM;
		m_pRead[3] = m_pROM + 0x4000;
		m_pWrite[2] = m_pWrite[3] = 0;
	}
	else
	{
		u8 *p = m_pRAM + (nPage - 1) * 0x8000;
		m_pRead[2] = m_pWrite[2] = p;
		m_pRead[3] = m_pWrite[3] = p + 0x4000;
	}
}

////////////////////////////////////////////////////////////////////////////////
// El Spectrum

u8 CGeneralSound::In (u16 nPort, u64 nTstates)
{
	SyncTo (nTstates);
	if (nPort & 0x08)
	{
		return m_nStatus | 0x7E;		// 0xBB: el estado
	}
	m_nStatus &= 0x7F;				// 0xB3: la salida
	return m_nDataOut;
}

void CGeneralSound::Out (u16 nPort, u8 nValue, u64 nTstates)
{
	SyncTo (nTstates);
	if ((nPort & 0xFF) == 0x33)
	{
		if (nValue & 0x80)
		{
			Reset ();
		}
		return;
	}
	if (nPort & 0x08)
	{
		m_nCommand = nValue;			// 0xBB: una orden
		m_nStatus |= 0x01;
	}
	else
	{
		m_nDataIn = nValue;			// 0xB3: un dato
		m_nStatus |= 0x80;
	}
}

void CGeneralSound::StartFrame (u64 nFrameStart, unsigned nFrameTstates)
{
	m_nFrameStart = nFrameStart;
	m_nFrameTstates = nFrameTstates;
	m_nSlot = 0;
	if (!m_bBase)
	{
		m_nBaseCycles = m_nCycles;
		m_nBaseTstates = nFrameStart;
		m_bBase = TRUE;
	}
}

void CGeneralSound::EndFrame (void)
{
	u64 nEnd = m_nFrameStart + m_nFrameTstates;
	SyncTo (nEnd);
	FillSlots (GS_SLOTS);

	// (la cuenta, desde el final de este cuadro: los números no crecen)
	m_nBaseCycles += (nEnd - m_nBaseTstates) * GS_CLOCK / m_nHostClock;
	m_nBaseTstates = nEnd;
}

// Hace funcionar su Z80 hasta el t-state nTstates del Spectrum
void CGeneralSound::SyncTo (u64 nTstates)
{
	if (!IsEnabled () || !m_bBase || nTstates <= m_nBaseTstates)
	{
		return;
	}
	u64 nTarget = m_nBaseCycles + (nTstates - m_nBaseTstates) * GS_CLOCK / m_nHostClock;
	while (m_nCycles < nTarget)
	{
		if (m_nCycles >= m_nNextINT)
		{
			m_bINT = TRUE;
			m_nNextINT += GS_INT_CYCLES;
		}
		if (m_CPU.isHalted () && !m_bINT)
		{
			// HALT sin INT: hasta la próxima de golpe (de 4 en 4 ciclos)
			u64 nUntil = m_nNextINT < nTarget ? m_nNextINT : nTarget;
			m_nCycles += (nUntil - m_nCycles + 3) & ~3ULL;
			continue;
		}
		m_CPU.execute ();
	}
}

////////////////////////////////////////////////////////////////////////////////
// El sonido

void CGeneralSound::UpdateLevel (void)
{
	int Ch[4];
	for (unsigned i = 0; i < 4; i++)
	{
		Ch[i] = ((int) m_Sample[i] - 128) * m_Volume[i];
	}
	m_nLeft = (Ch[0] + Ch[1]) >> GS_SHIFT;
	m_nRight = (Ch[2] + Ch[3]) >> GS_SHIFT;
}

// Rellena los tramos del cuadro hasta nUpTo con la salida de ahora
void CGeneralSound::FillSlots (unsigned nUpTo)
{
	if (nUpTo > GS_SLOTS)
	{
		nUpTo = GS_SLOTS;
	}
	while (m_nSlot < nUpTo)
	{
		m_SlotLeft[m_nSlot] = m_nLeft;
		m_SlotRight[m_nSlot] = m_nRight;
		m_nSlot++;
	}
}

// El tramo del cuadro del ciclo de ahora
unsigned CGeneralSound::CurrentSlot (void) const
{
	u64 nTstates = m_nBaseTstates + (m_nCycles - m_nBaseCycles) * m_nHostClock / GS_CLOCK;
	if (nTstates <= m_nFrameStart)
	{
		return 0;
	}
	u64 nSlot = (nTstates - m_nFrameStart) * GS_SLOTS / m_nFrameTstates;
	return nSlot < GS_SLOTS ? (unsigned) nSlot : GS_SLOTS;
}

void CGeneralSound::DAC (uint16_t address, u8 nValue)
{
	unsigned nChannel = (address >> 8) & 3;
	if (m_Sample[nChannel] != nValue)
	{
		FillSlots (CurrentSlot ());
		m_Sample[nChannel] = nValue;
		UpdateLevel ();
	}
}

////////////////////////////////////////////////////////////////////////////////
// Su Z80

CPU_INLINE uint8_t CGeneralSound::fetchOpcode (uint16_t address)
{
	m_nCycles += 4;
	return Read (address);
}

CPU_INLINE uint8_t CGeneralSound::peek8 (uint16_t address)
{
	m_nCycles += 3;
	u8 nValue = Read (address);
	if ((address & 0xE000) == 0x6000)
	{
		DAC (address, nValue);
	}
	return nValue;
}

void CGeneralSound::poke8 (uint16_t address, uint8_t value)
{
	m_nCycles += 3;
	u8 *p = m_pWrite[address >> 14];
	if (p != 0)
	{
		p[address & 0x3FFF] = value;
	}
}

uint16_t CGeneralSound::peek16 (uint16_t address)
{
	u8 nLSB = peek8 (address);
	u8 nMSB = peek8 (address + 1);
	return (nMSB << 8) | nLSB;
}

void CGeneralSound::poke16 (uint16_t address, RegisterPair word)
{
	poke8 (address, word.byte8.lo);
	poke8 (address + 1, word.byte8.hi);
}

uint8_t CGeneralSound::inPort (uint16_t port)
{
	m_nCycles += 4;
	switch (port & 0x0F)
	{
	case 0x01:	return m_nCommand;
	case 0x02:	m_nStatus &= 0x7F; return m_nDataIn;
	case 0x03:	m_nStatus |= 0x80; return 0xFF;
	case 0x04:	return m_nStatus;
	case 0x05:	m_nStatus &= 0xFE; return 0xFF;
	case 0x0A:	m_nStatus = (m_nStatus & 0x7F) | ((m_nPage & 0x01) << 7); return 0xFF;
	case 0x0B:	m_nStatus = (m_nStatus & 0xFE) | ((m_Volume[0] >> 5) & 0x01); return 0xFF;
	default:	return 0xFF;
	}
}

void CGeneralSound::outPort (uint16_t port, uint8_t value)
{
	m_nCycles += 4;
	switch (port & 0x0F)
	{
	case 0x00:	SetPage (value); break;
	case 0x02:	m_nStatus &= 0x7F; break;
	case 0x03:	m_nDataOut = value; m_nStatus |= 0x80; break;
	case 0x05:	m_nStatus &= 0xFE; break;
	case 0x06: case 0x07: case 0x08: case 0x09:
		if (m_Volume[(port & 0x0F) - 6] != (value & 0x3F))
		{
			FillSlots (CurrentSlot ());
			m_Volume[(port & 0x0F) - 6] = value & 0x3F;
			UpdateLevel ();
		}
		break;
	case 0x0A:	m_nStatus = (m_nStatus & 0x7F) | ((m_nPage & 0x01) << 7); break;
	case 0x0B:	m_nStatus = (m_nStatus & 0xFE) | ((m_Volume[0] >> 5) & 0x01); break;
	default:	break;
	}
}

void CGeneralSound::interruptHandlingTime (int32_t wstates)
{
	m_nCycles += wstates;
	if (wstates == 7)
	{
		m_bINT = FALSE;		// la INT atendida
	}
}

CPU_INLINE bool CGeneralSound::isActiveINT (void)
{
	return m_bINT;
}
