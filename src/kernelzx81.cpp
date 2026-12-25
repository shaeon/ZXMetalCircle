//
// kernelzx81.cpp
//
// La marca ZX80/ZX81 de F7 (OtherModelList, machine.h):
//
//  - La ZX81+ de Paul Farrow (ver zx81.h): la ROM se carga de roms/zx81.rom,
//    se pone como cartucho del Interface 2 en el 128K y se arranca; al salir
//    (F11, o elegir un modelo con F7) se quita el cartucho. La distribución
//    del teclado se pone según la opción zx81kbd, sin tocar el fichero. Los
//    .P se cargan con CZX81Loader.
//  - El ZX81 de verdad (fase Z1, ver guia-zx81.md): otra máquina,
//    CZX81Machine (zx81machine.h), con la ROM de la 3.ª edición
//    (roms/zx81-ed3.rom). El kernel pasa a emularla en vez del Spectrum
//    (SetMachine); el Spectrum se queda como estaba, sin emularse, hasta que
//    se vuelva a él con F7.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "kernel.h"
#include "i18n.h"
#include <circle/string.h>
#include <circle/util.h>
#include <fatfs/ff.h>
#include <string.h>

boolean CKernel::IsZX81ROMPresent (void)
{
	if (m_pZX81ROM != 0)
	{
		return TRUE;
	}

	FILINFO Info;
	return    m_bSDMounted
	       && f_stat ("SD:/roms/" ZX81_ROM_NAME, &Info) == FR_OK
	       && Info.fsize == ZX81_ROM_SIZE;
}

// Las ROMs del ZX81 de verdad: 8K, las de la 1.ª, 2.ª y 3.ª edición (la
// habitual); sin la 3.ª no está en F7
#define ZX81_REAL_ROM_NAME	"zx81-ed3.rom"

// La del ZX80: 4K
#define ZX80_ROM_NAME		"zx80.rom"

static_assert (   OtherZX80 == (int) BoardZX80 && OtherZX80ROM8K == (int) BoardZX80ROM8K
	       && OtherZX81 == (int) BoardZX81, "OtherModelList y TZX8xBoard, en el mismo orden");

boolean CKernel::IsRealZX81ROMPresent (TOtherModel Model)
{
	boolean bZX80 = Model == OtherZX80;
	if (bZX80 ? m_pZX80ROM != 0 : m_pZX81EdROM[2] != 0)
	{
		return TRUE;
	}

	FILINFO Info;
	return    m_bSDMounted
	       && f_stat (bZX80 ? "SD:/roms/" ZX80_ROM_NAME : "SD:/roms/" ZX81_REAL_ROM_NAME, &Info) == FR_OK
	       && Info.fsize == (bZX80 ? ZX80_ROM_SIZE_4K : ZX81_ROM_SIZE_8K);
}

// El kernel pasa a emular otra máquina: sus ficheros, su teclado y su ritmo
void CKernel::SetMachine (CMachine *pMachine)
{
	// el teclado del ZX81 o del ZX80 (sus signos con SHIFT), o el del Spectrum
	m_Keyboard.SetKeyLayout (  pMachine != m_pZX81Machine || m_pZX81Machine == 0 ? CZXKeyboard::KeyLayoutSpectrum
				 : m_pZX81Machine->GetBoard () == BoardZX80 ? CZXKeyboard::KeyLayoutZX80
				 : CZXKeyboard::KeyLayoutZX81);
	if (m_pMachine == pMachine)
	{
		return;
	}
	m_pMachine = pMachine;
	if (pMachine == m_pSpectrum)	// (la cinta, si la hay, sigue puesta)
	{
		m_pSpectrum->UseTape ();
	}
	else if (m_pSAM != 0 && pMachine == m_pSAM)
	{
		m_pSAM->UseTape ();
	}
	SetFileTypes (m_pMachine->GetFileTypes ());
	m_Input.SetMachineInput (m_pMachine->GetInput ());
	m_Keyboard.ReleaseAll ();
	m_nNextFrameTime = 0;
	ApplySpeaker ();		// (el ZX80/ZX81, por el televisor)
	m_pMachine->GetAudio ()->SetBeeperFilter (strcmp (CurrentOption ("beeperfilter", "1"), "0") != 0);
}

// Sus opciones (las del modelo en la configuración o cmdline.txt): la
// edición de la ROM (no en el ZX80 de 4K), la memoria, el puente de 50/60 Hz
// y el ritmo. Cada una es un cambio en la placa: con reset
void CKernel::ConfigureZX81 (void)
{
	if (m_pZX81Machine->GetBoard () == BoardZX80)
	{
		m_pZX81Machine->SetROM (m_pZX80ROM);
	}
	else
	{
		ConfigureZX81Edition ();
	}
	// el Chroma trae su memoria: 48K y la RAM baja (como pide picozx81)
	boolean bChroma = strcmp (CurrentOption ("zx81chroma", "0"), "1") == 0;
	m_pZX81Machine->SetChroma (bChroma);
	m_pZX81Machine->SetRAMSize (bChroma ? 48 : atoi (CurrentOption ("zx81ram", "16")));
	const char *pWRX = CurrentOption ("zx81wrx", "auto");
	const char *pChr = CurrentOption ("zx81chr", "none");
	m_pZX81Machine->SetHiRes (  strcmp (pWRX, "1") == 0 ? CZX81Machine::WRXOn
				  : strcmp (pWRX, "0") == 0 ? CZX81Machine::WRXOff : CZX81Machine::WRXAuto,
				  bChroma || strcmp (CurrentOption ("zx81lowram", "0"), "1") == 0,
				  strcmp (CurrentOption ("zx81m1not", "0"), "1") == 0,
				    strcmp (pChr, "chr128") == 0 ? CZX81Machine::CharCHR128
				  : strcmp (pChr, "qsudg") == 0 ? CZX81Machine::CharQSUDG : CZX81Machine::CharNone);
	m_pZX81Machine->SetNTSC (strcmp (CurrentOption ("zx81hz", "50"), "60") == 0);
	m_pZX81Machine->SetExactSpeed (strcmp (CurrentOption ("zx81fps", "smooth"), "exact") == 0);
	m_pZX81Machine->SetVHoldAuto (strcmp (CurrentOption ("zx81vhold", "auto"), "auto") == 0);
	m_bZX8xTapeMessages = strcmp (CurrentOption ("zx81tapemsg", "0"), "1") == 0;
	ConfigureZX81Save ();
	ConfigureZX81Sound ();
	m_pZX81Machine->SetRealLoad (m_pSpectrum->GetTapeMode () == TapeModeNormal);	// (F6)
	m_pZX81Machine->GetAudio ()->SetTapeSound (strcmp (CurrentOption ("tapesound", "1"), "0") != 0);
	m_nNextFrameTime = 0;
}

// El SAVE del ZX80/ZX81 y del Ace (sin reset). Con «SAVE a la SD»
// (savetrap=1), al momento (zx81save=flash) o el de la ROM, con sus rayas y
// su sonido, escuchado y guardado igual (zx81save=real). Sin ella, el de la
// ROM, que no se guarda; salvo con zx81savesd=1, la opción de la 1.15 (ya
// no está en el menú), que lo guardaba así
void CKernel::ConfigureZX81Save (void)
{
	boolean bTrap = FALSE, bAlsoSD;
	if (strcmp (CurrentOption ("savetrap", "1"), "0") != 0)
	{
		bAlsoSD = strcmp (CurrentOption ("zx81save", "flash"), "real") == 0;
		bTrap = !bAlsoSD;
	}
	else
	{
		bAlsoSD = strcmp (CurrentOption ("zx81savesd", "0"), "1") == 0;
	}
	if (m_pZX81Machine != 0)
	{
		m_pZX81Machine->SetSaveTrap (bTrap, bAlsoSD);
	}
	if (m_pJupiterAce != 0)
	{
		m_pJupiterAce->SetSaveTrap (bTrap, bAlsoSD);
	}
}

// La tarjeta de sonido y el del televisor (sin reset)
void CKernel::ConfigureZX81Sound (void)
{
	const char *pSound = CurrentOption ("zx81sound", "none");
	m_pZX81Machine->SetSound (  strcmp (pSound, "zonx") == 0 ? CZX81Machine::SoundZONX
				  : strcmp (pSound, "qs") == 0 ? CZX81Machine::SoundQuicksilva : CZX81Machine::SoundNone,
				  strcmp (CurrentOption ("zx81tv", "0"), "1") == 0);
	m_pZX81Machine->SetPrinter (strcmp (CurrentOption ("zx81printer", "0"), "1") == 0);
}

// F11 con el ZX81 o el ZX80: «arrancar el papel» de la ZX Printer. Lo impreso
// se graba en SD:/printer/print_NNN.png y, si tiene texto, también en
// print_NNN.txt; y la impresora sigue con papel nuevo. También al acabarse
// el papel y al volver al Spectrum
boolean CKernel::TearPrinterPaper (void)
{
	if (m_pZX81Machine == 0)
	{
		return FALSE;
	}
	CZXPrinter *pPrinter = m_pZX81Machine->GetPrinter ();
	if (pPrinter->GetRows () == 0)
	{
		if (IsRealZX81Active ())
		{
			ShowMessage (m_pZX81Machine->HasPrinter () ? T ("La impresora no tiene nada")
								   : T ("Sin impresora (opciones del modelo)"));
		}
		return FALSE;
	}
	if (!m_bSDMounted)
	{
		ShowMessage (T ("No hay tarjeta SD montada"));
		return FALSE;
	}

	unsigned nSize = pPrinter->MakePNG (m_pWork, WORK_BUFFER_SIZE);
	f_mkdir ("SD:/printer");
	CString Path;
	FILINFO Info;
	unsigned nNumber = 1;
	do
	{
		Path.Format ("SD:/printer/print_%03u.png", nNumber++);
	}
	while (f_stat (Path, &Info) == FR_OK && nNumber < 1000);

	FIL File;
	unsigned nWritten = 0;
	boolean bOK =    nSize != 0
		      && f_open (&File, Path, FA_WRITE | FA_CREATE_ALWAYS) == FR_OK
		      && f_write (&File, m_pWork, nSize, &nWritten) == FR_OK
		      && nWritten == nSize;
	f_close (&File);
	if (bOK && pPrinter->HasText ())
	{
		char Name[64];
		strncpy (Name, Path, sizeof Name - 1);
		Name[sizeof Name - 1] = '\0';
		strcpy (Name + strlen (Name) - 3, "txt");
		const char *pText = pPrinter->GetText ();
		unsigned nLen = strlen (pText);
		bOK =    f_open (&File, Name, FA_WRITE | FA_CREATE_ALWAYS) == FR_OK
		      && f_write (&File, pText, nLen, &nWritten) == FR_OK
		      && nWritten == nLen;
		f_close (&File);
	}
	if (!bOK)
	{
		ShowMessage (T ("Error al grabar lo impreso"));
		return FALSE;
	}

	pPrinter->Tear ();
	CString Message;
	Message.Format (T ("Impresora: %s"), (const char *) Path + 4);	// sin "SD:/"
	ShowMessage (Message);
	return TRUE;
}

void CKernel::ConfigureZX81Edition (void)
{
	const char *pEdition = CurrentOption ("zx81rom", "3");
	unsigned nEdition = pEdition[0] == '1' ? 0 : pEdition[0] == '2' ? 1 : 2;
	if (m_pZX81EdROM[nEdition] == 0)
	{
		CString Name;
		Name.Format ("zx81-ed%u.rom", nEdition + 1);
		m_pZX81EdROM[nEdition] = LoadROMFile (Name, ZX81_ROM_SIZE_8K);
		if (m_pZX81EdROM[nEdition] == 0)
		{
			CString Message;
			Message.Format (T ("Falta roms/%s: la 3.ª edición"), (const char *) Name);
			ShowMessage (Message);
			nEdition = 2;
		}
	}
	m_pZX81Machine->SetROM (m_pZX81EdROM[nEdition]);
}

boolean CKernel::StartRealZX81 (TOtherModel Model)
{
	if (Model == OtherZX80)
	{
		if (m_pZX80ROM == 0)
		{
			m_pZX80ROM = LoadROMFile (ZX80_ROM_NAME, ZX80_ROM_SIZE_4K);
			if (m_pZX80ROM == 0)
			{
				ShowMessage (T ("Falta roms/zx80.rom (ver LEEME)"));
				return FALSE;
			}
		}
	}
	else if (m_pZX81EdROM[2] == 0)
	{
		m_pZX81EdROM[2] = LoadROMFile (ZX81_REAL_ROM_NAME, ZX81_ROM_SIZE_8K);
		if (m_pZX81EdROM[2] == 0)
		{
			ShowMessage (T ("Falta roms/zx81-ed3.rom (ver LEEME)"));
			return FALSE;
		}
	}
	if (m_pZX81Machine == 0)
	{
		m_pZX81Machine = new CZX81Machine (&m_Keyboard);
		m_pZX81Machine->DebugAttach (&m_Debug);	// (el depurador de la web)
		UpdateDebugHooks ();
		m_pZX81Machine->SetFiles (&m_ZX8xSD);	// LOAD y SAVE, a la SD
	}
	m_pZX81Machine->SetBoard ((TZX8xBoard) Model);

	StopZX81 ();				// (la ZX81+, si estaba)
	EsxFolderToImage (TRUE);
	ConfigureZX81 ();			// (con reset: como al encenderlo)
	SetMachine (m_pZX81Machine);

	CString Message;
	Message.Format (T ("Modelo: %s"), m_pMachine->GetName ());
	ShowMessage (Message);
	return TRUE;
}

static boolean HasExt (const char *pPath, const char *pExt)
{
	size_t nPath = strlen (pPath), nExt = strlen (pExt);
	return nPath >= nExt && strcasecmp (pPath + nPath - nExt, pExt) == 0;
}

// Antes de cargar un snapshot: el .z81 (de EightyOne) es del ZX81 o del ZX80,
// y se pasa a esa máquina; el .ace, al Jupiter Ace; el .ssn, al SAM Coupé;
// cualquier otro, del
// Spectrum
boolean CKernel::SnapshotMachine (const char *pPath, const u8 *pData, unsigned nSize)
{
	if (HasExt (pPath, ".ace"))
	{
		if (!IsJupiterAceActive ())
		{
			if (!StartJupiterAce ())
			{
				return FALSE;
			}
			SyncSetting ("model");
		}
		return TRUE;
	}
	if (HasExt (pPath, ".ssn"))
	{
		if (!IsSAMActive ())
		{
			if (!StartSAM ())
			{
				return FALSE;
			}
			SyncSetting ("model");
		}
		return TRUE;
	}
	if (!HasExt (pPath, ".z81"))
	{
		if (!IsSpectrumActive ())
		{
			StopRealZX81 ();
			SyncSetting ("model");
		}
		return TRUE;
	}

	TOtherModel Model = (TOtherModel) CZX81Machine::Z81Board (pData, nSize);
	if (   !IsRealZX81Active ()
	    || m_pZX81Machine->GetBoard () != (TZX8xBoard) Model)
	{
		if (!StartRealZX81 (Model))
		{
			return FALSE;
		}
		SyncSetting ("model");
	}
	return TRUE;
}

void CKernel::StopRealZX81 (void)
{
	if (m_pZX81Machine != 0 && m_pZX81Machine->GetPrinter ()->GetRows () != 0)
	{
		TearPrinterPaper ();		// (lo impreso no se pierde)
	}
	SetMachine (m_pSpectrum);
}

// Lo que solo es del Spectrum: con otra máquina, se avisa y no se hace
boolean CKernel::SpectrumOnly (void)
{
	if (IsSpectrumActive ())
	{
		return TRUE;
	}
	CString Message;
	Message.Format (T ("No con el %s"), m_pMachine->GetShortName ());
	ShowMessage (Message);
	return FALSE;
}

boolean CKernel::IsZX81Active (void) const
{
	return m_bZX81 && m_pSpectrum->IsCartridgeInserted ();
}

boolean CKernel::StartZX81 (const char *pProgram)
{
	if (m_pZX81ROM == 0)
	{
		m_pZX81ROM = LoadROMFile (ZX81_ROM_NAME, ZX81_ROM_SIZE);
		if (m_pZX81ROM == 0)
		{
			ShowMessage (T ("Falta roms/zx81.rom (ver LEEME)"));
			return FALSE;
		}
	}

	StopRealZX81 ();			// la ZX81+ va en el Spectrum

	// El programa se lee ya: la entrada de un ZIP solo vale ahora
	static u8 Program[ZX81_PROG_MAX];
	unsigned nProgSize = 0;
	if (pProgram != 0)
	{
		int nSize = SourceSize (pProgram);
		if (nSize < 0)
		{
			ShowMessage (T ("No se puede abrir el fichero"));
			return FALSE;
		}
		if (nSize == 0 || nSize > ZX81_PROG_MAX)
		{
			ShowMessage (T ("Programa del ZX81 no válido"));
			return FALSE;
		}
		if (!ReadSource (pProgram, Program, nSize))
		{
			ShowMessage (T ("No se puede abrir el fichero"));
			return FALSE;
		}
		nProgSize = nSize;
	}

	// Solo funciona en el 128K (el +2 es igual); los demás modelos, al 128K
	TModel Model = m_pSpectrum->GetModel ();
	if (Model != Model128K && Model != ModelPlus2)
	{
		SetModel (Model128K);		// (ya quita el ZX81 si estaba)
	}
	else
	{
		StopZX81 ();			// si ya estaba, se vuelve a arrancar
	}

	// La distribución del teclado, en una copia de la ROM
	static u8 ROM[ZX81_ROM_SIZE];
	memcpy (ROM, m_pZX81ROM, sizeof ROM);
	int nKbd = m_Settings.Find ("zx81kbd");
	CZX81Loader::SetKeyboardLayout (ROM, nKbd < 0 || strcmp (m_Settings.GetValue (nKbd), "128") != 0);

	if (!m_pSpectrum->InsertCartridge (ROM, sizeof ROM))		// con reset
	{
		ShowMessage (T ("Cartucho no válido (máximo 16 KB)"));
		return FALSE;
	}
	m_bZX81 = TRUE;
	strcpy (m_CartridgeName, "ZX81");
	m_nNextFrameTime = 0;

	if (pProgram != 0)
	{
		m_ZX81Loader.Start (Program, nProgSize);	// la carga, cuadro a cuadro

		const char *pName = pProgram;
		for (const char *p = pProgram; *p != '\0'; p++)
		{
			if (*p == '/' || *p == ':')
			{
				pName = p + 1;
			}
		}
		CString Message;
		Message.Format (T ("ZX81: %s"), pName);
		ShowMessage (Message);
	}
	else
	{
		ShowMessage (T ("ZX81+ en el 128K (Paul Farrow)"));
	}

	return TRUE;
}

void CKernel::StopZX81 (void)
{
	m_ZX81Loader.Cancel (&m_Keyboard);

	if (IsZX81Active ())
	{
		m_pSpectrum->EjectCartridge ();
		m_CartridgeName[0] = '\0';
	}
	m_bZX81 = FALSE;
}

// La carga real del ZX81 y el ZX80, con «Avisos de la carga»
// (zx81tapemsg=1): cuánto lleva la cinta, cada medio segundo (la pantalla
// del ZX80 se queda gris y, sin «Oír la carga», no suena: que se vea que
// está cargando), y cuándo acaba
void CKernel::ZX8xTapeFrame (void)
{
	boolean bPlaying = m_pZX81Machine->IsTapePlaying () && m_bZX8xTapeMessages;
	if (bPlaying)
	{
		if (m_nZX8xTapeFrames++ % 25 == 0)
		{
			CString Message;
			Message.Format (T ("Cargando la cinta: %u%%"), m_pZX81Machine->GetTapeProgress ());
			ShowMessage (Message);
		}
	}
	else if (m_bZX8xTapePlaying)
	{
		ShowMessage (T ("Fin de la cinta"));
	}
	if (!bPlaying)
	{
		m_nZX8xTapeFrames = 0;
	}
	m_bZX8xTapePlaying = bPlaying;
}

// Tras cada cuadro emulado: la carga del .P, si hay una en marcha
void CKernel::ZX81Frame (void)
{
	if (!m_ZX81Loader.IsActive ())
	{
		return;
	}

	if (!IsZX81Active ())		// se ha cargado otra cosa (un snapshot...)
	{
		StopZX81 ();
		return;
	}

	m_ZX81Loader.Frame (m_pSpectrum, &m_Keyboard);
}

////////////////////////////////////////////////////////////////////////////////
// Programas del ZX81 y del ZX80 (fase Z3)

// Desde el navegador o la web: un .p (.81, .p81) en el ZX81 (o en el ZX80
// con la ROM de 8K, si es el que está), un .o (.80) en el ZX80 de 4K. Se
// carga como en picozx81, como si se acabara de hacer LOAD, y se queda como
// la cinta puesta (LOAD ""). Con la ZX81+ en marcha, un .p va a ella.
boolean CKernel::LoadZX8xProgram (const char *pPath)
{
	boolean bZX80 = HasExt (pPath, ".o") || HasExt (pPath, ".80");
	boolean bP81 = HasExt (pPath, ".p81");
	boolean bTZX = HasExt (pPath, ".tzx");
	if (IsZX81Active () && HasExt (pPath, ".p"))
	{
		return StartZX81 (pPath);
	}

	int nSize = SourceSize (pPath);
	if (nSize <= 0 || nSize > (int) sizeof m_ZX8xSD.m_Tape)
	{
		ShowMessage (nSize < 0 ? T ("No se puede abrir el fichero") : T ("Programa del ZX81 no válido"));
		return FALSE;
	}
	if (!ReadSource (pPath, m_ZX8xSD.m_Tape, nSize))
	{
		ShowMessage (T ("No se puede abrir el fichero"));
		return FALSE;
	}
	if (bTZX)
	{
		// una cinta del ZX81 (bloque 0x19): el nombre y el programa, como un .p81
		static u8 Bytes[sizeof m_ZX8xSD.m_Tape];
		nSize = (int) CZX81Machine::TZXToBytes (m_ZX8xSD.m_Tape, nSize, Bytes, sizeof Bytes);
		if (nSize == 0)
		{
			ShowMessage (T ("No es una cinta del ZX81"));
			return FALSE;
		}
		memcpy (m_ZX8xSD.m_Tape, Bytes, nSize);
		bP81 = TRUE;
	}

	TOtherModel Model = bZX80 ? OtherZX80 : OtherZX81;
	if (   !bZX80 && IsRealZX81Active ()
	    && m_pZX81Machine->GetBoard () == BoardZX80ROM8K)
	{
		Model = OtherZX80ROM8K;			// (el ZX80 con la ROM del ZX81)
	}
	if (   !IsRealZX81Active ()
	    || m_pZX81Machine->GetBoard () != (TZX8xBoard) Model)
	{
		if (!StartRealZX81 (Model))
		{
			return FALSE;
		}
		SyncSetting ("model");
	}

	m_ZX8xSD.m_nTapeSize = nSize;
	m_ZX8xSD.m_bTapeP81 = bP81;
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

	CString Message;
	if (m_pZX81Machine->IsRealLoad ())
	{
		// carga real: con LOAD esperando, la cinta se pone en marcha
		if (m_pZX81Machine->IsTapeWaiting ())
		{
			m_pZX81Machine->InsertTape (m_ZX8xSD.m_Tape, nSize, bP81);
			ShowMessage (T ("Cinta en marcha"));
			return TRUE;
		}
		// si no, queda puesta, para LOAD "" (o LOAD en el ZX80)
		Message.Format (bZX80 ? T ("Cinta puesta: LOAD y NEWLINE") : T ("Cinta puesta: LOAD \"\" y NEWLINE"));
		ShowMessage (Message);
		return TRUE;
	}
	m_pZX81Machine->LoadProgram (m_ZX8xSD.m_Tape, nSize, bP81);
	m_nNextFrameTime = 0;

	Message.Format ("%s: %s", m_pMachine->GetShortName (), pSlash != 0 ? pSlash + 1 : pPath);
	ShowMessage (Message);
	return TRUE;
}

static int ReadSDFile (const char *pPath, u8 *pBuffer, unsigned nMax)
{
	FIL File;
	if (f_open (&File, pPath, FA_READ) != FR_OK)
	{
		return -1;
	}
	UINT nRead = 0;
	FRESULT Result = f_read (&File, pBuffer, nMax, &nRead);
	f_close (&File);
	return Result == FR_OK ? (int) nRead : -1;
}

// Los pide la máquina a mitad del cuadro: la tarjeta y los avisos son del núcleo 0
int CKernel::CZX8xSD::Load (const char *pName, u8 *pBuffer, unsigned nMax)
{
	int nSize = -1;
	OnCore0 ([&] { nSize = DoLoad (pName, pBuffer, nMax); });
	return nSize;
}

int CKernel::CZX8xSD::LoadTape (u8 *pBuffer, unsigned nMax, boolean *pP81)
{
	int nSize = -1;
	OnCore0 ([&] { nSize = DoLoadTape (pBuffer, nMax, pP81); });
	return nSize;
}

boolean CKernel::CZX8xSD::Save (const char *pName, const u8 *pData, unsigned nSize)
{
	boolean bOK = FALSE;
	OnCore0 ([&] { bOK = DoSave (pName, pData, nSize); });
	return bOK;
}

// LOAD "nombre": en la carpeta de la cinta y, si no, en saves
int CKernel::CZX8xSD::DoLoad (const char *pName, u8 *pBuffer, unsigned nMax)
{
	CString Path;
	Path.Format ("%s/%s", (const char *) m_TapeDir, pName);
	int nSize = m_pKernel->m_bSDMounted ? ReadSDFile (Path, pBuffer, nMax) : -1;
	if (nSize < 0 && m_pKernel->m_bSDMounted)
	{
		Path.Format ("SD:/saves/%s", pName);
		nSize = ReadSDFile (Path, pBuffer, nMax);
	}
	if (nSize < 0)
	{
		CString Message;
		Message.Format (T ("No está: %s"), pName);
		m_pKernel->ShowMessage (Message);
	}
	return nSize;
}

int CKernel::CZX8xSD::DoLoadTape (u8 *pBuffer, unsigned nMax, boolean *pP81)
{
	if (m_nTapeSize == 0)
	{
		// (con la carga real, LOAD se queda esperando la cinta)
		m_pKernel->ShowMessage (   m_pKernel->m_pZX81Machine != 0 && m_pKernel->m_pZX81Machine->IsRealLoad ()
					? T ("LOAD espera: elige un programa (F1)")
					: T ("No hay programa: elige uno (F1)"));
		return -1;
	}
	unsigned nSize = m_nTapeSize < nMax ? m_nTapeSize : nMax;
	memcpy (pBuffer, m_Tape, nSize);
	*pP81 = m_bTapeP81;
	return (int) nSize;
}

// SAVE: a la carpeta saves de la SD (como el Spectrum)
boolean CKernel::CZX8xSD::DoSave (const char *pName, const u8 *pData, unsigned nSize)
{
	if (!m_pKernel->m_bSDMounted)
	{
		m_pKernel->ShowMessage (T ("No hay tarjeta SD montada"));
		return FALSE;
	}
	f_mkdir ("SD:/saves");
	CString Path;
	Path.Format ("SD:/saves/%s", pName);
	FIL File;
	UINT nWritten = 0;
	boolean bOK =    f_open (&File, Path, FA_WRITE | FA_CREATE_ALWAYS) == FR_OK
		      && f_write (&File, pData, nSize, &nWritten) == FR_OK;
	bOK = f_close (&File) == FR_OK && bOK && nWritten == nSize;
	CString Message;
	Message.Format (bOK ? T ("Grabado: saves/%s") : T ("Error al grabar %s"), pName);
	m_pKernel->ShowMessage (Message);
	return bOK;
}
