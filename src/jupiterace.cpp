//
// jupiterace.cpp - El Jupiter Ace (ver jupiterace.h)
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "jupiterace.h"
#include "cpuinline.h"
#include "zxkeyboard.h"
#include "palette.h"
#include <string.h>
#include <stdio.h>

#define BEEPER_LEVEL		9000		// (como el ZX81)

// Los tiempos de la cinta (los de la ROM al grabar, medidos en t-states):
// el tono guía (8192 semiperiodos en la cabecera, 1024 en los datos), la
// sincronía, el 0 y el 1 (dos semiperiodos cada uno) y la marca del final
#define TAPE_PILOT		2011
#define TAPE_PILOT_HEADER	8192
#define TAPE_PILOT_DATA		1024
#define TAPE_SYNC1		601
#define TAPE_SYNC2		791
#define TAPE_BIT0		801
#define TAPE_BIT1		1591
#define TAPE_END		917
#define TAPE_GAP		(ACE_CLOCK * 3 / 2)	// entre bloque y bloque (1,5 s)

// Las rutinas de la cinta de la ROM: grabar y leer un bloque (HL, la
// dirección; DE, los bytes; C, el byte de tipo: 00 la cabecera, FF los
// datos; al leer, el acarreo: cargar o comparar)
#define ROM_SAVE_BYTES		0x1820
#define ROM_LOAD_BYTES		0x18A7
#define ROM_HEADER_NAME		0x2302		// el nombre que pide LOAD (10 letras)

// Sus ficheros: las cintas, los snapshots y los ZIP
static const TFileType AceFileTypes[] =
{
	{".tap", FileTapeAce},
	{".tzx", FileTapeAce},
	{".ace", FileSnapshot},
	{".ssn", FileSnapshot},		// (el del SAM Coupé: pasa a él)
	{".mgt", FileDisk},		// (los del SAM Coupé: pasa a él)
	{".sad", FileDisk},
	{".sbt", FileDisk},
	{".sdf", FileDisk},		// (no se admite: InsertDisk lo dice)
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
	m_nIntAck (0),
	m_nFrames (0),
	m_nResets (0),
	m_nRendered (0),
	m_bEar (TRUE),
	m_bMic (FALSE),
	m_bSpeaker (FALSE),
	m_SoundSource (SoundSpeaker),
	m_pFiles (0),
	m_bSaveTrap (TRUE),
	m_bRealLoad (FALSE),
	m_bTraps (FALSE),
	m_nTapeSize (0),
	m_nBlocks (0),
	m_nBlock (0),
	m_bPlaying (FALSE),
	m_bLevel (TRUE),
	m_nEdgeAt (0),
	m_Phase (PhaseGap),
	m_nPilot (0),
	m_nByte (0),
	m_nBit (0),
	m_bHeaderSaved (FALSE),
	m_bSaveAlsoSD (FALSE),
	m_nOutLastEdge (0),
	m_nOutPilot (0),
	m_nOutState (0),
	m_nOutHalf (0),
	m_nOutBits (0),
	m_nOutByte (0),
	m_nOutBytes (0)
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
	// las trampas de la cinta: z80cpp avisa (breakpoint) solo en ellas
	m_CPU.setBreakpointAddress (ROM_LOAD_BYTES, true);
	m_CPU.setBreakpointAddress (ROM_SAVE_BYTES, true);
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
	// las trampas, solo con la ROM de siempre (sus dos rutinas, donde van)
	static const u8 Save[] = {0xFD, 0xE5, 0xE5, 0xFD, 0xE1, 0x21, 0x92, 0x18};
	static const u8 Load[] = {0xF3, 0xFD, 0xE5, 0xE5, 0xFD, 0xE1, 0x21, 0x92, 0x18};
	m_bTraps =    memcmp (m_ROM + ROM_SAVE_BYTES, Save, sizeof Save) == 0
		   && memcmp (m_ROM + ROM_LOAD_BYTES, Load, sizeof Load) == 0;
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

// Lo que lee la CPU (FF donde no hay nada, como la ampliación que falta). La
// RAM de caracteres, «de solo escritura», se lee a medias: al leerla, su
// dirección (A0-A9 de la CPU) llega también por el bus de la pantalla, cuyos
// datos D0-D6 son las líneas A3-A9 de esa RAM, y se juntan en el bus de la
// CPU por las resistencias de 1K: los bits 0-6, con OR esas líneas (como
// los demás bits a medias del Ace, que su Z80 lee como 1); el 7 sale bien
CPU_INLINE u8 CJupiterAce::Read (u16 nAddress) const
{
	switch (nAddress >> 12)
	{
	case 0: case 1:
		return m_ROM[nAddress];

	case 2:
		return nAddress & 0x0800 ? (u8) (m_CharRAM[nAddress & 0x3FF] | ((nAddress >> 3) & 0x7F))
					 : m_ScreenRAM[nAddress & 0x3FF];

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
CPU_INLINE void CJupiterAce::Wait (uint16_t nAddress)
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
	m_bPlaying = FALSE;
	m_bHeaderSaved = FALSE;
	m_nOutBytes = 0;
	m_nOutPilot = 0;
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

	// el SAVE de verdad: un bloque acaba cuando el MIC se queda quieto
	if (m_nOutBytes > 0 && Now () - m_nOutLastEdge > ACE_CLOCK / 10)
	{
		MicBlockEnd ();
	}
}

////////////////////////////////////////////////////////////////////////////////
// El Z80

CPU_INLINE uint8_t CJupiterAce::fetchOpcode (uint16_t address)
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

CPU_INLINE uint8_t CJupiterAce::peek8 (uint16_t address)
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
		if (m_SoundSource != SoundMic)
		{
			UpdateSound ();
		}
	}
}

void CJupiterAce::SetSoundSource (TSoundSource Source)
{
	m_SoundSource = Source;
	UpdateSound ();
}

// Lo que se oye: el altavoz, el MIC o los dos (sumados)
void CJupiterAce::UpdateSound (void)
{
	int nLevel = 0;
	if (m_SoundSource != SoundMic && m_bSpeaker)
	{
		nLevel += BEEPER_LEVEL;
	}
	if (m_SoundSource != SoundSpeaker && m_bMic)
	{
		nLevel += BEEPER_LEVEL;
	}
	m_Audio.AdvanceTo (m_nTstates);
	m_Audio.SetBeeper (nLevel);
}

// Los puertos pares: el teclado y la cinta; el altavoz, a 0
uint8_t CJupiterAce::inPort (uint16_t port)
{
	m_nTstates += 4;
	u8 nValue = 0xFF;
	if (!(port & 1))
	{
		boolean bEar = m_bPlaying ? TapeLevel () : m_bEar;
		nValue = 0xC0 | (bEar ? 0x20 : 0) | AceKeys (m_pKeyboard, port >> 8);
		if (m_bPlaying && m_Audio.GetTapeSound ())
		{
			m_Audio.AdvanceTo (m_nTstates);		// (la carga se oye)
			m_Audio.SetBeeper (bEar ? BEEPER_LEVEL : 0);
			m_bSpeaker = bEar;
		}
		else
		{
			Speaker (FALSE);
		}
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
		boolean bMic = (value & 0x08) != 0;
		if (bMic != m_bMic)
		{
			m_bMic = bMic;
			if (!m_bSaveTrap && m_bSaveAlsoSD && m_pFiles != 0)
			{
				MicEdge ();
			}
			if (m_SoundSource != SoundSpeaker)
			{
				UpdateSound ();
			}
		}
		Speaker (TRUE);
	}
}

CPU_INLINE void CJupiterAce::addressOnBus (uint16_t address, int32_t wstates)
{
	m_nTstates += wstates;
}

void CJupiterAce::interruptHandlingTime (int32_t wstates)
{
	m_nIntAck = m_nTstates;		// (la INT; z80cpp no lo llama con la NMI en el Ace)
	m_nTstates += wstates;
}

// El byte del bus al atender la INT en modo 2 (Valkyr). Nadie lo pone: las
// dos RAM de vídeo están siempre activas cuando la CPU no las usa y llegan
// a su bus por resistencias de 1K. La de la pantalla da el código que está
// leyendo el vídeo (la fila 31 durante la INT: 23E0-23FF) y la de los
// caracteres, la línea de su dibujo; donde no coinciden, el bus queda a
// medias y el Z80 de los Ace lo lee como 1: los dos, con OR. El vídeo lee
// la columna con los bits 3 a 7 del contador horizontal (dos píxeles por
// t-state, también en el borde) y la fila y la línea con el de líneas.
// El Z80 lo lee al subir el reloj en el 5.º t-state del ciclo de la INT
// (T1, T2, dos de espera, T3). Casi siempre es 20h: la ROM deja la fila 31 (el
// PAD) llena de espacios al usar LOAD, y el dibujo del espacio es 0
uint8_t CJupiterAce::interruptVector (void)
{
	int t = m_nIntAck + 4;
	unsigned nLine = (unsigned) (t / ACE_LINE_TSTATES) % ACE_LINES;
	unsigned nCol = ((unsigned) (t % ACE_LINE_TSTATES) >> 2) & 31;
	u8 nCode = m_ScreenRAM[((nLine >> 3) & 31) * 32 + nCol];
	return nCode | m_CharRAM[((nCode & 0x7F) << 3) | (nLine & 7)];
}

CPU_INLINE bool CJupiterAce::isActiveINT (void)
{
	return m_nTstates >= ACE_INT_START && m_nTstates < ACE_INT_END;
}

// Las trampas de la cinta, al ir a ejecutar las rutinas de la ROM
uint8_t CJupiterAce::breakpoint (uint16_t address, uint8_t opcode)
{
	if (!m_bTraps || (address != ROM_LOAD_BYTES && address != ROM_SAVE_BYTES))
	{
		return opcode;
	}
	if (address == ROM_SAVE_BYTES)
	{
		if (!m_bSaveTrap || m_pFiles == 0)
		{
			return opcode;
		}
		TrapSave ();
		return Return (TRUE);
	}

	u16 nPC = m_CPU.getRegPC ();
	TrapLoad ();
	return m_CPU.getRegPC () != nPC ? Read (m_CPU.getRegPC ()) : opcode;
}

// Como si la rutina acabara: el acarreo (bien o mal), las interrupciones
// puestas y vuelta a quien la llamó. Lo que hay que ejecutar ahí
uint8_t CJupiterAce::Return (boolean bCarry)
{
	u8 nFlags = m_CPU.getFlags ();
	m_CPU.setFlags (bCarry ? nFlags | 0x01 : nFlags & ~0x01);
	m_CPU.setIFF1 (true);
	m_CPU.setIFF2 (true);
	u16 nSP = m_CPU.getRegSP ();
	u16 nRet = Read (nSP) | (Read (nSP + 1) << 8);
	m_CPU.setRegSP (nSP + 2);
	m_CPU.setRegPC (nRet);
	return Read (nRet);
}

////////////////////////////////////////////////////////////////////////////////
// La cinta

boolean CJupiterAce::IsAceTap (const u8 *pData, unsigned nSize)
{
	if (nSize < 28 || pData[0] != 0x1A || pData[1] != 0x00 || (pData[2] != 0x00 && pData[2] != 0x20))
	{
		return FALSE;
	}
	u8 nSum = 0;
	for (unsigned i = 2; i < 28; i++)
	{
		nSum ^= pData[i];
	}
	if (nSum != 0)
	{
		return FALSE;
	}
	unsigned n = 0;
	while (n + 2 <= nSize)
	{
		unsigned nLen = pData[n] | (pData[n + 1] << 8);
		if (nLen == 0)
		{
			return FALSE;
		}
		n += 2 + nLen;
	}
	return n == nSize;
}

// Un .tap del Ace con el formato del Spectrum: cada bloque con el byte de
// tipo que sale por la cinta delante (00 la cabecera, FF sus datos), como el
// que da tools/jtap2sptap.py o un programa del Spectrum que lea el audio. La
// cabecera, 27 bytes (la del Spectrum tiene 19). Pasa al del Ace en pOut
// (sin ese byte; si la suma lo incluía, como en el Spectrum, se quita) o
// devuelve 0 si no lo es
unsigned CJupiterAce::SpectrumTapToAce (const u8 *pData, unsigned nSize, u8 *pOut, unsigned nOutSize)
{
	if (nSize < 29 || pData[0] != 27 || pData[1] != 0 || pData[2] != 0x00 || (pData[3] != 0x00 && pData[3] != 0x20))
	{
		return 0;
	}
	unsigned n = 0, nOut = 0;
	while (n + 2 <= nSize)
	{
		unsigned nLen = pData[n] | (pData[n + 1] << 8);
		u8 nFlag = n + 2 < nSize ? pData[n + 2] : 0x01;
		if (nLen < 2 || n + 2 + nLen > nSize || (nFlag != 0x00 && nFlag != 0xFF) || nOut + 1 + nLen > nOutSize)
		{
			return 0;
		}
		const u8 *p = pData + n + 3;
		unsigned nBlock = nLen - 1;
		pOut[nOut] = (u8) (nBlock & 0xFF);
		pOut[nOut + 1] = (u8) (nBlock >> 8);
		memcpy (pOut + nOut + 2, p, nBlock);
		u8 nSum = 0;
		for (unsigned i = 0; i < nBlock; i++)
		{
			nSum ^= p[i];
		}
		if (nSum != 0 && (nSum ^ nFlag) == 0)
		{
			pOut[nOut + 2 + nBlock - 1] ^= nFlag;	// (la suma con el byte de tipo)
		}
		nOut += 2 + nBlock;
		n += 2 + nLen;
	}
	return n == nSize ? nOut : 0;
}

// Los bloques de la cinta, como en un .tap del Ace: los de un .tzx y los de
// un .tap con el formato del Spectrum, pasados (en un búfer propio)
const u8 *CJupiterAce::TapeBlocks (const u8 *pData, unsigned *pSize)
{
	static u8 Tap[0x20000], Ace[0x20000];
	unsigned n = TZXToTap (pData, *pSize, Tap, sizeof Tap);
	if (n > 0)
	{
		pData = Tap;			// (un .tzx: sus bloques)
		*pSize = n;
	}
	n = SpectrumTapToAce (pData, *pSize, Ace, sizeof Ace);
	if (n > 0)
	{
		pData = Ace;
		*pSize = n;
	}
	return pData;
}

// Un .tap o un .tzx del Ace (también con el formato del Spectrum)
boolean CJupiterAce::IsAceTape (const u8 *pData, unsigned nSize)
{
	pData = TapeBlocks (pData, &nSize);
	return IsAceTap (pData, nSize);
}

boolean CJupiterAce::InsertTape (const u8 *pData, unsigned nSize)
{
	pData = TapeBlocks (pData, &nSize);
	EjectTape ();
	if (nSize > sizeof m_Tape)
	{
		return FALSE;
	}
	unsigned n = 0, nBlocks = 0;
	boolean bAfterHeader = FALSE;
	while (n + 2 <= nSize && nBlocks < MaxBlocks)
	{
		unsigned nLen = pData[n] | (pData[n + 1] << 8);
		if (nLen == 0 || n + 2 + nLen > nSize)
		{
			break;
		}
		// el byte de tipo, que no va en el .tap: la cabecera (26 con la
		// suma, 00) y, tras ella, sus datos (FF)
		u8 nFlag = nLen == 26 && !bAfterHeader ? 0x00 : 0xFF;
		bAfterHeader = nFlag == 0x00;
		m_Blocks[nBlocks].nOffset = n + 2;
		m_Blocks[nBlocks].nLength = nLen;
		m_Blocks[nBlocks].nFlag = nFlag;
		nBlocks++;
		n += 2 + nLen;
	}
	if (nBlocks == 0)
	{
		return FALSE;
	}
	memcpy (m_Tape, pData, n);
	m_nTapeSize = n;
	m_nBlocks = nBlocks;
	m_nBlock = 0;
	return TRUE;
}

boolean CJupiterAce::GetFirstHeader (u8 *pType, char *pName, unsigned nSize) const
{
	if (m_nBlocks == 0 || m_Blocks[0].nFlag != 0x00 || m_Blocks[0].nLength != 26 || nSize < 11)
	{
		return FALSE;
	}
	const u8 *p = m_Tape + m_Blocks[0].nOffset;
	*pType = p[0];
	unsigned n = 0;
	for (unsigned i = 1; i <= 10; i++)
	{
		pName[n++] = (char) (p[i] & 0x7F);
	}
	while (n > 0 && pName[n - 1] == ' ')
	{
		n--;
	}
	pName[n] = '\0';
	return n > 0;
}

void CJupiterAce::EjectTape (void)
{
	m_nTapeSize = 0;
	m_nBlocks = 0;
	m_nBlock = 0;
	m_bPlaying = FALSE;
}

// La lectura de un bloque (en 18A7: HL, DE, C y el acarreo). Sin cinta, si
// se busca una cabecera con nombre, nombre.tap de la SD. Al instante, el
// bloque siguiente va a la memoria (o se compara) y la rutina vuelve como
// lo haría ella; si no quedan, la ROM sigue y espera (se puede parar con
// BREAK). Carga real: la cinta se pone a andar
void CJupiterAce::TrapLoad (void)
{
	u16 nAddress = m_CPU.getRegHL ();
	u16 nLength = m_CPU.getRegDE ();
	u8 nFlag = m_CPU.getRegC ();
	boolean bLoad = (m_CPU.getFlags () & 0x01) != 0;

	if (m_nBlocks == 0 && m_pFiles != 0 && nFlag == 0x00 && nLength == 25)
	{
		char Name[16];
		unsigned n = 0;
		for (unsigned i = 0; i < 10; i++)
		{
			u8 c = Read (ROM_HEADER_NAME + i) & 0x7F;
			Name[n++] = c >= 0x20 && c < 0x7F && c != '/' && c != '\\' ? (char) c : '_';
		}
		while (n > 0 && Name[n - 1] == ' ')
		{
			n--;
		}
		if (n > 0)
		{
			strcpy (Name + n, ".tap");
			static u8 Buffer[0x20000];
			int nSize = m_pFiles->Load (Name, Buffer, sizeof Buffer);
			if (nSize > 0)
			{
				InsertTape (Buffer, (unsigned) nSize);
			}
		}
	}

	if (m_bRealLoad)
	{
		if (!m_bPlaying && m_nBlock < m_nBlocks)
		{
			StartPlaying ();
		}
		return;
	}
	if (m_nBlock >= m_nBlocks)
	{
		return;				// (sin cinta: la ROM, esperando)
	}

	const TBlock &B = m_Blocks[m_nBlock++];
	const u8 *pBlock = m_Tape + B.nOffset;
	boolean bOK = B.nFlag == nFlag && B.nLength == (unsigned) nLength + 1;
	if (B.nFlag == nFlag)
	{
		u8 nSum = 0;
		for (unsigned i = 0; i < B.nLength; i++)
		{
			nSum ^= pBlock[i];
		}
		bOK = bOK && nSum == 0;
		unsigned nCount = B.nLength - 1 < nLength ? B.nLength - 1 : nLength;
		for (unsigned i = 0; i < nCount; i++)
		{
			u16 a = (u16) (nAddress + i);
			if (bLoad)
			{
				WriteMemory (a, pBlock[i]);
			}
			else if (Read (a) != pBlock[i] && (a & 0xF800) != 0x2800)	// (los caracteres no se leen bien)
			{
				bOK = FALSE;
			}
		}
	}
	m_CPU.setRegDE (0);
	Return (bOK);
}

// SAVE y BSAVE a la SD (la trampa en 1820): el bloque que pide la ROM
void CJupiterAce::TrapSave (void)
{
	static u8 Data[0x10000];
	u16 nAddress = m_CPU.getRegHL ();
	u16 nLength = m_CPU.getRegDE ();
	for (unsigned i = 0; i < nLength; i++)
	{
		u16 a = (u16) (nAddress + i);
		Data[i] = (a & 0xF800) == 0x2800 ? m_CharRAM[a & 0x3FF] : Read (a);	// (los caracteres, de su RAM)
	}
	SaveBlock (m_CPU.getRegC (), Data, nLength);
}

// Un bloque grabado: la cabecera espera a sus datos; con ellos, todo va a
// nombre.tap (el nombre de la cabecera; sin cabecera, ace.tap)
void CJupiterAce::SaveBlock (u8 nFlag, const u8 *pData, unsigned nLength)
{
	if (nFlag == 0x00 && nLength == sizeof m_SavedHeader)
	{
		memcpy (m_SavedHeader, pData, sizeof m_SavedHeader);
		m_bHeaderSaved = TRUE;
		return;
	}

	static u8 File[0x10000 + 64];
	unsigned n = 0;
	char Name[16] = "ace";
	if (m_bHeaderSaved)
	{
		File[n++] = 26;
		File[n++] = 0;
		u8 nSum = 0;
		for (unsigned i = 0; i < sizeof m_SavedHeader; i++)
		{
			nSum ^= File[n++] = m_SavedHeader[i];
		}
		File[n++] = nSum;
		unsigned k = 0;
		for (unsigned i = 1; i <= 10; i++)
		{
			u8 c = m_SavedHeader[i] & 0x7F;
			Name[k++] = c >= 0x20 && c < 0x7F && c != '/' && c != '\\' ? (char) c : '_';
		}
		while (k > 0 && Name[k - 1] == ' ')
		{
			k--;
		}
		Name[k] = '\0';
		if (k == 0)
		{
			strcpy (Name, "ace");
		}
	}
	m_bHeaderSaved = FALSE;
	if (nLength > 0xFFFE)
	{
		return;
	}
	unsigned nBlock = nLength + 1;
	File[n++] = nBlock & 0xFF;
	File[n++] = nBlock >> 8;
	u8 nSum = 0;
	for (unsigned i = 0; i < nLength; i++)
	{
		nSum ^= File[n++] = pData[i];
	}
	File[n++] = nSum;
	strcat (Name, ".tap");
	m_pFiles->Save (Name, File, n);
}

// El SAVE de verdad, escuchado: cada flanco del MIC, con su semiperiodo (el
// tono de unos 2011 t-states, la sincronía de 601 y 791, y cada bit dos de
// 801 o de 1591; ver los tiempos de arriba)
void CJupiterAce::MicEdge (void)
{
	u64 nNow = Now ();
	u64 nHalf = nNow - m_nOutLastEdge;
	m_nOutLastEdge = nNow;
	if (nHalf > 3000)			// (silencio: empieza otra cosa)
	{
		if (m_nOutBytes > 0)
		{
			MicBlockEnd ();
		}
		m_nOutPilot = 0;
		m_nOutState = 0;
		return;
	}

	switch (m_nOutState)
	{
	case 0:					// el tono, hasta la sincronía
		if (nHalf > 1800)
		{
			m_nOutPilot++;
		}
		else if (nHalf < 700 && m_nOutPilot >= 256)
		{
			m_nOutState = 1;
		}
		else
		{
			m_nOutPilot = 0;
		}
		break;

	case 1:					// la segunda mitad de la sincronía
		m_nOutState = nHalf < 1000 ? 2 : 0;
		m_nOutPilot = 0;
		m_nOutHalf = 0;
		m_nOutBits = 0;
		m_nOutBytes = 0;
		break;

	case 2:					// los bits: dos semiperiodos cada uno
		if (m_nOutHalf == 0)
		{
			m_nOutHalf = (unsigned) nHalf;
			break;
		}
		m_nOutByte = (u8) ((m_nOutByte << 1) | (m_nOutHalf + nHalf > TAPE_BIT0 + TAPE_BIT1 ? 1 : 0));
		m_nOutHalf = 0;
		if (++m_nOutBits == 8)
		{
			m_nOutBits = 0;
			if (m_nOutBytes < sizeof m_OutBlock)
			{
				m_OutBlock[m_nOutBytes++] = m_nOutByte;
			}
		}
		break;
	}
}

// Fin de un bloque escuchado: el tipo, los datos y la suma (si está bien)
void CJupiterAce::MicBlockEnd (void)
{
	unsigned n = m_nOutBytes;
	m_nOutBytes = 0;
	m_nOutState = 0;
	m_nOutPilot = 0;
	if (n < 2)
	{
		return;
	}
	u8 nSum = 0;
	for (unsigned i = 1; i < n; i++)
	{
		nSum ^= m_OutBlock[i];
	}
	if (nSum != 0)
	{
		return;				// (mal oído: no se guarda)
	}
	SaveBlock (m_OutBlock[0], m_OutBlock + 1, n - 2);
}

// F2: la cinta en marcha o parada (en la carga real)
void CJupiterAce::TapePlayStop (void)
{
	if (m_bPlaying)
	{
		m_bPlaying = FALSE;
	}
	else if (m_nBlock < m_nBlocks)
	{
		StartPlaying ();
	}
}

// Un .tzx: sus bloques de datos (0x10, normal; 0x11, turbo; 0x14, solo los
// datos), con el byte de tipo delante, como trozos de un .tap del Ace (sin
// él). Los demás bloques se saltan; uno que no se conoce, acaba
unsigned CJupiterAce::TZXToTap (const u8 *pTZX, unsigned nSize, u8 *pOut, unsigned nMax)
{
	if (nSize < 10 || memcmp (pTZX, "ZXTape!\x1A", 8) != 0)
	{
		return 0;
	}
	auto U16 = [&] (unsigned i) { return (unsigned) (pTZX[i] | (pTZX[i + 1] << 8)); };
	auto U24 = [&] (unsigned i) { return (unsigned) (pTZX[i] | (pTZX[i + 1] << 8) | (pTZX[i + 2] << 16)); };
	auto U32 = [&] (unsigned i) { return U24 (i) | ((unsigned) pTZX[i + 3] << 24); };
	unsigned i = 10, n = 0;
	while (i < nSize)
	{
		u8 nID = pTZX[i++];
		unsigned nData = 0, nLength = 0, nSkip = 0;
		boolean bData = FALSE;
		if (i + 4 > nSize && nID != 0x22 && nID != 0x25 && nID != 0x27)
		{
			break;
		}
		switch (nID)
		{
		case 0x10: nLength = U16 (i + 2); nData = i + 4; bData = TRUE; break;
		case 0x11: if (i + 0x12 > nSize) return 0; nLength = U24 (i + 0x0F); nData = i + 0x12; bData = TRUE; break;
		case 0x14: if (i + 0x0A > nSize) return 0; nLength = U24 (i + 0x07); nData = i + 0x0A; bData = TRUE; break;
		case 0x12: nSkip = 4; break;
		case 0x13: nSkip = 1 + 2 * pTZX[i]; break;
		case 0x15: nSkip = 8 + U24 (i + 5); break;
		case 0x18: case 0x19: nSkip = 4 + U32 (i); break;
		case 0x20: case 0x23: case 0x24: nSkip = 2; break;
		case 0x21: case 0x30: nSkip = 1 + pTZX[i]; break;
		case 0x22: case 0x25: case 0x27: nSkip = 0; break;
		case 0x26: nSkip = 2 + 2 * U16 (i); break;
		case 0x28: case 0x32: nSkip = 2 + U16 (i); break;
		case 0x2A: nSkip = 4 + U32 (i); break;
		case 0x2B: nSkip = 4 + U32 (i); break;
		case 0x31: nSkip = 2 + pTZX[i + 1]; break;
		case 0x33: nSkip = 1 + 3 * pTZX[i]; break;
		case 0x35: nSkip = 20 + U32 (i + 16); break;
		case 0x5A: nSkip = 9; break;
		default: return n;
		}
		if (bData)
		{
			if (nData + nLength > nSize)
			{
				return 0;
			}
			if (nLength >= 2)
			{
				// (sin el byte de tipo: la longitud, los datos y la suma)
				unsigned nBlock = nLength - 1;
				if (n + 2 + nBlock > nMax)
				{
					return 0;
				}
				pOut[n++] = nBlock & 0xFF;
				pOut[n++] = (nBlock >> 8) & 0xFF;
				memcpy (pOut + n, pTZX + nData + 1, nBlock);
				n += nBlock;
			}
			i = nData + nLength;
		}
		else
		{
			i += nSkip;
		}
	}
	return n;
}

// Carga real: desde el bloque siguiente, con un poco de silencio delante
void CJupiterAce::StartPlaying (void)
{
	m_bPlaying = TRUE;
	m_Phase = PhaseGap;
	m_nEdgeAt = Now () + ACE_CLOCK / 10;
	m_nPilot = 0;
}

// Lo que hay en la entrada ahora: los flancos que ya han pasado
boolean CJupiterAce::TapeLevel (void)
{
	u64 nNow = Now ();
	while (m_bPlaying && nNow >= m_nEdgeAt)
	{
		if (m_Phase != PhaseGap)
		{
			m_bLevel = !m_bLevel;
		}
		unsigned nHalf = NextHalf ();
		if (nHalf == 0)
		{
			// fin del bloque: un silencio y el siguiente, o se para
			m_nBlock++;
			if (m_nBlock >= m_nBlocks)
			{
				m_bPlaying = FALSE;
				break;
			}
			m_Phase = PhaseGap;
			nHalf = TAPE_GAP;
		}
		m_nEdgeAt += nHalf;
	}
	return m_bLevel;
}

// El semiperiodo siguiente del bloque m_nBlock (tras el flanco de ahora)
unsigned CJupiterAce::NextHalf (void)
{
	const TBlock &B = m_Blocks[m_nBlock];
	switch (m_Phase)
	{
	case PhaseGap:
		m_Phase = PhasePilot;
		m_nPilot = B.nFlag == 0x00 ? TAPE_PILOT_HEADER : TAPE_PILOT_DATA;
		return TAPE_PILOT;

	case PhasePilot:
		if (--m_nPilot > 0)
		{
			return TAPE_PILOT;
		}
		m_Phase = PhaseSync1;
		return TAPE_SYNC1;

	case PhaseSync1:
		m_Phase = PhaseSync2;
		return TAPE_SYNC2;

	case PhaseSync2:
		m_Phase = PhaseData;
		m_nByte = 0;
		m_nBit = 0;
		break;

	case PhaseData:
		if (++m_nBit == 16)
		{
			m_nBit = 0;
			if (++m_nByte > B.nLength)
			{
				m_Phase = PhaseEnd;
				return TAPE_END;
			}
		}
		break;

	case PhaseEnd:
		return 0;
	}

	u8 nByte = m_nByte == 0 ? B.nFlag : m_Tape[B.nOffset + m_nByte - 1];
	return nByte & (0x80 >> (m_nBit >> 1)) ? TAPE_BIT1 : TAPE_BIT0;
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

// «ace» y la versión de los nombres (cambia al definir o borrar palabras:
// la página los vuelve a pedir)
unsigned CJupiterAce::DebugJSON (char *pBuffer, unsigned nSize) const
{
	unsigned n = 0;
	if (nSize > 0) pBuffer[0] = 0;
	u16 nCurrent = Read (0x3C31) | (Read (0x3C32) << 8);
	u16 nNewest = Read (nCurrent) | (Read (nCurrent + 1) << 8);
	DebugJSONAdd (pBuffer, nSize, &n, "\"nb\":0,\"ace\":1,\"alv\":%u,", nNewest * 4096U + DictionaryWalk (0, 0));
	return n;
}

unsigned CJupiterAce::DebugLabels (char *pBuffer, unsigned nSize)
{
	return DictionaryWalk (pBuffer, nSize);
}

// El diccionario, de la palabra más nueva del vocabulario de CURRENT (3C31)
// hacia atrás: cada una, su nombre (la última letra con el bit 7), la
// longitud de la palabra (2 bytes, solo en la RAM), el enlace a la anterior
// (2 bytes), la longitud del nombre (1 byte: la «dirección» de la palabra) y
// el campo de código. Devuelve cuántas (o los bytes escritos)
unsigned CJupiterAce::DictionaryWalk (char *pBuffer, unsigned nSize) const
{
	unsigned n = 0, nWords = 0, nSteps = 0;
	auto Put = [&] (const char *p)
	{
		while (*p != '\0' && pBuffer != 0 && n + 2 < nSize)
		{
			pBuffer[n++] = *p++;
		}
	};
	Put ("{");
	u16 nCurrent = Read (0x3C31) | (Read (0x3C32) << 8);
	unsigned nNLF = Read (nCurrent) | (Read (nCurrent + 1) << 8);
	while (nNLF >= 3)
	{
		// (las que no tienen nombre, como la del final de la ROM, solo
		// enlazan; las de la RAM llevan entre el nombre y el enlace la
		// longitud de la palabra, 2 bytes, y las de la ROM no)
		unsigned nLen = Read ((u16) nNLF) & 0x3F;
		unsigned nNameEnd = nNLF < ACE_ROM_SIZE ? nNLF - 3 : nNLF - 5;	// (su última letra)
		char Name[72];			// (en JSON: " y \ con su \)
		unsigned k = 0;
		boolean bOK = nLen > 0 && nLen <= 31 && nNLF >= nLen + 5;
		for (unsigned i = 0; bOK && i < nLen; i++)
		{
			u8 c = Read ((u16) (nNameEnd + 1 - nLen + i)) & 0x7F;
			if (c < 0x20 || c == 0x7F)
			{
				bOK = FALSE;
			}
			if (c == '"' || c == '\\')
			{
				Name[k++] = '\\';
			}
			Name[k++] = (char) c;
		}
		Name[bOK ? k : 0] = '\0';
		if (bOK)
		{
			nWords++;
		}
		if (bOK && pBuffer != 0)
		{
			char Item[96];
			unsigned nCFA = nNLF + 1;
			unsigned nCode = Read ((u16) nCFA) | (Read ((u16) (nCFA + 1)) << 8);
			snprintf (Item, sizeof Item, "%s\"%u\":\"%s\"", nWords > 1 ? "," : "", nCFA, Name);
			Put (Item);
			if (nCode == nCFA + 2 && nCFA < ACE_ROM_SIZE)	// (una de la ROM con su código: ahí también)
			{
				snprintf (Item, sizeof Item, ",\"%u\":\"%s\"", nCode, Name);
				Put (Item);
			}
		}
		nNLF = Read ((u16) (nNLF - 2)) | (Read ((u16) (nNLF - 1)) << 8);
		if (++nSteps > 2000)
		{
			break;			// (un enlace roto que da vueltas)
		}
	}
	Put ("}");
	if (pBuffer != 0 && n < nSize)
	{
		pBuffer[n] = '\0';
	}
	return pBuffer != 0 ? n : nWords;
}

uint16_t CJupiterAce::DebugReg (unsigned nReg, void *pParam)
{
	const Z80Regs &CPU = ((CJupiterAce *) pParam)->m_CPU;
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
