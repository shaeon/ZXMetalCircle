//
// kernelautorun.cpp - Cargar algo al encender (autorun=) y el modo kiosco
// (kiosk=, kioskidle=)
//
//  - autorun=ruta (desde la raíz de la SD): al arrancar se carga como desde
//    el navegador. Un snapshot o un programa, tal cual; una cinta del
//    Spectrum, con reset y la secuencia de carga tecleada sola: LOAD "" en
//    los de 48K (J, SYMBOL SHIFT + P dos veces y ENTER), ENTER en el menú
//    de los 128K, +2, +2A, +3 y +3e (el cargador es el primero) y, en el
//    128K español, que no tiene menú, una tecla y «load ""» en su editor; en
//    los Pentagon y el Scorpion, solo se pone. Una cinta del Ace: «load nombre»,
//    el de su primera cabecera. Mantener la K al arrancar lo salta.
//  - kiosk=1 (al reiniciar): sin menús ni teclas del emulador, salvo reset
//    (que vuelve a cargar el autorun), pausa y volumen; la web, en solo
//    lectura y sin el depurador; sin avisos en pantalla. Se sale manteniendo
//    la K 2 s en los primeros segundos (hasta reiniciar), o quitándolo de
//    cmdline.txt (también con mayúsculas + R, la configuración de fábrica).
//  - kioskidle=N: con el kiosco, N minutos sin tocar nada (teclas, mandos,
//    joystick) vuelve a cargar el autorun.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "kernel.h"
#include "i18n.h"
#include <circle/string.h>
#include <circle/timer.h>
#include <fatfs/ff.h>
#include <stdlib.h>
#include <string.h>

#define AUTORUN_WAIT_FRAMES	100		// tras arrancar (2 s; mientras, la K lo salta)
#define TYPIST_BOOT_FRAMES	150		// tras el reset, hasta que la ROM espera teclas (3 s)
#define TYPIST_HOLD_FRAMES	5		// cada tecla, pulsada
#define TYPIST_GAP_FRAMES	5		// y suelta
#define KIOSK_ESCAPE_WINDOW_US	(8 * CLOCKHZ)	// la K, en los primeros segundos
#define KIOSK_ESCAPE_HOLD_US	(2 * CLOCKHZ)	// pulsada 2 s

#define K(r, b)		((u8) (((r) << 3) | (b)))	// tecla de la matriz: fila y bit
#define KNONE		0xFF
#define K_CS		K (0, 0)			// CAPS SHIFT (el SHIFT del Ace)
#define K_SS		K (7, 1)			// SYMBOL SHIFT
#define K_ENTER		K (6, 0)

// Al empezar (Run): las opciones y, si hay algo que cargar, la cuenta
void CKernel::AutorunInit (void)
{
	m_nKioskIdleFrames = 50 * 60 * (unsigned) atoi (CurrentOption ("kioskidle", "0"));
	m_nIdleFrames = 0;
	m_nKioskEscapeStart = CTimer::GetClockTicks ();
	m_nKioskEscapeHeld = 0;
	m_bKioskEscapeDone = !m_bKiosk;
	m_nTypistCount = m_nTypistPos = 0;
	const char *pAutorun = CurrentOption ("autorun", "");
	m_nAutorunWait = *pAutorun != '\0' ? AUTORUN_WAIT_FRAMES : -1;
}

// ¿Está pulsada la K? (en el teclado GPIO o en el USB)
boolean CKernel::IsKioskKeyHeld (void)
{
	if (m_KeyMatrix[6] & 0x04)
	{
		return TRUE;
	}
	for (unsigned i = 1; i <= 6; i++)	// (0: los modificadores; 1 a 6: las teclas)
	{
		if (m_LastReport[i] == 0x0E)		// K
		{
			return TRUE;
		}
	}
	return FALSE;
}

// En cada vuelta, los primeros segundos: la K mantenida quita el kiosco
// hasta reiniciar
void CKernel::KioskEscapeCheck (void)
{
	if (m_bKioskEscapeDone)
	{
		return;
	}
	unsigned nNow = CTimer::GetClockTicks ();
	if (nNow - m_nKioskEscapeStart > KIOSK_ESCAPE_WINDOW_US && m_nKioskEscapeHeld == 0)
	{
		m_bKioskEscapeDone = TRUE;
		return;
	}
	if (!IsKioskKeyHeld ())
	{
		m_nKioskEscapeHeld = 0;
		return;
	}
	if (m_nKioskEscapeHeld == 0)
	{
		m_nKioskEscapeHeld = nNow | 1;
	}
	if (nNow - m_nKioskEscapeHeld >= KIOSK_ESCAPE_HOLD_US)
	{
		m_bKioskEscapeDone = TRUE;
		m_bKiosk = FALSE;
		if (m_nAutorunWait > 0)
		{
			m_nAutorunWait = -1;	// (y, si aún no ha cargado, nada)
		}
		m_nTypistCount = m_nTypistPos = 0;	// (ni lo que quedaba por teclear)
		u8 Matrix[8] = {0, 0, 0, 0, 0, 0, 0, 0};
		m_Keyboard.SetScriptMatrix (Matrix);
		ShowMessage (T ("Modo kiosco quitado hasta reiniciar"));
	}
}

// Reset en el kiosco (F12, Alt+R o el pulsador): vuelve a cargar el autorun
// (si no hay, un reset)
void CKernel::KioskReset (void)
{
	if (*CurrentOption ("autorun", "") != '\0')
	{
		AutorunLoad ();
	}
	else
	{
		ResetMachine ();
	}
}

// Las teclas que se teclean solas (una o dos a la vez: SHIFT + otra)
void CKernel::TypistAdd (u8 nKey1, u8 nKey2)
{
	if (m_nTypistCount < sizeof m_Typist / sizeof m_Typist[0])
	{
		m_Typist[m_nTypistCount][0] = nKey1;
		m_Typist[m_nTypistCount][1] = nKey2;
		m_nTypistCount++;
	}
}

// Un texto en el teclado del Ace (que es el del Spectrum: los mismos signos
// con SYMBOL SHIFT; las mayúsculas, con SHIFT)
void CKernel::TypistAddText (const char *pText)
{
	static const char *Rows[8] = {"\x01ZXCV", "ASDFG", "QWERT", "12345", "09876", "POIUY", "\nLKJH", " \x02MNB"};
	static const char Sym[8][6] = {"\x01:\x01?/", "~|\\{}", "\x01\x01\x01<>", "!@#$%", "_)('&", "\";\x01][", "\n=+-^", " \x02.,*"};
	for (; *pText != '\0'; pText++)
	{
		char c = *pText;
		char cUp = c >= 'a' && c <= 'z' ? (char) (c - 32) : c;
		boolean bDone = FALSE;
		for (unsigned r = 0; r < 8 && !bDone; r++)
		{
			for (unsigned b = 0; b < 5 && !bDone; b++)
			{
				if (Rows[r][b] == cUp)
				{
					TypistAdd (K (r, b), c >= 'A' && c <= 'Z' ? K_CS : KNONE);
					bDone = TRUE;
				}
				else if (Sym[r][b] == c && c > ' ')
				{
					TypistAdd (K (r, b), K_SS);
					bDone = TRUE;
				}
			}
		}
	}
}

static boolean IsTapeFile (const char *pPath)
{
	static const char *Exts[] = {".tap", ".tzx", ".pzx", ".csw", ".wav"};
	size_t n = strlen (pPath);
	for (const char *pExt : Exts)
	{
		if (n > 4 && strcasecmp (pPath + n - 4, pExt) == 0)
		{
			return TRUE;
		}
	}
	return FALSE;
}

// Cargar el autorun: el fichero, como desde el navegador; con una cinta,
// reset y la secuencia de carga de la máquina
void CKernel::AutorunLoad (void)
{
	const char *pAutorun = CurrentOption ("autorun", "");
	if (*pAutorun == '\0')
	{
		return;
	}
	CString Path;
	Path.Format ("SD:/%s", strncasecmp (pAutorun, "SD:/", 4) == 0 ? pAutorun + 4 : pAutorun);
	FILINFO Info;
	if (!m_bSDMounted || f_stat (Path, &Info) != FR_OK)
	{
		CString Message;
		Message.Format (T ("No está: %s"), pAutorun);
		ShowMessage (Message);
		return;
	}

	m_nTypistCount = m_nTypistPos = 0;
	m_Keyboard.SetScriptMatrix ((const u8 *) "\0\0\0\0\0\0\0\0");
	m_bPaused = FALSE;
	LoadAnyFile (Path);
	m_nIdleFrames = 0;
	if (!IsTapeFile (Path))
	{
		return;
	}

	if (IsJupiterAceActive ())
	{
		u8 nType;
		char Name[16];
		if (!m_pJupiterAce->GetFirstHeader (&nType, Name, sizeof Name) || nType != 0x00)
		{
			return;				// (bytes, o sin cabecera: solo puesta)
		}
		m_pJupiterAce->Reset ();
		TypistAddText ("load ");
		TypistAddText (Name);
		TypistAdd (K_ENTER, KNONE);
	}
	else if (IsSAMActive () && m_Tape.IsInserted ())
	{
		ResetMachine ();
		TypistAdd (K_ENTER, KNONE);		// (de las franjas al BASIC)
		TypistAddText ("load \"\"\n");
	}
	else if (IsSpectrumActive () && m_Tape.IsInserted ())
	{
		TModel Model = m_pSpectrum->GetModel ();
		if (ModelHas (Model, MODEL_PENTAGON | MODEL_SCORPION))
		{
			return;				// (su menú es otro: solo puesta)
		}
		ResetMachine ();
		if (Model == Model128KEs)
		{
			// el 128K español no tiene menú: una tecla lleva al editor del
			// BASIC de 128K, donde se escribe la palabra entera
			TypistAdd (K_ENTER, KNONE);
			TypistAddText ("load \"\"\n");
		}
		else if (m_pSpectrum->GetTiming ()->CodeModel == CodeModel48K)
		{
			TypistAdd (K (6, 3), KNONE);		// J: LOAD
			TypistAdd (K (5, 0), K_SS);		// "
			TypistAdd (K (5, 0), K_SS);		// "
			TypistAdd (K_ENTER, KNONE);
		}
		else
		{
			TypistAdd (K_ENTER, KNONE);	// (el cargador, el primero del menú)
		}
	}
	else
	{
		return;
	}
	m_nTypistPos = 0;
	m_nTypistFrame = 0;
	m_nTypistDelay = TYPIST_BOOT_FRAMES;
}

// Tras cada cuadro: la cuenta del autorun (al arrancar), el mecanógrafo y el
// tiempo sin tocar nada del kiosco
void CKernel::AutorunFrame (void)
{
	if (m_nAutorunWait > 0 && !m_Menu.IsOpen () && --m_nAutorunWait == 0)
	{
		m_nAutorunWait = -1;
		if (IsKioskKeyHeld ())
		{
			m_bKiosk = FALSE;		// (la K al arrancar: ni autorun ni kiosco)
			m_bKioskEscapeDone = TRUE;
			ShowMessage (T ("Sin cargar al arrancar (K pulsada)"));
		}
		else
		{
			AutorunLoad ();
		}
	}

	if (m_nTypistPos < m_nTypistCount)
	{
		if (m_nTypistDelay > 0)
		{
			m_nTypistDelay--;
		}
		else
		{
			u8 Matrix[8] = {0, 0, 0, 0, 0, 0, 0, 0};
			if (m_nTypistFrame < TYPIST_HOLD_FRAMES)
			{
				for (unsigned i = 0; i < 2; i++)
				{
					u8 k = m_Typist[m_nTypistPos][i];
					if (k != KNONE)
					{
						Matrix[k >> 3] |= 1 << (k & 7);
					}
				}
			}
			m_Keyboard.SetScriptMatrix (Matrix);
			if (++m_nTypistFrame == TYPIST_HOLD_FRAMES + TYPIST_GAP_FRAMES)
			{
				m_nTypistFrame = 0;
				m_nTypistPos++;
			}
		}
	}

	if (m_bKiosk && m_nKioskIdleFrames > 0 && *CurrentOption ("autorun", "") != '\0')
	{
		if (m_Keyboard.IsAnyInput () || m_nTypistPos < m_nTypistCount)
		{
			m_nIdleFrames = 0;
		}
		else if (++m_nIdleFrames >= m_nKioskIdleFrames)
		{
			AutorunLoad ();			// (nadie juega: vuelta a empezar)
		}
	}
}

// «Cargar al arrancar» en la configuración: ENTER o SUPR lo quitan (se elige
// en el navegador: F2); TRUE si era suya
boolean CKernel::AutorunMenuResult (TMenuResult Result)
{
	if (   Result != MenuResultSettingAction
	    || strcmp (m_Settings.GetDef (m_Menu.GetChangedSetting ()).pKey, "autorun") != 0)
	{
		return FALSE;
	}
	if (*m_Settings.GetValue ((unsigned) m_Settings.Find ("autorun")) != '\0')
	{
		m_Settings.SetValue ("autorun", "");
		ShowMessage (T ("Nada al arrancar (G guarda)"));
	}
	else
	{
		ShowMessage (T ("Elígelo en el navegador: F2"));
	}
	return TRUE;
}
