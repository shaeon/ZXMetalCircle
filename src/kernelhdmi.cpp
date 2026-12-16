//
// kernelhdmi.cpp
//
// El modo HDMI y la salida de vídeo (página 2 de la configuración, «Modo
// HDMI» y «Salida de vídeo») y la recuperación de la imagen al arrancar.
//
// «Modo HDMI» va en config.txt (hdmi_group=1 y hdmi_mode=N para las teles,
// hdmi_group=2 para los monitores de PC, o nada en automático; ver
// ConfigTxtSetHDMI). Al guardar uno nuevo, el config.txt de antes se copia en
// config.hdmi y se deja la marca hdmi-pendiente.txt; en el siguiente arranque
// sale una cuenta atrás de 15 s: con cualquier tecla se queda el modo nuevo,
// y si no se pulsa nada (porque no se ve) vuelve el config.txt de antes y la
// Pi se reinicia.
//
// «Salida de vídeo» va igual (con la misma copia, marca y cuenta atrás):
// con compuesto, sdtv_mode, sdtv_aspect=1, hdmi_ignore_hotplug=1 y
// enable_tvout=1, y disable_overscan detrás; al volver al HDMI se quita todo
// eso (ConfigTxtSetVideo).
//
// Si no se ve la imagen, al arrancar con la R pulsada (2 s, en los primeros
// segundos) se quitan hdmi_group, hdmi_mode y lo del compuesto y se pone
// hdmi_safe=1 (HDMI a 640x480, copia en config.rescate); con mayúsculas + R, además, config.txt y
// cmdline.txt vuelven a los de fábrica (copias en config.rescate y
// cmdline.rescate). El LED parpadea y la Pi se reinicia; en el arranque
// siguiente, una pantalla cuenta lo que se ha hecho (ENTER, a la
// configuración en «Modo HDMI»).
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "kernel.h"
#include "configtxt.h"
#include "i18n.h"
#include <circle/string.h>
#include <circle/util.h>
#include <circle/startup.h>
#include <string.h>

static const char FromKernel[] = "zxcircle";

#define CONFIG_TXT_MAX		16384		// (como en kernel.cpp)
#define CMDLINE_TXT_MAX		1024
#define HDMI_MARK		"SD:/hdmi-pendiente.txt"
#define HDMI_CONFIRM_SECS	15
#define RESCUE_WINDOW_US	(8 * CLOCKHZ)	// la R, en los primeros segundos
#define RESCUE_HOLD_US		(2 * CLOCKHZ)	// pulsada 2 s (no por una R suelta)

// config.txt y cmdline.txt de fábrica (los de boot/, ver factory.S)
extern "C" const char factory_config_txt[];
extern "C" const char factory_cmdline_txt[];

enum
{
	HDMIScreenNone,
	HDMIScreenConfirm,		// cuenta atrás tras cambiar el modo
	HDMIScreenRescue,		// arranque con R
	HDMIScreenFactory		// arranque con mayúsculas + R
};

// El nombre de un valor de «Modo HDMI» (los de settings.cpp, y «seguro»)
const char *CKernel::HDMIModeName (const char *pMode)
{
	static const char *Names[][2] =
	{
		{"auto",	N_("automático")},
		{"31",		N_("1080p 50 Hz")},
		{"19",		N_("720p 50 Hz")},
		{"16",		N_("1080p 60 Hz")},
		{"4",		N_("720p 60 Hz")},
		{"17",		N_("576p 50 Hz 4:3")},
		{"18",		N_("576p 50 Hz 16:9")},
		{"2",		N_("480p 60 Hz 4:3")},
		{"3",		N_("480p 60 Hz 16:9")},
		{"dmt9",	N_("800x600 60 Hz")},
		{"dmt16",	N_("1024x768 60 Hz")},
		{"dmt35",	N_("1280x1024 60 Hz")},
		{"safe",	N_("seguro, 640x480")},
	};
	for (unsigned i = 0; i < sizeof Names / sizeof Names[0]; i++)
	{
		if (strcmp (pMode, Names[i][0]) == 0)
		{
			return T (Names[i][1]);
		}
	}
	return pMode;
}

// Lo que dice config.txt del modo (ver ConfigTxtHDMIMode)
void CKernel::LoadHDMIConfig (const char *pConfig)
{
	m_ConfigHDMI = ConfigTxtHDMIMode (pConfig);
	m_ConfigVideo = ConfigTxtVideo (pConfig);
}

// El nombre de un valor de «Salida de vídeo» (los de settings.cpp)
const char *CKernel::VideoName (const char *pVideo)
{
	static const char *Names[][2] =
	{
		{"hdmi",	"HDMI"},
		{"pal",		N_("compuesto PAL 288p")},
		{"pali",	N_("compuesto PAL 576i")},
		{"ntsc",	N_("compuesto NTSC 240p")},
		{"ntsci",	N_("compuesto NTSC 480i")},
	};
	for (unsigned i = 0; i < sizeof Names / sizeof Names[0]; i++)
	{
		if (strcmp (pVideo, Names[i][0]) == 0)
		{
			return T (Names[i][1]);
		}
	}
	return pVideo;
}

// «Modo HDMI» o «Salida de vídeo» guardados (desde SaveSettings, después
// del escalado): copia de config.txt en config.hdmi, el modo y la salida
// nuevos y la marca para la cuenta atrás
boolean CKernel::SaveDisplay (const char *pMode, const char *pVideo)
{
	static char Old[CONFIG_TXT_MAX] CACHE_ALIGN;
	static char Mid[CONFIG_TXT_MAX + 64];
	static char New[CONFIG_TXT_MAX + 256];
	if (   !m_bSDMounted
	    || !ReadTextFile ("SD:/config.txt", Old, sizeof Old)
	    || !ConfigTxtSetHDMI (Old, pMode, FALSE, Mid, sizeof Mid)
	    || !ConfigTxtSetVideo (Mid, pVideo, New, sizeof New))
	{
		return FALSE;
	}
	f_chmod ("SD:/config.hdmi", 0, AM_RDO);
	if (!WriteFile ("SD:/config.hdmi", (const u8 *) Old, strlen (Old), FALSE))
	{
		return FALSE;
	}
	if (!WriteConfigTxtText (New))
	{
		return FALSE;
	}
	CString Mark;
	Mark.Format ("modo %s %s %s %s\n", pMode, (const char *) m_ConfigHDMI, pVideo, (const char *) m_ConfigVideo);
	WriteFile (HDMI_MARK, (const u8 *) (const char *) Mark, Mark.GetLength (), FALSE);
	m_Logger.Write (FromKernel, LogNotice, "config.txt: HDMI mode %s (was %s), video %s (was %s)",
			pMode, (const char *) m_ConfigHDMI, pVideo, (const char *) m_ConfigVideo);
	m_ConfigHDMI = pMode;
	m_ConfigVideo = pVideo;
	return TRUE;
}

// Al empezar Run: la marca del arranque anterior (cambio de modo o
// recuperación) abre su pantalla
void CKernel::HDMIBootCheck (void)
{
	m_nHDMIScreen = HDMIScreenNone;
	m_nRescueStart = CTimer::GetClockTicks ();
	m_nRescueHeld = 0;
	m_bRescueDone = !m_bSDMounted;
	memset (m_KeyMatrix, 0, sizeof m_KeyMatrix);

	char Mark[96];
	if (!m_bSDMounted || !ReadTextFile (HDMI_MARK, Mark, sizeof Mark))
	{
		return;
	}
	char *pEnd = strpbrk (Mark, "\r\n");
	if (pEnd != 0)
	{
		*pEnd = '\0';
	}

	const char *pTitle = 0;
	const char *pFooter = T ("ENTER configuración   ESC volver");
	if (strncmp (Mark, "modo ", 5) == 0)
	{
		// «modo nuevo anterior [salida nueva salida anterior]» (sin las
		// salidas, de antes de «Salida de vídeo»: HDMI)
		char *Word[4] = {Mark + 5, 0, 0, 0};
		for (unsigned i = 1; i < 4 && Word[i - 1] != 0; i++)
		{
			Word[i] = strchr (Word[i - 1], ' ');
			if (Word[i] != 0)
			{
				*Word[i]++ = '\0';
			}
		}
		m_HDMINew = Word[0];
		m_HDMIPrev = Word[1] != 0 ? Word[1] : "auto";
		m_VideoNew = Word[2] != 0 ? Word[2] : "hdmi";
		m_VideoPrev = Word[3] != 0 ? Word[3] : "hdmi";
		m_nHDMIStart = CTimer::GetClockTicks ();
		m_nHDMILeft = HDMI_CONFIRM_SECS;
		m_nHDMIScreen = HDMIScreenConfirm;
		pTitle = 0;
		pFooter = 0;
	}
	else if (strcmp (Mark, "r") == 0)
	{
		m_nHDMIScreen = HDMIScreenRescue;
		pTitle = T ("Modo de recuperación");
		f_unlink (HDMI_MARK);
	}
	else if (strcmp (Mark, "sr") == 0)
	{
		m_nHDMIScreen = HDMIScreenFactory;
		pTitle = T ("Recuperación completa");
		f_unlink (HDMI_MARK);
	}
	else
	{
		f_unlink (HDMI_MARK);		// (no es nuestra)
		return;
	}
	m_bRescueDone = TRUE;			// (no se mira la R en este arranque)
	m_nMessageFrames = 1;			// (sin el saludo encima del pie)

	memcpy (m_pFrozen, m_pMachine->GetScreenBuffer (), SCREEN_WIDTH * SCREEN_HEIGHT * sizeof (TPixel));
	OpenMenu ();
	m_Input.SetCaptured (TRUE);
	if (pFooter == 0)
	{
		HDMIConfirmFooter ();
	}
	else
	{
		m_Menu.OpenCustom (pTitle, pFooter, HDMIDrawHook, this);
	}
}

void CKernel::HDMIConfirmFooter (void)
{
	CString Footer;
	Footer.Format ("%-30s%2u s", T ("Cualquier tecla: quedarse"), m_nHDMILeft);
	m_Menu.OpenCustom (strcmp (m_VideoNew, m_VideoPrev) != 0 ? T ("Salida de vídeo") : T ("Modo HDMI"),
			   Footer, HDMIDrawHook, this);
}

// Antes de pasar una tecla al menú: en la cuenta atrás, cualquiera vale;
// en las pantallas de recuperación, ENTER va a la configuración y ESC la
// cierra. TRUE si la tecla era para estas pantallas (el menú puede haberse
// cerrado)
boolean CKernel::HDMIKeyEvent (const TKeyEvent &rEvent)
{
	if (m_nHDMIScreen == HDMIScreenNone)
	{
		return FALSE;
	}
	if (!m_Menu.IsCustomOpen ())
	{
		m_nHDMIScreen = HDMIScreenNone;
		return FALSE;
	}
	if (rEvent.nKey == 0)
	{
		return TRUE;			// (solo modificadores)
	}

	if (m_nHDMIScreen == HDMIScreenConfirm)
	{
		f_unlink (HDMI_MARK);
		f_chmod ("SD:/config.hdmi", 0, AM_RDO);
		f_unlink ("SD:/config.hdmi");
		m_Logger.Write (FromKernel, LogNotice, "HDMI mode %s, video %s confirmed",
				(const char *) m_HDMINew, (const char *) m_VideoNew);
		m_nHDMIScreen = HDMIScreenNone;
		m_Menu.Close ();
		ShowMessage (strcmp (m_VideoNew, m_VideoPrev) != 0 ? T ("Salida de vídeo guardada") : T ("Modo HDMI guardado"));
		return TRUE;
	}

	if (rEvent.nKey == HID_KEY_ENTER)
	{
		m_nHDMIScreen = HDMIScreenNone;
		UpdateStatusLines ();
		if (!m_Settings.IsDirty ())
		{
			LoadSettings ();
		}
		WiFiRows ();			// (como Alt+F1)
		m_Menu.OpenSettingsAt ("hdmi_mode");
		m_Menu.SetSettingsFromShortcut (TRUE);
		return TRUE;
	}
	if (   rEvent.nKey == HID_KEY_ESC || rEvent.nKey == HID_KEY_BACKSPACE
	    || rEvent.nKey == 0x58 || rEvent.nKey == HID_KEY_F1)
	{
		m_nHDMIScreen = HDMIScreenNone;
		m_Menu.Close ();
	}
	return TRUE;				// (las demás no hacen nada)
}

// Desde el bucle principal, con el menú abierto: la cuenta atrás
void CKernel::HDMIPoll (void)
{
	if (m_nHDMIScreen != HDMIScreenConfirm)
	{
		return;
	}
	if (!m_Menu.IsCustomOpen ())
	{
		m_nHDMIScreen = HDMIScreenNone;
		return;
	}
	unsigned nSecs = (CTimer::GetClockTicks () - m_nHDMIStart) / CLOCKHZ;
	unsigned nLeft = nSecs < HDMI_CONFIRM_SECS ? HDMI_CONFIRM_SECS - nSecs : 0;
	if (nLeft == m_nHDMILeft)
	{
		return;
	}
	m_nHDMILeft = nLeft;
	if (nLeft > 0)
	{
		HDMIConfirmFooter ();
		return;
	}

	// no se ha pulsado nada: vuelve el config.txt de antes
	m_Logger.Write (FromKernel, LogNotice, "HDMI mode %s, video %s not confirmed: back to %s, %s",
			(const char *) m_HDMINew, (const char *) m_VideoNew,
			(const char *) m_HDMIPrev, (const char *) m_VideoPrev);
	static char Old[CONFIG_TXT_MAX] CACHE_ALIGN;
	if (ReadTextFile ("SD:/config.hdmi", Old, sizeof Old) && Old[0] != '\0')
	{
		WriteConfigTxtText (Old);
	}
	else
	{
		static char Now[CONFIG_TXT_MAX] CACHE_ALIGN;
		static char Mid[CONFIG_TXT_MAX + 64];
		static char New[CONFIG_TXT_MAX + 256];
		const char *pPrev = m_HDMIPrev;
		if (   ReadTextFile ("SD:/config.txt", Now, sizeof Now)
		    && ConfigTxtSetHDMI (Now, strcmp (pPrev, "safe") == 0 ? "auto" : pPrev,
				    strcmp (pPrev, "safe") == 0, Mid, sizeof Mid)
		    && ConfigTxtSetVideo (Mid, m_VideoPrev, New, sizeof New))
		{
			WriteConfigTxtText (New);
		}
	}
	f_unlink (HDMI_MARK);
	f_chmod ("SD:/config.hdmi", 0, AM_RDO);
	f_unlink ("SD:/config.hdmi");
	m_nHDMIScreen = HDMIScreenNone;
	RescueReboot (2);
}

// Desde el bucle principal, en los primeros segundos: ¿R (o mayúsculas + R)
// pulsada 2 s, en un teclado USB o en el de GPIO?
void CKernel::RescueCheck (void)
{
	if (m_bRescueDone)
	{
		return;
	}
	unsigned nNow = CTimer::GetClockTicks ();
	if (nNow - m_nRescueStart > RESCUE_WINDOW_US && m_nRescueHeld == 0)
	{
		m_bRescueDone = TRUE;
		return;
	}

	boolean bR = (m_KeyMatrix[2] & 0x08) != 0;
	boolean bShift = (m_KeyMatrix[0] & 0x01) != 0;
	for (unsigned i = 1; i < 7; i++)
	{
		if (m_LastReport[i] == 0x15)		// R
		{
			bR = TRUE;
		}
	}
	if (m_LastReport[0] & (0x02 | 0x20))		// mayúsculas (izquierda o derecha)
	{
		bShift = TRUE;
	}

	if (!bR)
	{
		m_nRescueHeld = 0;
		return;
	}
	if (m_nRescueHeld == 0)
	{
		m_nRescueHeld = nNow;
		m_nRescueHeld |= 1;		// (nunca 0)
		m_bRescueShift = FALSE;
	}
	if (bShift)
	{
		m_bRescueShift = TRUE;		// (con la R pulsada, en algún momento)
	}
	if (nNow - m_nRescueHeld < RESCUE_HOLD_US)
	{
		return;
	}

	m_bRescueDone = TRUE;
	DoRescue (m_bRescueShift);
}

// Copia de un fichero de texto de la SD (para los .rescate)
boolean CKernel::CopyTextFile (const char *pFrom, const char *pTo, char *pBuffer, unsigned nSize)
{
	if (!ReadTextFile (pFrom, pBuffer, nSize))
	{
		return FALSE;
	}
	f_chmod (pTo, 0, AM_RDO);
	return WriteFile (pTo, (const u8 *) pBuffer, strlen (pBuffer), FALSE);
}

void CKernel::DoRescue (boolean bFactory)
{
	m_Logger.Write (FromKernel, LogNotice, "Boot with %s: %s", bFactory ? "Shift+R" : "R",
			bFactory ? "factory config.txt and cmdline.txt" : "safe HDMI mode, no composite video");

	static char Old[CONFIG_TXT_MAX] CACHE_ALIGN;
	static char Mid[CONFIG_TXT_MAX + 64];
	static char New[CONFIG_TXT_MAX + 256];
	static char CmdLine[CMDLINE_TXT_MAX] CACHE_ALIGN;

	boolean bOK = CopyTextFile ("SD:/config.txt", "SD:/config.rescate", Old, sizeof Old);
	if (bFactory)
	{
		CopyTextFile ("SD:/cmdline.txt", "SD:/cmdline.rescate", CmdLine, sizeof CmdLine);
		bOK =    ConfigTxtSetHDMI (factory_config_txt, "auto", TRUE, Mid, sizeof Mid)
		      && ConfigTxtSetVideo (Mid, "hdmi", New, sizeof New);
		if (bOK)
		{
			f_chmod ("SD:/cmdline.txt", 0, AM_RDO);
			bOK = WriteFile ("SD:/cmdline.txt", (const u8 *) factory_cmdline_txt,
					 strlen (factory_cmdline_txt), FALSE);
		}
	}
	else
	{
		bOK =    bOK
		      && ConfigTxtSetHDMI (Old, "auto", TRUE, Mid, sizeof Mid)
		      && ConfigTxtSetVideo (Mid, "hdmi", New, sizeof New);
	}
	if (bOK)
	{
		bOK = WriteConfigTxtText (New);
	}
	if (!bOK)
	{
		m_Logger.Write (FromKernel, LogError, "Recovery failed");
		ShowMessage (T ("No se ha podido cambiar config.txt"));
		return;
	}

	f_chmod ("SD:/config.hdmi", 0, AM_RDO);
	f_unlink ("SD:/config.hdmi");
	const char *pMark = bFactory ? "sr\n" : "r\n";
	WriteFile (HDMI_MARK, (const u8 *) pMark, strlen (pMark), FALSE);
	RescueReboot (bFactory ? 6 : 3);
}

// La SD cerrada, el LED parpadeando (lo único que se ve sin imagen) y a
// reiniciar
void CKernel::RescueReboot (unsigned nBlinks)
{
	FlushToSD ();
	m_HardDisk.Close ();
	f_mount (0, "SD:", 1);
	m_ActLED.Blink (nBlinks, 150, 150);
	CTimer::Get ()->MsDelay (200);
	reboot ();
}

void CKernel::HDMIDrawHook (TPixel *pScreen, int x, int y, unsigned nCols, unsigned nRows, void *pParam)
{
	static_cast<CKernel *> (pParam)->HDMIDraw (pScreen, x, y, nCols, nRows);
}

// Un texto partido en líneas de nCols caracteres (por los espacios); la fila
// siguiente
static unsigned DrawWrapped (CVideo *pVideo, TPixel *pScreen, int x, int y, unsigned nRow,
			     unsigned nCols, const char *pText, u8 nColor)
{
	char Line[128];
	while (*pText != '\0')
	{
		// hasta nCols caracteres (los de UTF-8 cuentan uno)
		const char *p = pText;
		const char *pBreak = 0;
		unsigned nChars = 0;
		while (*p != '\0' && nChars < nCols)
		{
			if (*p == ' ')
			{
				pBreak = p;
			}
			p++;
			while ((*p & 0xC0) == 0x80)
			{
				p++;
			}
			nChars++;
		}
		const char *pEnd = *p == '\0' || pBreak == 0 ? p : pBreak;
		unsigned n = pEnd - pText;
		if (n >= sizeof Line)
		{
			n = sizeof Line - 1;
		}
		memcpy (Line, pText, n);
		Line[n] = '\0';
		pVideo->DrawText (pScreen, x, y + nRow * 8, Line, nColor, COLOR_UI_PANEL, nCols);
		nRow++;
		pText = pEnd;
		while (*pText == ' ')
		{
			pText++;
		}
	}
	return nRow;
}

void CKernel::HDMIDraw (TPixel *pScreen, int x, int y, unsigned nCols, unsigned nRows)
{
	CString Text;
	unsigned nRow = 1;
	switch (m_nHDMIScreen)
	{
	case HDMIScreenConfirm:
		if (strcmp (m_VideoNew, m_VideoPrev) != 0)
		{
			// la salida de vídeo (y quizá también el modo HDMI)
			Text.Format (T ("Salida nueva: %s"), VideoName (m_VideoNew));
			nRow = DrawWrapped (&m_Video, pScreen, x, y, nRow, nCols, Text, COLOR_UI_VALUE) + 1;
			nRow = DrawWrapped (&m_Video, pScreen, x, y, nRow, nCols, T ("¿Se ve bien?"), COLOR_UI_TITLE) + 1;
			nRow = DrawWrapped (&m_Video, pScreen, x, y, nRow, nCols,
					    T ("Pulsa cualquier tecla para quedarte con esta salida."), COLOR_UI_TEXT) + 1;
			Text.Format (T ("Si no pulsas nada, en %u s se vuelve a la salida anterior (%s) y la Pi se reinicia."),
				     m_nHDMILeft, VideoName (m_VideoPrev));
			DrawWrapped (&m_Video, pScreen, x, y, nRow, nCols, Text, COLOR_UI_TEXT);
			break;
		}
		Text.Format (T ("Modo nuevo: %s"), HDMIModeName (m_HDMINew));
		nRow = DrawWrapped (&m_Video, pScreen, x, y, nRow, nCols, Text, COLOR_UI_VALUE) + 1;
		nRow = DrawWrapped (&m_Video, pScreen, x, y, nRow, nCols, T ("¿Se ve bien?"), COLOR_UI_TITLE) + 1;
		nRow = DrawWrapped (&m_Video, pScreen, x, y, nRow, nCols,
				    T ("Pulsa cualquier tecla para quedarte con este modo."), COLOR_UI_TEXT) + 1;
		Text.Format (T ("Si no pulsas nada, en %u s se vuelve al modo anterior (%s) y la Pi se reinicia."),
			     m_nHDMILeft, HDMIModeName (m_HDMIPrev));
		DrawWrapped (&m_Video, pScreen, x, y, nRow, nCols, Text, COLOR_UI_TEXT);
		break;

	case HDMIScreenRescue:
		nRow = DrawWrapped (&m_Video, pScreen, x, y, nRow, nCols, T ("Arranque con la tecla R."), COLOR_UI_TITLE) + 1;
		nRow = DrawWrapped (&m_Video, pScreen, x, y, nRow, nCols,
				    T ("La imagen está en modo seguro (HDMI a 640x480): se han quitado de config.txt hdmi_group, hdmi_mode y las líneas del vídeo compuesto."),
				    COLOR_UI_TEXT) + 1;
		nRow = DrawWrapped (&m_Video, pScreen, x, y, nRow, nCols, T ("La copia anterior: config.rescate."), COLOR_UI_VALUE) + 1;
		DrawWrapped (&m_Video, pScreen, x, y, nRow, nCols,
			     T ("Elige el modo de la pantalla en la configuración, página 2, «Modo HDMI»."), COLOR_UI_TEXT);
		break;

	case HDMIScreenFactory:
		nRow = DrawWrapped (&m_Video, pScreen, x, y, nRow, nCols, T ("Arranque con mayúsculas + R."), COLOR_UI_TITLE) + 1;
		nRow = DrawWrapped (&m_Video, pScreen, x, y, nRow, nCols, T ("Se ha vuelto a la configuración de fábrica:"), COLOR_UI_TEXT);
		nRow = DrawWrapped (&m_Video, pScreen, x, y, nRow, nCols, " config.txt  -> config.rescate", COLOR_UI_VALUE);
		nRow = DrawWrapped (&m_Video, pScreen, x, y, nRow, nCols, " cmdline.txt -> cmdline.rescate", COLOR_UI_VALUE) + 1;
		nRow = DrawWrapped (&m_Video, pScreen, x, y, nRow, nCols, T ("La imagen está en modo seguro (HDMI a 640x480)."), COLOR_UI_TEXT) + 1;
		nRow = DrawWrapped (&m_Video, pScreen, x, y, nRow, nCols,
				    T ("Para recuperar algo tuyo, cópialo de los .rescate (desde la web o el PC)."), COLOR_UI_TEXT) + 1;
		DrawWrapped (&m_Video, pScreen, x, y, nRow, nCols,
			     T ("Elige el modo de la pantalla en la configuración, página 2, «Modo HDMI»."), COLOR_UI_TEXT);
		break;
	}
	(void) nRows;
}
