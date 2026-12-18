//
// kernelhztest.cpp
//
// Pantalla de prueba de la frecuencia de la pantalla (F1 › Sistema, tecla
// H; en las Pi 1 a 5): para ver en cada tele, capturadora y monitor qué pasa
// al cambiar entre 50 y 60 Hz al vuelo y al retocar el reloj de píxel, con
// las mismas funciones que «Frecuencia pantalla» y «Frecuencia exacta»
// (kernelrefresh.cpp). Todo va también al registro. Con el teclado GPIO
// también: 5, 6, O, P, 0, M y ENTER o ESPACIO para salir.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "kernel.h"
#include "i18n.h"

#if RASPPI >= 5
#include "pi5plane.h"
#endif

static const char FromHz[] = "hztest";

#define HZ_PPM_STEP	1000		// lo que mueve O y P (0,1 %)
#define HZ_PPM_MAX	50000		// hasta ±5 % (la prueba no tiene los topes de la opción)
#define HZ_FRAMES	30		// la medida (~0,6 s)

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
			Line.Format ("%ux%u%s %u Hz, %s %u", State.nWidth, State.nHeight,
				     State.nScanMode ? "i" : "", State.nFrameRate,
				     State.nGroup == DISPLAY_GROUP_CEA ? "CEA" :
				     State.nGroup == DISPLAY_GROUP_DMT ? "DMT" : "?", State.nMode);
		}
		else
		{
			Line = T ("El servicio de TV no contesta.");
		}
		m_HzTestLine[n++] = Line;
	}

	// la medida, en milésimas, y el retoque del reloj
	unsigned nMilli = MeasureDisplayMilli (HZ_FRAMES);
	Line.Format (T ("Medido: %u,%03u Hz (%s%d ppm)"), nMilli / 1000, nMilli % 1000,
		     m_nGenlockPPM < 0 ? "" : "+", m_nGenlockPPM);
	m_HzTestLine[n++] = Line;

	if (m_pMachine != 0)
	{
		unsigned nMachine = DisplayMachineMilliHz (m_pMachine->GetClockFreq (),
							   m_pMachine->GetFrameTstates ());
		Line.Format (T ("Máquina: %u,%03u Hz"), nMachine / 1000, nMachine % 1000);
		m_HzTestLine[n++] = Line;
	}

	TEDIDInfo EDID;
	if (m_DisplayMode.ReadEDIDInfo (&EDID))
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

	// las páginas de la imagen (en la Pi 5, si las cambia el HVS)
#if RASPPI >= 5
	CPi5Plane *pPlane = CPi5Plane::Get ();
	if (pPlane->IsTaken ())
	{
		Line.Format (T ("Páginas: %u (HVS, %u cambios, %u sustituidos)"),
			     m_Video.GetPages (), pPlane->GetFlips (), pPlane->GetReplaced ());
	}
	else
	{
		Line.Format (T ("Páginas: %u (%s)"), m_Video.GetPages (), pPlane->GetError ());
	}
#else
	Line.Format (T ("Páginas: %u"), m_Video.GetPages ());
#endif
	m_HzTestLine[n++] = Line;
#if RASPPI >= 5
	m_HzTestLine[n++] =   !m_Video.IsHvsScaled () ? T ("Escalado: CPU")
			    : m_ConfigScaling.Compare ("8") == 0 ? T ("Escalado: HVS, nítido")
			    : T ("Escalado: HVS, filtrado");
#endif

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
	if (m_bCompositeBoot)			// (por el jack: el modo es fijo)
	{
		ShowMessage (T ("Con vídeo compuesto no hay prueba de 50/60 Hz"));
		return;
	}
	m_Menu.OpenCustom (T ("Prueba 50/60 Hz"), T ("ENTER o ESPACIO: salir"), HzTestHook, this);
	m_bHzTest = TRUE;
	RefreshInit ();
	m_HzTestResult = "";
	HzTestUpdate ();
}

// TRUE si la tecla era para esta pantalla (o la abre)
boolean CKernel::HzTestKeyEvent (const TKeyEvent &rEvent)
{
	if (!m_bHzTest)
	{
		if (m_Menu.IsSystemOpen () && rEvent.nKey == 0x0B)		// H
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
		DisplayGoTo (rEvent.nKey == 0x22 ? 50 : 60, &m_HzTestResult);
		HzTestUpdate ();
		break;

	case 0x12:			// O
	case 0x13:			// P
	case 0x27:			// 0
		{
			int nPPM = 0;
			if (rEvent.nKey != 0x27)
			{
				nPPM = m_nGenlockPPM + (rEvent.nKey == 0x13 ? HZ_PPM_STEP : -HZ_PPM_STEP);
				if (nPPM > HZ_PPM_MAX)	nPPM = HZ_PPM_MAX;
				if (nPPM < -HZ_PPM_MAX)	nPPM = -HZ_PPM_MAX;
			}
			GenlockSetClock (nPPM);
			if (m_nGenlockPPM != nPPM)
			{
				m_HzTestResult = T ("En esta Pi no se puede.");
			}
			else
			{
				m_HzTestResult.Format ("%s%d ppm", nPPM < 0 ? "" : "+", nPPM);
			}
		}
		HzTestUpdate ();
		break;

	case 0x10:			// M
		HzTestUpdate ();
		break;

	case HID_KEY_ENTER:
	case HID_KEY_SPACE:
	case HID_KEY_ESC:
	case HID_KEY_BACKSPACE:
	case 0x58:			// ENTER del teclado numérico
	case HID_KEY_F1:
		m_bHzTest = FALSE;
		// otra vez lo de las opciones (el modo y el reloj)
		m_nRefreshTarget = (unsigned) -1;
		m_bRefreshChanged = TRUE;	// (con «sin cambiar», al modo del arranque)
		m_bGenlockDirty = TRUE;
		m_Menu.Close ();
		break;

	default:
		break;
	}
	return TRUE;
}
