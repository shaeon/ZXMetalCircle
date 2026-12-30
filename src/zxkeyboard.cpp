//
// zxkeyboard.cpp
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "zxkeyboard.h"
#include <circle/util.h>

// Posición en la matriz: (fila << 3) | bit. 0xFF = sin tecla
#define K(row, bit)	(((row) << 3) | (bit))
#define NK		0xFF

#define ZX_CS		K(0, 0)
#define ZX_SS		K(7, 1)
#define ZX_ENTER	K(6, 0)
#define ZX_SPACE	K(7, 0)

// HID 0x04..0x1D: letras a..z
static const u8 LetterMap[26] =
{
	K(1,0), K(7,4), K(0,3), K(1,2), K(2,2), K(1,3), K(1,4), K(6,4),	// a-h
	K(5,2), K(6,3), K(6,2), K(6,1), K(7,2), K(7,3), K(5,1), K(5,0),	// i-p
	K(2,0), K(2,3), K(1,1), K(2,4), K(5,3), K(0,4), K(2,1), K(0,2),	// q-x
	K(5,4), K(0,1)							// y-z
};

// HID 0x1E..0x27: 1..9, 0
static const u8 DigitMap[10] =
{
	K(3,0), K(3,1), K(3,2), K(3,3), K(3,4), K(4,4), K(4,3), K(4,2), K(4,1), K(4,0)
};

#define ZX_0	K(4,0)
#define ZX_1	K(3,0)
#define ZX_2	K(3,1)
#define ZX_5	K(3,4)
#define ZX_6	K(4,4)
#define ZX_7	K(4,3)
#define ZX_8	K(4,2)
#define ZX_9	K(4,1)
#define ZX_B	K(7,4)
#define ZX_C	K(0,3)
#define ZX_J	K(6,3)
#define ZX_K	K(6,2)
#define ZX_M	K(7,2)
#define ZX_N	K(7,3)
#define ZX_O	K(5,1)
#define ZX_P	K(5,0)
#define ZX_R	K(2,3)
#define ZX_T	K(2,4)
#define ZX_V	K(0,4)
#define ZX_Z	K(0,1)

// Teclas de puntuación de un teclado español -> SYMBOL SHIFT + tecla
struct TSymbolKey
{
	u8 nHID;
	u8 nNormal;	// sin mayúsculas
	u8 nShifted;	// con mayúsculas
};

static const TSymbolKey SymbolKeys[] =
{
	{0x2D, ZX_7, ZX_C},	// ' ?
	{0x30, ZX_K, ZX_B},	// + *
	{0x36, ZX_N, ZX_O},	// , ;
	{0x37, ZX_M, ZX_Z},	// . :
	{0x38, ZX_J, ZX_0},	// - _
	{0x64, ZX_R, ZX_T},	// < >
	{0x54, ZX_V, ZX_V},	// keypad /
	{0x55, ZX_B, ZX_B},	// keypad *
	{0x56, ZX_J, ZX_J},	// keypad -
	{0x57, ZX_K, ZX_K},	// keypad +
	{0x63, ZX_M, ZX_M},	// keypad .
};

// Los mismos signos en el ZX81 y el ZX80: con SHIFT (ZX8X_SHIFT) o sin él
// (el «.», que está donde el SYMBOL SHIFT). ROM del ZX81: la tabla de 0x00A5;
// del ZX80, la de 0x0093
#define ZX8X_SHIFT	0x40
#define ZX8X_DOT	ZX_SS
#define S8X(nKey)	((nKey) | ZX8X_SHIFT)

struct TZX8xSymbolKey
{
	u8 nHID;
	u8 nNormal;
	u8 nShifted;
};

static const TZX8xSymbolKey ZX81SymbolKeys[] =
{
	{0x2D, S8X (ZX_P), S8X (ZX_C)},		// ' (como ") ?
	{0x30, S8X (ZX_K), S8X (ZX_B)},		// + *
	{0x36, S8X (ZX8X_DOT), S8X (K(0,2))},	// , ;
	{0x37, ZX8X_DOT, S8X (ZX_Z)},		// . :
	{0x38, S8X (ZX_J), S8X (ZX_J)},		// - _ (como -)
	{0x64, S8X (ZX_N), S8X (ZX_M)},		// < >
	{0x54, S8X (ZX_V), S8X (ZX_V)},		// keypad /
	{0x55, S8X (ZX_B), S8X (ZX_B)},		// keypad *
	{0x56, S8X (ZX_J), S8X (ZX_J)},		// keypad -
	{0x57, S8X (ZX_K), S8X (ZX_K)},		// keypad +
	{0x63, ZX8X_DOT, ZX8X_DOT},		// keypad .
};

// el ZX80: " con SHIFT + Y y * con SHIFT + P; lo demás, como el ZX81
static const TZX8xSymbolKey ZX80SymbolKeys[] =
{
	{0x2D, S8X (K(5,4)), S8X (ZX_C)},	// ' (como ") ?
	{0x30, S8X (ZX_K), S8X (ZX_P)},		// + *
	{0x36, S8X (ZX8X_DOT), S8X (K(0,2))},	// , ;
	{0x37, ZX8X_DOT, S8X (ZX_Z)},		// . :
	{0x38, S8X (ZX_J), S8X (ZX_J)},		// - _
	{0x64, S8X (ZX_N), S8X (ZX_M)},		// < >
	{0x54, S8X (ZX_V), S8X (ZX_V)},		// keypad /
	{0x55, S8X (ZX_P), S8X (ZX_P)},		// keypad *
	{0x56, S8X (ZX_J), S8X (ZX_J)},		// keypad -
	{0x57, S8X (ZX_K), S8X (ZX_K)},		// keypad +
	{0x63, ZX8X_DOT, ZX8X_DOT},		// keypad .
};

CZXKeyboard::CZXKeyboard (void)
:	m_nKeyJoy (0),
	m_KeyLayout (KeyLayoutSpectrum),
	m_JoystickMode (JoystickKempston),
	m_JoystickMode2 (JoystickNone),
	m_CursorMode (CursorBoth),
	m_bBackspaceAsLeft (FALSE),
	m_bCaptured (FALSE)
{
	SetKbdFire (KbdFireWindows);		// TAB modo extendido, Windows y AltGr disparo
	ReleaseAll ();
	m_nHeldFrames = 0;
	for (unsigned i = 0; i < 8; i++)
	{
		m_HeldMatrix[i] = 0;
	}
	for (unsigned i = 0; i < 8; i++)
	{
		m_ScriptMatrix[i] = 0;
	}
	for (unsigned i = 0; i < MAX_GAMEPADS; i++)
	{
		m_PadJoy[i] = 0;
		m_PadPlayer[i] = 0;
		memset ((void *) m_PadKeys[i], 0, sizeof m_PadKeys[i]);
	}

	m_bMousePresent = FALSE;
	m_nMouseX = m_nMouseY = 0;
	m_nMouseTravelX = m_nMouseTravelY = 0;
	m_nMouseSens = 100;
	m_nMouseRestX = m_nMouseRestY = 0;
	m_nMouseWheel = 0x0F;
	m_nMouseButtons = 0;
}

void CZXKeyboard::SetGPIOMatrix (const u8 Matrix[8])
{
	for (unsigned i = 0; i < 8; i++)
	{
		m_GPIOMatrix[i] = Matrix[i];
	}
}

void CZXKeyboard::SetScriptMatrix (const u8 Matrix[8])
{
	for (unsigned i = 0; i < 8; i++)
	{
		m_ScriptMatrix[i] = Matrix[i];
	}
}

u8 CZXKeyboard::MatrixKeyToHID (unsigned nRow, unsigned nBit)
{
	// 0 = sin equivalente; las letras/dígitos se toman de las tablas de arriba
	static const char Keys[8][5] =
	{
		{0,   'z', 'x', 'c', 'v'},
		{'a', 's', 'd', 'f', 'g'},
		{'q', 'w', 'e', 'r', 't'},
		{'1', '2', '3', '4', '5'},
		{'0', '9', '8', '7', '6'},
		{'p', 'o', 'i', 'u', 'y'},
		{'\n', 'l', 'k', 'j', 'h'},
		{' ', 0,   'm', 'n', 'b'},
	};

	if (nRow >= 8 || nBit >= 5)
	{
		return 0;
	}

	char ch = Keys[nRow][nBit];
	if (ch >= 'a' && ch <= 'z')	return 0x04 + ch - 'a';
	if (ch >= '1' && ch <= '9')	return 0x1E + ch - '1';
	if (ch == '0')			return 0x27;
	if (ch == '\n')			return HID_KEY_ENTER;
	if (ch == ' ')			return HID_KEY_SPACE;

	return 0;
}

// Con Alt pulsado las teclas son atajos del emulador: no llegan al Spectrum
void CZXKeyboard::ReleasePCKeys (void)
{
	for (unsigned i = 0; i < 8; i++)
	{
		m_Matrix[i] = 0;
	}
	m_nKeyJoy = 0;
}

void CZXKeyboard::ReleaseAll (void)
{
	for (unsigned i = 0; i < 8; i++)
	{
		m_Matrix[i] = 0;
		m_GPIOMatrix[i] = 0;
	}
	m_nKeyJoy = 0;
}

void CZXKeyboard::SetJoystickMode (TJoystickMode Mode)
{
	m_JoystickMode = Mode;
	ReleaseAll ();
}

void CZXKeyboard::SetJoystickMode2 (TJoystickMode Mode)
{
	m_JoystickMode2 = Mode;
	ReleaseAll ();
}

const char *const JoystickKeys[JoystickModeCount] =
{
	"none", "kempston", "fuller", "sinclair1", "sinclair2", "cursor", "qaop", "timex"
};

boolean CZXKeyboard::CanCombine (TJoystickMode Mode1, TJoystickMode Mode2)
{
	if (Mode1 == JoystickNone || Mode2 == JoystickNone)
	{
		return TRUE;
	}
	if (Mode1 == Mode2)
	{
		return Mode1 == JoystickTimex;		// el Timex tiene dos puertos
	}
	// Cursor (5-8, 0) y Sinclair 1 (6-9, 0) comparten las teclas 6, 7, 8 y 0
	if (   (Mode1 == JoystickCursor && Mode2 == JoystickSinclair1)
	    || (Mode1 == JoystickSinclair1 && Mode2 == JoystickCursor))
	{
		return FALSE;
	}
	return TRUE;
}

void CZXKeyboard::SetPadPlayer (unsigned nIndex, u8 nPlayer)
{
	if (nIndex < MAX_GAMEPADS)
	{
		m_PadPlayer[nIndex] = nPlayer;
	}
}

unsigned CZXKeyboard::PlayerWithMode (TJoystickMode Mode) const
{
	if (m_JoystickMode == Mode)
	{
		return 0;
	}
	if (m_JoystickMode2 == Mode)
	{
		return 1;
	}
	return 2;
}

static inline void Press (u8 Matrix[8], u8 nPos)
{
	if (nPos != NK)
	{
		Matrix[nPos >> 3] |= 1 << (nPos & 7);
	}
}

boolean CZXKeyboard::CursorsAreJoystickOnly (void) const
{
	if (m_JoystickMode == JoystickNone || m_CursorMode == CursorKeysOnly)
	{
		return FALSE;
	}
	if (m_CursorMode == CursorJoystickOnly)
	{
		return TRUE;
	}

	// «both», en el Spectrum: solo joystick, con todos, como ESPectrum (con
	// Mayúsculas, el cursor del Spectrum: ver SetPCKeys). Con un joystick que
	// se lee como teclas, sus teclas se mezclaban con las del cursor (CAPS
	// SHIFT + 5-8): con Sinclair 1, la derecha daba 7 y 8 (derecha y abajo)...
	// (lo vio Rodolfo Guerra en su TK90X); con Kempston, Fuller y Timex, cada
	// dirección pulsaba además CAPS SHIFT y un número, que también lee un
	// juego que mire el teclado (y su programa de prueba encendía tres filas).
	// En el ZX81 y el ZX80, los de puerto (Kempston, Fuller, Timex) van como
	// Cursor (ReadPort): ahí las teclas son las mismas que las del cursor
	// (SHIFT + 5-8) y se dejan las dos cosas, como antes, para poder editar
	// en el BASIC.
	if (m_KeyLayout == KeyLayoutSpectrum)
	{
		return TRUE;
	}
	switch (m_JoystickMode)
	{
	case JoystickSinclair1:
	case JoystickSinclair2:
	case JoystickCursor:
	case JoystickQAOP:
		return TRUE;

	default:
		return FALSE;
	}
}

// Las teclas del PC que van al Spectrum (CHostInput ya ha quitado las del
// emulador y los informes de error): su matriz y el joystick de los cursores
void CZXKeyboard::SetPCKeys (u8 nModifiers, const u8 RawKeys[6])
{
	u8 Matrix[8] = {0, 0, 0, 0, 0, 0, 0, 0};
	boolean bShift = (nModifiers & (HID_MOD_LSHIFT | HID_MOD_RSHIFT)) != 0;
	boolean bSuppressCS = FALSE;
	boolean bJoystick = m_JoystickMode != JoystickNone;

	// Joystick: cursores, el teclado numérico y las teclas de disparo (las
	// que tengan ese papel: tabkey=, winkeys=, rctrlkey=, altgrkey=; por
	// defecto, las teclas Windows y AltGr), que solo disparan cuando los
	// cursores manejan el joystick (GetEffectiveRole)
	boolean bJoyOnly = CursorsAreJoystickOnly ();
	// Mayúsculas + cursor, con los cursores solo joystick: la tecla de cursor
	// del Spectrum (CAPS SHIFT + 5-8), sin el joystick, como ESPectrum. Así se
	// edita en el BASIC sin cambiar de modo (Alt+F4)
	boolean bShiftCursor = bShift && bJoyOnly;
	// Las teclas que se pueden cambiar (tabkey=, winkeys=, rctrlkey=,
	// altgrkey=): lo que hace cada una ahora (GetEffectiveRole)
	u8 nJoyDirs = 0;	// bits JOY_*
	boolean bExtended = FALSE;	// modo extendido
	TKeyRole WinRole = GetEffectiveRole (RoleKeyWindows);
	TKeyRole RCtrlRole = GetEffectiveRole (RoleKeyRightCtrl);
	if (nModifiers & (HID_MOD_LGUI | HID_MOD_RGUI))
	{
		if (WinRole == KeyRoleFire)		nJoyDirs |= 0x10;
		else if (WinRole == KeyRoleExtended)	bExtended = TRUE;
	}
	if (nModifiers & HID_MOD_RCTRL)
	{
		if (RCtrlRole == KeyRoleFire)		nJoyDirs |= 0x10;
		else if (RCtrlRole == KeyRoleExtended)	bExtended = TRUE;
		// (SYMBOL SHIFT: abajo, con el Ctrl izquierdo)
	}
	// AltGr, si es el disparo (CHostInput no lo toma entonces como Alt de
	// los atajos: IsRAltFire)
	if ((nModifiers & HID_MOD_RALT) && GetEffectiveRole (RoleKeyAltGr) == KeyRoleFire)
	{
		nJoyDirs |= 0x10;
	}

	for (unsigned i = 0; i < 6; i++)
	{
		u8 nKey = RawKeys[i];

		if (nKey >= 0x04 && nKey <= 0x1D)
		{
			Press (Matrix, LetterMap[nKey - 0x04]);
		}
		else if (nKey >= 0x1E && nKey <= 0x27)
		{
			Press (Matrix, DigitMap[nKey - 0x1E]);
		}
		else if (nKey >= 0x59 && nKey <= 0x61)	// teclado numérico 1-9
		{
			// con un joystick, el joystick (como ESPectrum, sea cual sea el
			// modo de los cursores): 8 arriba, 2 y 5 abajo, 4 izquierda, 6
			// derecha y 7, 9, 1 y 3 las diagonales; sin joystick, los números
			static const u8 PadDirs[9] =
			{
				0x06, 0x04, 0x05,	// 1 abajo-izquierda, 2 abajo, 3 abajo-derecha
				0x02, 0x04, 0x01,	// 4 izquierda, 5 abajo, 6 derecha
				0x0A, 0x08, 0x09	// 7 arriba-izquierda, 8 arriba, 9 arriba-derecha
			};
			if (bJoystick)
			{
				nJoyDirs |= PadDirs[nKey - 0x59];
			}
			else
			{
				Press (Matrix, DigitMap[nKey - 0x59]);
			}
		}
		else switch (nKey)
		{
		case HID_KEY_ENTER:
		case 0x58:			// Enter numérico
			Press (Matrix, ZX_ENTER);
			break;

		case HID_KEY_SPACE:
			Press (Matrix, ZX_SPACE);
			break;

		case HID_KEY_BACKSPACE:		// DELETE (CAPS SHIFT + 0)
			// En el CP/M de LEC, DELETE es el "rubout" clásico del CP/M 2.2, que
			// borra pero repite en pantalla lo borrado (escribe la palabra al
			// revés). Allí se envía cursor izquierda (CAPS SHIFT + 5), que es el
			// retroceso de verdad.
			Press (Matrix, ZX_CS);
			Press (Matrix, m_bBackspaceAsLeft ? ZX_5 : ZX_0);
			break;

		case HID_KEY_ESC:		// BREAK
			Press (Matrix, ZX_CS);
			Press (Matrix, ZX_SPACE);
			break;

		case HID_KEY_TAB:		// EXTENDED MODE (o el disparo: tabkey=)
			if (GetEffectiveRole (RoleKeyTab) == KeyRoleFire)
			{
				nJoyDirs |= 0x10;
			}
			else
			{
				bExtended = TRUE;
			}
			break;

		case 0x39:			// Bloq Mayús -> CAPS LOCK
			if (m_KeyLayout == KeyLayoutSpectrum)
			{
				Press (Matrix, ZX_CS);
				Press (Matrix, ZX_2);
			}
			break;

		case 0x62:			// 0 del teclado numérico
			if (bJoystick)
			{
				nJoyDirs |= 0x10;
			}
			else
			{
				Press (Matrix, ZX_0);
			}
			break;

		// Cursores del PC: teclas de cursor del Spectrum (CAPS SHIFT + 5/6/7/8)
		// y/o joystick, según el modo (cursors=both|keys|joystick)
		case HID_KEY_RIGHT:
		case HID_KEY_LEFT:
		case HID_KEY_DOWN:
		case HID_KEY_UP:
		{
			static const u8 Dirs[4] = {0x01, 0x02, 0x04, 0x08};
			static const u8 Digit[4] = {ZX_8, ZX_5, ZX_6, ZX_7};
			unsigned i = nKey - HID_KEY_RIGHT;
			boolean bAsKeys = !bJoystick || !bJoyOnly || bShiftCursor;
			boolean bAsJoy = bJoystick && m_CursorMode != CursorKeysOnly && !bShiftCursor;
			if (bAsKeys)
			{
				Press (Matrix, ZX_CS);
				Press (Matrix, Digit[i]);
			}
			if (bAsJoy)
			{
				nJoyDirs |= Dirs[i];
			}
			break;
		}

		default:
			if (m_KeyLayout != KeyLayoutSpectrum)
			{
				const TZX8xSymbolKey *pKeys = m_KeyLayout == KeyLayoutZX80 ? ZX80SymbolKeys : ZX81SymbolKeys;
				for (unsigned j = 0; j < sizeof ZX81SymbolKeys / sizeof ZX81SymbolKeys[0]; j++)
				{
					if (pKeys[j].nHID == nKey)
					{
						u8 nPos = bShift ? pKeys[j].nShifted : pKeys[j].nNormal;
						if (nPos & ZX8X_SHIFT)
						{
							Press (Matrix, ZX_CS);
						}
						Press (Matrix, nPos & ~ZX8X_SHIFT);
						bSuppressCS = TRUE;	// (el SHIFT del PC no cuenta)
						break;
					}
				}
				break;
			}
			for (unsigned j = 0; j < sizeof SymbolKeys / sizeof SymbolKeys[0]; j++)
			{
				if (SymbolKeys[j].nHID == nKey)
				{
					Press (Matrix, ZX_SS);
					Press (Matrix, bShift ? SymbolKeys[j].nShifted : SymbolKeys[j].nNormal);
					bSuppressCS = TRUE;
					break;
				}
			}
			break;
		}
	}

	if (bShift && !bSuppressCS)
	{
		Press (Matrix, ZX_CS);
	}

	if (nModifiers & HID_MOD_LCTRL)
	{
		Press (Matrix, ZX_SS);
	}
	if ((nModifiers & HID_MOD_RCTRL) && RCtrlRole == KeyRoleSymbolShift)
	{
		Press (Matrix, ZX_SS);
	}
	if (bExtended && m_KeyLayout == KeyLayoutSpectrum)	// (el ZX81 no tiene)
	{
		Press (Matrix, ZX_CS);
		Press (Matrix, ZX_SS);
	}

	for (unsigned i = 0; i < 8; i++)
	{
		m_Matrix[i] = Matrix[i];
	}
	m_nKeyJoy = nJoyDirs;
}

// La opción de antes (kbdfire=, hasta la 1.14), en los papeles de las teclas:
// win (la de la 1.13, por defecto): TAB modo extendido, Windows disparo;
// rctrl: el Ctrl derecho disparo y las Windows nada; none: nada dispara (y
// AltGr es el Alt de los atajos); tab (la de la 1.14 en pruebas): TAB
// disparo y las Windows modo extendido
void CZXKeyboard::SetKbdFire (TKbdFire Fire)
{
	m_KeyRole[RoleKeyTab] = Fire == KbdFireTab ? KeyRoleFire : KeyRoleExtended;
	m_KeyRole[RoleKeyWindows] =   Fire == KbdFireWindows ? KeyRoleFire
				    : (Fire == KbdFireTab ? KeyRoleExtended : KeyRoleNone);
	m_KeyRole[RoleKeyRightCtrl] = Fire == KbdFireRightCtrl ? KeyRoleFire : KeyRoleSymbolShift;
	m_KeyRole[RoleKeyAltGr] = Fire == KbdFireNone ? KeyRoleAlt : KeyRoleFire;
}

// «Disparo» solo cuando el teclado maneja un joystick (hay uno y los cursores
// no son «teclas»); si no, cada tecla hace lo suyo
TKeyRole CZXKeyboard::GetEffectiveRole (TRoleKey Key) const
{
	TKeyRole Role = m_KeyRole[Key];
	if (   Role == KeyRoleFire
	    && (m_JoystickMode == JoystickNone || m_CursorMode == CursorKeysOnly))
	{
		static const TKeyRole Own[RoleKeyCount] =
			{KeyRoleExtended, KeyRoleNone, KeyRoleSymbolShift, KeyRoleAlt};
		Role = Own[Key];
	}
	return Role;
}

void CZXKeyboard::SetGamePadState (unsigned nIndex, u8 nState)
{
	if (nIndex < MAX_GAMEPADS)
	{
		m_PadJoy[nIndex] = nState;
	}
}

void CZXKeyboard::SetPadKeys (unsigned nIndex, const u8 Matrix[8])
{
	if (nIndex < MAX_GAMEPADS)
	{
		for (unsigned i = 0; i < 8; i++)
		{
			m_PadKeys[nIndex][i] = Matrix[i];
		}
	}
}

void CZXKeyboard::SetMouseSensitivity (unsigned nPercent)
{
	m_nMouseSens = nPercent < 10 ? 10 : (nPercent > 200 ? 200 : nPercent);
	m_nMouseRestX = m_nMouseRestY = 0;
}

void CZXKeyboard::SetMousePresent (boolean bPresent)
{
	m_bMousePresent = bPresent;
	m_nMouseButtons = 0;
}

void CZXKeyboard::MouseUpdate (unsigned nButtons, int nDX, int nDY, int nWheel)
{
	if (m_bCaptured)
	{
		m_nMouseButtons = 0;
		return;
	}

	// Sensibilidad: el movimiento se multiplica por m_nMouseSens %; lo que
	// sobra se guarda para el siguiente, así que despacio también avanza
	if (m_nMouseSens != 100)
	{
		m_nMouseRestX += nDX * (int) m_nMouseSens;
		m_nMouseRestY += nDY * (int) m_nMouseSens;
		nDX = m_nMouseRestX / 100;
		nDY = m_nMouseRestY / 100;
		m_nMouseRestX -= nDX * 100;
		m_nMouseRestY -= nDY * 100;
	}

	// X crece hacia la derecha; Y crece hacia arriba (en USB crece hacia abajo)
	m_nMouseX = (u8) (m_nMouseX + nDX);
	m_nMouseY = (u8) (m_nMouseY - nDY);
	m_nMouseTravelX = m_nMouseTravelX + (u32) nDX;
	m_nMouseTravelY = m_nMouseTravelY - (u32) nDY;
	m_nMouseWheel = (m_nMouseWheel - nWheel) & 0x0F;
	m_nMouseButtons = nButtons;
}

u8 CZXKeyboard::ReadMouseButtons (void) const
{
	// bit 0 derecho, bit 1 izquierdo, bit 2 central (activos a nivel bajo);
	// bits 4-7: rueda (Kempston Mouse Turbo)
	u8 nValue = (m_nMouseWheel << 4) | 0x0F;
	unsigned nButtons = m_nMouseButtons;
	if (nButtons & 0x01)	nValue &= ~0x02;	// MOUSE_BUTTON_LEFT
	if (nButtons & 0x02)	nValue &= ~0x01;	// MOUSE_BUTTON_RIGHT
	if (nButtons & 0x04)	nValue &= ~0x04;	// MOUSE_BUTTON_MIDDLE
	return nValue;
}

u8 CZXKeyboard::GetJoystickState (unsigned nPlayer) const
{
	if (m_bCaptured || nPlayer > 1)
	{
		return 0;
	}

	u8 nState = nPlayer == 0 ? m_nKeyJoy : 0;	// los cursores, del jugador 1
	for (unsigned i = 0; i < MAX_GAMEPADS; i++)
	{
		if (m_PadPlayer[i] == nPlayer)
		{
			nState |= m_PadJoy[i];
		}
	}
	return nState;
}

boolean CZXKeyboard::IsAnyInput (void) const
{
	for (unsigned r = 0; r < 8; r++)
	{
		if (m_Matrix[r] | m_GPIOMatrix[r])
		{
			return TRUE;
		}
		for (unsigned i = 0; i < MAX_GAMEPADS; i++)
		{
			if (m_PadKeys[i][r])
			{
				return TRUE;
			}
		}
	}
	if (m_nKeyJoy != 0)
	{
		return TRUE;
	}
	for (unsigned i = 0; i < MAX_GAMEPADS; i++)
	{
		if (m_PadJoy[i] != 0)
		{
			return TRUE;
		}
	}
	return FALSE;
}

u8 CZXKeyboard::ReadKempston (void) const
{
	return GetJoystickState (PlayerWithMode (JoystickKempston)) & 0x3F;
}

u8 CZXKeyboard::ReadFuller (void) const
{
	// activo a nivel bajo: arriba 0, abajo 1, izquierda 2, derecha 3, disparo 7
	u8 nJoy = GetJoystickState (PlayerWithMode (JoystickFuller));
	u8 nValue = 0xFF;
	if (nJoy & JOY_UP)			nValue &= ~0x01;
	if (nJoy & JOY_DOWN)			nValue &= ~0x02;
	if (nJoy & JOY_LEFT)			nValue &= ~0x04;
	if (nJoy & JOY_RIGHT)			nValue &= ~0x08;
	if (nJoy & (JOY_FIRE | JOY_FIRE2))	nValue &= ~0x80;
	return nValue;
}

u8 CZXKeyboard::ReadTimex (unsigned nPort) const
{
	boolean b1 = m_JoystickMode == JoystickTimex, b2 = m_JoystickMode2 == JoystickTimex;
	int nPlayer = -1;
	if (nPort == 0)
	{
		nPlayer = b1 ? 0 : (b2 ? 1 : -1);
	}
	else if (b1 && b2)
	{
		nPlayer = 1;
	}
	if (nPlayer < 0)
	{
		return 0;
	}

	u8 nJoy = GetJoystickState (nPlayer);
	u8 nValue = 0;
	if (nJoy & JOY_UP)			nValue |= 0x01;
	if (nJoy & JOY_DOWN)			nValue |= 0x02;
	if (nJoy & JOY_LEFT)			nValue |= 0x04;
	if (nJoy & JOY_RIGHT)			nValue |= 0x08;
	if (nJoy & (JOY_FIRE | JOY_FIRE2))	nValue |= 0x80;
	return nValue;
}

u8 CZXKeyboard::ReadPort (u8 nHighByte) const
{
	u8 Matrix[8];
	for (unsigned nRow = 0; nRow < 8; nRow++)
	{
		Matrix[nRow] = m_Matrix[nRow] | m_GPIOMatrix[nRow] | m_ScriptMatrix[nRow];
		if (m_nHeldFrames != 0)
		{
			Matrix[nRow] |= m_HeldMatrix[nRow];	// Alt+V: varias a la vez
		}
	}

	// Teclas del Spectrum de los perfiles de los mandos (no los de solo menús)
	if (!m_bCaptured)
	{
		for (unsigned i = 0; i < MAX_GAMEPADS; i++)
		{
			if (m_PadPlayer[i] != PAD_MENU_ONLY)
			{
				for (unsigned nRow = 0; nRow < 8; nRow++)
				{
					Matrix[nRow] |= m_PadKeys[i][nRow];
				}
			}
		}
	}

	// Joysticks que se leen como teclas, de los dos jugadores
	for (unsigned nPlayer = 0; nPlayer < 2; nPlayer++)
	{
	u8 nJoy = GetJoystickState (nPlayer);
	if (nJoy != 0)
	{
		// posición en la matriz para: derecha, izquierda, abajo, arriba, disparo, disparo 2
		static const u8 JoyKeys[JoystickModeCount][6] =
		{
			{NK, NK, NK, NK, NK, NK},				// ninguno
			{NK, NK, NK, NK, NK, NK},				// Kempston (puerto)
			{NK, NK, NK, NK, NK, NK},				// Fuller (puerto)
			{ZX_7, ZX_6, ZX_8, ZX_9, ZX_0, K(0,2)},		// Sinclair 1, X
			{K(3,1), K(3,0), K(3,2), K(3,3), K(3,4), ZX_Z},	// Sinclair 2, Z
			{ZX_8, ZX_5, ZX_6, ZX_7, ZX_0, ZX_9},		// Cursor, 9
			{ZX_P, ZX_O, K(1,0), K(2,0), ZX_SPACE, ZX_M},	// QAOP, SPACE, M
			{NK, NK, NK, NK, NK, NK},				// Timex (AY)
		};

		TJoystickMode Mode = nPlayer == 0 ? m_JoystickMode : m_JoystickMode2;
		if (   m_KeyLayout != KeyLayoutSpectrum	// (el ZX81 no tiene puertos de joystick)
		    && (Mode == JoystickKempston || Mode == JoystickFuller || Mode == JoystickTimex))
		{
			Mode = JoystickCursor;
		}
		const u8 *pKeys = JoyKeys[Mode];
		for (unsigned i = 0; i < 6; i++)
		{
			if (nJoy & (1 << i))
			{
				Press (Matrix, pKeys[i]);
			}
		}
	}
	}

	u8 nKeys = 0;
	for (unsigned nRow = 0; nRow < 8; nRow++)
	{
		if ((nHighByte & (1 << nRow)) == 0)
		{
			nKeys |= Matrix[nRow];
		}
	}

	return ~nKeys | 0xE0;	// bits 5-7 a 1; el bit 6 (EAR) lo ajusta el llamante
}

// Alt+V: mantiene pulsadas a la vez las teclas de pKeys (letras, números y
// espacio) durante nFrames cuadros, para los trucos que piden pulsar varias
// teclas juntas (VICTOR en Profanation) con teclados que no las registran
// todas. Devuelve cuántas teclas se van a pulsar.
unsigned CZXKeyboard::HoldKeys (const char *pKeys, unsigned nFrames)
{
	u8 Matrix[8] = {0, 0, 0, 0, 0, 0, 0, 0};
	unsigned nCount = 0;
	for (; *pKeys != '\0'; pKeys++)
	{
		char c = *pKeys;
		if (c >= 'a' && c <= 'z')
		{
			c -= 'a' - 'A';
		}

		u8 nPos = NK;
		if (c >= 'A' && c <= 'Z')
		{
			nPos = LetterMap[c - 'A'];
		}
		else if (c >= '1' && c <= '9')
		{
			nPos = DigitMap[c - '1'];
		}
		else if (c == '0')
		{
			nPos = DigitMap[9];
		}
		else if (c == ' ')
		{
			nPos = ZX_SPACE;
		}

		if (nPos != NK)
		{
			Press (Matrix, nPos);
			nCount++;
		}
	}

	m_nHeldFrames = 0;
	for (unsigned i = 0; i < 8; i++)
	{
		m_HeldMatrix[i] = Matrix[i];
	}
	m_nHeldFrames = nCount != 0 ? nFrames : 0;
	return nCount;
}

void CZXKeyboard::TickHeld (void)
{
	if (m_nHeldFrames != 0)
	{
		m_nHeldFrames--;
	}
}

u8 CZXKeyboard::TranslateGPIOKey (u8 nHID, boolean bCS, boolean bExtended)
{
	// CAPS SHIFT + número: primero, para que en modo extendido CS+3 sea
	// RePág y no F3
	if (bCS)
	{
		switch (nHID)
		{
		case 0x1E: return 0x4A;			// CS+1: Inicio
		case 0x1F: return 0x4D;			// CS+2: Fin
		case 0x20: return 0x4B;			// CS+3: RePág
		case 0x21: return 0x4E;			// CS+4: AvPág
		case 0x22: return HID_KEY_LEFT;		// CS+5
		case 0x23: return HID_KEY_DOWN;		// CS+6
		case 0x24: return HID_KEY_UP;		// CS+7
		case 0x25: return HID_KEY_RIGHT;	// CS+8
		case 0x26: return 0x4C;			// CS+9: Supr
		case 0x27: return HID_KEY_BACKSPACE;	// CS+0
		case HID_KEY_SPACE: return HID_KEY_ESC;	// BREAK
		default: break;
		}
	}
	if (bExtended)
	{
		if (nHID >= 0x1E && nHID <= 0x27)
		{
			return HID_KEY_F1 + (nHID - 0x1E);	// 1-9 -> F1-F9, 0 -> F10
		}
		if (nHID == 0x14)
		{
			return HID_KEY_F1 + 10;			// Q -> F11 (como ESPectrum)
		}
		if (nHID == 0x1A)
		{
			return HID_KEY_F1 + 11;			// W -> F12
		}
	}
	return nHID;
}
