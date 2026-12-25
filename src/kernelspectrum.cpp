//
// kernelspectrum.cpp
//
// Lo que el kernel hace solo porque la máquina es un Spectrum. Fase 3 de la
// capa de máquinas: el bucle principal (kernel.cpp) es el de cualquier
// máquina (emular un cuadro, esperar, sonido e imagen) y llama aquí para lo
// demás: el reloj de esxDOS, la red del Interface 1 y sus cartuchos, la
// Spectranet, la carga de un .P en el ZX81 y la elección de bloque de la
// cinta. Y, de los snapshots, lo que depende del Spectrum: la pregunta por la
// paleta ULAplus al grabar y, al cargar, el .SP con ROM y el modelo sin ROM.
// Y las líneas del estado de F1 que hablan de la máquina.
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

// Tras emular cada cuadro (también a velocidad xN)
void CKernel::MachineFrame (void)
{
	AutorunFrame ();			// autorun=, su carga tecleada y el kiosco

	if (!IsSpectrumActive ())
	{
		// el ZX81 y el ZX80: el papel de la impresora, si se acaba
		if (IsRealZX81Active () && m_pZX81Machine->GetPrinter ()->IsFull ())
		{
			TearPrinterPaper ();
		}
		if (IsRealZX81Active ())
		{
			ZX8xTapeFrame ();	// la carga real: cómo va
		}
		if (IsSAMActive () && m_MIDIOut != MIDIOutNone)
		{
			SendMIDI ();		// el MIDI Out del SAM Coupé
		}
		if (IsSAMActive () && m_Tape.IsSelectPending () && !m_Menu.IsOpen ())
		{
			OpenTapeSelect ();	// (una cinta con bloque de selección)
		}
		return;				// (lo demás es del Spectrum)
	}

	ZX81Frame ();				// la carga de un .P, si hay una en marcha

	// tiempos turbo de la v3 en la cinta: solo con el TK90X y su ROM v3
	m_Tape.SetRGTimings (   m_bTKTurbo && m_bTKROMv3
			     && m_pSpectrum->GetModel () == ModelTK90X);

	if (m_MIDIOut != MIDIOutNone)
	{
		SendMIDI ();			// MIDI Out del 128K
	}

	// Reloj para esxDOS (RTC.SYS): la hora de la Pi, si ya la tiene (NTP)
	if (m_pSpectrum->IsDivMMCActive ())
	{
		UpdateRTC ();
	}

	// Pentagon 1024 y SMUC del Scorpion: sus relojes CMOS
	if (m_pSpectrum->HasCMOS ())
	{
		UpdateCMOS ();
	}

	// Interface 1: RS232 y red ZX Net hacia la red de la Pi
	if (m_pSpectrum->IsIF1Connected ())
	{
		m_IF1Link.Poll (m_pSpectrum->GetInterface1 ());
	}

	// Cinta con bloque de selección (0x28): se pregunta qué cargar
	if (m_Tape.IsSelectPending () && !m_Menu.IsOpen ())
	{
		OpenTapeSelect ();
	}

	// Spectranet: atender sus sockets y guardar la flash cuando lleva 2 s sin
	// cambios (la configuración, módulos nuevos...)
	if (m_pSpectrum->IsSpectranetEnabled ())
	{
		CSpectranet *pSnet = m_pSpectrum->GetSpectranet ();
		pSnet->Poll ();
		if (pSnet->TakeFlashModified ())
		{
			m_nSnetSaveFrames = 100;
		}
		else if (m_nSnetSaveFrames > 0 && --m_nSnetSaveFrames == 0)
		{
			SaveSpectranetFlash ();
		}
	}
}

// Una vez por vuelta del bucle principal (tras los cuadros de esa vuelta)
void CKernel::MachineHousekeeping (void)
{
	// Los cartuchos modificados se graban cuando el motor lleva al menos 2 s
	// parado, y como mucho una vez cada 3 s: grabar cuesta (convertir y
	// escribir ~200 KB) y el CP/M arranca y para el motor muy a menudo
	if (m_pSpectrum->IsIF1Connected ())
	{
		u64 nNow = CTimer::GetClockTicks64 ();
		if (m_pSpectrum->GetInterface1 ()->GetRunningDrive () >= 0)
		{
			m_nMotorStop = nNow;
		}
		else if (   nNow - m_nMotorStop >= 2000000
			 && nNow - m_nLastMDRSave >= 3000000)
		{
			m_nLastMDRSave = nNow;
			SaveMicrodrives (FALSE);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////
// Snapshots

// F8 con un cartucho .DCK puesto (también el «Cartucho Spectrum»): solo el
// SZX lo guarda (bloques DOCK y ROM)
unsigned CKernel::MachineStateFormat (unsigned nFormat)
{
	if (!IsSpectrumActive ())
	{
		return 0;
	}
	// el cartucho del Timex, la RAM de los Pentagon 512 y 1024 y la de la
	// TKMEM-128 solo caben en el .SZX; la del Scorpion, en el .Z80 o el .SZX
	// (no en el .SNA)
	// un juego de Spec256, en un .256 (con sus colores)
	if (m_pSpectrum->IsSpec256Game ())
	{
		return 3;
	}
	if (   m_pSpectrum->HasDockContents () || ModelHas (m_pSpectrum->GetModel (), MODEL_P512)
	    || m_pSpectrum->IsTKMEMActive ())
	{
		return 2;
	}
	return nFormat == 1 && ModelHas (m_pSpectrum->GetModel (), MODEL_SCORPION) ? 2 : nFormat;
}

// F8 con el formato de snapformat: Z80 y SNA no guardan la paleta de la
// ULAplus (al cargarlos, el juego saldría con otros colores). Si está en uso,
// se pregunta (SZX, elegido al entrar) y se devuelve TRUE; la respuesta llega
// a SnapMenuResult.
boolean CKernel::MachineAskStateFormat (unsigned nFormat)
{
	if (nFormat >= 2 || !IsSpectrumActive () || !m_pSpectrum->IsULAplusInUse ())
	{
		return FALSE;
	}

	if (!m_Menu.IsOpen ())
	{
		memcpy (m_pFrozen, m_pMachine->GetScreenBuffer (), SCREEN_WIDTH * SCREEN_HEIGHT * sizeof (TPixel));
		UpdateStatusLines ();
		OpenMenu ();
		m_Input.SetCaptured (TRUE);
	}
	m_nSnapStage = 1;
	m_Menu.OpenChoice (nFormat == 1 ? T ("SNA no guarda la paleta ULAplus")
					: T ("Z80 no guarda la paleta ULAplus"));
	m_Menu.SetChoiceItem (0, T ("Grabar en SZX (con la paleta)"));
	m_Menu.SetChoiceItem (1, nFormat == 1 ? T ("Grabar en SNA igualmente")
					      : T ("Grabar en Z80 igualmente"));
	m_Menu.SetChoiceItem (2, T ("No grabar"));
	m_Menu.SetChoiceSelected (0);
	return TRUE;
}

boolean CKernel::SnapMenuResult (TMenuResult Result)
{
	if (m_nSnapStage == 0 || (Result != MenuResultChoice && Result != MenuResultChoiceCancel))
	{
		return FALSE;
	}
	m_nSnapStage = 0;
	unsigned nChoice = Result == MenuResultChoice ? m_Menu.GetChoice () : 2;
	if (m_Menu.IsOpen ())
	{
		m_Menu.Close ();
	}
	if (nChoice == 0)
	{
		SaveSnapshot (2);			// SZX
	}
	else if (nChoice == 1)
	{
		SaveSnapshot ((int) m_nSnapFormat);	// el elegido, sin la paleta
	}
	else
	{
		ShowMessage (T ("Snapshot no grabado"));
	}
	return TRUE;
}

// Tras cargar un snapshot: el nombre del cartucho (un .SP con su propia ROM)
// y, si el snapshot pedía un modelo sin ROM (se ha cargado en el 128K), el
// mensaje que lo dice
boolean CKernel::MachineStateLoaded (CString *pMessage)
{
	if (IsSAMActive ())
	{
		return SAMStateLoaded (pMessage);
	}
	if (!IsSpectrumActive ())
	{
		return FALSE;
	}

	if (m_pSpectrum->IsIF2CartridgeInserted ())
	{
		strcpy (m_CartridgeName, ".SP (ROM)");
	}
	else if (!m_pSpectrum->IsDockInserted ())
	{
		m_CartridgeName[0] = '\0';	// (el .DCK sigue puesto con su nombre)
	}

	TModel Missing = m_pSpectrum->TakeFallback ();
	if (Missing != ModelCount)
	{
		pMessage->Format (T ("Falta la ROM de %s: cargado en 128K"), MachineTiming[Missing].pShortName);
		return TRUE;
	}
	return FALSE;
}

////////////////////////////////////////////////////////////////////////////////
// F1: las líneas 0-7 del estado (modelo, joystick, velocidad y carga, cinta,
// unidades, sonido y periféricos). Las de debajo (red y hora) son del kernel;
// el borde y las scanlines están en la pantalla Sistema.
void CKernel::MachineStatusLines (void)
{
	CString Line;

	if (IsRealZX81Active ())
	{
		ZX81StatusLines ();
		return;
	}
	if (IsSAMActive ())
	{
		SAMStatusLines ();
		return;
	}
	if (IsJupiterAceActive ())
	{
		Line.Format (T ("Modelo: |%s| (|%uK|)"), m_pMachine->GetName (), 3 + m_pJupiterAce->GetRAMExpansion ());
		m_Menu.SetStatusLine (0, Line);
		Line.Format (T ("Vel. |x%u|  |%u.%02u c/s|  Carga: |%s|"), m_nSpeed, m_nFPSx100 / 100, m_nFPSx100 % 100,
			     m_pJupiterAce->IsRealLoad () ? T ("real") : T ("instantánea"));
		m_Menu.SetStatusLine (1, Line);
		if (m_pJupiterAce->GetTapeBlocks () > 0)
		{
			Line.Format (T ("Cinta: |bloque %u de %u|%s"), m_pJupiterAce->GetTapeBlock () + 1 > m_pJupiterAce->GetTapeBlocks ()
									? m_pJupiterAce->GetTapeBlocks () : m_pJupiterAce->GetTapeBlock () + 1,
				     m_pJupiterAce->GetTapeBlocks (), m_pJupiterAce->IsTapePlaying () ? T (" (en marcha)") : "");
		}
		else
		{
			Line = T ("Cinta: |(ninguna)|");
		}
		m_Menu.SetStatusLine (2, Line);
		for (unsigned i = 3; i < 8; i++)
		{
			m_Menu.SetStatusLine (i, "");
		}
		return;
	}

	Line.Format (T ("Modelo: |%s%s|"), m_pMachine->GetName (),
		     (   m_pSpectrum->IsIssue2 () && m_pSpectrum->GetTiming ()->CodeModel == CodeModel48K
		      && !ModelHas (m_pSpectrum->GetModel (), MODEL_INVES | MODEL_TIMEX))
		     ? (m_pSpectrum->IsLECConnected () ? " +LEC" : " (Issue 2)")
		     : m_pSpectrum->IsCPUTurbo () ? T (", turbo 7 MHz")
		     : (m_pSpectrum->IsLECConnected () && IsSinclair48K (m_pSpectrum->GetModel ()) ? " +LEC" : ""));
	m_Menu.SetStatusLine (0, Line);

	// con dos joysticks, si no caben (40 letras), los nombres cortos
	static const char *ShortJoy[JoystickModeCount] =
		{0, 0, 0, 0, 0, "Cursor", "QAOP"};
	for (unsigned nTry = 0; nTry < 2; nTry++)
	{
		TJoystickMode Mode1 = m_Keyboard.GetJoystickMode (), Mode2 = m_Keyboard.GetJoystickMode2 ();
		CString Joy (nTry > 0 && ShortJoy[Mode1] != 0 ? ShortJoy[Mode1] : T (JoystickNames[Mode1]));
		if (Mode2 != JoystickNone)
		{
			Joy.Append (" + ");			// el del jugador 2
			Joy.Append (nTry > 0 && ShortJoy[Mode2] != 0 ? ShortJoy[Mode2] : T (JoystickNames[Mode2]));
		}
		Line.Format (T ("Joystick: |%s%s|"), (const char *) Joy, m_Keyboard.IsMouseActive () ? T (" +ratón") : "");
		if (UTF8Length (Line) <= 40 + 2)		// (las dos | no se ven)
		{
			break;
		}
	}
	m_Menu.SetStatusLine (1, Line);

	Line.Format (T ("Vel. |x%u|  |%u.%02u c/s|  Carga: |%s|"), m_nSpeed, m_nFPSx100 / 100, m_nFPSx100 % 100,
		     T (TapeModeNames[m_pSpectrum->GetTapeMode ()]));
	m_Menu.SetStatusLine (2, Line);

	// las unidades, en su línea si las hay: microdrives, disquetes (y el disco
	// duro del +3e) o el casete real
	if (m_pSpectrum->IsIF1Connected ())
	{
		Line.Format (T ("Microdrives: |%u|"), CountMicrodrives ());
	}
	else if (m_pSpectrum->HasDiskDrive ())
	{
		CPlus3Disk *pDisk = m_pSpectrum->GetDisk ();
		Line.Format (T ("Disquetes: A:|%s| B:|%s|%s"),
			     pDisk->HasDisk (0) ? T ("sí") : "-", pDisk->HasDisk (1) ? T ("sí") : "-",
			     m_pSpectrum->HasZXMMC () && m_HardDisk.IsOpen () ? T ("  Disco duro: |sí|") : "");
	}
	else if (m_pSpectrum->HasBeta128 ())
	{
		CBeta128 *pBeta = m_pSpectrum->GetBeta128 ();
		Line.Format (T ("TR-DOS: A:|%s| B:|%s| C:|%s| D:|%s|%s"),
			     pBeta->HasDisk (0) ? T ("sí") : "-", pBeta->HasDisk (1) ? T ("sí") : "-",
			     pBeta->HasDisk (2) ? T ("sí") : "-", pBeta->HasDisk (3) ? T ("sí") : "-",
			     m_pSpectrum->IsTRDOSPaged () ? T ("  (en TR-DOS)") : "");
	}
	else if (m_pEarSource != 0)
	{
		Line.Format (T ("Casete: |%s|"), m_pSpectrum->IsEarInputActive () ? T ("con señal") : T ("sin señal"));
	}
	else
	{
		Line = "";
	}
	m_Menu.SetStatusLine (5, Line);

	if (m_Tape.IsInserted ())
	{
		Line.Format (T ("Cinta: |%s|"), m_Tape.GetName ());
		m_Menu.SetStatusLine (3, Line);
		Line.Format (T ("|Bloque %u de %u%s|%s"), m_Tape.GetBlock () + 1 > m_Tape.GetBlockCount ()
						? m_Tape.GetBlockCount () : m_Tape.GetBlock () + 1,
			     m_Tape.GetBlockCount (), m_Tape.IsPlaying () ? T (" (en marcha)") : "",
			     m_Tape.GetUnsupportedBlocks () > 0 ? T (" *no soportados") : "");
		m_Menu.SetStatusLine (4, Line);
	}
	else
	{
		m_Menu.SetStatusLine (3, T ("Cinta: |(ninguna)|"));
		m_Menu.SetStatusLine (4, "");
	}

	CString Volume;
	if (m_bMute)
	{
		Volume = T ("silencio");
	}
	else
	{
		Volume.Format ("%u%%", m_nVolume);
	}
	Line.Format (  m_pSpectrum->HasTSFM () ? T ("Sonido: |%s|, TS FM |%s|, vol. |%s|")
		     : m_pSpectrum->HasTurboSound () ? T ("Sonido: |%s|, AY ×2 |%s|, vol. |%s|")
						     : T ("Sonido: |%s|, AY |%s|, vol. |%s|"), T (m_pSoundName),
		     AYStereoNames[m_pSpectrum->GetAY ()->GetStereoMode ()], (const char *) Volume);
	m_Menu.SetStatusLine (6, Line);

	if (m_pSpectrum->IsCartridgeInserted ())
	{
		Line.Format (T ("Cartucho: |%s|"), m_CartridgeName[0] != '\0' ? m_CartridgeName : T ("(snapshot)"));
	}
	else if (m_pSpectrum->IsDivMMCTimex ())
	{
		Line = m_pSpectrum->IsDivIDE () ? T ("divIDE: |esxDOS del TC2068|") : T ("divMMC: |esxDOS del TC2068|");
	}
	else if (!m_pSpectrum->ArePeripheralsAllowed ())
	{
		Line = T ("Periféricos: |no con la ROM del 2068|");
	}
	else
	{
		if (m_pSpectrum->IsSpectranetEnabled ())
		{
			Line.Format (T ("Spectranet: |sí|  ULAplus: |%s|"), m_pSpectrum->IsULAplusActive () ? T ("activo") : T ("no"));
		}
		else if (m_pSpectrum->IsDivMMCActive ())
		{
			Line.Format (m_pSpectrum->IsDivIDE () ? T ("divIDE: |esxDOS|  ULAplus: |%s|") : T ("divMMC: |esxDOS|  ULAplus: |%s|"),
				     m_pSpectrum->IsULAplusActive () ? T ("activo") : T ("no"));
		}
		else if (m_pSpectrum->IsMagic ())
		{
			Line.Format (T ("NMI: |MAGIC (F5)|  ULAplus: |%s|"), m_pSpectrum->IsULAplusActive () ? T ("activo") : T ("no"));
		}
		else
		{
			Line.Format (T ("Multiface: |%s|  ULAplus: |%s|"),
				     m_pSpectrum->IsMultifaceAvailable () ? T ("sí") : T ("no"),
				     m_pSpectrum->IsULAplusActive () ? T ("activo") : T ("no"));
		}
	}
	m_Menu.SetStatusLine (7, Line);
}

// Las líneas del estado de F1 con el ZX81 (fase Z1: lo que tiene de momento)
void CKernel::ZX81StatusLines (void)
{
	CString Line;
	Line.Format (T ("Modelo: |%s| (|%uK|)"), m_pMachine->GetName (), m_pZX81Machine->GetRAMSize ());
	m_Menu.SetStatusLine (0, Line);
	Line.Format (T ("Vel. |x%u|  |%u.%02u c/s|  Carga: |%s|"), m_nSpeed, m_nFPSx100 / 100, m_nFPSx100 % 100,
		     m_pZX81Machine->IsRealLoad () ? T ("real") : T ("instantánea"));
	m_Menu.SetStatusLine (1, Line);
	const char *pEdition = CurrentOption ("zx81rom", "3");
	if (m_pZX81Machine->GetBoard () == BoardZX80)
	{
		Line.Format (T ("ROM: |4K|  Imagen: |%s|"), m_pZX81Machine->IsNTSC () ? "60 Hz" : "50 Hz");
	}
	else
	{
		Line.Format (T ("ROM: |%c.ª edición|  Imagen: |%s|"), pEdition[0] == '1' || pEdition[0] == '2' ? pEdition[0] : '3',
			     m_pZX81Machine->IsNTSC () ? "60 Hz" : "50 Hz");
	}
	m_Menu.SetStatusLine (2, Line);
	for (unsigned i = 3; i < 8; i++)
	{
		m_Menu.SetStatusLine (i, "");
	}
}

// Qué modelos tienen ROM, para el selector de modelo (F7 y la configuración):
// bit i, la fila i del registro; ModelCount + n, los otros (OtherModelList)
void CKernel::UpdateModelAvailable (void)
{
	u32 nMask = 0;
	for (unsigned i = 0; i < ModelCount; i++)
	{
		if (m_pSpectrum->IsModelAvailable (ModelList[i].Model))
		{
			nMask |= 1U << i;
		}
	}
	for (unsigned i = 0; i < OtherZX81Plus; i++)
	{
		if (IsRealZX81ROMPresent ((TOtherModel) i))
		{
			nMask |= 1U << (ModelCount + i);
		}
	}
	if (IsZX81ROMPresent ())
	{
		nMask |= 1U << (ModelCount + OtherZX81Plus);
	}
	if (IsJupiterAceROMPresent ())
	{
		nMask |= 1U << (ModelCount + OtherJupiterAce);
	}
	if (IsSAMROMPresent ())
	{
		nMask |= 1U << (ModelCount + OtherSAMCoupe);
	}
	m_Menu.SetModelAvailable (nMask);
	m_Settings.SetModelAvailable (nMask);		// (y la configuración desde la web)
}

// ---------------------------------------------------------------------------
// Spec256: un .256 (el de Alberto Conde) o el .GFX del paquete clásico, que
// trae al lado el .SNA, y si los hay el .CFG, el .B00 y el .PAL, con el mismo
// nombre (spec256file.h). Pasa al modelo Spec256 y lo arranca con sus colores

// Un fichero del paquete al lado del .GFX: el mismo nombre con otra extensión
// (FatFs no distingue mayúsculas); con '/' delante, ese nombre en la misma
// carpeta. -1 si no está o no cabe en nMax
int CKernel::ReadSpec256Part (const char *pGFX, const char *pExt, u8 *pBuffer, unsigned nMax)
{
	unsigned nLen = strlen (pGFX);
	if (nLen < 4 || strncmp (pGFX, "ZIP:", 4) == 0)		// (en un ZIP, solo el .256)
	{
		return -1;
	}
	unsigned nStem = nLen - 4;
	if (pExt[0] == '/')
	{
		while (nStem > 0 && pGFX[nStem - 1] != '/')
		{
			nStem--;
		}
		pExt++;
	}
	CString Path;
	for (unsigned i = 0; i < nStem; i++)
	{
		char c[2] = {pGFX[i], '\0'};
		Path.Append (c);
	}
	Path.Append (pExt);
	int nSize = SourceSize (Path);
	if (nSize < 0 || (unsigned) nSize > nMax || !ReadSource (Path, pBuffer, (unsigned) nSize))
	{
		return nSize < 0 ? -1 : (int) nMax + 1;		// (no cabe: ni se lee)
	}
	return nSize;
}

struct TSpec256PartParam
{
	CKernel *pKernel;
	const char *pGFX;
};

int CKernel::Spec256PartCallback (const char *pExt, uint8_t *pBuffer, unsigned nMax, void *pParam)
{
	TSpec256PartParam *p = (TSpec256PartParam *) pParam;
	return p->pKernel->ReadSpec256Part (p->pGFX, pExt, pBuffer, nMax);
}

boolean CKernel::LoadSpec256 (const char *pPath)
{
	int nSourceSize = SourceSize (pPath);
	if (nSourceSize < 0)
	{
		ShowMessage (T ("No se puede abrir el fichero"));
		return FALSE;
	}
	unsigned nSize = (unsigned) nSourceSize;

	TSpec256Game *pGame = new TSpec256Game;
	if (pGame == 0)
	{
		ShowMessage (T ("No hay memoria"));
		return FALSE;
	}

	const char *pError;
	unsigned nLen = strlen (pPath);
	if (nLen > 4 && strcasecmp (pPath + nLen - 4, ".gfx") == 0)
	{
		// el .GFX en m_pWork; lo demás lo pide el cargador
		if (nSize != 0x60000 || !ReadSource (pPath, m_pWork, nSize))
		{
			pError = N_("Spec256: el .GFX no es de 393216 bytes");
		}
		else
		{
			const char *pName = pPath;
			for (const char *p = pPath; *p != '\0'; p++)
			{
				if (*p == '/')
				{
					pName = p + 1;
				}
			}
			TSpec256PartParam Param = {this, pPath};
			pError = Spec256LoadClassic (m_pWork, nSize, pName, Spec256PartCallback, &Param, pGame);
		}
	}
	else if (nSize > WORK_BUFFER_SIZE || !ReadSource (pPath, m_pWork, nSize))
	{
		pError = N_("No es un juego de Spec256 (.256)");
	}
	else if (nLen > 4 && strcasecmp (pPath + nLen - 4, ".ezx") == 0)
	{
		// el .ezx de EmuZWin (y un .CFG al lado, si lo hay)
		const char *pName = pPath;
		for (const char *p = pPath; *p != '\0'; p++)
		{
			if (*p == '/')
			{
				pName = p + 1;
			}
		}
		TSpec256PartParam Param = {this, pPath};
		pError = Spec256LoadEZX (m_pWork, nSize, pName, Spec256PartCallback, &Param, pGame);
	}
	else if (Spec256IsK256 (m_pWork, nSize))
	{
		pError = Spec256LoadK256 (m_pWork, nSize, pGame);	// el de Karabas Go
	}
	else if (!Spec256Is256 (nSize))
	{
		pError = N_("No es un juego de Spec256 (.256)");
	}
	else
	{
		pError = Spec256Load256 (m_pWork, nSize, pGame);
	}

	if (pError == 0)
	{
		// el Spec256, o el Spec256 128K con los juegos de 128K
		TModel Model = pGame->b128K ? ModelSpec256_128 : ModelSpec256;
		if (m_pSpectrum->GetModel () != Model || IsZX81Active () || IsRealZX81Active ())
		{
			SetModel (Model);
		}
		pError = m_pSpectrum->LoadSpec256 (pGame);
	}
	if (pError != 0)
	{
		delete pGame;
		ShowMessage (T (pError));
		return FALSE;
	}

	// el nombre del fichero, o los créditos del juego (CRD1)
	const char *pName = pPath;
	for (const char *p = pPath; *p != '\0'; p++)
	{
		if (*p == '/' || *p == ':')
		{
			pName = p + 1;
		}
	}
	CString Message;
#if RASPPI == 1
	if (m_pSpectrum->HasTurboSound ())
	{
		Message = T ("Spec256 con TurboSound: en la Pi 1 va justo");
	}
	else
#endif
	if (pGame->bNewer)
	{
		Message = T ("Spec256: el juego pide una versión más nueva");
	}
	else if (m_bSpec256Credit && pGame->Credit[0][0] != '\0')
	{
		Message.Format ("%s%s%s", pGame->Credit[0], pGame->Credit[1][0] != '\0' ? " - " : "", pGame->Credit[1]);
	}
	else
	{
		Message.Format ("Spec256: %s", pName);
	}
	ShowMessage (Message);
	delete pGame;
	return TRUE;
}
