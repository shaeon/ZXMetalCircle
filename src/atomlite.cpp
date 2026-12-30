//
// atomlite.cpp - El Atom Lite del SAM Coupé (ver atomlite.h)
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "atomlite.h"
#include <string.h>

#define REG_CONTROL		0x0E		// leído, el estado; escrito, el control
#define REG_CLOCK		0x1D

#define CLOCK_WEEKDAY		0x06
#define CLOCK_A			0x0A

CAtomLite::CAtomLite (void)
:	m_ATA (&m_Card),
	m_nRegister (0),
	m_nClockAddress (0),
	m_nClockA (0x20)
{
	memset (m_ClockRAM, 0, sizeof m_ClockRAM);
}

// Como CalculateGeometry de SimCoupe
void CAtomLite::Geometry (u32 nTotal, unsigned *pCylinders, unsigned *pHeads, unsigned *pSectors)
{
	unsigned nHeads = 16, nSectors = 63;
	if (nTotal % (16 * 63) != 0)
	{
		nHeads = nTotal >= 65536 ? 8 : nTotal >= 32768 ? 4 : 2;
		nSectors = 32;
	}
	while (nTotal / nHeads / nSectors > 1023 && (nHeads < 16 || nSectors != 63))
	{
		if (nHeads < 16)
		{
			nHeads *= 2;
		}
		else
		{
			nSectors = 63;
		}
	}
	unsigned nCylinders = nTotal / nHeads / nSectors;
	*pCylinders = nCylinders > 16383 ? 16383 : nCylinders;
	*pHeads = nHeads;
	*pSectors = nSectors;
}

void CAtomLite::SetDisk (CBlockDevice *pDisk, unsigned nCylinders, unsigned nHeads, unsigned nSectors)
{
	m_Card.Insert (pDisk);
	if (pDisk != 0)
	{
		if (nCylinders == 0 || nHeads == 0 || nHeads > 16 || nSectors == 0 || nSectors > 255)
		{
			Geometry (pDisk->GetSectors (), &nCylinders, &nHeads, &nSectors);
		}
		m_ATA.SetGeometry (nCylinders, nHeads, nSectors);
	}
	m_ATA.Reset ();
}

CAtomLite::TKind CAtomLite::GetKind (CBlockDevice *pDisk, unsigned nCylinders, unsigned nHeads, unsigned nSectors)
{
	u8 Sector[512];
	if (!pDisk->ReadSector (0, Sector))
	{
		return KindNone;
	}
	auto Is = [] (const u8 *p, const char *pText)	// (sin mirar mayúsculas ni el bit 7)
	{
		for (unsigned i = 0; i < 4; i++)
		{
			if ((p[i] & 0x5F) != pText[i])
			{
				return false;
			}
		}
		return true;
	};
	if (Is (Sector, "OBTO"))		return KindAtom;
	if (Is (Sector + 0x100, "BOOT"))	return KindAtomLite;

	// sin sector de arranque: el primer «record», detrás de la lista de nombres
	if (nCylinders == 0 || nHeads == 0 || nSectors == 0)
	{
		Geometry (pDisk->GetSectors (), &nCylinders, &nHeads, &nSectors);
	}
	u32 nBase = 2 + nCylinders * nHeads * nSectors / 1600 / 32;
	if (nBase < pDisk->GetSectors () && pDisk->ReadSector (nBase, Sector))
	{
		if (memcmp (Sector + 232, "DBSO", 4) == 0)	return KindAtom;
		if (memcmp (Sector + 232, "BDOS", 4) == 0)	return KindAtomLite;
	}
	return KindNone;
}

void CAtomLite::Reset (void)
{
	m_ATA.Reset ();
	m_nRegister = 0;
}

u8 CAtomLite::Read (unsigned nPort)
{
	if ((nPort & 6) != 6)
	{
		return 0xFF;
	}
	if (m_nRegister == REG_CLOCK)
	{
		return ReadClock ();
	}
	if (m_nRegister >= 0x10 && m_nRegister <= 0x17)
	{
		return m_ATA.IsAnswering () ? m_ATA.Read (m_nRegister & 7) : 0x00;
	}
	return m_nRegister == REG_CONTROL ? m_ATA.Read (7) : 0xFF;
}

void CAtomLite::Write (unsigned nPort, u8 nValue)
{
	if ((nPort & 7) == 5)
	{
		SetRegister (nValue);
		return;
	}
	if ((nPort & 6) != 6)
	{
		return;
	}
	if (m_nRegister == REG_CLOCK)
	{
		if (nPort & 1)
		{
			WriteClock (nValue);
		}
		else
		{
			m_nClockAddress = nValue & 0x7F;
		}
	}
	else if (m_nRegister >= 0x10 && m_nRegister <= 0x17)
	{
		m_ATA.Write (m_nRegister & 7, nValue);
	}
	else if (m_nRegister == REG_CONTROL && (nValue & 0x04))		// SRST
	{
		m_ATA.Reset ();
	}
}

////////////////////////////////////////////////////////////////////////////////
// El reloj. El día de la semana del DS17887 es el 1 en domingo; CCMOS, sin
// ponerlo, lo da en lunes

u8 CAtomLite::ReadClock (void)
{
	if (m_nClockAddress >= 0x40)
	{
		if (!IsClockBank1 ())
		{
			return m_ClockRAM[m_nClockAddress - 0x40];
		}
		switch (m_nClockAddress)
		{
		case 0x40:	return 0x78;		// el modelo: DS17887
		case 0x48:	return 0x20;		// el siglo
		default:	return 0x00;
		}
	}
	if (m_nClockAddress == CLOCK_A)
	{
		return m_nClockA;
	}
	m_Clock.WriteAddress (m_nClockAddress);
	u8 nValue = m_Clock.ReadData ();
	return m_nClockAddress == CLOCK_WEEKDAY ? nValue % 7 + 1 : nValue;
}

void CAtomLite::WriteClock (u8 nValue)
{
	if (m_nClockAddress >= 0x40)
	{
		if (!IsClockBank1 ())
		{
			m_ClockRAM[m_nClockAddress - 0x40] = nValue;
		}
		return;
	}
	if (m_nClockAddress == CLOCK_A)
	{
		m_nClockA = nValue & 0x7F;
		return;
	}
	m_Clock.WriteAddress (m_nClockAddress);
	m_Clock.WriteData (m_nClockAddress == CLOCK_WEEKDAY ? ((nValue & 7) + 5) % 7 + 1 : nValue);
}
