//
// zx81machine.cpp - El Sinclair ZX81 de verdad (ver zx81machine.h)
//
// La ULA y el televisor son los de picozx81 (z80.c, execZX81 y lo que usa:
// Ian Jordan, sobre sz81 de Russell Marks y EightyOne), pasados al z80cpp:
//
//  - Cada instrucción se le cuenta a la ULA entera al acabar (execDone),
//    como hace picozx81 tras z80_op; la HALT, en cada NOP que hace esperando
//    (en su lectura de instrucción); la INT y la NMI, al empezar la
//    instrucción siguiente.
//  - La NMI que pide la HSYNC (modo SLOW) se atiende al acabar la
//    instrucción en curso, con sus estados de espera.
//  - Lo que lee la CPU con el bit 6 a 0 por encima de 0x8000 es un NOP, y el
//    dibujo del carácter va a la imagen en la posición del haz.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "zx81machine.h"
#include "zxkeyboard.h"
#include "palette.h"
#include "i18n.h"
#include <string.h>

// La línea y las sincronías (picozx81)
#define HLEN			ZX81_LINE_TSTATES
#define HSYNC_START		16
#define HSYNC_END		32
#define MAX_JMP			8
#define HSCAN			(2 * HLEN)		// 414 píxeles por línea
#define HTOL			30
#define HSYNC_TOLERANCEMIN	(HSCAN - HTOL)
#define HSYNC_TOLERANCEMAX	(HSCAN + HTOL)
#define HSYNC_MINLEN		8
#define HSYNC_MAXLEN		32
#define VSYNC_MINLEN		170
#define VTOL			25
#define TSMAX			65000			// un cuadro sin sincronía: pantalla en negro

// El televisor del ZX80 (picozx81)
#define ZX80_HSYNC_DURATION	20
#define ZX80_HSYNC_ACCEPT	((3 * ZX80_HSYNC_DURATION) / 2)		// 30 t-states
#define ZX80_HSYNC_ACCEPT_POS	(HSCAN - ZX80_HSYNC_ACCEPT * 2)
#define ZX80_LINE_THRESHOLD	(HSCAN + ZX80_HSYNC_DURATION * 2 * 2)
#define PORT_ACTIVE_DURATION	3
#define SYNC_NONE		0
#define SYNC_H			1
#define SYNC_V			2

// Del haz a nuestra imagen. En picozx81 (640x480) el área de 320x240 empieza
// 42 píxeles tras la HSYNC y 32 líneas tras la VSYNC (8 a 60 Hz, que tiene
// los márgenes de arriba y abajo más pequeños); aquí va en (32, 32)
// (el ZX80, 6 píxeles más a la derecha, como en picozx81)
#define SCREEN_X(nRasterX)	((nRasterX) - (IsZX80 () ? 36 : 42) + 32)
#define SCREEN_Y(nRasterY)	((nRasterY) - (m_bNTSC ? 8 : 32) + 32)

static const TFileType ZX81FileTypes[] =
{
	{".zip", FileZip},
	{0, FileUnknown}
};

CZX81Machine::CZX81Machine (CZXKeyboard *pKeyboard)
:	m_pKeyboard (pKeyboard),
	m_CPU (this),
	m_bROM (FALSE),
	m_Board (BoardZX81),
	m_nRAMKB (16),
	m_bNTSC (FALSE),
	m_bExactSpeed (FALSE),
	m_nLines (ZX81_LINES_PAL),
	m_nVSyncTolMin (ZX81_LINES_PAL - VTOL),
	m_nVSyncTolMax (ZX81_LINES_PAL + VTOL),
	m_nResets (0),
	m_nFrames (0)
{
	memset (m_Memory, 0, sizeof m_Memory);
	m_pFront = new TPixel[SCREEN_WIDTH * SCREEN_HEIGHT];
	m_pBack = new TPixel[SCREEN_WIDTH * SCREEN_HEIGHT];
	m_nInk = RGB565 (0x000000);
	m_nPaper = RGB565 (0xFFFFFF);
	for (unsigned i = 0; i < SCREEN_WIDTH * SCREEN_HEIGHT; i++)
	{
		m_pFront[i] = m_pBack[i] = m_nInk;
	}

	m_Audio.Configure (GetClockFreq (), 0);		// sin sonido (de momento)
	m_CPU.setExecDone (true);
	SetupMemory ();
	Reset ();
}

CZX81Machine::~CZX81Machine (void)
{
	delete [] m_pFront;
	delete [] m_pBack;
}

void CZX81Machine::SetBoard (TZX8xBoard Board)
{
	m_Board = Board;
	Reset ();
}

// La de 4K del ZX80 se ve dos veces en los 8K (como en picozx81)
void CZX81Machine::SetROM (const u8 *pROM)
{
	if (m_Board == BoardZX80)
	{
		memcpy (m_Memory, pROM, ZX80_ROM_SIZE_4K);
		memcpy (m_Memory + ZX80_ROM_SIZE_4K, pROM, ZX80_ROM_SIZE_4K);
	}
	else
	{
		memcpy (m_Memory, pROM, ZX81_ROM_SIZE_8K);
	}
	m_bROM = TRUE;
	Reset ();
}

void CZX81Machine::SetNTSC (boolean bNTSC)
{
	m_bNTSC = bNTSC;
	m_nLines = bNTSC ? ZX81_LINES_NTSC : ZX81_LINES_PAL;
	m_nVSyncTolMin = m_nLines - VTOL;
	m_nVSyncTolMax = m_nLines + VTOL;
	m_Audio.Configure (GetClockFreq (), 0);
	Reset ();
}

void CZX81Machine::SetExactSpeed (boolean bExact)
{
	m_bExactSpeed = bExact;
	m_Audio.Configure (GetClockFreq (), 0);
}

void CZX81Machine::SetRAMSize (unsigned nKB)
{
	if (nKB != 1 && nKB != 2 && nKB != 3 && nKB != 4 && nKB != 16 && nKB != 32 && nKB != 48)
	{
		nKB = 16;
	}
	m_nRAMKB = nKB;
	SetupMemory ();
	Reset ();
}

// El mapa de memoria, de KB en KB (picozx81: set_mem_attribute_and_ptr):
// la ROM de 8K en 0x0000 y repetida en 0x2000; la RAM desde 0x4000, repetida
// hasta 0x7FFF si es de menos de 16K (con 3K, el último trozo repite el
// tercero); y 0x8000-0xFFFF como 0x0000-0x7FFF, salvo con 32K (RAM hasta
// 0xBFFF) o 48K (hasta 0xFFFF).
void CZX81Machine::SetupMemory (void)
{
	for (unsigned f = 0; f < 16; f++)
	{
		m_pPage[f] = m_pPage[32 + f] = m_Memory + 1024 * (f & 7);
		m_bWritable[f] = m_bWritable[32 + f] = FALSE;
	}

	unsigned nRAM = m_nRAMKB >= 16 ? 16 : m_nRAMKB == 3 ? 4 : m_nRAMKB;
	boolean bOdd = m_nRAMKB == 3;
	unsigned nCount = 0;
	for (unsigned f = 16; f < 32; f++)
	{
		m_pPage[f] = m_pPage[32 + f] = m_Memory + 1024 * (16 + ((bOdd && nCount == 3) ? 2 : nCount));
		m_bWritable[f] = m_bWritable[32 + f] = TRUE;
		if (++nCount >= nRAM)
		{
			nCount = 0;
		}
	}

	if (m_nRAMKB >= 32)
	{
		for (unsigned f = 32; f < (m_nRAMKB >= 48 ? 64U : 48U); f++)
		{
			m_pPage[f] = m_Memory + 1024 * f;
			m_bWritable[f] = TRUE;
		}
	}
}

const char *CZX81Machine::GetName (void) const
{
	return   m_Board == BoardZX80 ? "Sinclair ZX80"
	       : m_Board == BoardZX80ROM8K ? "Sinclair ZX80 (ROM 8K)" : "Sinclair ZX81";
}

const char *CZX81Machine::GetShortName (void) const
{
	return IsZX80 () ? "ZX80" : "ZX81";
}

CMachineInput *CZX81Machine::GetInput (void)
{
	return m_pKeyboard;
}

const TFileType *CZX81Machine::GetFileTypes (void) const
{
	return ZX81FileTypes;
}

const char *CZX81Machine::LoadState (const u8 *pData, unsigned nSize, const char *pFileName)
{
	return N_("Snapshots del ZX81: aún no");
}

const char *CZX81Machine::CanSaveState (void) const
{
	return N_("Snapshots del ZX81: aún no");
}

void CZX81Machine::WriteMemory (u16 nAddress, u8 nValue)
{
	if (m_bWritable[nAddress >> 10])
	{
		m_pPage[nAddress >> 10][nAddress & 0x3FF] = nValue;
	}
}

void CZX81Machine::Reset (void)
{
	m_CPU.reset ();
	m_nTstates = 0;
	m_nDone = 0;
	m_bIntAck = FALSE;
	m_bNMITaking = FALSE;
	m_bNMIRequest = FALSE;
	m_LastIO = LastNone;
	ResetULA ();
	m_Audio.Reset ();
	m_nResets++;
}

void CZX81Machine::ResetULA (void)
{
	m_bNMIGenerator = FALSE;
	m_bVSync = m_bHSync = FALSE;
	m_bSync = TRUE;
	m_nHSyncCounter = 0;
	m_nHSyncPending = 0;
	m_nRowCounter = 0;
	m_bRowCounterHold = FALSE;

	m_nRasterX = m_nRasterY = 0;
	m_nSyncLen = 0;
	m_bPrevSync = TRUE;
	m_nVSX = m_nVSY = 0;
	m_bVSyncFound = FALSE;
	m_bFrameNotSync = TRUE;

	m_nM1Cycles = 0;
	m_bFF1 = TRUE;
	m_bFF2 = m_bFF3 = m_bFF3Clear = m_bPrevFF3 = FALSE;
	m_nLineCarry = 0;
	m_nScanlineLen = 0;
	m_nSyncType = SYNC_NONE;
	m_nNoSyncLines = 0;
	m_nScanlineCounter = 0;
	m_nSRasterX = m_nSRasterY = 0;

	for (unsigned i = 0; i < SCREEN_WIDTH * SCREEN_HEIGHT; i++)
	{
		m_pBack[i] = m_nPaper;
	}
}

void CZX81Machine::RunFrame (void)
{
	const int nFrame = (int) GetFrameTstates ();
	m_Audio.SetFrameStart (m_nFrames * nFrame);
	while (m_nTstates < nFrame)
	{
		m_CPU.execute ();
	}
	m_Audio.EndFrame (nFrame);

	m_nTstates -= nFrame;
	m_nDone -= nFrame;
	m_nFrames++;
}

////////////////////////////////////////////////////////////////////////////////
// El Z80

uint8_t CZX81Machine::fetchOpcode (uint16_t address)
{
	if (m_bNMITaking)			// la lectura que hace la NMI al entrar
	{
		m_bNMITaking = FALSE;
		m_nTstates += 4;
		return 0;
	}

	m_nM1Cycles++;

	if (m_nDone != m_nTstates && !IsZX80 ())	// lo de la INT o la NMI de antes
	{
		if (m_bIntAck)
		{
			m_bIntAck = FALSE;
			m_nHSyncCounter = -2;	// la ULA se pone en hora con la INT
			m_nHSyncPending = 1;
		}
		Advance (m_nTstates - m_nDone, FALSE);
	}

	m_nTstates += 4;

	if (m_CPU.isHalted ())			// HALT: NOP tras NOP, sin imagen
	{
		if (IsZX80 ())
		{
			// (R sube al volver de aquí: la INT, con el de después)
			m_nM1Cycles = 0;
			ZX80Step (m_nTstates - m_nDone, 1, m_CPU.isIFF1 () && !m_CPU.isPendingEI () && IntActive (1));
			return 0;
		}
		Advance (m_nTstates - m_nDone, TRUE);
		TakeNMIRequest ();
		return 0;
	}

	// (como picozx81: por encima de 0xC000 se lee de 0x4000-0x7FFF)
	u8 nOpcode = m_pPage[(address < 0xC000 ? address : address & 0x7FFF) >> 10][address & 0x3FF];
	if (!(address & 0x8000) || (nOpcode & 0x40))
	{
		return nOpcode;
	}

	DrawChar (nOpcode);			// un carácter de la pantalla: la CPU ve un NOP
	return 0;
}

void CZX81Machine::DrawChar (u8 nOpcode)
{
	int x = SCREEN_X (m_nRasterX);
	int y = SCREEN_Y (m_nRasterY);
	if (x >= 0 && x <= SCREEN_WIDTH - 8 && y >= 0 && y < SCREEN_HEIGHT)
	{
		u8 nI = m_CPU.getRegI ();
		u8 nPattern = 0xFF;
		if (nI < 0x20)
		{
			u16 nAddr = ((nI & 0xFE) << 8) | ((nOpcode & 0x3F) << 3) | m_nRowCounter;
			nPattern = m_pPage[nAddr >> 10][nAddr & 0x3FF];
		}
		if (nOpcode & 0x80)
		{
			nPattern = ~nPattern;
		}
		TPixel *pPixel = m_pBack + y * SCREEN_WIDTH + x;
		for (unsigned i = 0; i < 8; i++, nPattern <<= 1)
		{
			pPixel[i] = (nPattern & 0x80) ? m_nInk : m_nPaper;
		}
	}
}

uint8_t CZX81Machine::peek8 (uint16_t address)
{
	m_nTstates += 3;
	return m_pPage[address >> 10][address & 0x3FF];
}

void CZX81Machine::poke8 (uint16_t address, uint8_t value)
{
	m_nTstates += 3;
	if (m_bWritable[address >> 10])
	{
		m_pPage[address >> 10][address & 0x3FF] = value;
	}
}

uint16_t CZX81Machine::peek16 (uint16_t address)
{
	u8 nLow = peek8 (address);
	return nLow | (peek8 (address + 1) << 8);
}

void CZX81Machine::poke16 (uint16_t address, RegisterPair word)
{
	poke8 (address, word.byte8.lo);
	poke8 (address + 1, word.byte8.hi);
}

// Puerto FE (cualquiera par): el teclado (bits 0-4), el puente de 50/60 Hz
// (bit 6: 1 a 50, 0 a 60) y la cinta (bit 7, sin señal: 0). Además empieza
// la VSYNC
uint8_t CZX81Machine::inPort (uint16_t port)
{
	m_nTstates += 4;
	if (port & 1)
	{
		return 0xFF;
	}

	m_LastIO = LastInFE;
	return (m_pKeyboard->ReadPort (port >> 8) & 0x1F) | (m_bNTSC ? 0x20 : 0x60);
}

// OUT FE enciende el generador de NMI y OUT FD lo apaga; cualquier OUT acaba
// la VSYNC
void CZX81Machine::outPort (uint16_t port, uint8_t value)
{
	m_nTstates += 4;
	switch (port & 0xFF)
	{
	case 0xFD:	m_LastIO = LastOutFD;	break;
	case 0xFE:	m_LastIO = LastOutFE;	break;
	default:	m_LastIO = LastOutFF;	break;
	}
}

void CZX81Machine::addressOnBus (uint16_t address, int32_t wstates)
{
	m_nTstates += wstates;
}

void CZX81Machine::interruptHandlingTime (int32_t wstates)
{
	m_nTstates += wstates;
	if (wstates == 7 && !IsZX80 ())	// la INT (la NMI pasa 1)
	{
		m_bIntAck = TRUE;
	}
}

// La INT, cuando el bit 6 de R pasa a 0 (picozx81: !((radjust - 1) & 0x40))
bool CZX81Machine::isActiveINT (void)
{
	return IntActive (0);
}

boolean CZX81Machine::IntActive (int nRAdd)
{
	return !(((m_CPU.getRegR () + nRAdd - 1) & 0x7F) & 0x40);
}

// Acaba una instrucción: lo que ha hecho con los puertos y su tiempo, a la ULA
void CZX81Machine::execDone (void)
{
	int nTstates = m_nTstates - m_nDone;

	if (IsZX80 ())
	{
		unsigned nM1 = m_nM1Cycles;
		m_nM1Cycles = 0;
		ZX80Step (nTstates, nM1, m_CPU.isIFF1 () && !m_CPU.isPendingEI () && isActiveINT ());
		return;
	}

	switch (m_LastIO)
	{
	case LastNone:
		break;

	case LastOutFD:
		m_bNMIGenerator = FALSE;
		AnyOut (nTstates);
		break;

	case LastOutFE:
		m_bNMIGenerator = TRUE;
		AnyOut (nTstates);
		break;

	case LastInFE:
		if (!m_bNMIGenerator && !m_bVSync)
		{
			m_bVSync = TRUE;
			VSyncRaise (nTstates);
		}
		break;

	case LastOutFF:
		AnyOut (nTstates);
		break;
	}
	m_LastIO = LastNone;

	Advance (nTstates, nTstates == 4);
	TakeNMIRequest ();
}

// La NMI que ha pedido la HSYNC, al acabar la instrucción: z80cpp la atiende
// en cuanto vuelve de aquí (su primer paso es una lectura de instrucción)
void CZX81Machine::TakeNMIRequest (void)
{
	if (m_bNMIRequest)
	{
		m_bNMIRequest = FALSE;
		m_CPU.triggerNMI ();
		m_bNMITaking = TRUE;
	}
}

////////////////////////////////////////////////////////////////////////////////
// La ULA: la HSYNC, el contador de línea y la NMI (picozx81: el final de
// execZX81). bFourStates: la instrucción era de 4 t-states (un NOP o la
// espera de la HALT), para los estados de espera de la NMI.
void CZX81Machine::Advance (int nTstates, boolean bFourStates)
{
	int nRemaining = nTstates;
	int ts = nTstates;
	int nSinceHStart = 0;

	while (nRemaining > 0)
	{
		int nInc = nRemaining > MAX_JMP ? MAX_JMP : nRemaining;
		nRemaining -= nInc;

		m_nHSyncCounter += nInc;
		m_nRasterX += nInc << 1;

		if (m_nHSyncCounter >= HLEN)
		{
			m_nHSyncCounter -= HLEN;
			m_nHSyncPending = 1;
		}

		// empieza la HSYNC, con la NMI si está encendido el generador
		if (m_nHSyncPending == 1 && m_nHSyncCounter >= HSYNC_START)
		{
			if (m_bNMIGenerator)
			{
				int nWait;
				if (bFourStates && ts == 4)
				{
					nWait = 14 + (3 - nRemaining - (m_nHSyncCounter - HSYNC_START));
				}
				else
				{
					nWait = 14;
				}
				nRemaining += nWait;
				ts += nWait;
				m_nTstates += nWait;

				m_bNMIRequest = TRUE;
			}

			m_bHSync = TRUE;
			nSinceHStart = m_nHSyncCounter - HSYNC_START + 1;

			if (m_bVSync || m_bRowCounterHold)
			{
				m_nRowCounter = 0;
				m_bRowCounterHold = FALSE;
			}
			else
			{
				m_nRowCounter = (m_nRowCounter + 1) & 7;
			}
			m_nHSyncPending = 2;
		}

		if (m_nHSyncPending == 2 && m_nHSyncCounter >= HSYNC_END)
		{
			m_bHSync = FALSE;
			m_nHSyncPending = 0;
		}

		m_bSync = !(m_bVSync || m_bHSync);
		CheckSync (nSinceHStart ? nSinceHStart : MAX_JMP);
		nSinceHStart = 0;
	}

	m_nDone = m_nTstates;
}

// El contador de línea es un 7493: con la VSYNC está a 0 y no cuenta.
// Cualquier OUT lo suelta (y acaba la VSYNC)
void CZX81Machine::AnyOut (int nTstates)
{
	if (m_bVSync)
	{
		m_bVSync = FALSE;
		// (valor elegido en picozx81 comparando con un ZX81 real)
		if (m_nHSyncCounter < HSYNC_START || m_nHSyncCounter >= 178)
		{
			m_bRowCounterHold = TRUE;
		}
		VSyncLower (nTstates);
		if (m_nSyncLen > HSYNC_MAXLEN && m_nRasterY < m_nVSyncTolMin)
		{
			m_bVSyncFound = FALSE;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////
// El televisor (picozx81: checksync, checkhsync, checkvsync, vsync_raise,
// vsync_lower y displayAndNewScreen)

void CZX81Machine::CheckSync (int nInc)
{
	if (!m_bSync)
	{
		if (m_bPrevSync)
		{
			m_nSyncLen = 0;
		}
		m_nSyncLen += nInc;
		CheckHSync (TRUE);
		CheckVSync (TRUE);
	}
	else if (!m_bPrevSync)
	{
		CheckHSync (FALSE);
		CheckVSync (FALSE);
	}
	m_bPrevSync = m_bSync;
}

void CZX81Machine::CheckHSync (boolean bTolerance)
{
	if (   (   !bTolerance && m_nSyncLen >= HSYNC_MINLEN && m_nSyncLen <= HSYNC_MAXLEN + MAX_JMP
		&& m_nRasterX >= HSYNC_TOLERANCEMIN)
	    || (bTolerance && m_nRasterX >= HSYNC_TOLERANCEMAX))
	{
		m_nRasterX = (m_nHSyncCounter - HSYNC_END) < MAX_JMP ? (m_nHSyncCounter - HSYNC_END) << 1 : 0;
		m_nRasterY++;
	}
}

void CZX81Machine::CheckVSync (boolean bTolerance)
{
	if (   (!bTolerance && m_nSyncLen >= VSYNC_MINLEN && m_nRasterY >= m_nVSyncTolMin)
	    || (bTolerance && m_nRasterY >= m_nVSyncTolMax))
	{
		if (m_nSyncLen > TSMAX)
		{
			// un cuadro entero sin sincronía: en negro
			BlankScreen ();
			m_nSyncLen = 0;
			m_bFrameNotSync = TRUE;
			m_bVSyncFound = FALSE;
		}
		else
		{
			NewScreen ();
			if (m_bVSyncFound)
			{
				m_bFrameNotSync = m_nRasterY >= m_nVSyncTolMax;
			}
			else
			{
				m_bFrameNotSync = TRUE;
				m_bVSyncFound = m_nRasterY < m_nVSyncTolMax;
			}
		}
		m_nRasterY = 0;
	}
}

// El cuadro hecho pasa a verse y se empieza otro en blanco
void CZX81Machine::NewScreen (void)
{
	TPixel *pDone = m_pBack;
	m_pBack = m_pFront;
	m_pFront = pDone;

	u32 nTwo = m_nPaper | ((u32) m_nPaper << 16);
	u32 *p = (u32 *) m_pBack;
	for (unsigned i = 0; i < SCREEN_WIDTH * SCREEN_HEIGHT / 2; i++)
	{
		p[i] = nTwo;
	}
}

void CZX81Machine::BlankScreen (void)
{
	for (unsigned i = 0; i < SCREEN_WIDTH * SCREEN_HEIGHT; i++)
	{
		m_pFront[i] = m_nInk;
	}
}

// Negro de (x0, y0) a (x1, y1) sin incluir, en el orden del haz, para la
// VSYNC. A 60 Hz,
// solo en las 240 líneas que vería el televisor: las de debajo (las que no
// tiene un cuadro de 262) quedan en blanco, como el borde
void CZX81Machine::FillBlack (int x0, int y0, int x1, int y1)
{
	const int nTVEnd = m_bNTSC ? 32 + 240 : SCREEN_HEIGHT;
	if (y0 >= nTVEnd)
	{
		return;
	}
	if (y1 >= nTVEnd)
	{
		y1 = nTVEnd;
		x1 = 0;
	}
	// y solo en las 320 columnas del televisor: las HSYNC del ZX80 caen a la
	// izquierda, donde no se ven
	int nStart = y0 * SCREEN_WIDTH + x0;
	int nEnd = y1 * SCREEN_WIDTH + x1;
	for (int i = nStart; i < nEnd; i++)
	{
		int x = i % SCREEN_WIDTH;
		if (x >= 32 && x < 32 + 320)
		{
			m_pBack[i] = m_nInk;
		}
	}
}

// Empieza la VSYNC: dónde está el haz (al acabar la instrucción)
void CZX81Machine::VSyncRaise (int nTstates)
{
	m_nVSX = SCREEN_X (m_nRasterX + (nTstates << 1));
	m_nVSY = SCREEN_Y (m_nRasterY);
	if (m_nVSX >= SCREEN_WIDTH)
	{
		m_nVSX = 0;
		m_nVSY++;
	}
	else if (m_nVSX < 0)
	{
		m_nVSX = 0;
	}
	if (m_nVSY < 0 || m_nVSY >= SCREEN_HEIGHT)
	{
		m_nVSX = m_nVSY = 0;
	}
}

// Acaba la VSYNC: de donde empezó hasta aquí, en negro
void CZX81Machine::VSyncLower (int nTstates)
{
	int nx = SCREEN_X (m_nRasterX + (nTstates << 1));
	int ny = SCREEN_Y (m_nRasterY);
	if (nx >= SCREEN_WIDTH)
	{
		nx = 0;
		ny++;
	}
	else if (nx < 0)
	{
		nx = 0;
	}
	if (ny < 0 || ny >= SCREEN_HEIGHT)
	{
		nx = ny = 0;
	}

	if (nx == m_nVSX && ny == m_nVSY)
	{
		return;
	}

	if (ny < m_nVSY || (ny == m_nVSY && nx < m_nVSX))
	{
		// da la vuelta: hasta el final y desde el principio
		FillBlack (m_nVSX, m_nVSY, 0, SCREEN_HEIGHT);
		if (nx == 0 && ny == 0)
		{
			return;
		}
		m_nVSX = m_nVSY = 0;
	}

	FillBlack (m_nVSX, m_nVSY, nx, ny);
}

////////////////////////////////////////////////////////////////////////////////
// El ZX80 (picozx81: execZX80). No tiene generador de NMI ni contador de
// HSYNC: la imagen sale de tres biestables que mueven las lecturas de
// instrucción (M1), la INT y los IN/OUT del puerto FE, y el televisor saca de
// ahí las líneas y los cuadros. Se llama al acabar cada instrucción (o cada
// NOP de la HALT) con sus t-states, sus lecturas M1 y si va a llegar la INT
// (z80cpp la atiende justo después: su tiempo, 13 o 19 t-states, se cuenta
// ya aquí, como hace picozx81).
void CZX81Machine::ZX80Step (int nTstates, unsigned nM1Cycles, boolean bInt)
{
	int ts = nTstates;
	int nIntTstates = 0;

	m_bPrevFF3 = m_bFF3;
	for (unsigned i = 0; i < nM1Cycles; i++)
	{
		if (m_bFF3Clear)
		{
			m_bFF3 = m_bFF2;
		}
		m_bFF2 = !m_bFF1;
	}

	if (!m_bFF3)
	{
		m_bFF1 = FALSE;
		if (m_bPrevFF3)
		{
			m_nRowCounter = (m_nRowCounter + 1) & 7;
		}
	}

	if (bInt)
	{
		nIntTstates = m_CPU.getIM () == Z80::IntMode::IM2 ? 19 : 13;
		ts += nIntTstates;
		if (m_bFF3Clear)
		{
			m_bFF3 = m_bFF2;
		}
		m_bFF2 = !m_bFF1;
		m_bFF1 = TRUE;
	}

	m_nRasterX += ts << 1;
	m_nScanlineLen += ts << 1;
	if (m_nRasterX >= HSCAN)
	{
		m_nRasterX -= HSCAN;
		m_nRasterY++;
	}

	switch (m_LastIO)
	{
	case LastOutFD:
	case LastOutFE:
	case LastOutFF:				// acaba la VSYNC
		m_bFF1 = FALSE;
		m_bFF2 = TRUE;
		m_bFF3Clear = TRUE;
		if (!m_bFF3)
		{
			m_nSyncLen += ts;
			if (m_nSyncLen > ZX80_HSYNC_ACCEPT)
			{
				m_bFF3 = TRUE;
			}
		}
		break;

	case LastInFE:				// empieza la VSYNC
		if (m_bFF3)
		{
			m_nSyncLen = PORT_ACTIVE_DURATION;
		}
		else
		{
			m_nSyncLen += ts;
		}
		m_bFF1 = TRUE;
		m_bFF3Clear = FALSE;
		m_bFF3 = FALSE;
		m_nRowCounter = 0;
		break;

	default:
		if (!m_bFF3)
		{
			m_nSyncLen += ts;
		}
		break;
	}
	m_LastIO = LastNone;

	if (m_bPrevFF3 != m_bFF3)
	{
		if (m_bFF3)
		{
			VSyncLower (0);
		}
		else
		{
			VSyncRaise (0);
		}
	}

	if (m_bFF3 && m_nSyncLen > 0)
	{
		// la línea está completa
		if (m_nSyncLen <= ZX80_HSYNC_ACCEPT)
		{
			m_nSyncType = SYNC_H;
			if (m_nScanlineLen >= ZX80_HSYNC_ACCEPT_POS)
			{
				m_nLineCarry = ts;
				m_nScanlineLen = HSCAN;
			}
		}
		else
		{
			int nOverhang = m_nScanlineLen - HSCAN;
			m_nSyncType = SYNC_V;
			if (nOverhang < 0)
			{
				if (m_nScanlineLen >= ZX80_HSYNC_ACCEPT_POS)
				{
					m_nLineCarry = 0;
				}
				else
				{
					m_nLineCarry = m_nScanlineLen > 1;
				}
				m_nScanlineLen = HSCAN;
			}
			else if (nOverhang > 0)
			{
				m_nLineCarry = nOverhang > 1;
				m_nScanlineLen = HSCAN;
			}
		}
	}

	// el final de una línea
	if (!(m_nScanlineLen < ZX80_LINE_THRESHOLD && m_nSyncType == SYNC_NONE))
	{
		if (m_nSyncType == SYNC_V)
		{
			// cuadros en sincronía tras la segunda VSYNC a su tiempo
			if (m_bVSyncFound)
			{
				m_bFrameNotSync = !(   m_nRasterY >= m_nVSyncTolMin && m_nRasterY < m_nVSyncTolMax
						    && m_nScanlineCounter >= m_nVSyncTolMin && m_nScanlineCounter < m_nVSyncTolMax);
				m_bVSyncFound = !m_bFrameNotSync;
			}
			else
			{
				m_bVSyncFound = m_nScanlineCounter >= m_nVSyncTolMin && m_nScanlineCounter < m_nVSyncTolMax;
			}
			m_nScanlineCounter = 0;

			if (!m_bVSyncFound)
			{
				m_nSyncType = SYNC_NONE;
				m_nSyncLen = 0;
			}
			m_nNoSyncLines = 0;
		}
		else
		{
			if (m_nSyncType == SYNC_H)
			{
				m_nScanlineCounter++;
			}

			if ((m_nSyncType == SYNC_NONE && m_bFF3) || m_nScanlineCounter >= m_nVSyncTolMax)
			{
				m_bFrameNotSync = TRUE;
				m_bVSyncFound = FALSE;
			}

			if (m_nSyncType == SYNC_NONE)
			{
				int nOverhang = m_nScanlineLen - HSCAN;
				if (nOverhang > 0)
				{
					m_nLineCarry = nOverhang >> 1;
					m_nScanlineLen = HSCAN;
				}
				m_nNoSyncLines++;
			}
			else
			{
				m_nNoSyncLines = 0;
			}
		}

		// la posición del televisor
		m_nSRasterX += m_nScanlineLen;
		if (m_nSRasterX >= HSCAN)
		{
			m_nSRasterX -= HSCAN;
			m_nSRasterY++;

			if (m_nSRasterY >= m_nVSyncTolMax)
			{
				m_nSRasterX = 0;
				m_nSyncType = SYNC_V;
				if (m_nSyncLen < HSYNC_MINLEN)
				{
					m_nSyncLen = HSYNC_MINLEN;
				}
			}
		}

		if (m_nSyncLen < HSYNC_MINLEN)
		{
			m_nSyncType = SYNC_NONE;
		}

		if (m_nSyncType != SYNC_NONE)
		{
			if (m_nSRasterX > HSYNC_TOLERANCEMAX)
			{
				m_nSRasterX = 0;
				m_nSRasterY++;
			}

			if (   (m_nSyncLen > VSYNC_MINLEN && m_nSRasterY > m_nVSyncTolMin)
			    || m_nSRasterY >= m_nVSyncTolMax)
			{
				if (m_nNoSyncLines >= m_nLines)
				{
					BlankScreen ();		// un cuadro entero sin sincronía
					m_nNoSyncLines -= m_nLines;
				}
				else
				{
					NewScreen ();
				}
				m_nSRasterX = 0;
				m_nSRasterY = 0;
			}
		}

		if (m_nSyncType != SYNC_NONE)
		{
			m_nSyncType = SYNC_NONE;
			m_nSyncLen = 0;
		}

		if (m_nLineCarry > 0)
		{
			m_nScanlineLen = m_nLineCarry << 1;
			m_nLineCarry = 0;
		}
		else
		{
			m_nScanlineLen = 0;
		}

		m_nRasterX = m_nSRasterX + m_nScanlineLen;
		m_nRasterY = m_nSRasterY;
	}

	m_nDone = m_nTstates + nIntTstates;	// (los de la INT llegan ahora)
}
