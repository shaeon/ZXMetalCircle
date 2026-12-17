//
// debugctl.cpp - Puntos de parada y paso a paso del depurador (ver debugctl.h)
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "debugctl.h"
#include <string.h>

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
	m_nLastPC (0),
	m_pReg (0),
	m_pRegParam (0),
	m_pPortNamer (0),
	m_pNamerParam (0),
	m_bSkipInts (true),
	m_bFromPause (false),
	m_bStepPushes (false),
	m_nRasters (0),
	m_nLastTstate (-1),
	m_nRasterHit (0),
	m_pHeatNow (0),
	m_pHeatLast (0),
	m_bHeatAccumulate (false),
	m_bPortLog (false),
	m_nPorts (0),
	m_bPortsFull (false),
	m_bTrace (false),
	m_nTraceNext (0),
	m_nTraceCount (0)
{
}

////////////////////////////////////////////////////////////////////////////////
// Condiciones

static const char *const OperandNames[DebugRegCount] =
{
	"", "A", "F", "B", "C", "D", "E", "H", "L", "AF", "BC", "DE", "HL", "IX", "IY", "SP", "PC", "I", "R", "V"
};
static const char *const OpNames[] = {"", "=", "!=", "<", ">", "<=", ">="};

static bool IsSpace (char c)	{ return c == ' ' || c == '\t'; }

// hexadecimal (con $, #, 0x o h si se quiere)
static bool ParseNumber (const char **pp, uint16_t *pValue)
{
	const char *p = *pp;
	while (IsSpace (*p)) p++;
	if (*p == '$' || *p == '#')
	{
		p++;
	}
	else if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X'))
	{
		p += 2;
	}
	unsigned nValue = 0, nDigits = 0;
	for (;; p++)
	{
		char c = *p;
		unsigned v = c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10
			   : c >= 'a' && c <= 'f' ? c - 'a' + 10 : 16;
		if (v > 15)
		{
			break;
		}
		nValue = nValue * 16 + v;
		if (++nDigits > 4)
		{
			return false;
		}
	}
	if (*p == 'h' || *p == 'H')
	{
		p++;
	}
	*pp = p;
	*pValue = (uint16_t) nValue;
	return nDigits > 0;
}

bool CDebugControl::ParseCondition (const char *p, TDebugCondition *pCond)
{
	pCond->nOperand = DebugRegNone;
	pCond->nOp = 0;
	pCond->nMask = 0xFFFF;
	pCond->nValue = 0;
	while (IsSpace (*p)) p++;
	if (*p == '\0')
	{
		return true;			// (ninguna)
	}

	// el operando: el nombre más largo que encaje (AF antes que A)
	unsigned nBest = 0, nBestLen = 0;
	for (unsigned i = 1; i < DebugRegCount; i++)
	{
		unsigned n = 0;
		const char *q = OperandNames[i];
		while (q[n] != '\0' && (p[n] == q[n] || p[n] == q[n] + ('a' - 'A')))
		{
			n++;
		}
		if (q[n] == '\0' && n > nBestLen)
		{
			nBest = i;
			nBestLen = n;
		}
	}
	if (nBest == 0)
	{
		return false;
	}
	p += nBestLen;
	while (IsSpace (*p)) p++;
	if (*p == '&')
	{
		p++;
		if (!ParseNumber (&p, &pCond->nMask))
		{
			return false;
		}
		while (IsSpace (*p)) p++;
	}

	unsigned nOp = 0;
	if (p[0] == '!' && p[1] == '=')		{ nOp = 2; p += 2; }
	else if (p[0] == '<' && p[1] == '>')	{ nOp = 2; p += 2; }
	else if (p[0] == '<' && p[1] == '=')	{ nOp = 5; p += 2; }
	else if (p[0] == '>' && p[1] == '=')	{ nOp = 6; p += 2; }
	else if (p[0] == '=' && p[1] == '=')	{ nOp = 1; p += 2; }
	else if (*p == '=')			{ nOp = 1; p++; }
	else if (*p == '<')			{ nOp = 3; p++; }
	else if (*p == '>')			{ nOp = 4; p++; }
	if (nOp == 0 || !ParseNumber (&p, &pCond->nValue))
	{
		return false;
	}
	while (IsSpace (*p)) p++;
	if (*p != '\0')
	{
		return false;
	}
	pCond->nOperand = (uint8_t) nBest;
	pCond->nOp = (uint8_t) nOp;
	return true;
}

void CDebugControl::FormatCondition (const TDebugCondition &rCond, char *pOut, unsigned nSize)
{
	static const char Hex[] = "0123456789ABCDEF";
	char Buf[32];
	unsigned n = 0;
	if (rCond.nOperand != DebugRegNone && rCond.nOperand < DebugRegCount && rCond.nOp >= 1 && rCond.nOp <= 6)
	{
		bool b8 = rCond.nOperand <= DebugRegL || rCond.nOperand == DebugRegI || rCond.nOperand == DebugRegR
		       || rCond.nOperand == DebugRegValue;
		unsigned nDigits = b8 ? 2 : 4;
		for (const char *q = OperandNames[rCond.nOperand]; *q != '\0'; q++) Buf[n++] = *q;
		if (rCond.nMask != 0xFFFF && !(b8 && rCond.nMask == 0xFF))
		{
			Buf[n++] = '&';
			for (int d = nDigits - 1; d >= 0; d--) Buf[n++] = Hex[(rCond.nMask >> (4 * d)) & 15];
		}
		for (const char *q = OpNames[rCond.nOp]; *q != '\0'; q++) Buf[n++] = *q;
		for (int d = nDigits - 1; d >= 0; d--) Buf[n++] = Hex[(rCond.nValue >> (4 * d)) & 15];
	}
	Buf[n] = '\0';
	unsigned i = 0;
	for (; i + 1 < nSize && Buf[i] != '\0'; i++)
	{
		pOut[i] = Buf[i];
	}
	if (nSize > 0)
	{
		pOut[i] = '\0';
	}
}

bool CDebugControl::Matches (const TDebugCondition &rCond, unsigned nEvery, unsigned *pHits, uint8_t nValue)
{
	if (rCond.nOperand != DebugRegNone)
	{
		uint16_t v;
		if (rCond.nOperand == DebugRegValue)
		{
			v = nValue;
		}
		else if (m_pReg != 0)
		{
			v = m_pReg (rCond.nOperand, m_pRegParam);
		}
		else
		{
			return false;
		}
		v &= rCond.nMask;
		uint16_t w = rCond.nValue & rCond.nMask;
		bool bTrue = false;
		switch (rCond.nOp)
		{
		case 1:	bTrue = v == w;	break;
		case 2:	bTrue = v != w;	break;
		case 3:	bTrue = v < w;	break;
		case 4:	bTrue = v > w;	break;
		case 5:	bTrue = v <= w;	break;
		case 6:	bTrue = v >= w;	break;
		}
		if (!bTrue)
		{
			return false;
		}
	}
	++*pHits;
	return nEvery <= 1 || *pHits % nEvery == 0;
}

////////////////////////////////////////////////////////////////////////////////
// Vigilancias

bool CDebugControl::AddWatch (unsigned nKind, uint16_t nFrom, uint16_t nTo, uint16_t nMask,
			      const TDebugCondition *pCond, unsigned nEvery)
{
	nKind &= WATCH_MEMORY | WATCH_PORT;
	if (nKind == 0 || ((nKind & WATCH_MEMORY) && (nKind & WATCH_PORT)))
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
	TDebugCondition None;
	ParseCondition ("", &None);
	unsigned i = 0;
	while (   i < m_nWatches
	       && !(   m_Watch[i].nKind == nKind && m_Watch[i].nFrom == nFrom
		    && m_Watch[i].nTo == nTo && m_Watch[i].nMask == nMask))
	{
		i++;
	}
	if (i == m_nWatches)
	{
		if (m_nWatches >= DEBUG_MAX_WATCHES)
		{
			return false;
		}
		m_nWatches++;
	}
	m_Watch[i].nKind = nKind;
	m_Watch[i].nFrom = nFrom;
	m_Watch[i].nTo = nTo;
	m_Watch[i].nMask = nMask;
	m_Watch[i].Cond = pCond != 0 ? *pCond : None;
	m_Watch[i].nEvery = nEvery;
	m_Watch[i].nHits = 0;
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
		TWatch &W = m_Watch[i];
		if (!(W.nKind & nKind))
		{
			continue;
		}
		bool bMatch = (nKind & WATCH_MEMORY) ? nAddress >= W.nFrom && nAddress <= W.nTo
						     : (nAddress & W.nMask) == (W.nFrom & W.nMask);
		if (bMatch && Matches (W.Cond, W.nEvery, &W.nHits, nValue))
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

////////////////////////////////////////////////////////////////////////////////
// Puntos de parada, líneas del cuadro e historial

bool CDebugControl::AddBreak (uint16_t nAddress, int nBank, const TDebugCondition *pCond, unsigned nEvery)
{
	TDebugCondition None;
	ParseCondition ("", &None);
	unsigned i = 0;
	while (i < m_nBreaks && !(m_Break[i].nAddress == nAddress && m_Break[i].nBank == nBank))
	{
		i++;
	}
	if (i == m_nBreaks)
	{
		if (m_nBreaks >= DEBUG_MAX_BREAKS)
		{
			return false;
		}
		m_nBreaks++;
	}
	m_Break[i].nAddress = nAddress;
	m_Break[i].nBank = nBank;
	m_Break[i].Cond = pCond != 0 ? *pCond : None;
	m_Break[i].nEvery = nEvery;
	m_Break[i].nHits = 0;
	return true;
}

bool CDebugControl::RemoveBreak (uint16_t nAddress, int nBank)
{
	for (unsigned i = 0; i < m_nBreaks; i++)
	{
		if (m_Break[i].nAddress == nAddress && m_Break[i].nBank == nBank)
		{
			for (unsigned j = i; j + 1 < m_nBreaks; j++)
			{
				m_Break[j] = m_Break[j + 1];
			}
			m_nBreaks--;
			return true;
		}
	}
	return false;
}

bool CDebugControl::AddRaster (unsigned nTstate)
{
	for (unsigned i = 0; i < m_nRasters; i++)
	{
		if (m_Raster[i] == nTstate)
		{
			return true;
		}
	}
	if (m_nRasters >= DEBUG_MAX_RASTERS)
	{
		return false;
	}
	m_Raster[m_nRasters++] = nTstate;
	return true;
}

bool CDebugControl::RemoveRaster (unsigned nIndex)
{
	if (nIndex >= m_nRasters)
	{
		return false;
	}
	for (unsigned i = nIndex; i + 1 < m_nRasters; i++)
	{
		m_Raster[i] = m_Raster[i + 1];
	}
	m_nRasters--;
	return true;
}

bool CDebugControl::SetHeat (bool bOn)
{
	if (bOn && m_pHeatNow == 0)
	{
		uint8_t *pBoth = new uint8_t[2 * DEBUG_HEAT_SIZE];
		if (pBoth == 0)
		{
			return false;
		}
		memset (pBoth, 0, 2 * DEBUG_HEAT_SIZE);
		m_pHeatLast = pBoth + DEBUG_HEAT_SIZE;
		m_pHeatNow = pBoth;
	}
	else if (!bOn && m_pHeatNow != 0)
	{
		uint8_t *pBoth = m_pHeatNow;
		m_pHeatNow = 0;
		m_pHeatLast = 0;
		delete [] pBoth;
	}
	return true;
}

void CDebugControl::ClearHeat (void)
{
	if (m_pHeatNow != 0)
	{
		memset (m_pHeatNow, 0, 2 * DEBUG_HEAT_SIZE);
	}
}

void CDebugControl::EndFrame (void)
{
	if (m_pHeatNow == 0)
	{
		return;
	}
	if (m_bHeatAccumulate)
	{
		for (unsigned i = 0; i < DEBUG_HEAT_SIZE; i++)
		{
			m_pHeatLast[i] |= m_pHeatNow[i];
		}
	}
	else
	{
		memcpy (m_pHeatLast, m_pHeatNow, DEBUG_HEAT_SIZE);
	}
	memset (m_pHeatNow, 0, DEBUG_HEAT_SIZE);
}

unsigned CDebugControl::GetHeat (uint8_t *pOut, unsigned nSize) const
{
	if (m_pHeatNow == 0)
	{
		return 0;
	}
	unsigned n = nSize < DEBUG_HEAT_SIZE ? nSize : DEBUG_HEAT_SIZE;
	for (unsigned i = 0; i < n; i++)
	{
		pOut[i] = m_pHeatLast[i] | m_pHeatNow[i];
	}
	return n;
}

void CDebugControl::LogPort (unsigned nKind, uint16_t nPort, uint8_t nValue)
{
	unsigned i = 0;
	while (i < m_nPorts && m_Ports[i].nPort != nPort)
	{
		i++;
	}
	if (i == m_nPorts)
	{
		if (m_nPorts >= DEBUG_MAX_PORTS)
		{
			m_bPortsFull = true;
			return;
		}
		m_Ports[i].nPort = nPort;
		m_Ports[i].nIn = 0;
		m_Ports[i].nOut = 0;
		m_nPorts++;
	}
	TPortEntry &E = m_Ports[i];
	if (nKind & WATCH_IN)
	{
		E.nIn++;
	}
	else
	{
		E.nOut++;
	}
	E.nValue = nValue;
	E.nLastKind = (uint8_t) nKind;
	E.nPC = m_nLastPC;
	E.pName = m_pPortNamer != 0 ? m_pPortNamer (nPort, nKind, nValue, m_pNamerParam) : 0;
}

void CDebugControl::SetTrace (bool bOn)
{
	if (bOn && !m_bTrace)
	{
		m_nTraceNext = 0;
		m_nTraceCount = 0;
	}
	m_bTrace = bOn;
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
	m_bFromPause = false;
	if (Mode == ModeStep)
	{
		// (para ver si al paso le llega una interrupción: ver Check)
		uint8_t nOp = pRead (nPC, pParam);
		uint8_t nOp2 = pRead ((uint16_t) (nPC + 1), pParam);
		m_bStepPushes =    nOp == 0xCD || (nOp & 0xC7) == 0xC4 || (nOp & 0xC7) == 0xC7	// CALL, RST
				|| (nOp & 0xCB) == 0xC1						// PUSH, POP
				|| nOp == 0xC9 || (nOp & 0xC7) == 0xC0				// RET
				|| nOp == 0x31 || nOp == 0x33 || nOp == 0x3B || nOp == 0xF9	// LD SP, INC/DEC SP
				|| ((nOp == 0xDD || nOp == 0xFD) && (nOp2 == 0xE5 || nOp2 == 0xE1 || nOp2 == 0xF9))
				|| (nOp == 0xED && (nOp2 == 0x7B || (nOp2 & 0xC7) == 0x45));	// LD SP,(nn), RETN/RETI
	}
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

bool CDebugControl::Check (uint16_t nPC, uint16_t nSP, int nTstate, TDebugBankOf *pBankOf, void *pParam)
{
	// el historial (la de ahora es la última; sin repetir la misma seguida:
	// HALT, LDIR…, o al seguir desde donde paró)
	if (m_bTrace && (m_nTraceCount == 0 || m_Trace[(m_nTraceNext + DEBUG_TRACE_SIZE - 1) % DEBUG_TRACE_SIZE] != nPC))
	{
		m_Trace[m_nTraceNext] = nPC;
		m_nTraceNext = (m_nTraceNext + 1) % DEBUG_TRACE_SIZE;
		if (m_nTraceCount < DEBUG_TRACE_SIZE)
		{
			m_nTraceCount++;
		}
	}

	// una línea del cuadro: si se ha pasado desde la instrucción anterior (o
	// en un cuadro nuevo, si ya se ha llegado)
	int nLastTstate = m_nLastTstate;
	m_nLastTstate = nTstate;
	bool bRaster = false;
	for (unsigned i = 0; i < m_nRasters && nLastTstate >= 0; i++)
	{
		int nTarget = (int) m_Raster[i];
		if (  nTstate < nLastTstate ? nTstate >= nTarget
					    : nLastTstate < nTarget && nTstate >= nTarget)
		{
			bRaster = true;
			m_nRasterHit = m_Raster[i];
			break;
		}
	}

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

	if (bRaster)
	{
		m_nReason = 5;
		m_Mode = ModeNone;
		return true;
	}

	bool bStop = false;
	switch (m_Mode)
	{
	case ModeStep:
		bStop = true;
		// ¿le ha llegado una interrupción? La pila, dos más abajo, y la
		// instrucción no la tocaba: lo de arriba es la vuelta (la de
		// después, o adonde saltó un JR/JP/DJNZ)
		if (m_bSkipInts && m_pRead != 0 && !m_bStepPushes && nSP == (uint16_t) (m_nSP0 - 2))
		{
			m_Mode = ModeIntReturn;		// hasta que vuelva
			m_nTarget = m_pRead (nSP, m_pReadParam) | (m_pRead ((uint16_t) (nSP + 1), m_pReadParam) << 8);
			bStop = false;
		}
		break;

	case ModeIntReturn:
		bStop = nPC == m_nTarget && nSP == m_nSP0;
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
		m_nReason = m_Mode == ModeTo ? 3 : m_Mode == ModeIntReturn && m_bFromPause ? 6 : 2;	// (ModeIntReturn: un paso)
		m_Mode = ModeNone;
		return true;
	}

	for (unsigned i = 0; i < m_nBreaks; i++)
	{
		TBreak &B = m_Break[i];
		if (   B.nAddress == nPC && (B.nBank < 0 || B.nBank == pBankOf (nPC, pParam))
		    && Matches (B.Cond, B.nEvery, &B.nHits, 0))
		{
			m_nReason = 1;
			m_Mode = ModeNone;
			return true;
		}
	}
	return false;
}

bool CDebugControl::JustInterrupted (uint16_t nPC, uint16_t nSP, bool bIFF1, bool bIFF2, unsigned nIM, uint8_t nI,
				     TDebugRead *pRead, void *pParam, uint16_t *pReturn)
{
	if (bIFF1)
	{
		return false;			// (al aceptar una INT o una NMI, IFF1 queda a 0)
	}
	bool bEntry = nPC == 0x0066;		// la NMI (deja IFF2 como estaba)
	if (!bEntry && !bIFF2)			// la INT pone los dos a 0
	{
		uint16_t nVector = 0x0038;	// IM 0 (con el bus a FF, un RST 38) e IM 1
		if (nIM == 2)
		{
			uint16_t nTable = (uint16_t) ((nI << 8) | 0xFF);
			nVector = pRead (nTable, pParam) | (pRead ((uint16_t) (nTable + 1), pParam) << 8);
		}
		bEntry = nPC == nVector;
	}
	if (!bEntry)
	{
		return false;
	}
	*pReturn = pRead (nSP, pParam) | (pRead ((uint16_t) (nSP + 1), pParam) << 8);
	return true;
}

void CDebugControl::StartIntReturn (uint16_t nReturn, uint16_t nSP, TDebugRead *pRead, void *pParam)
{
	Start (ModeIntReturn, nReturn, (uint16_t) (nSP + 2), nReturn, pRead, pParam);
	m_bFromPause = true;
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
