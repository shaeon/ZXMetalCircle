//
// jupiterace.cpp - El Jupiter Ace (ver jupiterace.h)
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "jupiterace.h"
#include "zxkeyboard.h"
#include "palette.h"
#include <string.h>

#define BEEPER_LEVEL		9000		// (como el ZX81)

// Sus ficheros (fase J1: los snapshots)
static const TFileType AceFileTypes[] =
{
	{".ace", FileSnapshot},
	{".zip", FileZip},
	{0, FileUnknown}
};

CJupiterAce::CJupiterAce (CZXKeyboard *pKeyboard)
:	m_pKeyboard (pKeyboard),
	m_CPU (this),
	m_pDebug (0),
	m_pWatch (0),
	m_bFrameOpen (FALSE),
	m_nDebugFrames (0),
	m_bROM (FALSE),
	m_nExpansionKB (0),
	m_bExactSpeed (FALSE),
	m_nTstates (0),
	m_nFrames (0),
	m_nResets (0),
	m_nRendered (0),
	m_bEar (TRUE),
	m_bMic (FALSE),
	m_bSpeaker (FALSE)
{
	memset (m_ROM, 0xFF, sizeof m_ROM);
	memset (m_ScreenRAM, 0, sizeof m_ScreenRAM);
	memset (m_CharRAM, 0, sizeof m_CharRAM);
	memset (m_UserRAM, 0, sizeof m_UserRAM);
	memset (m_ExpRAM, 0, sizeof m_ExpRAM);
	m_pFront = new TPixel[SCREEN_WIDTH * SCREEN_HEIGHT];
	m_pBack = new TPixel[SCREEN_WIDTH * SCREEN_HEIGHT];
	m_nInk = RGB565 (0xFFFFFF);		// blanco sobre negro
	m_nPaper = RGB565 (0x000000);
	for (unsigned i = 0; i < SCREEN_WIDTH * SCREEN_HEIGHT; i++)
	{
		m_pFront[i] = m_pBack[i] = m_nPaper;
	}
	ConfigureAudio ();
	m_CPU.setBreakpoint (true);		// (las trampas de la cinta, fase J3)
	Reset ();
}

CJupiterAce::~CJupiterAce (void)
{
	delete [] m_pFront;
	delete [] m_pBack;
}

void CJupiterAce::SetROM (const u8 *pROM)
{
	m_bROM = pROM != 0;
	if (pROM != 0)
	{
		memcpy (m_ROM, pROM, ACE_ROM_SIZE);
	}
	else
	{
		memset (m_ROM, 0xFF, sizeof m_ROM);
	}
	Reset ();
}

void CJupiterAce::SetRAMExpansion (unsigned nKB)
{
	m_nExpansionKB = nKB >= 48 ? 48 : nKB >= 32 ? 32 : nKB >= 16 ? 16 : 0;
	Reset ();
}

void CJupiterAce::ConfigureAudio (void)
{
	m_Audio.Configure (GetClockFreq (), 0);
}

CMachineInput *CJupiterAce::GetInput (void)
{
	return m_pKeyboard;
}

const TFileType *CJupiterAce::GetFileTypes (void) const
{
	return AceFileTypes;
}

////////////////////////////////////////////////////////////////////////////////
// La memoria

// Lo que lee la CPU: la RAM de caracteres no se lee (FF, como en
// Jupiter_MiSTer), ni la ampliación que no hay
u8 CJupiterAce::Read (u16 nAddress) const
{
	switch (nAddress >> 12)
	{
	case 0: case 1:
		return m_ROM[nAddress];

	case 2:
		return nAddress & 0x0800 ? 0xFF : m_ScreenRAM[nAddress & 0x3FF];

	case 3:
		return m_UserRAM[nAddress & 0x3FF];

	default:
		return nAddress - 0x4000U < m_nExpansionKB * 1024U ? m_ExpRAM[nAddress - 0x4000] : 0xFF;
	}
}

u8 *CJupiterAce::Page (u16 nAddress)
{
	switch (nAddress >> 12)
	{
	case 0: case 1:
		return 0;

	case 2:
		return nAddress & 0x0800 ? &m_CharRAM[nAddress & 0x3FF] : &m_ScreenRAM[nAddress & 0x3FF];

	case 3:
		return &m_UserRAM[nAddress & 0x3FF];

	default:
		return nAddress - 0x4000U < m_nExpansionKB * 1024U ? &m_ExpRAM[nAddress - 0x4000] : 0;
	}
}

u8 CJupiterAce::ReadMemory (u16 nAddress) const
{
	return Read (nAddress);
}

// (desde fuera: pokes, el depurador; lo que se ve se dibuja con lo de antes
// hasta donde va el haz)
void CJupiterAce::WriteMemory (u16 nAddress, u8 nValue)
{
	u8 *p = Page (nAddress);
	if (p != 0)
	{
		if ((nAddress & 0xF000) == 0x2000)
		{
			RenderTo (m_nTstates);
		}
		*p = nValue;
	}
}

// El WAIT: la pantalla y los caracteres por 2400-27FF y 2C00-2FFF mientras
// el vídeo los lee (los 128 primeros t-states de las líneas 0-191). La CPU
// sigue en cuanto el haz sale de la imagen
void CJupiterAce::Wait (uint16_t nAddress)
{
	if ((nAddress & 0xF400) != 0x2400 || m_nTstates >= ACE_VISIBLE_LINES * ACE_LINE_TSTATES)
	{
		return;
	}
	int nInLine = m_nTstates % ACE_LINE_TSTATES;
	if (nInLine < ACE_VISIBLE_TSTATES)
	{
		m_nTstates += ACE_VISIBLE_TSTATES - nInLine;
	}
}

////////////////////////////////////////////////////////////////////////////////
// La imagen: cada línea, cuando el haz acaba con ella (o antes de que la CPU
// cambie lo que se ve)

void CJupiterAce::RenderTo (int nTstates)
{
	while (   m_nRendered < ACE_VISIBLE_LINES
	       && (int) (m_nRendered * ACE_LINE_TSTATES + ACE_VISIBLE_TSTATES) <= nTstates)
	{
		RenderLine (m_nRendered++);
	}
}

void CJupiterAce::RenderLine (unsigned nLine)
{
	TPixel *pOut = m_pBack + (BORDER_TOP + nLine) * SCREEN_WIDTH + BORDER_LEFT;
	const u8 *pRow = m_ScreenRAM + (nLine >> 3) * 32;
	unsigned nPixelRow = nLine & 7;
	for (unsigned nCol = 0; nCol < 32; nCol++)
	{
		u8 nCode = pRow[nCol];
		u8 nBits = m_CharRAM[((nCode & 0x7F) << 3) | nPixelRow];
		if (nCode & 0x80)
		{
			nBits = ~nBits;
		}
		for (unsigned b = 0; b < 8; b++, nBits <<= 1)
		{
			*pOut++ = nBits & 0x80 ? m_nInk : m_nPaper;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////
// El cuadro

void CJupiterAce::Reset (void)
{
	m_bFrameOpen = FALSE;
	m_nDebugFrames = 0;
	m_CPU.reset ();
	m_nTstates = 0;
	m_nRendered = 0;
	m_bMic = FALSE;
	m_bSpeaker = FALSE;
	m_Audio.Reset ();
	m_Audio.SetBeeper (0);
	m_nResets++;
}

void CJupiterAce::RunFrame (void)
{
	if (m_pDebug != 0)
	{
		m_pDebug->SetRegReader (DebugReg, this);
		m_pDebug->SetPortNamer (DebugPortName, this);
	}
	if (m_bFrameOpen)
	{
		if (m_pDebug != 0)
		{
			m_pDebug->SkipNext ();
		}
	}
	else
	{
		m_Audio.SetFrameStart (m_nFrames * ACE_FRAME_TSTATES);
	}
	m_bFrameOpen = TRUE;
	while (m_nTstates < ACE_FRAME_TSTATES)
	{
		if (   m_pDebug != 0 && m_pDebug->IsArmed ()
		    && m_pDebug->Check (m_CPU.getRegPC (), m_CPU.getRegSP (), m_nTstates, DebugBankOf, this))
		{
			return;
		}
		m_CPU.execute ();
	}
	m_bFrameOpen = FALSE;
	m_nDebugFrames++;
	if (m_pDebug != 0)
	{
		m_pDebug->EndFrame ();
	}

	RenderTo (ACE_FRAME_TSTATES);
	TPixel *p = m_pFront;
	m_pFront = m_pBack;
	m_pBack = p;
	memcpy (m_pBack, m_pFront, SCREEN_WIDTH * SCREEN_HEIGHT * sizeof (TPixel));	// (el borde)
	m_nRendered = 0;

	m_Audio.EndFrame (ACE_FRAME_TSTATES);
	m_nTstates -= ACE_FRAME_TSTATES;
	m_nFrames++;
}

////////////////////////////////////////////////////////////////////////////////
// El Z80

uint8_t CJupiterAce::fetchOpcode (uint16_t address)
{
	Wait (address);
	m_nTstates += 4;
	u8 nOpcode = Read (address);
	if (m_pWatch != 0)
	{
		m_pWatch->Access (WATCH_EXEC, address, nOpcode);
	}
	return nOpcode;
}

uint8_t CJupiterAce::peek8 (uint16_t address)
{
	Wait (address);
	m_nTstates += 3;
	u8 nValue = Read (address);
	if (m_pWatch != 0)
	{
		m_pWatch->Access (WATCH_READ, address, nValue);
	}
	return nValue;
}

void CJupiterAce::poke8 (uint16_t address, uint8_t value)
{
	Wait (address);
	m_nTstates += 3;
	if (m_pWatch != 0)
	{
		m_pWatch->Access (WATCH_WRITE, address, value);
	}
	u8 *p = Page (address);
	if (p != 0)
	{
		if ((address & 0xF000) == 0x2000)
		{
			RenderTo (m_nTstates);
		}
		*p = value;
	}
}

uint16_t CJupiterAce::peek16 (uint16_t address)
{
	u8 nLow = peek8 (address);
	return nLow | (peek8 (address + 1) << 8);
}

void CJupiterAce::poke16 (uint16_t address, RegisterPair word)
{
	poke8 (address, word.byte8.lo);
	poke8 (address + 1, word.byte8.hi);
}

// La matriz del Ace: como la del Spectrum salvo la fila 0 (SHIFT, SYMBOL
// SHIFT, Z, X, C) y la 7 (SPACE, M, N, B, V); en el Spectrum son CAPS SHIFT,
// Z, X, C, V y SPACE, SYMBOL SHIFT, M, N, B
u8 CJupiterAce::AceKeys (const CZXKeyboard *pKeyboard, u8 nHighByte)
{
	u8 Row[8];		// 1: pulsada
	for (unsigned r = 0; r < 8; r++)
	{
		Row[r] = ~pKeyboard->ReadPort ((u8) ~(1 << r)) & 0x1F;
	}
	u8 Row0 = Row[0], Row7 = Row[7];
	Row[0] = (Row0 & 0x01) | ((Row7 & 0x02) ? 0x02 : 0) | ((Row0 & 0x0E) << 1);
	Row[7] = (Row7 & 0x01) | ((Row7 & 0x1C) >> 1) | ((Row0 & 0x10) ? 0x10 : 0);

	u8 nKeys = 0;
	for (unsigned r = 0; r < 8; r++)
	{
		if (!(nHighByte & (1 << r)))
		{
			nKeys |= Row[r];
		}
	}
	return ~nKeys & 0x1F;
}

void CJupiterAce::Speaker (boolean bHigh)
{
	if (m_bSpeaker != bHigh)
	{
		m_bSpeaker = bHigh;
		m_Audio.AdvanceTo (m_nTstates);
		m_Audio.SetBeeper (bHigh ? BEEPER_LEVEL : 0);
	}
}

// Los puertos pares: el teclado y la cinta; el altavoz, a 0
uint8_t CJupiterAce::inPort (uint16_t port)
{
	m_nTstates += 4;
	u8 nValue = 0xFF;
	if (!(port & 1))
	{
		nValue = 0xC0 | (m_bEar ? 0x20 : 0) | AceKeys (m_pKeyboard, port >> 8);
		Speaker (FALSE);
	}
	if (m_pWatch != 0)
	{
		m_pWatch->Access (WATCH_IN, port, nValue);
	}
	return nValue;
}

// Los pares: el altavoz, a 1, y el bit 3 a la cinta
void CJupiterAce::outPort (uint16_t port, uint8_t value)
{
	if (m_pWatch != 0)
	{
		m_pWatch->Access (WATCH_OUT, port, value);
	}
	m_nTstates += 4;
	if (!(port & 1))
	{
		m_bMic = (value & 0x08) != 0;
		Speaker (TRUE);
	}
}

void CJupiterAce::addressOnBus (uint16_t address, int32_t wstates)
{
	m_nTstates += wstates;
}

void CJupiterAce::interruptHandlingTime (int32_t wstates)
{
	m_nTstates += wstates;
}

bool CJupiterAce::isActiveINT (void)
{
	return m_nTstates >= ACE_INT_START && m_nTstates < ACE_INT_END;
}

uint8_t CJupiterAce::breakpoint (uint16_t address, uint8_t opcode)
{
	return opcode;
}

////////////////////////////////////////////////////////////////////////////////
// El .ace (el de ACE32): la RAM desde 2000 hasta 3FFF, 7FFF o BFFF (o FFFF),
// comprimida (ED 00, el final; ED n b, n veces b; lo demás, tal cual). En lo
// que sería el eco de la pantalla (2000-23FF) van datos del emulador en
// palabras de 32 bits: en 2080, RAMTOP (4000, 8000, C000; 0, 10000), y desde
// 2100 los registros: AF, BC, DE, HL, IX, IY, SP, PC, AF', BC', DE', HL', IM,
// IFF1, IFF2, I, R

#define ACE_SNA_RAMTOP		0x080
#define ACE_SNA_REGS		0x100

const char *CJupiterAce::LoadState (const u8 *pData, unsigned nSize, const char *pFileName)
{
	static u8 Image[0xE000];		// 2000-FFFF
	unsigned nOut = 0, nIn = 0;
	boolean bEnd = FALSE;
	while (nIn < nSize && nOut <= sizeof Image)
	{
		u8 b = pData[nIn++];
		if (b != 0xED)
		{
			if (nOut >= sizeof Image)
			{
				break;
			}
			Image[nOut++] = b;
			continue;
		}
		if (nIn >= nSize)
		{
			break;
		}
		u8 nCount = pData[nIn++];
		if (nCount == 0)
		{
			bEnd = TRUE;
			break;
		}
		if (nIn >= nSize)
		{
			break;
		}
		u8 nByte = pData[nIn++];
		while (nCount-- > 0 && nOut < sizeof Image)
		{
			Image[nOut++] = nByte;
		}
	}
	if (!bEnd || nOut < 0x2000)		// (hasta 3FFF por lo menos)
	{
		return N_("No es un snapshot .ace válido");
	}

	// la memoria que trae: si no cabe, la ampliación sube
	unsigned nTop = 0x2000 + nOut;
	unsigned nNeed = nTop > 0x4000 ? (nTop - 0x4000 + 1023) / 1024 : 0;
	if (nNeed > m_nExpansionKB)
	{
		m_nExpansionKB = nNeed > 32 ? 48 : nNeed > 16 ? 32 : 16;
	}

	Reset ();
	memcpy (m_ScreenRAM, Image + 0x0400, 1024);
	memcpy (m_CharRAM, Image + 0x0C00, 1024);
	memcpy (m_UserRAM, Image + 0x1C00, 1024);
	if (nOut > 0x2000)
	{
		memcpy (m_ExpRAM, Image + 0x2000, nOut - 0x2000);
	}

	// los registros, si el bloque del emulador tiene sentido (como MAME:
	// RAMTOP en un múltiplo de 16K)
	auto Word = [&] (unsigned nOffset) { return (u16) (Image[nOffset] | (Image[nOffset + 1] << 8)); };
	u16 nRAMTop = Word (ACE_SNA_RAMTOP);
	if ((nRAMTop & 0x3FFF) == 0)
	{
		const unsigned r = ACE_SNA_REGS;
		m_CPU.setRegAF (Word (r + 0x00));
		m_CPU.setRegBC (Word (r + 0x04));
		m_CPU.setRegDE (Word (r + 0x08));
		m_CPU.setRegHL (Word (r + 0x0C));
		m_CPU.setRegIX (Word (r + 0x10));
		m_CPU.setRegIY (Word (r + 0x14));
		u16 nSP = Word (r + 0x18);
		m_CPU.setRegPC (Word (r + 0x1C));
		m_CPU.setRegAFx (Word (r + 0x20));
		m_CPU.setRegBCx (Word (r + 0x24));
		m_CPU.setRegDEx (Word (r + 0x28));
		m_CPU.setRegHLx (Word (r + 0x2C));
		m_CPU.setIM ((Z80::IntMode) (Image[r + 0x30] & 3));
		m_CPU.setIFF1 (Image[r + 0x34] & 1);
		m_CPU.setIFF2 (Image[r + 0x38] & 1);
		m_CPU.setRegI (Image[r + 0x3C]);
		m_CPU.setRegR (Image[r + 0x40]);
		// la pila, si está en la RAM (algunos traen basura: como MiSTer,
		// arriba del todo)
		if (nSP < 0x3C00 || nSP > nTop)
		{
			nSP = (u16) (0x4000 + m_nExpansionKB * 1024 - 2);
		}
		m_CPU.setRegSP (nSP);
	}
	return 0;
}

unsigned CJupiterAce::SaveState (unsigned nFormat, u8 *pBuffer, unsigned nBufferSize)
{
	static u8 Image[0xE000];
	unsigned nTop = 0x4000 + m_nExpansionKB * 1024;		// (0x10000 con 48K)
	unsigned nLen = nTop - 0x2000;
	memset (Image, 0, 0x400);
	memcpy (Image + 0x0400, m_ScreenRAM, 1024);
	memcpy (Image + 0x0800, m_CharRAM, 1024);
	memcpy (Image + 0x0C00, m_CharRAM, 1024);
	for (unsigned i = 0; i < 4; i++)
	{
		memcpy (Image + 0x1000 + i * 1024, m_UserRAM, 1024);
	}
	if (m_nExpansionKB > 0)
	{
		memcpy (Image + 0x2000, m_ExpRAM, m_nExpansionKB * 1024);
	}
	auto Put = [&] (unsigned nOffset, u16 nValue) { Image[nOffset] = nValue & 0xFF; Image[nOffset + 1] = nValue >> 8; };
	Put (ACE_SNA_RAMTOP, (u16) nTop);
	Put (0x08C, 3);			// (lo que pone ACE32: cuadros que se saltan y por tic)
	Put (0x090, 3);
	const unsigned r = ACE_SNA_REGS;
	Put (r + 0x00, m_CPU.getRegAF ());
	Put (r + 0x04, m_CPU.getRegBC ());
	Put (r + 0x08, m_CPU.getRegDE ());
	Put (r + 0x0C, m_CPU.getRegHL ());
	Put (r + 0x10, m_CPU.getRegIX ());
	Put (r + 0x14, m_CPU.getRegIY ());
	Put (r + 0x18, m_CPU.getRegSP ());
	Put (r + 0x1C, m_CPU.getRegPC ());
	Put (r + 0x20, m_CPU.getRegAFx ());
	Put (r + 0x24, m_CPU.getRegBCx ());
	Put (r + 0x28, m_CPU.getRegDEx ());
	Put (r + 0x2C, m_CPU.getRegHLx ());
	Put (r + 0x30, (u16) m_CPU.getIM ());
	Put (r + 0x34, m_CPU.isIFF1 () ? 1 : 0);
	Put (r + 0x38, m_CPU.isIFF2 () ? 1 : 0);
	Put (r + 0x3C, m_CPU.getRegI ());
	Put (r + 0x40, m_CPU.getRegR ());

	// comprimido: las rachas de 3 o más (hasta 240) y cualquier ED, como ED n b
	unsigned n = 0;
	for (unsigned i = 0; i < nLen; )
	{
		u8 b = Image[i];
		unsigned nRun = 1;
		while (i + nRun < nLen && Image[i + nRun] == b && nRun < 240)
		{
			nRun++;
		}
		if (nRun >= 3 || b == 0xED)
		{
			if (n + 3 > nBufferSize)
			{
				return 0;
			}
			pBuffer[n++] = 0xED;
			pBuffer[n++] = (u8) nRun;
			pBuffer[n++] = b;
		}
		else
		{
			if (n + nRun > nBufferSize)
			{
				return 0;
			}
			for (unsigned k = 0; k < nRun; k++)
			{
				pBuffer[n++] = b;
			}
		}
		i += nRun;
	}
	if (n + 2 > nBufferSize)
	{
		return 0;
	}
	pBuffer[n++] = 0xED;
	pBuffer[n++] = 0x00;
	return n;
}

////////////////////////////////////////////////////////////////////////////////
// El depurador de la web

void CJupiterAce::DebugPoke (uint16_t nAddress, int nBank, uint8_t nValue)
{
	WriteMemory (nAddress, nValue);
}

// Por KB: la ROM, la pantalla y su eco, los caracteres (solo escritura) y su
// eco, la RAM y sus ecos, la ampliación y lo que no hay
unsigned CJupiterAce::DebugRegions (TDebugRegion *pRegions, unsigned nMax) const
{
	static const struct { u16 nFrom, nSize; const char *pKind; boolean bReadOnly, bScreen; } Fixed[] =
	{
		{0x0000, 0x2000, "arom",   TRUE,  FALSE},
		{0x2000, 0x0400, "ascrm",  FALSE, TRUE},
		{0x2400, 0x0400, "ascr",   FALSE, TRUE},
		{0x2800, 0x0400, "achrm",  FALSE, FALSE},
		{0x2C00, 0x0400, "achr",   FALSE, FALSE},
		{0x3000, 0x0C00, "aramm",  FALSE, FALSE},
		{0x3C00, 0x0400, "aram",   FALSE, FALSE},
	};
	unsigned n = 0;
	for (const auto &F : Fixed)
	{
		if (n < nMax)
		{
			pRegions[n++] = {F.nFrom, F.nSize, F.pKind, -1, F.bReadOnly, F.bScreen};
		}
	}
	unsigned nExp = m_nExpansionKB * 1024;
	for (unsigned a = 0x4000; a < 0x10000 && n < nMax; a += 0x4000)
	{
		unsigned nUsed = a - 0x4000 < nExp ? 0x4000 : 0;
		pRegions[n++] = {(uint16_t) a, 0x4000, nUsed ? "aexp" : "none", -1, !nUsed, FALSE};
	}
	return n;
}

unsigned CJupiterAce::DebugJSON (char *pBuffer, unsigned nSize) const
{
	unsigned n = 0;
	if (nSize > 0) pBuffer[0] = 0;
	DebugJSONAdd (pBuffer, nSize, &n, "\"nb\":0,\"ace\":1,");
	return n;
}

uint16_t CJupiterAce::DebugReg (unsigned nReg, void *pParam)
{
	const Z80 &CPU = ((CJupiterAce *) pParam)->m_CPU;
	switch (nReg)
	{
	case DebugRegA:		return CPU.getRegA ();
	case DebugRegF:		return CPU.getFlags ();
	case DebugRegB:		return CPU.getRegB ();
	case DebugRegC:		return CPU.getRegC ();
	case DebugRegD:		return CPU.getRegD ();
	case DebugRegE:		return CPU.getRegE ();
	case DebugRegH:		return CPU.getRegH ();
	case DebugRegL:		return CPU.getRegL ();
	case DebugRegAF:	return CPU.getRegAF ();
	case DebugRegBC:	return CPU.getRegBC ();
	case DebugRegDE:	return CPU.getRegDE ();
	case DebugRegHL:	return CPU.getRegHL ();
	case DebugRegIX:	return CPU.getRegIX ();
	case DebugRegIY:	return CPU.getRegIY ();
	case DebugRegSP:	return CPU.getRegSP ();
	case DebugRegPC:	return CPU.getRegPC ();
	case DebugRegI:		return CPU.getRegI ();
	case DebugRegR:		return CPU.getRegR ();
	default:		return 0;
	}
}

const char *CJupiterAce::DebugPortName (uint16_t nPort, unsigned nKind, uint8_t nValue, void *pParam)
{
	if (nPort & 1)
	{
		return "float";
	}
	return nKind & WATCH_IN ? "acein" : "aceout";
}
