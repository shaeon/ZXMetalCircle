//
// kernelhztest.cpp
//
// Frecuencia de la pantalla al vuelo, fase 0: una pantalla de prueba (con la
// H en la pantalla Sistema) para ver en cada tele, capturadora y monitor qué
// pasa al cambiar entre 50 y 60 Hz sin reiniciar y al retocar el reloj de
// píxel. Todo va al registro. Con el teclado GPIO también: 5, 6, O, P, 0, M,
// E y ENTER o ESPACIO para salir.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "kernel.h"
#include "i18n.h"

static const char FromHz[] = "hztest";

#define HZ_PPM_STEP	1000		// lo que mueve O y P (0,1 %)
#define HZ_PPM_MAX	50000		// hasta ±5 %, como RGBtoHDMI

// Los modos CEA de 60 Hz y su pareja de 50 (mismo tamaño y mismo reloj)
static const u8 CEAPairs[][2] =
{
	{2, 17}, {3, 18},		// 480p / 576p
	{4, 19},			// 720p
	{5, 20},			// 1080i
	{6, 21}, {7, 22},		// 480i / 576i
	{16, 31},			// 1080p
};

static unsigned CEAPartner (unsigned nVIC, boolean b50)
{
	for (unsigned i = 0; i < sizeof CEAPairs / sizeof CEAPairs[0]; i++)
	{
		if (CEAPairs[i][0] == nVIC || CEAPairs[i][1] == nVIC)
		{
			return CEAPairs[i][b50 ? 1 : 0];
		}
	}
	return 0;
}

void CKernel::HzTestHook (TPixel *pScreen, int x, int y, unsigned nCols, unsigned nRows, void *pParam)
{
	static_cast<CKernel *> (pParam)->HzTestDraw (pScreen, x, y, nCols, nRows);
}

// Lo que se ve: se rehace al abrir y después de cada tecla
void CKernel::HzTestUpdate (void)
{
	CString Line;
	unsigned n = 0;
	for (unsigned i = 0; i < HZTEST_LINES; i++)
	{
		m_HzTestLine[i] = "";
	}

	if (!m_DisplayMode.IsAvailable ())
	{
		Line.Format (T ("Sin servicio de TV (%s)."), m_DisplayMode.GetError ());
		m_HzTestLine[n++] = Line;
	}
	else
	{
		TDisplayState State;
		if (m_DisplayMode.GetState (&State))
		{
			Line.Format ("%ux%u%s %u Hz, %s %u (%08X)", State.nWidth, State.nHeight,
				     State.nScanMode ? "i" : "", State.nFrameRate,
				     State.nGroup == DISPLAY_GROUP_CEA ? "CEA" :
				     State.nGroup == DISPLAY_GROUP_DMT ? "DMT" : "?",
				     State.nMode, State.nState);
			m_nHzTestGroup = State.nGroup;
			m_nHzTestMode = State.nMode;
			m_nHzTestWidth = State.nWidth;
			m_nHzTestHeight = State.nHeight;
		}
		else
		{
			Line = T ("El servicio de TV no contesta.");
		}
		m_HzTestLine[n++] = Line;
	}

	Line.Format (T ("Medido: %u Hz"), m_nDisplayHz);
	m_HzTestLine[n++] = Line;

	TEDIDInfo EDID;
	if (CDisplayMode::ReadEDID (&EDID))
	{
		Line.Format ("EDID: %s, %u-%u Hz, %ux%u@%u", EDID.Name, EDID.nMinVHz, EDID.nMaxVHz,
			     EDID.nPrefWidth, EDID.nPrefHeight, EDID.nPrefHz);
		m_HzTestLine[n++] = Line;
		Line = "VIC:";
		for (unsigned i = 0; i < EDID.nVICs && Line.GetLength () < 60; i++)
		{
			CString VIC;
			VIC.Format (" %u", EDID.VIC[i]);
			Line.Append (VIC);
		}
		m_HzTestLine[n++] = Line;
	}
	else
	{
		m_HzTestLine[n++] = T ("EDID: no se puede leer.");
	}

	double fClock;
	if (m_DisplayMode.GetPixelClock (&fClock))
	{
		Line.Format (T ("Reloj: %.6f (%s%d ppm)"), fClock, m_nHzTestPPM < 0 ? "" : "+", m_nHzTestPPM);
		m_HzTestLine[n++] = Line;
	}

	m_HzTestLine[n++] = m_HzTestResult;
	for (unsigned i = 0; i < n; i++)
	{
		if (m_HzTestLine[i].GetLength () > 0)
		{
			m_Logger.Write (FromHz, LogNotice, "%s", (const char *) m_HzTestLine[i]);
		}
	}
}

void CKernel::HzTestDraw (TPixel *pScreen, int x, int y, unsigned nCols, unsigned nRows)
{
	unsigned nRow = 1;
	for (unsigned i = 0; i < HZTEST_LINES && nRow + 1 < nRows; i++)
	{
		if (m_HzTestLine[i].GetLength () > 0)
		{
			m_Video.DrawText (pScreen, x, y + nRow * 8, m_HzTestLine[i],
					  i == 0 ? COLOR_UI_VALUE : COLOR_UI_TEXT, COLOR_UI_PANEL, nCols);
			nRow++;
		}
	}
	nRow++;
	static const char *const Keys[] =
	{
		N_("5 / 6: el mismo tamaño a 50 / 60 Hz"),
		N_("O / P: reloj de píxel -0,1 % / +0,1 %"),
		N_("0: reloj como estaba"),
		N_("M: medir otra vez"),
	};
	for (unsigned i = 0; i < sizeof Keys / sizeof Keys[0] && nRow < nRows; i++)
	{
		m_Video.DrawText (pScreen, x, y + nRow++ * 8, T (Keys[i]), COLOR_UI_TITLE, COLOR_UI_PANEL, nCols);
	}
}

void CKernel::HzTestOpen (void)
{
	m_Menu.OpenCustom (T ("Prueba 50/60 Hz"), T ("ENTER o ESPACIO: salir"), HzTestHook, this);
	m_bHzTest = TRUE;
	m_DisplayMode.Initialize (&m_Interrupt);
	m_HzTestResult = "";
	HzTestUpdate ();
}

// El cambio de modo: después, el framebuffer otra vez (el tamaño de la
// pantalla puede cambiar) y la medida
void CKernel::HzTestSetMode (boolean b50)
{
	int nResult = -1;
	unsigned nHz = b50 ? 50 : 60;
	if (m_nHzTestGroup == DISPLAY_GROUP_CEA && CEAPartner (m_nHzTestMode, b50) != 0)
	{
		unsigned nVIC = CEAPartner (m_nHzTestMode, b50);
		nResult = m_DisplayMode.SetMode (DISPLAY_GROUP_CEA, nVIC);
		m_HzTestResult.Format ("CEA %u: %d", nVIC, nResult);
	}
	else if (m_nHzTestWidth != 0)
	{
		nResult = m_DisplayMode.SetCVT (m_nHzTestWidth, m_nHzTestHeight, nHz);
		m_HzTestResult.Format ("CVT %ux%u@%u: %d", m_nHzTestWidth, m_nHzTestHeight, nHz, nResult);
	}
	else
	{
		m_HzTestResult = "?";
	}

	if (nResult == 0)
	{
		m_nHzTestPPM = 0;		// (el firmware pone el reloj de nuevo)
		CTimer::Get ()->MsDelay (500);
#ifdef ARM_ALLOW_MULTI_CORE
		if (m_pVideoCore != 0) m_pVideoCore->Pause ();
#endif
		m_Video.Initialize (m_Video.GetBorderSize (), m_bScanlines);
#ifdef ARM_ALLOW_MULTI_CORE
		if (m_pVideoCore != 0) m_pVideoCore->Resume ();
#endif
		m_nDisplayHz = m_Video.MeasureRefresh ();
	}
	HzTestUpdate ();
}

// TRUE si la tecla era para esta pantalla (o la abre)
boolean CKernel::HzTestKeyEvent (const TKeyEvent &rEvent)
{
	if (!m_bHzTest)
	{
		if (RASPPI <= 4 && m_Menu.IsSystemOpen () && rEvent.nKey == 0x0B)	// H
		{
			HzTestOpen ();
			return TRUE;
		}
		return FALSE;
	}
	if (!m_Menu.IsCustomOpen ())
	{
		m_bHzTest = FALSE;
		return FALSE;
	}

	switch (rEvent.nKey)
	{
	case 0:
		break;

	case 0x22:			// 5
	case 0x23:			// 6
		HzTestSetMode (rEvent.nKey == 0x22);
		break;

	case 0x12:			// O
	case 0x13:			// P
	case 0x27:			// 0
		if (rEvent.nKey == 0x27)
		{
			m_nHzTestPPM = 0;
		}
		else
		{
			m_nHzTestPPM += rEvent.nKey == 0x13 ? HZ_PPM_STEP : -HZ_PPM_STEP;
			if (m_nHzTestPPM > HZ_PPM_MAX) m_nHzTestPPM = HZ_PPM_MAX;
			if (m_nHzTestPPM < -HZ_PPM_MAX) m_nHzTestPPM = -HZ_PPM_MAX;
		}
		if (!m_DisplayMode.AdjustPixelClock (m_nHzTestPPM))
		{
			m_HzTestResult = T ("En esta Pi no se puede.");
		}
		else
		{
			CTimer::Get ()->MsDelay (200);
			m_nDisplayHz = m_Video.MeasureRefresh ();
			m_HzTestResult.Format ("%s%d ppm", m_nHzTestPPM < 0 ? "" : "+", m_nHzTestPPM);
		}
		HzTestUpdate ();
		break;

	case 0x10:			// M
		m_nDisplayHz = m_Video.MeasureRefresh ();
		HzTestUpdate ();
		break;

	case HID_KEY_ENTER:
	case HID_KEY_SPACE:
	case HID_KEY_ESC:
	case HID_KEY_BACKSPACE:
	case 0x58:			// ENTER del teclado numérico
	case HID_KEY_F1:
		m_bHzTest = FALSE;
		m_Menu.Close ();
		break;

	default:
		break;
	}
	return TRUE;
}
