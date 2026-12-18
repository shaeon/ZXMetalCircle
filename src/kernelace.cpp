//
// kernelace.cpp - El Jupiter Ace (jupiterace.h): otra máquina, como el ZX81
// de verdad (kernelzx81.cpp). Su ROM, roms/jupiterace.rom, no viene con el
// emulador: la pone quien la tenga (sin ella, sale «falta la ROM» en F7).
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
#include <string.h>

#define ACE_ROM_NAME		"jupiterace.rom"

boolean CKernel::IsJupiterAceROMPresent (void)
{
	if (m_pAceROM != 0)
	{
		return TRUE;
	}
	FILINFO Info;
	return    m_bSDMounted
	       && f_stat ("SD:/roms/" ACE_ROM_NAME, &Info) == FR_OK
	       && Info.fsize == ACE_ROM_SIZE;
}

boolean CKernel::StartJupiterAce (void)
{
	if (m_pAceROM == 0)
	{
		m_pAceROM = LoadROMFile (ACE_ROM_NAME, ACE_ROM_SIZE);
		if (m_pAceROM == 0)
		{
			ShowMessage (T ("Falta roms/jupiterace.rom (ver LEEME)"));
			return FALSE;
		}
	}
	if (m_pJupiterAce == 0)
	{
		m_pJupiterAce = new CJupiterAce (&m_Keyboard);
		m_pJupiterAce->DebugAttach (&m_Debug);	// (el depurador de la web)
		UpdateDebugHooks ();
		m_pJupiterAce->SetROM (m_pAceROM);
	}

	StopZX81 ();				// (la ZX81+, si estaba)
	EsxFolderToImage (TRUE);
	ConfigureJupiterAce ();			// (con reset: como al encenderlo)
	SetMachine (m_pJupiterAce);

	CString Message;
	Message.Format (T ("Modelo: %s"), m_pMachine->GetName ());
	ShowMessage (Message);
	return TRUE;
}

// Sus opciones: la ampliación de RAM (con reset)
void CKernel::ConfigureJupiterAce (void)
{
	m_pJupiterAce->SetRAMExpansion (atoi (CurrentOption ("aceram", "0")));
	m_nNextFrameTime = 0;
}

// Uno de los que no son un Spectrum (OtherModelList, machine.h)
boolean CKernel::StartOtherModel (TOtherModel Model)
{
	switch (Model)
	{
	case OtherZX81Plus:	return StartZX81 (0);
	case OtherJupiterAce:	return StartJupiterAce ();
	default:		return Model < OtherZX81Plus && StartRealZX81 (Model);
	}
}

// El que corre, si es uno de esos (OtherModelCount: un Spectrum)
TOtherModel CKernel::ActiveOtherModel (void) const
{
	if (IsJupiterAceActive ())
	{
		return OtherJupiterAce;
	}
	if (IsRealZX81Active ())
	{
		return (TOtherModel) m_pZX81Machine->GetBoard ();	// (en el orden de TZX8xBoard)
	}
	if (IsZX81Active ())
	{
		return OtherZX81Plus;
	}
	return OtherModelCount;
}
