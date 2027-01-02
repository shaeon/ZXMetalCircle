//
// spectrum.cpp - Máquina ZX Spectrum 48K/128K/+2A
//
// Lógica de la ULA, contención, bus flotante y paginación portada a C++
// desde JSpeccy (machine/Spectrum.java, machine/Memory.java)
// (c) José Luis Sánchez, GPLv3
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "spectrum.h"
#include "cpuinline.h"
#include "i18n.h"
#include <circle/util.h>
#include <stdio.h>

// ROMs embebidas (roms.S)
extern "C" const u8 rom_48[];
extern "C" const u8 rom_128_0[];
extern "C" const u8 rom_128_1[];

// Niveles del beeper según los bits EAR (4) y MIC (3) del puerto 0xFE
static const int BeeperLevel[4] = {0, 1500, 9000, 10500};

// Los ficheros del Spectrum (ver filetypes.h). Los .P los carga el ZX81 de
// Paul Farrow, que va como cartucho del Interface 2.
static const TFileType SpectrumFileTypes[] =
{
	{".tap", FileTape},
	{".tzx", FileTape},
	{".pzx", FileTape},
	{".csw", FileTape},
	{".z80", FileSnapshot},
	{".sna", FileSnapshot},
	{".szx", FileSnapshot},
	{".sp",  FileSnapshot},		// snapshots de Pedro Gimeno
	{".rom", FileCartridge},	// Interface 2
	{".dck", FileCartridge},	// TC2068/TS2068 (timexdock.h)
	{".mdr", FileMicrodrive},
	{".mdv", FileMicrodrive},
	{".dsk", FileDisk},		// +3
	{".trd", FileDisk},		// Beta 128 (Pentagon)
	{".scl", FileDisk},
	{".vhd", FileHardDisk},		// +3e y divMMC
	{".img", FileHardDisk},
	{".raw", FileHardDisk},
	{".hdf", FileHardDisk},
	{".p",   FileProgramZX81},	// el ZX81 (o el ZX80, .o), que pasa a emularse
	{".81",  FileProgramZX81},
	{".p81", FileProgramZX81},
	{".o",   FileProgramZX81},
	{".80",  FileProgramZX81},
	{".z81", FileSnapshot},		// el del ZX81 o del ZX80 (EightyOne)
	{".ace", FileSnapshot},		// el del Jupiter Ace, que pasa a emularse
	{".ssn", FileSnapshot},		// el del SAM Coupé, que pasa a emularse
	{".mgt", FileDisk},		// los del SAM Coupé, que pasa a emularse
	{".sad", FileDisk},
	{".sbt", FileDisk},
	{".sdf", FileDisk},		// (no se admite: InsertDisk lo dice)
	{".pok", FilePokes},
	{".scr", FileScreen},		// también las de los Timex (512 y color extendido)
	{".256", FileSpec256},		// Spec256: el .256 de Alberto Conde
	{".gfx", FileSpec256},		// y el paquete clásico (con el .SNA del mismo nombre)
	{".ezx", FileSpec256},		// y el .ezx de EmuZWin
	{0,      FileUnknown}
};

const TFileType *CSpectrum::GetFileTypes (void) const
{
	return SpectrumFileTypes;
}

CSpectrum::CSpectrum (CZXKeyboard *pKeyboard, CTape *pTape)
:	m_pKeyboard (pKeyboard),
	m_pTape (pTape),
	m_CPU (this),
	m_LEC (m_Mem),
	m_MF (m_Mem),
	m_Model (Model48K),
	m_pTiming (&MachineTiming[Model48K]),
	m_nTstates (0),
	m_nFrameStart (0),
	m_bPlus3Bus (FALSE),
	m_bBusValid (FALSE),
	m_nBusTstates (0),
	m_nBusValue (0xFF),
	m_Div (&m_SDCard),
	m_ZXMMC (&m_SDCard),
	m_SMUC (&m_SDCard),
	m_bSMUCWanted (FALSE),
	m_Deck (pTape, m_CPU, m_Mem, m_Div, TapeWriteByte, this),
	m_bDiskAccel (FALSE),
	m_bTKDiode (FALSE),
	m_nTKULA (TKULA50Hz),
	m_bTKMicro (FALSE),
	m_bInves (FALSE),
	m_bInvesBright (FALSE),
	m_bTimex (FALSE),
	m_bULAplusWanted (TRUE),
	m_nSCLD (0),
	m_nScreenEnd (0x1B00),
	m_bTimexDock (FALSE),
	m_bPeripherals (TRUE),
	m_bSnetWanted (FALSE),
	m_bSpectrumCart (FALSE),
	m_bBuiltInDock (FALSE),
	m_nTrapLoadStart (0x0556),
	m_nTrapLoad (0x0562),
	m_nTrapSave (0x04D0),
	m_nHSR (0)
{
	m_pSpec256 = 0;
	m_pSpec256Planes = 0;
	m_pSpec256Game = 0;
	m_bSpec256Begin = FALSE;
	m_bSpec256Halted = FALSE;
	m_pSpec256Video = 0;
	m_bSpec256Original = FALSE;
	m_bSpec256Mix = TRUE;
	m_bSpec256Issue2 = FALSE;
	m_nSpec256Master = 0;
	m_nSpec256BGRules = 0;
	m_pSpec256BGRules = 0;
	m_nSpec256BGDefault = 0;
	m_nSpec256BG = 0;
	m_nResetCount = 0;
	m_bIssue2 = FALSE;
	m_bAYInterface = FALSE;
	m_bAY = FALSE;
	m_pAY2 = 0;
	m_nTurboSoundModels = 0;
	m_nTSFMModels = 0;
	m_bTSFM = FALSE;
	m_bFMStatus = FALSE;
	m_bGluk = TRUE;
	m_nAYChip = 0;
	m_bPentagonPortFF = FALSE;
	m_bCovox = FALSE;
	m_nCovoxValue = 128;
	m_nSoundriveModels = 0;
	m_nSoundriveMode = 1;
	for (unsigned i = 0; i < 4; i++) m_SoundriveValue[i] = 128;
	m_nSpecDrumModels = 0;
	m_nSpecDrumValue = 128;
	m_bMIDIOut = FALSE;
	m_nBetaModels = 0;
	m_bTurboSwitch = FALSE;
	m_bCPUTurbo = FALSE;
	m_bScorpionTurbo = FALSE;
	m_bEvenM1 = FALSE;
	m_bTKMEMWanted = FALSE;
	m_bTKShadow = FALSE;
	m_bScorpionFast = FALSE;
	m_pProfROM = 0;
	m_bProfWanted = FALSE;
	m_nProfBank = 0;
	m_nHalfT = 0;
	m_pDisk = new CPlus3Disk;
	m_Mem.SetTimexDock (&m_Dock);
	m_bNMIPending = FALSE;
	m_bMagicPending = FALSE;
	m_pDebug = 0;
	m_pWatch = 0;
	m_bFrameOpen = FALSE;
	m_nFrameCount = 0;
	m_FallbackFrom = ModelCount;
	for (unsigned i = 0; i < ModelCount; i++)
	{
		m_pModelROM[i] = 0;
	}

	m_INTTiming = INTTimingAuto;
	m_nINTAdvance = 0;
	m_bSnowEnabled = TRUE;
	m_bSnow = m_bSnow128 = FALSE;

	// z80cpp avisa (breakpoint) antes de las instrucciones de las direcciones
	// marcadas. Aquí, todas: las trampas dependen del estado (TR-DOS o el
	// botón MAGIC miran cualquier dirección de 0x4000 en adelante, y la
	// divMMC olvida en la instrucción siguiente la carga de 0x0562)
	for (unsigned nAddress = 0; nAddress < 0x10000; nAddress++)
	{
		m_CPU.setBreakpointAddress ((uint16_t) nAddress, true);
	}

	m_Audio.SetTape (m_pTape);

	SetModel (Model48K);
}

CSpectrum::~CSpectrum (void)
{
	AttachSpec256 (FALSE);
	delete m_pDisk;
	delete [] m_pProfROM;
	m_pKeyboard = 0;
	m_pTape = 0;
}

const u8 *CSpectrum::GetROMFont (void) const
{
	return rom_48 + 0x3D00;
}

// ¿Hay ROM para el modelo? El 16K/48K y el 128K siempre (van en el kernel)
boolean CSpectrum::IsModelAvailable (TModel Model) const
{
	return    Model == Model16K || Model == Model48K || Model == Model128K || ModelHas (Model, MODEL_SPEC256)
	       || m_pModelROM[Model] != 0
	       || (Model == ModelScorpion && m_bProfWanted && m_pProfROM != 0);
}

// Scorpion: sus cuatro ROMs (las de scorpion.rom o un juego de la ProfROM) y
// la TR-DOS del Beta 128, la cuarta
void CSpectrum::ApplyScorpionROM (void)
{
	const u8 *pBase = IsProfROMActive () ? m_pProfROM + m_nProfBank * 0x10000 : m_pModelROM[ModelScorpion];
	if (ModelHas (m_Model, MODEL_SCORPION) && pBase != 0)
	{
		m_Mem.SetScorpionROM (pBase);
		m_Beta.SetModelROM (pBase + 3 * 0x4000);
	}
	else
	{
		m_Beta.SetModelROM (0);
	}
}

void CSpectrum::SetProfROM (const u8 *pROM)
{
	if (pROM != 0 && m_pProfROM == 0)
	{
		m_pProfROM = new u8[0x40000];
	}
	if (pROM == 0)
	{
		delete [] m_pProfROM;
		m_pProfROM = 0;
	}
	else
	{
		memcpy (m_pProfROM, pROM, 0x40000);
	}
	m_nProfBank = 0;
	ApplyScorpionROM ();
	UpdateBeta128 ();
	UpdatePaging ();
}

void CSpectrum::SetSoundriveModels (unsigned nMask)
{
	m_nSoundriveModels = nMask & ModelMaskFromList ("1", ModelCanSoundrive);	// (solo en los suyos)
	if (!IsSoundriveOn ())
	{
		for (unsigned i = 0; i < 4; i++)
		{
			m_SoundriveValue[i] = 128;
			m_Audio.SetSoundrive (i, 128);
		}
	}
}

void CSpectrum::SetSpecDrumModels (unsigned nMask)
{
	m_nSpecDrumModels = nMask & ModelMaskFromList ("1", ModelCanSpecDrum);
	if (!IsSpecDrumOn ())
	{
		m_nSpecDrumValue = 128;
		m_Audio.SetSpecDrum (128);
	}
}

void CSpectrum::SetTKMEM (boolean bOn)
{
	boolean bChange = bOn != m_bTKMEMWanted;
	m_bTKMEMWanted = bOn;
	if (bChange && ModelHas (m_Model, MODEL_TK))
	{
		m_Mem.SetTKMEM (bOn);
		Reset ();
	}
}

void CSpectrum::SetTKShadow (boolean bOn)
{
	m_bTKShadow = bOn;
	m_Mem.SetTKShadow (bOn);
	UpdatePaging ();
}

void CSpectrum::SetScorpionProfROM (boolean bOn)
{
	boolean bChange = bOn != m_bProfWanted;
	m_bProfWanted = bOn;
	m_nProfBank = 0;
	if (bChange && ModelHas (m_Model, MODEL_SCORPION) && m_pProfROM != 0)
	{
		ApplyScorpionROM ();
		UpdateBeta128 ();
		Reset ();
	}
}

// ProfROM (como Unreal Speccy y Xpeccy): con el monitor (la ROM 2) puesto,
// una lectura de 0x0100, 0x0104, 0x0108 o 0x010C (no de instrucción) cambia
// el juego de ROMs según esta tabla (fila: la dirección; columna: el juego de
// ahora)
void CSpectrum::ProfROMSwitch (u16 nAddress)
{
	if (   !IsProfROMActive () || m_Mem.GetROMNumber () != 2 || (m_Mem.GetPort1FFD () & 0x01)
	    || m_Beta.IsPaged () || m_Div.IsPaged () || (m_Snet.IsEnabled () && m_Snet.IsPaged ()))
	{
		return;
	}
	static const u8 Next[4][4] =
	{
		{0, 1, 2, 3},
		{3, 3, 3, 2},
		{2, 2, 0, 1},
		{1, 0, 1, 0}
	};
	unsigned nBank = Next[(nAddress >> 2) & 3][m_nProfBank & 3];
	if (nBank != m_nProfBank)
	{
		m_nProfBank = nBank;
		ApplyScorpionROM ();
		UpdatePaging ();
	}
}

void CSpectrum::SetModelROM (TModel Model, const u8 *pROM)
{
	m_pModelROM[Model] = pROM;
	if (Model == Model48K)
	{
		m_pModelROM[Model16K] = pROM;
		m_pModelROM[ModelSpec256] = pROM;
	}
	if (Model == Model128K)
	{
		m_pModelROM[ModelSpec256_128] = pROM;
	}
	if (Model == ModelTC2068)
	{
		m_pModelROM[ModelTS2068] = pROM;	// (la misma ROM)
	}
	if (Model == ModelPentagon)
	{
		m_pModelROM[ModelPentagon512] = pROM;	// (la misma ROM)
		m_pModelROM[ModelPentagon1024] = pROM;
	}
	// otra ROM del TC2048: el «Cartucho Spectrum» la lleva
	if (Model == ModelTC2048 && m_bBuiltInDock)
	{
		m_Dock.Eject ();
		m_bBuiltInDock = FALSE;
		InsertBuiltInDock ();
		DockChanged ();
		Reset ();
	}
}

void CSpectrum::SetModel (TModel Model)
{
	// sin su ROM, el +2/+2A/+3/+3e no se puede emular: se usa el 128K
	if (!IsModelAvailable (Model))
	{
		m_FallbackFrom = Model;
		Model = Model128K;
	}

	m_Model = Model;
	UpdateSnow ();
	UpdateINTTiming ();
	m_pTiming = &MachineTiming[Model];
	// TK90X/TK95 con la ULA de Microdigital (50 o 60 Hz): sus propios tiempos
	m_bTKMicro = ModelHas (Model, MODEL_TK) && m_nTKULA != TKULAFerranti;
	m_bInves = ModelHas (Model, MODEL_INVES);
	m_bTimex = ModelHas (Model, MODEL_TIMEX);
	m_bEvenM1 = ModelHas (Model, MODEL_SCORPION);
	m_ULA.SetULAplusEnabled (m_bULAplusWanted && !m_bTimex && !ModelHas (Model, MODEL_SPEC256));	// (Spec256: los suyos)
	m_nScreenEnd = m_bTimex ? 0x3B00 : 0x1B00;
	m_bTimexDock = ModelHas (Model, MODEL_DOCK);

	m_ULA.SetBrightError (m_bInvesBright && m_bInves);
	if (m_bTKMicro)
	{
		m_pTiming = &TKMicroTiming[Model == ModelTK95][m_nTKULA == TKULA60Hz];
	}

	m_Mem.SetModel (Model, m_pTiming, m_pModelROM[Model]);
	m_Mem.SetTKMEM (m_bTKMEMWanted && ModelHas (Model, MODEL_TK));
	// Scorpion: el Beta 128 va dentro, con la TR-DOS de la página 3 de su ROM
	// (o de la ProfROM)
	m_nProfBank = 0;
	ApplyScorpionROM ();
	UpdateBeta128 ();
	if (!m_bTimexDock)
	{
		m_Dock.Eject ();		// el .DCK solo cabe en el TC2068/TS2068
		m_bBuiltInDock = FALSE;
	}
	else if (!m_Dock.IsInserted ())
	{
		InsertBuiltInDock ();
	}
	DockChanged ();

	m_ULA.SetTiming (m_pTiming);

	UpdateAY (TRUE);		// (el reloj del modelo)
	m_Audio.SetTapeSoundModel (!m_bTimex);		// los Timex cargan en silencio
	m_pTape->SetMachine (m_pTiming->nClockFreq, m_pTiming->CodeModel == CodeModel48K);

	Reset ();

	m_bPlus3Bus = m_pTiming->CodeModel == CodeModelPlus3;	// bus flotante del +2A/+3
	m_bBusValid = FALSE;
}

void CSpectrum::Reset (void)
{
	AttachSpec256 (FALSE);			// (Spec256, fase 1: solo para medir)
	m_bFrameOpen = FALSE;			// (un cuadro a medias del depurador: de nuevo)
	m_nFrameCount = 0;
	m_Mem.Reset ();
	m_MIDI.SetClock (m_pTiming->nClockFreq);
	m_MIDI.Reset ();			// (el AY se queda con el puerto A de entrada: la línea, a 1)
	m_nResetCount++;

	// .DCK: su RAM, como en el fichero; la de HOME de 0x4000 en adelante va
	// a la RAM de la máquina (2-3 en el banco 5, 4-5 en el 2, 6-7 en el 0)
	if (m_Dock.IsInserted ())
	{
		m_Dock.Restore ();
		static const unsigned HomeBank[8] = {0, 0, 5, 5, 2, 2, 0, 0};
		for (unsigned c = 2; c < 8; c++)
		{
			const u8 *pChunk = m_Dock.GetChunk (DockBankHome, c);
			if (pChunk != 0 && m_Dock.IsRAM (DockBankHome, c))
			{
				memcpy (m_Mem.Bank (HomeBank[c]) + (c & 1) * DOCK_CHUNK_SIZE, pChunk, DOCK_CHUNK_SIZE);
			}
		}
	}

	m_nPortFE = 0;
	m_nSCLD = 0;
	m_nHSR = 0;
	m_bEarOut = FALSE;
	m_MF.Reset ();
	m_ULA.Reset ();
	m_IF1ROM.Reset ();
	m_IF1.Reset ();
	m_LEC.Reset ();
	m_pDisk->Reset ();
	m_Beta.Reset ();
	if (m_Beta.IsServiceActive ())
	{
		m_Beta.Page ();		// Pentagon 512/1024 con la Gluk: arranca con ella
	}
	m_SDCard.Select (FALSE);
	m_Div.Reset ();			// CONMEM y MAPRAM se borran con el reset
	m_SMUC.Reset ();
	m_GS.Reset ();
	m_Snet.MachineReset ();
	UpdateDivActive ();
	UpdatePaging ();

	m_AY.Reset ();
	m_AY2.Reset ();
	m_nAYChip = 0;			// TurboSound: el reset elige el primero
	m_FM.Reset ();			// TurboSound FM: el FM parado y el registro del SSG
	m_bFMStatus = FALSE;
	m_Audio.Reset ();
	m_Audio.SetCovox (m_nCovoxValue);	// (el latch del Covox no se borra)
	for (unsigned i = 0; i < 4; i++)
	{
		m_Audio.SetSoundrive (i, m_SoundriveValue[i]);	// (ni los del Soundrive)
	}
	m_Audio.SetSpecDrum (m_nSpecDrumValue);		// (ni el del SpecDrum)

	m_CPU.reset ();
	m_nTstates = 0;
	m_bMagicPending = FALSE;
	m_bScorpionFast = FALSE;	// (Turbo+: el reset vuelve a 3,5 MHz)
	UpdateCPUTurbo ();
}

////////////////////////////////////////////////////////////////////////////////
// Memoria

// TC2068/TS2068: leer el AY (como Fuse). F5 da el registro elegido, salvo
// el 14, que da FF; F6, también, salvo el 14: el puerto de E/S del AY (FF si
// es de entrada) con los joysticks Timex que pida la dirección (A8 el 1, A9
// el 2) a nivel bajo
u8 CSpectrum::TimexAYRead (u16 port)
{
	if (m_AY.GetAddressLatch () != 14)
	{
		return m_AY.ReadRegister ();
	}
	if ((port & 0xFF) == 0xF5)
	{
		return 0xFF;
	}
	u8 nValue = (m_AY.GetRegister (7) & 0x40) ? m_AY.GetRegister (14) : 0xFF;
	if (port & 0x0100)
	{
		nValue &= ~m_pKeyboard->ReadTimex (0);
	}
	if ((port & 0x0200) && !ModelHas (m_Model, MODEL_ONEJOY))	// (el UK2086 no tiene el 2)
	{
		nValue &= ~m_pKeyboard->ReadTimex (1);
	}
	return nValue;
}

// TC2068/TS2068: el puerto F4 o el bit 7 del FF han cambiado
void CSpectrum::UpdateTimexPaging (void)
{
	m_Mem.SetTimexPaging (m_nHSR, (m_nSCLD & 0x80) != 0);
	UpdatePaging ();
}

// Pentagon 1024: con el interruptor del turbo, el bit 4 del EFF7 a 0 pone la
// CPU a 7 MHz (Xpeccy y Unreal Speccy: el 1 lo quita). Scorpion Turbo+: con
// la última lectura del 7FFD (ver inPort)
void CSpectrum::UpdateCPUTurbo (void)
{
	m_bCPUTurbo =    (m_bTurboSwitch && ModelHas (m_Model, MODEL_P1024) && !(m_Mem.GetPortEFF7 () & 0x10))
		      || (IsScorpionTurbo () && m_bScorpionFast);
	if (!m_bCPUTurbo)
	{
		m_nHalfT = 0;
	}
}

void CSpectrum::UpdatePaging (void)
{
	m_Mem.UpdatePaging ();
	UpdateCPUTurbo ();
	m_ULA.SetScreenPage (m_Mem.GetScreenPage ());
	Spec256MapSlots ();			// (Spec256: los planos de lo paginado)
	// Pentagon 1024 con 16 colores (bit 0 del EFF7): la pantalla en las
	// páginas 4 y 5, o 6 y 7 (la de la pantalla y la de antes)
	m_ULA.SetPentagon16Page (  m_Mem.GetPortEFF7 () & 0x01
				 ? m_Mem.Bank ((m_Mem.GetPort7FFD () & 0x08) ? 6 : 4) : 0);

	// LEC paginada: no hay ROM ni periféricos que se superpongan
	if (m_bPeripherals && m_LEC.Map (m_Mem))
	{
		return;
	}

	// Cartucho del Interface 2 (no en el +2A/+3)
	m_IF2.Map (m_Mem);

	// ROM del Interface 1 (8 KB, repetida en los 16 KB)
	m_IF1ROM.Map (m_Mem);

	// TR-DOS del Beta 128 (Pentagon)
	m_Beta.Map (m_Mem);

	// Multiface paginado: su ROM y su RAM ocupan los primeros 16 KB
	m_MF.Map (m_Mem);
}

// El AY: el de serie del modelo o el de la interfaz (16K/48K/48ES/TK)
void CSpectrum::SetTurboSound (boolean bOn)
{
	if (bOn)
	{
		m_nTurboSoundModels |= 1U << m_Model;
	}
	else
	{
		m_nTurboSoundModels &= ~(1U << m_Model);
	}
	UpdateAY ();
}

void CSpectrum::SetTSFM (boolean bOn)
{
	if (bOn)
	{
		m_nTSFMModels |= 1U << m_Model;
	}
	else
	{
		m_nTSFMModels &= ~(1U << m_Model);
	}
	UpdateAY ();
}

void CSpectrum::UpdateAY (boolean bForce)
{
	boolean bAY = m_pTiming->bHasAY || (m_bAYInterface && AYInterfaceFits (m_Model));
	// TurboSound: con el AY en los puertos del 128K
	CAY8912 *pAY2 = bAY && GetTurboSound () && !m_bTimexDock ? &m_AY2 : 0;
	boolean bTSFM = pAY2 != 0 && GetTSFM ();
#if RASPPI == 1
	if (ModelHas (m_Model, MODEL_SPEC256))
	{
		bTSFM = FALSE;			// (no cabe en la Pi 1 y la Zero: ver settings.cpp)
	}
#endif
	if (bTSFM != m_bTSFM || bForce)
	{
		m_FM.Reset ();
		m_bFMStatus = FALSE;
		m_bTSFM = bTSFM;
		m_FM.SetClock (m_pTiming->nClockFreq);
		m_Audio.SetFM (bTSFM ? &m_FM : 0);
	}
	if (bAY == m_bAY && pAY2 == m_pAY2 && !bForce)
	{
		return;
	}
	if (bAY != m_bAY || bForce)
	{
		m_AY.Reset ();
	}
	if (pAY2 != m_pAY2 || bForce)
	{
		m_AY2.Reset ();
		m_nAYChip = 0;
	}
	m_bAY = bAY;
	m_pAY2 = pAY2;
	m_Audio.Configure (m_pTiming->nClockFreq, bAY ? &m_AY : 0, pAY2);
}

// El Beta 128 va en el Pentagon y el Scorpion y, si se pone (beta128=), en
// los 48K y 128K (con la ROM de TR-DOS)
void CSpectrum::UpdateBeta128 (void)
{
	m_Beta.SetServiceActive (m_bGluk && ModelHas (m_Model, MODEL_P512));
	boolean bOn =    ModelHas (m_Model, MODEL_PENTAGON | MODEL_SCORPION)
		      || (ModelCanBeta (m_Model) && ((m_nBetaModels >> m_Model) & 1));
	if (m_Beta.SetConnected (bOn && m_bPeripherals))
	{
		UpdatePaging ();
	}
}

void CSpectrum::SetBeta128 (boolean bOn)
{
	if (bOn)
	{
		m_nBetaModels |= 1U << m_Model;
	}
	else
	{
		m_nBetaModels &= ~(1U << m_Model);
	}
	UpdateBeta128 ();
}

// La ROM del BASIC de 48K puesta (TR-DOS solo entra con ella): en los de
// 128K, la ROM 1 (bit 4 del 7FFD); en los de 48K, siempre que no haya un
// cartucho del Interface 2; en el Scorpion, además, sin el monitor ni la RAM
// 0 en 0000 (bits 0 y 1 del 1FFD, como ZEsarUX)
boolean CSpectrum::Is48BASIC (void) const
{
	if (m_pTiming->CodeModel == CodeModel48K)
	{
		return !m_IF2.IsInserted ();
	}
	if (ModelHas (m_Model, MODEL_SCORPION) && (m_Mem.GetPort1FFD () & 0x03))
	{
		return FALSE;
	}
	return (m_Mem.GetPort7FFD () & 0x10) != 0;
}

void CSpectrum::ResetToTRDOS (void)
{
	Reset ();
	if (!m_Beta.IsConnected ())
	{
		return;
	}
	if (m_pTiming->CodeModel != CodeModel48K)
	{
		m_Mem.SetPort7FFD (0x10);	// ROM 1: el BASIC de 48K
	}
	m_Beta.Page ();
	UpdatePaging ();		// y el Z80, en 0x0000 tras el reset
}

////////////////////////////////////////////////////////////////////////////////
// Multiface
//
// Basado en JSpeccy (machine/Memory.java y machine/Spectrum.java):
//  - El NMI (botón rojo) pagina el MF y lo desbloquea al leer la dirección 0x0066.
//  - MF1 (48K):   IN 0x9F pagina, IN 0x1F despagina.
//  - MF128 (128K): IN 0xBF pagina (si no está bloqueado; 0x01BF devuelve 0x7FFD),
//                 IN 0x3F despagina.
//  - MF3 (+2A):   IN 0x3F pagina (si no está bloqueado; 0x7F3F y 0x1F3F devuelven
//                 0x7FFD y 0x1FFD), IN 0xBF despagina.
//  - MF128/MF3: con el MF paginado y PC < 0x4000, OUT 0x3F bloquea y OUT 0xBF desbloquea.

boolean CSpectrum::IsMultifaceAvailable (void) const
{
	// con la divMMC, la NMI es suya (el navegador de esxDOS); en el Scorpion,
	// de su botón MAGIC
	return    m_MF.IsReady () && !m_Div.IsActive () && !m_Snet.IsEnabled () && m_bPeripherals
	       && !ModelHas (m_Model, MODEL_SCORPION);
}

// TC2068/TS2068: un .DCK (0 si va bien, o el error); se hace reset
const char *CSpectrum::InsertDock (const u8 *pData, unsigned nSize)
{
	if (!m_bTimexDock)
	{
		return N_("Este modelo no tiene ranura para cartuchos .DCK");
	}
	const char *pError = m_Dock.Load (pData, nSize);
	if (pError == 0)
	{
		m_bBuiltInDock = FALSE;
		DockChanged ();
		Reset ();
	}
	return pError;
}

const char *CSpectrum::LoadScreen (const u8 *pData, unsigned nSize, boolean *pError)
{
	*pError = FALSE;
	u8 *pScreen = const_cast<u8 *> (m_Mem.GetScreenPage ());	// (es RAM)
	const char *pWarning = 0;
	switch (nSize)
	{
	case 6912:
		memcpy (pScreen, pData, 6912);
		if (m_bTimex && (m_nSCLD & 0x07) != 0)
		{
			outPort (0x00FF, m_nSCLD & ~0x07);	// a la pantalla normal
		}
		break;

	case 12288:
		memcpy (pScreen, pData, 6144);
		if (m_bTimex)
		{
			memcpy (pScreen + 0x2000, pData + 6144, 6144);
			outPort (0x00FF, (m_nSCLD & ~0x07) | 0x02);
		}
		else
		{
			pWarning = N_("SCR de color (Timex): en blanco y negro");
		}
		break;

	case 12289:
		if (m_bTimex)
		{
			memcpy (pScreen, pData, 6144);
			memcpy (pScreen + 0x2000, pData + 6144, 6144);
			// el modo de 512 (bits 1 y 2) y su color (3-5) del fichero
			outPort (0x00FF, (m_nSCLD & ~0x3F) | (pData[12288] & 0x38) | 0x06);
		}
		else
		{
			// reducida a 256: cada par de píxeles, juntos (como Fuse); los
			// atributos, los del modo de 512 (tinta del byte, papel el
			// contrario, con brillo)
			for (unsigned i = 0; i < 6144; i++)
			{
				u8 nLeft = pData[i], nRight = pData[6144 + i], nValue = 0;
				for (unsigned b = 0; b < 4; b++)
				{
					nValue |= ((nLeft >> (2 * b)) & 3) ? (0x10 << b) : 0;
					nValue |= ((nRight >> (2 * b)) & 3) ? (0x01 << b) : 0;
				}
				pScreen[i] = nValue;
			}
			u8 nInk = (pData[12288] >> 3) & 7;
			memset (pScreen + 6144, 0x40 | ((7 - nInk) << 3) | nInk, 768);
			pWarning = N_("SCR de 512 (Timex): reducida a 256");
		}
		break;

	default:
		*pError = TRUE;
		return N_("No es una pantalla .SCR");
	}
	return pWarning;
}

void CSpectrum::EjectDock (void)
{
	if (IsDockInserted ())
	{
		m_Dock.Eject ();
		InsertBuiltInDock ();		// (si está elegido, vuelve)
		DockChanged ();
		Reset ();
	}
}

void CSpectrum::SetSpectrumCartridge (boolean bOn)
{
	if (bOn == m_bSpectrumCart)
	{
		return;
	}
	m_bSpectrumCart = bOn;
	if (!m_bTimexDock || IsDockInserted ())
	{
		return;				// (otro cartucho puesto: luego, al quitarlo)
	}
	m_Dock.Eject ();
	m_bBuiltInDock = FALSE;
	InsertBuiltInDock ();
	DockChanged ();
	Reset ();
}

// El «Cartucho Spectrum» en la ranura vacía, si está elegido y está la ROM
// del TC2048 (sus 16 KB en los trozos 0 y 1 de HOME, como el de TMX)
void CSpectrum::InsertBuiltInDock (void)
{
	const u8 *pROM = m_pModelROM[ModelTC2048];
	if (!m_bTimexDock || !m_bSpectrumCart || m_Dock.IsInserted () || pROM == 0)
	{
		return;
	}
	m_Dock.SetChunk (DockBankHome, 0, pROM, FALSE);
	m_Dock.SetChunk (DockBankHome, 1, pROM + DOCK_CHUNK_SIZE, FALSE);
	m_bBuiltInDock = TRUE;
}

// Ha cambiado el cartucho del TC2068/TS2068 (o el modelo). Con un cartucho
// HOME con la ROM del Spectrum (el «Cartucho Spectrum», el de TMX u otro
// .DCK casi igual a la del 48K) la máquina es un Spectrum: vuelven los
// periféricos y las trampas de cinta son las de la ROM del 48K, en él
void CSpectrum::DockChanged (void)
{
	const u8 *pHome0 = m_Dock.GetChunk (DockBankHome, 0);
	const u8 *pHome1 = m_Dock.GetChunk (DockBankHome, 1);
	boolean bSpectrumROM = FALSE;
	if (   m_bTimexDock && pHome0 != 0 && pHome1 != 0
	    && !m_Dock.IsRAM (DockBankHome, 0) && !m_Dock.IsRAM (DockBankHome, 1))
	{
		unsigned nDiff = 0;
		for (unsigned i = 0; i < DOCK_CHUNK_SIZE; i++)
		{
			nDiff += (pHome0[i] != rom_48[i]) + (pHome1[i] != rom_48[DOCK_CHUNK_SIZE + i]);
		}
		bSpectrumROM = nDiff < 64;	// (la del TC2048 cambia 7 bytes)
	}

	// un snapshot con el «Cartucho Spectrum» y nada más, con él elegido: es él
	if (bSpectrumROM && m_bSpectrumCart && !m_bBuiltInDock && m_pModelROM[ModelTC2048] != 0)
	{
		boolean bOnly = memcmp (pHome0, m_pModelROM[ModelTC2048], DOCK_CHUNK_SIZE) == 0
			     && memcmp (pHome1, m_pModelROM[ModelTC2048] + DOCK_CHUNK_SIZE, DOCK_CHUNK_SIZE) == 0;
		for (unsigned b = 0; b < DockBankCount && bOnly; b++)
		{
			for (unsigned c = 0; c < 8 && bOnly; c++)
			{
				bOnly = m_Dock.GetChunk (b, c) == 0 || (b == DockBankHome && c < 2);
			}
		}
		m_bBuiltInDock = bOnly;
	}

	// Las trampas de cinta: LD-BYTES de la ROM de BASIC (0x0556), su IN de
	// la carga (0x0562) y el EX AF,AF' de SA-BYTES (0x04D0); en el TC2068 y
	// el TS2068, las mismas rutinas en la EXROM (0x00FC, 0x0108 y 0x0076, la
	// misma secuencia de instrucciones; Fuse pone las suyas en 0x0112 y 0x0077)
	boolean bEXROM = m_bTimexDock && !bSpectrumROM;
	m_nTrapLoadStart = bEXROM ? 0x00FC : 0x0556;
	m_nTrapLoad      = bEXROM ? 0x0108 : 0x0562;
	m_nTrapSave      = bEXROM ? 0x0076 : 0x04D0;
	m_Mem.SetTapeROM (bSpectrumROM ? pHome0 : 0);

	// con la ROM del 2068 no hay divMMC, Interface 1, Multiface, LEC ni
	// Spectranet (siguen elegidos)
	m_bPeripherals = !m_bTimexDock || bSpectrumROM;
	if (m_Snet.IsEnabled () != (m_bSnetWanted && m_bPeripherals))
	{
		m_Snet.SetEnabled (m_bSnetWanted && m_bPeripherals);
	}
	UpdateDivActive ();
	// y el Beta 128 (también depende de m_bPeripherals): del UK2086 o el
	// TC2068 al Scorpion o al Pentagon, se quedaba desconectado (SetModel lo
	// mira antes que esto) y su ROM no arrancaba
	UpdateBeta128 ();
}

boolean CSpectrum::InsertCartridge (const u8 *pROM, unsigned nSize)
{
	if (!m_IF2.Insert (pROM, nSize, m_pTiming->CodeModel))
	{
		return FALSE;
	}
	Reset ();

	return TRUE;
}

void CSpectrum::EjectCartridge (void)
{
	EjectDock ();
	if (m_IF2.Eject ())
	{
		Reset ();
	}
}

boolean CSpectrum::SetLECConnected (boolean bConnected)
{
	boolean bWasConnected = m_LEC.IsConnected ();
	if (!m_LEC.SetConnected (bConnected))
	{
		return FALSE;
	}
	if (bWasConnected && !bConnected)
	{
		UpdatePaging ();
	}

	return TRUE;
}

void CSpectrum::SetIF1Connected (boolean bConnected)
{
	if (!m_IF1ROM.HasROM () || m_Div.IsActive () || m_Snet.IsEnabled ())
	{
		bConnected = FALSE;		// sin roms/if1.rom, o con la divMMC (puertos 0xE7/0xEB), no hay IF1
	}
	if (m_IF1ROM.SetConnected (bConnected))
	{
		UpdatePaging ();
	}
}

void CSpectrum::PageMultiface (void)
{
	if (IsMultifaceAvailable () && m_MF.Page ())
	{
		UpdatePaging ();
	}
}

void CSpectrum::UnpageMultiface (void)
{
	if (m_MF.Unpage ())
	{
		UpdatePaging ();
	}
}

inline void CSpectrum::Contend (uint16_t nAddress, int nTstates)
{
	if (m_Mem.IsContendedAddr (nAddress))
	{
		m_nTstates += m_ULA.Delay (m_nTstates);
	}
	AddCPU (nTstates);
}

inline boolean CSpectrum::IsScreenWrite (uint16_t nAddress) const
{
	const u8 *pPage = m_Mem.WritePage (nAddress >> 14);
	if (m_ULA.GetPentagon16Page () != 0)
	{
		// Pentagon 1024 con 16 colores: las dos páginas, enteras
		return pPage == m_ULA.GetScreenPage () || pPage == m_ULA.GetPentagon16Page ();
	}
	// en los Timex, también la segunda pantalla (hasta 0x7AFF)
	return pPage == m_ULA.GetScreenPage () && (nAddress & 0x3FFF) < m_nScreenEnd;
}

inline void CSpectrum::WriteByte (uint16_t nAddress, uint8_t nValue)
{
	if (m_bPlus3Bus && m_Mem.IsContendedAddr (nAddress))
	{
		NoteBus (nValue);
	}
	if (nAddress < 0x4000 && m_Div.IsPaged ())
	{
		m_Div.Write (nAddress, nValue);
		return;
	}

	if (nAddress < 0x4000 && m_Snet.IsEnabled () && m_Snet.IsPaged ())
	{
		m_Snet.Write (nAddress, nValue);
		return;
	}

	if (m_MF.IsROM (nAddress))
	{
		return;		// ROM del Multiface
	}

	if (IsScreenWrite (nAddress))
	{
		m_ULA.UpdateScreen (m_nTstates);
	}

	m_Mem.Write (nAddress, nValue);
	if ((nAddress & 0xC000) == 0x4000 && m_Mem.IsTKMEM ())
	{
		m_Mem.Bank (5)[nAddress & 0x3FFF] = nValue;	// TKMEM-128: el espejo
	}
}

// La carga instantánea escribe como el Z80 (la imagen, la divMMC...)
void CSpectrum::TapeWriteByte (void *pParam, u16 nAddress, u8 nValue)
{
	static_cast<CSpectrum *> (pParam)->WriteByte (nAddress, nValue);
}

CPU_INLINE uint8_t CSpectrum::fetchOpcode (uint16_t address)
{
	uint8_t nOpcode = FetchOpcode (address);
	for (unsigned i = 0; i < m_nSpec256Master; i++)
	{
		// Spec256: el código que el juego en color cambió, el del original
		// para el maestro (los planos siguen leyendo la memoria: Begin)
		const TSpec256MasterRule &M = m_Spec256Master[i];
		if (address >= M.nFrom && address <= M.nTo && ((nOpcode ^ M.nOp) & M.nMask) == 0)
		{
			nOpcode = M.nValue;
			break;
		}
	}
	if (m_pWatch != 0)
	{
		m_pWatch->Access (WATCH_EXEC, address, nOpcode);	// (el mapa de memoria)
	}
	return nOpcode;
}

CPU_INLINE uint8_t CSpectrum::FetchOpcode (uint16_t address)
{
	// Scorpion: la RAM es de la CPU un t-state de cada dos (H1, el otro es
	// del vídeo) y el Z80 coge el código medio t-state antes que un dato, así
	// que un M1 de la RAM que empieza en un t-state impar espera uno (WAIT_
	// de la lógica de la placa turbo, SC15.1 de 1996; «Even M1»). Los datos,
	// la E/S, la ROM y el acuse de la INT, no. Con el turbo, ver Turbo+
	if (m_bEvenM1 && m_Mem.IsRAMAddr (address))
	{
		if (!m_bCPUTurbo)
		{
			m_nTstates += m_nTstates & 1;
		}
		else
		{
			ScorpionTurboWait (ScorpM1RAM);
		}
	}
	Contend (address, 4);
	if (m_bSnow || m_bSnow128)
	{
		u8 nI = m_CPU.getRegI () & 0xC0;
		if (nI == 0x40)
		{
			Snow (m_ULA.GetScreenPage ());
		}
		else if (nI == 0xC0 && m_bSnow128 && (m_Mem.GetPort7FFD () & 0x01))
		{
			// 128K y +2 con una página lenta (impar) arriba: la fila
			// equivocada sale del banco 1 o 3 (si es la 1 o la 3) o del 5
			// o 7 (si es la 5 o la 7), el de la pantalla que se ve (Weiv,
			// como ESPectrum)
			Snow (m_Mem.Bank ((m_Mem.GetPort7FFD () & 0x04) | ((m_Mem.GetPort7FFD () & 0x08) ? 2 : 0) | 1));
		}
	}
	if (m_bPlus3Bus && m_Mem.IsContendedAddr (address))
	{
		NoteBus (m_Mem.Read (address));		// +2A/+3: el código también pasa por el bus
	}
	if (m_Div.IsActive ())
	{
		return m_Div.Fetch (address, m_Mem);
	}
	if (m_Snet.IsEnabled ())
	{
		boolean bNMI;
		u8 nOpcode = m_Snet.Fetch (address, m_Mem, &bNMI);
		if (bNMI)
		{
			m_CPU.triggerNMI ();
		}
		return nOpcode;
	}
	return m_Mem.Read (address);
}

void CSpectrum::SetSpectranetEnabled (boolean bOn)
{
	m_bSnetWanted = bOn;
	m_Snet.SetEnabled (bOn && m_bPeripherals);
}

// Con vigilancias del depurador (m_pWatch), cada acceso se le cuenta
CPU_INLINE uint8_t CSpectrum::peek8 (uint16_t address)
{
	uint8_t nValue = Peek8 (address);
	if (m_pWatch != 0)
	{
		m_pWatch->Access (WATCH_READ, address, nValue);
	}
	return nValue;
}

uint16_t CSpectrum::peek16 (uint16_t address)
{
	uint16_t nValue = Peek16 (address);
	if (m_pWatch != 0)
	{
		m_pWatch->Access (WATCH_READ, address, (uint8_t) nValue);
		m_pWatch->Access (WATCH_READ, (uint16_t) (address + 1), (uint8_t) (nValue >> 8));
	}
	return nValue;
}

uint8_t CSpectrum::inPort (uint16_t port)
{
	uint8_t nValue = InPort (port);
	if (m_pWatch != 0)
	{
		m_pWatch->Access (WATCH_IN, port, nValue);
	}
	return nValue;
}

void CSpectrum::outPort (uint16_t port, uint8_t value)
{
	if (m_pWatch != 0)
	{
		m_pWatch->Access (WATCH_OUT, port, value);
	}
	OutPort (port, value);
}

CPU_INLINE uint8_t CSpectrum::Peek8 (uint16_t address)
{
	if (m_bEvenM1 && m_bCPUTurbo && m_Mem.IsRAMAddr (address))
	{
		ScorpionTurboWait (ScorpData);
	}
	Contend (address, 3);
	if (m_bPlus3Bus && m_Mem.IsContendedAddr (address))
	{
		NoteBus (m_Mem.Read (address));
	}
	if (address < 0x4000 && m_Div.IsPaged ())
	{
		return m_Div.Read (address);
	}
	if (address < 0x4000 && m_Snet.IsEnabled () && m_Snet.IsPaged ())
	{
		return m_Snet.Read (address);
	}
	u8 nValue = m_Mem.Read (address);
	if ((address & 0xFFF3) == 0x0100 && m_pProfROM != 0)
	{
		ProfROMSwitch (address);	// (después de leer)
	}
	return nValue;
}

// Scorpion con el Turbo+: la lógica de la placa (SC15.1, ZS Company, 1996,
// el listado del mensaje #40 de deathsoft en zx-pk, hilo 940) a 7 MHz. Todo va
// en ciclos del reloj de 7 MHz (ticks, medio t-state del cuadro). El contador
// del vídeo da H0 (cambia cada tick) y H1 (cada dos); en cada tick, la lógica
// ve el valor de antes: n = (tick + 3) & 3, H0 = bit 0, H1 = bit 1 (la fase
// sale de que, sin turbo, el reloj de la CPU es H0 retrasado un tick y el M1
// de la RAM en t-state par no espera). H1M = H1 en el papel (BORDER_ = 1) y 0
// en el borde: la RAM es del vídeo cuando H1M = 1. WAIT_ se calcula en cada
// tick y el Z80 lo mira en la bajada de T2 (y de cada TW):
//  - M1 de la RAM: «IORQ_ & !M1_ & H0 & !H1M & !WAIT_.Q». Solo suelta si ya
//    esperaba, así que espera al menos un tick, hasta el primero con n = 1.
//  - Lecturas de la RAM y todas las escrituras: «IORQ_ & M1_ & !H0 & !H1M»,
//    desde el tick de T2: n = 0 en el papel, n = 0 o 2 en el borde. Las
//    lecturas de la ROM, no («IORQ_ & !WR_EN & RAM_»).
//  - E/S: al bajar IORQ_ nada suelta WAIT_ hasta que Pin13 (registrado,
//    «!IORQ_ & TRB & !WAIT_.Q») lo hace un tick después: dos ticks más.
// El acuse de la INT y los ciclos internos, sin cambios. Nadie lo ha medido
// en una máquina real
boolean CSpectrum::ScorpionPaper (unsigned nTick) const
{
	int nT = (int) (nTick >> 1) - m_pTiming->nFirstScrByte;
	if (nT < 0 || nT >= 192 * m_pTiming->nTstatesLine)
	{
		return FALSE;
	}
	return nT % m_pTiming->nTstatesLine < 128;
}

void CSpectrum::ScorpionTurboWait (TScorpCycle Cycle)
{
	unsigned nT1 = 2 * (unsigned) m_nTstates + m_nHalfT;	// tick de T1
	unsigned nWait = 0;
	switch (Cycle)
	{
	case ScorpM1RAM:
		nWait = 1;
		while (((nT1 + 1 + nWait + 3) & 3) != 1)
		{
			nWait++;
		}
		break;

	case ScorpData:
		for (;;)
		{
			unsigned nTick = nT1 + 1 + nWait;
			unsigned n = (nTick + 3) & 3;
			if ((n & 1) == 0 && ((n & 2) == 0 || !ScorpionPaper (nTick)))
			{
				break;
			}
			nWait++;
		}
		break;

	case ScorpIO:
		nWait = 2;
		break;
	}
	AddCPU (nWait);
}

void CSpectrum::poke8 (uint16_t address, uint8_t value)
{
	if (m_bEvenM1 && m_bCPUTurbo)
	{
		ScorpionTurboWait (ScorpData);
	}
	Contend (address, 3);
	WriteByte (address, value);
	if (m_pWatch != 0)
	{
		m_pWatch->Access (WATCH_WRITE, address, value);
	}
}

uint16_t CSpectrum::Peek16 (uint16_t address)
{
	if (m_bEvenM1 && m_bCPUTurbo && m_Mem.IsRAMAddr (address))
	{
		ScorpionTurboWait (ScorpData);
	}
	Contend (address, 3);
	uint8_t nLSB = (address < 0x4000 && m_Div.IsPaged ()) ? m_Div.Read (address)
		     : (address < 0x4000 && m_Snet.IsEnabled () && m_Snet.IsPaged ()) ? m_Snet.Read (address)
							: m_Mem.Read (address);

	address++;
	if (m_bEvenM1 && m_bCPUTurbo && m_Mem.IsRAMAddr (address))
	{
		ScorpionTurboWait (ScorpData);
	}
	Contend (address, 3);
	uint8_t nMSB = (address < 0x4000 && m_Div.IsPaged ()) ? m_Div.Read (address)
		     : (address < 0x4000 && m_Snet.IsEnabled () && m_Snet.IsPaged ()) ? m_Snet.Read (address)
							: m_Mem.Read (address);

	if (m_pProfROM != 0)
	{
		if (((address - 1) & 0xFFF3) == 0x0100) ProfROMSwitch (address - 1);
		if ((address & 0xFFF3) == 0x0100) ProfROMSwitch (address);
	}

	if (m_bPlus3Bus)
	{
		if (m_Mem.IsContendedAddr (address - 1)) NoteBus (nLSB);
		if (m_Mem.IsContendedAddr (address)) NoteBus (nMSB);
	}

	return (nMSB << 8) | nLSB;
}

void CSpectrum::poke16 (uint16_t address, RegisterPair word)
{
	if (m_bEvenM1 && m_bCPUTurbo)
	{
		ScorpionTurboWait (ScorpData);
	}
	Contend (address, 3);
	WriteByte (address, word.byte8.lo);

	address++;
	if (m_bEvenM1 && m_bCPUTurbo)
	{
		ScorpionTurboWait (ScorpData);
	}
	Contend (address, 3);
	WriteByte (address, word.byte8.hi);
	if (m_pWatch != 0)
	{
		m_pWatch->Access (WATCH_WRITE, (uint16_t) (address - 1), word.byte8.lo);
		m_pWatch->Access (WATCH_WRITE, address, word.byte8.hi);
	}
}

CPU_INLINE void CSpectrum::addressOnBus (uint16_t address, int32_t wstates)
{
	if (   m_Mem.IsContendedAddr (address)
	    && m_pTiming->CodeModel != CodeModelPlus3)
	{
		for (int32_t i = 0; i < wstates; i++)
		{
			m_nTstates += m_ULA.Delay (m_nTstates) + 1;
		}
	}
	else
	{
		AddCPU (wstates);
	}
}

void CSpectrum::interruptHandlingTime (int32_t wstates)
{
	AddCPU (wstates);

	if (m_pSpec256 != 0)
	{
		m_pSpec256->Interrupt (m_CPU.getRegSP ());	// (aún sin guardar el PC)
		m_bSpec256Begin = TRUE;
	}

	// Inves: en el refresco que sigue al M1 de la INT el TAHC10 cree ver una
	// escritura y pone en la RAM, en la dirección I:R, lo que hay en el bus:
	// FF (imd.guru; ZEsarUX). En cualquier modo de interrupción. R es el de
	// después de sumarle 1 en este M1 (z80cpp lo suma al volver), como en la
	// nieve. Con I por debajo de 0x40, cae en la RAM de debajo de la ROM.
	if (m_bInves && wstates == 7)		// 7: la INT (la NMI llama con 1)
	{
		u8 nR = m_CPU.getRegR ();
		u16 nAddress = (m_CPU.getRegI () << 8) | (nR & 0x80) | ((nR + 1) & 0x7F);
		if (nAddress < 0x4000)
		{
			m_Mem.GetROMSink ()[nAddress] = 0xFF;
		}
		else
		{
			if (IsScreenWrite (nAddress))
			{
				m_ULA.UpdateScreen (m_nTstates);
			}
			m_Mem.Write (nAddress, 0xFF);
		}
	}
}

CPU_INLINE bool CSpectrum::isActiveINT (void)
{
	if (m_bTimex && (m_nSCLD & 0x40))
	{
		return false;		// Timex: el bit 6 del puerto FF anula la INT
	}

	int nTstates = m_nTstates + m_nINTAdvance;	// (1 T antes en los «tardíos»)
	if (nTstates >= m_pTiming->nTstatesFrame)
	{
		nTstates -= m_pTiming->nTstatesFrame;
	}

	return nTstates >= 0 && nTstates < m_pTiming->nLengthINT;
}

////////////////////////////////////////////////////////////////////////////////
// Entrada/salida

// Contención de E/S (ver comentario en JSpeccy, Spectrum.preIO/postIO):
//   byte alto en página contenida | bit 0 | patrón
//                 No              |   0   | N:1, C:3
//                 No              |   1   | N:1, N:3
//                 Sí              |   0   | C:1, C:3
//                 Sí              |   1   | C:1, C:1, C:1, C:1
// Los de ULAplus, como los de la ULA (bit 0 = 0) aunque sean impares.
void CSpectrum::PreIO (uint16_t nPort)
{
	if (m_Mem.IsContendedPort (nPort))
	{
		m_nTstates += m_ULA.Delay (m_nTstates);
	}
	AddCPU (1);
}

void CSpectrum::PostIO (uint16_t nPort)
{
	if (m_bCPUTurbo)
	{
		if (m_bEvenM1)
		{
			ScorpionTurboWait (ScorpIO);
		}
		AddCPU (3);		// (Pentagon 1024: sin contención)
		return;
	}

	if (m_bTKMicro)
	{
		m_nTstates += 3 + TKIOContention (nPort);	// ULA de Microdigital
		return;
	}

	if (m_pTiming->CodeModel == CodeModelPlus3)
	{
		m_nTstates += 3;
		return;
	}

	// Los puertos de ULAplus los atiende la propia ULA: tienen su contención
	// aunque sean impares (José Luis Sánchez, JSpeccy)
	boolean bULAPort = !(nPort & 0x0001) || m_ULA.IsULAplusPort (nPort);

	if (!bULAPort)
	{
		if (m_Mem.IsContendedPort (nPort))
		{
			for (unsigned i = 0; i < 3; i++)
			{
				m_nTstates += m_ULA.Delay (m_nTstates) + 1;
			}
		}
		else
		{
			m_nTstates += 3;
		}
	}
	else
	{
		m_nTstates += m_ULA.Delay (m_nTstates) + 3;
	}
}

// Contención de E/S de la ULA de Microdigital (TK90X/TK95 a 50 y 60 Hz), como
// ESPectrum (Ports.cpp, tkIOcon): en las 192 líneas del papel, si el puerto
// está en 0x4000-0x7FFF o es par, un retardo según el T-state de la línea.
static const u8 TKContention2[8] = {6, 6, 5, 4, 3, 2, 1, 0};
static const u8 TKContention3[129] = {
	6,  6,  12, 12, 11, 10, 9,  8,  7,  6,  12, 12, 11, 10, 9,  8,  7,  6,  12,
	12, 11, 10, 9,  8,  7,  6,  12, 12, 11, 10, 9,  8,  7,  6,  12, 12, 11, 10,
	9,  8,  7,  6,  12, 12, 11, 10, 9,  8,  7,  6,  12, 12, 11, 10, 9,  8,  7,
	6,  12, 12, 11, 10, 9,  8,  7,  6,  12, 12, 11, 10, 9,  8,  7,  6,  12, 12,
	11, 10, 9,  8,  7,  6,  12, 12, 11, 10, 9,  8,  7,  6,  12, 12, 11, 10, 9,
	8,  7,  6,  12, 12, 11, 10, 9,  8,  7,  6,  12, 12, 11, 10, 9,  8,  7,  6,
	12, 12, 11, 10, 9,  8,  7,  6,  6,  6,  5,  4,  3,  2,  1};

unsigned CSpectrum::TKIOContention (u16 nPort) const
{
	const TMachineTiming *T = m_pTiming;
	int nLine = m_nTstates / T->nTstatesLine - T->nUpBorderWidth;
	int nT = m_nTstates % T->nTstatesLine - (T->nPaperCol - 3);	// 93
	if (nT < 0)
	{
		nT += T->nTstatesLine;
		nLine--;
	}
	if (nLine < 0 || nLine >= 192)
	{
		return 0;
	}
	if ((nPort & 0xC000) == 0x4000)
	{
		return nT < 129 ? TKContention3[nT] : 0;
	}
	if (nPort & 0x0001)
	{
		return 0;
	}
	return nT < 128 ? TKContention2[nT & 7] : 0;
}

// +2A/+3: el último valor que pasó por el bus de datos. Lo dejan la Gate Array
// al leer la memoria de vídeo (bitmap y atributo, cuatro lecturas de cada
// ocho T-states en la zona de pantalla) y la CPU al leer, escribir o leer
// código en la memoria lenta (los bancos 4-7, los que comparten el bus con la
// Gate Array, en cualquier parte del mapa; como ESPectrum y CLK); se queda con
// el más reciente. Fuera de esos momentos el
// valor se mantiene (no vuelve a 0xFF como en el 48K/128K).
u8 CSpectrum::Plus3FloatingBus (void)
{
	const TMachineTiming *T = m_pTiming;
	int nLine = (int) T->nTstatesLine;

	// Lo que se ve va 3 t-states por detrás de nuestra cuenta: en un +2A
	// real, el «+2A/+3 Floating Bus Test» de Hikaru ve el primer byte de la
	// pantalla al leer en 14368 (la Gate Array lo lee en 14367, y el IN mira
	// el bus antes del final de su ciclo, que es cuando nos llama a inPort);
	// sin esto, salía en 14365
	const int nDelay = 3;
	int nNow = (int) m_nTstates - nDelay;
	s64 nFrame = (s64) m_nFrameStart;
	if (nNow < 0)
	{
		nNow += (int) T->nTstatesFrame;
		nFrame -= (s64) T->nTstatesFrame;
	}
	int nRow = nNow / nLine - (int) T->nUpBorderWidth;
	int nCol = nNow % nLine - (int) T->nOutOffset;

	// última lectura de la Gate Array antes de ahora: fila y columna (0-123)
	if (nRow > 191 || (nRow == 191 && nCol > 123))
	{
		nRow = 191; nCol = 123;
	}
	else if (nRow < 0 || (nRow == 0 && nCol < 0))
	{
		nRow = 191; nCol = 123;			// la del cuadro anterior
		nFrame -= (s64) T->nTstatesFrame;
	}
	else if (nCol < 0)
	{
		nRow--; nCol = 123;
	}
	else if (nCol > 123)
	{
		nCol = 123;
	}
	else if (nCol % 8 > 3)
	{
		nCol = nCol - nCol % 8 + 3;
	}

	s64 nGA = nFrame + (s64) (nRow + (int) T->nUpBorderWidth) * nLine + (int) T->nOutOffset + nCol + nDelay;
	if (m_bBusValid && (s64) m_nBusTstates >= nGA)
	{
		return m_nBusValue;			// la CPU tocó el bus después
	}

	return m_ULA.VideoFetch (nRow, nCol);
}

uint8_t CSpectrum::InPort (uint16_t port)
{
	PreIO (port);
	PostIO (port);

	// SMUC del Scorpion: con TR-DOS paginado, xxBA y xxBE
	if (m_Beta.IsPaged () && CSMUC::IsPort (port) && IsSMUCActive ())
	{
		return m_SMUC.In (port);
	}

	// General Sound: 0xBB (estado) y 0xB3 (su salida)
	if (CGeneralSound::IsPort (port) && IsGeneralSoundActive ())
	{
		return m_GS.In (port, GetAbsoluteTstates ());
	}

	// Beta 128: con TR-DOS paginado, 0x1F, 0x3F, 0x5F, 0x7F (WD1793) y 0xFF
	if (m_Beta.IsPort (port))
	{
		return m_Beta.In (port, GetAbsoluteTstates ());
	}

	if (IsMultifaceAvailable ())
	{
		u8 nMFValue;
		boolean bPaging = FALSE;
		boolean bValue = m_MF.In (port, &nMFValue, &bPaging);
		if (bPaging)
		{
			UpdatePaging ();
		}
		if (bValue)
		{
			return nMFValue;
		}
	}

	// Reloj de esxDOS (RTC.SYS de ZXMetalCircle)
	if (port == 0x7C3B && m_Div.IsActive ())
	{
		return m_Div.ReadRTC ();
	}

	// Spectranet: 0x003B, 0x013B, 0x023B y 0x033B (dirección completa)
	if (m_Snet.IsEnabled () && m_Snet.IsPort (port))
	{
		return m_Snet.ReadPort (port, m_nPortFE,
					m_pTiming->CodeModel != CodeModel48K && (m_Mem.GetPort7FFD () & 0x08));
	}

	// divMMC: 0xEB igual que el 0x3F de la ZXMMC; divIDE: sus registros IDE
	if (HasDivMMCPorts ())
	{
		if (m_Div.IsIDE ())
		{
			if (CDivMMC::IsIDEPort (port & 0xFF))
			{
				return m_Div.ReadIDE (port & 0xFF);
			}
		}
		else if ((port & 0xFF) == 0xEB)
		{
			return m_Div.ReadData ();
		}
	}

	// ZXMMC: la lectura de 0x3F devuelve lo recibido en la transferencia
	// anterior y lanza otra con 0xFF (como el spi.v de zxp3)
	if (HasZXMMC () && (port & 0xFF) == 0x3F)
	{
		return m_ZXMMC.ReadData ();
	}

	// Disquetera del +3: 0x2FFD estado, 0x3FFD datos
	if (HasDiskDrive ())
	{
		if ((port & 0xF002) == 0x2000)
		{
			return m_pDisk->ReadStatus (GetAbsoluteTstates (), m_pTiming->nClockFreq);
		}
		if ((port & 0xF002) == 0x3000)
		{
			return m_pDisk->ReadData (GetAbsoluteTstates (), m_pTiming->nClockFreq);
		}
	}

	// Interface 1: 0xE7 datos del microdrive, 0xEF control, 0xF7 RS232/red
	if (IF1Active ())
	{
		switch (port & 0x0018)
		{
		case 0x00:
			m_nTstates += MDR_BYTE_TSTATES;
			return m_IF1.ReadDataPort ();

		case 0x08:
			return m_IF1.ReadControlPort ();

		case 0x10:
			return m_IF1.ReadLanPort (GetAbsoluteTstates ());

		default:
			break;
		}
	}

	// Timex: el SCLD devuelve lo último escrito en FF y F4; el TC2048 lleva
	// un Kempston (A5 = 0) aunque no se haya elegido ese joystick
	if (m_bTimex)
	{
		if ((port & 0xFF) == 0xFF)
		{
			return m_nSCLD;
		}
		if ((port & 0xFF) == 0xF4)
		{
			return m_nHSR;
		}
		if (m_bTimexDock && ((port & 0xFF) == 0xF5 || (port & 0xFF) == 0xF6))
		{
			return TimexAYRead (port);	// F5 y F6: el AY y los joysticks
		}
		// TC2048: su Kempston de serie (con otro joystick y el ratón
		// Kempston, el ratón: más abajo). El TC2068 no lo tiene: sus
		// joysticks van por el AY
		if (   !m_bTimexDock
		    && (port & 0x0021) == 0x0001
		    && (m_pKeyboard->GetJoystickMode () == JoystickKempston || !m_pKeyboard->IsMouseActive ()))
		{
			return m_pKeyboard->GetJoystickMode () == JoystickKempston ? m_pKeyboard->ReadKempston () : 0x00;
		}
	}

	// Scorpion: su Kempston de serie (A0 = 1, A5 = A6 = A7 = 0, como
	// ZEsarUX) lleva en D5-D7 el registro de estado del Beta 128 (INTRQ en
	// D7 y DRQ en D6, como Unreal Speccy): su monitor espera ahí al
	// controlador de disco. D0-D4, el joystick (0 si no es el Kempston)
	if (ModelHas (m_Model, MODEL_SCORPION) && (port & 0x00E1) == 0x0001)
	{
		u8 nValue = m_pKeyboard->GetJoystickMode () == JoystickKempston ? m_pKeyboard->ReadKempston () & 0x1F : 0x00;
		if (m_Beta.IsConnected ())
		{
			nValue |= m_Beta.ReadSystem (GetAbsoluteTstates ()) & 0xE0;
		}
		return nValue;
	}

	// Kempston: decodificado solo por A5 = 0, como el interfaz original, el
	// core zxp3 de Kyp y lo que propone José Luis Sánchez. Hay juegos españoles
	// que no leen el 0x1F: Las Tres Luces de Glaurung lee el 0xDF y Silent
	// Shadow el 0xD3 (A6 y A7 a 1), y con A5 = A6 = A7 = 0 (Fuse, MAME) el
	// joystick no les funcionaba. Con A0 = 0 gana la ULA (teclado), para no
	// quitarle el teclado a un programa que lea un puerto par con A5 = 0.
	if (   m_pKeyboard->GetJoystickMode () == JoystickKempston
	    && (port & 0x0021) == 0x0001)
	{
		return m_pKeyboard->ReadKempston ();
	}

	// Ratón Kempston: 0xFADF botones, 0xFBDF X, 0xFFDF Y (decodificación parcial
	// por A0, A5, A8 y A10, como Fuse). Solo si hay ratón y el joystick no es Kempston.
	if (m_pKeyboard->IsMouseActive ())
	{
		if ((port & 0x0121) == 0x0001)
		{
			return m_pKeyboard->ReadMouseButtons ();
		}
		if ((port & 0x0521) == 0x0101)
		{
			return m_pKeyboard->ReadMouseX ();
		}
		if ((port & 0x0521) == 0x0501)
		{
			return m_pKeyboard->ReadMouseY ();
		}
	}

	// Fuller Box (0x7F)
	if (   m_pKeyboard->GetJoystickMode () == JoystickFuller
	    && (port & 0x00FF) == 0x7F)
	{
		return m_pKeyboard->ReadFuller ();
	}

	// ULA: teclado y EAR (en los Timex, solo el 0xFE)
	if ((port & 0x0001) == 0 && (!m_bTimex || (port & 0xFF) == 0xFE))
	{
		m_Deck.CountLoaderRead (port);

		boolean bEar = m_bEarOut;
		if (m_pTape->IsPlaying ())
		{
			// el audio avanza primero, para que oiga la cinta en el momento justo
			m_Audio.AdvanceTo (m_nTstates);
			bEar = m_Deck.ReadEar (GetAbsoluteTstates ());
		}
		else if (m_Deck.IsEarInputActive ())
		{
			// casete real: el nivel de su señal en este instante
			m_Audio.AdvanceTo (m_nTstates);
			bEar = m_Deck.ReadEarInput (m_nTstates);
		}

		u8 nValue = m_pKeyboard->ReadPort (port >> 8);
		if (!bEar)
		{
			nValue &= 0xBF;
		}
		if (ModelHas (m_Model, MODEL_TK))
		{
			// TK: los bits 5 y 7 no están conectados y dan lo que haya en el
			// bus: el byte que lee la ULA de la memoria de vídeo, o 1 cuando
			// no lee (Cantinho do TK90X, "ROM e Porta 254"). En los TK90X
			// vendidos en Brasil el diodo D1 pone el bit 7 a 0, y la ROM v1
			// sale en portugués; sin él, en español.
			u8 nBus = m_ULA.FloatingBus (m_nTstates);
			nValue = (nValue & 0x5F) | (nBus & 0xA0);
			if (m_Model == ModelTK90X && m_bTKDiode)
			{
				nValue &= 0x7F;
			}
		}

		if (m_bTimex)
		{
			nValue &= 0x5F;		// TC2048: bits 5 y 7 a 0 (notas de Fuse)
		}

		return nValue;
	}

	if (m_ULA.IsULAplusPort (port) && (port & 0x4000))	// datos (0xFF3B)
	{
		return m_ULA.ULAplusRead ();
	}

	if (m_bAY && !m_bTimexDock)		// (el del TC2068, en F5 y F6)
	{
		if ((port & 0xC002) == 0xC000)
		{
			// Scorpion Turbo+: el puerto A del AY (registro 14) lee la
			// paginación (D0-D3 los del 7FFD, D4 el bit 4 del 1FFD, D5 la
			// ROM), como ZEsarUX y Xpeccy
			if (   IsScorpionTurbo () && m_nAYChip == 0 && !(m_bTSFM && m_bFMStatus)
			    && m_AY.GetAddressLatch () == 14)
			{
				return   (m_AY.ReadRegister () & 0xC0) | (m_Mem.GetPort7FFD () & 0x0F)
				       | (m_Mem.GetPort1FFD () & 0x10) | ((m_Mem.GetPort7FFD () & 0x10) << 1);
			}
			return m_bTSFM && m_bFMStatus ? m_FM.ReadStatus (m_nAYChip) : SelectedAY ().ReadRegister ();
		}

		// En el +2A/+3, leer 0xBFFD devuelve lo mismo que 0xFFFD
		if (   m_pTiming->CodeModel == CodeModelPlus3
		    && (port & 0xC002) == 0x8000)
		{
			return m_bTSFM && m_bFMStatus ? m_FM.ReadStatus (m_nAYChip) : SelectedAY ().ReadRegister ();
		}
	}

	if (m_pTiming->CodeModel == CodeModelPlus3)
	{
		// +2A/+3: el bus flotante solo se ve en la familia del 0x0FFD
		// (A15-A12 = 0, A1 = 0) y sin bloqueo de paginación, con el bit 0
		// a 1; los demás puertos sin dueño dan 0xFF. Como el core zxp3 de
		// Kyp (zxp3.v).
		if ((port & 0xF002) == 0x0000 && !m_Mem.IsPagingLocked ())
		{
			return Plus3FloatingBus () | 0x01;
		}
		return 0xFF;
	}

	// Pentagon 1024: el valor del registro del reloj CMOS (con el bit 7 del EFF7)
	if (HasCMOS () && (m_Mem.GetPortEFF7 () & 0x80) && (port & 0xF008) == 0xB000)
	{
		return m_CMOS.ReadData ();
	}

	if (ModelHas (m_Model, MODEL_PENTAGON))
	{
		// Pentagon: la memoria de vídeo va detrás de un registro, así que los
		// puertos libres dan FF (el bus del Z80 está tirado a +5 V). Con la
		// modificación «puerto #FF» (pentff=1), el FF da el atributo que se
		// pinta (y FF en el borde); con TR-DOS puesto, el FF es del Beta 128.
		// Los clones no coinciden: Fuse da el bus flotante en el FF, ESPectrum
		// y ZEsarUX en todos, MiSTer FF.
		return m_bPentagonPortFF && (port & 0xFF) == 0xFF ? m_ULA.AttributePort (m_nTstates) : 0xFF;
	}

	// Scorpion Turbo+ (como ZEsarUX y Xpeccy): leer el 7FFD pone la CPU a
	// 7 MHz y leer el 1FFD la vuelve a 3,5 MHz
	if (IsScorpionTurbo () && ((port & 0xD027) == 0x5025 || (port & 0xD027) == 0x1025))
	{
		m_bScorpionFast = (port & 0xD027) == 0x5025;
		UpdateCPUTurbo ();
	}

	if (ModelHas (m_Model, MODEL_SCORPION))
	{
		// Scorpion: sin contención; los puertos libres dan el atributo que
		// se pinta (FF en el borde), como el bus flotante de ZEsarUX
		return m_ULA.AttributePort (m_nTstates);
	}

	if (m_bInves || m_bTimex)
	{
		return 0xFF;		// Inves y Timex: sin bus flotante, los puertos libres dan FF
	}

	u8 nFloatBus = m_ULA.FloatingBus (m_nTstates);

	// Solo en el 128K de Sinclair, inglés o español (no +2/+2A/+3): leer
	// 0x7FFD escribe el valor leído en el puerto
	if (   (m_Model == Model128K || m_Model == Model128KEs)
	    && (port & 0x8002) == 0
	    && !m_Mem.IsPagingLocked ())
	{
		if ((m_Mem.GetPort7FFD () ^ nFloatBus) & 0x08)
		{
			m_ULA.UpdateScreen (m_nTstates);
		}
		m_Mem.SetPort7FFD (nFloatBus);
		UpdatePaging ();
	}

	return nFloatBus;
}

void CSpectrum::OutPort (uint16_t port, uint8_t value)
{
	PreIO (port);

	if (m_Beta.IsPaged () && CSMUC::IsPort (port) && IsSMUCActive ())
	{
		m_SMUC.Out (port, value);
		PostIO (port);
		return;
	}

	// General Sound: 0xBB (órdenes), 0xB3 (datos) y 0x33 (reinicio)
	if ((CGeneralSound::IsPort (port) || (port & 0xFF) == 0x33) && IsGeneralSoundActive ())
	{
		m_GS.Out (port, value, GetAbsoluteTstates ());
		PostIO (port);
		return;
	}

	if (m_Beta.IsPort (port))
	{
		m_Beta.Out (port, value, GetAbsoluteTstates ());
		PostIO (port);
		return;
	}

	// LEC: en el 48K, cualquier puerto con A1 = 0 (tiene preferencia, como en
	// JSpeccy); en los 128K, solo el OUT (0xFD),A del CP/M (ver CLEC::IsPort)
	if (m_bPeripherals && m_LEC.IsActive () && m_LEC.IsPort (port, value))
	{
		m_LEC.Write (value);
		UpdatePaging ();
		PostIO (port);
		return;
	}

	if (IsMultifaceAvailable ())
	{
		m_MF.Out (port, m_CPU.getRegPC ());
	}

	if (m_Snet.IsEnabled () && m_Snet.IsPort (port))
	{
		m_Snet.WritePort (port, value);
	}

	if (port == 0x7C3B && m_Div.IsActive ())		// reloj de esxDOS: se fija la hora
	{
		m_Div.LatchRTC ();
	}

	// divMMC: 0xE3 control, 0xE7 selección de la tarjeta, 0xEB datos SPI
	if (HasDivMMCPorts ())
	{
		m_Div.WritePort (port & 0xFF, value);
	}

	// ZXMMC: 0x1F selección de la tarjeta, 0x3F datos SPI
	if (HasZXMMC ())
	{
		m_ZXMMC.WritePort (port & 0xFF, value);
	}

	if (IF1Active ())
	{
		switch (port & 0x0018)
		{
		case 0x00:
			m_IF1.WriteDataPort (value);
			m_nTstates += MDR_BYTE_TSTATES;
			break;

		case 0x08:
			m_IF1.WriteControlPort (value, GetAbsoluteTstates ());
			break;

		case 0x10:
			m_IF1.WriteLanPort (value, GetAbsoluteTstates ());
			break;

		default:
			break;
		}
	}

	// Timex: el SCLD decodifica los 8 bits bajos. FF: modo de vídeo (bits
	// 0-5), INT anulada (6) y DOCK/EXROM (7); F4: qué trozos de 8 KB van al
	// DOCK o la EXROM (de momento solo se guarda). El FE, solo con 0xFE.
	if (m_bTimex)
	{
		if ((port & 0xFF) == 0xFF)
		{
			// el modo de vídeo cambia desde aquí: antes, la pantalla y el
			// borde (que en el modo de 512 es del color del papel)
			m_ULA.UpdateScreen (m_nTstates);
			m_ULA.UpdateBorder (m_nTstates, m_nPortFE);
			u8 nOld = m_nSCLD;
			m_nSCLD = value;
			m_ULA.SetTimexMode (value);
			if (m_bTimexDock && ((nOld ^ value) & 0x80))
			{
				UpdateTimexPaging ();		// DOCK o EXROM
			}
		}
		else if ((port & 0xFF) == 0xF4)
		{
			m_nHSR = value;
			if (m_bTimexDock)
			{
				UpdateTimexPaging ();
			}
		}
		else if (m_bTimexDock && (port & 0xFF) == 0xF5)
		{
			m_AY.SetAddressLatch (value);		// TC2068: el AY
		}
		else if (m_bTimexDock && (port & 0xFF) == 0xF6)
		{
			m_Audio.AdvanceTo (m_nTstates);
			m_AY.WriteRegister (value);
		}
	}

	if ((port & 0x0001) == 0 && (!m_bTimex || (port & 0xFF) == 0xFE))
	{
		if (m_bInves)
		{
			// Inves: la RAM de la dirección del puerto también sale al bus,
			// y el TAHC10 recibe el AND de los dos (imd.guru): un POKE en la
			// ROM en xxFE cambia el borde y el sonido
			value &= port < 0x4000 ? m_Mem.GetLowRAM ()[port]
					       : m_Mem.Read (port);
		}

		if ((m_nPortFE ^ value) & 0x07)
		{
			m_ULA.UpdateBorder (m_nTstates, m_nPortFE);
		}

		if ((m_nPortFE ^ value) & 0x18)
		{
			m_Audio.AdvanceTo (m_nTstates);
			if (m_bInves)
			{
				// el TAHC10 hace el XOR de MIC y altavoz: los dos a la vez, silencio
				m_Audio.SetBeeper (BeeperLevel[(((value >> 3) ^ (value >> 4)) & 1) << 1]);
			}
			else
			{
				m_Audio.SetBeeper (BeeperLevel[(value >> 3) & 3]);
			}
		}

		if (m_pTiming->CodeModel != CodeModelPlus3)
		{
			// Issue 3: solo el bit EAR (4); Issue 2 (solo 16K/48K): EAR o MIC (3)
			// (el Inves siempre como el Issue 3: su puerto FE lo lee un 74LS244)
			u8 nIssueMask = ((m_bIssue2 || m_bSpec256Issue2) && m_pTiming->CodeModel == CodeModel48K && !m_bInves && !m_bTimex) ? 0x18 : 0x10;
			m_bEarOut = (value & nIssueMask) != 0;
		}

		if ((m_nPortFE ^ value) & 0x08)
		{
			m_Deck.MICChanged (GetAbsoluteTstates ());	// para la grabación por pulsos
		}

		m_nPortFE = value;
	}

	// ULAplus: 0xBF3B (registro) y 0xFF3B (datos), con sus espejos (ver
	// IsULAplusPort). Antes respondía a cualquier puerto con A2 = 0 (como
	// JSpeccy), también a los de la divMMC (0xE3, 0xEB) y a los del reloj de
	// esxDOS (0x7C3B, 0x7D3B), que dejaban ULAplus encendido al salir de la NMI
	if (m_ULA.IsULAplusPort (port))
	{
		m_ULA.ULAplusWrite (port, value, m_nTstates, m_nPortFE);
	}

	if (m_bAY && !m_bTimexDock && (port & 0x8002) == 0x8000)
	{
		if (port & 0x4000)
		{
			if (m_bTSFM)
			{
				// TurboSound FM: 11111<fm><stat><sel>, o el registro (del
				// SSG, 0x00-0x0F, o del FM)
				if ((value & 0xF8) == 0xF8)
				{
					m_nAYChip = value & 1 ? 0 : 1;
					m_bFMStatus = !(value & 0x02);
					m_Audio.AdvanceTo (m_nTstates);
					m_FM.SetBlocked ((value & 0x04) != 0);
				}
				else
				{
					m_FM.WriteAddress (m_nAYChip, value);
					if (value < 0x10)
					{
						SelectedAY ().SetAddressLatch (value);
					}
				}
			}
			else if (m_pAY2 != 0 && (value & 0xFE) == 0xFE)
			{
				m_nAYChip = value & 1 ? 0 : 1;	// TurboSound: FF el 1.º, FE el 2.º
			}
			else
			{
				SelectedAY ().SetAddressLatch (value);
			}
		}
		else
		{
			m_Audio.AdvanceTo (m_nTstates);
			if (m_bTSFM && m_FM.GetAddress (m_nAYChip) >= 0x10)
			{
				m_FM.WriteData (m_nAYChip, value);	// TurboSound FM: un registro del FM
			}
			else
			{
				SelectedAY ().WriteRegister (value);
				// MIDI Out: la línea es el bit 2 del puerto A (registro 14)
				// si el registro 7 lo pone de salida; si no, queda a 1
				if (m_bMIDIOut && m_nAYChip == 0 && ModelCanMIDI (m_Model))
				{
					u8 nReg = m_AY.GetAddressLatch ();
					if (nReg == 7 || nReg == 14)
					{
						boolean bLevel =    !(m_AY.GetRegister (7) & 0x40)
								 || (m_AY.GetRegister (14) & 0x04);
						m_MIDI.SetLine (m_nFrameStart + m_nTstates, bLevel);
					}
				}
			}
		}
	}

	PostIO (port);

	// Pentagon 1024: el EFF7 se escribe también con el 7FFD bloqueado (como
	// MiSTer y Xpeccy)
	if (ModelHas (m_Model, MODEL_P1024) && (port & 0xF008) == 0xE000)
	{
		if ((m_Mem.GetPortEFF7 () ^ value) & 0x01)
		{
			m_ULA.UpdateScreen (m_nTstates);	// (16 colores)
		}
		m_Mem.SetPortEFF7 (value);
		UpdatePaging ();
	}

	// Covox (opción covox=): un DAC de 8 bits en el puerto FB (A0-A7, como
	// Fuse) o, en el Scorpion, en el DD (como ZEsarUX); suena con el AY
	if (   m_bCovox
	    && (   (ModelHas (m_Model, MODEL_PENTAGON) && (port & 0xFF) == 0xFB)
		|| (ModelHas (m_Model, MODEL_SCORPION) && (port & 0xFF) == 0xDD)))
	{
		m_Audio.AdvanceTo (m_nTstates);
		m_Audio.SetCovox (value);
		m_nCovoxValue = value;
	}

	// SpecDrum (specdrum=): su DAC en el DF
	if (IsSpecDrumOn () && (port & 0xFF) == 0xDF)
	{
		m_Audio.AdvanceTo (m_nTstates);
		m_Audio.SetSpecDrum (value);
		m_nSpecDrumValue = value;
	}

	// Soundrive (soundrive=): cuatro DAC, en el modo 1 o en el 2
	if (IsSoundriveOn ())
	{
		int nDAC = -1;
		if (m_nSoundriveMode == 1 && (port & 0x21) == 0x01)
		{
			nDAC = ((port >> 5) & 2) | ((port >> 4) & 1);	// A6 el lado, A4 el canal
		}
		else if (m_nSoundriveMode == 2 && (port & 0x05) == 0x01)
		{
			nDAC = ((port >> 2) & 2) | ((port >> 1) & 1);	// A3 el lado, A1 el canal
		}
		if (nDAC >= 0)
		{
			m_Audio.AdvanceTo (m_nTstates);
			m_Audio.SetSoundrive (nDAC, value);
			m_SoundriveValue[nDAC] = value;
		}
	}

	// y su reloj CMOS, con el bit 7 del EFF7: DFF7 el registro, BFF7 el valor
	if (HasCMOS () && (m_Mem.GetPortEFF7 () & 0x80))
	{
		if ((port & 0xF008) == 0xD000)
		{
			m_CMOS.WriteAddress (value);
		}
		else if ((port & 0xF008) == 0xB000)
		{
			m_CMOS.WriteData (value);
		}
	}

	// Scorpion: el 1FFD (A15 y A14 a 0, A12 a 1, A5 a 1, A2 A1 A0 a 101,
	// como ZEsarUX; el 7FFD, igual con A14 a 1) no se bloquea con el bit 5
	// del 7FFD
	boolean bScorpion = ModelHas (m_Model, MODEL_SCORPION);
	if (bScorpion && (port & 0xD027) == 0x1025)
	{
		m_Mem.SetPort1FFD (value);
		UpdatePaging ();
	}

	if (m_Mem.IsPagingLocked ())		// paginación bloqueada
	{
		return;
	}

	boolean bPage7FFD = FALSE;
	if (m_Mem.IsTKMEM ())
	{
		bPage7FFD = (port & 0x8003) == 0x0001;	// TKMEM-128: A15 = 0, A1 = 0, A0 = 1
	}
	else if (bScorpion)
	{
		bPage7FFD = (port & 0xD027) == 0x5025;
	}
	else if (m_pTiming->CodeModel == CodeModel128K)
	{
		bPage7FFD = (port & 0x8002) == 0;	// (también el Pentagon 1024, como MiSTer y Xpeccy)
	}
	else if (m_pTiming->CodeModel == CodeModelPlus3)
	{
		bPage7FFD = (port & 0xC002) == 0x4000;

		if ((port & 0xF002) == 0x1000)
		{
			m_Mem.SetPort1FFD (value);
			UpdatePaging ();

			// bit 3: motor de la disquetera
			if (HasDiskDrive ())
			{
				m_pDisk->SetMotor ((value & 0x08) != 0, GetAbsoluteTstates (), m_pTiming->nClockFreq);
			}
		}

		// 0x3FFD: datos del uPD765
		if (HasDiskDrive () && (port & 0xF002) == 0x3000)
		{
			m_pDisk->WriteData (value, GetAbsoluteTstates (), m_pTiming->nClockFreq);
		}
	}

	if (bPage7FFD)
	{
		if ((m_Mem.GetPort7FFD () ^ value) & 0x08)
		{
			m_ULA.UpdateScreen (m_nTstates);
		}

		m_Mem.SetPort7FFD (value);
		UpdatePaging ();
	}
}

////////////////////////////////////////////////////////////////////////////////
// Cuadro

void CSpectrum::RunFrame (void)
{
	const int nTstatesFrame = m_pTiming->nTstatesFrame;

	if (m_pDebug != 0)		// (el depurador es de quien corre: el ZX81 tiene otro)
	{
		m_pDebug->SetRegReader (DebugReg, this);
		m_pDebug->SetPortNamer (DebugPortName, this);
	}
	if (m_bFrameOpen)		// (si paró a medias, sigue donde iba,
	{				//  sin volver a parar en la misma)
		if (m_pDebug != 0)
		{
			m_pDebug->SkipNext ();
		}
	}
	else
	{
		m_ULA.StartFrame ();
		m_Audio.SetFrameStart (m_nFrameStart);
		if (IsGeneralSoundActive ())
		{
			m_GS.SetHostClock (m_pTiming->nClockFreq);
			m_GS.StartFrame (m_nFrameStart, nTstatesFrame);
		}
	}
	m_bFrameOpen = TRUE;

	while (m_nTstates < nTstatesFrame)
	{
		// el depurador: antes de cada instrucción, si hay que parar aquí
		if (   m_pDebug != 0 && m_pDebug->IsArmed ()
		    && m_pDebug->Check (m_CPU.getRegPC (), m_CPU.getRegSP (), m_nTstates, DebugBankOf, this))
		{
			return;			// (el cuadro sigue abierto)
		}

		if (m_pSpec256 != 0)
		{
			if (m_bSpec256Begin)
			{
				// Spec256: los carriles, con el estado de antes de la instrucción
				m_bSpec256Begin = FALSE;
				m_pSpec256->Begin (Spec256State (), Spec256Read, this);
			}
			m_bSpec256Halted = m_CPU.isHalted ();
		}

		m_CPU.execute ();

		if (m_bNMIPending && m_nTstates >= nTstatesFrame / 2)
		{
			m_bNMIPending = FALSE;
			if (m_Snet.IsEnabled ())
			{
				m_Snet.TakeNMI ();		// la NMI la atiende la Spectranet (su menú)
			}
			m_CPU.triggerNMI ();
		}
	}

	m_bFrameOpen = FALSE;
	m_nFrameCount++;
	if (m_pDebug != 0)
	{
		m_pDebug->EndFrame ();		// (el mapa de memoria del cuadro)
	}
	m_ULA.EndFrame (m_nPortFE);
	if (m_pSpec256Video != 0 && m_nSpec256BGRules > 0)
	{
		// el fondo que eligen las reglas del juego, con la memoria de ahora
		m_nSpec256BG = Spec256SelectBackground (m_pSpec256BGRules, m_nSpec256BGRules, m_nSpec256BGDefault,
							m_nSpec256BG, Spec256ReadPhys, this);
		m_pSpec256Video->SelectBackground (m_nSpec256BG);
	}
	if (m_pSpec256Video != 0 && !m_bSpec256Original)
	{
		// Spec256: el papel con los colores de los planos (encima del de la
		// ULA, que ya tiene el borde y los píxeles del Spectrum que se ven)
		unsigned nScreen = m_ULA.GetScreenPage () == m_Mem.Bank (7) ? 7 : 5;
		m_pSpec256Video->Render (m_ULA.GetScreen (), SCREEN_WIDTH, BORDER_LEFT, BORDER_TOP,
					 m_pSpec256Planes + (SPEC256_REGION_BANK0 + nScreen) * 0x4000,
					 m_ULA.GetScreenPage (), m_ULA.GetFlash ());
	}

	// grabación de la entrada EAR externa: sus cambios de este cuadro
	m_Deck.RecordEarInput (m_nFrameStart);

	m_Audio.EndFrame (nTstatesFrame);
	if (IsGeneralSoundActive ())
	{
		m_GS.EndFrame ();		// (su Z80, hasta el final del cuadro)
		m_Audio.AddFrame (m_GS.GetSlotsLeft (), m_GS.GetSlotsRight (), GS_SLOTS);
	}
	if (HasDiskDrive ())
	{
		m_pDisk->Sync (m_nFrameStart + nTstatesFrame, m_pTiming->nClockFreq);
	}
	if (m_Beta.IsConnected ())
	{
		m_Beta.Sync (m_nFrameStart + nTstatesFrame);
	}

	m_nTstates -= nTstatesFrame;
	m_nFrameStart += nTstatesFrame;
	m_Deck.EndFrame (GetAbsoluteTstates ());
	if (m_bMIDIOut)
	{
		m_MIDI.Flush (m_nFrameStart + m_nTstates);
	}
}

// Para el depurador: qué hay en el trozo de 4 KB nPart (0-15) como lo ve la
// CPU (en el mismo orden que Peek8: divMMC, Spectranet y luego la memoria,
// con lo que los periféricos hayan puesto encima)
void CSpectrum::DebugPart (unsigned nPart, TDebugRegion *pR) const
{
	u16 nAddress = (u16) (nPart * 0x1000);
	pR->nFrom = nAddress;
	pR->nSize = 0x1000;
	pR->n = -1;
	pR->bReadOnly = FALSE;
	pR->bScreen = FALSE;
	if (nAddress < 0x4000 && m_Div.IsPaged ())
	{
		unsigned nHalf = nAddress >= 0x2000 ? 1 : 0;
		pR->n = m_Div.DebugBank (nHalf);
		pR->pKind = pR->n < 0 ? "divrom" : "divram";
		pR->bReadOnly = m_Div.DebugReadOnly (nHalf);
		return;
	}
	if (nAddress < 0x4000 && m_Snet.IsEnabled () && m_Snet.IsPaged ())
	{
		pR->pKind = m_Snet.DebugKind (nPart, &pR->n);
		return;
	}

	const u8 *p = m_Mem.ReadChunk (nAddress >> 13) + (nAddress & 0x1000);
	int nBank = m_Mem.RAMBankOf (p);
	int nROM = m_Mem.ROMIndexOf (p);
	int nLEC = m_LEC.PageOf (p);
	unsigned nMF = m_MF.PartOf (p);
	const u8 *pEXROM = m_Mem.GetEXROM ();
	if (nBank >= 0)
	{
		pR->pKind = "ram";
		pR->n = nBank;
		pR->bScreen = nBank == m_Mem.RAMBankOf (m_Mem.GetScreenPage ());
	}
	else if (m_Mem.IsNoRAM (p))
	{
		pR->pKind = "none";
	}
	else if (nROM >= 0)
	{
		pR->pKind = "rom";
		pR->n = p - (nAddress & 0x3000) == m_Mem.ReadPage (0) ? (int) m_Mem.GetROMNumber () : nROM;
		pR->bReadOnly = TRUE;
	}
	else if (nMF != 0)
	{
		pR->pKind = nMF == 1 ? "mfrom" : "mfram";
		pR->bReadOnly = nMF == 1;
	}
	else if (m_Beta.OwnsROM (p))
	{
		pR->pKind = "trdos";
		pR->bReadOnly = TRUE;
	}
	else if (m_IF1ROM.Owns (p))
	{
		pR->pKind = "if1";
		pR->bReadOnly = TRUE;
	}
	else if (m_IF2.Owns (p))
	{
		pR->pKind = "if2";
		pR->bReadOnly = TRUE;
	}
	else if (nLEC >= 0)
	{
		pR->pKind = "lec";
		pR->n = nLEC;
	}
	else if (pEXROM != 0 && p >= pEXROM && p < pEXROM + 0x2000)
	{
		pR->pKind = "exrom";
		pR->bReadOnly = TRUE;
	}
	else if (m_pProfROM != 0 && p >= m_pProfROM && p < m_pProfROM + 0x40000)
	{
		pR->pKind = "prof";
		pR->n = (int) ((p - m_pProfROM) / 0x4000);
		pR->bReadOnly = TRUE;
	}
	else if (m_Dock.IsInserted ())
	{
		pR->pKind = "dock";
		pR->bReadOnly = TRUE;
	}
	else
	{
		pR->pKind = "other";
	}
}

unsigned CSpectrum::DebugRegions (TDebugRegion *pRegions, unsigned nMax) const
{
	unsigned n = 0;
	for (unsigned nPart = 0; nPart < 16 && n < nMax; nPart++)
	{
		TDebugRegion R;
		DebugPart (nPart, &R);
		TDebugRegion *pLast = n > 0 ? &pRegions[n - 1] : 0;
		if (   pLast != 0 && (pLast->nFrom >> 14) == (R.nFrom >> 14) && strcmp (pLast->pKind, R.pKind) == 0
		    && pLast->n == R.n && pLast->bReadOnly == R.bReadOnly && pLast->bScreen == R.bScreen)
		{
			pLast->nSize += R.nSize;	// (lo mismo seguido, en el mismo trozo de 16 KB)
		}
		else
		{
			pRegions[n++] = R;
		}
	}
	return n;
}

unsigned CSpectrum::DebugBankCount (void) const
{
	TCodeModel Code = m_Mem.GetCodeModel ();
	return Code == CodeModel128K || Code == CodeModelPlus3 ? m_Mem.GetRAMBanks () : 0;
}

uint8_t CSpectrum::DebugBankPeek (unsigned nBank, uint16_t nOffset) const
{
	return nBank < m_Mem.GetRAMBanks () ? m_Mem.Bank (nBank)[nOffset & 0x3FFF] : 0xFF;
}

// Spec256: el plano nPlane de una dirección (como la ve la CPU) o de un banco
// de RAM (0-7); sin el motor, FF
uint8_t CSpectrum::DebugPlanePeek (unsigned nPlane, int nBank, uint16_t nAddress) const
{
	uint64_t n;
	if (m_pSpec256 == 0 || nBank >= 8)
	{
		return 0xFF;
	}
	n = nBank >= 0 ? GetSpec256BankPlanes ((unsigned) nBank, nAddress) : GetSpec256Planes (nAddress);
	return (uint8_t) (n >> ((nPlane & 7) * 8));
}

// Lo propio del Spectrum en el estado del depurador: los bancos, los
// puertos de paginación (7FFD, 1FFD, EFF7), la ROM del 48K (para los
// nombres) y el AY (y el segundo de la TurboSound: 16 registros, el elegido)
unsigned CSpectrum::DebugJSON (char *pBuffer, unsigned nSize) const
{
	unsigned n = 0;
#define DBG_ADD(...)	DebugJSONAdd (pBuffer, nSize, &n, __VA_ARGS__)
	if (nSize > 0) pBuffer[0] = 0;
	TCodeModel Code = m_Mem.GetCodeModel ();
	// (con el turbo, la CPU va a 7 MHz pero los t-states son los de la ULA,
	// a 3,5 MHz: la línea y la columna siguen valiendo)
	DBG_ADD ("\"nb\":%u,\"tb\":%u,", DebugBankCount (), m_bCPUTurbo ? 1 : 0);
	DBG_ADD ("\"bd\":%u,", m_nPortFE & 7);	// (el color del borde: el visor de la pantalla)
	if (m_pSpec256 != 0)
	{
		DBG_ADD ("\"s256\":1,");	// (los planos de color, en la memoria)
	}
	if (Code == CodeModel128K || Code == CodeModelPlus3)
	{
		DBG_ADD ("\"p7\":%u,", m_Mem.GetPort7FFD ());
		if (Code == CodeModelPlus3 || ModelHas (m_Model, MODEL_SCORPION))
		{
			DBG_ADD ("\"p1\":%u,", m_Mem.GetPort1FFD ());
		}
		if (ModelHas (m_Model, MODEL_P1024))
		{
			DBG_ADD ("\"pe\":%u,", m_Mem.GetPortEFF7 ());
		}
	}
	if (HasAY ())
	{
		DBG_ADD ("\"ay\":[");
		for (unsigned nChip = 0; nChip < (HasTurboSound () ? 2U : 1U); nChip++)
		{
			const CAY8912 *pAY = nChip == 0 ? &m_AY : m_pAY2;
			DBG_ADD ("%s[\"", nChip > 0 ? "," : "");
			for (unsigned r = 0; r < 16; r++)
			{
				DBG_ADD ("%02X", pAY->GetRegister (r));
			}
			DBG_ADD ("\",%u]", pAY->GetAddressLatch ());
		}
		DBG_ADD ("],\"ayc\":%u,\"ayk\":%u,", m_pTiming->nClockFreq / 2, HasTurboSound () ? m_nAYChip : 0);
	}
#undef DBG_ADD
	return n;
}

unsigned CSpectrum::DebugScreen (u8 *pBuffer, unsigned nSize)
{
	unsigned nNeeded = 8 + SCREEN_WIDTH * SCREEN_HEIGHT * sizeof (TPixel);
	if (nSize < nNeeded)
	{
		return 0;
	}
	if (m_bFrameOpen)
	{
		// lo que le falta por pintar hasta el t-state de ahora (es lo mismo
		// que haría luego: la ULA pinta así, a trozos, antes de cada cambio)
		m_ULA.UpdateScreen (m_nTstates);
		m_ULA.UpdateBorder (m_nTstates, m_nPortFE);
	}
	const u16 Header[4] = {SCREEN_WIDTH, SCREEN_HEIGHT, BORDER_LEFT, BORDER_TOP};
	memcpy (pBuffer, Header, sizeof Header);	// (little endian, como el navegador lo lee)
	memcpy (pBuffer + 8, m_ULA.GetScreen (), SCREEN_WIDTH * SCREEN_HEIGHT * sizeof (TPixel));
	return nNeeded;
}

const char *CSpectrum::DebugPortName (uint16_t nPort, unsigned nKind, uint8_t nValue, void *pParam)
{
	return ((const CSpectrum *) pParam)->PortDevice (nPort, (nKind & WATCH_IN) != 0, nValue);
}

// Qué contesta en un puerto ahora mismo (para los puertos usados del
// depurador): lo mismo que InPort y OutPort, en el mismo orden, sin hacer
// nada. Un código corto que la página traduce (PDEV); el primero que lo
// atiende, aunque a veces lo vean varios (un OUT llega a todos)
const char *CSpectrum::PortDevice (uint16_t port, boolean bIn, uint8_t value) const
{
	// Una entrada la da uno solo (el primero, como en InPort). Una salida
	// puede ir a varios a la vez, como en OutPort (salvo los que se la
	// quedan: SMUC, General Sound, Beta 128 y LEC): p. ej. OUT a 0x7FFC en
	// el 128K cambia el borde y la paginación (scroll17). Van todos, con
	// comas
	const char *pFirst = PortDeviceOne (port, bIn, value);
	if (   bIn
	    || strcmp (pFirst, "smuc") == 0 || strcmp (pFirst, "gs") == 0 || strcmp (pFirst, "fdc") == 0
	    || strcmp (pFirst, "betasys") == 0 || strcmp (pFirst, "lec") == 0)
	{
		return pFirst;
	}

	static char List[128];
	List[0] = '\0';
	auto Add = [] (const char *pCode)
	{
		if (strlen (List) + strlen (pCode) + 2 < sizeof List)
		{
			if (List[0] != '\0')
			{
				strcat (List, ",");
			}
			strcat (List, pCode);
		}
	};
	u8 nLow = port & 0xFF;
	boolean bScorpion = ModelHas (m_Model, MODEL_SCORPION);
	if (IsMultifaceAvailable () && m_MF.IsPort (port, FALSE))			Add ("mf");
	if (port == 0x7C3B && m_Div.IsActive ())					Add ("rtc");
	if (m_Snet.IsEnabled () && m_Snet.IsPort (port))				Add ("snet");
	if (HasDivMMCPorts ())
	{
		if (m_Div.IsIDE ())
		{
			if (CDivMMC::IsIDEPort (nLow) || nLow == 0xE3)			Add ("divide");
		}
		else if (nLow == 0xEB || nLow == 0xE3 || nLow == 0xE7)			Add ("divmmc");
	}
	if (HasZXMMC () && (nLow == 0x3F || nLow == 0x1F))				Add ("zxmmc");
	if (IF1Active () && (nLow == 0xE7 || nLow == 0xEF || nLow == 0xF7))		Add ("if1");
	if (m_bTimex)
	{
		if (nLow == 0xFF)							Add ("scld");
		else if (nLow == 0xF4)							Add ("hsr");
		else if (m_bTimexDock && (nLow == 0xF5 || nLow == 0xF6))		Add ("tay");
	}
	if ((port & 0x0001) == 0 && (!m_bTimex || nLow == 0xFE))			Add ("ulaout");
	if (m_ULA.IsULAplusPort (port))							Add ("ulaplus");
	if (m_bAY && !m_bTimexDock && (port & 0x8002) == 0x8000)			Add (port & 0x4000 ? "ayr" : "ayd");
	if (ModelHas (m_Model, MODEL_P1024) && (port & 0xF008) == 0xE000)		Add ("peff7");
	if (   m_bCovox
	    && (   (ModelHas (m_Model, MODEL_PENTAGON) && nLow == 0xFB)
		|| (bScorpion && nLow == 0xDD)))					Add ("covox");
	if (IsSpecDrumOn () && nLow == 0xDF)						Add ("specdrum");
	if (IsSoundriveOn () && ((m_nSoundriveMode == 1 && (port & 0x21) == 0x01) || (m_nSoundriveMode == 2 && (port & 0x05) == 0x01)))
											Add ("sdrive");
	if (HasCMOS () && (m_Mem.GetPortEFF7 () & 0x80) && ((port & 0xF008) == 0xD000 || (port & 0xF008) == 0xB000))	Add ("cmos");
	if (bScorpion && (port & 0xD027) == 0x1025)					Add ("p1ffd");
	if (m_Mem.IsTKMEM ())
	{
		if ((port & 0x8003) == 0x0001)						Add ("p7ffd");
	}
	else if (bScorpion)
	{
		if ((port & 0xD027) == 0x5025)						Add ("p7ffd");
	}
	else if (m_pTiming->CodeModel == CodeModel128K)
	{
		if ((port & 0x8002) == 0)						Add ("p7ffd");
	}
	else if (m_pTiming->CodeModel == CodeModelPlus3)
	{
		if ((port & 0xC002) == 0x4000)						Add ("p7ffd");
		if ((port & 0xF002) == 0x1000)						Add ("p1ffd");
		if (HasDiskDrive () && (port & 0xF002) == 0x3000)			Add ("fdc3");
	}
	if (List[0] == '\0')
	{
		return "none";
	}
	if (strchr (List, ',') == 0)
	{
		return PortDeviceOne (port, FALSE, value);	// (uno: su texto fijo)
	}

	// el depurador guarda el puntero (lo que contestó la última vez): las
	// combinaciones van a una tabla que no cambia (pocas: caben 32)
	static char Combos[32][sizeof List];
	static unsigned nCombos = 0;
	for (unsigned i = 0; i < nCombos; i++)
	{
		if (strcmp (Combos[i], List) == 0)
		{
			return Combos[i];
		}
	}
	if (nCombos == sizeof Combos / sizeof Combos[0])
	{
		return pFirst;
	}
	strcpy (Combos[nCombos], List);
	return Combos[nCombos++];
}

const char *CSpectrum::PortDeviceOne (uint16_t port, boolean bIn, uint8_t value) const
{
	u8 nLow = port & 0xFF;
	boolean bScorpion = ModelHas (m_Model, MODEL_SCORPION);
	if (m_Beta.IsPaged () && CSMUC::IsPort (port) && IsSMUCActive ())		return "smuc";
	if ((CGeneralSound::IsPort (port) || (!bIn && nLow == 0x33)) && IsGeneralSoundActive ())	return "gs";
	if (m_Beta.IsPort (port))							return nLow == 0xFF ? "betasys" : "fdc";
	if (!bIn && m_bPeripherals && m_LEC.IsActive () && m_LEC.IsPort (port, value))	return "lec";
	if (IsMultifaceAvailable () && m_MF.IsPort (port, bIn))			return "mf";
	if (port == 0x7C3B && m_Div.IsActive ())					return "rtc";
	if (m_Snet.IsEnabled () && m_Snet.IsPort (port))				return "snet";
	if (HasDivMMCPorts ())
	{
		if (m_Div.IsIDE ())
		{
			if (CDivMMC::IsIDEPort (nLow) || (!bIn && nLow == 0xE3))	return "divide";
		}
		else if (nLow == 0xEB || (!bIn && (nLow == 0xE3 || nLow == 0xE7)))	return "divmmc";
	}
	if (HasZXMMC () && (nLow == 0x3F || (!bIn && nLow == 0x1F)))		return "zxmmc";
	if (HasDiskDrive () && ((port & 0xF002) == 0x3000 || (bIn && (port & 0xF002) == 0x2000)))	return "fdc3";
	if (IF1Active () && (nLow == 0xE7 || nLow == 0xEF || nLow == 0xF7))	return "if1";
	if (m_bTimex)
	{
		if (nLow == 0xFF)						return "scld";
		if (nLow == 0xF4)						return "hsr";
		if (m_bTimexDock && (nLow == 0xF5 || nLow == 0xF6))		return "tay";
	}
	if (bIn)
	{
		if (m_bTimex && !m_bTimexDock && (port & 0x0021) == 0x0001)	return "kemp";
		if (bScorpion && (port & 0x00E1) == 0x0001)			return "kempscorp";
		if (m_pKeyboard->GetJoystickMode () == JoystickKempston && (port & 0x0021) == 0x0001)	return "kemp";
		if (m_pKeyboard->IsMouseActive () && ((port & 0x0121) == 0x0001 || (port & 0x0521) == 0x0101
						      || (port & 0x0521) == 0x0501))	return "mouse";
		if (m_pKeyboard->GetJoystickMode () == JoystickFuller && nLow == 0x7F)	return "fuller";
	}
	if ((port & 0x0001) == 0 && (!m_bTimex || nLow == 0xFE))		return bIn ? "ula" : "ulaout";
	if (m_ULA.IsULAplusPort (port) && (!bIn || (port & 0x4000)))		return "ulaplus";
	if (m_bAY && !m_bTimexDock)
	{
		if ((port & 0xC002) == 0xC000)					return "ayr";
		if (!bIn && (port & 0xC002) == 0x8000)				return "ayd";
		if (bIn && m_pTiming->CodeModel == CodeModelPlus3 && (port & 0xC002) == 0x8000)	return "ayr";
	}
	if (bIn)
	{
		if (HasCMOS () && (m_Mem.GetPortEFF7 () & 0x80) && (port & 0xF008) == 0xB000)	return "cmos";
		if (ModelHas (m_Model, MODEL_PENTAGON) && m_bPentagonPortFF && nLow == 0xFF)	return "attr";
		if (IsScorpionTurbo () && ((port & 0xD027) == 0x5025 || (port & 0xD027) == 0x1025))	return "turbo";
		if (bScorpion)							return "attr";
		return "float";
	}
	if (ModelHas (m_Model, MODEL_P1024) && (port & 0xF008) == 0xE000)	return "peff7";
	if (   m_bCovox
	    && (   (ModelHas (m_Model, MODEL_PENTAGON) && nLow == 0xFB)
		|| (bScorpion && nLow == 0xDD)))				return "covox";
	if (IsSpecDrumOn () && nLow == 0xDF)					return "specdrum";
	if (IsSoundriveOn () && ((m_nSoundriveMode == 1 && (port & 0x21) == 0x01) || (m_nSoundriveMode == 2 && (port & 0x05) == 0x01)))
										return "sdrive";
	if (HasCMOS () && (m_Mem.GetPortEFF7 () & 0x80) && ((port & 0xF008) == 0xD000 || (port & 0xF008) == 0xB000))	return "cmos";
	if (bScorpion && (port & 0xD027) == 0x1025)				return "p1ffd";
	if (m_Mem.IsTKMEM ())							return (port & 0x8003) == 0x0001 ? "p7ffd" : "none";
	if (bScorpion)								return (port & 0xD027) == 0x5025 ? "p7ffd" : "none";
	if (m_pTiming->CodeModel == CodeModel128K && (port & 0x8002) == 0)	return "p7ffd";
	if (m_pTiming->CodeModel == CodeModelPlus3)
	{
		if ((port & 0xC002) == 0x4000)					return "p7ffd";
		if ((port & 0xF002) == 0x1000)					return "p1ffd";
	}
	return "none";
}

// Para los puntos de parada: el banco de una dirección: de RAM, el número de
// ROM o lo que haya encima (TDebugBankCode); -1 si nada de eso
int CSpectrum::DebugBankOf (uint16_t nAddress, void *pParam)
{
	TDebugRegion R;
	((const CSpectrum *) pParam)->DebugPart (nAddress >> 12, &R);
	const char *k = R.pKind;
	if (strcmp (k, "ram") == 0 || strcmp (k, "rom") == 0 || strcmp (k, "prof") == 0)
	{
		return R.n;
	}
	static const struct { const char *pKind; int nCode; } Codes[] =
	{
		{"mfrom", DebugBankMF}, {"mfram", DebugBankMF}, {"divrom", DebugBankDiv}, {"divram", DebugBankDiv},
		{"trdos", DebugBankTRDOS}, {"if1", DebugBankIF1}, {"if2", DebugBankIF2}, {"lec", DebugBankLEC},
		{"dock", DebugBankDock}, {"exrom", DebugBankEXROM}, {"snflash", DebugBankSnet}, {"snram", DebugBankSnet},
		{"snw5100", DebugBankSnet}
	};
	for (unsigned i = 0; i < sizeof Codes / sizeof Codes[0]; i++)
	{
		if (strcmp (k, Codes[i].pKind) == 0)
		{
			return Codes[i].nCode;
		}
	}
	return -1;
}

// Un registro para las condiciones del depurador (TDebugOperand)
uint16_t CSpectrum::DebugReg (unsigned nReg, void *pParam)
{
	const Z80Regs &CPU = ((CSpectrum *) pParam)->m_CPU;
	switch (nReg)
	{
	case DebugRegA:		return CPU.getRegA ();
	case DebugRegF:		return CPU.getFlags ();
	case DebugRegB:		return CPU.getRegB ();
	case DebugRegC:		return CPU.getRegC ();
	case DebugRegD:		return CPU.getRegD ();
	case DebugRegE:		return CPU.getRegE ();
	case DebugRegH:		return CPU.getRegH ();
	case DebugRegL:		return CPU.getRegL ();
	case DebugRegAF:	return CPU.getRegAF ();
	case DebugRegBC:	return CPU.getRegBC ();
	case DebugRegDE:	return CPU.getRegDE ();
	case DebugRegHL:	return CPU.getRegHL ();
	case DebugRegIX:	return CPU.getRegIX ();
	case DebugRegIY:	return CPU.getRegIY ();
	case DebugRegSP:	return CPU.getRegSP ();
	case DebugRegPC:	return CPU.getRegPC ();
	case DebugRegI:		return CPU.getRegI ();
	case DebugRegR:		return CPU.getRegR ();
	default:		return 0;
	}
}

// Leer como la CPU (divMMC, Spectranet, Multiface…), sin efectos: ni la
// paginación automática de la divMMC, ni la ProfROM, ni el W5100
uint8_t CSpectrum::DebugRead (uint16_t nAddress, void *pParam)
{
	const CSpectrum *pThis = (const CSpectrum *) pParam;
	if (nAddress < 0x4000 && pThis->m_Div.IsPaged ())
	{
		return pThis->m_Div.Read (nAddress);
	}
	if (nAddress < 0x4000 && pThis->m_Snet.IsEnabled () && pThis->m_Snet.IsPaged ())
	{
		return pThis->m_Snet.Peek (nAddress);
	}
	return pThis->m_Mem.Read (nAddress);
}

// Escribir desde el depurador: como el Z80 (la pantalla, la divMMC, el
// espejo de la TKMEM…), sin contención ni vigilancias; nBank >= 0: en ese
// banco de RAM
void CSpectrum::DebugWrite (uint16_t nAddress, int nBank, uint8_t nValue)
{
	if (nBank < 0)
	{
		if (nAddress < 0x4000 && !m_Div.IsPaged () && m_Snet.IsEnabled () && m_Snet.IsPaged ())
		{
			m_Snet.Poke (nAddress, nValue);	// (solo su RAM: ni la flash ni el W5100)
			return;
		}
		WriteByte (nAddress, nValue);	// (como el Z80: divMMC, Multiface…)
	}
	else if ((unsigned) nBank < m_Mem.GetRAMBanks ())
	{
		if (m_Mem.Bank ((unsigned) nBank) == m_ULA.GetScreenPage ())
		{
			m_ULA.UpdateScreen (m_nTstates);
		}
		m_Mem.Bank ((unsigned) nBank)[nAddress & 0x3FFF] = nValue;
	}
}

uint8_t CSpectrum::breakpoint (uint16_t address, uint8_t opcode)
{
	// Scorpion, botón MAGIC (como ZEsarUX): queda pendiente hasta que se lee
	// una instrucción de la RAM (de 0x4000 en adelante, o la RAM 0 en 0000);
	// entonces pone el monitor (bit 1 del 1FFD, sin la RAM 0), quita TR-DOS
	// y lanza la NMI, que entra en el 0x0066 del monitor
	if (m_bMagicPending && (address >= 0x4000 || (!m_Beta.IsPaged () && (m_Mem.GetPort1FFD () & 0x01))))
	{
		m_bMagicPending = FALSE;
		m_Mem.SetPort1FFD ((m_Mem.GetPort1FFD () & ~0x01) | 0x02);
		m_Beta.Unpage ();
		UpdatePaging ();
		m_CPU.triggerNMI ();
		return address >= 0x4000 ? opcode : m_Mem.Read (address);
	}

	if (m_LEC.IsPaged ())
	{
		return opcode;		// con la LEC paginada no hay ROM: ningún trap
	}

	// Beta 128: TR-DOS entra al leer una instrucción en 0x3D00-0x3DFF con la
	// ROM del BASIC de 48K y sale al leer una de 0x4000 en adelante (Fuse y
	// ESPectrum; también en los 48K y 128K con beta128=)
	if (m_Beta.IsConnected ())
	{
		if (m_Beta.IsPaged ())
		{
			if (address < 0x4000)
			{
				return opcode;	// en TR-DOS no hay más traps (ni la cinta)
			}
			m_Beta.Unpage ();
			UpdatePaging ();
		}
		// (con la divMMC paginada, en 0x3D00-0x3DFF gana ella, como en
		// ZEsarUX: el 48 BASIC del Scorpion llama a 0x3DFD y esxDOS lo atiende)
		else if ((address & 0xFF00) == 0x3D00 && Is48BASIC () && !m_MF.IsPaged () && !m_Div.IsPaged ())
		{
			m_Beta.Page ();
			UpdatePaging ();
			return m_Beta.Read (address);
		}
	}

	// Interface 1: entra al leer 0x0008 (errores/extensiones) o 0x1708 (CLOSE#),
	// sale al leer 0x0700
	if (IF1Active ())
	{
		if ((address == 0x0008 || address == 0x1708) && !m_IF1ROM.IsPaged () && !m_MF.IsPaged ())
		{
			m_IF1ROM.Page ();
			UpdatePaging ();
			return m_IF1ROM.Read (address);
		}

		if (address == 0x0700 && m_IF1ROM.IsPaged ())
		{
			m_IF1ROM.Unpage ();
			UpdatePaging ();
			return opcode;		// esta instrucción aún es de la ROM del IF1
		}
	}

	// NMI con Multiface: al leer la instrucción en 0x0066 entra la ROM del MF
	if (address == 0x0066 && !m_MF.IsPaged () && IsMultifaceAvailable ())
	{
		PageMultiface ();
		if (m_MF.IsPaged ())
		{
			m_MF.Unlock ();
			return m_MF.Read (0x0066);
		}
	}

	// SA-BYTES de la ROM de BASIC (en 0x04D0: el +3 no entra por 0x04C2).
	// En ese punto A = flag, IX = dirección, DE = longitud, y en la pila está
	// la dirección de SA/LD-RET, así que basta con un RET.
	if (   address == m_nTrapSave
	    && m_Mem.IsTapeROM ()
	    && m_Deck.SaveTrap ())
	{
		return 0xC9;	// RET
	}

	// Carga instantánea, como Fuse: en 0x0562 (el IN A,(FE) de LD-BYTES). A
	// esas alturas la ROM ya ha guardado el flag y LOAD/VERIFY en AF', ha
	// hecho DI, ha puesto el borde y ha apilado la vuelta por SA/LD-RET.
	// También coge a los cargadores que llaman directamente a 0x0562 para
	// usar otro flag con la rutina de la ROM (Cabal, de Ocean).
	if (   address == m_nTrapLoad
	    && m_Mem.IsTapeROM ()
	    && m_Deck.LoadTrap ())
	{
		// La divMMC pagina su memoria al leer la instrucción de 0x0562 (esxDOS
		// lo usa para sus cintas). Como la rutina de la ROM ya no se ejecuta,
		// se anula: si no, la vuelta por SA/LD-RET ejecutaba código de esxDOS
		// en lugar de la ROM y el programa se perdía tras el primer bloque.
		m_Div.CancelLoadAutomap ();
		return 0xC9;	// RET (ver FlashLoad)
	}
	m_Div.ClearLoadAutomap ();

	// LD-BYTES de la ROM de BASIC: arranca la cinta si hace falta
	if (   address == m_nTrapLoadStart
	    && m_Mem.IsTapeROM ())
	{
		m_Deck.LoadBytes (GetAbsoluteTstates ());
	}

	return opcode;
}

// Disco acelerado (diskaccel=1): mientras el programa usa la disquetera, el
// kernel emula sin esperar al reloj, como con la cinta en carga rápida. El
// disco y el controlador siguen en tiempo del Spectrum, así que no cambia
// nada para las protecciones; solo pasa más deprisa en la realidad.
boolean CSpectrum::IsDiskAccelerating (void) const
{
	if (!m_bDiskAccel)
	{
		return FALSE;
	}
	u64 nNow = m_nFrameStart + m_nTstates;
	return    (HasDiskDrive () && m_pDisk->RecentlyUsed (nNow, m_pTiming->nClockFreq))
	       || (m_Beta.IsConnected () && m_Beta.RecentlyUsed (nNow, m_pTiming->nClockFreq));
}

// Spec256: después de cada instrucción entera (z80cpp llama solo con
// setExecDone, que está puesto solo con el motor)
void CSpectrum::execDone (void)
{
	// (z80cpp, desde la rama develop de 2026, avisa también en cada espera
	// de la HALT; antes no: los carriles siguen como antes, sin esas vueltas)
	if (m_bSpec256Halted)
	{
		m_bSpec256Halted = FALSE;
		return;
	}
	if (m_pSpec256 != 0)
	{
		m_pSpec256->End (Spec256State (), Spec256Read, this);
		m_bSpec256Begin = TRUE;
	}
}

TSpec256Master CSpectrum::Spec256State (void) const
{
	TSpec256Master M;
	M.AF = m_CPU.getRegAF ();
	M.BC = m_CPU.getRegBC ();
	M.DE = m_CPU.getRegDE ();
	M.HL = m_CPU.getRegHL ();
	M.IX = m_CPU.getRegIX ();
	M.IY = m_CPU.getRegIY ();
	M.SP = m_CPU.getRegSP ();
	M.PC = m_CPU.getRegPC ();
	M.I = m_CPU.getRegI ();
	M.R = m_CPU.getRegR ();
	return M;
}

uint8_t CSpectrum::Spec256Read (uint16_t nAddress, void *pParam)
{
	return ((const CSpectrum *) pParam)->m_Mem.Read (nAddress);
}

uint8_t CSpectrum::Spec256ReadPhys (uint32_t nPhys, void *pParam)
{
	return ((const CSpectrum *) pParam)->m_Mem.Bank ((nPhys >> 14) & 7)[nPhys & 0x3FFF];
}

// Los planos de lo que hay paginado en cada cuarto (las ROM, de solo
// lectura); lo que no es ni ROM del modelo ni RAM (un periférico), con los
// de la ROM
void CSpectrum::Spec256MapSlots (void)
{
	if (m_pSpec256 == 0)
	{
		return;
	}
	for (unsigned nSlot = 0; nSlot < 4; nSlot++)
	{
		const u8 *pPage = m_Mem.ReadPage (nSlot);
		unsigned nRegion = SPEC256_REGION_ROM1;
		for (unsigned b = 0; b < 8; b++)
		{
			if (pPage == m_Mem.Bank (b))
			{
				nRegion = SPEC256_REGION_BANK0 + b;
			}
		}
		if (   m_pTiming->CodeModel == CodeModel128K && pPage == m_Mem.GetROMBank (0)
		    && m_Mem.GetROMBank (0) != m_Mem.GetROMBank (1))
		{
			nRegion = SPEC256_REGION_ROM0;
		}
		m_pSpec256->SetSlot (nSlot, m_pSpec256Planes + nRegion * 0x4000, nRegion < SPEC256_REGION_BANK0);
	}
}

boolean CSpectrum::AttachSpec256 (boolean bOn)
{
	if (!bOn)
	{
		if (m_pSpec256 != 0)
		{
			m_CPU.setExecDone (false);
			delete m_pSpec256;
			m_pSpec256 = 0;
			delete [] m_pSpec256Planes;
			m_pSpec256Planes = 0;
		}
		delete m_pSpec256Video;		// (y el juego, si lo había)
		m_pSpec256Video = 0;
		delete m_pSpec256Game;
		m_pSpec256Game = 0;
		m_bSpec256Issue2 = FALSE;
		m_nSpec256Master = 0;
		delete [] m_pSpec256BGRules;
		m_pSpec256BGRules = 0;
		m_nSpec256BGRules = 0;
		m_nSpec256BG = 0;
		return TRUE;
	}

	if (m_pSpec256 == 0)
	{
		m_pSpec256 = new CSpec256;
		m_pSpec256Planes = new u64[SPEC256_REGIONS * 0x4000];
		if (m_pSpec256 == 0 || m_pSpec256Planes == 0)
		{
			delete m_pSpec256;
			m_pSpec256 = 0;
			delete [] m_pSpec256Planes;
			m_pSpec256Planes = 0;
			return FALSE;
		}
	}

	// los planos, la memoria de ahora (las ROM y los 8 bancos); los
	// carriles, los registros
	for (unsigned r = 0; r < SPEC256_REGIONS; r++)
	{
		const u8 *pFrom =   r == SPEC256_REGION_ROM1 ? m_Mem.GetROMBank (1)
				  : r == SPEC256_REGION_ROM0 ? m_Mem.GetROMBank (0) : m_Mem.Bank (r - SPEC256_REGION_BANK0);
		u64 *pTo = m_pSpec256Planes + r * 0x4000;
		for (unsigned a = 0; a < 0x4000; a++)
		{
			pTo[a] = TSpec256Swar::Rep (pFrom[a]);
		}
	}
	Spec256MapSlots ();
	m_pSpec256->SetFromMaster (Spec256State (), m_CPU.getRegAFx (), m_CPU.getRegBCx (),
				   m_CPU.getRegDEx (), m_CPU.getRegHLx ());
	m_bSpec256Begin = TRUE;
	m_CPU.setExecDone (true);
	return TRUE;
}

const char *CSpectrum::LoadSpec256 (const TSpec256Game *pGame)
{
	TModel Model = pGame->b128K ? ModelSpec256_128 : ModelSpec256;
	if (m_Model != Model)
	{
		SetModel (Model);
	}
	Reset ();				// (quita el juego de antes)

	CSpec256Video *pVideo = new CSpec256Video;
	TSpec256Game *pCopy = new TSpec256Game;
	if (pVideo == 0 || pCopy == 0)
	{
		delete pVideo;
		delete pCopy;
		return N_("Spec256: no hay memoria");
	}
	*pCopy = *pGame;

	// el Z80: la memoria, la paginación y los registros
	for (unsigned b = 0; b < 8; b++)
	{
		memcpy (m_Mem.Bank (b), pGame->Mem[b], 0x4000);
	}
	if (pGame->b128K)
	{
		OutPort (0x7FFD, pGame->nPort7FFD);
	}
	m_CPU.setRegAF (pGame->AF);
	m_CPU.setRegBC (pGame->BC);
	m_CPU.setRegDE (pGame->DE);
	m_CPU.setRegHL (pGame->HL);
	m_CPU.setRegAFx (pGame->AF2);
	m_CPU.setRegBCx (pGame->BC2);
	m_CPU.setRegDEx (pGame->DE2);
	m_CPU.setRegHLx (pGame->HL2);
	m_CPU.setRegIX (pGame->IX);
	m_CPU.setRegIY (pGame->IY);
	m_CPU.setRegSP (pGame->SP);
	m_CPU.setRegPC (pGame->PC);
	m_CPU.setRegI (pGame->I);
	m_CPU.setRegR (pGame->R);
	m_CPU.setIFF1 (pGame->bIFF1);
	m_CPU.setIFF2 (pGame->bIFF2);
	m_CPU.setIM ((Z80::IntMode) (pGame->IM <= 2 ? pGame->IM : 0));
	m_CPU.setHalted (false);
	OutPort (0x00FE, pGame->nBorder);

	// el AY, como lo dejó el juego (AYS1)
	if (pGame->bAY)
	{
		for (unsigned r = 0; r < 16; r++)
		{
			OutPort (0xFFFD, (u8) r);
			OutPort (0xBFFD, pGame->AYRegs[r]);
		}
		OutPort (0xFFFD, pGame->nAYSelected);
	}

	// los 8 carriles, con los registros del Z80, y los planos del juego
	if (!AttachSpec256 (TRUE))
	{
		delete pVideo;
		delete pCopy;
		return N_("Spec256: no hay memoria");
	}
	for (unsigned b = 0; b < 8; b++)
	{
		memcpy (m_pSpec256Planes + (SPEC256_REGION_BANK0 + b) * 0x4000, pGame->Planes[b], 0x4000 * sizeof (u64));
	}
	for (unsigned r = 0; r < 2; r++)
	{
		// las ROM en color (la palabra a 0: sin color, la de la ROM)
		u64 *pTo = m_pSpec256Planes + (r == 0 ? SPEC256_REGION_ROM1 : SPEC256_REGION_ROM0) * 0x4000;
		for (unsigned a = 0; a < 0x4000 && pGame->bROM[r]; a++)
		{
			if (pGame->ROM[r][a] != 0)
			{
				pTo[a] = pGame->ROM[r][a];
			}
		}
	}
	m_pSpec256->SetMonoArith (pGame->bMono);
	m_pSpec256->SetRules (pGame->Rules, pGame->nRules);
	m_pSpec256->SetKeepF (pGame->bKeepF);
	m_bSpec256Issue2 = pGame->bIssue2;
	m_nSpec256Master = pGame->nMaster;
	memcpy (m_Spec256Master, pGame->Master, sizeof m_Spec256Master);
	if (pGame->nBGRules > 0)
	{
		m_pSpec256BGRules = new TSpec256BGRule[pGame->nBGRules];
		if (m_pSpec256BGRules != 0)
		{
			memcpy (m_pSpec256BGRules, pGame->BGRules, pGame->nBGRules * sizeof (TSpec256BGRule));
			m_nSpec256BGRules = pGame->nBGRules;
		}
	}
	m_nSpec256BGDefault = pGame->nBGDefault;
	m_nSpec256BG = 0;

	pVideo->SetGame (pGame);
	pVideo->SetMix (m_bSpec256Mix);
	m_pSpec256Video = pVideo;
	m_pSpec256Game = pCopy;
	return 0;
}

boolean CSpectrum::SaveSpec256 (uint8_t *pOut)
{
	if (m_pSpec256Game == 0 || m_pSpec256 == 0)
	{
		return FALSE;
	}
	// lo de ahora: la memoria y sus planos, la paginación, los registros y
	// el AY (las ROM en color y lo demás, como se cargó)
	TSpec256Game *pGame = m_pSpec256Game;
	for (unsigned b = 0; b < 8; b++)
	{
		memcpy (pGame->Mem[b], m_Mem.Bank (b), 0x4000);
		memcpy (pGame->Planes[b], m_pSpec256Planes + (SPEC256_REGION_BANK0 + b) * 0x4000, 0x4000 * sizeof (u64));
	}
	pGame->nPort7FFD = pGame->b128K ? m_Mem.GetPort7FFD () : 0x30;
	pGame->AF = m_CPU.getRegAF ();
	pGame->BC = m_CPU.getRegBC ();
	pGame->DE = m_CPU.getRegDE ();
	pGame->HL = m_CPU.getRegHL ();
	pGame->AF2 = m_CPU.getRegAFx ();
	pGame->BC2 = m_CPU.getRegBCx ();
	pGame->DE2 = m_CPU.getRegDEx ();
	pGame->HL2 = m_CPU.getRegHLx ();
	pGame->IX = m_CPU.getRegIX ();
	pGame->IY = m_CPU.getRegIY ();
	pGame->SP = m_CPU.getRegSP ();
	pGame->PC = m_CPU.getRegPC ();
	pGame->I = m_CPU.getRegI ();
	pGame->R = m_CPU.getRegR ();
	pGame->bIFF1 = m_CPU.isIFF1 ();
	pGame->bIFF2 = m_CPU.isIFF2 ();
	pGame->IM = (uint8_t) m_CPU.getIM ();
	pGame->nBorder = m_nPortFE & 7;
	pGame->bAY = TRUE;
	pGame->nAYSelected = m_AY.GetAddressLatch ();
	for (unsigned r = 0; r < 16; r++)
	{
		pGame->AYRegs[r] = m_AY.GetRegister (r);
	}
	Spec256Save256 (pGame, pOut);
	return TRUE;
}

void CSpectrum::SetSpec256Mix (boolean bMix)
{
	m_bSpec256Mix = bMix;
	if (m_pSpec256Video != 0)
	{
		m_pSpec256Video->SetMix (bMix);
	}
}
