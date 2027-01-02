//
// spectrum.h - Máquina ZX Spectrum 48K/128K/+2A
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
#ifndef _zx_spectrum_h
#define _zx_spectrum_h

#include "machine.h"
#include "debugtarget.h"
#include "machinebase.h"
#include "ula.h"
#include "zxmemory.h"
#include "pagers.h"
#include "divmmc.h"
#include "palette.h"
#include "ay8912.h"
#include "midiout.h"
#include "tsfm.h"
#include "cmos.h"
#include "smuc.h"
#include "gsound.h"
#include "audiomixer.h"
#include "tape.h"
#include "tapedeck.h"
#include "interface1.h"
#include "plus3disk.h"
#include "beta128.h"
#include "sdcard.h"
#include "earinput.h"
#include "spectranet.h"
#include "zxkeyboard.h"
#include "z80.h"
#include "z80operations.h"
#include "spec256.h"
#include "spec256file.h"
#include "spec256video.h"
#include <circle/types.h>

class CSnapshot;

// final: nadie hereda de CSpectrum, así que sus propias llamadas a lo de
// CMachine (RunFrame, WriteMemory...) siguen siendo directas, sin tabla virtual
enum TINTTiming			// cuándo llega la INT en los 128K y el +2 (ulatiming=)
{
	INTTimingAuto,		// según el modelo
	INTTimingEarly,
	INTTimingLate
};

class CSpectrum final : public Z80operations, public CMachine, public CDebugTarget
{
	friend class CSnapshot;		// carga y grabación de snapshots

public:
	CSpectrum (CZXKeyboard *pKeyboard, CTape *pTape);
	~CSpectrum (void);

	void SetModel (TModel Model);		// incluye reset
	TModel GetModel (void) const		{ return m_Model; }
	const TMachineTiming *GetTiming (void) const	{ return m_pTiming; }

	// CMachine: nombre, tiempos y carga acelerada
	const char *GetName (void) const override		{ return m_pTiming->pName; }
	const char *GetShortName (void) const override		{ return m_pTiming->pShortName; }
	unsigned GetClockFreq (void) const override		{ return m_pTiming->nClockFreq; }
	unsigned GetFrameTstates (void) const override		{ return m_pTiming->nTstatesFrame; }
	boolean IsAccelerating (void) const override
		{ return IsTapeAccelerating () || IsDiskAccelerating (); }
	const TFileType *GetFileTypes (void) const override;
	CMachineInput *GetInput (void) override			{ return m_pKeyboard; }
	// Estado: .Z80, .SNA y .SZX (y se cargan .SP); en snapshot.cpp
	unsigned GetStateFormats (void) const override			{ return 4; }	// (el 3, el .256 de Spec256)
	const char *GetStateExt (unsigned nFormat) const override;
	const char *LoadState (const u8 *pData, unsigned nSize, const char *pFileName) override;
	const char *CanSaveState (void) const override;
	unsigned SaveState (unsigned nFormat, u8 *pBuffer, unsigned nBufferSize) override;

	void Reset (void) override;
	// La NMI se lanza a mitad del próximo cuadro, lejos de la interrupción
	// del comienzo del cuadro: con la divMMC, una NMI que llega mientras
	// esxDOS atiende esa interrupción se ignora (como en la máquina real si el
	// botón se pulsa en ese instante)
	// En el Scorpion (sin divMMC ni Spectranet) es el botón MAGIC: ver
	// IsMagic y breakpoint
	void TriggerNMI (void)			{ if (IsMagic ()) m_bMagicPending = TRUE; else m_bNMIPending = TRUE; }
	// Scorpion: la NMI es su botón MAGIC (el monitor), salvo con la divMMC o
	// la Spectranet, que la usan para lo suyo
	boolean IsMagic (void) const
		{ return ModelHas (m_Model, MODEL_SCORPION) && !m_Div.IsActive () && !m_Snet.IsEnabled (); }
	boolean IsMagicPending (void) const	{ return m_bMagicPending; }

	// Ejecuta un cuadro completo (50 Hz) y genera imagen y sonido
	void RunFrame (void) override;

	// Para el depurador de la web (kerneldebug.cpp): la CPU, el t-state del
	// cuadro y la memoria, solo para mirar
	const Z80Regs *GetCPU (void) const		{ return &m_CPU; }
	int GetFrameTstate (void) const		{ return m_nTstates; }
	const CMemory *GetMemory (void) const	{ return &m_Mem; }
	// Puntos de parada y paso a paso (los del kernel; 0: ninguno). Si paran,
	// RunFrame vuelve con el cuadro a medias (IsFrameOpen) y la siguiente
	// llamada sigue desde ahí
	void SetDebug (CDebugControl *pDebug)
	{
		m_pDebug = pDebug;
		if (pDebug != 0)
		{
			pDebug->SetRegReader (DebugReg, this);
			pDebug->SetPortNamer (DebugPortName, this);
		}
	}
	boolean IsFrameOpen (void) const	{ return m_bFrameOpen; }
	// Cuadros desde el último reset (o cambio de modelo): el del depurador
	unsigned GetFrameCount (void) const	{ return m_nFrameCount; }
	static int DebugBankOf (uint16_t nAddress, void *pParam);
	// Qué ve la CPU en la memoria, por zonas (debugtarget.h): pKind "ram",
	// "rom", "none", "mfrom", "mfram", "divrom", "divram", "trdos", "if1",
	// "if2", "lec", "dock", "exrom", "prof", "snflash", "snram", "snw5100" u
	// "other". Dentro de cada trozo de 16 KB
	typedef ::TDebugRegion TDebugRegion;
	unsigned DebugRegions (TDebugRegion *pRegions, unsigned nMax) const override;

	// CDebugTarget (el depurador de la web)
	const Z80Regs *DebugCPU (void) const override	{ return &m_CPU; }
	Z80Regs *DebugCPUWrite (void) override		{ return &m_CPU; }
	const char *DebugModelName (void) const override	{ return m_pTiming->pName; }
	int DebugTstate (void) const override		{ return GetFrameTstate (); }
	unsigned DebugFrameTstates (void) const override	{ return m_pTiming->nTstatesFrame; }
	unsigned DebugLineTstates (void) const override	{ return m_pTiming->nTstatesLine; }
	int DebugFirstPaperTstate (void) const override	{ return m_pTiming->nFirstScrByte; }
	unsigned DebugFrameCount (void) const override	{ return m_nFrameCount; }
	boolean DebugIsFrameOpen (void) const override	{ return m_bFrameOpen; }
	uint8_t DebugPeek (uint16_t nAddress) const override	{ return DebugRead (nAddress, (void *) this); }
	void DebugPoke (uint16_t nAddress, int nBank, uint8_t nValue) override	{ DebugWrite (nAddress, nBank, nValue); }
	int DebugBank (uint16_t nAddress) const override	{ return DebugBankOf (nAddress, (void *) this); }
	unsigned DebugBankCount (void) const override;
	uint8_t DebugBankPeek (unsigned nBank, uint16_t nOffset) const override;
	uint8_t DebugPlanePeek (unsigned nPlane, int nBank, uint16_t nAddress) const override;
	void DebugAttach (CDebugControl *pDebug) override	{ SetDebug (pDebug); }
	void DebugWatch (CDebugControl *pWatch) override	{ SetWatch (pWatch); }
	unsigned DebugJSON (char *pBuffer, unsigned nSize) const override;
	unsigned DebugScreen (u8 *pBuffer, unsigned nSize) override;
	// Qué contesta en un puerto ahora (código para la página; ver PortDevice)
	static const char *DebugPortName (uint16_t nPort, unsigned nKind, uint8_t nValue, void *pParam);
	const char *PortDevice (uint16_t nPort, boolean bIn, uint8_t nValue) const;
	const char *PortDeviceOne (uint16_t nPort, boolean bIn, uint8_t nValue) const;	// (el primero)
private:
	void DebugPart (unsigned nPart, TDebugRegion *pR) const;
public:
	static uint8_t DebugRead (uint16_t nAddress, void *pParam);
	static uint16_t DebugReg (unsigned nReg, void *pParam);
	void DebugWrite (uint16_t nAddress, int nBank, uint8_t nValue);
	Z80Regs *GetCPUForDebug (void)		{ return &m_CPU; }
	// Vigilancias del depurador: cada acceso a la memoria y a los puertos se
	// le cuenta (0: ninguna; el kernel la pone solo si hay alguna)
	void SetWatch (CDebugControl *pWatch)	{ m_pWatch = pWatch; }

	// Imagen: SCREEN_WIDTH x SCREEN_HEIGHT píxeles RGB565
	TPixel *GetScreenBuffer (void) override	{ return m_ULA.GetScreen (); }
	// Timex: las líneas de 512 (la imagen se prepara para ellas con el modelo)
	TWideLines *GetWideLines (void) override	{ return m_bTimex ? m_ULA.GetWideLines () : 0; }
	CAudioMixer *GetAudio (void) override	{ return &m_Audio; }
	CAY8912 *GetAY (void)			{ return &m_AY; }
	// Interfaz AY en los 16K, 48K, 48ES, TK90X y TK95 (ay48=): el AY en los
	// puertos del 128K (0xFFFD y 0xBFFD), como el Melodik. Sin reset: el AY
	// aparece o desaparece. HasAY: el modelo lo tiene (de serie o así).
	void SetAYInterface (boolean bOn)	{ m_bAYInterface = bOn; UpdateAY (); }
	boolean GetAYInterface (void) const	{ return m_bAYInterface; }
	boolean HasAY (void) const		{ return m_bAY; }
	// ¿Se le puede poner la interfaz AY al modelo?
	static boolean AYInterfaceFits (TModel Model)	{ return ModelHas (Model, MODEL_48K | MODEL_TK); }
	// TurboSound (turbosound=), la tarjeta de NedoPC: un segundo AY en los
	// mismos puertos. Escribir FF en el 0xFFFD elige el primero y FE el
	// segundo; los registros (0-15) van al elegido. Con cualquier AY en los
	// puertos del 128K (no el del TC2068, que va en F5 y F6). Cada modelo lo
	// tiene puesto o no: la máscara de ModelMaskFromList. Sin reset.
	void SetTurboSoundModels (unsigned nMask)	{ m_nTurboSoundModels = nMask; UpdateAY (); }
	unsigned GetTurboSoundModels (void) const	{ return m_nTurboSoundModels; }
	void SetTurboSound (boolean bOn);		// el del modelo de ahora
	boolean GetTurboSound (void) const	{ return (m_nTurboSoundModels >> m_Model) & 1; }
	boolean HasTurboSound (void) const	{ return m_pAY2 != 0; }
	CAY8912 *GetAY2 (void)			{ return &m_AY2; }
	unsigned GetTurboSoundChip (void) const	{ return m_nAYChip; }
	// TurboSound FM (tsfm=, de cada modelo como turbosound=): los dos AY son
	// YM2203, con tres canales FM cada uno (CTurboSoundFM). Solo con la
	// TurboSound puesta en ese modelo
	void SetTSFMModels (unsigned nMask)	{ m_nTSFMModels = nMask; UpdateAY (); }
	unsigned GetTSFMModels (void) const	{ return m_nTSFMModels; }
	void SetTSFM (boolean bOn);		// el del modelo de ahora
	boolean GetTSFM (void) const		{ return (m_nTSFMModels >> m_Model) & 1; }
	boolean HasTSFM (void) const		{ return m_bTSFM; }
	CTurboSoundFM *GetTSFMChips (void)	{ return &m_FM; }

	// Pentagon 1024: el reloj CMOS (ver cmos.h)
	// Relojes CMOS: el del Pentagon 1024 (0) y el de la SMUC del Scorpion (1)
	boolean HasCMOS (void) const		{ return ModelHas (m_Model, MODEL_P1024) || IsSMUCActive (); }
	CCMOS *GetCMOS (unsigned nChip = 0)	{ return nChip == 0 ? &m_CMOS : m_SMUC.GetCMOS (); }
	// Scorpion: la SMUC (smuc=): disco duro IDE (el de la tarjeta), reloj y
	// EEPROM, en los puertos de DOS (con TR-DOS puesto)
	void SetSMUC (boolean bOn)		{ m_bSMUCWanted = bOn; }
	boolean GetSMUC (void) const		{ return m_bSMUCWanted; }
	boolean IsSMUCActive (void) const	{ return m_bSMUCWanted && ModelHas (m_Model, MODEL_SCORPION); }
	CSMUC *GetSMUCDevice (void)		{ return &m_SMUC; }
	// General Sound (gs=): la RAM en KB (0, 128, 512, 1024 o 2048) y su ROM
	void SetGeneralSound (unsigned nRAMKB)	{ m_GS.Configure (GS_AVAILABLE ? nRAMKB : 0); }
	unsigned GetGeneralSound (void) const	{ return m_GS.GetRAMKB (); }
	void SetGeneralSoundROM (const u8 *pROM) { m_GS.SetROM (pROM); }
	boolean IsGeneralSoundActive (void) const { return m_GS.IsEnabled () && m_bPeripherals; }
	CGeneralSound *GetGeneralSound (void)	{ return &m_GS; }

	// Casete (tapedeck.h)
	void SetTapeMode (TTapeMode Mode)	{ m_Deck.SetMode (Mode); }
	TTapeMode GetTapeMode (void) const	{ return m_Deck.GetMode (); }
	void UseTape (void)			// (al volver de otra máquina: su reloj)
		{ m_pTape->Stop (); m_pTape->SetMachine (m_pTiming->nClockFreq, m_pTiming->CodeModel == CodeModel48K); m_Deck.Inserted (); }
	void TapePlay (void)			{ m_Deck.Play (GetAbsoluteTstates ()); }
	void TapeStop (void)			{ m_Deck.Stop (); }
	void TapeInserted (void)		{ m_Deck.Inserted (); }	// tras insertar o rebobinar: arma el autoarranque
	// TRUE si se está cargando una cinta en modo acelerado (no sincronizar)
	boolean IsTapeAccelerating (void) const	{ return m_Deck.IsAccelerating (); }
	// Aceleración de cargadores como en Fuse (solo en carga rápida e instantánea)
	void SetLoaderAcceleration (boolean bOn)	{ m_Deck.SetLoaderAcceleration (bOn); }
	boolean GetLoaderAcceleration (void) const	{ return m_Deck.GetLoaderAcceleration (); }
	// diskaccel=1: emulación acelerada mientras se usa la disquetera
	void SetDiskAcceleration (boolean bOn)	{ m_bDiskAccel = bOn; }
	boolean GetDiskAcceleration (void) const	{ return m_bDiskAccel; }
	boolean IsDiskAccelerating (void) const;
	// TK90X con el diodo D1 de los vendidos en Brasil: bit 7 del puerto 254 a 0
	void SetTKDiode (boolean bOn)		{ m_bTKDiode = bOn; }

	// TK90X/TK95: ULA Ferranti (tiempos del 48K) o de Microdigital a 50/60 Hz;
	// se aplica al elegir el modelo (SetModel)
	void SetTKULA (TTKULA ULA)		{ m_nTKULA = ULA; }
	TTKULA GetTKULA (void) const		{ return m_nTKULA; }
	boolean IsTKMicrodigital (void) const	{ return m_bTKMicro; }

	// Multiface (MF1 en 48K, MF128 en 128K, MF3 en +2A). Las ROMs (8 KB) se
	// cargan desde la SD; sin ROM no hay Multiface para ese modelo.
	void SetMultifaceROM (TCodeModel CodeModel, const u8 *pROM)	{ m_MF.SetROM (CodeModel, pROM); }
	void SetMultifaceEnabled (boolean bEnabled)	{ m_MF.SetEnabled (bEnabled); }
	boolean IsMultifaceAvailable (void) const;
	// ¿Atiende alguien la NMI? (el Multiface, la divMMC o la Spectranet).
	// Sin ninguno, la NMI sola resetea el 48K (la ROM salta a 0) o no hace
	// nada (128K): F5 abre entonces el navegador.
	boolean IsNMIAttended (void) const
		{ return IsMultifaceAvailable () || m_Div.IsActive () || m_Snet.IsEnabled () || IsMagic (); }
	boolean IsMultifacePaged (void) const		{ return m_MF.IsPaged (); }

	// Interface 2: cartucho ROM de 16 KB que sustituye a la ROM del Spectrum
	// (16K/48K, 128K y +2; el +2A no lo admite). Incluye reset.
	boolean InsertCartridge (const u8 *pROM, unsigned nSize);
	void EjectCartridge (void);
	// un cartucho: el del Interface 2 o un .DCK (EjectCartridge quita el que haya)
	// (el «Cartucho Spectrum» integrado no cuenta: no se quita con F11)
	boolean IsCartridgeInserted (void) const	{ return m_IF2.IsInserted () || IsDockInserted (); }
	boolean IsIF2CartridgeInserted (void) const	{ return m_IF2.IsInserted (); }
	// TC2068/TS2068: cartucho .DCK (ver timexdock.h)
	const char *InsertDock (const u8 *pData, unsigned nSize);

	// Una pantalla .SCR en la memoria de vídeo, como Fuse: 6912 bytes (la
	// normal), 12288 (color extendido de los Timex: el dibujo en 0x4000 y los
	// atributos en 0x6000) y 12289 (512 de los Timex: las columnas pares en
	// 0x4000, las impares en 0x6000 y el byte del puerto FF con el color).
	// Los Timex pasan al modo de la pantalla; en los demás, la de color
	// extendido sale en blanco y negro y la de 512 reducida a 256. Devuelve
	// 0 o un aviso (N_); *pError si el tamaño no es de ninguna
	const char *LoadScreen (const u8 *pData, unsigned nSize, boolean *pError);
	void EjectDock (void);
	boolean IsDockInserted (void) const		{ return m_Dock.IsInserted () && !m_bBuiltInDock; }
	// ¿Hay algo en la ranura (también el «Cartucho Spectrum»)? (F8: SZX)
	boolean HasDockContents (void) const		{ return m_Dock.IsInserted (); }

	// «Cartucho Spectrum» del TC2068/TS2068 (spectrumcart=): el de TMX, la
	// ROM del TC2048 como cartucho HOME. Está puesto siempre que no haya otro
	// cartucho (al quitar el otro con F11, vuelve); al cambiarlo, reset
	void SetSpectrumCartridge (boolean bOn);
	boolean IsSpectrumCartridge (void) const	{ return m_bSpectrumCart; }
	boolean IsSpectrumCartridgeIn (void) const	{ return m_bBuiltInDock; }
	// ¿Se pueden usar los periféricos del Spectrum? (no con la ROM del 2068)
	boolean ArePeripheralsAllowed (void) const	{ return m_bPeripherals; }

	// Disquetera del +3 (solo con el modelo +3)
	CPlus3Disk *GetDisk (void)		{ return m_pDisk; }
	boolean HasDiskDrive (void) const	{ return ModelHas (m_Model, MODEL_DISK); }

	// Beta 128 con TR-DOS (solo en el Pentagon; ver beta128.h). Sin la ROM
	// de TR-DOS (roms/trdos.rom) no hay Beta 128.
	void SetBeta128ROM (const u8 *pROM)	{ m_Beta.SetROM (pROM); UpdateBeta128 (); }
	boolean HasBeta128ROM (void) const	{ return m_Beta.HasROM (); }
	// La ROM de servicio Gluk (roms/gluk.rom) y si los Pentagon 512 y 1024
	// arrancan con ella (gluk=1, la opción del modelo «Arranque»)
	void SetGlukROM (const u8 *pROM)	{ m_Beta.SetServiceROM (pROM); UpdateBeta128 (); }
	boolean HasGlukROM (void) const		{ return m_Beta.HasServiceROM (); }
	void SetGluk (boolean bOn)		{ m_bGluk = bOn; UpdateBeta128 (); }
	boolean GetGluk (void) const		{ return m_bGluk; }
	boolean IsGlukActive (void) const	{ return m_Beta.IsServiceActive (); }
	boolean HasBeta128 (void) const		{ return m_Beta.IsConnected (); }
	// Beta 128 en los 48K y 128K (beta128=, de cada modelo como turbosound=,
	// con ModelCanBeta); el Pentagon lo lleva siempre
	void SetBeta128Models (unsigned nMask)	{ m_nBetaModels = nMask; UpdateBeta128 (); }
	unsigned GetBeta128Models (void) const	{ return m_nBetaModels; }
	void SetBeta128 (boolean bOn);		// el del modelo de ahora
	boolean IsTRDOSPaged (void) const	{ return m_Beta.IsPaged (); }
	// Pentagon: la modificación «puerto #FF» (registro de atributos; pentff=).
	// Sin ella, como el de fábrica, el puerto FF da FF.
	void SetPentagonPortFF (boolean bOn)	{ m_bPentagonPortFF = bOn; }
	boolean GetPentagonPortFF (void) const	{ return m_bPentagonPortFF; }
	// Pentagon y Scorpion: el Covox (un DAC de 8 bits en el puerto FB, como
	// en Fuse, o en el DD en el Scorpion, como ZEsarUX)
	void SetCovox (boolean bOn)		{ m_bCovox = bOn; if (!bOn) { m_nCovoxValue = 128; m_Audio.SetCovox (128); } }
	boolean GetCovox (void) const		{ return m_bCovox; }
	// Soundrive 1.05 (soundrive=, opción de cada modelo: la máscara de
	// ModelMaskFromList, de los de ModelCanSoundrive): cuatro DAC de 8 bits,
	// A y B a la izquierda, C y D a la derecha. Modo (sdmode=) 1: puertos 0F,
	// 1F, 4F y 5F (se miran A0 = 1, A5 = 0, A4 el canal y A6 el lado); 2: F1,
	// F3, F9 y FB (A0 = 1, A2 = 0, A1 el canal y A3 el lado). Solo escritura
	void SetSoundriveModels (unsigned nMask);
	unsigned GetSoundriveModels (void) const	{ return m_nSoundriveModels; }
	void SetSoundriveMode (unsigned nMode)		{ m_nSoundriveMode = nMode == 2 ? 2 : 1; }
	unsigned GetSoundriveMode (void) const		{ return m_nSoundriveMode; }
	boolean IsSoundriveOn (void) const		{ return (m_nSoundriveModels >> m_Model) & 1; }
	// SpecDrum de Cheetah (specdrum=, opción de cada modelo, de los de
	// ModelCanSpecDrum): un DAC de 8 bits (un ZN428) en el puerto DF (solo la
	// parte baja, como Fuse), solo de escritura; suena a los dos lados
	void SetSpecDrumModels (unsigned nMask);
	unsigned GetSpecDrumModels (void) const		{ return m_nSpecDrumModels; }
	boolean IsSpecDrumOn (void) const		{ return (m_nSpecDrumModels >> m_Model) & 1; }
	// MIDI Out del 128K (midiout.h; en los modelos de ModelCanMIDI): con él,
	// los cambios del bit 2 del puerto A del AY se pasan a bytes, que el
	// kernel recoge con ReadMIDI y manda por USB o por el puerto serie
	void SetMIDIOut (boolean bOn)		{ m_bMIDIOut = bOn; m_MIDI.Reset (); }
	boolean GetMIDIOut (void) const		{ return m_bMIDIOut; }
	unsigned ReadMIDI (u8 *pBuffer, unsigned nMax)	{ return m_MIDI.Read (pBuffer, nMax); }
	// Pentagon 1024: el turbo a 7 MHz (el interruptor de la placa, pentturbo=;
	// con él, el bit 4 del EFF7 a 0 lo pone en marcha)
	void SetPentagonTurbo (boolean bOn)	{ m_bTurboSwitch = bOn; UpdateCPUTurbo (); }
	boolean GetPentagonTurbo (void) const	{ return m_bTurboSwitch; }
	boolean IsCPUTurbo (void) const		{ return m_bCPUTurbo; }
	// Scorpion ZS-256 Turbo+ (scorpturbo=): leer el 7FFD pone 7 MHz y leer
	// el 1FFD, 3,5 MHz; el registro 14 del AY lee la paginación
	void SetScorpionTurbo (boolean bOn)	{ m_bScorpionTurbo = bOn; UpdateCPUTurbo (); }
	boolean GetScorpionTurbo (void) const	{ return m_bScorpionTurbo; }
	boolean IsScorpionTurbo (void) const	{ return m_bScorpionTurbo && ModelHas (m_Model, MODEL_SCORPION); }
	// TK90X y TK95 con la TKMEM-128 (tkmem=; ver CMemory::SetTKMEM): el
	// puerto 7FFD con A15 = 0, A1 = 0 y A0 = 1, solo de escritura. Con un TK
	// puesto, cambiarla hace un reset
	void SetTKMEM (boolean bOn);
	boolean GetTKMEM (void) const		{ return m_bTKMEMWanted; }
	// y la pantalla sombra con ella (tkshadow=; el bit 3 del 7FFD, como en
	// el 128K: no lo hace la placa real, es para juegos como La abadía del
	// crimen). Sin reset
	void SetTKShadow (boolean bOn);
	boolean GetTKShadow (void) const	{ return m_bTKShadow; }
	boolean IsTKMEMActive (void) const	{ return m_Mem.IsTKMEM (); }
	// Scorpion con la ProfROM (scorpprof=, roms/profrom.rom de 256 KB): cuatro
	// juegos de las cuatro ROMs de 16 KB; con el monitor puesto, leer de
	// 0x0100, 0x0104, 0x0108 o 0x010C cambia de juego (ver ProfROMSwitch)
	void SetProfROM (const u8 *pROM);	// (la copia; 0 la quita)
	boolean HasProfROM (void) const		{ return m_pProfROM != 0; }
	void SetScorpionProfROM (boolean bOn);	// (con el Scorpion puesto, reset)
	boolean GetScorpionProfROM (void) const	{ return m_bProfWanted; }
	boolean IsProfROMActive (void) const
		{ return m_bProfWanted && m_pProfROM != 0 && ModelHas (m_Model, MODEL_SCORPION); }
	unsigned GetProfROMBank (void) const	{ return m_nProfBank; }
	CBeta128 *GetBeta128 (void)		{ return &m_Beta; }
	boolean IsBetaInUse (void) const
		{ return m_Beta.RecentlyUsed (GetAbsoluteTstates (), m_pTiming->nClockFreq); }
	// Reset que entra en TR-DOS (como al abrir un .TRD en Fuse): ROM del
	// BASIC de 48K y TR-DOS paginado desde 0x0000; arranca el «boot» del disco
	void ResetToTRDOS (void);

	// divMMC con esxDOS (ver divmmc.h). La tarjeta es la misma que la de la
	// ZXMMC. En el +3e solo se ponen los puertos (sin ROM ni paginación), como
	// en el ZX-Uno, para los programas que hablan directamente con la tarjeta.
	void SetDivMMCROM (const u8 *pROM)	{ m_Div.SetROM (pROM); UpdateDivActive (); }
	// esxDOS para el TC2068 (roms/esxmmc2068.bin): con la ROM del 2068, la
	// divMMC funciona con ella (los demás periféricos, no)
	void SetDivMMCTimexROM (const u8 *pROM)	{ m_Div.SetTimexROM (pROM); UpdateDivActive (); }
	boolean IsDivMMCTimex (void) const	{ return m_Div.IsActive () && m_Div.IsTimexROM (); }
	void SetDivMMCEnabled (boolean bOn)	{ m_Div.SetEnabled (bOn); UpdateDivActive (); }
	// divIDE (divmmc=divide) en lugar de la divMMC: la misma paginación, con
	// 32 KB de RAM y el disco por IDE (la ROM, la esxDOS para divIDE)
	void SetDivIDE (boolean bIDE)		{ m_Div.SetIDE (bIDE); }
	boolean IsDivIDE (void) const		{ return m_Div.IsIDE (); }
	boolean IsDivMMCActive (void) const	{ return m_Div.IsEnabled () && m_Div.HasROM () && !HasZXMMC (); }
	boolean IsDivMMCEnabled (void) const	{ return m_Div.IsEnabled (); }	// (en el +3e no se usa)
	boolean HasDivMMCPorts (void) const
		{ return (IsDivMMCActive () && (m_bPeripherals || (m_Div.IsTimexROM () && m_Div.HasTimexROM ()))) || HasZXMMC (); }

	// Reloj para esxDOS (RTC.SYS de ZXMetalCircle): ver divmmc.h
	void SetRTC (u16 nDate, u16 nTime)	{ m_Div.SetRTC (nDate, nTime); }

	// Spectranet (tarjeta de red): ver spectranet.h
	CSpectranet *GetSpectranet (void)	{ return &m_Snet; }
	void SetSpectranetEnabled (boolean bOn);
	boolean IsSpectranetEnabled (void) const	{ return m_bSnetWanted; }	// (lo elegido)

	// ZXMMC (tarjeta SD del +3e): puertos 0x1F (CS) y 0x3F (datos SPI)
	CSDCard *GetSDCard (void)		{ return &m_SDCard; }
	boolean HasZXMMC (void) const		{ return ModelHas (m_Model, MODEL_ZXMMC); }

	// ROMs cargadas de la SD (16 KB por banco: 1 en 16K/48K, 2 en 128K/+2,
	// 4 en +2A/+3/+3e). Solo el 48K y el 128K tienen ROM incluida; un modelo
	// sin ROM no está disponible y SetModel () usa el 128K en su lugar.
	void SetModelROM (TModel Model, const u8 *pROM);
	boolean IsModelAvailable (TModel Model) const;
	TModel TakeFallback (void)	{ TModel M = m_FallbackFrom; m_FallbackFrom = ModelCount; return M; }

	// ROM del Interface 1 (8 KB): sin ella no se puede conectar
	void SetIF1ROM (const u8 *pROM)		{ m_IF1ROM.SetROM (pROM); }
	CInterface1 *GetIF1 (void)		{ return &m_IF1; }
	boolean HasIF1ROM (void) const	{ return m_IF1ROM.HasROM (); }

	// Interface 1 con microdrives (no en el +2A)
	void SetIF1Connected (boolean bConnected);
	boolean IsIF1Connected (void) const	{ return m_IF1ROM.IsConnected (); }
	CInterface1 *GetInterface1 (void)	{ return &m_IF1; }
	// Lectura de la memoria tal como la ve ahora la CPU (sin contención; pruebas)
	u8 ReadMemory (u16 nAddress) const override	{ return m_Mem.Read (nAddress); }
	// Escritura en la memoria tal como la ve ahora la CPU (la ROM no se escribe)
	void WriteMemory (u16 nAddress, u8 nValue) override	{ m_Mem.Write (nAddress, nValue); }
	// Una página de RAM (0-7) directamente, esté paginada o no (pokes del 128K)
	u8 ReadRAM (unsigned nBank, u16 nOffset) const	{ return m_Mem.Bank (nBank & 7)[nOffset & 0x3FFF]; }
	void WriteRAM (unsigned nBank, u16 nOffset, u8 nValue)	{ m_Mem.Bank (nBank & 7)[nOffset & 0x3FFF] = nValue; }
	// Los reset que lleva: con uno, los pokes aplicados se pierden
	unsigned GetResetCount (void) const override	{ return m_nResetCount; }

	// Ampliación de memoria LEC: 16 páginas de 32 KB que sustituyen a los 32 KB
	// bajos (0x0000-0x7FFF). Necesaria para el CP/M de LEC. En los 128K (128,
	// +2, +2A, +3, +3e) funciona en modo 48K: con la paginación bloqueada y la
	// ROM del BASIC de 48K (opción "48 BASIC" o USR 0).
	boolean SetLECConnected (boolean bConnected);
	boolean IsLECConnected (void) const	{ return m_LEC.IsConnected (); }
	boolean IsLECPaged (void) const		{ return m_LEC.IsPaged (); }
	// La LEC se ha paginado desde el último reset (el CP/M está en marcha; en
	// el prompt la LEC puede estar despaginada mientras el BIOS lee el teclado)
	boolean IsLECInUse (void) const		{ return m_LEC.IsUsed (); }

	// Teclado Issue 2 (16K/48K antiguos): el bit EAR leído depende también del bit MIC
	void SetIssue2 (boolean bIssue2)	{ m_bIssue2 = bIssue2; }
	boolean IsIssue2 (void) const		{ return m_bIssue2; }

	// ULAplus (64 colores, puertos 0xBF3B/0xFF3B)
	// ULAplus (ulaplus=): no en los Timex, que llevan otro chip
	void SetULAplusEnabled (boolean bEnabled)
		{ m_bULAplusWanted = bEnabled; m_ULA.SetULAplusEnabled (bEnabled && !m_bTimex && !ModelHas (m_Model, MODEL_SPEC256)); }
	// SCLD de los Timex: puerto FF (modo de vídeo, INT, DOCK/EXROM) y F4 (HSR)
	u8 GetSCLDPortFF (void) const		{ return m_nSCLD; }
	// Timex: los puertos FF y F4 del SCLD (snapshots; nada en los demás)
	void SetSCLD (u8 nFF, u8 nF4)
	{
		if (m_bTimex)
		{
			m_nSCLD = nFF;
			m_nHSR = nF4;
			m_ULA.SetTimexMode (nFF);
			if (m_bTimexDock)
			{
				UpdateTimexPaging ();
			}
		}
	}
	u8 GetSCLDPortF4 (void) const		{ return m_nHSR; }
	// Efecto nieve del 16K, 48K, 128K y +2 (snow=1): si I apunta a memoria
	// lenta, el refresco de la memoria choca con la lectura de la pantalla de
	// la ULA
	void SetSnowEnabled (boolean bEnabled)	{ m_bSnowEnabled = bEnabled; UpdateSnow (); }
	// La INT de los 128K y del +2 gris (ulatiming=): en unas máquinas llega
	// con el primer T del cuadro (tiempos «tempranos») y en otras, 1 T antes
	// («tardíos»: todo lo de la ULA parece ir 1 T más tarde). Automático: el +2,
	// tardío, como todos los que se han medido, y el 128K, temprano
	void SetINTTiming (TINTTiming Timing)	{ m_INTTiming = Timing; UpdateINTTiming (); }
	boolean HasLateINT (void) const		{ return m_nINTAdvance != 0; }
	// negro puro (#000000) también en la paleta del 16K/48K (pureblack=1)
	void SetPureBlack (boolean bPureBlack)	{ m_ULA.SetPureBlack (bPureBlack); }
	boolean IsPureBlack (void) const	{ return m_ULA.IsPureBlack (); }
	// «Error de brillo» del Inves (aproximado; solo se ve en el Inves)
	void SetInvesBrightError (boolean bOn)	{ m_bInvesBright = bOn; m_ULA.SetBrightError (bOn && m_bInves); }
	boolean IsInvesBrightError (void) const	{ return m_bInvesBright; }
	TPixel GetStdColor (unsigned nIndex) const	{ return m_ULA.GetStdColor (nIndex); }
	boolean IsULAplusActive (void) const		{ return m_ULA.IsULAplusActive (); }
	// el programa usa la ULAplus desde el último reset: modo de 64 colores
	// activo o una paleta cargada (aunque ahora tenga el modo apagado)
	boolean IsULAplusInUse (void) const	{ return m_ULA.IsULAplusInUse (); }

	// Grabación por pulsos de la salida MIC (cualquier rutina de grabación,
	// incluidas las turbo). Durante la grabación no se usa el trap de SAVE.
	// Formato de los datos: RLE de CSW, 1 muestra = 16 t-states.
	// Entrada EAR externa (casete real por GPIO o tarjeta de sonido USB)
	void SetEarInput (CEarInput *pEarInput)	{ m_Deck.SetEarInput (pEarInput); m_Audio.SetEarInput (pEarInput); }
	boolean IsEarInputActive (void) const	{ return m_Deck.IsEarInputActive (); }

	// bEarInput: graba la entrada EAR externa en lugar de la salida MIC
	boolean StartRecording (boolean bEarInput = FALSE)
		{ return m_Deck.StartRecording (bEarInput, GetAbsoluteTstates ()); }
	boolean IsRecordingEarInput (void) const	{ return m_Deck.IsRecordingEarInput (); }
	void StopRecording (void)		{ m_Deck.StopRecording (GetAbsoluteTstates ()); }
	boolean IsRecording (void) const	{ return m_Deck.IsRecording (); }
	// muestras de 16 t-states del reloj del modelo (tiempo real, como una cinta)
	const u8 *GetRecording (unsigned *pLength, unsigned *pPulses, unsigned *pSampleRate) const
		{ return m_Deck.GetRecording (pLength, pPulses, pSampleRate, m_pTiming->nClockFreq); }
	void FreeRecording (void)		{ m_Deck.FreeRecording (); }

	// Grabación con SAVE (0 = desactivada: la ROM graba "al aire")
	void SetSaveHandler (CTapeSaveHandler *pHandler)	{ m_Deck.SetSaveHandler (pHandler); }

	// Juego de caracteres de la ROM del 48K (96 caracteres x 8 bytes)
	const u8 *GetROMFont (void) const;

public:
	// Z80operations
	uint8_t fetchOpcode (uint16_t address) override;
	uint8_t peek8 (uint16_t address) override;
	void poke8 (uint16_t address, uint8_t value) override;
	uint16_t peek16 (uint16_t address) override;
	void poke16 (uint16_t address, RegisterPair word) override;
	uint8_t inPort (uint16_t port) override;
	void outPort (uint16_t port, uint8_t value) override;
	// lo de verdad (los de arriba avisan a las vigilancias)
	uint8_t FetchOpcode (uint16_t address);
	uint8_t Peek8 (uint16_t address);
	uint16_t Peek16 (uint16_t address);
	uint8_t InPort (uint16_t port);
	void OutPort (uint16_t port, uint8_t value);
	void addressOnBus (uint16_t address, int32_t wstates) override;
	void interruptHandlingTime (int32_t wstates) override;
	bool isActiveINT (void) override;
	uint8_t breakpoint (uint16_t address, uint8_t opcode) override;
	void execDone (void) override;

	// Spec256, los planos: 0 la ROM del 48K (en el 128K, la 1), 1 la 0 del 128K, y
	// los 8 bancos de RAM, de 16K cada uno
#define SPEC256_REGION_ROM1	0
#define SPEC256_REGION_ROM0	1
#define SPEC256_REGION_BANK0	2
#define SPEC256_REGIONS		10
	// Spec256: los 8 carriles detrás del Z80, con los planos de la memoria
	// (los de las ROM, de solo lectura) copia de ella (bench=2). Con FALSE,
	// fuera
	boolean AttachSpec256 (boolean bOn);
	boolean IsSpec256Attached (void) const	{ return m_pSpec256 != 0; }

	// Un juego de Spec256 (spec256file.h): pasa al modelo Spec256 (o al
	// Spec256 128K) y lo arranca con sus colores. 0 si va bien; si no, el
	// error (sin memoria). Un reset u otro modelo lo quitan (queda el 48K con
	// AY, o el 128K)
	const char *LoadSpec256 (const TSpec256Game *pGame);
	// F8: el juego como está ahora, en un .256 (SPEC256_256_SIZE bytes)
	boolean SaveSpec256 (uint8_t *pOut);
	boolean IsSpec256Game (void) const	{ return m_pSpec256Video != 0; }
	unsigned GetSpec256Background (void) const	{ return m_nSpec256BG; }
	// Los planos de una dirección (0 sin el motor), para las pruebas y el depurador
	uint64_t GetSpec256Planes (uint16_t nAddress) const	{ return m_pSpec256 != 0 ? m_pSpec256->Peek (nAddress) : 0; }
	// Los de un banco de RAM (0-7)
	uint64_t GetSpec256BankPlanes (unsigned nBank, uint16_t nOffset) const
		{ return m_pSpec256 != 0 && nBank < 8 ? m_pSpec256Planes[(SPEC256_REGION_BANK0 + nBank) * 0x4000 + (nOffset & 0x3FFF)] : 0; }
	// «Colores»: los del juego (FALSE) o los originales (TRUE)
	void SetSpec256Original (boolean bOriginal)	{ m_bSpec256Original = bOriginal; }
	boolean IsSpec256Original (void) const	{ return m_bSpec256Original; }
	// «Mezcla de atributos»: según el juego (TRUE) o ninguna
	void SetSpec256Mix (boolean bMix);
	boolean IsSpec256Mix (void) const	{ return m_bSpec256Mix; }

private:
	typedef CSpec256Engine<TSpec256Swar> CSpec256;
	CSpec256 *m_pSpec256;
	u64 *m_pSpec256Planes;
	void Spec256MapSlots (void);		// los de lo paginado, en el motor
	TSpec256Game *m_pSpec256Game;		// lo del juego (para F8)
	boolean m_bSpec256Begin;		// la siguiente execute empieza instrucción
	boolean m_bSpec256Halted;		// esta execute es una espera de la HALT
	CSpec256Video *m_pSpec256Video;		// con un juego cargado
	boolean m_bSpec256Original;
	boolean m_bSpec256Mix;
	boolean m_bSpec256Issue2;		// el juego quiere el puerto FE como un Issue 2
	unsigned m_nSpec256Master;		// códigos cambiados para el maestro (RUL1)
	TSpec256MasterRule m_Spec256Master[SPEC256_MAX_MASTER];
	unsigned m_nSpec256BGRules;		// las reglas que eligen el fondo (BGX1)
	TSpec256BGRule *m_pSpec256BGRules;
	uint8_t m_nSpec256BGDefault;
	unsigned m_nSpec256BG;			// el fondo de ahora
	TSpec256Master Spec256State (void) const;
	static uint8_t Spec256Read (uint16_t nAddress, void *pParam);
	static uint8_t Spec256ReadPhys (uint32_t nPhys, void *pParam);

private:
	void UpdatePaging (void);
	void InsertBuiltInDock (void);
	void DockChanged (void);
	void UpdateTimexPaging (void);
	u8 TimexAYRead (u16 port);
	void Snow (const u8 *pPage)	// en cada M1, si I apunta a memoria lenta
		{ m_ULA.Snow (pPage, m_nTstates, m_CPU.getRegR ()); }
	void UpdateSnow (void)
	{
		m_bSnow = m_bSnowEnabled && (IsSinclair48K (m_Model) || m_Model == Model16K);
		m_bSnow128 = m_bSnowEnabled && (m_Model == Model128K || m_Model == ModelPlus2
						 || m_Model == Model128KEs);
	}
	void UpdateINTTiming (void)
	{
		m_nINTAdvance =    ModelHas (m_Model, MODEL_INTTIMING)
				&& (   m_INTTiming == INTTimingLate
				    || (m_INTTiming == INTTimingAuto && m_Model == ModelPlus2)) ? 1 : 0;
	}

	void PreIO (uint16_t nPort);
	void PostIO (uint16_t nPort);

	inline void Contend (uint16_t nAddress, int nTstates);
	// Scorpion con el Turbo+ a 7 MHz: las esperas de su lógica (SC15.1)
	enum TScorpCycle { ScorpM1RAM, ScorpData, ScorpIO };
	void ScorpionTurboWait (TScorpCycle Cycle);
	boolean ScorpionPaper (unsigned nTick) const;
	// los ciclos de la CPU: con el turbo del Pentagon 1024, a 7 MHz cada uno
	// es medio t-state del cuadro (que sigue a 3,5 MHz)
	inline void AddCPU (int nCycles)
	{
		if (m_bCPUTurbo)
		{
			m_nHalfT += nCycles;
			m_nTstates += m_nHalfT >> 1;
			m_nHalfT &= 1;
		}
		else
		{
			m_nTstates += nCycles;
		}
	}
	void UpdateCPUTurbo (void);
	inline void WriteByte (uint16_t nAddress, uint8_t nValue);
	u8 Plus3FloatingBus (void);
	unsigned TKIOContention (u16 nPort) const;
	void NoteBus (u8 nValue)	{ m_nBusTstates = GetAbsoluteTstates (); m_nBusValue = nValue; m_bBusValid = TRUE; }
	inline boolean IsScreenWrite (uint16_t nAddress) const;

	void PageMultiface (void);
	void UnpageMultiface (void);
	u64 GetAbsoluteTstates (void) const	{ return m_nFrameStart + (u64) m_nTstates; }
	static void TapeWriteByte (void *pParam, u16 nAddress, u8 nValue);

private:
	CZXKeyboard *m_pKeyboard;
	CTape *m_pTape;
	friend class Z80Core<CSpectrum>;
	Z80Core<CSpectrum> m_CPU;
	CDebugControl *m_pDebug;	// el depurador (SetDebug)
	CDebugControl *m_pWatch;	// el mismo, si hay vigilancias (SetWatch)
	boolean m_bFrameOpen;		// RunFrame paró a medias (el depurador)
	unsigned m_nFrameCount;		// cuadros desde el reset (GetFrameCount)
	CAY8912 m_AY;
	CAudioMixer m_Audio;
	CULA m_ULA;			// imagen, borde, colores y contención
	CTimexDock m_Dock;		// TC2068/TS2068: el cartucho .DCK (antes de m_Mem)
	CMemory m_Mem;			// RAM, ROMs y paginación
	CInterface2 m_IF2;		// periféricos que tapan la memoria (después de m_Mem)
	CLEC m_LEC;
	CMultiface m_MF;

	TModel m_Model;
	const TMachineTiming *m_pTiming;

	int m_nTstates;			// t-states del cuadro actual
	u64 m_nFrameStart;		// t-states absolutos al comienzo del cuadro
	boolean m_bPlus3Bus;		// +2A/+3: se apuntan los accesos a 0x4000-0x5FFF
	boolean m_bBusValid;
	u64 m_nBusTstates;		// último acceso de la CPU a 0x4000-0x5FFF
	u8 m_nBusValue;

	u8 m_nPortFE;
	unsigned m_nResetCount;
	boolean m_bEarOut;
	boolean m_bIssue2;

	// ulatiming= (128K y +2): los T que se adelanta la INT, 0 o 1
	TINTTiming m_INTTiming;
	int m_nINTAdvance;

	// efecto nieve (lo pinta la ULA; aquí, si el modelo lo tiene)
	boolean m_bSnowEnabled;		// snow=1
	boolean m_bSnow;		// y el modelo la tiene: 16K y 48K...
	boolean m_bSnow128;		// ... o 128K y +2 (no los +2A/+3 ni los clónicos)

	// Disquetera del +3
	CPlus3Disk *m_pDisk;

	boolean m_bPentagonPortFF;
	boolean m_bCovox;
	u8 m_nCovoxValue;
	unsigned m_nSoundriveModels;	// Soundrive (soundrive=)
	unsigned m_nSoundriveMode;	// 1 o 2 (sdmode=)
	u8 m_SoundriveValue[4];		// sus cuatro DAC
	unsigned m_nSpecDrumModels;	// SpecDrum (specdrum=)
	boolean m_bMIDIOut;		// MIDI Out (midi=)
	CMIDIOut m_MIDI;
	u8 m_nSpecDrumValue;
	boolean m_bTurboSwitch;		// Pentagon 1024: el turbo permitido (pentturbo=)
	boolean m_bCPUTurbo;		// la CPU a 7 MHz ahora
	boolean m_bScorpionTurbo;	// Scorpion: con el Turbo+ (scorpturbo=)
	boolean m_bEvenM1;
	boolean m_bTKShadow;		// la pantalla sombra con la TKMEM (tkshadow=)
	boolean m_bTKMEMWanted;		// la TKMEM-128 en los TK (tkmem=)		// Scorpion: los M1 de la RAM, en t-state par
	boolean m_bScorpionFast;	// y con los 7 MHz elegidos (lectura del 7FFD)
	u8 *m_pProfROM;			// la ProfROM (256 KB) o 0
	boolean m_bProfWanted;		// scorpprof=
	unsigned m_nProfBank;		// el juego de ROMs de la ProfROM (0-3)
	void ApplyScorpionROM (void);
	void ProfROMSwitch (u16 nAddress);
	int m_nHalfT;

	// AY: el del modelo o el de la interfaz (ay48=)
	boolean m_bAYInterface;
	boolean m_bAY;
	void UpdateAY (boolean bForce = FALSE);

	// TurboSound: el segundo AY (m_pAY2 = &m_AY2 si está puesto) y el chip
	// elegido (0 o 1)
	CAY8912 m_AY2;
	CAY8912 *m_pAY2;
	unsigned m_nTurboSoundModels;
	unsigned m_nAYChip;
	CTurboSoundFM m_FM;
	CCMOS m_CMOS;
	unsigned m_nTSFMModels;
	boolean m_bTSFM;		// puesta (con la TurboSound)
	boolean m_bFMStatus;		// 0xFFFD da el estado del FM (bit 1 a 0)
	CAY8912 &SelectedAY (void)		{ return m_nAYChip != 0 ? m_AY2 : m_AY; }

	// Beta 128 del Pentagon
	CBeta128 m_Beta;
	unsigned m_nBetaModels;
	boolean Is48BASIC (void) const;
	void UpdateBeta128 (void);
	boolean m_bGluk;

	// con la ROM del 2068 (sin los periféricos del Spectrum), la divMMC va con
	// la esxDOS del TC2068, si está
	void UpdateDivActive (void)
	{
		boolean bTimex = !m_bPeripherals && m_bTimexDock;
		m_Div.UseTimexROM (bTimex);
		m_Div.SetActive (IsDivMMCActive () && (m_bPeripherals || (bTimex && m_Div.HasTimexROM ())));
	}

	boolean m_bNMIPending;
	boolean m_bMagicPending;	// Scorpion: MAGIC pulsado, espera a leer de la RAM

	// Spectranet
	CSpectranet m_Snet;

	// tarjeta SD, con sus dos interfaces
	CSDCard m_SDCard;
	CDivMMC m_Div;
	CZXMMC m_ZXMMC;
	CSMUC m_SMUC;			// Scorpion: SMUC (smuc=), con el disco de la tarjeta
	CGeneralSound m_GS;		// General Sound (gs=), en cualquier modelo
	boolean m_bSMUCWanted;

	// casete (después de m_CPU, m_Mem y m_Div)
	CTapeDeck m_Deck;

	const u8 *m_pModelROM[ModelCount];
	TModel m_FallbackFrom;		// modelo pedido sin ROM (ModelCount = ninguno)

	// Interface 1
	boolean IF1Active (void) const
		{ return m_IF1ROM.IsConnected () && m_pTiming->CodeModel != CodeModelPlus3 && m_bPeripherals; }
	CInterface1 m_IF1;		// microdrives, red y RS232
	CInterface1ROM m_IF1ROM;	// su ROM y cuándo se ve (pagers.h)

	// disco acelerado y TK
	boolean m_bDiskAccel;
	boolean m_bTKDiode;
	TTKULA m_nTKULA;
	boolean m_bTKMicro;		// TK con ULA de Microdigital (tiempos propios)
	boolean m_bInves;		// Inves Spectrum+ (TAHC10, ver MODEL_INVES)
	boolean m_bInvesBright;		// su «Error de brillo» (invesbright=)
	boolean m_bTimex;		// SCLD de los Timex (ver MODEL_TIMEX)
	boolean m_bULAplusWanted;	// ulaplus= (los Timex no la tienen)
	u8 m_nSCLD;			// Timex: último OUT al puerto FF
	u16 m_nScreenEnd;		// lo que se ve de la página de la pantalla (IsScreenWrite)
	boolean m_bTimexDock;		// TC2068/TS2068: paginación con F4 y el bit 7 del FF
	// Con la ROM del 2068 no hay divMMC, Interface 1, Multiface, LEC ni
	// Spectranet (dependen de la ROM del Spectrum): siguen elegidos, pero
	// la máquina no los usa
	boolean m_bPeripherals;
	boolean m_bSnetWanted;		// la Spectranet elegida (m_Snet, solo si m_bPeripherals)
	boolean m_bSpectrumCart;	// spectrumcart=1
	boolean m_bBuiltInDock;		// lo que hay en m_Dock es el «Cartucho Spectrum»
	u16 m_nTrapLoadStart;		// las trampas de cinta (ver SetModel)
	u16 m_nTrapLoad;
	u16 m_nTrapSave;
	u8 m_nHSR;			// Timex: último OUT al puerto F4
};

#endif
