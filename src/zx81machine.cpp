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
#include "cpuinline.h"
#include "zxkeyboard.h"
#include "palette.h"
#include "i18n.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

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
#define TSMAX			65000			// un cuadro sin sincronía: pantalla en gris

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

// Sus programas (los .P del ZX81, los .O del ZX80, como los cargan picozx81
// y EightyOne) y los ZIP
static const TFileType ZX81FileTypes[] =
{
	{".p", FileProgramZX81},
	{".81", FileProgramZX81},
	{".p81", FileProgramZX81},
	{".o", FileProgramZX81},
	{".80", FileProgramZX81},
	{".tzx", FileProgramZX81},		// (las del ZX81: bloque 0x19)
	{".z81", FileSnapshot},			// (los snapshots de EightyOne)
	{".ace", FileSnapshot},			// (el del Jupiter Ace: pasa a él)
	{".ssn", FileSnapshot},			// (el del SAM Coupé: pasa a él)
	{".mgt", FileDisk},			// (los del SAM Coupé: pasa a él)
	{".sad", FileDisk},
	{".sbt", FileDisk},
	{".sdf", FileDisk},		// (no se admite: InsertDisk lo dice)
	{".zip", FileZip},
	{0, FileUnknown}
};

// Las trampas de LOAD y SAVE en la ROM (picozx81: common.h y rom8kPatches)
#define LOAD_TRAP_8K		0x0347		// con el nombre en DE (bit 15: LOAD "")
#define SAVE_TRAP_8K		0x02FC		// con el nombre en HL
#define LOAD_SAVE_RET_8K	0x0207
#define LOAD_TRAP_4K		0x0206
#define SAVE_TRAP_4K		0x01B6
#define LOAD_SAVE_RET_4K	0x0283

#define ERROR_D			12		// ERR_NR de «D» (como picozx81)

// Los caracteres del ZX81 (0-63) en ASCII, para los nombres (picozx81)
static const char ZX2ASCII[64] =
{
	' ', '_', '_', '_', '_', '_', '_', '_', '_', '_',
	'_', '\'', '#', '$', ':', '?', '(', ')', '>', '<',
	'=', '+', '-', '*', '/', ';', ',', '.', '0', '1',
	'2', '3', '4', '5', '6', '7', '8', '9', 'a', 'b',
	'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l',
	'm', 'n', 'o', 'p', 'q', 'r', 's', 't', 'u', 'v',
	'w', 'x', 'y', 'z'
};

static u8 s_Buffer[0x10000];		// lo que se carga o se graba

CZX81Machine::CZX81Machine (CZXKeyboard *pKeyboard)
:	m_pKeyboard (pKeyboard),
	m_pFiles (0),
	m_bSaveTrap (TRUE),
	m_bSaveAlsoSD (FALSE),
	m_bRealLoad (FALSE),
	m_bTapePlaying (FALSE),
	m_bTapeWaiting (FALSE),
	m_nTapeWaitName (0x8000),
	m_CPU (this),
	m_pDebug (0),
	m_pWatch (0),
	m_bFrameOpen (FALSE),
	m_nDebugFrames (0),
	m_bPrinter (FALSE),
	m_bChroma (FALSE),
	m_nChromaMode (0),
	m_nChromaBorder (15),
	m_nChromaBorderNew (15),
	m_SoundBoard (SoundNone),
	m_bTVSound (FALSE),
	m_bROM (FALSE),
	m_Board (BoardZX81),
	m_nRAMKB (16),
	m_bNTSC (FALSE),
	m_bExactSpeed (FALSE),
	m_nLines (ZX81_LINES_PAL),
	m_nVSyncTolMin (ZX81_LINES_PAL - VTOL),
	m_nVSyncTolMax (ZX81_LINES_PAL + VTOL),
	m_bVHoldAuto (FALSE),
	m_nVHoldCenter (ZX81_LINES_PAL),
	m_nVHoldCandidate (0),
	m_nVHoldCount (0),
	m_nVHoldClock (0),
	m_nVHoldLast (0),
	m_nResets (0),
	m_nFrames (0),
	m_WRXOption (WRXAuto),
	m_bLowRAMOption (FALSE),
	m_bM1NOTOption (FALSE),
	m_CharBoard (CharNone),
	m_bWRX (FALSE),
	m_bLowRAM (FALSE),
	m_bM1NOT (FALSE),
	m_bQSEnabled (FALSE)
{
	memset (m_Memory, 0, sizeof m_Memory);
	memset (m_QSRAM, 0, sizeof m_QSRAM);
	m_pFront = new TPixel[SCREEN_WIDTH * SCREEN_HEIGHT];
	m_pBack = new TPixel[SCREEN_WIDTH * SCREEN_HEIGHT];
	m_nInk = RGB565 (0x000000);
	m_nPaper = RGB565 (0xFFFFFF);
	for (unsigned i = 0; i < 16; i++)
	{
		m_ChromaColor[i] = RGB565 (SpectrumPaletteRGB[i]);
	}
	for (unsigned i = 0; i < SCREEN_WIDTH * SCREEN_HEIGHT; i++)
	{
		m_pFront[i] = m_pBack[i] = m_nInk;
	}

	m_AY.SetStereoMode (AYStereoMono);		// (las tarjetas eran mono)
	ConfigureAudio ();
	m_CPU.setExecDone (true);
	// las trampas de LOAD y SAVE: z80cpp avisa (breakpoint) solo en ellas
	m_CPU.setBreakpointAddress (LOAD_TRAP_4K, true);
	m_CPU.setBreakpointAddress (SAVE_TRAP_4K, true);
	m_CPU.setBreakpointAddress (LOAD_TRAP_8K, true);
	m_CPU.setBreakpointAddress (SAVE_TRAP_8K, true);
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
	m_Printer.SetFont (m_Board == BoardZX80 ? 0 : m_Memory + 0x1E00);	// (el texto, con la de 8K)
	Reset ();
}

// La retención vertical (ver zx81machine.h)
void CZX81Machine::SetVHoldAuto (boolean bAuto)
{
	m_bVHoldAuto = bAuto;
	m_nVHoldCount = 0;
	if (!bAuto)
	{
		VHoldCenter (m_nLines);
	}
}

void CZX81Machine::VHoldCenter (int nLines)
{
	m_nVHoldCenter = nLines;
	m_nVSyncTolMin = nLines - VTOL;
	m_nVSyncTolMax = nLines + VTOL;
}

// Una sincronía vertical tras nLines líneas (por el tiempo, no por las que
// ha contado el televisor). Con la automática: tres seguidas con el mismo
// periodo (±2 líneas) fuera del margen, de 40 a 62 Hz, lo centran en él;
// tres a su sitio (el de la placa ±25), lo devuelven
#define VHOLD_SAME		2
#define VHOLD_FRAMES		3
void CZX81Machine::VHoldObserve (int nLines)
{
	if (!m_bVHoldAuto)
	{
		return;
	}
	int nMin = m_nLines * 4 / 5, nMax = m_nLines * 5 / 4;	// (de 40 a 62 Hz)
	if (nLines < nMin || nLines > nMax)
	{
		m_nVHoldCount = 0;			// (una sincronía suelta o ninguna: el mando no se toca)
		return;
	}
	int nTarget = nLines >= m_nLines - VTOL && nLines <= m_nLines + VTOL ? m_nLines : nLines;
	if (nTarget == m_nVHoldCenter || (nTarget != m_nLines && nLines >= m_nVSyncTolMin && nLines <= m_nVSyncTolMax))
	{
		m_nVHoldCount = 0;			// ya engancha
		return;
	}
	if (m_nVHoldCount > 0 && nLines >= m_nVHoldCandidate - VHOLD_SAME && nLines <= m_nVHoldCandidate + VHOLD_SAME)
	{
		if (++m_nVHoldCount >= VHOLD_FRAMES)
		{
			VHoldCenter (nTarget);
			m_nVHoldCount = 0;
		}
	}
	else
	{
		m_nVHoldCandidate = nLines;
		m_nVHoldCount = 1;
	}
}

void CZX81Machine::SetNTSC (boolean bNTSC)
{
	m_bNTSC = bNTSC;
	m_nLines = bNTSC ? ZX81_LINES_NTSC : ZX81_LINES_PAL;
	VHoldCenter (m_nLines);
	ConfigureAudio ();
	Reset ();
}

void CZX81Machine::SetExactSpeed (boolean bExact)
{
	m_bExactSpeed = bExact;
	ConfigureAudio ();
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

void CZX81Machine::SetSound (TSoundBoard Board, boolean bTV)
{
	m_SoundBoard = Board;
	m_bTVSound = bTV;
	m_AY.Reset ();
	ConfigureAudio ();
	if (!bTV)
	{
		m_Audio.SetBeeper (0);
	}
}

void CZX81Machine::ConfigureAudio (void)
{
	m_Audio.Configure (GetClockFreq (), m_SoundBoard != SoundNone ? &m_AY : 0);
	m_AY.SetHalfClock (m_SoundBoard == SoundQuicksilva);	// (812,5 kHz)
	m_Printer.SetClock (GetClockFreq ());
}

void CZX81Machine::AYWrite (u8 nValue)
{
	m_Audio.AdvanceTo (m_nTstates);
	m_AY.WriteRegister (nValue);
}

void CZX81Machine::SetHiRes (TWRX WRX, boolean bLowRAM, boolean bM1NOT, TCharBoard Board)
{
	m_WRXOption = WRX;
	m_bLowRAMOption = bLowRAM;
	m_bM1NOTOption = bM1NOT;
	m_CharBoard = Board;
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

	// la alta resolución (picozx81: emu_*Requested y set_mem_attribute_and_ptr)
	m_bWRX = (m_WRXOption == WRXOn || (m_WRXOption == WRXAuto && m_nRAMKB <= 2)) && m_CharBoard != CharCHR128;
	m_bLowRAM = m_bLowRAMOption || m_CharBoard == CharCHR128;
	m_bM1NOT = m_bM1NOTOption && m_nRAMKB >= 32 && m_CharBoard != CharQSUDG;
	if (m_bLowRAM)
	{
		for (unsigned f = 8; f < 16; f++)	// (solo ahí: 0xA000 sigue siendo la ROM)
		{
			m_pPage[f] = m_Memory + 1024 * f;
			m_bWritable[f] = TRUE;
		}
	}
	if (m_CharBoard == CharQSUDG)			// su RAM, por encima de la que haya
	{
		m_pPage[0x8400 >> 10] = m_QSRAM;
		m_bWritable[0x8400 >> 10] = TRUE;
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


////////////////////////////////////////////////////////////////////////////////
// El depurador de la web (CDebugTarget)

void CZX81Machine::DebugPoke (uint16_t nAddress, int nBank, uint8_t nValue)
{
	WriteMemory (nAddress, nValue);		// (como el Z80: la ROM no se escribe)
}

// La memoria por KB, como la ve la CPU al leer datos: la ROM (8K; 4K en el
// ZX80) y sus ecos, la RAM y sus ecos (con 1K a 4K se repite hasta 0x7FFF, y
// todo se repite arriba sin 32K o 48K), la RAM baja (0x2000-0x3FFF) y la del
// QS UDG. Seguido lo mismo, junto, dentro de cada trozo de 16 KB
unsigned CZX81Machine::DebugRegions (TDebugRegion *pRegions, unsigned nMax) const
{
	unsigned n = 0;
	unsigned nROM = IsZX80 () && m_Board == BoardZX80 ? 4 : 8;	// KB
	for (unsigned f = 0; f < 64 && n < nMax; f++)
	{
		const u8 *p = m_pPage[f];
		TDebugRegion R;
		R.nFrom = (uint16_t) (f * 1024);
		R.nSize = 1024;
		R.n = -1;
		R.bReadOnly = !m_bWritable[f];
		R.bScreen = FALSE;
		if (p >= m_QSRAM && p < m_QSRAM + sizeof m_QSRAM)
		{
			R.pKind = "qsudg";
		}
		else
		{
			unsigned nOffset = (unsigned) (p - m_Memory);
			if (nOffset < 0x2000)
			{
				R.pKind = nOffset == f * 1024 && f < nROM ? "zrom" : "zromm";
			}
			else if (nOffset < 0x4000)
			{
				R.pKind = "zlow";
			}
			else
			{
				R.pKind = nOffset == f * 1024 ? "zram" : "zramm";
			}
		}
		TDebugRegion *pLast = n > 0 ? &pRegions[n - 1] : 0;
		if (   pLast != 0 && (pLast->nFrom >> 14) == (R.nFrom >> 14) && pLast->pKind == R.pKind
		    && pLast->bReadOnly == R.bReadOnly)
		{
			pLast->nSize += R.nSize;
		}
		else
		{
			pRegions[n++] = R;
		}
	}
	return n;
}

// Lo propio del ZX80/ZX81 en el estado: qué es (para las variables del
// sistema: con la ROM de 8K son las del ZX81), el modo SLOW (el bit 7 de
// CDFLAG: el generador de NMI se apaga y enciende en cada cuadro), M1NOT (para saber si se ejecuta la pantalla) y el AY de la tarjeta
unsigned CZX81Machine::DebugJSON (char *pBuffer, unsigned nSize) const
{
	unsigned n = 0;
#define DBG_ADD(...)	DebugJSONAdd (pBuffer, nSize, &n, __VA_ARGS__)
	if (nSize > 0) pBuffer[0] = 0;
	DBG_ADD ("\"nb\":0,\"zx\":%u,\"zrom8\":%u,\"slow\":%u,\"m1n\":%u,", IsZX80 () ? 80 : 81,
		 m_Board != BoardZX80 ? 1 : 0, m_Board != BoardZX80 && (ReadMemory (0x403B) & 0x80) ? 1 : 0, m_bM1NOT ? 1 : 0);
	if (m_SoundBoard != SoundNone)
	{
		DBG_ADD ("\"ay\":[[\"");
		for (unsigned r = 0; r < 16; r++)
		{
			DBG_ADD ("%02X", m_AY.GetRegister (r));
		}
		DBG_ADD ("\",%u]],\"ayc\":%u,\"ayk\":0,", m_AY.GetAddressLatch (),
			 m_SoundBoard == SoundZONX ? 1625000U : 812500U);
	}
#undef DBG_ADD
	return n;
}

uint16_t CZX81Machine::DebugReg (unsigned nReg, void *pParam)
{
	const Z80Regs &CPU = ((CZX81Machine *) pParam)->m_CPU;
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

// Qué contesta en un puerto (como inPort y outPort)
const char *CZX81Machine::DebugPortName (uint16_t nPort, unsigned nKind, uint8_t nValue, void *pParam)
{
	const CZX81Machine *pThis = (const CZX81Machine *) pParam;
	u8 nLow = nPort & 0xFF;
	if (pThis->m_bPrinter && !(nPort & 4))		return "zxprn";
	if (pThis->m_bChroma && nPort == 0x7FEF)		return "chroma";
	if (nKind & WATCH_IN)
	{
		return nPort & 1 ? "float" : "zxula";
	}
	if (pThis->m_SoundBoard == SoundZONX)
	{
		if (nLow == 0x0F || nLow == 0x1F)	return "zonxd";
		if (nLow == 0xBF || nLow == 0xCF || nLow == 0xDF)	return "zonxr";
	}
	return nLow == 0xFE ? "nmion" : nLow == 0xFD ? "nmioff" : "vsyncend";
}

void CZX81Machine::WriteMemory (u16 nAddress, u8 nValue)
{
	if (m_CharBoard == CharQSUDG && (nAddress & 0xFC00) == 0x8400)
	{
		m_bQSEnabled = TRUE;		// (como sz81: QSUDG_STORE_CHECK)
	}
	if (m_bWritable[nAddress >> 10])
	{
		m_pPage[nAddress >> 10][nAddress & 0x3FF] = nValue;
	}
}

void CZX81Machine::Reset (void)
{
	m_bFrameOpen = FALSE;			// (un cuadro a medias del depurador: de nuevo)
	m_nDebugFrames = 0;
	m_CPU.reset ();
	m_nTstates = 0;
	m_nDone = 0;
	m_bIntAck = FALSE;
	m_bNMITaking = FALSE;
	m_bHaltWait = FALSE;
	m_bPrefix = FALSE;
	m_bNMIRequest = FALSE;
	m_LastIO = LastNone;
	m_bTapePlaying = FALSE;
	m_bTapeWaiting = FALSE;
	m_bQSEnabled = FALSE;
	ResetULA ();
	m_AY.Reset ();
	m_Audio.Reset ();
	m_Printer.Stop (Now ());		// (el papel se queda)
	m_nChromaMode = 0;			// (el Chroma arranca apagado)
	m_nChromaBorder = m_nChromaBorderNew = 15;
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
	if (m_pDebug != 0)			// (el depurador, de quien corre)
	{
		m_pDebug->SetRegReader (DebugReg, this);
		m_pDebug->SetPortNamer (DebugPortName, this);
	}
	if (m_bFrameOpen)			// (paró a medias: sigue donde iba)
	{
		if (m_pDebug != 0)
		{
			m_pDebug->SkipNext ();
		}
	}
	else
	{
		m_Audio.SetFrameStart (m_nFrames * nFrame);
	}
	m_bFrameOpen = TRUE;
	while (m_nTstates < nFrame)
	{
		// el depurador: antes de cada instrucción, si hay que parar aquí
		if (   m_pDebug != 0 && m_pDebug->IsArmed ()
		    && m_pDebug->Check (m_CPU.getRegPC (), m_CPU.getRegSP (), m_nTstates, DebugBankOf, this))
		{
			return;			// (el cuadro sigue abierto)
		}
		m_CPU.execute ();
	}
	m_bFrameOpen = FALSE;
	m_nDebugFrames++;
	if (m_pDebug != 0)
	{
		m_pDebug->EndFrame ();		// (el mapa de memoria del cuadro)
	}
	m_Audio.EndFrame (nFrame);

	m_nTstates -= nFrame;
	m_nDone -= nFrame;
	m_nFrames++;

	if (!m_bSaveTrap && m_bSaveAlsoSD && m_pFiles != 0 && m_TapeOut.Poll (Now ()))
	{
		TapeOutSave ();			// (ha acabado un SAVE de verdad)
	}
}

// Lo que ha salido por la cinta, a un fichero: en el ZX81, el nombre (hasta
// el carácter con el bit 7) y el programa, en .P; en el ZX80, todo, en .O
// con el nombre como lo pone TrapSave (el de un REM SAVE "..." o zx80prog.o)
void CZX81Machine::TapeOutSave (void)
{
	const u8 *pData = m_TapeOut.GetData ();
	unsigned nSize = m_TapeOut.GetSize ();
	char Name[64];
	if (m_Board == BoardZX80)
	{
		ZX80SaveName (Name, sizeof Name);
	}
	else
	{
		unsigned n = 0, i = 0;
		while (i < nSize && n < sizeof Name - 5)
		{
			u8 c = pData[i++];
			Name[n++] = ZX2ASCII[c & 63];
			if (c & 0x80)
			{
				break;
			}
		}
		Name[n] = '\0';
		if (i >= nSize || n == 0)
		{
			return;			// (solo un nombre, o nada: no era un SAVE)
		}
		if (strchr (Name, '.') == 0)
		{
			strcat (Name, ".p");
		}
		pData += i;
		nSize -= i;
	}
	m_pFiles->Save (Name, pData, nSize);
}

////////////////////////////////////////////////////////////////////////////////
// El Z80

CPU_INLINE uint8_t CZX81Machine::fetchOpcode (uint16_t address)
{
	uint8_t nOpcode = FetchOpcode (address);
	if (m_pWatch != 0)
	{
		m_pWatch->Access (WATCH_EXEC, address, nOpcode);	// (el mapa de memoria)
	}
	return nOpcode;
}

CPU_INLINE uint8_t CZX81Machine::FetchOpcode (uint16_t address)
{
	if (m_bNMITaking)			// la lectura que hace la NMI al entrar
	{
		m_bNMITaking = FALSE;
		m_nTstates += 4;
		return 0;
	}

	m_nM1Cycles++;

	// lo de la INT o la NMI de antes; no el prefijo de esta instrucción,
	// que se cuenta entera al acabar, como el resto (si no, la VSYNC de un
	// IN A,(C) llegaba tarde a la HSYNC: el contador de línea no se ponía a
	// 0 y la pseudo-alta resolución salía revuelta)
	if (m_nDone != m_nTstates && !IsZX80 () && !m_bPrefix)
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
		m_bHaltWait = TRUE;		// (execDone no la vuelve a contar)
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
	// (con M1NOT, 0x8000-0xBFFF es código como cualquier otro)
	if (!(address & 0x8000) || (nOpcode & 0x40) || (m_bM1NOT && !(address & 0x4000)))
	{
		m_bPrefix = nOpcode == 0xCB || nOpcode == 0xDD || nOpcode == 0xED || nOpcode == 0xFD;
		return nOpcode;
	}

	DrawChar (nOpcode, address);		// un carácter de la pantalla: la CPU ve un NOP
	return 0;
}

void CZX81Machine::DrawChar (u8 nOpcode, u16 nAddress)
{
	int x = SCREEN_X (m_nRasterX);
	int y = SCREEN_Y (m_nRasterY);
	if (x >= 0 && x <= SCREEN_WIDTH - 8 && y >= 0 && y < SCREEN_HEIGHT)
	{
		// el dibujo (picozx81: execZX81): de la ROM, de la RAM baja (con el
		// CHR$128 e I impar, 128 caracteres), del QS UDG o, con WRX, de I:R
		u8 nI = m_CPU.getRegI ();
		u8 nPattern = 0xFF;
		if (nI < 0x20 || (nI < 0x40 && m_bLowRAM && !m_bWRX))
		{
			u16 nCode = (m_CharBoard == CharCHR128 && nI > 0x20 && (nI & 1))
				    ? ((nOpcode & 0x80) >> 1) | (nOpcode & 0x3F) : nOpcode & 0x3F;
			u16 nAddr = ((nI & 0xFE) << 8) | (nCode << 3) | m_nRowCounter;
			if (m_bQSEnabled && nAddr >= 0x1E00 && nAddr < 0x2000)
			{
				nPattern = m_QSRAM[nAddr - 0x1E00 + ((nOpcode & 0x80) ? 0x200 : 0)];
			}
			else
			{
				nPattern = m_pPage[nAddr >> 10][nAddr & 0x3FF];
			}
		}
		// con WRX «automática» y más de 2K, también en cuanto I apunte a la
		// RAM (de 4000 para arriba): sin la modificación sale basura, así que
		// solo lo hacen los programas WRX
		else if (m_bWRX || (m_WRXOption == WRXAuto && nI >= 0x40 && m_CharBoard != CharCHR128))
		{
			u16 nAddr = (nI << 8) | m_CPU.getRegR ();
			nPattern = m_pPage[nAddr >> 10][nAddr & 0x3FF];
		}
		if (nOpcode & 0x80)
		{
			nPattern = ~nPattern;
		}
		TPixel nInk = m_nInk, nPaper = m_nPaper;
		if (m_nChromaMode != 0)		// el color del Chroma (picozx81: execZX81)
		{
			u16 nColorAddr = (m_nChromaMode & 0x10) ? nAddress
				       : 0xC000 | ((((nOpcode & 0x80) >> 1) | (nOpcode & 0x3F)) << 3) | m_nRowCounter;
			u8 nColor = m_pPage[nColorAddr >> 10][nColorAddr & 0x3FF];
			nInk = m_ChromaColor[nColor & 0x0F];
			nPaper = m_ChromaColor[nColor >> 4];
		}
		TPixel *pPixel = m_pBack + y * SCREEN_WIDTH + x;
		for (unsigned i = 0; i < 8; i++, nPattern <<= 1)
		{
			pPixel[i] = (nPattern & 0x80) ? nInk : nPaper;
		}
	}
}

CPU_INLINE uint8_t CZX81Machine::peek8 (uint16_t address)
{
	m_nTstates += 3;
	uint8_t nValue = m_pPage[address >> 10][address & 0x3FF];
	if (m_pWatch != 0)
	{
		m_pWatch->Access (WATCH_READ, address, nValue);
	}
	return nValue;
}

void CZX81Machine::poke8 (uint16_t address, uint8_t value)
{
	m_nTstates += 3;
	if (m_pWatch != 0)
	{
		m_pWatch->Access (WATCH_WRITE, address, value);
	}
	if (m_CharBoard == CharQSUDG && (address & 0xFC00) == 0x8400)
	{
		m_bQSEnabled = TRUE;
	}
	if (m_SoundBoard == SoundQuicksilva && (address & 0xFFFE) == 0x7FFE)
	{
		if (address & 1)
		{
			m_AY.SetAddressLatch (value);	// 0x7FFF: el registro
		}
		else
		{
			AYWrite (value);		// 0x7FFE: su valor
		}
	}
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
	uint8_t nValue = InPort (port);
	if (m_pWatch != 0)
	{
		m_pWatch->Access (WATCH_IN, port, nValue);
	}
	return nValue;
}

uint8_t CZX81Machine::InPort (uint16_t port)
{
	m_nTstates += 4;
	if (m_bPrinter && !(port & 4))		// la ZX Printer (FB: solo mira A2)
	{
		return m_Printer.Read (Now ());
	}
	if (m_bChroma && port == 0x7FEF)	// el Chroma: está (80 y 81)
	{
		return 0x02;
	}
	if (port & 1)
	{
		return 0xFF;
	}

	m_LastIO = LastInFE;
	u8 nValue = (m_pKeyboard->ReadPort (port >> 8) & 0x1F) | (m_bNTSC ? 0x20 : 0x60);
	boolean bPlaying = m_bTapePlaying;
	int nBit = bPlaying ? TapeBit () : 0;
	if (nBit)
	{
		nValue |= 0x80;
	}
	if (bPlaying && m_Board == BoardZX80 && m_Audio.GetTapeSound ())
	{
		// el ZX80 de 4K carga con la VSYNC puesta todo el rato (su ROM no
		// hace OUT) y la tele no suena; con «Oír la carga», la cinta
		m_Audio.AdvanceTo (m_nTstates);
		m_Audio.SetBeeper (nBit ? 9000 : 0);
	}
	else
	{
		TVSound (0);			// (empieza la VSYNC)
	}
	return nValue;
}

// OUT FE enciende el generador de NMI y OUT FD lo apaga; cualquier OUT acaba
// la VSYNC
void CZX81Machine::outPort (uint16_t port, uint8_t value)
{
	if (m_pWatch != 0)
	{
		m_pWatch->Access (WATCH_OUT, port, value);
	}
	m_nTstates += 4;
	TVSound (1);				// (acaba la VSYNC)
	if (!m_bSaveTrap && m_bSaveAlsoSD && m_pFiles != 0)
	{
		m_TapeOut.Pulse (Now ());	// (el SAVE de verdad: un pulso por la cinta)
	}
	if (m_bPrinter && !(port & 4))
	{
		m_Printer.Write (value, Now ());
	}
	if (m_bChroma && port == 0x7FEF)	// el Chroma: modo y borde
	{
		m_nChromaMode = (value & 0x20) ? value & 0x30 : 0;	// (bit 5: encendido)
		if (m_nChromaMode != 0)
		{
			m_nChromaBorderNew = value & 0x0F;
		}
	}
	if (m_SoundBoard == SoundZONX)		// (picozx81: out)
	{
		switch (port & 0xFF)
		{
		case 0x0F: case 0x1F:			AYWrite (value);		break;
		case 0xBF: case 0xCF: case 0xDF:	m_AY.SetAddressLatch (value);	break;
		}
	}
	switch (port & 0xFF)
	{
	case 0xFD:	m_LastIO = LastOutFD;	break;
	case 0xFE:	m_LastIO = LastOutFE;	break;
	default:	m_LastIO = LastOutFF;	break;
	}
}

CPU_INLINE void CZX81Machine::addressOnBus (uint16_t address, int32_t wstates)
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
CPU_INLINE bool CZX81Machine::isActiveINT (void)
{
	return IntActive (0);
}

CPU_INLINE boolean CZX81Machine::IntActive (int nRAdd)
{
	return !(((m_CPU.getRegR () + nRAdd - 1) & 0x7F) & 0x40);
}

// Acaba una instrucción: lo que ha hecho con los puertos y su tiempo, a la ULA
void CZX81Machine::execDone (void)
{
	// la espera de la HALT ya está contada en fetchOpcode (z80cpp, desde la
	// rama develop de 2026, avisa también en cada espera; antes no)
	if (m_bHaltWait)
	{
		m_bHaltWait = FALSE;
		return;
	}

	m_bPrefix = FALSE;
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
			m_nRowCounter = 0;	// (la VSYNC tiene el contador de línea en reset)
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
		m_nVHoldClock += nInc;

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
	if (!bTolerance && m_nSyncLen >= VSYNC_MINLEN)
	{
		// (una sincronía vertical de verdad: cuánto ha pasado desde la otra)
		VHoldObserve ((int) ((m_nVHoldClock - m_nVHoldLast) / HLEN));
		m_nVHoldLast = m_nVHoldClock;
	}
	if (   (!bTolerance && m_nSyncLen >= VSYNC_MINLEN && m_nRasterY >= m_nVSyncTolMin)
	    || (bTolerance && m_nRasterY >= m_nVSyncTolMax))
	{
		if (m_nSyncLen > TSMAX)
		{
			// un cuadro entero sin sincronía: en gris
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

	// (con el Chroma, lo que no dibuja la CPU es del color del borde, el
	// que se haya puesto en el cuadro anterior: picozx81)
	m_nChromaBorder = m_nChromaBorderNew;
	TPixel nBack = m_nChromaMode != 0 ? m_ChromaColor[m_nChromaBorder] : m_nPaper;
	u32 nTwo = nBack | ((u32) nBack << 16);
	u32 *p = (u32 *) m_pBack;
	for (unsigned i = 0; i < SCREEN_WIDTH * SCREEN_HEIGHT / 2; i++)
	{
		p[i] = nTwo;
	}
}

// Un cuadro entero sin sincronía (calculando en FAST, o el ZX80 al pulsar
// una tecla): el televisor de tubo no tiene VSYNC, su barrido vertical va
// suelto y la señal es la del papel, sin imagen: se ve gris (lo recordaba
// así José Luis Sánchez; picozx81 la pone en negro)
void CZX81Machine::BlankScreen (void)
{
	const TPixel nGrey = RGB565 (ZX81_NOSYNC_RGB);
	for (unsigned i = 0; i < SCREEN_WIDTH * SCREEN_HEIGHT; i++)
	{
		m_pFront[i] = nGrey;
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

	m_nVHoldClock += ts;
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
			// el periodo, por el tiempo desde la otra VSYNC: las líneas de
			// la VSYNC no tienen HSYNC y la cuenta de la tele no las ve
			// (QS Defender hace una de unas 50 líneas en cuadros de 354)
			int nPeriod = (int) ((m_nVHoldClock - m_nVHoldLast) / HLEN);
			m_nVHoldLast = m_nVHoldClock;
			VHoldObserve (nPeriod);		// (la retención vertical)
			// cuadros en sincronía tras la segunda VSYNC a su tiempo
			if (m_bVSyncFound)
			{
				m_bFrameNotSync = !(   m_nRasterY >= m_nVSyncTolMin && m_nRasterY < m_nVSyncTolMax
						    && nPeriod >= m_nVSyncTolMin && nPeriod < m_nVSyncTolMax);
				m_bVSyncFound = !m_bFrameNotSync;
			}
			else
			{
				m_bVSyncFound = nPeriod >= m_nVSyncTolMin && nPeriod < m_nVSyncTolMax;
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

////////////////////////////////////////////////////////////////////////////////
// LOAD y SAVE al instante (picozx81: load_p, save_p y sus parches de la ROM,
// que aquí son trampas: al llegar a la dirección, se hace y se salta a donde
// saltaba el parche)

uint8_t CZX81Machine::breakpoint (uint16_t address, uint8_t opcode)
{
	if (m_pFiles == 0 || address >= 0x2000)
	{
		return opcode;
	}

	u16 nReturn;
	if (m_Board == BoardZX80)
	{
		if (address == LOAD_TRAP_4K)
		{
			TrapLoad (0x8000);
			if (m_bTapePlaying || m_bTapeWaiting)
			{
				return opcode;		// carga real: la ROM sigue
			}
		}
		else if (address == SAVE_TRAP_4K && m_bSaveTrap)
		{
			TrapSave (0);
		}
		else
		{
			return opcode;
		}
		nReturn = LOAD_SAVE_RET_4K;
	}
	else
	{
		if (address == LOAD_TRAP_8K)
		{
			// (el parche empieza con EX DE,HL)
			u16 nName = m_CPU.getRegDE ();
			if (m_bRealLoad)
			{
				TrapLoad (nName);	// carga real: pone la cinta y la ROM sigue
				return opcode;
			}
			m_CPU.setRegDE (m_CPU.getRegHL ());
			m_CPU.setRegHL (nName);
			TrapLoad (nName);
		}
		else if (address == SAVE_TRAP_8K && m_bSaveTrap)
		{
			TrapSave (m_CPU.getRegHL ());
		}
		else
		{
			return opcode;
		}
		nReturn = LOAD_SAVE_RET_8K;
	}

	m_CPU.setRegPC (nReturn);
	return m_Memory[nReturn];
}

void CZX81Machine::SetError (u8 nCode)
{
	if (m_Board != BoardZX80)
	{
		WriteMemory (0x4000, nCode);		// ERR_NR
	}
}

// El nombre en los caracteres del ZX81 (el último con el bit 7) en ASCII
unsigned CZX81Machine::NameToASCII (u16 nName, char *pBuffer, unsigned nSize)
{
	unsigned n = 0;
	u8 c;
	do
	{
		c = ReadMemory ((nName++) & 0x7FFF);
		pBuffer[n++] = ZX2ASCII[c & 63];
	}
	while (c < 128 && n < nSize - 5);
	pBuffer[n] = '\0';
	return n;
}

// Un programa en la memoria: el del ZX81, desde las variables del sistema
// (0x4009; el .P81 lleva antes su nombre); el del ZX80, desde 0x4000. Lo que
// no cabe en la RAM se queda fuera
void CZX81Machine::PutProgram (const u8 *pData, unsigned nSize, boolean bP81)
{
	unsigned nStart = m_Board == BoardZX80 ? 0x4000 : 0x4009;
	unsigned nMax = m_nRAMKB * 1024 - (nStart - 0x4000);
	if (bP81 && m_Board != BoardZX80)
	{
		unsigned i = 0;
		while (i < nSize && !(pData[i] & 0x80))
		{
			i++;
		}
		pData += i + 1;
		nSize -= nSize > i ? i + 1 : nSize;
	}
	if (nSize > nMax)
	{
		nSize = nMax;
	}
	for (unsigned i = 0; i < nSize; i++)
	{
		WriteMemory ((u16) (nStart + i), pData[i]);
	}
}

static boolean EndsWith (const char *pName, const char *pExt)
{
	size_t nName = strlen (pName), nExt = strlen (pExt);
	return nName >= nExt && strcasecmp (pName + nName - nExt, pExt) == 0;
}

// LOAD: con nombre (ZX81), ese fichero (.p si no lleva extensión); con
// «nombre;dirección», sus bytes tal cual en esa dirección (como ZXpand y
// picozx81); sin nombre (LOAD "" o el ZX80 de 4K), la cinta puesta
void CZX81Machine::TrapLoad (u16 nName)
{
	int nSize;
	boolean bP81 = FALSE;
	int nAddress = -1;
	if (nName < 0x8000 && m_Board != BoardZX80)
	{
		char Name[64];
		NameToASCII (nName, Name, sizeof Name);
		char *pSemicolon = strrchr (Name, ';');
		if (pSemicolon != 0)
		{
			*pSemicolon = '\0';
			char *pEnd;
			nAddress = (int) strtoul (pSemicolon + 1, &pEnd, 10);
			if (pEnd == pSemicolon + 1 || *pEnd != '\0' || nAddress > 0xFFFF)
			{
				SetError (128);			// «nombre;dirección» mal escrito
				return;
			}
		}
		else if (strchr (Name, '.') == 0)
		{
			strcat (Name, ".p");
		}
		bP81 = EndsWith (Name, ".p81");
		nSize = m_pFiles->Load (Name, s_Buffer, sizeof s_Buffer);
	}
	else
	{
		nSize = m_pFiles->LoadTape (s_Buffer, sizeof s_Buffer, &bP81);
	}

	if (nSize <= 0)
	{
		if (m_bRealLoad && nAddress < 0 && (nName >= 0x8000 || m_Board == BoardZX80))
		{
			// sin la cinta puesta: la ROM la espera (InsertTape)
			m_bTapeWaiting = TRUE;
			m_nTapeWaitName = nName;
			return;
		}
		SetError (ERROR_D);
		return;
	}

	if (m_bRealLoad && nAddress < 0)
	{
		StartTape (s_Buffer, (unsigned) nSize, bP81, nName);
		return;				// (y la ROM carga de la cinta)
	}

	if (nAddress >= 0)
	{
		for (int i = 0; i < nSize && nAddress + i <= 0xFFFF; i++)
		{
			WriteMemory ((u16) (nAddress + i), s_Buffer[i]);
		}
		return;
	}
	PutProgram (s_Buffer, (unsigned) nSize, bP81);
}

// El nombre del SAVE del ZX80 (que no tiene): el de un REM SAVE "..." en el
// programa o, si no, zx80prog.o
void CZX81Machine::ZX80SaveName (char *Name, unsigned nSize)
{
	strcpy (Name, "zx80prog.o");
	unsigned nVars = ReadMemory (0x4008) | (ReadMemory (0x4009) << 8);
	for (unsigned i = 0x4028; i + 3 < nVars; i++)
	{
		// REM (0xFE) SAVE (0xEA) " (0x01)
		if (ReadMemory (i) == 0xFE && ReadMemory (i + 1) == 0xEA && ReadMemory (i + 2) == 0x01)
		{
			unsigned n = 0;
			for (unsigned j = i + 3; j < nVars && n < nSize - 3; j++)
			{
				u8 c = ReadMemory (j);
				if (c == 0x01 || c >= 0x80 || c == 0x76)
				{
					break;
				}
				Name[n++] = ZX2ASCII[c & 63];
			}
			if (n > 0)
			{
				Name[n] = '\0';
				if (strchr (Name, '.') == 0)
				{
					strcat (Name, ".o");
				}
			}
			break;
		}
	}
}

// SAVE: el programa (ZX81: de 0x4009 a E_LINE; ZX80: de 0x4000 a E_LINE) o,
// con «nombre;dirección,longitud», esos bytes. El ZX80 de 4K no tiene
// nombres: el de un «REM SAVE "nombre"» del programa, o zx80prog.o
void CZX81Machine::TrapSave (u16 nName)
{
	char Name[64];
	unsigned nStart, nLength;
	if (m_Board == BoardZX80)
	{
		ZX80SaveName (Name, sizeof Name);
		nStart = 0x4000;
		nLength = (ReadMemory (0x400A) | (ReadMemory (0x400B) << 8)) - 0x4000;
	}
	else
	{
		NameToASCII (nName, Name, sizeof Name);
		char *pSemicolon = strrchr (Name, ';');
		char *pComma = pSemicolon != 0 ? strrchr (pSemicolon, ',') : 0;
		if (pComma != 0)
		{
			*pSemicolon = '\0';
			nStart = (unsigned) strtoul (pSemicolon + 1, 0, 10);
			nLength = (unsigned) strtoul (pComma + 1, 0, 10);
			if (nLength == 0 || nStart + nLength > 0x10000)
			{
				SetError (130);
				return;
			}
		}
		else
		{
			if (strchr (Name, '.') == 0)
			{
				strcat (Name, ".p");
			}
			nStart = 0x4009;
			nLength = (ReadMemory (0x4014) | (ReadMemory (0x4015) << 8)) - 0x4009;
		}
	}

	if (nLength > sizeof s_Buffer)
	{
		nLength = sizeof s_Buffer;
	}
	for (unsigned i = 0; i < nLength; i++)
	{
		s_Buffer[i] = ReadMemory ((u16) (nStart + i));
	}
	if (!m_pFiles->Save (Name, s_Buffer, nLength))
	{
		SetError (ERROR_D);
	}
}

// Desde fuera: el estado de picozx81 al cargar sin pasar por la ROM
// (z8x_Init, «autoload»): los registros y la pila como al acabar un LOAD
boolean CZX81Machine::LoadProgram (const u8 *pData, unsigned nSize, boolean bP81)
{
	if (nSize == 0 || nSize > sizeof s_Buffer)
	{
		return FALSE;
	}
	Reset ();

	unsigned nSP = m_nRAMKB >= 16 ? 0x8000 - 4 : 0x4000 - 4 + m_nRAMKB * 1024;
	m_CPU.setRegSP ((u16) nSP);
	m_CPU.setIFF1 (false);
	m_CPU.setIFF2 (false);
	m_CPU.setIM (Z80::IntMode::IM1);
	if (m_Board == BoardZX80)
	{
		m_CPU.setRegAF (0x0044); m_CPU.setRegBC (0x0000); m_CPU.setRegDE (0x07AE); m_CPU.setRegHL (0x402A);
		m_CPU.setRegAFx (0x0000); m_CPU.setRegBCx (0x0021); m_CPU.setRegDEx (0xD8F0); m_CPU.setRegHLx (0xD8F0);
		m_CPU.setRegIX (0x0000); m_CPU.setRegIY (0x4000);
		m_CPU.setRegI (0x0E);
		m_CPU.setRegR (0xEA);
		m_CPU.setRegPC (LOAD_SAVE_RET_4K);
		WriteMemory ((u16) nSP, 0x47);
		WriteMemory ((u16) (nSP + 1), 0x04);
		WriteMemory ((u16) (nSP + 2), m_nRAMKB >= 16 ? 0x22 : 0xBA);
		WriteMemory ((u16) (nSP + 3), 0x3F);
	}
	else
	{
		boolean b4K = m_nRAMKB >= 4;
		m_CPU.setRegAF (0x0B00); m_CPU.setRegBC (0x0002);
		m_CPU.setRegDE (b4K ? 0x439B : 0x409B); m_CPU.setRegHL (b4K ? 0x4399 : 0x4099);
		m_CPU.setRegAFx (b4K ? 0xECA9 : 0xF8A9); m_CPU.setRegBCx (b4K ? 0x8102 : 0x0000);
		m_CPU.setRegDEx (0x002B); m_CPU.setRegHLx (0x0000);
		m_CPU.setRegIX (0x0281); m_CPU.setRegIY (0x4000);
		m_CPU.setRegI (0x1E);
		m_CPU.setRegR (b4K ? 0xA9 : 0xA4);
		m_CPU.setRegPC (LOAD_SAVE_RET_8K);
		// la pila de GOSUB y las variables del sistema de antes de 0x4009
		WriteMemory ((u16) nSP, 0x76);
		WriteMemory ((u16) (nSP + 1), 0x06);
		WriteMemory ((u16) (nSP + 2), 0x00);
		WriteMemory ((u16) (nSP + 3), 0x3E);
		WriteMemory (0x4000, 0xFF);			// ERR_NR
		WriteMemory (0x4001, 0x80);			// FLAGS
		WriteMemory (0x4002, nSP & 0xFF);		// ERR_SP
		WriteMemory (0x4003, nSP >> 8);
		WriteMemory (0x4004, (nSP + 4) & 0xFF);		// RAMTOP
		WriteMemory (0x4005, (nSP + 4) >> 8);
		WriteMemory (0x4006, 0x00);			// MODE
		WriteMemory (0x4007, 0xFE);			// PPC
		WriteMemory (0x4008, 0xFF);
	}

	PutProgram (pData, nSize, bP81);
	return TRUE;
}

////////////////////////////////////////////////////////////////////////////////
// La carga real (picozx81: loadp.c): la señal de la cinta, hecha al vuelo
// desde los bytes. Un 0 son 4 pulsos y un 1, 9 (de 150 us arriba y abajo),
// con 1,3 ms de silencio detrás de cada bit; delante, 2 s de silencio y el
// nombre (el que se ha pedido, o una A en vídeo inverso con LOAD ""; el ZX80
// de 4K no tiene nombres)

#define TAPE_HIGH		488		// t-states: 150,1 us
#define TAPE_LOW		487		// 149,8 us
#define TAPE_SILENCE		4225		// 1,3 ms
#define TAPE_INTRO		6500000		// 2 s
#define TAPE_LOW_PULSE		0
#define TAPE_HIGH_PULSE		1
#define TAPE_SILENCE_PULSE	2

void CZX81Machine::StartTape (const u8 *pData, unsigned nSize, boolean bP81, u16 nName)
{
	if (bP81)				// (el nombre del .p81 no: el pedido)
	{
		unsigned i = 0;
		while (i < nSize && !(pData[i] & 0x80))
		{
			i++;
		}
		i = i < nSize ? i + 1 : nSize;
		pData += i;
		nSize -= i;
	}
	if (nSize > sizeof m_TapeData)
	{
		nSize = sizeof m_TapeData;
	}
	memmove (m_TapeData, pData, nSize);
	m_nTapeSize = nSize;
	m_nTapePos = 0;

	m_nTapeNameLen = 0;
	if (m_Board != BoardZX80)
	{
		if (nName < 0x8000)
		{
			u8 c;
			do
			{
				c = ReadMemory (nName++);
				m_TapeName[m_nTapeNameLen++] = c;
			}
			while (!(c & 0x80) && m_nTapeNameLen < sizeof m_TapeName);
			m_TapeName[m_nTapeNameLen - 1] |= 0x80;
		}
		else
		{
			m_TapeName[m_nTapeNameLen++] = 0xA6;	// LOAD "": una A inversa
		}
	}
	m_nTapeNamePos = 0;

	m_nTapeLast = m_nFrames * GetFrameTstates () + m_nTstates;
	m_nTapePulse = 0;
	m_nTapeState = TAPE_SILENCE_PULSE;
	m_nTapePulseMax = TAPE_INTRO;
	m_nTapeBit = 0;
	m_nTapeBitPos = -1;
	m_nTapePulseCount = 0;
	m_bTapePlaying = TRUE;
	m_bTapeWaiting = FALSE;
}

// Un programa elegido con LOAD esperando la cinta: se pone en marcha
void CZX81Machine::InsertTape (const u8 *pData, unsigned nSize, boolean bP81)
{
	if (m_bTapeWaiting)
	{
		StartTape (pData, nSize, bP81, m_nTapeWaitName);
	}
}

unsigned CZX81Machine::GetTapeProgress (void) const
{
	unsigned nTotal = m_nTapeNameLen + m_nTapeSize;
	if (!m_bTapePlaying || nTotal == 0)
	{
		return m_bTapePlaying ? 0 : 100;
	}
	return (m_nTapeNamePos + m_nTapePos) * 100 / nTotal;
}

int CZX81Machine::TapeBit (void)
{
	u64 nNow = m_nFrames * GetFrameTstates () + m_nTstates;
	m_nTapePulse += (u32) (nNow - m_nTapeLast);
	m_nTapeLast = nNow;

	while (m_bTapePlaying && m_nTapePulse > m_nTapePulseMax)
	{
		m_nTapePulse -= m_nTapePulseMax;
		switch (m_nTapeState)
		{
		case TAPE_LOW_PULSE:
			if (++m_nTapePulseCount == (m_nTapeBit ? 9U : 4U))
			{
				m_nTapeState = TAPE_SILENCE_PULSE;
				m_nTapePulseMax = TAPE_SILENCE;
			}
			else
			{
				m_nTapeState = TAPE_HIGH_PULSE;
				m_nTapePulseMax = TAPE_HIGH;
			}
			break;

		case TAPE_HIGH_PULSE:
			m_nTapeState = TAPE_LOW_PULSE;
			m_nTapePulseMax = TAPE_LOW;
			break;

		case TAPE_SILENCE_PULSE:
			if (m_nTapeBitPos < 0)
			{
				// el byte siguiente: el nombre y luego el programa
				if (m_nTapeNamePos < m_nTapeNameLen)
				{
					m_nTapeByte = m_TapeName[m_nTapeNamePos++];
				}
				else if (m_nTapePos < m_nTapeSize)
				{
					m_nTapeByte = m_TapeData[m_nTapePos++];
				}
				else
				{
					m_bTapePlaying = FALSE;		// se acabó la cinta
					return 0;
				}
				m_nTapeBitPos = 7;
			}
			m_nTapeBit = (m_nTapeByte >> m_nTapeBitPos) & 1;
			m_nTapeBitPos--;
			m_nTapeState = TAPE_HIGH_PULSE;
			m_nTapePulseMax = TAPE_HIGH;
			m_nTapePulseCount = 0;
			break;
		}
	}
	return m_nTapeState == TAPE_HIGH_PULSE;
}

// El sonido del televisor: la VSYNC (el IN del puerto FE la empieza y
// cualquier OUT la acaba). Al cargar de la cinta, es su sonido (como en
// picozx81: sound_beeper)
void CZX81Machine::TVSound (int nLevel)
{
	if (m_bTVSound || (m_bTapePlaying && m_Audio.GetTapeSound ()))
	{
		m_Audio.AdvanceTo (m_nTstates);
		m_Audio.SetBeeper (nLevel ? 9000 : 0);
	}
	else if (!m_bTapePlaying)
	{
		m_Audio.SetBeeper (0);
	}
}

// Los TZX del ZX81: los bloques 0x19 (datos generalizados) con dos
// símbolos, el de menos pulsos es el 0 y el otro el 1, ocho por byte (el
// primero, el bit 7). Los demás bloques se saltan
unsigned CZX81Machine::TZXToBytes (const u8 *pTZX, unsigned nSize, u8 *pOut, unsigned nMax)
{
	if (nSize < 10 || memcmp (pTZX, "ZXTape!\x1A", 8) != 0)
	{
		return 0;
	}
	auto W = [pTZX] (unsigned i) -> unsigned { return pTZX[i] | (pTZX[i + 1] << 8); };
	auto D = [pTZX] (unsigned i) -> unsigned { return pTZX[i] | (pTZX[i + 1] << 8) | (pTZX[i + 2] << 16) | ((u32) pTZX[i + 3] << 24); };

	unsigned nOut = 0;
	unsigned i = 10;
	while (i < nSize)
	{
		u8 nID = pTZX[i++];
		unsigned nLen;
		switch (nID)
		{
		case 0x10:	nLen = i + 4 <= nSize ? 4 + W (i + 2) : 0;		break;
		case 0x11:	nLen = i + 18 <= nSize ? 18 + (D (i + 15) & 0xFFFFFF) : 0; break;
		case 0x12:	nLen = 4;						break;
		case 0x13:	nLen = i < nSize ? 1 + 2 * pTZX[i] : 0;			break;
		case 0x14:	nLen = i + 10 <= nSize ? 10 + (D (i + 7) & 0xFFFFFF) : 0; break;
		case 0x15:	nLen = i + 8 <= nSize ? 8 + (D (i + 5) & 0xFFFFFF) : 0;	break;
		case 0x18:
		case 0x19:	nLen = i + 4 <= nSize ? 4 + D (i) : 0;			break;
		case 0x20:
		case 0x23:
		case 0x24:	nLen = 2;						break;
		case 0x21:
		case 0x30:	nLen = i < nSize ? 1 + pTZX[i] : 0;			break;
		case 0x22:
		case 0x25:
		case 0x27:	nLen = 0;						break;
		case 0x26:	nLen = i + 2 <= nSize ? 2 + 2 * W (i) : 0;		break;
		case 0x28:
		case 0x32:	nLen = i + 2 <= nSize ? 2 + W (i) : 0;			break;
		case 0x2A:	nLen = 4;						break;
		case 0x2B:	nLen = 5;						break;
		case 0x31:	nLen = i + 2 <= nSize ? 2 + pTZX[i + 1] : 0;		break;
		case 0x33:	nLen = i < nSize ? 1 + 3 * pTZX[i] : 0;			break;
		case 0x35:	nLen = i + 20 <= nSize ? 20 + D (i + 16) : 0;		break;
		case 0x5A:	nLen = 9;						break;
		default:	return nOut;		// (uno que no se conoce: hasta aquí)
		}
		if (nLen == 0 || i + nLen > nSize)
		{
			break;
		}

		if (nID == 0x19 && nLen >= 4 + 14)
		{
			unsigned b = i + 4;			// tras la longitud
			unsigned nTOTP = D (b + 2), nNPP = pTZX[b + 6], nASP = pTZX[b + 7] ? pTZX[b + 7] : 256;
			unsigned nTOTD = D (b + 8), nNPD = pTZX[b + 12], nASD = pTZX[b + 13] ? pTZX[b + 13] : 256;
			unsigned p = b + 14;
			if (nTOTP > 0)
			{
				p += nASP * (1 + 2 * nNPP) + nTOTP * 3;
			}
			if (nASD == 2 && nTOTD > 0 && p + 2 * (1 + 2 * nNPD) <= i + nLen)
			{
				// los pulsos de cada símbolo (hasta el primer 0)
				unsigned nPulses[2] = {0, 0};
				for (unsigned s = 0; s < 2; s++)
				{
					for (unsigned k = 0; k < nNPD && W (p + s * (1 + 2 * nNPD) + 1 + 2 * k) != 0; k++)
					{
						nPulses[s]++;
					}
				}
				unsigned nOne = nPulses[1] > nPulses[0] ? 1 : 0;
				p += 2 * (1 + 2 * nNPD);
				for (unsigned n = 0; n + 8 <= nTOTD && nOut < nMax; n += 8)
				{
					unsigned nByteAt = p + n / 8;
					if (nByteAt >= i + nLen)
					{
						break;
					}
					u8 nSymbols = pTZX[nByteAt];
					pOut[nOut++] = nOne ? nSymbols : (u8) ~nSymbols;
				}
				return nOut;		// (el primer programa)
			}
		}
		i += nLen;
	}
	return nOut;
}

////////////////////////////////////////////////////////////////////////////////
// Snapshots: el .z81 de EightyOne (snap.cpp: save_snap_zx81 y
// load_snap_*). Es texto: secciones entre corchetes y, en cada una, palabras
// y valores en hexadecimal; la memoria, byte a byte, con «*nnnn xx» para
// nnnn bytes iguales.

// Un lector de palabras (separadas por espacios) del texto
class CZ81Reader
{
public:
	CZ81Reader (const u8 *pData, unsigned nSize) : m_pData (pData), m_nSize (nSize), m_nPos (0) {}
	// la siguiente palabra (0 al acabar)
	const char *Next (void)
	{
		while (m_nPos < m_nSize && (m_pData[m_nPos] <= ' '))
		{
			m_nPos++;
		}
		if (m_nPos >= m_nSize)
		{
			return 0;
		}
		unsigned n = 0;
		while (m_nPos < m_nSize && m_pData[m_nPos] > ' ' && n < sizeof m_Word - 1)
		{
			m_Word[n++] = (char) m_pData[m_nPos++];
		}
		m_Word[n] = '\0';
		return m_Word;
	}
	static unsigned Hex (const char *p)
	{
		return p != 0 ? (unsigned) strtoul (p, 0, 16) : 0;
	}
private:
	const u8 *m_pData;
	unsigned m_nSize;
	unsigned m_nPos;
	char m_Word[64];
};

TZX8xBoard CZX81Machine::Z81Board (const u8 *pData, unsigned nSize)
{
	CZ81Reader Reader (pData, nSize);
	boolean bZX80 = FALSE, bROM81 = FALSE;
	const char *p;
	while ((p = Reader.Next ()) != 0)
	{
		if (strcmp (p, "MODEL") == 0)
		{
			p = Reader.Next ();
			bZX80 = p != 0 && strcmp (p, "ZX80") == 0;
		}
		else if (strcmp (p, "ROM") == 0)
		{
			p = Reader.Next ();
			bROM81 = p != 0 && strstr (p, "81") != 0;
		}
	}
	return !bZX80 ? BoardZX81 : bROM81 ? BoardZX80ROM8K : BoardZX80;
}

const char *CZX81Machine::LoadState (const u8 *pData, unsigned nSize, const char *pFileName)
{
	if (!EndsWith (pFileName, ".z81"))
	{
		return N_("Snapshot no válido");
	}

	// primero lo que cambia la placa (y la reinicia): la memoria y los Hz
	CZ81Reader First (pData, nSize);
	const char *p;
	boolean bMachine = FALSE;
	while ((p = First.Next ()) != 0)
	{
		if (strcmp (p, "[MACHINE]") == 0)
		{
			bMachine = TRUE;
		}
		else if (strcmp (p, "RAM_PACK") == 0)
		{
			p = First.Next ();
			if (p != 0)
			{
				unsigned nKB = strcmp (p, "None") == 0 ? 1 : (unsigned) atoi (p);
				if (nKB != m_nRAMKB)
				{
					SetRAMSize (nKB);
				}
			}
		}
		else if (strcmp (p, "FRAME_RATE_60HZ") == 0)
		{
			boolean bNTSC = CZ81Reader::Hex (First.Next ()) != 0;
			if (bNTSC != m_bNTSC)
			{
				SetNTSC (bNTSC);
			}
		}
	}
	if (!bMachine)
	{
		return N_("Snapshot no válido");
	}

	Reset ();

	CZ81Reader Reader (pData, nSize);
	enum { None, CPU, ZX81, Memory, ChrGen, Colour } Section = None;
	unsigned nAddr = 0x4000;
	unsigned nQS = 0;
	unsigned nColourAddr = 0xC000;		// (EightyOne pone aquí la RAM del Chroma)
	char Key[32];
	while ((p = Reader.Next ()) != 0)
	{
		strncpy (Key, p, sizeof Key - 1);	// (la palabra siguiente pisa esta)
		Key[sizeof Key - 1] = '\0';
		p = Key;
		if (p[0] == '[')
		{
			Section =   strcmp (p, "[CPU]") == 0 ? CPU
				  : strcmp (p, "[ZX81]") == 0 ? ZX81
				  : strcmp (p, "[MEMORY]") == 0 ? Memory
				  : strcmp (p, "[CHR$_GENERATOR]") == 0 ? ChrGen
				  : strcmp (p, "[COLOUR]") == 0 ? Colour : None;
			continue;
		}

		switch (Section)
		{
		case CPU:
		{
			unsigned nValue = CZ81Reader::Hex (Reader.Next ());
			if (strcmp (p, "PC") == 0)		m_CPU.setRegPC ((u16) nValue);
			else if (strcmp (p, "SP") == 0)		m_CPU.setRegSP ((u16) nValue);
			else if (strcmp (p, "HL") == 0)		m_CPU.setRegHL ((u16) nValue);
			else if (strcmp (p, "DE") == 0)		m_CPU.setRegDE ((u16) nValue);
			else if (strcmp (p, "BC") == 0)		m_CPU.setRegBC ((u16) nValue);
			else if (strcmp (p, "AF") == 0)		m_CPU.setRegAF ((u16) nValue);
			else if (strcmp (p, "HL_") == 0)	m_CPU.setRegHLx ((u16) nValue);
			else if (strcmp (p, "DE_") == 0)	m_CPU.setRegDEx ((u16) nValue);
			else if (strcmp (p, "BC_") == 0)	m_CPU.setRegBCx ((u16) nValue);
			else if (strcmp (p, "AF_") == 0)	m_CPU.setRegAFx ((u16) nValue);
			else if (strcmp (p, "IX") == 0)		m_CPU.setRegIX ((u16) nValue);
			else if (strcmp (p, "IY") == 0)		m_CPU.setRegIY ((u16) nValue);
			else if (strcmp (p, "IM") == 0)		m_CPU.setIM (nValue == 2 ? Z80::IntMode::IM2
								     : nValue == 1 ? Z80::IntMode::IM1 : Z80::IntMode::IM0);
			else if (strcmp (p, "IF1") == 0)	m_CPU.setIFF1 (nValue != 0);
			else if (strcmp (p, "IF2") == 0)	m_CPU.setIFF2 (nValue != 0);
			else if (strcmp (p, "HT") == 0)		m_CPU.setHalted (nValue != 0);
			else if (strcmp (p, "IR") == 0)
			{
				m_CPU.setRegI ((u8) (nValue >> 8));
				m_CPU.setRegR ((u8) nValue);
			}
		}
			break;

		case ZX81:
		{
			unsigned nValue = CZ81Reader::Hex (Reader.Next ());
			if (strcmp (p, "NMI") == 0)				m_bNMIGenerator = nValue != 0;
			else if (strcmp (p, "SYNC") == 0 || strcmp (p, "HSYNC") == 0)	m_bVSync = nValue == 0;
			else if (strcmp (p, "LINE") == 0 || strcmp (p, "ROW") == 0)	m_nRowCounter = nValue & 7;
		}
			break;

		case Memory:
			if (strcmp (p, "RAM_PACK") == 0)
			{
				Reader.Next ();			// (ya puesta)
			}
			else if (strcmp (p, "MEMRANGE") == 0)
			{
				nAddr = CZ81Reader::Hex (Reader.Next ());
				Reader.Next ();
			}
			else if (strcmp (p, "8K_RAM_ENABLED") == 0 || strcmp (p, "ROM_PROTECTED") == 0)
			{
				Reader.Next ();
			}
			else if (p[0] == '*')
			{
				unsigned nCount = CZ81Reader::Hex (p + 1);
				u8 nValue = (u8) CZ81Reader::Hex (Reader.Next ());
				while (nCount-- > 0 && nAddr <= 0xFFFF)
				{
					WriteMemory ((u16) nAddr++, nValue);
				}
			}
			else if (nAddr <= 0xFFFF)
			{
				WriteMemory ((u16) nAddr++, (u8) CZ81Reader::Hex (p));
			}
			break;

		case ChrGen:				// (la RAM del QS UDG, si es el puesto)
			if (strcmp (p, "TYPE") == 0)
			{
				Reader.Next ();
			}
			else if (strcmp (p, "ENABLED") == 0)
			{
				boolean bOn = CZ81Reader::Hex (Reader.Next ()) != 0;
				m_bQSEnabled = bOn && m_CharBoard == CharQSUDG;
			}
			else if (m_CharBoard == CharQSUDG)
			{
				unsigned nCount = 1;
				u8 nValue;
				if (p[0] == '*')
				{
					nCount = CZ81Reader::Hex (p + 1);
					nValue = (u8) CZ81Reader::Hex (Reader.Next ());
				}
				else
				{
					nValue = (u8) CZ81Reader::Hex (p);
				}
				while (nCount-- > 0 && nQS < sizeof m_QSRAM)
				{
					m_QSRAM[nQS++] = nValue;
				}
			}
			break;

		case Colour:				// (el modo del Chroma, si está puesto)
			if (strcmp (p, "CHROMA_MODE") == 0)
			{
				u8 nValue = (u8) CZ81Reader::Hex (Reader.Next ());
				if (m_bChroma)
				{
					m_nChromaMode = (nValue & 0x20) ? nValue & 0x30 : 0;
					m_nChromaBorder = m_nChromaBorderNew = nValue & 0x0F;
				}
			}
			else if (strcmp (p, "TYPE") == 0 || strcmp (p, "COLOUR_ENABLED") == 0)
			{
				Reader.Next ();
			}
			else if (m_bChroma)		// su RAM, de 0xC000 en adelante
			{
				unsigned nCount = 1;
				u8 nValue;
				if (p[0] == '*')
				{
					nCount = CZ81Reader::Hex (p + 1);
					nValue = (u8) CZ81Reader::Hex (Reader.Next ());
				}
				else
				{
					nValue = (u8) CZ81Reader::Hex (p);
				}
				while (nCount-- > 0 && nColourAddr <= 0xFFFF)
				{
					WriteMemory ((u16) nColourAddr++, nValue);
				}
			}
			break;

		case None:
			break;
		}
	}

	return 0;
}

// Va escribiendo el texto en el búfer (lo que no cabe se pierde: 0 al final)
class CZ81Writer
{
public:
	CZ81Writer (u8 *pBuffer, unsigned nSize) : m_pBuffer (pBuffer), m_nSize (nSize), m_nPos (0), m_bFull (FALSE) {}
	void Put (const char *pFormat, unsigned a = 0, unsigned b = 0)
	{
		char Line[96];
		int n = snprintf (Line, sizeof Line, pFormat, a, b);
		if (n < 0 || m_nPos + (unsigned) n > m_nSize)
		{
			m_bFull = TRUE;
			return;
		}
		memcpy (m_pBuffer + m_nPos, Line, n);
		m_nPos += n;
	}
	void PutText (const char *pText)
	{
		unsigned n = strlen (pText);
		if (m_nPos + n > m_nSize)
		{
			m_bFull = TRUE;
			return;
		}
		memcpy (m_pBuffer + m_nPos, pText, n);
		m_nPos += n;
	}
	unsigned GetSize (void) const	{ return m_bFull ? 0 : m_nPos; }
private:
	u8 *m_pBuffer;
	unsigned m_nSize;
	unsigned m_nPos;
	boolean m_bFull;
};

unsigned CZX81Machine::SaveState (unsigned nFormat, u8 *pBuffer, unsigned nBufferSize)
{
	CZ81Writer W (pBuffer, nBufferSize);

	W.PutText ("[MACHINE]\n");
	W.PutText (IsZX80 () ? "MODEL ZX80\n" : "MODEL ZX81\n");

	W.PutText ("\n[CPU]\n");
	W.Put ("PC %04X    SP  %04X\n", m_CPU.getRegPC (), m_CPU.getRegSP ());
	W.Put ("HL %04X    HL_ %04X\n", m_CPU.getRegHL (), m_CPU.getRegHLx ());
	W.Put ("DE %04X    DE_ %04X\n", m_CPU.getRegDE (), m_CPU.getRegDEx ());
	W.Put ("BC %04X    BC_ %04X\n", m_CPU.getRegBC (), m_CPU.getRegBCx ());
	W.Put ("AF %04X    AF_ %04X\n", m_CPU.getRegAF (), m_CPU.getRegAFx ());
	W.Put ("IX %04X    IY  %04X\n", m_CPU.getRegIX (), m_CPU.getRegIY ());
	W.Put ("IR %04X\n", (m_CPU.getRegI () << 8) | m_CPU.getRegR ());
	unsigned nIM = m_CPU.getIM () == Z80::IntMode::IM2 ? 2 : m_CPU.getIM () == Z80::IntMode::IM1 ? 1 : 0;
	W.Put ("IM %02X      IF1 %02X\n", nIM, m_CPU.isIFF1 ());
	W.Put ("HT %02X      IF2 %02X\n", m_CPU.isHalted (), m_CPU.isIFF2 ());

	W.PutText ("\n[ZX81]\n");
	W.Put ("NMI %02X     SYNC %02X\n", m_bNMIGenerator, !m_bVSync);
	W.Put ("LINE %03X\n", m_nRowCounter);

	W.PutText ("\n[MEMORY]\n");
	if (m_nRAMKB == 1)
	{
		W.PutText ("RAM_PACK None\n");
	}
	else
	{
		W.Put ("RAM_PACK %uK\n", m_nRAMKB);
	}
	W.Put ("8K_RAM_ENABLED %02X\nROM_PROTECTED 00\n", m_bLowRAM);
	unsigned nTop = m_nRAMKB >= 48 ? 0xFFFF : m_nRAMKB >= 32 ? 0xBFFF : m_nRAMKB >= 16 ? 0x7FFF
		      : 0x4000 + m_nRAMKB * 1024 - 1;
	unsigned nBottom = m_bLowRAM ? 0x2000 : 0x4000;		// (con la RAM baja, desde ella)
	W.Put ("MEMRANGE %04X %04X\n", nBottom, nTop);
	for (unsigned nAddr = nBottom; nAddr <= nTop; )
	{
		u8 nValue = ReadMemory ((u16) nAddr);
		unsigned nCount = 1;
		while (nAddr + nCount <= nTop && ReadMemory ((u16) (nAddr + nCount)) == nValue)
		{
			nCount++;
		}
		if (nCount > 1)
		{
			W.Put ("*%04X %02X ", nCount, nValue);
		}
		else
		{
			W.Put ("%02X ", nValue);
		}
		nAddr += nCount;
	}
	W.PutText ("\n");

	W.PutText ("\n[ADVANCED]\n");
	W.PutText (m_Board == BoardZX80 ? "ROM zx80.rom\n" : "ROM zx81.edition3.rom\n");
	W.Put ("M1NOT %02X\n", m_bM1NOT);
	W.Put ("FRAME_RATE_60HZ %02X\n", m_bNTSC);

	// la tarjeta de caracteres (con el QS, su RAM, como EightyOne)
	W.PutText ("\n[CHR$_GENERATOR]\n");
	W.PutText (m_CharBoard == CharQSUDG ? "TYPE Quicksilva\n" : m_CharBoard == CharCHR128 ? "TYPE CHR$128\n" : "TYPE None\n");
	if (m_CharBoard == CharQSUDG)
	{
		W.Put ("ENABLED %02X\n", m_bQSEnabled);
		for (unsigned i = 0; i < sizeof m_QSRAM; )
		{
			unsigned nCount = 1;
			while (i + nCount < sizeof m_QSRAM && m_QSRAM[i + nCount] == m_QSRAM[i])
			{
				nCount++;
			}
			W.Put (nCount > 1 ? "*%04X %02X " : "%02X ", nCount > 1 ? nCount : m_QSRAM[i], m_QSRAM[i]);
			i += nCount;
		}
		W.PutText ("\n");
	}

	// el Chroma (como EightyOne: el último valor del puerto 7FEF)
	W.PutText ("\n[COLOUR]\n");
	if (m_bChroma)
	{
		W.PutText ("TYPE Chroma\n");
		W.Put ("CHROMA_MODE %02X\n", m_nChromaMode | m_nChromaBorderNew);
	}
	else
	{
		W.PutText ("TYPE None\n");
	}

	W.PutText ("\n[HIGH_RESOLUTION]\n");
	W.PutText (m_bWRX ? "TYPE WRX\n" : "TYPE None\n");

	W.PutText ("\n[EOF]\n");
	return W.GetSize ();
}
