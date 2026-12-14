//
// debugctl.cpp - Puntos de parada y paso a paso del depurador (ver debugctl.h)
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "debugctl.h"

CDebugControl::CDebugControl (void)
:	m_nBreaks (0),
	m_Mode (ModeNone),
	m_bSkip (false),
	m_nSP0 (0),
	m_nTarget (0),
	m_nReason (0),
	m_pRead (0),
	m_pReadParam (0),
	m_bLastRet (false),
	m_nWatches (0),
	m_nWatchKinds (0),
	m_bHit (false),
	m_nHitKind (0),
	m_nHitAddress (0),
	m_nHitValue (0),
	m_nHitPC (0),
	m_nLastPC (0)
{
}

bool CDebugControl::AddWatch (unsigned nKind, uint16_t nFrom, uint16_t nTo, uint16_t nMask)
{
	nKind &= WATCH_MEMORY | WATCH_PORT;
	if (nKind == 0 || ((nKind & WATCH_MEMORY) && (nKind & WATCH_PORT)) || m_nWatches >= DEBUG_MAX_WATCHES)
	{
		return false;
	}
	if (nKind & WATCH_MEMORY)
	{
		if (nTo < nFrom)
		{
			uint16_t n = nTo; nTo = nFrom; nFrom = n;
		}
		nMask = 0xFFFF;
	}
	else
	{
		nTo = nFrom;
	}
	for (unsigned i = 0; i < m_nWatches; i++)
	{
		if (   m_Watch[i].nKind == nKind && m_Watch[i].nFrom == nFrom
		    && m_Watch[i].nTo == nTo && m_Watch[i].nMask == nMask)
		{
			return true;
		}
	}
	m_Watch[m_nWatches].nKind = nKind;
	m_Watch[m_nWatches].nFrom = nFrom;
	m_Watch[m_nWatches].nTo = nTo;
	m_Watch[m_nWatches].nMask = nMask;
	m_nWatches++;
	UpdateKinds ();
	return true;
}

bool CDebugControl::RemoveWatch (unsigned nIndex)
{
	if (nIndex >= m_nWatches)
	{
		return false;
	}
	for (unsigned i = nIndex; i + 1 < m_nWatches; i++)
	{
		m_Watch[i] = m_Watch[i + 1];
	}
	m_nWatches--;
	UpdateKinds ();
	return true;
}

void CDebugControl::UpdateKinds (void)
{
	m_nWatchKinds = 0;
	for (unsigned i = 0; i < m_nWatches; i++)
	{
		m_nWatchKinds |= m_Watch[i].nKind;
	}
	if (m_nWatches == 0)
	{
		m_bHit = false;
	}
}

void CDebugControl::AccessSlow (unsigned nKind, uint16_t nAddress, uint8_t nValue)
{
	for (unsigned i = 0; i < m_nWatches; i++)
	{
		const TWatch &W = m_Watch[i];
		if (!(W.nKind & nKind))
		{
			continue;
		}
		bool bMatch = (nKind & WATCH_MEMORY) ? nAddress >= W.nFrom && nAddress <= W.nTo
						     : (nAddress & W.nMask) == (W.nFrom & W.nMask);
		if (bMatch)
		{
			m_bHit = true;
			m_nHitKind = nKind;
			m_nHitAddress = nAddress;
			m_nHitValue = nValue;
			m_nHitPC = m_nLastPC;
			return;
		}
	}
}

bool CDebugControl::AddBreak (uint16_t nAddress, int nBank)
{
	for (unsigned i = 0; i < m_nBreaks; i++)
	{
		if (m_Break[i].nAddress == nAddress && m_Break[i].nBank == nBank)
		{
			return true;
		}
	}
	if (m_nBreaks >= DEBUG_MAX_BREAKS)
	{
		return false;
	}
	m_Break[m_nBreaks].nAddress = nAddress;
	m_Break[m_nBreaks].nBank = nBank;
	m_nBreaks++;
	return true;
}

bool CDebugControl::RemoveBreak (uint16_t nAddress, int nBank)
{
	for (unsigned i = 0; i < m_nBreaks; i++)
	{
		if (m_Break[i].nAddress == nAddress && m_Break[i].nBank == nBank)
		{
			m_Break[i] = m_Break[--m_nBreaks];
			return true;
		}
	}
	return false;
}

void CDebugControl::Start (TMode Mode, uint16_t nPC, uint16_t nSP, uint16_t nTarget, TDebugRead *pRead, void *pParam)
{
	m_nReason = 0;
	m_pRead = pRead;
	m_pReadParam = pParam;
	m_bLastRet = false;
	m_bHit = false;
	m_nSP0 = nSP;
	m_nTarget = nTarget;
	m_Mode = Mode;
	if (Mode == ModeOver)
	{
		if (IsCallLike (nPC, pRead, pParam))
		{
			m_nTarget = (uint16_t) (nPC + InstructionLength (nPC, pRead, pParam));
		}
		else
		{
			m_Mode = ModeStep;
		}
	}
	m_bSkip = true;
}

bool CDebugControl::Check (uint16_t nPC, uint16_t nSP, TDebugBankOf *pBankOf, void *pParam)
{
	// «salir de la rutina»: si la de antes era un RET (la que se va a hacer,
	// para la siguiente vez)
	bool bWasRet = m_bLastRet;
	if (m_Mode == ModeOut && m_pRead != 0)
	{
		m_bLastRet = IsReturn (nPC, m_pRead, m_pReadParam);
	}
	if (m_bHit)
	{
		m_bHit = false;			// (lo hizo la instrucción de antes)
		m_bSkip = false;
		m_nReason = 4;
		m_Mode = ModeNone;
		m_nLastPC = nPC;
		return true;
	}
	m_nLastPC = nPC;

	if (m_bSkip)
	{
		m_bSkip = false;		// (la instrucción de donde se sigue)
		return false;
	}

	bool bStop = false;
	switch (m_Mode)
	{
	case ModeStep:
		bStop = true;
		break;

	case ModeOver:
		// en la de después, con la pila como estaba (no en una llamada
		// recursiva que pase por la misma dirección)
		bStop = nPC == m_nTarget && (uint16_t) (nSP - m_nSP0) < 0x8000;
		break;

	case ModeOut:
		// tras un RET que deja la pila por encima de como estaba (no
		// tras los POP de la rutina, ni los RET de lo que llama ella)
		bStop = bWasRet && (uint16_t) (nSP - m_nSP0 - 1) < 0x7FFF;	// SP > SP0
		break;

	case ModeTo:
		bStop = nPC == m_nTarget;
		break;

	default:
		break;
	}
	if (bStop)
	{
		m_nReason = m_Mode == ModeTo ? 3 : 2;
		m_Mode = ModeNone;
		return true;
	}

	for (unsigned i = 0; i < m_nBreaks; i++)
	{
		if (m_Break[i].nAddress == nPC && (m_Break[i].nBank < 0 || m_Break[i].nBank == pBankOf (nPC, pParam)))
		{
			m_nReason = 1;
			m_Mode = ModeNone;
			return true;
		}
	}
	return false;
}

unsigned CDebugControl::InstructionLength (uint16_t nAddress, TDebugRead *pRead, void *pParam)
{
	uint8_t nOp = pRead (nAddress, pParam);
	unsigned nPrefix = 0;
	if (nOp == 0xDD || nOp == 0xFD)
	{
		nOp = pRead ((uint16_t) (nAddress + 1), pParam);
		if (nOp == 0xDD || nOp == 0xFD || nOp == 0xED)
		{
			return 1;			// (el prefijo solo, como un NOP)
		}
		if (nOp == 0xCB)
		{
			return 4;			// DD CB d op
		}
		nPrefix = 1;
		// con (IX+d), un byte más
		unsigned x = nOp >> 6, y = (nOp >> 3) & 7, z = nOp & 7;
		bool bIndex =    (x == 1 && (y == 6 || z == 6) && nOp != 0x76)
			      || (x == 2 && z == 6)
			      || (x == 0 && (nOp == 0x34 || nOp == 0x35 || nOp == 0x36));
		nAddress++;
		unsigned n = InstructionLength (nAddress, pRead, pParam);
		return nPrefix + n + (bIndex ? 1 : 0);
	}
	if (nOp == 0xCB)
	{
		return 2;
	}
	if (nOp == 0xED)
	{
		uint8_t n = pRead ((uint16_t) (nAddress + 1), pParam);
		return (n & 0xC7) == 0x43 ? 4 : 2;	// LD (nn),rr / LD rr,(nn)
	}
	unsigned x = nOp >> 6, z = nOp & 7, q = (nOp >> 3) & 1, p = (nOp >> 4) & 3;
	if (x == 0)
	{
		switch (z)
		{
		case 0:	return nOp >= 0x10 ? 2 : 1;		// DJNZ, JR
		case 1:	return q ? 1 : 3;			// ADD HL,rr / LD rr,nn
		case 2:	return p >= 2 ? 3 : 1;			// LD (nn),HL/A...
		case 6:	return 2;				// LD r,n
		default: return 1;
		}
	}
	if (x == 1 || x == 2)
	{
		return 1;
	}
	switch (z)
	{
	case 2:	return 3;					// JP cc,nn
	case 3:	return nOp == 0xC3 ? 3 : (nOp == 0xD3 || nOp == 0xDB) ? 2 : 1;
	case 4:	return 3;					// CALL cc,nn
	case 5:	return nOp == 0xCD ? 3 : 1;			// CALL nn / PUSH
	case 6:	return 2;					// ALU n
	default: return 1;
	}
}

bool CDebugControl::IsReturn (uint16_t nAddress, TDebugRead *pRead, void *pParam)
{
	uint8_t nOp = pRead (nAddress, pParam);
	if (nOp == 0xC9 || (nOp & 0xC7) == 0xC0)
	{
		return true;			// RET, RET cc
	}
	if (nOp == 0xED)
	{
		return (pRead ((uint16_t) (nAddress + 1), pParam) & 0xC7) == 0x45;	// RETN, RETI
	}
	return false;
}

bool CDebugControl::IsCallLike (uint16_t nAddress, TDebugRead *pRead, void *pParam)
{
	uint8_t nOp = pRead (nAddress, pParam);
	if (nOp == 0xCD || (nOp & 0xC7) == 0xC4 || (nOp & 0xC7) == 0xC7 || nOp == 0x10 || nOp == 0x76)
	{
		return true;			// CALL, CALL cc, RST, DJNZ, HALT
	}
	if (nOp == 0xED)
	{
		uint8_t n = pRead ((uint16_t) (nAddress + 1), pParam);
		return n >= 0xB0 && n <= 0xBB && (n & 7) <= 3;	// LDIR, CPIR, INIR, OTIR, LDDR...
	}
	return false;
}
