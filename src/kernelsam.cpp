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
	m_pSAM->SetRAMSize (atoi (CurrentOption ("samram", "512")));
	m_nNextFrameTime = 0;
}

// F1: su estado
void CKernel::SAMStatusLines (void)
{
	CString Line;
	Line.Format (T ("Modelo: |%s| (|%uK|)"), m_pMachine->GetName (), m_pSAM->GetRAMSize ());
	m_Menu.SetStatusLine (0, Line);
	Line.Format (T ("Vel. |x%u|  |%u.%02u c/s|"), m_nSpeed, m_nFPSx100 / 100, m_nFPSx100 % 100);
	m_Menu.SetStatusLine (1, Line);
	for (unsigned i = 2; i < 8; i++)
	{
		m_Menu.SetStatusLine (i, "");
	}
}
