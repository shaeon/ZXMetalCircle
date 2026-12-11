//
// kernelpadtest.cpp
//
// «Probar mandos» (página 5 de la configuración): seis líneas por mando USB
// conectado, con
//  - su nombre (o fabricante:modelo) y, debajo, si es genérico, de qué
//    jugador es y con qué joystick;
//  - una cruz con las direcciones (stick, cruceta o hat) y los dos disparos,
//    como llegan al joystick después del perfil del mando;
//  - sus botones, que se iluminan al pulsarlos (los nombres de los perfiles);
// y abajo, lo que recibe el Spectrum de cada jugador: el valor del puerto
// (Kempston, Fuller, Timex) o las teclas (Sinclair, Cursor, QAOP).
//
// Mientras está abierta, los botones de los mandos solo se ven (ni juegan ni
// navegan). Sale con ESC (teclado USB o el de GPIO) o con el mismo botón del
// mando pulsado 3 segundos.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "kernel.h"
#include "padprofile.h"
#include "i18n.h"
#include <circle/string.h>
#include <circle/util.h>
#include <string.h>

// Los botones de un mando conocido, en el orden en que se ven (los números
// de CPadProfile::ButtonName; la cruceta va en la cruz)
static const unsigned KnownOrder[] = {9, 8, 10, 7, 5, 6, 3, 4, 11, 14, 12, 13, 0};
#define KNOWN_ORDER	(sizeof KnownOrder / sizeof KnownOrder[0])
#define GENERIC_BUTTONS	12	// los genéricos: 1 a 12 (y más si se pulsan)

boolean CKernel::PadTestMenuResult (TMenuResult Result)
{
	if (Result == MenuResultSettingAction)
	{
		if (strcmp (m_Settings.GetDef (m_Menu.GetChangedSetting ()).pKey, "_padtest") != 0)
		{
			return FALSE;
		}
		for (unsigned i = 0; i < MAX_GAMEPADS; i++)
		{
			m_PadTestJoy[i] = 0;
			m_PadTestHoldButtons[i] = m_PrevPadButtons[i];
			m_PadTestHoldStart[i] = CTimer::GetClockTicks ();
		}
		m_bPadTestQuit = FALSE;
		m_bPadTest = TRUE;
		m_Menu.OpenCustom (T ("Probar mandos"), T ("ESC volver (o un botón 3 s)"), PadTestDrawHook, this);
		return TRUE;
	}
	if (Result == MenuResultCustomClose && m_bPadTest)
	{
		m_bPadTest = FALSE;
		m_Menu.OpenSettings ();
		return TRUE;
	}
	if (Result == MenuResultClose && m_bPadTest)
	{
		m_bPadTest = FALSE;		// F1: se cierra el menú
		return FALSE;
	}
	return FALSE;
}

// Desde el bucle principal, con el menú abierto
void CKernel::PadTestPoll (void)
{
	if (!m_bPadTest)
	{
		return;
	}
	if (!m_Menu.IsCustomOpen ())
	{
		m_bPadTest = FALSE;		// se ha cerrado por otro lado
		return;
	}
	if (m_bPadTestQuit)
	{
		m_bPadTestQuit = FALSE;
		m_bPadTest = FALSE;
		m_Menu.OpenSettings ();
	}
}

void CKernel::PadTestDrawHook (TPixel *pScreen, int x, int y, unsigned nCols, unsigned nRows, void *pParam)
{
	static_cast<CKernel *> (pParam)->PadTestDraw (pScreen, x, y, nCols, nRows);
}

// Lo que recibe el Spectrum de un jugador con ese joystick (JOY_*)
static void SpectrumSide (TJoystickMode Mode, u8 nJoy, CString *pText)
{
	static const char *Keys[][6] =		// derecha, izquierda, abajo, arriba, disparo, disparo 2
	{
		{0, 0, 0, 0, 0, 0},
		{0, 0, 0, 0, 0, 0},
		{0, 0, 0, 0, 0, 0},
		{"7", "6", "8", "9", "0", "X"},		// Sinclair 1
		{"2", "1", "3", "4", "5", "Z"},		// Sinclair 2
		{"8", "5", "6", "7", "0", "9"},		// Cursor
		{"P", "O", "A", "Q", "SPC", "M"},	// QAOP
		{0, 0, 0, 0, 0, 0}
	};
	switch (Mode)
	{
	case JoystickKempston:
		pText->Format (T ("puerto 1F = %02X"), nJoy & 0x3F);
		break;

	case JoystickFuller:
		{
			u8 nValue = 0xFF;
			if (nJoy & JOY_UP)			nValue &= ~0x01;
			if (nJoy & JOY_DOWN)			nValue &= ~0x02;
			if (nJoy & JOY_LEFT)			nValue &= ~0x04;
			if (nJoy & JOY_RIGHT)			nValue &= ~0x08;
			if (nJoy & (JOY_FIRE | JOY_FIRE2))	nValue &= ~0x80;
			pText->Format (T ("puerto 7F = %02X"), nValue);
		}
		break;

	case JoystickTimex:
		{
			// registro 14 del AY: arriba 0, abajo 1, izquierda 2, derecha 3,
			// disparo 7, activos a nivel bajo
			u8 nValue = 0xFF;
			if (nJoy & JOY_UP)			nValue &= ~0x01;
			if (nJoy & JOY_DOWN)			nValue &= ~0x02;
			if (nJoy & JOY_LEFT)			nValue &= ~0x04;
			if (nJoy & JOY_RIGHT)			nValue &= ~0x08;
			if (nJoy & (JOY_FIRE | JOY_FIRE2))	nValue &= ~0x80;
			pText->Format (T ("AY R14 = %02X"), nValue);
		}
		break;

	case JoystickSinclair1:
	case JoystickSinclair2:
	case JoystickCursor:
	case JoystickQAOP:
		{
			*pText = T ("teclas");
			boolean bAny = FALSE;
			for (unsigned b = 0; b < 6; b++)
			{
				if (nJoy & (1U << b))
				{
					pText->Append (" ");
					pText->Append (Keys[Mode][b]);
					bAny = TRUE;
				}
			}
			if (!bAny)
			{
				pText->Append (" -");
			}
		}
		break;

	default:
		*pText = T ("nada (sin joystick)");
		break;
	}
}

// Un texto, en vídeo inverso si está activo
static void Chip (CVideo *pVideo, TPixel *pScreen, int x, int y, const char *pText, boolean bOn)
{
	pVideo->DrawText (pScreen, x, y, pText, bOn ? COLOR_UI_HILITE_TEXT : COLOR_UI_DIM,
			  bOn ? COLOR_UI_HILITE : COLOR_UI_PANEL, strlen (pText));
}

void CKernel::PadTestDraw (TPixel *pScreen, int x, int y, unsigned nCols, unsigned nRows)
{
	unsigned nRow = 0;
	u8 PlayerJoy[2] = {0, 0};
	boolean bPlayerPad[2] = {FALSE, FALSE};

	for (unsigned i = 0; i < MAX_GAMEPADS && nRow + 6 <= nRows - 4; i++)
	{
		if (m_pGamePads[i] == 0)
		{
			continue;
		}
		boolean bKnown = (m_GamePadProps[i] & GamePadPropertyIsKnown) != 0;
		u8 nPlayer = m_Keyboard.GetPadPlayer (i);
		u8 nJoy = m_PadTestJoy[i];
		unsigned nButtons = m_PrevPadButtons[i];

		// el nombre y de quién es
		CString Line, Who;
		if (nPlayer == PAD_MENU_ONLY)
		{
			Who = T ("solo menús");
		}
		else
		{
			TJoystickMode Mode = nPlayer == 1 ? m_Keyboard.GetJoystickMode2 () : m_Keyboard.GetJoystickMode ();
			Who.Format ("J%u %s", nPlayer + 1, T (JoystickNames[Mode]));
			PlayerJoy[nPlayer & 1] |= nJoy;
			bPlayerPad[nPlayer & 1] = TRUE;
		}
		Line.Format ("%u %s", i + 1, (const char *) PadPortName (i));
		m_Video.DrawText (pScreen, x, y + nRow * 8, Line, COLOR_UI_TITLE, COLOR_UI_PANEL, nCols);
		CString Info;
		Info.Format ("%s%s", bKnown ? "" : T ("genérico, "), (const char *) Who);
		m_Video.DrawText (pScreen, x + 4 * 8, y + (nRow + 4) * 8, Info, COLOR_UI_VALUE, COLOR_UI_PANEL, nCols - 4);

		// la cruz y los disparos
		int yc = y + (nRow + 1) * 8;
		Chip (&m_Video, pScreen, x + 8,  yc,      "^", (nJoy & JOY_UP) != 0);
		Chip (&m_Video, pScreen, x,      yc + 8,  "<", (nJoy & JOY_LEFT) != 0);
		Chip (&m_Video, pScreen, x + 16, yc + 8,  ">", (nJoy & JOY_RIGHT) != 0);
		Chip (&m_Video, pScreen, x + 8,  yc + 16, "v", (nJoy & JOY_DOWN) != 0);
		Chip (&m_Video, pScreen, x + 4 * 8, yc + 8,  T ("Disparo"), (nJoy & JOY_FIRE) != 0);
		Chip (&m_Video, pScreen, x + 4 * 8, yc + 16, T ("Disparo 2"), (nJoy & JOY_FIRE2) != 0);

		// los botones, en filas, a la derecha
		const unsigned nLeft = 15;		// columna donde empiezan
		unsigned nCol = nLeft, nLine = 0;
		// los de siempre y, después, cualquier otro que se pulse (Plus, Minus,
		// Touchpad; en los genéricos, del 13 en adelante); la cruceta, no
		unsigned nCount = bKnown ? KNOWN_ORDER : GENERIC_BUTTONS;
		u32 nShown = 0;
		for (unsigned b = 0; b < nCount + PAD_BUTTONS && nLine < 3; b++)
		{
			unsigned nButton;
			if (b < nCount)
			{
				nButton = bKnown ? KnownOrder[b] : b;
			}
			else
			{
				nButton = b - nCount;
				if (   (nShown & (1U << nButton)) || !(nButtons & (1U << nButton))
				    || (bKnown && nButton >= 15 && nButton <= 18))
				{
					continue;
				}
			}
			const char *pName = CPadProfile::ButtonName (nButton, bKnown);
			if (pName == 0)
			{
				continue;
			}
			nShown |= 1U << nButton;
			unsigned nLen = strlen (pName);
			if (nCol + nLen > nCols)
			{
				nCol = nLeft;
				if (++nLine >= 3)
				{
					break;
				}
			}
			Chip (&m_Video, pScreen, x + nCol * 8, yc + nLine * 8, pName, (nButtons & (1U << nButton)) != 0);
			nCol += nLen + 1;
		}
		nRow += 6;
	}

	if (nRow == 0)
	{
		m_Video.DrawText (pScreen, x, y, T ("No hay ningún mando USB conectado."),
				  COLOR_UI_TEXT, COLOR_UI_PANEL, nCols);
		m_Video.DrawText (pScreen, x, y + 8, T ("Se puede conectar ahora: sale aquí."),
				  COLOR_UI_DIM, COLOR_UI_PANEL, nCols);
		nRow = 3;
	}

	// lo que recibe el Spectrum de cada jugador
	m_Video.DrawText (pScreen, x, y + nRow * 8, T ("Lo que recibe el Spectrum:"),
			  COLOR_UI_TITLE, COLOR_UI_PANEL, nCols);
	nRow++;
	for (unsigned p = 0; p < 2; p++)
	{
		TJoystickMode Mode = p == 1 ? m_Keyboard.GetJoystickMode2 () : m_Keyboard.GetJoystickMode ();
		if (p == 1 && Mode == JoystickNone && !bPlayerPad[1])
		{
			continue;
		}
		CString Side, Line;
		SpectrumSide (Mode, PlayerJoy[p], &Side);
		Line.Format ("J%u %s: |%s|", p + 1, T (JoystickNames[Mode]), (const char *) Side);
		if (!bPlayerPad[p] && Mode != JoystickNone)
		{
			Line.Append (T (" (sin mando)"));
		}
		m_Menu.DrawMarked (pScreen, x, y + nRow * 8, Line, COLOR_UI_TEXT, COLOR_UI_VALUE, COLOR_UI_PANEL, nCols);
		nRow++;
	}
}
