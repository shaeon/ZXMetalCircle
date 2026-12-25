//
// samtape.cpp - Las cintas del SAM Coupé
//
// La cinta es la misma del Spectrum (tape.h): sus bloques, su lista y sus
// pulsos. Un bloque del SAM es como el del Spectrum: un byte de tipo (01 la
// cabecera, de 80 bytes; FF los datos), los datos y la paridad; solo que los
// datos pueden pasar de 64K, y que su ROM mide la velocidad con el tono guía,
// así que carga a cualquiera. También lee las cabeceras del Spectrum.
//
// Aquí va lo que pasa alrededor, mirando su ROM: arrancar la cinta al cargar,
// la carga instantánea (LDSTRT) y el SAVE a la SD (SABLK).
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "samcoupe.h"
#include <string.h>

#define TEMPW1			0x5AC8		// de la ROM: los bloques de 64K que faltan
#define MAX_BLOCK		0x80000		// (toda la memoria)

// arranque y parada solos, para los cargadores que no son de la ROM (como en
// el Spectrum: tapedeck.cpp)
#define AUTOSTOP_FRAMES		100
#define AUTOPLAY_FRAMES		10
#define AUTOPLAY_READS		500
#define ACTIVE_READS		20
#define HOLD_FRAMES		25

// Las rutinas de la ROM (en ROM1, de C000 en adelante), por lo que llevan
void CSAMCoupe::FindTapeROM (void)
{
	const int ANY = -1;
	static const int LoadStart[]	= {0x06, 0x08, 0xCD, ANY, ANY, 0x30, ANY, 0xCD};		// LDSTRT
	static const int LoadExit[]	= {0x7D, 0xFE, 0x01, 0xC9};					// LD A,L; CP 1; RET
	static const int LoadFail[]	= {0xAC, 0xC0, 0x79};						// XOR H; RET NZ
	static const int SaveBlock[]	= {0xCD, ANY, ANY, 0xF1, 0xF5, 0xD9, 0x47, 0x08};		// en SABLK, tras ver que es a cinta
	auto Find = [this] (const int *pBytes, unsigned nLength) -> u16
	{
		for (unsigned i = SAM_PAGE_SIZE; i + nLength <= SAM_ROM_SIZE; i++)
		{
			unsigned n = 0;
			while (n < nLength && (pBytes[n] < 0 || m_ROM[i + n] == pBytes[n]))
			{
				n++;
			}
			if (n == nLength)
			{
				return (u16) (0xC000 + i - SAM_PAGE_SIZE);
			}
		}
		return 0;
	};
	#define FIND(pattern)	Find (pattern, sizeof pattern / sizeof pattern[0])

	u16 *Hooks[] = {&m_nROMLoadStart, &m_nROMSave};
	for (u16 *pHook : Hooks)
	{
		if (*pHook != 0)
		{
			m_CPU.setBreakpointAddress (*pHook, false);
		}
		*pHook = 0;
	}
	if (!m_bROM)
	{
		return;
	}
	m_nROMLoadExit = FIND (LoadExit);
	m_nROMLoadFail = FIND (LoadFail);
	m_nROMLoadStart = m_nROMLoadExit != 0 && m_nROMLoadFail != 0 ? FIND (LoadStart) : 0;
	m_nROMSave = FIND (SaveBlock);
	for (u16 *pHook : Hooks)
	{
		if (*pHook != 0)
		{
			m_CPU.setBreakpointAddress (*pHook, true);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////
// Los mandos

void CSAMCoupe::SetTape (CTape *pTape)
{
	m_pTape = pTape;
	m_Audio.SetTape (pTape);
}

void CSAMCoupe::UseTape (void)
{
	if (m_pTape != 0)
	{
		m_pTape->Stop ();
		m_pTape->SetMachine (GetClockFreq (), FALSE);
		TapeInserted ();
	}
}

void CSAMCoupe::TapePlay (void)
{
	if (m_pTape != 0)
	{
		m_pTape->Play (Now ());
		m_nTapeFrames = 0;
		m_bTapeHeld = FALSE;
	}
}

void CSAMCoupe::TapeStop (void)
{
	if (m_pTape != 0)
	{
		m_pTape->Stop ();
		m_bTapeHeld = TRUE;		// parada a mano: hasta que se deje de leer, o F2
	}
}

void CSAMCoupe::TapeInserted (void)
{
	m_bTapeHeld = FALSE;
	m_nTapeFrames = 0;
}

boolean CSAMCoupe::IsTapeReady (void) const
{
	return m_pTape != 0 && m_pTape->IsInserted () && !m_pTape->IsPlaying () && !m_pTape->IsAtEnd () && !m_bTapeHeld;
}

// En cada lectura del puerto FE: ¿es el bucle de un cargador? Lee siempre desde
// el mismo sitio y lleva una cuenta en un registro
void CSAMCoupe::CountTapeRead (uint16_t nPort)
{
	u16 nPC = m_CPU.getRegPC ();
	u16 Pairs[3] = {m_CPU.getRegBC (), m_CPU.getRegDE (), m_CPU.getRegHL ()};
	u8 Regs[6];
	boolean bCounts = FALSE;
	for (unsigned i = 0; i < 6; i++)
	{
		Regs[i] = i & 1 ? Pairs[i / 2] & 0xFF : Pairs[i / 2] >> 8;
		u8 nDiff = Regs[i] - m_TapeRegs[i];
		bCounts = bCounts || nDiff == 1 || nDiff == 0xFF;
	}
	if (nPC == m_nTapePC && nPort == m_nTapePort && bCounts)
	{
		m_nTapeReads++;
	}
	m_nTapePC = nPC;
	m_nTapePort = nPort;
	memcpy (m_TapeRegs, Regs, sizeof Regs);
}

void CSAMCoupe::EndTapeFrame (void)
{
	if (m_pTape == 0)
	{
		return;
	}
	if (m_pTape->IsPlaying ())
	{
		if (m_nTapeReads >= ACTIVE_READS)
		{
			m_nTapeFrames = 0;
		}
		else if (++m_nTapeFrames >= AUTOSTOP_FRAMES)
		{
			m_pTape->Stop ();	// ya no la lee nadie
			m_nTapeFrames = 0;
		}
	}
	else if (IsTapeReady () && m_nTapeReads >= AUTOPLAY_READS)
	{
		if (++m_nTapeFrames >= AUTOPLAY_FRAMES)
		{
			TapePlay ();
		}
	}
	else if (m_bTapeHeld && m_nTapeReads < ACTIVE_READS)
	{
		if (++m_nTapeFrames >= HOLD_FRAMES)
		{
			TapeInserted ();	// el siguiente LOAD ya la arranca
		}
	}
	else
	{
		m_nTapeFrames = 0;
	}
	m_nTapeReads = 0;
}

////////////////////////////////////////////////////////////////////////////////
// La ROM: TRUE si ha hecho el trabajo de la rutina y hay que seguir en PC

boolean CSAMCoupe::TapeTrap (uint16_t nAddress)
{
	if (nAddress == m_nROMSave)
	{
		return m_pSaveHandler != 0 && SaveTrap ();
	}
	// LDSTRT: a esperar la señal
	if (!IsTapeReady ())
	{
		return FALSE;
	}
	if (m_TapeMode == TapeModeFlash && LoadTrap ())
	{
		return TRUE;
	}
	if (IsTapeReady ())
	{
		TapePlay ();
	}
	return FALSE;
}

// Un bloque entero. HL, a dónde; DE y TEMPW1, cuánto; en AF', el tipo que
// quiere y el acarreo (LOAD; sin él, VERIFY)
boolean CSAMCoupe::LoadTrap (void)
{
	unsigned nLength;
	const u8 *pBlock = m_pTape->GetStandardBlock (&nLength, TRUE);
	if (pBlock == 0 || nLength == 0)
	{
		return FALSE;			// otra cosa: por pulsos
	}
	u8 nWanted = m_CPU.getRegAx ();
	boolean bLoad = m_CPU.getRegFx () & 0x01;
	u16 nTo = m_CPU.getRegHL ();
	unsigned nCount = ReadMemory (TEMPW1) << 16 | m_CPU.getRegDE ();

	unsigned n = 0;
	u8 nType = pBlock[n++], nParity = nType;
	boolean bOK = TRUE;
	if (nType == 0)				// una cabecera del Spectrum, en vez de la suya
	{
		bOK = nWanted == 1;
		nCount = (nCount & ~0xFFU) | 17;
	}
	else
	{
		bOK = nType == nWanted;
	}
	for (; bOK && nCount > 0; nCount--)
	{
		if (n >= nLength)
		{
			bOK = FALSE;		// se acaba antes
			break;
		}
		u8 nByte = pBlock[n++];
		nParity ^= nByte;
		if (bLoad)
		{
			WriteRAM (nTo, nByte);
		}
		else if (ReadMemory (nTo) != nByte)
		{
			bOK = FALSE;
			break;
		}
		if (++nTo >= 0xC000)
		{
			nTo = 0x8000;
			OutHMPR (m_nHMPR + 1);
		}
	}
	bOK = bOK && n < nLength;
	if (bOK)
	{
		nParity ^= pBlock[n];		// (0, si está bien: lo mira ella)
	}
	m_pTape->NextBlock ();

	m_CPU.setRegDE (0);
	if (bOK)
	{
		m_CPU.setRegHL (nParity);
		m_CPU.setRegPC (m_nROMLoadExit);
	}
	else					// XOR H; RET NZ
	{
		m_CPU.setRegHL (nType << 8);
		m_CPU.setRegA (nType ^ 1);
		m_CPU.setCarryFlag (false);
		m_CPU.setRegPC (m_nROMLoadFail);
	}
	return TRUE;
}

// HL, desde dónde; CDE, cuánto (la página y 14 bits); en la pila, el tipo y
// la dirección de vuelta
boolean CSAMCoupe::SaveTrap (void)
{
	unsigned nCount = (m_CPU.getRegC () & 0x1F) << 14 | (m_CPU.getRegDE () & 0x3FFF);
	if (nCount == 0 || nCount > MAX_BLOCK)
	{
		return FALSE;
	}
	u8 *pBlock = new u8[nCount + 2];
	if (pBlock == 0)
	{
		return FALSE;
	}
	u16 nSP = m_CPU.getRegSP ();
	u8 nParity = ReadMemory (nSP + 1);
	pBlock[0] = nParity;
	u16 nFrom = m_CPU.getRegHL ();
	u8 nPage = m_nHMPR;
	for (unsigned i = 1; i <= nCount; i++)
	{
		pBlock[i] = ReadMemory (nFrom);
		nParity ^= pBlock[i];
		if (++nFrom >= 0xC000)
		{
			nFrom = 0x8000;
			OutHMPR (m_nHMPR + 1);
		}
	}
	pBlock[nCount + 1] = nParity;
	boolean bOK = m_pSaveHandler->SaveTapeBlock (pBlock, nCount + 2);
	delete [] pBlock;
	if (!bOK)
	{
		OutHMPR (nPage);		// (no se pudo: que lo haga ella)
		return FALSE;
	}
	m_CPU.setRegHL (nFrom);
	m_CPU.setRegAF (0x0040);		// Z y sin acarreo: grabado
	m_CPU.setRegPC (ReadMemory (nSP + 2) | ReadMemory (nSP + 3) << 8);
	m_CPU.setRegSP (nSP + 4);
	return TRUE;
}
