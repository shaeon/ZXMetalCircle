//
// kernelrefresh.cpp
//
// «Frecuencia de la pantalla» (refresh=, página 2): la pantalla a 50 o a
// 60 Hz al vuelo, sin reiniciar, con el mismo tamaño. «sin cambiar» (0), el
// modo del arranque; «según la máquina» (auto), 60 Hz con las de 60 (TS2068,
// TK con la ULA de 60, ZX81 NTSC...) y 50 con las demás; o 50 o 60 siempre.
//
// Se mira en cada vuelta del bucle (el modelo cambia con F7, al cargar un
// snapshot de otro, con la ULA del TK...), pero solo se hace algo cuando
// cambia la frecuencia pedida. Qué modo pedir lo decide DisplayChoose
// (displaychoose.cpp): la pareja CEA del modo de ahora (las teles), o un
// modo a medida si el rango del EDID lo admite (los monitores); si no se
// puede, se queda como está y lo dice el registro. En las Pi 1 a 4, con el
// servicio de TV del firmware; en la Pi 5, con src/kms (displaymode.cpp).
// Nunca con hdmi_safe=1 (la R del arranque).
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "kernel.h"
#include "i18n.h"
#include <circle/sound/hdmisoundbasedevice.h>

static const char FromRefresh[] = "refresh";

#define REFRESH_SETTLE_MS	300	// tras cambiar el modo, antes de rehacer la imagen
#define GENLOCK_STEP_PPM	2000	// cada paso, como mucho
#define GENLOCK_STEP_MS		20	// y entre pasos
#define GENLOCK_FRAMES		30	// los cuadros de la medida (~0,6 s)

// refresh= de cmdline.txt (o del menú): 0 sin cambiar, 1 auto, 50 o 60
unsigned CKernel::RefreshModeFromString (const char *pValue)
{
	if (strcmp (pValue, "auto") == 0)	return 1;
	if (strcmp (pValue, "50") == 0)		return 50;
	if (strcmp (pValue, "60") == 0)		return 60;
	return 0;
}

const char *CKernel::RefreshModeString (unsigned nMode)
{
	return nMode == 1 ? "auto" : nMode == 50 ? "50" : nMode == 60 ? "60" : "0";
}

// La frecuencia que se quiere ahora (0 = la del arranque)
unsigned CKernel::RefreshTarget (void)
{
	if (m_nRefreshMode != 1)
	{
		return m_nRefreshMode;
	}
	if (m_pMachine == 0)
	{
		return 0;
	}
	return DisplayMachineHz (m_pMachine->GetClockFreq (), m_pMachine->GetFrameTstates ());
}

// La primera vez: el servicio de TV, el modo del arranque y el EDID
boolean CKernel::RefreshInit (void)
{
	if (m_bRefreshInit)
	{
		return m_bRefreshReady;
	}
	m_bRefreshInit = TRUE;
	if (!m_DisplayMode.Initialize (&m_Interrupt))
	{
		m_Logger.Write (FromRefresh, LogWarning, "No TV service (%s): the rate cannot be changed",
				m_DisplayMode.GetError ());
		return FALSE;
	}
	if (!m_DisplayMode.GetState (&m_RefreshBoot))
	{
		m_Logger.Write (FromRefresh, LogWarning, "Cannot read the HDMI mode");
		return FALSE;
	}
	if (!m_DisplayMode.ReadEDIDInfo (&m_RefreshEDID))
	{
		m_Logger.Write (FromRefresh, LogNotice, "No EDID");
	}
	else
	{
		m_Logger.Write (FromRefresh, LogNotice, "EDID: %s, %u-%u Hz, %u VICs",
				m_RefreshEDID.Name, m_RefreshEDID.nMinVHz, m_RefreshEDID.nMaxVHz,
				m_RefreshEDID.nVICs);
	}
	m_Logger.Write (FromRefresh, LogNotice, "Boot mode: %ux%u%s %u Hz, %s %u",
			m_RefreshBoot.nWidth, m_RefreshBoot.nHeight, m_RefreshBoot.nScanMode ? "i" : "",
			m_RefreshBoot.nFrameRate,
			m_RefreshBoot.nGroup == DISPLAY_GROUP_CEA ? "CEA" : "DMT", m_RefreshBoot.nMode);
	m_bRefreshReady = TRUE;
	return TRUE;
}

// Pide al firmware el modo para nTarget Hz (0 = el del arranque). En
// pResult, lo que ha pasado (para la pantalla de prueba). TRUE si ha cambiado
boolean CKernel::DisplayGoTo (unsigned nTarget, CString *pResult)
{
	if (!RefreshInit ())
	{
		if (pResult != 0)
		{
			pResult->Format ("no TV service (%s)", m_DisplayMode.GetError ());
		}
		return FALSE;
	}

	TDisplayState Cur;
	if (!m_DisplayMode.GetState (&Cur))
	{
		if (pResult != 0)
		{
			*pResult = "no state";
		}
		return FALSE;
	}

	TDisplayAction Action;
	DisplayChoose (Cur, m_RefreshBoot, m_RefreshEDID, nTarget, &Action);
	int nResult = 0;
	CString Result;
	switch (Action.Type)
	{
	case DisplayKeep:
		Result.Format ("%u Hz: %s", nTarget, Action.pReason);
		break;

	case DisplayMode:
		nResult = m_DisplayMode.SetMode (Action.nGroup, Action.nMode);
		Result.Format ("%s %u (%s): %d", Action.nGroup == DISPLAY_GROUP_CEA ? "CEA" : "DMT",
			       Action.nMode, Action.pReason, nResult);
		break;

	case DisplayCVT:
		nResult = m_DisplayMode.SetCVT (Action.nWidth, Action.nHeight, Action.nHz);
		Result.Format ("CVT %ux%u@%u (%s): %d", Action.nWidth, Action.nHeight, Action.nHz,
			       Action.pReason, nResult);
		break;
	}
	m_Logger.Write (FromRefresh, LogNotice, "%s", (const char *) Result);
	if (pResult != 0)
	{
		*pResult = Result;
	}
	if (Action.Type == DisplayKeep || nResult != 0)
	{
		return FALSE;
	}

	AfterDisplayModeChange ();
	return TRUE;
}

// Después de cambiar el modo: la imagen otra vez (el tamaño de la pantalla
// puede ser otro), el sonido HDMI (el firmware rehace el HDMI) y la medida
void CKernel::AfterDisplayModeChange (void)
{
	CTimer::Get ()->MsDelay (REFRESH_SETTLE_MS);
	// el tamaño del modo nuevo, del servicio de TV (el firmware, por la
	// etiqueta de siempre, da el del framebuffer de antes)
	TDisplayState State;
	boolean bState = m_DisplayMode.GetState (&State);
#if RASPPI <= 4
	// (en la Pi 5 el cambio lo hacemos nosotros, con el mismo tamaño y el
	// mismo framebuffer: pedir otro al firmware podría volver a su modo; y
	// el sonido HDMI lo deja ajustado ModeSetter)
#ifdef ARM_ALLOW_MULTI_CORE
	if (m_pVideoCore != 0)
	{
		m_pVideoCore->Pause ();
	}
#endif
	m_Video.Initialize (m_Video.GetBorderSize (), m_bScanlines,
			    bState ? State.nWidth : 0, bState ? State.nHeight : 0);
	m_Logger.Write (FromRefresh, LogNotice, "Display %ux%u, frame buffer %ux%u",
			m_Video.GetDisplayWidth (), m_Video.GetDisplayHeight (),
			m_Video.GetFBWidth (), m_Video.GetFBHeight ());
#ifdef ARM_ALLOW_MULTI_CORE
	if (m_pVideoCore != 0)
	{
		m_pVideoCore->Resume ();
	}
#endif
	RestartHDMISound ();
#endif
	m_DisplayMode.ForgetCTS ();
	// el firmware ha puesto su reloj: «Frecuencia exacta» empieza de nuevo
	m_nGenlockPPM = 0;
	m_nDisplayExactMilliHz = 0;
	m_nDisplayMilliHz = MeasureDisplayMilli (GENLOCK_FRAMES);
	m_nDisplayHz = (m_nDisplayMilliHz + 500) / 1000;
	m_bGenlockDirty = TRUE;

	if (bState)
	{
		m_Logger.Write (FromRefresh, LogNotice, "Now %ux%u%s %u Hz (measured %u)",
				State.nWidth, State.nHeight, State.nScanMode ? "i" : "",
				State.nFrameRate, m_nDisplayHz);
	}
}

// El sonido HDMI calcula sus valores (el CTS, con el reloj de píxel) al
// empezar, y el firmware apaga y enciende el HDMI al cambiar de modo: se
// hace de nuevo
void CKernel::RestartHDMISound (void)
{
	if (m_pSound == 0 || strcmp (m_pSoundName, "HDMI") != 0)
	{
		return;
	}
	m_pSound->Cancel ();
	unsigned nStart = CTimer::GetClockTicks ();
	while (m_pSound->IsActive () && CTimer::GetClockTicks () - nStart < 200000)
	{
		CScheduler::Get ()->Yield ();
	}
	delete m_pSound;
	m_pSound = 0;
	if (!InitSound ("sndhdmi"))
	{
		m_Logger.Write (FromRefresh, LogWarning, "HDMI sound did not start again");
	}
}

// En cada vuelta del bucle
void CKernel::RefreshPoll (void)
{
#if RASPPI == 5
	// El CTS del sonido HDMI que pone Circle en la Pi 5 no vale (ver
	// CDisplayMode::AdjustHDMICTS): una vez arrancado el sonido, el bueno
	if (!m_bPi5CTSFixed && m_pSound != 0 && strcmp (m_pSoundName, "HDMI") == 0)
	{
		m_bPi5CTSFixed = TRUE;
		if (RefreshInit ())
		{
			m_DisplayMode.AdjustHDMICTS (m_nGenlockPPM);
		}
	}
#endif
	if (m_nRefreshMode == 0 && !m_bRefreshChanged)
	{
		return;				// (lo normal: nada que mirar)
	}
	if (m_bHDMISafeBoot || m_bCompositeBoot || m_nHDMIScreen != 0 || m_bHzTest)
	{
		return;
	}
	unsigned nTarget = RefreshTarget ();
	if (nTarget == m_nRefreshTarget)
	{
		return;
	}
	m_nRefreshTarget = nTarget;
	if (DisplayGoTo (nTarget, 0))
	{
		m_bRefreshChanged = nTarget != 0;
		CString Message;
		Message.Format (T ("Pantalla a %u Hz"), m_nDisplayHz != 0 ? m_nDisplayHz : nTarget);
		ShowMessage (Message);
	}
}

// La opción del menú, al momento
void CKernel::SetRefreshMode (unsigned nMode)
{
	m_nRefreshMode = nMode;
	m_nRefreshTarget = (unsigned) -1;	// (que se mire otra vez)
	if (nMode == 0)
	{
		m_bRefreshChanged = TRUE;	// (vuelta al modo del arranque, si hace falta)
	}
}

// ---- «Frecuencia exacta» (genlock=) ---------------------------------------
//
// Con la pantalla a 50 o a 60 Hz, el reloj de píxel se retoca (como hace
// RGBtoHDMI) para que vaya a la frecuencia exacta de la máquina: 50,08 Hz el
// 48K, 48,83 el Pentagon, 60,11 el TS2068... Así cada cuadro del Spectrum
// es uno de la pantalla, sin saltos. Se mide la pantalla tal como la deja el
// firmware (en milésimas de Hz), se calculan los ppm (DisplayGenlockPPM) y,
// si caben en los topes de la Pi (Pi 1-3 ±3 %, Pi 4 −3 %/+0,5 %; probado
// hasta ±5 % y −5 %/+1 %), se va hasta ellos a pasos para que la pantalla no
// pierda la señal. El CTS del sonido HDMI sigue al reloj, para que el sonido
// (y con él la emulación) vaya a su ritmo justo.


// El reloj a nPPM, a pasos desde el de ahora
void CKernel::GenlockSetClock (int nPPM)
{
	int nNow = m_nGenlockPPM;
	while (nNow != nPPM)
	{
		int nDiff = nPPM - nNow;
		if (nDiff > GENLOCK_STEP_PPM)		nDiff = GENLOCK_STEP_PPM;
		else if (nDiff < -GENLOCK_STEP_PPM)	nDiff = -GENLOCK_STEP_PPM;
		nNow += nDiff;
		if (!m_DisplayMode.AdjustPixelClock (nNow))
		{
			return;
		}
		if (m_pSound != 0 && strcmp (m_pSoundName, "HDMI") == 0)
		{
			m_DisplayMode.AdjustHDMICTS (nNow);
		}
		m_nGenlockPPM = nNow;
		if (nNow != nPPM)
		{
			CTimer::Get ()->MsDelay (GENLOCK_STEP_MS);
		}
	}
}

void CKernel::GenlockApply (unsigned nMachineMilliHz)
{
#if RASPPI == 5
	RefreshInit ();			// (en la Pi 5, el reloj y la medida van con src/kms)
#endif
	int nPPM = 0;
	if (nMachineMilliHz != 0)
	{
		if (m_nDisplayMilliHz == 0)		// la pantalla, sin retocar
		{
			GenlockSetClock (0);
			m_nDisplayMilliHz = MeasureDisplayMilli (GENLOCK_FRAMES);
		}
		int nMin, nMax;
		CDisplayMode::GetClockLimits (&nMin, &nMax);
		if (!DisplayGenlockPPM (nMachineMilliHz, m_nDisplayMilliHz, nMin, nMax, &nPPM))
		{
			m_Logger.Write (FromRefresh, LogNotice, "Exact rate: machine %u.%03u Hz, screen %u.%03u Hz:"
					" out of range (%d..%d ppm)",
					nMachineMilliHz / 1000, nMachineMilliHz % 1000,
					m_nDisplayMilliHz / 1000, m_nDisplayMilliHz % 1000, nMin, nMax);
		}
	}
	if (nPPM == m_nGenlockPPM)
	{
		return;
	}

	GenlockSetClock (nPPM);
	m_nDisplayExactMilliHz = nPPM != 0 ? MeasureDisplayMilli (GENLOCK_FRAMES) : 0;
	m_Logger.Write (FromRefresh, LogNotice, "Exact rate: machine %u.%03u Hz, screen %u.%03u Hz, %s%d ppm"
			" -> measured %u.%03u Hz",
			nMachineMilliHz / 1000, nMachineMilliHz % 1000,
			m_nDisplayMilliHz / 1000, m_nDisplayMilliHz % 1000, m_nGenlockPPM < 0 ? "" : "+",
			m_nGenlockPPM, m_nDisplayExactMilliHz / 1000, m_nDisplayExactMilliHz % 1000);
}

// En cada vuelta del bucle, tras RefreshPoll
void CKernel::GenlockPoll (void)
{
	if (!m_bGenlock && m_nGenlockPPM == 0)
	{
		return;				// (lo normal: nada que mirar)
	}
	if (m_bHDMISafeBoot || m_bCompositeBoot || m_nHDMIScreen != 0 || m_bHzTest)
	{
		return;
	}
	unsigned nMachine = m_bGenlock && m_pMachine != 0
			  ? DisplayMachineMilliHz (m_pMachine->GetClockFreq (), m_pMachine->GetFrameTstates ())
			  : 0;
	if (nMachine == m_nGenlockMachineMilliHz && !m_bGenlockDirty)
	{
		return;
	}
	m_nGenlockMachineMilliHz = nMachine;
	m_bGenlockDirty = FALSE;
	GenlockApply (nMachine);
}

void CKernel::SetGenlock (boolean bOn)
{
	m_bGenlock = bOn;
	m_bGenlockDirty = TRUE;
}

unsigned CKernel::MeasureDisplayMilli (unsigned nFrames)
{
#if RASPPI == 5
	if (m_DisplayMode.IsAvailable ())
	{
		return m_DisplayMode.MeasureRefreshMilli (nFrames);
	}
#endif
	return m_Video.MeasureRefreshMilli (nFrames);
}
