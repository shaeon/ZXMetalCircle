//
// samcoupe.cpp - El SAM Coupé (ver samcoupe.h)
//
// Los tiempos y los detalles del ASIC (la espera, el orden de los cambios de
// modo, los bloques que se ven mal al cambiarlo y los puertos del lápiz
// óptico) siguen a SimCoupe, de Simon Owen, Dave Laundon y Allan Skillman
// (GPL 2 o posterior).
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "samcoupe.h"
#include "cpuinline.h"
#include "zxkeyboard.h"
#include "palette.h"
#include <string.h>

#define BEEPER_LEVEL		9000		// (como el ZX81 y el Ace)
#define KEYS_TSTATES		6000		// el teclado se mira cada milisegundo
#define MOUSE_RESET_TSTATES	228		// 38 us
#define MIDI_BYTE_TSTATES	1920		// 320 us: 10 bits a 31250 baudios
#define MIDI_INT_TSTATES	96		// 16 us
#define ERROR_LOADING		19		// de la ROM
#define ERROR_NO_DOS		53
#define BOOT_FRAMES		500		// lo más que se espera a que arranque el disco (llega en unos 200)

// La primera línea del cuadro que cabe en nuestra imagen (56 de borde arriba)
#define FIRST_LINE		(SAM_TOP_LINES - BORDER_TOP)
#define SCREEN_CELLS_END	(SAM_BORDER_CELLS + 32)

static_assert (SAM_CELLS * 8 == SCREEN_WIDTH && SAM_BORDER_CELLS * 8 == BORDER_LEFT,
	       "El ancho del SAM es el de nuestra imagen");

static const TFileType SAMFileTypes[] =
{
	{".ssn", FileSnapshot},
	{".tap", FileTape},
	{".tzx", FileTape},
	{".pzx", FileTape},
	{".csw", FileTape},
	{".mgt", FileDisk},
	{".sad", FileDisk},
	{".dsk", FileDisk},
	{".sbt", FileDisk},		// (un programa suelto: ver InsertDisk)
	{".sdf", FileDisk},		// (no se admite: InsertDisk lo dice)
	{".vhd", FileHardDisk},		// el Atom Lite
	{".img", FileHardDisk},
	{".raw", FileHardDisk},
	{".hdf", FileHardDisk},
	{".zip", FileZip},
	{0, FileUnknown}
};

////////////////////////////////////////////////////////////////////////////////
// El teclado

#define SK(row, bit)		((row) << 3 | (bit))
#define SK_SHIFT	SK (0, 0)
#define SK_F1		SK (0, 5)
#define SK_ESC		SK (3, 5)
#define SK_TAB		SK (3, 6)
#define SK_CAPS		SK (3, 7)
#define SK_MINUS	SK (4, 5)
#define SK_PLUS		SK (4, 6)
#define SK_DELETE	SK (4, 7)
#define SK_EQUALS	SK (5, 5)
#define SK_QUOTES	SK (5, 6)
#define SK_F0		SK (5, 7)
#define SK_F9		SK (2, 7)
#define SK_RETURN	SK (6, 0)
#define SK_SEMICOLON	SK (6, 5)
#define SK_COLON	SK (6, 6)
#define SK_EDIT		SK (6, 7)
#define SK_SPACE	SK (7, 0)
#define SK_SYMBOL	SK (7, 1)
#define SK_COMMA	SK (7, 5)
#define SK_PERIOD	SK (7, 6)
#define SK_INV		SK (7, 7)
#define SK_CONTROL	SK (8, 0)
#define SK_UP		SK (8, 1)
#define SK_DOWN		SK (8, 2)
#define SK_LEFT		SK (8, 3)
#define SK_RIGHT	SK (8, 4)
#define SK_NONE		0xFF

#define WITH_SHIFT	0x80		// (con SHIFT o con SYMBOL)
#define WITH_SYMBOL	0x100

// las letras y los números, donde en el Spectrum
static const u8 Letters[26] =
{
	SK (1, 0), SK (7, 4), SK (0, 3), SK (1, 2), SK (2, 2), SK (1, 3), SK (1, 4), SK (6, 4), SK (5, 2),
	SK (6, 3), SK (6, 2), SK (6, 1), SK (7, 2), SK (7, 3), SK (5, 1), SK (5, 0), SK (2, 0), SK (2, 3),
	SK (1, 1), SK (2, 4), SK (5, 3), SK (0, 4), SK (2, 1), SK (0, 2), SK (5, 4), SK (0, 1)
};
#define LETTER(c)	Letters[(c) - 'A']
static const u8 Digits[10] =		// 0-9
{
	SK (4, 0), SK (3, 0), SK (3, 1), SK (3, 2), SK (3, 3), SK (3, 4), SK (4, 4), SK (4, 3), SK (4, 2), SK (4, 1)
};
static const u8 FKeys[10] =		// F0-F9
{
	SK_F0, SK (0, 5), SK (0, 6), SK (0, 7), SK (1, 5), SK (1, 6), SK (1, 7), SK (2, 5), SK (2, 6), SK (2, 7)
};

static inline void Press (u8 Matrix[9], unsigned nKey)
{
	Matrix[(nKey >> 3) & 15] |= 1 << (nKey & 7);
}

// Una tecla con lo suyo (WITH_SHIFT, WITH_SYMBOL)
static void PressWith (u8 Matrix[9], unsigned nKey)
{
	Press (Matrix, nKey & 0x7F);
	if (nKey & WITH_SHIFT)
	{
		Press (Matrix, SK_SHIFT);
	}
	if (nKey & WITH_SYMBOL)
	{
		Press (Matrix, SK_SYMBOL);
	}
}

// Los signos del teclado del PC (en español, como CZXKeyboard), sin y con
// Mayúsculas. Los demás, en la tecla que les queda
struct TSAMSymbol { u8 nHID; u16 nPlain, nShifted; };
static const TSAMSymbol Symbols[] =
{
	{0x2D, WITH_SHIFT | SK (4, 3), WITH_SYMBOL | SK (0, 2)},	// ' ?
	{0x2E, SK_EQUALS, WITH_SHIFT | SK_EQUALS},			// = _
	{0x2F, WITH_SYMBOL | SK (2, 3), WITH_SYMBOL | SK (1, 3)},	// [ {
	{0x30, SK_PLUS, WITH_SHIFT | SK_PLUS},				// + *
	{0x31, WITH_SYMBOL | SK (2, 4), WITH_SYMBOL | SK (1, 4)},	// ] }
	{0x32, WITH_SYMBOL | SK (2, 4), WITH_SYMBOL | SK (1, 4)},
	{0x33, SK_SEMICOLON, SK_COLON},					// ; :
	{0x34, SK_QUOTES, WITH_SHIFT | SK_QUOTES},			// " `
	{0x35, WITH_SHIFT | SK_INV, WITH_SYMBOL | SK (4, 1)},		// \ |
	{0x36, SK_COMMA, SK_SEMICOLON},					// , ;
	{0x37, SK_PERIOD, SK_COLON},					// . :
	{0x38, SK_MINUS, WITH_SHIFT | SK_EQUALS},			// - _
	{0x64, WITH_SYMBOL | SK (2, 0), WITH_SYMBOL | SK (2, 1)},	// < >
	{0x54, WITH_SHIFT | SK_MINUS, WITH_SHIFT | SK_MINUS},		// numérico /
	{0x55, WITH_SHIFT | SK_PLUS, WITH_SHIFT | SK_PLUS},		// *
	{0x56, SK_MINUS, SK_MINUS},					// -
	{0x57, SK_PLUS, SK_PLUS},					// +
	{0x63, SK_PERIOD, SK_PERIOD},					// .
};

// Las demás, que no cambian con Mayúsculas
static const struct { u8 nHID; u8 nKey, nWith; } OtherKeys[] =
{
	{HID_KEY_ENTER, SK_RETURN, SK_NONE},
	{0x58, SK_RETURN, SK_NONE},			// Enter numérico
	{HID_KEY_SPACE, SK_SPACE, SK_NONE},
	{HID_KEY_BACKSPACE, SK_DELETE, SK_NONE},
	{0x4C, SK_DELETE, SK_SHIFT},			// Supr: borra a la derecha
	{HID_KEY_ESC, SK_ESC, SK_NONE},
	{HID_KEY_TAB, SK_TAB, SK_NONE},
	{0x39, SK_CAPS, SK_NONE},			// Bloq Mayús
	{0x49, SK_INV, SK_NONE},			// Insert
	{0x65, SK_EDIT, SK_NONE},			// Menú
	{HID_KEY_HOME, SK_LEFT, SK_CONTROL},
	{HID_KEY_END, SK_RIGHT, SK_CONTROL},
	{HID_KEY_UP, SK_UP, SK_NONE},
	{HID_KEY_DOWN, SK_DOWN, SK_NONE},
	{HID_KEY_LEFT, SK_LEFT, SK_NONE},
	{HID_KEY_RIGHT, SK_RIGHT, SK_NONE},
};

CSAMKeyboard::CSAMKeyboard (CZXKeyboard *pKeyboard)
:	m_pKeyboard (pKeyboard)
{
	ReleasePCKeys ();
}

void CSAMKeyboard::ReleasePCKeys (void)
{
	for (unsigned i = 0; i < 9; i++)
	{
		m_PC[i] = 0;
	}
}

void CSAMKeyboard::SetCaptured (boolean bCaptured)
{
	m_pKeyboard->SetCaptured (bCaptured);	// (los mandos)
}

void CSAMKeyboard::ReleaseAll (void)
{
	ReleasePCKeys ();
	m_pKeyboard->ReleaseAll ();
}

unsigned CSAMKeyboard::JoystickOf (unsigned nPlayer) const
{
	TJoystickMode Mode = PlayerMode (nPlayer), Other = PlayerMode (nPlayer ^ 1);
	if (Mode == JoystickSinclair1 || Mode == JoystickSinclair2)
	{
		return Mode == JoystickSinclair1 ? 0 : 1;
	}
	if ((Other == JoystickSinclair1 && nPlayer == 0) || (Other == JoystickSinclair2 && nPlayer == 1))
	{
		return nPlayer ^ 1;			// el suyo lo tiene el compañero
	}
	return nPlayer;
}

void CSAMKeyboard::PressJoystick (u8 Matrix[9], unsigned nJoystick, u8 nState)
{
	// izquierda, derecha, abajo, arriba y disparo
	static const u8 Keys[2][5] = {{6, 7, 8, 9, 0}, {1, 2, 3, 4, 5}};
	const u8 *pKeys = Keys[nJoystick];
	if (nState & JOY_LEFT)			Press (Matrix, Digits[pKeys[0]]);
	if (nState & JOY_RIGHT)			Press (Matrix, Digits[pKeys[1]]);
	if (nState & JOY_DOWN)			Press (Matrix, Digits[pKeys[2]]);
	if (nState & JOY_UP)			Press (Matrix, Digits[pKeys[3]]);
	if (nState & (JOY_FIRE | JOY_FIRE2))	Press (Matrix, Digits[pKeys[4]]);
}

void CSAMKeyboard::SetPCKeys (u8 nModifiers, const u8 RawKeys[6])
{
	u8 Matrix[9] = {0, 0, 0, 0, 0, 0, 0, 0, 0};
	boolean bJoystick = CursorsAreJoystick ();
	u8 nJoy = 0;				// los cursores, si son un joystick
	auto Fires = [&] (TRoleKey Key) { return bJoystick && m_pKeyboard->GetEffectiveRole (Key) == KeyRoleFire; };
	boolean bShift = (nModifiers & (HID_MOD_LSHIFT | HID_MOD_RSHIFT)) != 0;
	boolean bShiftUsed = FALSE;		// la Mayúscula era del signo
	for (unsigned i = 0; i < 6; i++)
	{
		u8 nKey = RawKeys[i];
		if (nKey >= 0x04 && nKey <= 0x1D)
		{
			Press (Matrix, Letters[nKey - 0x04]);
		}
		else if (nKey >= 0x1E && nKey <= 0x27)
		{
			Press (Matrix, Digits[(nKey - 0x1E + 1) % 10]);
		}
		else if (nKey >= 0x59 && nKey <= 0x62)	// teclado numérico: F1-F9 y F0
		{
			Press (Matrix, FKeys[(nKey - 0x59 + 1) % 10]);
		}
		else if (nKey >= HID_KEY_F1 && nKey <= HID_KEY_F1 + 9)
		{
			// F1-F9 y F0 (F10) con una tecla Windows, para los teclados
			// sin numérico; sin ella son del emulador (HandleKeyEvent)
			if (nModifiers & (HID_MOD_LGUI | HID_MOD_RGUI))
			{
				Press (Matrix, FKeys[(nKey - HID_KEY_F1 + 1) % 10]);
			}
		}
		else if (bJoystick && (nKey == HID_KEY_UP || nKey == HID_KEY_DOWN || nKey == HID_KEY_LEFT || nKey == HID_KEY_RIGHT))
		{
			nJoy |=   nKey == HID_KEY_UP ? JOY_UP : nKey == HID_KEY_DOWN ? JOY_DOWN
				: nKey == HID_KEY_LEFT ? JOY_LEFT : JOY_RIGHT;
		}
		else if (nKey == HID_KEY_TAB && Fires (RoleKeyTab))
		{
			nJoy |= JOY_FIRE;
		}
		else if (nKey != 0)
		{
			for (const auto &S : Symbols)
			{
				if (S.nHID == nKey)
				{
					PressWith (Matrix, bShift ? S.nShifted : S.nPlain);
					bShiftUsed = bShift;
				}
			}
			for (const auto &O : OtherKeys)
			{
				if (O.nHID == nKey)
				{
					Press (Matrix, O.nKey);
					if (O.nWith != SK_NONE)
					{
						Press (Matrix, O.nWith);
					}
				}
			}
		}
	}
	if (bShift && !bShiftUsed)
	{
		Press (Matrix, SK_SHIFT);
	}
	if (nModifiers & HID_MOD_LCTRL)
	{
		Press (Matrix, SK_SYMBOL);
	}
	if (nModifiers & HID_MOD_RCTRL)
	{
		if (Fires (RoleKeyRightCtrl))
		{
			nJoy |= JOY_FIRE;
		}
		else
		{
			Press (Matrix, SK_CONTROL);
		}
	}
	// (las teclas Windows aquí no disparan: con F1-F10 son las F del SAM)
	if ((nModifiers & HID_MOD_RALT) && Fires (RoleKeyAltGr))
	{
		nJoy |= JOY_FIRE;
	}
	PressJoystick (Matrix, JoystickOf (0), nJoy);
	for (unsigned i = 0; i < 9; i++)
	{
		m_PC[i] = Matrix[i];
	}
}

void CSAMKeyboard::FromSpectrum (const u8 Spectrum[8], u8 Matrix[9])
{
	// SYMBOL SHIFT y una tecla: el signo que da en el Spectrum. (0: con
	// SYMBOL, la misma: lo que tenga en el SAM)
	static const u16 Signs[8][5] =
	{
		{0, SK_COLON, WITH_SYMBOL | SK (6, 1), WITH_SYMBOL | SK (0, 2), WITH_SHIFT | SK_MINUS},	// CS, Z : X £ C ? V /
		{0, 0, 0, 0, 0},									// A S D F G
		{0, 0, 0, WITH_SYMBOL | SK (2, 0), WITH_SYMBOL | SK (2, 1)},				// Q W E R < T >
		{WITH_SHIFT | SK (3, 0), WITH_SHIFT | SK (3, 1), WITH_SHIFT | SK (3, 2),		// ! @ #
		 WITH_SHIFT | SK (3, 3), WITH_SHIFT | SK (3, 4)},					// $ %
		{WITH_SHIFT | SK_EQUALS, WITH_SHIFT | SK (4, 1), WITH_SHIFT | SK (4, 2),		// 0 _ 9 ) 8 (
		 WITH_SHIFT | SK (4, 3), WITH_SHIFT | SK (4, 4)},					// 7 ' 6 &
		{SK_QUOTES, SK_SEMICOLON, 0, WITH_SYMBOL | SK (2, 4), WITH_SYMBOL | SK (2, 3)},	// P " O ; I U ] Y [
		{0, SK_EQUALS, SK_PLUS, SK_MINUS, 0},							// ENTER L = K + J - H ^
		{0, 0, SK_PERIOD, SK_COMMA, WITH_SHIFT | SK_PLUS},					// SP, SS, M . N , B *
	};
	// CAPS SHIFT y una tecla
	static const struct { u8 nFrom, nTo; } Caps[] =
	{
		{SK (3, 0), SK_EDIT}, {SK (3, 1), SK_CAPS}, {SK (3, 2), SK_TAB}, {SK (3, 3), SK_INV},
		{SK (3, 4), SK_LEFT}, {SK (4, 4), SK_DOWN}, {SK (4, 3), SK_UP}, {SK (4, 2), SK_RIGHT},
		{SK (4, 0), SK_DELETE}, {SK (7, 0), SK_ESC},
	};

	memset (Matrix, 0, 9);
	boolean bCS = (Spectrum[0] & 0x01) != 0, bSS = (Spectrum[7] & 0x02) != 0;
	boolean bPlain = TRUE;			// CAPS SHIFT y SYMBOL SHIFT van tal cual
	for (unsigned nRow = 0; nRow < 8; nRow++)
	{
		u8 nBits = Spectrum[nRow] & 0x1F;
		if (nRow == 0)
		{
			nBits &= ~0x01;
		}
		if (nRow == 7)
		{
			nBits &= ~0x02;
		}
		for (unsigned nBit = 0; nBits != 0; nBit++, nBits >>= 1)
		{
			if (!(nBits & 1))
			{
				continue;
			}
			unsigned nKey = SK (nRow, nBit);
			if (bCS && bSS)
			{
				if (nRow == 3 || nRow == 4)	// F0-F9
				{
					for (unsigned i = 0; i < 10; i++)
					{
						if (Digits[i] == nKey)
						{
							nKey = FKeys[i];
							break;
						}
					}
				}
				else
				{
					Press (Matrix, SK_CONTROL);
				}
				bPlain = FALSE;
			}
			else if (bSS && Signs[nRow][nBit] != 0)
			{
				PressWith (Matrix, Signs[nRow][nBit]);
				bPlain = FALSE;
				continue;
			}
			else if (bCS)
			{
				for (const auto &C : Caps)
				{
					if (C.nFrom == nKey)
					{
						nKey = C.nTo;
						bPlain = FALSE;
						break;
					}
				}
			}
			Press (Matrix, nKey);
		}
	}
	if (bPlain)
	{
		if (bCS)
		{
			Press (Matrix, SK_SHIFT);
		}
		if (bSS)
		{
			Press (Matrix, SK_SYMBOL);
		}
	}
}

void CSAMKeyboard::Read (u8 Matrix[9]) const
{
	u8 Spectrum[8];
	for (unsigned i = 0; i < 8; i++)
	{
		Spectrum[i] = ~m_pKeyboard->ReadPort ((u8) ~(1 << i)) & 0x1F;
	}
	FromSpectrum (Spectrum, Matrix);
	// los que van por un puerto no existen aquí: a los joysticks del SAM (los
	// que son teclas ya vienen en la matriz)
	for (unsigned i = 0; i < 2; i++)
	{
		TJoystickMode Mode = PlayerMode (i);
		if (Mode == JoystickKempston || Mode == JoystickFuller || Mode == JoystickTimex)
		{
			PressJoystick (Matrix, JoystickOf (i), m_pKeyboard->GetPlayerJoystick (i));
		}
	}
	for (unsigned i = 0; i < 9; i++)
	{
		Matrix[i] |= m_PC[i];
	}
}

////////////////////////////////////////////////////////////////////////////////

CSAMCoupe::CSAMCoupe (CZXKeyboard *pKeyboard)
:	m_Keyboard (pKeyboard),
	m_CPU (this),
	m_pDebug (0),
	m_pWatch (0),
	m_bFrameOpen (FALSE),
	m_nDebugFrames (0),
	m_bSID (TRUE),
	m_bBlueAlpha (TRUE),
	m_bROM (FALSE),
	m_nPages (SAM_PAGES),
	m_pExtRAM (0),
	m_nExtPages (0),
	m_bExactSpeed (FALSE),
	m_nLMPR (0),
	m_nHMPR (0),
	m_nVMPR (0),
	m_nLEPR (0),
	m_nHEPR (0),
	m_nBorder (0),
	m_nLine (0xFF),
	m_nAttr (0),
	m_nHPEN (0),
	m_nTstates (0),
	m_nFrameStart (0),
	m_FDC1 (SAM_CLOCK),
	m_FDC2 (SAM_CLOCK),
	m_bDiskAccel (FALSE),
	m_pBootDOS (0),
	m_bBootDOSIn (FALSE),
	m_nROMBoot (0),
	m_nBootFrames (0),
	m_pTape (0),
	m_pEarInput (0),
	m_pSaveHandler (0),
	m_TapeMode (TapeModeFlash),
	m_bTapeHeld (FALSE),
	m_nTapeFrames (0),
	m_nTapeReads (0),
	m_nTapePC (0),
	m_nTapePort (0),
	m_nROMLoadStart (0),
	m_nROMLoadExit (0),
	m_nROMLoadFail (0),
	m_nROMSave (0),
	m_pPorts (pKeyboard),
	m_nMouseAt (0),
	m_nMouseByte (0),
	m_nMouseX (0),
	m_nMouseY (0),
	m_nMouseReadX (0),
	m_nMouseReadY (0),
	m_nMIDIInt (MIDI_IDLE),
	m_bMIDIOut (FALSE),
	m_nMIDIIn (0),
	m_nMIDIOut (0),
	m_nAsicWake (0),
	m_nKeysAt (0),
	m_nResets (0),
	m_nFlash (0),
	m_bFlash (FALSE),
	m_nLineStart (0),
	m_bLineVisible (FALSE),
	m_nDrawLine (0),
	m_nDrawCell (0)
{
	m_pFDC[0] = &m_FDC1;
	m_pFDC[1] = &m_FDC2;
	m_pDisk[0] = m_pDisk[1] = 0;
	m_DiskName[0][0] = m_DiskName[1][0] = '\0';
	m_AtomName[0] = '\0';
	m_bDiskWanted[0] = m_bDiskWanted[1] = FALSE;
	memset (m_ROM, 0xFF, sizeof m_ROM);
	memset (m_NoRead, 0xFF, sizeof m_NoRead);
	memset (m_CLUT, 0, sizeof m_CLUT);
	memset (m_Keys, 0, sizeof m_Keys);
	memset (m_Mouse, 0xFF, sizeof m_Mouse);
	memset (m_TapeRegs, 0, sizeof m_TapeRegs);
	m_pRAM = new u8[SAM_PAGES * SAM_PAGE_SIZE];
	m_pFront = new TPixel[SCREEN_WIDTH * SCREEN_HEIGHT];
	m_pBack = new TPixel[SCREEN_WIDTH * SCREEN_HEIGHT];
	m_pFrontWide = new TWideLines;
	m_pBackWide = new TWideLines;
	memset (m_pFront, 0, SCREEN_WIDTH * SCREEN_HEIGHT * sizeof (TPixel));
	memset (m_pBack, 0, SCREEN_WIDTH * SCREEN_HEIGHT * sizeof (TPixel));
	memset (m_pFrontWide, 0, sizeof *m_pFrontWide);
	memset (m_pBackWide, 0, sizeof *m_pBackWide);
	for (unsigned i = 0; i < 128; i++)
	{
		m_RGB[i] = RGB565 (ColorRGB (i));
	}
	for (unsigned i = 0; i < 16; i++)
	{
		m_Color[i] = m_RGB[0];
	}
	ConfigureAudio ();
	PowerOn ();
}

CSAMCoupe::~CSAMCoupe (void)
{
	delete m_pDisk[0];
	delete m_pDisk[1];
	delete m_pBootDOS;
	delete [] m_pRAM;
	delete [] m_pExtRAM;
	delete [] m_pFront;
	delete [] m_pBack;
	delete m_pFrontWide;
	delete m_pBackWide;
}

void CSAMCoupe::SetROM (const u8 *pROM, boolean bPowerOn)
{
	m_bROM = pROM != 0;
	if (pROM != 0)
	{
		memcpy (m_ROM, pROM, SAM_ROM_SIZE);
		// BOOTNR: CALL BOOTEX; RST 8; DEFB 80; RET (D8DF en la 3.0)
		m_nROMBoot = 0;
		for (unsigned i = 0x4000; i + 6 <= SAM_ROM_SIZE; i++)
		{
			if (m_ROM[i] == 0xCD && m_ROM[i + 3] == 0xCF && m_ROM[i + 4] == 0x80 && m_ROM[i + 5] == 0xC9)
			{
				m_nROMBoot = m_ROM[i + 1] | m_ROM[i + 2] << 8;
				break;
			}
		}
	}
	else
	{
		memset (m_ROM, 0xFF, sizeof m_ROM);
	}
	FindTapeROM ();
	if (bPowerOn)
	{
		PowerOn ();
	}
}

void CSAMCoupe::SetRAMSize (unsigned nKB)
{
	m_nPages = nKB <= 256 ? 16 : 32;
	PowerOn ();
}

void CSAMCoupe::ConfigureExternalRAM (unsigned nMB)
{
	unsigned nPages = (nMB < SAM_MAX_EXT_MB ? nMB : SAM_MAX_EXT_MB) * SAM_PAGES_PER_MB;
	if (nPages == m_nExtPages)
	{
		return;
	}
	delete [] m_pExtRAM;
	m_pExtRAM = nPages != 0 ? new u8[nPages * SAM_PAGE_SIZE] : 0;
	m_nExtPages = m_pExtRAM != 0 ? nPages : 0;
}

void CSAMCoupe::SetExternalRAM (unsigned nMB)
{
	ConfigureExternalRAM (nMB);
	PowerOn ();
}

void CSAMCoupe::ConfigureAudio (void)
{
	m_Audio.Configure (GetClockFreq (), 0);
	m_Audio.SetSAA (&m_SAA);
	m_Audio.SetChip (m_bSID ? &m_SID : 0);
	m_Audio.SetSampler (m_BlueAlpha.GetData ());
}

void CSAMCoupe::SetSID (boolean bOn, boolean b8580)
{
	if (m_SID.Is8580 () != b8580)
	{
		m_SID.SetModel8580 (b8580);
	}
	if (bOn != m_bSID)
	{
		m_bSID = bOn;
		m_SID.Reset ();
		m_Audio.SetChip (bOn ? &m_SID : 0);
	}
}

void CSAMCoupe::SetBlueAlpha (boolean bOn)
{
	if (bOn != m_bBlueAlpha)
	{
		m_bBlueAlpha = bOn;
		m_BlueAlpha.Reset ();
		m_Audio.SetSampler (0);
	}
}

const TFileType *CSAMCoupe::GetFileTypes (void) const
{
	return SAMFileTypes;
}

// Los 128 colores: verde, rojo y azul con dos bits cada uno (los bits 2, 1 y 0
// valen 2; los 6, 5 y 4, 4) y el bit 3, que suma 1 a los tres (de 0 a 7)
////////////////////////////////////////////////////////////////////////////////
// Los disquetes

// Los errores y las llamadas al DOS de la ROM van por RST 8, con su código
// detrás. Aquí solo se mira al llegar a esa dirección
uint8_t CSAMCoupe::breakpoint (uint16_t address, uint8_t opcode)
{
	if (address >= 0xC000)				// la cinta (ROM1: samtape.cpp)
	{
		return   m_nSection[3] == SectionROM1 && TapeTrap (address)
		       ? m_pRead[m_CPU.getRegPC () >> 14][m_CPU.getRegPC () & 0x3FFF] : opcode;
	}
	if (address != 0x0008 || (m_nLMPR & 0x20) || m_pBootDOS == 0)
	{
		return opcode;
	}
	u16 nSP = m_CPU.getRegSP ();
	u16 nFrom = m_pRead[nSP >> 14][nSP & 0x3FFF];
	nSP++;
	nFrom |= m_pRead[nSP >> 14][nSP & 0x3FFF] << 8;
	nSP++;
	if (nFrom >= 0x4000 && !(nFrom >= 0xC000 && (m_nLMPR & 0x40)))
	{
		return opcode;				// (no viene de la ROM)
	}

	if (m_bBootDOSIn)				// ya se ha cargado, o tampoco: el suyo
	{
		RemoveBootDOS ();
		return opcode;
	}
	u8 nCode = m_pRead[nFrom >> 14][nFrom & 0x3FFF];
	if (   m_nROMBoot == 0 || m_pDisk[0] == 0
	    || !(nCode == ERROR_NO_DOS || (nCode == ERROR_LOADING && IsDiskBusy ())))
	{
		return opcode;
	}
	m_bBootDOSIn = TRUE;
	m_FDC1.SetDisk (m_pBootDOS, Now ());
	m_CPU.setRegSP (nSP);
	m_CPU.setRegPC (m_nROMBoot);
	return m_pRead[m_nROMBoot >> 14][m_nROMBoot & 0x3FFF];
}

void CSAMCoupe::RemoveBootDOS (void)
{
	if (m_bBootDOSIn)
	{
		m_bBootDOSIn = FALSE;
		m_FDC1.SetDisk (m_pDisk[0], Now ());
	}
}

void CSAMCoupe::SetBootDOS (const u8 *pCode, unsigned nSize, const char *pName)
{
	RemoveBootDOS ();
	delete m_pBootDOS;
	m_pBootDOS = 0;
	if (pCode != 0)
	{
		m_pBootDOS = new CRawFloppy;
		if (!m_pBootDOS->LoadCode (pCode, nSize, pName, FALSE))
		{
			delete m_pBootDOS;
			m_pBootDOS = 0;
		}
	}
	m_CPU.setBreakpointAddress (0x0008, m_pBootDOS != 0);
}

void CSAMCoupe::SetDisk (unsigned nUnit, CRawFloppy *pDisk)
{
	if (nUnit == 0)
	{
		RemoveBootDOS ();
	}
	m_pFDC[nUnit]->SetDisk (pDisk, Now ());
	delete m_pDisk[nUnit];
	m_pDisk[nUnit] = pDisk;
}

const char *CSAMCoupe::InsertDisk (unsigned nUnit, const u8 *pData, unsigned nSize, boolean bProgram)
{
	if (nUnit >= SAM_DRIVES)
	{
		return N_("Unidad incorrecta");
	}
	CRawFloppy *pDisk = new CRawFloppy;
	const char *pError;
	if (bProgram)			// (AUTO...: así también lo arrancan los DOS)
	{
		pError = pDisk->LoadCode (pData, nSize, "autoExec", TRUE) ? 0 : N_("El programa no cabe en un disquete");
	}
	else
	{
		pError = pDisk->Load (pData, nSize);
	}
	if (pError != 0)
	{
		delete pDisk;
		return pError;
	}
	SetDisk (nUnit, pDisk);
	return 0;
}

boolean CSAMCoupe::InsertBlankDisk (unsigned nUnit)
{
	if (nUnit >= SAM_DRIVES)
	{
		return FALSE;
	}
	CRawFloppy *pDisk = new CRawFloppy;
	if (!pDisk->LoadBlank ())
	{
		delete pDisk;
		return FALSE;
	}
	SetDisk (nUnit, pDisk);
	return TRUE;
}

void CSAMCoupe::EjectDisk (unsigned nUnit)
{
	if (HasDisk (nUnit))
	{
		SetDisk (nUnit, 0);
	}
}

void CSAMCoupe::BootDisk (void)
{
	Reset ();
	m_nBootFrames = BOOT_FRAMES;
}

boolean CSAMCoupe::IsDiskSpinning (void) const
{
	return (m_pDisk[0] != 0 && m_FDC1.IsMotorOn ()) || (m_pDisk[1] != 0 && m_FDC2.IsMotorOn ());
}

boolean CSAMCoupe::IsDiskBusy (void) const
{
	for (unsigned i = 0; i < SAM_DRIVES; i++)
	{
		u64 nLast = m_pFDC[i]->GetLastUse ();
		if (m_pDisk[i] != 0 && nLast != 0 && Now () - nLast < SAM_CLOCK * 3 / 10)
		{
			return TRUE;
		}
	}
	return FALSE;
}

u32 CSAMCoupe::ColorRGB (u8 nColor)
{
	unsigned nHalf = (nColor >> 3) & 1;
	unsigned nRed = ((nColor & 0x02) ? 2 : 0) | ((nColor & 0x20) ? 4 : 0) | nHalf;
	unsigned nGreen = ((nColor & 0x04) ? 2 : 0) | ((nColor & 0x40) ? 4 : 0) | nHalf;
	unsigned nBlue = ((nColor & 0x01) ? 2 : 0) | ((nColor & 0x10) ? 4 : 0) | nHalf;
	return (nRed * 255 + 3) / 7 << 16 | (nGreen * 255 + 3) / 7 << 8 | (nBlue * 255 + 3) / 7;
}

////////////////////////////////////////////////////////////////////////////////
// La memoria

void CSAMCoupe::UpdatePaging (void)
{
	int Page[4];
	Page[0] = m_nLMPR & 0x20 ? m_nLMPR & 0x1F : (int) SectionROM0;
	Page[1] = (m_nLMPR + 1) & 0x1F;
	if (m_nHMPR & 0x80)			// la memoria externa, la haya o no
	{
		Page[2] = SectionExt + m_nLEPR;
		Page[3] = SectionExt + m_nHEPR;
	}
	else
	{
		Page[2] = m_nHMPR & 0x1F;
		Page[3] = m_nLMPR & 0x40 ? (int) SectionROM1 : (m_nHMPR + 1) & 0x1F;
	}

	for (unsigned i = 0; i < 4; i++)
	{
		m_nSection[i] = Page[i];
		m_bWait[i] = Page[i] < SAM_PAGES;	// (también la que falta en el de 256K)
		m_pWrite[i] = m_NoWrite;
		if (Page[i] == SectionROM0 || Page[i] == SectionROM1)
		{
			m_pRead[i] = m_ROM + (Page[i] == SectionROM1 ? SAM_PAGE_SIZE : 0);
		}
		else if (Page[i] < (int) m_nPages)
		{
			m_pWrite[i] = m_pRAM + Page[i] * SAM_PAGE_SIZE;
			m_pRead[i] = m_pWrite[i];
		}
		else if (Page[i] >= SectionExt && Page[i] < SectionExt + (int) m_nExtPages)
		{
			m_pWrite[i] = m_pExtRAM + (Page[i] - SectionExt) * SAM_PAGE_SIZE;
			m_pRead[i] = m_pWrite[i];
		}
		else
		{
			m_pRead[i] = m_NoRead;
		}
	}
	if (m_nLMPR & 0x80)			// la zona A, protegida
	{
		m_pWrite[0] = m_NoWrite;
	}
}

void CSAMCoupe::UpdateContention (void)
{
	m_bWaitMode1 = (m_nVMPR & 0x60) == 0;
	m_bWaitScreen = !IsScreenOff ();
}

// El acceso, a los 2 t-states de empezar el ciclo, espera al hueco de la CPU:
// 1 de cada 8 con el ASIC dibujando, 1 de cada 4 si no. Avanza hasta él
CPU_INLINE void CSAMCoupe::WaitRAM (uint16_t nAddress)
{
	m_nTstates += 2;
	if (!m_bWait[nAddress >> 14])
	{
		return;
	}
	int nInLine = m_nTstates - m_nLineStart;
	while (nInLine >= SAM_LINE_TSTATES)
	{
		nInLine -= SAM_LINE_TSTATES;
		m_nLineStart += SAM_LINE_TSTATES;
		m_bLineVisible =    m_nLineStart >= SAM_TOP_LINES * SAM_LINE_TSTATES
				 && m_nLineStart < (SAM_TOP_LINES + SAM_SCREEN_LINES) * SAM_LINE_TSTATES;
	}
	int nMask = 3;
	if (m_bWaitScreen)
	{
		nInLine += 4;
		if (m_bLineVisible && nInLine >= 128 && nInLine < SAM_LINE_TSTATES)
		{
			nMask = 7;
		}
		else if (m_bWaitMode1 && !((nInLine >= SAM_LINE_TSTATES ? nInLine - SAM_LINE_TSTATES : nInLine) & 0x40))
		{
			nMask = 7;
		}
	}
	m_nTstates += nMask - ((m_nTstates + 2) & nMask);
}

// Escribir (la CPU o el depurador): si es lo que se ve, primero se dibuja con
// lo de antes hasta donde va el haz
void CSAMCoupe::WriteRAM (uint16_t nAddress, u8 nValue)
{
	unsigned nSection = nAddress >> 14;
	unsigned nOffset = nAddress & 0x3FFF;
	int nPage = m_nSection[nSection] - (int) ScreenPage ();
	if (nPage == 0 || nPage == 1)
	{
		unsigned nFirst = SAM_SCREEN_LINES, nLast = 0;	// las líneas en las que sale
		if (m_nVMPR & 0x40)		// modos 3 y 4: 24K, 128 bytes por línea
		{
			nFirst = nLast = (nOffset + nPage * SAM_PAGE_SIZE) >> 7;
		}
		else if (nPage == 0 && (m_nVMPR & 0x20))	// modo 2: los atributos, a 2000
		{
			if ((nOffset & 0x1FFF) < 0x1800)
			{
				nFirst = nLast = (nOffset & 0x1FFF) >> 5;
			}
		}
		else if (nPage == 0 && nOffset < 0x1800)	// modo 1
		{
			nFirst = nLast = ((nOffset >> 5) & 0xC0) | ((nOffset >> 2) & 0x38) | ((nOffset >> 8) & 7);
		}
		else if (nPage == 0 && nOffset < 0x1B00)
		{
			nFirst = ((nOffset - 0x1800) >> 5) << 3;
			nLast = nFirst + 7;
		}
		if (   nFirst < SAM_SCREEN_LINES
		    && SAM_TOP_LINES + nLast >= m_nDrawLine
		    && (int) ((SAM_TOP_LINES + nFirst) * SAM_LINE_TSTATES + SAM_VIDEO_DELAY) <= m_nTstates)
		{
			RenderTo (m_nTstates);
		}
	}
	m_pWrite[nSection][nOffset] = nValue;
}

void CSAMCoupe::WriteMemory (u16 nAddress, u8 nValue)
{
	WriteRAM (nAddress, nValue);
}

////////////////////////////////////////////////////////////////////////////////
// La imagen: por celdas de 8 t-states, hasta donde va el haz, cada vez que
// cambia algo que se ve

const u8 *CSAMCoupe::ScreenData (void) const
{
	static const u8 Empty[2 * SAM_PAGE_SIZE] = {0};	// (en el de 256K, una página que no hay)
	unsigned nPage = ScreenPage ();
	return nPage < m_nPages ? m_pRAM + nPage * SAM_PAGE_SIZE : Empty;
}

void CSAMCoupe::RenderTo (int nTstates)
{
	int nPos = nTstates - SAM_VIDEO_DELAY;
	if (nPos <= 0)
	{
		return;
	}
	unsigned nLine = (unsigned) nPos / SAM_LINE_TSTATES;
	unsigned nCell = (unsigned) nPos % SAM_LINE_TSTATES / SAM_CELL_TSTATES;
	while (m_nDrawLine < nLine && m_nDrawLine < SAM_LINES)
	{
		if (m_nDrawCell < SAM_CELLS)
		{
			RenderCells (m_nDrawLine, m_nDrawCell, SAM_CELLS);
		}
		m_nDrawLine++;
		m_nDrawCell = 0;
	}
	if (m_nDrawLine == nLine && nLine < SAM_LINES && nCell > m_nDrawCell)
	{
		RenderCells (nLine, m_nDrawCell, nCell);
		m_nDrawCell = nCell;
	}
}

void CSAMCoupe::FillCells (unsigned nLine, unsigned nFrom, unsigned nTo, TPixel nColor)
{
	unsigned y = nLine - FIRST_LINE;
	TPixel *p = m_pBack + y * SCREEN_WIDTH + nFrom * 8;
	for (unsigned i = (nTo - nFrom) * 8; i > 0; i--)
	{
		*p++ = nColor;
	}
	if (m_pBackWide->Wide[y])
	{
		TPixel *w = m_pBackWide->Pixels[nLine - SAM_TOP_LINES];
		for (unsigned x = nFrom < SAM_BORDER_CELLS ? 0 : (nFrom - SAM_BORDER_CELLS) * 16;
		     x < WIDE_WIDTH && (int) x < ((int) nTo - SAM_BORDER_CELLS) * 16; x++)
		{
			w[x] = nColor;
		}
	}
}

void CSAMCoupe::PixelCell (unsigned nLine, unsigned nCell, const TPixel Colors[8])
{
	unsigned y = nLine - FIRST_LINE;
	memcpy (m_pBack + y * SCREEN_WIDTH + nCell * 8, Colors, 8 * sizeof (TPixel));
	if (m_pBackWide->Wide[y])
	{
		TPixel *w = m_pBackWide->Pixels[nLine - SAM_TOP_LINES] + (nCell - SAM_BORDER_CELLS) * 16;
		for (unsigned i = 0; i < 8; i++)
		{
			w[2 * i] = w[2 * i + 1] = Colors[i];
		}
	}
}

// Una celda del modo 3. La línea pasa a ser de 512, con lo que ya llevara
void CSAMCoupe::WideCell (unsigned nLine, unsigned nCell, const TPixel Colors[16])
{
	unsigned y = nLine - FIRST_LINE;
	TPixel *w = m_pBackWide->Pixels[nLine - SAM_TOP_LINES];
	if (!m_pBackWide->Wide[y])
	{
		m_pBackWide->Wide[y] = 1;
		const TPixel *p = m_pBack + y * SCREEN_WIDTH + BORDER_LEFT;
		for (unsigned i = 0; i < 256; i++)
		{
			w[2 * i] = w[2 * i + 1] = p[i];
		}
	}
	memcpy (w + (nCell - SAM_BORDER_CELLS) * 16, Colors, 16 * sizeof (TPixel));
	TPixel *p = m_pBack + y * SCREEN_WIDTH + nCell * 8;	// (reducida: debajo de los menús)
	for (unsigned i = 0; i < 8; i++)
	{
		p[i] = Colors[2 * i];
	}
}

void CSAMCoupe::RenderCells (unsigned nLine, unsigned nFrom, unsigned nTo)
{
	if (nLine < FIRST_LINE)
	{
		return;
	}
	if (nFrom == 0)
	{
		m_pBackWide->Wide[nLine - FIRST_LINE] = 0;
	}
	if (IsScreenOff ())
	{
		FillCells (nLine, nFrom, nTo, m_RGB[0]);
		return;
	}
	TPixel nBorder = m_Color[((m_nBorder & 0x20) >> 2) | (m_nBorder & 7)];
	if (nLine < SAM_TOP_LINES || nLine >= SAM_TOP_LINES + SAM_SCREEN_LINES)
	{
		FillCells (nLine, nFrom, nTo, nBorder);
		return;
	}
	if (nFrom < SAM_BORDER_CELLS)
	{
		FillCells (nLine, nFrom, nTo < SAM_BORDER_CELLS ? nTo : SAM_BORDER_CELLS, nBorder);
	}

	unsigned nFirst = nFrom < SAM_BORDER_CELLS ? SAM_BORDER_CELLS : nFrom;
	unsigned nEnd = nTo < SCREEN_CELLS_END ? nTo : SCREEN_CELLS_END;
	unsigned n = nLine - SAM_TOP_LINES;
	const u8 *pData = ScreenData ();
	switch (m_nVMPR & 0x60)
	{
	case 0x00:
	case 0x20:
	{
		const u8 *pBits, *pAttr;
		if (m_nVMPR & 0x20)
		{
			pBits = pData + n * 32;
			pAttr = pBits + 0x2000;
		}
		else
		{
			pBits = pData + (((n & 0xC0) << 5) | ((n & 0x38) << 2) | ((n & 7) << 8));
			pAttr = pData + 0x1800 + (n >> 3) * 32;
		}
		for (unsigned c = nFirst; c < nEnd; c++)
		{
			u8 nBits = pBits[c - SAM_BORDER_CELLS];
			u8 nAttr = pAttr[c - SAM_BORDER_CELLS];
			TPixel nInk = m_Color[((nAttr >> 3) & 8) | (nAttr & 7)];
			TPixel nPaper = m_Color[(nAttr >> 3) & 15];
			if (m_bFlash && (nAttr & 0x80))
			{
				nBits = ~nBits;
			}
			TPixel Colors[8];
			for (unsigned b = 0; b < 8; b++)
			{
				Colors[b] = nBits & (0x80 >> b) ? nInk : nPaper;
			}
			PixelCell (nLine, c, Colors);
		}
		break;
	}

	case 0x40:
	{
		// los 4 colores, de los 16, los elige HMPR; el 1 y el 2, cambiados
		const TPixel *pSet = m_Color + ((m_nHMPR & 0x60) >> 3);
		const TPixel Set[4] = {pSet[0], pSet[2], pSet[1], pSet[3]};
		for (unsigned c = nFirst; c < nEnd; c++)
		{
			const u8 *p = pData + n * 128 + (c - SAM_BORDER_CELLS) * 4;
			TPixel Colors[16];
			for (unsigned i = 0; i < 16; i++)
			{
				Colors[i] = Set[(p[i >> 2] >> (6 - 2 * (i & 3))) & 3];
			}
			WideCell (nLine, c, Colors);
		}
		break;
	}

	default:
		for (unsigned c = nFirst; c < nEnd; c++)
		{
			const u8 *p = pData + n * 128 + (c - SAM_BORDER_CELLS) * 4;
			TPixel Colors[8];
			for (unsigned i = 0; i < 4; i++)
			{
				Colors[2 * i] = m_Color[p[i] >> 4];
				Colors[2 * i + 1] = m_Color[p[i] & 15];
			}
			PixelCell (nLine, c, Colors);
		}
		break;
	}

	if (nTo > SCREEN_CELLS_END)
	{
		FillCells (nLine, nFrom > SCREEN_CELLS_END ? nFrom : SCREEN_CELLS_END, nTo, nBorder);
	}
}

// Los cuatro bytes que lee el ASIC en este momento (en los modos 1 y 2, el
// dibujo dos veces y el atributo otras dos)
void CSAMCoupe::AsicData (u8 Data[4]) const
{
	int nLine = m_nTstates / SAM_LINE_TSTATES - SAM_TOP_LINES;
	int nCell = m_nTstates % SAM_LINE_TSTATES / SAM_CELL_TSTATES - 2 * SAM_BORDER_CELLS;
	if (nCell < 0)
	{
		nLine--;
		nCell = 31;
	}
	if (nLine < 0 || nLine >= SAM_SCREEN_LINES)
	{
		nLine = SAM_SCREEN_LINES - 1;
		nCell = 31;
	}
	const u8 *pData = ScreenData ();
	if (m_nVMPR & 0x40)
	{
		memcpy (Data, pData + nLine * 128 + nCell * 4, 4);
	}
	else if (m_nVMPR & 0x20)
	{
		Data[0] = Data[1] = pData[nLine * 32 + nCell];
		Data[2] = Data[3] = pData[0x2000 + nLine * 32 + nCell];
	}
	else
	{
		Data[0] = Data[1] = pData[(((nLine & 0xC0) << 5) | ((nLine & 0x38) << 2) | ((nLine & 7) << 8)) + nCell];
		Data[2] = Data[3] = pData[0x1800 + (nLine >> 3) * 32 + nCell];
	}
}

// Al pasar de los modos 1 y 2 a los 3 y 4 (o al revés) a mitad de la imagen,
// en una celda se ven los datos del modo de antes mezclados como los mezcla
// el ASIC (lo averiguó Dave Laundon)
void CSAMCoupe::ModeArtefact (u8 nNewVMPR)
{
	int nPos = m_nTstates - SAM_VIDEO_DELAY;
	if (!((m_nVMPR ^ nNewVMPR) & 0x40) || nPos < 0)
	{
		return;
	}
	unsigned nLine = (unsigned) nPos / SAM_LINE_TSTATES;
	unsigned nCell = (unsigned) nPos % SAM_LINE_TSTATES / SAM_CELL_TSTATES;
	if (   nLine < SAM_TOP_LINES || nLine >= SAM_TOP_LINES + SAM_SCREEN_LINES
	    || nCell < SAM_BORDER_CELLS || nCell >= SCREEN_CELLS_END
	    || nLine != m_nDrawLine || nCell != m_nDrawCell)
	{
		return;
	}
	u8 b[4], a[4];
	AsicData (b);
	if (m_nVMPR & 0x40)
	{
		a[0] = a[1] = (b[0] & 0x80) | ((b[0] << 3) & 0x40) | ((b[1] >> 2) & 0x20) | ((b[1] << 1) & 0x10)
			    | ((b[2] >> 4) & 0x08) | ((b[2] >> 1) & 0x04) | ((b[3] >> 6) & 0x02) | (b[3] & 0x01);
		a[2] = a[3] = b[2];
	}
	else
	{
		a[0] = (b[0] & 0x77) | (b[0] & 0x80) | ((b[0] >> 3) & 0x08);
		a[1] = (b[1] & 0x77) | ((b[1] << 2) & 0x80) | ((b[1] >> 1) & 0x08);
		a[2] = (b[2] & 0x77) | ((b[0] << 4) & 0x80) | ((b[0] << 1) & 0x08);
		a[3] = (b[3] & 0x77) | ((b[1] << 6) & 0x80) | ((b[1] << 3) & 0x08);
	}

	TPixel Colors[16];
	if (!(nNewVMPR & 0x40))
	{
		TPixel nInk = m_Color[((a[2] >> 3) & 8) | (a[2] & 7)], nPaper = m_Color[(a[2] >> 3) & 15];
		for (unsigned i = 0; i < 8; i++)
		{
			boolean bInk = ((a[0] & (0x80 >> i)) != 0) != (m_bFlash && (a[2] & 0x80));
			Colors[i] = bInk ? nInk : nPaper;
		}
		PixelCell (nLine, nCell, Colors);
	}
	else if (nNewVMPR & 0x20)
	{
		for (unsigned i = 0; i < 4; i++)
		{
			Colors[2 * i] = m_Color[a[i] >> 4];
			Colors[2 * i + 1] = m_Color[a[i] & 15];
		}
		PixelCell (nLine, nCell, Colors);
	}
	else
	{
		static const u8 Order[4] = {0, 2, 1, 3};
		const TPixel *pSet = m_Color + ((m_nHMPR & 0x60) >> 3);
		for (unsigned i = 0; i < 16; i++)
		{
			Colors[i] = pSet[Order[(a[i >> 2] >> (6 - 2 * (i & 3))) & 3]];
		}
		WideCell (nLine, nCell, Colors);
	}
	m_nDrawCell++;
}

////////////////////////////////////////////////////////////////////////////////
// El cuadro

void CSAMCoupe::PowerOn (void)
{
	// la RAM al encender: 128 bytes a 0 y 128 a FF, alternados
	auto Fill = [] (u8 *p, unsigned nPages)
	{
		for (unsigned i = 0; i < nPages * SAM_PAGE_SIZE; i += 256)
		{
			memset (p + i, 0x00, 128);
			memset (p + i + 128, 0xFF, 128);
		}
	};
	Fill (m_pRAM, SAM_PAGES);
	Fill (m_pExtRAM, m_nExtPages);
	Reset ();
}

void CSAMCoupe::Reset (void)
{
	m_bFrameOpen = FALSE;
	m_nDebugFrames = 0;
	m_CPU.reset ();
	m_nLMPR = m_nHMPR = m_nVMPR = m_nLEPR = m_nHEPR = 0;
	for (unsigned i = 0; i < SAM_DRIVES; i++)
	{
		m_pFDC[i]->Sync (Now ());
		m_pFDC[i]->Reset ();
	}
	m_AtomLite.Reset ();
	RemoveBootDOS ();
	m_nFrameStart += m_nTstates;		// (el disco sigue girando)
	m_nBootFrames = 0;
	m_nBorder = 0;
	UpdatePaging ();
	UpdateContention ();
	m_nTstates = 0;
	m_nLineStart = 0;
	m_bLineVisible = FALSE;
	m_nDrawLine = 0;
	m_nDrawCell = 0;
	m_nKeysAt = -KEYS_TSTATES;
	m_nAsicWake = SAM_ASIC_STARTUP;
	m_Audio.Reset ();
	m_Audio.SetBeeper (0);
	m_SAA.Reset ();
	m_SID.Reset ();
	m_BlueAlpha.Reset ();
	m_nMIDIInt = MIDI_IDLE;
	m_nMouseByte = 0;
	m_nResets++;
}

void CSAMCoupe::RunFrame (void)
{
	if (m_pDebug != 0)
	{
		m_pDebug->SetRegReader (DebugReg, this);
		m_pDebug->SetPortNamer (DebugPortName, this);
	}
	if (m_bFrameOpen && m_pDebug != 0)
	{
		m_pDebug->SkipNext ();
	}
	if (!m_bFrameOpen)
	{
		m_Audio.SetFrameStart (m_nFrameStart);	// (la cinta va con el tiempo de siempre)
	}
	m_bFrameOpen = TRUE;
	while (m_nTstates < SAM_FRAME_TSTATES)
	{
		if (   m_pDebug != 0 && m_pDebug->IsArmed ()
		    && m_pDebug->Check (m_CPU.getRegPC (), m_CPU.getRegSP (), m_nTstates, BankOf, (CDebugTarget *) this))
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

	RenderTo (SAM_FRAME_TSTATES + SAM_VIDEO_DELAY);
	// nuestra imagen tiene cuatro líneas más por debajo: del borde
	for (unsigned y = SAM_LINES - FIRST_LINE; y < SCREEN_HEIGHT; y++)
	{
		memcpy (m_pBack + y * SCREEN_WIDTH, m_pBack + (SAM_LINES - FIRST_LINE - 1) * SCREEN_WIDTH,
			SCREEN_WIDTH * sizeof (TPixel));
	}
	TPixel *p = m_pFront;
	m_pFront = m_pBack;
	m_pBack = p;
	TWideLines *w = m_pFrontWide;
	m_pFrontWide = m_pBackWide;
	m_pBackWide = w;
	m_nDrawLine = 0;
	m_nDrawCell = 0;

	if (++m_nFlash % 16 == 0)
	{
		m_bFlash = !m_bFlash;
	}

	m_Audio.EndFrame (SAM_FRAME_TSTATES);
	EndTapeFrame ();
	for (unsigned i = 0; i < SAM_DRIVES; i++)
	{
		m_pFDC[i]->Sync (Now ());
	}
	if (m_nBootFrames > 0 && (--m_nBootFrames == 0 || m_FDC1.IsBusy ()))
	{
		m_nBootFrames = 0;		// ya va (o no hay manera)
	}
	m_nTstates -= SAM_FRAME_TSTATES;
	m_nFrameStart += SAM_FRAME_TSTATES;
	m_nLineStart -= SAM_FRAME_TSTATES;
	m_nKeysAt -= SAM_FRAME_TSTATES;
	m_nMIDIInt = m_nMIDIInt < -MIDI_BUSY_TSTATES + SAM_FRAME_TSTATES ? (int) MIDI_IDLE : m_nMIDIInt - SAM_FRAME_TSTATES;
	if (m_nAsicWake > 0)
	{
		m_nAsicWake -= SAM_FRAME_TSTATES;
	}
}

////////////////////////////////////////////////////////////////////////////////
// El Z80

CPU_INLINE uint8_t CSAMCoupe::fetchOpcode (uint16_t address)
{
	WaitRAM (address);
	u8 nOpcode = m_pRead[address >> 14][address & 0x3FFF];
	m_nTstates += 2;
	if (m_pWatch != 0)
	{
		m_pWatch->Access (WATCH_EXEC, address, nOpcode);
	}
	return nOpcode;
}

CPU_INLINE uint8_t CSAMCoupe::peek8 (uint16_t address)
{
	WaitRAM (address);
	u8 nValue = m_pRead[address >> 14][address & 0x3FFF];
	m_nTstates += 1;
	if (m_pWatch != 0)
	{
		m_pWatch->Access (WATCH_READ, address, nValue);
	}
	return nValue;
}

void CSAMCoupe::poke8 (uint16_t address, uint8_t value)
{
	WaitRAM (address);
	if (m_pWatch != 0)
	{
		m_pWatch->Access (WATCH_WRITE, address, value);
	}
	WriteRAM (address, value);
	m_nTstates += 1;
}

uint16_t CSAMCoupe::peek16 (uint16_t address)
{
	u8 nLow = peek8 (address);
	return nLow | (peek8 (address + 1) << 8);
}

void CSAMCoupe::poke16 (uint16_t address, RegisterPair word)
{
	poke8 (address, word.byte8.lo);
	poke8 (address + 1, word.byte8.hi);
}

// F9: las INT que hay ahora (a 0): la del cuadro (bit 3) y la de línea (0)
u8 CSAMCoupe::Status (void) const
{
	return IntStatus ();
}

CPU_INLINE bool CSAMCoupe::isActiveINT (void)
{
	return (IntStatus () & 0x1F) != 0x1F;
}

CPU_INLINE u8 CSAMCoupe::IntStatus (void) const
{
	u8 nStatus = 0x1F;
	if (m_nTstates < SAM_INT_TSTATES || m_nTstates >= SAM_FRAME_TSTATES)	// (o la del siguiente)
	{
		nStatus &= ~0x08;
	}
	if (   m_nLine < SAM_SCREEN_LINES
	    && (unsigned) (m_nTstates - (m_nLine + SAM_TOP_LINES) * SAM_LINE_TSTATES) < SAM_INT_TSTATES)
	{
		nStatus &= ~0x01;
	}
	if ((unsigned) (m_nTstates - m_nMIDIInt) < MIDI_INT_TSTATES)
	{
		nStatus &= ~0x10;
	}
	return nStatus;
}

// El ratón: nueve valores de cuatro bits, uno en cada lectura de la fila FF: dos
// de cortesía, los botones (a 0 los pulsados: izquierdo, central y derecho), Y
// (12 bits, hacia arriba) y X. Tras el último sigue por el segundo. Lo que se
// mueve entre una vuelta y otra se guarda, hasta 127
u8 CSAMCoupe::ReadMouse (void)
{
	if (Now () - m_nMouseAt >= MOUSE_RESET_TSTATES)
	{
		m_nMouseByte = 0;
	}
	m_nMouseAt = Now ();

	if (m_nMouseByte == 2)
	{
		auto Travel = [] (int nTotal, int *pCounted)
		{
			int n = (int) ((u32) nTotal - (u32) *pCounted);
			int nLimited = n > 127 ? 127 : n < -127 ? -127 : n;
			*pCounted = (int) ((u32) nTotal - (u32) nLimited);	// (lo de más se pierde)
			return nLimited;
		};
		m_nMouseReadX = Travel (m_pPorts->GetMouseTravelX (), &m_nMouseX);
		m_nMouseReadY = Travel (m_pPorts->GetMouseTravelY (), &m_nMouseY);
		unsigned nButtons = m_pPorts->GetMouseButtons ();
		m_Mouse[2] = ~((nButtons & 1) | ((nButtons & 4) >> 1) | ((nButtons & 2) << 1));
		m_Mouse[3] = m_nMouseReadY >> 8;
		m_Mouse[4] = m_nMouseReadY >> 4;
		m_Mouse[5] = m_nMouseReadY;
		m_Mouse[6] = m_nMouseReadX >> 8;
		m_Mouse[7] = m_nMouseReadX >> 4;
		m_Mouse[8] = m_nMouseReadX;
	}
	u8 nValue = m_Mouse[m_nMouseByte] | 0xF0;
	if (++m_nMouseByte == 9)			// leído entero: contado
	{
		m_nMouseByte = 1;
		m_nMouseX = (int) ((u32) m_nMouseX + (u32) m_nMouseReadX);
		m_nMouseY = (int) ((u32) m_nMouseY + (u32) m_nMouseReadY);
	}
	return nValue;
}

unsigned CSAMCoupe::ReadMIDI (u8 *pBuffer, unsigned nMax)
{
	unsigned n = 0, nIn = __atomic_load_n (&m_nMIDIIn, __ATOMIC_ACQUIRE);
	while (n < nMax && m_nMIDIOut != nIn)
	{
		pBuffer[n++] = m_MIDI[m_nMIDIOut & (SAM_MIDI_BUFFER - 1)];
		m_nMIDIOut = m_nMIDIOut + 1;
	}
	return n;
}

// El lápiz óptico: aun sin lápiz, por dónde va el haz (hay programas que lo
// usan para sincronizarse)
u8 CSAMCoupe::LightPen (boolean bLine) const
{
	int nLine = m_nTstates / SAM_LINE_TSTATES, nInLine = m_nTstates % SAM_LINE_TSTATES;
	boolean bScreen = nLine >= SAM_TOP_LINES && nLine < SAM_TOP_LINES + SAM_SCREEN_LINES;
	if (bLine)
	{
		return bScreen && (nLine != SAM_TOP_LINES || nInLine >= 128) ? nLine - SAM_TOP_LINES : SAM_SCREEN_LINES;
	}
	if (IsScreenOff () || !bScreen || nInLine < 128)
	{
		return m_nBorder & 1;
	}
	u8 b[4], nBit;
	AsicData (b);
	if (!(m_nVMPR & 0x40))
	{
		boolean bInk = ((b[0] & 0x40) != 0) != (m_bFlash && (b[2] & 0x80));
		nBit = (b[2] >> (bInk ? 0 : 3)) & 1;
	}
	else
	{
		nBit = m_nVMPR & 0x20 ? b[0] & 1 : ((b[0] >> 1) | (b[0] >> 3)) & 1;
	}
	return ((nInLine - 128) & 0xFC) | nBit;
}

uint8_t CSAMCoupe::inPort (uint16_t port)
{
	m_nTstates += 3;
	u8 nLow = port & 0xFF, nHigh = port >> 8;
	if (nLow >= 0xF8)
	{
		m_nTstates += 7 - ((m_nTstates + 2) & 7);
	}

	u8 nValue = 0xFF;
	if (nLow >= 0xF8 && m_nTstates < m_nAsicWake)
	{
		nValue = 0x00;			// (el ASIC, aún dormido)
	}
	else switch (nLow)
	{
	case 0xF8:
		if (port & 0x100)
		{
			if (!IsScreenOff ())
			{
				m_nHPEN = LightPen (TRUE);
			}
			nValue = m_nHPEN;
		}
		else
		{
			nValue = LightPen (FALSE) | (IsMIDIBusy () ? 0x02 : 0);
		}
		break;

	case 0xF9:
	case 0xFE:
	{
		if (m_nTstates - m_nKeysAt >= KEYS_TSTATES)
		{
			m_Keyboard.Read (m_Keys);
			if (m_nBootFrames > 0)
			{
				m_Keys[SK_F9 >> 3] |= 1 << (SK_F9 & 7);
			}
			m_nKeysAt = m_nTstates;
		}
		u8 nKeys = 0;
		for (unsigned i = 0; i < 8; i++)
		{
			if (!(nHigh & (1 << i)))
			{
				nKeys |= m_Keys[i];
			}
		}
		if (nLow == 0xF9)
		{
			nValue = (~nKeys & 0xE0) | Status ();
		}
		else
		{
			if (nHigh == 0xFF)	// CONTROL y los cursores
			{
				nKeys = m_Keys[8];
				if (m_pPorts->IsMousePresent ())
				{
					nKeys |= ~ReadMouse ();
				}
			}
			nValue = (~nKeys & 0x1F) | 0x40 | (m_nBorder & 0x80);
			if (m_pTape != 0 && m_pTape->IsInserted ())
			{
				CountTapeRead (port);
			}
			if (m_pTape != 0 && m_pTape->IsPlaying ())
			{
				m_Audio.AdvanceTo (m_nTstates);
				if (!m_pTape->GetEarBit (Now ()))
				{
					nValue &= ~0x40;
				}
			}
			else if (m_pEarInput != 0 && m_pEarInput->IsEnabled () && m_pEarInput->IsActive ())
			{
				if (!m_pEarInput->GetLevel (m_nTstates))	// un casete de verdad
				{
					nValue &= ~0x40;
				}
			}
		}
		break;
	}

	case 0xE0: case 0xE1: case 0xE2: case 0xE3:	// los disquetes
	case 0xE4: case 0xE5: case 0xE6: case 0xE7:
	case 0xF0: case 0xF1: case 0xF2: case 0xF3:
	case 0xF4: case 0xF5: case 0xF6: case 0xF7:
		// (con BootDisk, el Atom Lite no contesta: la ROM se iría al disco duro)
		nValue =   (nLow & 0x10) && HasAtomLite ()
			 ? m_nBootFrames > 0 ? 0 : m_AtomLite.Read (nLow & 7)
			 : m_pFDC[(nLow >> 4) & 1]->Read (nLow & 3, Now ());
		break;

	case 0x7F:
		if (m_bBlueAlpha && CBlueAlpha::IsPort (port))
		{
			nValue = m_BlueAlpha.Read (port, Now ());
		}
		break;

	case 0xFA:	nValue = m_nLMPR;		break;
	case 0xFB:	nValue = m_nHMPR;		break;
	case 0xFC:	nValue = m_nVMPR | 0x80;	break;

	case 0xFF:					// el atributo que lee el ASIC
		if (!IsScreenOff ())
		{
			u8 b[4];
			AsicData (b);
			m_nAttr = b[2];
		}
		nValue = m_nAttr;
		break;

	case 0xFD:					// MIDI In: no hay nada
		nValue = 0x00;
		break;

	default:
		break;
	}

	m_nTstates += 1;
	if (m_pWatch != 0)
	{
		m_pWatch->Access (WATCH_IN, port, nValue);
	}
	return nValue;
}

void CSAMCoupe::OutBorder (u8 nValue)
{
	u8 nChanged = m_nBorder ^ nValue;
	boolean bOff = (nChanged & 0x80) && (m_nVMPR & 0x40);	// apaga o enciende la pantalla
	if (bOff || (nChanged & 0x27))
	{
		RenderTo (m_nTstates);
	}
	if (bOff && !(m_nBorder & 0x80))	// apagada, estos puertos se quedan como están
	{
		u8 b[4];
		AsicData (b);
		m_nAttr = b[2];
		m_nHPEN = LightPen (TRUE);
	}
	if (nChanged & 0x10)
	{
		m_Audio.AdvanceTo (m_nTstates);
		m_Audio.SetBeeper (nValue & 0x10 ? BEEPER_LEVEL : 0);
	}
	m_nBorder = nValue;
	UpdateContention ();
	// al encenderla, una celda sale del color del borde
	if (bOff && !(nValue & 0x80) && m_nDrawLine >= FIRST_LINE && m_nDrawLine < SAM_LINES && m_nDrawCell < SAM_CELLS)
	{
		FillCells (m_nDrawLine, m_nDrawCell, m_nDrawCell + 1, m_Color[((nValue & 0x20) >> 2) | (nValue & 7)]);
		m_nDrawCell++;
	}
}

void CSAMCoupe::OutHMPR (u8 nValue)
{
	if ((m_nVMPR & 0x60) == 0x40 && ((m_nHMPR ^ nValue) & 0x60))
	{
		RenderTo (m_nTstates);		// (los colores del modo 3)
	}
	m_nHMPR = nValue;
	UpdatePaging ();
}

void CSAMCoupe::RestoreBeeper (void)
{
	m_Audio.SetBeeper (m_nBorder & 0x10 ? BEEPER_LEVEL : 0);
}

// El modo cambia al momento si entra o sale de los modos 3 y 4; entre el 1 y
// el 2, y la página, una celda más tarde
void CSAMCoupe::OutVMPR (u8 nValue)
{
	nValue &= 0x7F;
	u8 nChanged = m_nVMPR ^ nValue;
	if (nChanged & 0x60)
	{
		if ((m_nVMPR | nValue) & 0x40)
		{
			RenderTo (m_nTstates);
			u8 nMode = (nValue & 0x60) | (m_nVMPR & 0x1F);
			ModeArtefact (nMode);
			m_nVMPR = nMode;
		}
		else
		{
			RenderTo (m_nTstates + SAM_CELL_TSTATES);
			m_nVMPR = nValue;
		}
	}
	if (nChanged & 0x1F)
	{
		RenderTo (m_nTstates + SAM_CELL_TSTATES);
		m_nVMPR = nValue;
	}
	UpdateContention ();
}

void CSAMCoupe::outPort (uint16_t port, uint8_t value)
{
	if (m_pWatch != 0)
	{
		m_pWatch->Access (WATCH_OUT, port, value);
	}
	m_nTstates += 3;
	u8 nLow = port & 0xFF;
	if (nLow >= 0xF8)
	{
		m_nTstates += 7 - ((m_nTstates + 2) & 7);
	}

	if (nLow < 0xF8 || m_nTstates >= m_nAsicWake)	// (el ASIC dormido no hace caso)
	{
		switch (nLow)
		{
		case 0x80:
			m_nLEPR = value;
			UpdatePaging ();
			break;

		case 0x81:
			m_nHEPR = value;
			UpdatePaging ();
			break;

		case 0x7F:				// el Blue Alpha Sampler
			if (m_bBlueAlpha && CBlueAlpha::IsPort (port) && m_BlueAlpha.Write (port, value, Now ()))
			{
				m_Audio.AdvanceTo (m_nTstates);
				m_Audio.SetSampler (value);
			}
			break;

		case 0xD4:				// el SID (no en el modo 1: los programas del Spectrum)
			if (m_bSID && (m_nVMPR & 0x60) != 0)
			{
				m_Audio.AdvanceTo (m_nTstates);
				m_SID.Write (port >> 8, value, m_nTstates);
			}
			break;

		case 0xE0: case 0xE1: case 0xE2: case 0xE3:	// los disquetes
		case 0xE4: case 0xE5: case 0xE6: case 0xE7:
		case 0xF0: case 0xF1: case 0xF2: case 0xF3:
		case 0xF4: case 0xF5: case 0xF6: case 0xF7:
		{
			if ((nLow & 0x10) && HasAtomLite ())
			{
				m_AtomLite.Write (nLow & 7, value);
				break;
			}
			CWD1772 *pFDC = m_pFDC[(nLow >> 4) & 1];
			pFDC->SetSide ((nLow >> 2) & 1, Now ());
			pFDC->Write (nLow & 3, value, Now ());
			break;
		}

		case 0xF8:				// la CLUT: el registro, en A8-A11
		{
			unsigned nIndex = (port >> 8) & 15;
			if (m_CLUT[nIndex] != (value & 0x7F))
			{
				RenderTo (m_nTstates);
				m_CLUT[nIndex] = value & 0x7F;
				m_Color[nIndex] = m_RGB[value & 0x7F];
			}
			break;
		}

		case 0xF9:
			m_nLine = value;
			break;

		case 0xFA:
			m_nLMPR = value;
			UpdatePaging ();
			break;

		case 0xFB:
			OutHMPR (value);
			break;

		case 0xFC:
			OutVMPR (value);
			break;

		case 0xFE:
			OutBorder (value);
			break;

		case 0xFD:				// MIDI Out
			if (!IsMIDIBusy ())		// (mientras sale uno, no hace caso)
			{
				// acaba en un múltiplo de 32; la INT, un poco antes
				m_nMIDIInt = ((m_nTstates + MIDI_BYTE_TSTATES + 16 + 31) & ~31) - 16 - 32 - MIDI_INT_TSTATES + 1;
				if (m_bMIDIOut && m_nMIDIIn - m_nMIDIOut < SAM_MIDI_BUFFER)
				{
					m_MIDI[m_nMIDIIn & (SAM_MIDI_BUFFER - 1)] = value;
					__atomic_store_n (&m_nMIDIIn, m_nMIDIIn + 1, __ATOMIC_RELEASE);
				}
			}
			break;

		case 0xFF:				// el SAA1099
			m_Audio.AdvanceTo (m_nTstates);
			if (port & 0x100)
			{
				m_SAA.WriteAddress (value, m_nTstates);
			}
			else
			{
				m_SAA.WriteData (value, m_nTstates);
			}
			break;

		default:
			break;
		}
	}
	m_nTstates += 1;
}

////////////////////////////////////////////////////////////////////////////////
// El depurador de la web

void CSAMCoupe::DebugPoke (uint16_t nAddress, int nBank, uint8_t nValue)
{
	u8 *pPage = nBank >= 0 ? DebugPage (nBank) : 0;
	if (pPage != 0)
	{
		RenderTo (m_nTstates);
		pPage[nAddress & 0x3FFF] = nValue;
	}
	else
	{
		WriteRAM (nAddress, nValue);
	}
}

unsigned CSAMCoupe::DebugRegions (TDebugRegion *pRegions, unsigned nMax) const
{
	unsigned n = 0;
	int nScreen = (int) ScreenPage ();
	for (unsigned i = 0; i < 4 && n < nMax; i++)
	{
		int nPage = BankOfSection (i);
		boolean bROM = nPage == SectionROM0 || nPage == SectionROM1;
		boolean bRAM = !bROM && DebugPage (nPage) != 0;
		pRegions[n++] = {(uint16_t) (i * SAM_PAGE_SIZE), SAM_PAGE_SIZE, bROM ? "rom" : bRAM ? "ram" : "none",
				 bROM ? nPage - SectionROM0 : bRAM ? nPage : -1, m_pWrite[i] == m_NoWrite,
				 bRAM && (nPage == nScreen || ((m_nVMPR & 0x40) && nPage == nScreen + 1))};
	}
	return n;
}

unsigned CSAMCoupe::DebugJSON (char *pBuffer, unsigned nSize) const
{
	unsigned n = 0;
	if (nSize > 0) pBuffer[0] = 0;
	DebugJSONAdd (pBuffer, nSize, &n, "\"nb\":%u,\"sam\":1,", m_nPages + m_nExtPages);
	return n;
}

uint16_t CSAMCoupe::DebugReg (unsigned nReg, void *pParam)
{
	const Z80Regs &CPU = ((CSAMCoupe *) pParam)->m_CPU;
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

const char *CSAMCoupe::DebugPortName (uint16_t nPort, unsigned nKind, uint8_t nValue, void *pParam)
{
	// (como los llama su manual técnico: iguales en todos los idiomas)
	switch (nPort & 0xFF)
	{
	case 0x80:	return "LEPR";
	case 0x81:	return "HEPR";
	case 0x7F:	return CBlueAlpha::IsPort (nPort) ? "Blue Alpha" : "none";
	case 0xD4:	return "SID";
	case 0xF8:	return nKind & WATCH_IN ? nPort & 0x100 ? "HPEN" : "LPEN" : "CLUT";
	case 0xF9:	return nKind & WATCH_IN ? "STATUS" : "LINE INT";
	case 0xFA:	return "LMPR";
	case 0xFB:	return "HMPR";
	case 0xFC:	return "VMPR";
	case 0xFD:	return "MIDI";
	case 0xFE:	return nKind & WATCH_IN ? "KEYBOARD" : "BORDER";
	case 0xFF:	return nKind & WATCH_IN ? "ATTRIBUTES" : "SAA1099";
	default:	return (nPort & 0xE8) == 0xE0 ? (nPort & 0x10) && static_cast<CSAMCoupe *> (pParam)->HasAtomLite () ? "Atom Lite" : "WD1772" : "none";
	}
}
