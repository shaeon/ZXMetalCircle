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
		m_pJupiterAce->SetFiles (&m_ZX8xSD);	// LOAD nombre y SAVE, a la SD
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
	ConfigureZX81Save ();
	ConfigureAceSound ();
	m_pJupiterAce->SetRealLoad (m_pSpectrum->GetTapeMode () == TapeModeNormal);	// (F6)
	m_pJupiterAce->GetAudio ()->SetTapeSound (strcmp (CurrentOption ("tapesound", "1"), "0") != 0);
	m_nNextFrameTime = 0;
}

// Un .tap o un .tzx del Ace (desde el navegador, la web o un ZIP; también desde otra
// máquina): pasa al Ace y queda puesto como la cinta. Su carpeta, para LOAD
// nombre de lo que no esté en ella
boolean CKernel::LoadAceTape (const char *pPath)
{
	int nSize = SourceSize (pPath);
	static u8 Buffer[0x20000];
	boolean bFits = nSize <= (int) sizeof Buffer;	// (las del SAM Coupé pueden ser más largas)
	if (nSize <= 0 || (bFits && !ReadSource (pPath, Buffer, (unsigned) nSize)))
	{
		ShowMessage (T ("No se puede abrir el fichero"));
		return FALSE;
	}
	if (!bFits || !CJupiterAce::IsAceTape (Buffer, (unsigned) nSize))
	{
		// un .tap (o .tzx) del Spectrum con el Ace en marcha: al Spectrum
		StopRealZX81 ();
		SyncSetting ("model");
		return LoadTape (pPath);
	}
	if (!IsJupiterAceActive ())
	{
		if (!StartJupiterAce ())
		{
			return FALSE;
		}
		SyncSetting ("model");
	}
	if (!m_pJupiterAce->InsertTape (Buffer, (unsigned) nSize))
	{
		ShowMessage (T ("No es una cinta del Jupiter Ace"));
		return FALSE;
	}

	m_ZX8xSD.m_TapeDir = "SD:/saves";
	const char *pSlash = strrchr (pPath, '/');
	if (strncmp (pPath, "SD:", 3) == 0 && pSlash != 0)
	{
		char Dir[256];
		size_t nDir = (size_t) (pSlash - pPath) < sizeof Dir - 1 ? (size_t) (pSlash - pPath) : sizeof Dir - 1;
		memcpy (Dir, pPath, nDir);
		Dir[nDir] = '\0';
		m_ZX8xSD.m_TapeDir = Dir;
	}
	ShowMessage (T ("Cinta puesta: LOAD nombre (o BLOAD)"));
	return TRUE;
}

// Uno de los que no son un Spectrum (OtherModelList, machine.h)
boolean CKernel::StartOtherModel (TOtherModel Model)
{
	switch (Model)
	{
	case OtherZX81Plus:	return StartZX81 (0);
	case OtherJupiterAce:	return StartJupiterAce ();
	case OtherSAMCoupe:	return StartSAM ();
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
	if (IsSAMActive ())
	{
		return OtherSAMCoupe;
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

// F2 y F3 con el Ace: la cinta en marcha o parada (en la carga real) y
// rebobinarla
void CKernel::AceTapeKey (boolean bRewind)
{
	if (m_pJupiterAce->GetTapeBlocks () == 0)
	{
		ShowMessage (T ("No hay cinta"));
	}
	else if (bRewind)
	{
		m_pJupiterAce->TapeRewind ();
		ShowMessage (T ("Cinta rebobinada"));
	}
	else
	{
		m_pJupiterAce->TapePlayStop ();
		ShowMessage (  m_pJupiterAce->IsTapePlaying () ? T ("Cinta en marcha")
			     : m_pJupiterAce->GetTapeBlock () >= m_pJupiterAce->GetTapeBlocks () ? T ("Fin de la cinta")
			     : T ("Cinta parada"));
	}
}

// Lo que se oye: el altavoz, el MIC o los dos (sin reset)
void CKernel::ConfigureAceSound (void)
{
	const char *pSound = CurrentOption ("acesound", "speaker");
	m_pJupiterAce->SetSoundSource (  strcmp (pSound, "mic") == 0 ? CJupiterAce::SoundMic
				       : strcmp (pSound, "both") == 0 ? CJupiterAce::SoundBoth : CJupiterAce::SoundSpeaker);
}
