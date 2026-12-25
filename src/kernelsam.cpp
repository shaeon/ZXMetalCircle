//
// kernelsam.cpp - El SAM Coupé (samcoupe.h): otra máquina, como el ZX81 y el
// Jupiter Ace. Su ROM (la 3.0), roms/samcoupe.rom, viene con el emulador: su
// autor, el Dr. Andy Wright, deja distribuirla.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "kernel.h"
#include "i18n.h"
#include <circle/string.h>
#include <fatfs/ff.h>
#include <stdlib.h>

#define SAM_ROM_NAME		"samcoupe.rom"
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
	SetMachine (m_pSAM);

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
	m_nNextFrameTime = 0;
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
	if (pPath == 0 && m_pSAM->HasDisk (0) && !m_pSAM->HasDisk (1))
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
// Sus snapshots (.ssn, samstate.cpp). Los disquetes van por su nombre, desde
// la raíz de la SD

// Antes de grabar uno: lo escrito en los disquetes, a sus ficheros
void CKernel::PrepareSAMState (void)
{
	SaveDisks (TRUE);
	for (unsigned i = 0; i < SAM_DRIVES; i++)
	{
		const char *pPath = m_SAMPath[i];
		m_pSAM->SetDiskName (i, strncmp (pPath, "SD:/", 4) == 0 ? pPath + 4 : pPath);
	}
}

// Después de cargarlo: los que llevaba. El que ya no esté, se avisa
boolean CKernel::SAMStateLoaded (CString *pMessage)
{
	boolean bMissing = FALSE;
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
