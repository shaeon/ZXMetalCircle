//
// kernelsam.cpp - El SAM Coupé (samcoupe.h): otra máquina, como el ZX81 y el
// Jupiter Ace. Su ROM (la 3.0), roms/samcoupe.rom, viene con el emulador: su
// autor, el Dr. Andy Wright, deja distribuirla. La del Atom Lite, samatom.rom,
// es la misma con el arranque de Edwin Blink.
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

#define SAM_ROM_NAME		"samcoupe.rom"
#define SAM_ATOM_ROM_NAME	"samatom.rom"
#define SAM_DOS_NAME		"masterdos.bin"
#define SAM_DOS_MAX		0x8000

boolean CKernel::IsSAMROMPresent (void)
{
	if (m_pSAMROM != 0)
	{
		return TRUE;
	}
	FILINFO Info;
	return    m_bSDMounted
	       && f_stat ("SD:/roms/" SAM_ROM_NAME, &Info) == FR_OK
	       && Info.fsize == SAM_ROM_SIZE;
}

boolean CKernel::StartSAM (void)
{
	if (m_pSAMROM == 0)
	{
		m_pSAMROM = LoadROMFile (SAM_ROM_NAME, SAM_ROM_SIZE);
		if (m_pSAMROM == 0)
		{
			ShowMessage (T ("Falta roms/samcoupe.rom (ver LEEME)"));
			return FALSE;
		}
	}
	if (m_pSAM == 0)
	{
		m_pSAM = new CSAMCoupe (&m_Keyboard);
		m_pSAM->DebugAttach (&m_Debug);		// (el depurador de la web)
		UpdateDebugHooks ();
		m_pSAM->SetROM (m_pSAMROM);
		m_pSAM->SetTape (&m_Tape);
		if (m_EarInput.IsEnabled ())
		{
			m_pSAM->SetEarInput (&m_EarInput);
		}
	}

	StopZX81 ();				// (la ZX81+, si estaba)
	EsxFolderToImage (TRUE);
	ConfigureSAM ();			// (como al encenderlo)
	const char *pError = m_SAMHDDPath[0] == '\0' ? AttachSAMSetting () : 0;
	SetMachine (m_pSAM);

	if (pError != 0)
	{
		ShowMessage (T (pError));
		return TRUE;
	}
	CString Message;
	Message.Format (T ("Modelo: %s"), m_pMachine->GetName ());
	ShowMessage (Message);
	return TRUE;
}

// Sus opciones: la memoria (apaga y enciende)
void CKernel::ConfigureSAM (void)
{
	m_pSAM->SetExternalRAM (atoi (CurrentOption ("samext", "0")));
	m_pSAM->SetRAMSize (atoi (CurrentOption ("samram", "512")));
	m_pSAM->SetDiskAcceleration (strcmp (CurrentOption ("diskaccel", "0"), "1") == 0);
	m_pSAM->SetMIDIOut (m_MIDIOut != MIDIOutNone);
	ApplyTapeMode ();
	m_pSAM->SetSaveHandler (m_bSDMounted && strcmp (CurrentOption ("savetrap", "1"), "0") != 0 ? this : 0);
	m_pSAM->GetAudio ()->SetTapeSound (strcmp (CurrentOption ("tapesound", "1"), "0") != 0);
	ConfigureSAMDOS ();
	ConfigureSAMSound ();
	m_nNextFrameTime = 0;
}

void CKernel::ConfigureSAMSound (void)
{
	const char *pSID = CurrentOption ("samsid", "6581");
	m_pSAM->SetSID (strcmp (pSID, "0") != 0, strcmp (pSID, "8580") == 0);
	m_pSAM->SetBlueAlpha (strcmp (CurrentOption ("samblue", "1"), "0") != 0);
}

// El DOS para los discos que no lo llevan. Si falta el fichero, no arrancan
// («No DOS»), como en la máquina de verdad
void CKernel::ConfigureSAMDOS (void)
{
	u8 *pDOS = new u8[SAM_DOS_MAX];		// (m_pWork puede llevar ya un disco)
	unsigned nSize = 0;
	if (strcmp (CurrentOption ("samdos", "1"), "1") == 0)
	{
		nSize = ReadWholeFile ("SD:/roms/" SAM_DOS_NAME, pDOS, SAM_DOS_MAX);
	}
	m_pSAM->SetBootDOS (nSize != 0 ? pDOS : 0, nSize, "masterdos");
	delete [] pDOS;
}

////////////////////////////////////////////////////////////////////////////////
// La cinta

void CKernel::MachineTapePlay (void)
{
	if (IsSAMActive ())	m_pSAM->TapePlay ();
	else			m_pSpectrum->TapePlay ();
}

void CKernel::MachineTapeStop (void)
{
	if (IsSAMActive ())	m_pSAM->TapeStop ();
	else			m_pSpectrum->TapeStop ();
}

void CKernel::MachineTapeInserted (void)
{
	if (IsSAMActive ())	m_pSAM->TapeInserted ();
	else			m_pSpectrum->TapeInserted ();
}

// tape= y F6: el del Spectrum es el que manda
void CKernel::ApplyTapeMode (void)
{
	if (m_pSAM != 0)
	{
		m_pSAM->SetTapeMode (m_pSpectrum->GetTapeMode ());
	}
}

////////////////////////////////////////////////////////////////////////////////
// Sus disquetes (.MGT, .SAD y .DSK) y los programas sueltos (.SBT)

static boolean IsProgram (const char *pPath)
{
	size_t nLen = strlen (pPath);
	return nLen > 4 && strcasecmp (pPath + nLen - 4, ".sbt") == 0;
}

// Desde el navegador, la web o un ZIP va al 1 y arranca de él (reset y F9,
// BOOT); también desde otra máquina, que pasa al SAM. Desde la pantalla de
// unidades solo se pone. Sin ruta: disquete nuevo en la primera unidad libre
void CKernel::InsertSAMDisk (const char *pPath, int nForceUnit)
{
	SaveDisks (TRUE);

	unsigned nSize = 0;
	if (pPath != 0)
	{
		nSize = ReadWholeFile (pPath, m_pWork, WORK_BUFFER_SIZE);
		if (nSize == 0)
		{
			ShowMessage (T ("No se pudo leer el disquete"));
			return;
		}
	}
	boolean bChangeModel = !IsSAMActive ();
	if (bChangeModel)
	{
		if (!StartSAM ())
		{
			return;
		}
		SyncSetting ("model");
	}

	unsigned nUnit = 0;
	if (nForceUnit == 1 && m_pSAM->HasAtomLite ())
	{
		ShowMessage (T ("Con el Atom Lite no hay disquete 2"));
		return;
	}
	if (pPath == 0 && m_pSAM->HasDisk (0) && !m_pSAM->HasDisk (1) && !m_pSAM->HasAtomLite ())
	{
		nUnit = 1;
	}
	if (nForceUnit >= 0)
	{
		nUnit = (unsigned) nForceUnit;
	}

	if (pPath != 0)
	{
		const char *pError = m_pSAM->InsertDisk (nUnit, m_pWork, nSize, IsProgram (pPath));
		if (pError != 0)
		{
			ShowMessage (T (pError));
			return;
		}
		strncpy (m_SAMPath[nUnit], pPath, MENU_PATH_LEN - 1);
		m_SAMPath[nUnit][MENU_PATH_LEN - 1] = '\0';
	}
	else
	{
		if (!m_pSAM->InsertBlankDisk (nUnit))
		{
			ShowMessage (T ("No se pudo crear el disquete"));
			return;
		}
		m_SAMPath[nUnit][0] = '\0';	// (se le dará nombre al grabarlo)
	}

	if (pPath != 0 && nUnit == 0 && (nForceUnit < 0 || bChangeModel))
	{
		m_pSAM->BootDisk ();
	}

	const char *pName = pPath != 0 ? pPath : T ("disquete nuevo");
	const char *pSlash = strrchr (pName, '/');
	CString Message;
	Message.Format ("%s%u: %s", bChangeModel ? "SAM Coupé  " : "", nUnit + 1, pSlash != 0 ? pSlash + 1 : pName);
	ShowMessage (Message);
}

void CKernel::EjectSAMDisk (unsigned nUnit)
{
	if (nUnit < SAM_DRIVES && m_pSAM->HasDisk (nUnit))
	{
		SaveDisks (TRUE);
		m_pSAM->EjectDisk (nUnit);
		m_SAMPath[nUnit][0] = '\0';
		ShowMessage (nUnit == 0 ? T ("Disquete 1: expulsado") : T ("Disquete 2: expulsado"));
	}
}

// Los que se han escrito, a su fichero (los nuevos, a saves/disk_NNN.mgt). Si
// lo escrito ya no cabe en un .MGT o un .SAD (otro formato), a un .DSK al
// lado, y sigue en él
void CKernel::SaveSAMDisks (void)
{
	for (unsigned i = 0; i < SAM_DRIVES; i++)
	{
		if (!m_pSAM->HasDisk (i) || !m_pSAM->GetDisk (i)->IsModified ())
		{
			continue;
		}
		const char *pExt;
		unsigned nSize = m_pSAM->GetDisk (i)->Save (m_pWork, WORK_BUFFER_SIZE, &pExt);
		CString Path (m_SAMPath[i]);
		if (m_SAMPath[i][0] == '\0' || pExt[0] != '\0')
		{
			CString Base ("SD:/saves/disk");
			if (m_SAMPath[i][0] == '\0')
			{
				f_mkdir ("SD:/saves");
				pExt = pExt[0] != '\0' ? pExt : ".mgt";
			}
			else
			{
				char Name[MENU_PATH_LEN];
				strcpy (Name, m_SAMPath[i]);
				char *pDot = strrchr (Name, '.');
				if (pDot != 0)
				{
					*pDot = '\0';
				}
				Base = Name;
			}
			FILINFO Info;
			unsigned nNumber = 1;
			do
			{
				Path.Format ("%s_%03u%s", (const char *) Base, nNumber++, pExt);
			}
			while (f_stat (Path, &Info) == FR_OK && nNumber < 1000);
			strncpy (m_SAMPath[i], Path, MENU_PATH_LEN - 1);
			m_SAMPath[i][MENU_PATH_LEN - 1] = '\0';
		}

		CString Message;
		if (nSize != 0 && WriteFile (Path, m_pWork, nSize, FALSE))
		{
			m_pSAM->GetDisk (i)->ClearModified ();
			Message.Format (T ("Disquete %c: grabado en %s"), '1' + i, m_SAMPath[i] + 4);
		}
		else
		{
			Message.Format (T ("Error al grabar el disquete %c:"), '1' + i);
		}
		ShowMessage (Message);
	}
}

////////////////////////////////////////////////////////////////////////////////
// El Atom Lite: su tarjeta es una imagen (.HDF, .IMG...), aparte de la del
// Spectrum. Con ella va su ROM, que arranca el B-DOS del disco, y no hay
// segunda disquetera

const char *CKernel::AttachSAMHardDisk (const char *pPath, boolean bPowerOn)
{
	if (strlen (pPath) >= MENU_PATH_LEN)
	{
		return N_("No se pudo abrir la imagen");
	}
	CString Path (pPath);				// (puede ser m_SAMHDDPath)
	DetachSAMHardDisk ();
	if (strcasecmp (Path, m_HDDPath) == 0)		// la misma imagen, solo en un sitio
	{
		m_pSpectrum->GetSDCard ()->Insert (0);
		m_HardDisk.Close ();
		m_HDDPath[0] = '\0';
	}

	const char *pError = m_SAMHardDisk.Open (Path);
	unsigned nCylinders, nHeads, nSectors;
	m_SAMHardDisk.GetGeometry (&nCylinders, &nHeads, &nSectors);
	if (   pError == 0
	    && CAtomLite::GetKind (&m_SAMHardDisk, nCylinders, nHeads, nSectors) == CAtomLite::KindAtom)
	{
		m_SAMHardDisk.Close ();
		pError = N_("Es del Atom, no del Atom Lite");
	}
	if (pError != 0)
	{
		if (bPowerOn)
		{
			m_pSAM->PowerOn ();		// (se ha sacado el que hubiera)
		}
		return pError;
	}

	if (m_pSAM->HasDisk (1))
	{
		SaveDisks (TRUE);
		m_pSAM->EjectDisk (1);
		m_SAMPath[1][0] = '\0';
	}
	strcpy (m_SAMHDDPath, Path);
	m_pSAM->GetAtomLite ()->SetDisk (&m_SAMHardDisk, nCylinders, nHeads, nSectors);
	m_pSAM->GetAtomLite ()->SetHostTime (CTimer::Get ()->GetLocalTime ());

	if (m_pSAMAtomROM == 0)
	{
		m_pSAMAtomROM = LoadROMFile (SAM_ATOM_ROM_NAME, SAM_ROM_SIZE);
	}
	if (m_pSAMAtomROM != 0)			// (sin ella, el B-DOS arranca de un disquete)
	{
		m_pSAM->SetROM (m_pSAMAtomROM, FALSE);
	}
	if (bPowerOn)
	{
		m_pSAM->PowerOn ();
	}
	return 0;
}

void CKernel::DetachSAMHardDisk (void)
{
	if (m_SAMHDDPath[0] == '\0')
	{
		return;
	}
	m_pSAM->GetAtomLite ()->SetDisk (0);
	m_SAMHardDisk.Close ();			// (con lo que quede por escribir)
	m_SAMHDDPath[0] = '\0';
	m_pSAM->SetROM (m_pSAMROM, FALSE);
}

// Desde el navegador, la web, un ZIP o la pantalla de unidades. Apaga y
// enciende: la ROM lo busca al arrancar
void CKernel::MountSAMHardDisk (const char *pPath)
{
	CString Path (pPath);
	boolean bChangeModel = !IsSAMActive ();
	if (bChangeModel)
	{
		if (!StartSAM ())
		{
			return;
		}
		SyncSetting ("model");
	}
	const char *pError = AttachSAMHardDisk (Path, TRUE);
	m_nNextFrameTime = 0;
	if (pError != 0)
	{
		ShowMessage (T (pError));
		return;
	}
	if (m_pSAMAtomROM == 0)
	{
		ShowMessage (T ("Falta roms/samatom.rom (ver LEEME)"));
		return;
	}
	const char *pSlash = strrchr (Path, '/');
	CString Message;
	Message.Format ("%sAtom Lite: %s (%u MB)", bChangeModel ? "SAM Coupé  " : "",
			pSlash != 0 ? pSlash + 1 : (const char *) Path, m_SAMHardDisk.GetSectors () / 2048);
	ShowMessage (Message);
}

// samhdd=: el que se pone al encender el SAM. Al cambiarlo, ya
const char *CKernel::AttachSAMSetting (void)
{
	const char *pValue = CurrentOption ("samhdd", "none");
	if (!m_bSDMounted || *pValue == '\0' || strcmp (pValue, "none") == 0 || strcmp (pValue, "0") == 0)
	{
		return 0;
	}
	CString Path;
	Path.Format (strncmp (pValue, "SD:", 3) == 0 ? "%s" : "SD:/%s", pValue);
	return AttachSAMHardDisk (Path, TRUE);
}

void CKernel::ChangeSAMHardDisk (void)
{
	DetachSAMHardDisk ();
	m_pSAM->PowerOn ();
	const char *pError = AttachSAMSetting ();
	if (pError != 0)
	{
		ShowMessage (T (pError));
	}
	m_nNextFrameTime = 0;
}

// ¿Es la imagen de un Atom Lite, con su B-DOS?
boolean CKernel::IsSAMHardDisk (const char *pPath)
{
	CHardDiskImage *pDisk = new CHardDiskImage;
	boolean bResult = FALSE;
	if (pDisk->Open (pPath) == 0)
	{
		unsigned nCylinders, nHeads, nSectors;
		pDisk->GetGeometry (&nCylinders, &nHeads, &nSectors);
		bResult = CAtomLite::GetKind (pDisk, nCylinders, nHeads, nSectors) == CAtomLite::KindAtomLite;
	}
	delete pDisk;
	return bResult;
}

void CKernel::UpdateSAMHardDisk (void)
{
	if (!m_SAMHardDisk.IsOpen ())
	{
		return;
	}
	m_pSAM->GetAtomLite ()->SetHostTime (CTimer::Get ()->GetLocalTime ());
	u64 nNow = CTimer::GetClockTicks64 ();
	if (m_pSAM->GetAtomLite ()->IsActive ())
	{
		m_nHDActivity = nNow;
	}
	else if (m_SAMHardDisk.IsDirty () && nNow - m_nHDActivity >= 1000000)
	{
		m_SAMHardDisk.Flush ();		// tras un segundo sin usarlo
	}
}

////////////////////////////////////////////////////////////////////////////////
// Sus snapshots (.ssn, samstate.cpp). Los disquetes y el disco duro van por
// su nombre, desde la raíz de la SD

// Antes de grabar uno: lo escrito en los disquetes, a sus ficheros
void CKernel::PrepareSAMState (void)
{
	SaveDisks (TRUE);
	auto Name = [] (const char *pPath) { return strncmp (pPath, "SD:/", 4) == 0 ? pPath + 4 : pPath; };
	for (unsigned i = 0; i < SAM_DRIVES; i++)
	{
		m_pSAM->SetDiskName (i, Name (m_SAMPath[i]));
	}
	m_pSAM->SetAtomName (Name (m_SAMHDDPath));
}

// Después de cargarlo: los que llevaba. El que ya no esté, se avisa
boolean CKernel::SAMStateLoaded (CString *pMessage)
{
	boolean bMissing = FALSE;
	const char *pAtom = m_pSAM->GetAtomName ();
	CString AtomPath;
	AtomPath.Format ("SD:/%s", pAtom);
	if (pAtom[0] == '\0')
	{
		DetachSAMHardDisk ();
	}
	else if (strcmp (AtomPath, m_SAMHDDPath) != 0 && AttachSAMHardDisk (AtomPath, FALSE) != 0)
	{
		const char *pSlash = strrchr (pAtom, '/');
		pMessage->Format (T ("Falta su disco duro: %s"), pSlash != 0 ? pSlash + 1 : pAtom);
		bMissing = TRUE;
	}
	for (unsigned i = 0; i < SAM_DRIVES; i++)
	{
		if (!m_pSAM->IsDiskWanted (i))
		{
			m_pSAM->EjectDisk (i);
			m_SAMPath[i][0] = '\0';
			continue;
		}
		const char *pName = m_pSAM->GetDiskName (i);
		if (pName[0] == '\0')			// uno nuevo, sin nada
		{
			m_SAMPath[i][0] = '\0';
			m_pSAM->InsertBlankDisk (i);
			continue;
		}
		CString Path;
		Path.Format ("SD:/%s", pName);
		if (m_pSAM->HasDisk (i) && strcmp (Path, m_SAMPath[i]) == 0)
		{
			continue;				// (ya está puesto)
		}
		unsigned nSize = strlen (Path) < MENU_PATH_LEN ? ReadWholeFile (Path, m_pWork, WORK_BUFFER_SIZE) : 0;
		if (nSize != 0 && m_pSAM->InsertDisk (i, m_pWork, nSize, IsProgram (Path)) == 0)
		{
			strcpy (m_SAMPath[i], Path);
			continue;
		}
		m_pSAM->EjectDisk (i);
		m_SAMPath[i][0] = '\0';
		if (!bMissing)
		{
			const char *pSlash = strrchr (pName, '/');
			pMessage->Format (T ("Falta su disquete: %s"), pSlash != 0 ? pSlash + 1 : pName);
			bMissing = TRUE;
		}
	}
	return bMissing;
}

// F1: su estado
void CKernel::SAMStatusLines (void)
{
	CString Line;
	Line.Format (T ("Modelo: |%s| (|%uK|)"), m_pMachine->GetName (), m_pSAM->GetRAMSize ());
	if (m_pSAM->GetExternalRAM () != 0)
	{
		CString RAM;
		RAM.Format (" |+%u MB|", m_pSAM->GetExternalRAM ());
		Line.Append (RAM);
	}
	m_Menu.SetStatusLine (0, Line);
	Line.Format (T ("Vel. |x%u|  |%u.%02u c/s|"), m_nSpeed, m_nFPSx100 / 100, m_nFPSx100 % 100);
	m_Menu.SetStatusLine (1, Line);
	Line.Format (T ("Disquetes: 1:|%s| 2:|%s|"), m_pSAM->HasDisk (0) ? T ("sí") : "-", m_pSAM->HasDisk (1) ? T ("sí") : "-");
	if (m_pSAM->HasAtomLite ())
	{
		Line.Format (T ("Disquete: |%s|  Atom Lite: |%u MB|"), m_pSAM->HasDisk (0) ? T ("sí") : "-",
			     m_SAMHardDisk.GetSectors () / 2048);
	}
	m_Menu.SetStatusLine (2, Line);
	// a qué joystick del SAM va cada jugador
	const CSAMKeyboard *pKeyboard = m_pSAM->GetSAMKeyboard ();
	CString Joy (m_Keyboard.GetJoystickMode () == JoystickNone ? "-" : pKeyboard->JoystickOf (0) == 0 ? "1" : "2");
	if (m_Keyboard.GetJoystickMode2 () != JoystickNone)
	{
		Joy.Append (pKeyboard->JoystickOf (1) == 0 ? " + 1" : " + 2");
	}
	Line.Format (T ("Joystick: |%s%s|"), (const char *) Joy, m_Keyboard.IsMousePresent () ? T (" +ratón") : "");
	m_Menu.SetStatusLine (3, Line);
	unsigned nLines = 4;
	if (m_Tape.IsInserted ())
	{
		Line.Format (T ("Cinta: |%s|"), m_Tape.GetName ());
		m_Menu.SetStatusLine (4, Line);
		unsigned nBlock = m_Tape.GetBlock () + 1, nBlocks = m_Tape.GetBlockCount ();
		Line.Format (T ("|Bloque %u de %u%s|%s"), nBlock > nBlocks ? nBlocks : nBlock, nBlocks,
			     m_Tape.IsPlaying () ? T (" (en marcha)") : "",
			     m_Tape.GetUnsupportedBlocks () > 0 ? T (" *no soportados") : "");
		m_Menu.SetStatusLine (5, Line);
		nLines = 6;
	}
	for (unsigned i = nLines; i < 8; i++)
	{
		m_Menu.SetStatusLine (i, "");
	}
}
