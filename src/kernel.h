//
// kernel.h - ZXCircle: emulador ZX Spectrum bare-metal para Raspberry Pi
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _zx_kernel_h
#define _zx_kernel_h

#include <circle/actled.h>
#include <circle/koptions.h>
#include <circle/devicenameservice.h>
#include <circle/serial.h>
#include <circle/nulldevice.h>
#include "midiout.h"
#include <circle/exceptionhandler.h>
#include <circle/interrupt.h>
#include <circle/timer.h>
#include <circle/logger.h>
#include <circle/usb/usbhcidevice.h>
#include <circle/usb/usbkeyboard.h>
#include <circle/usb/usbendpoint.h>
#include <circle/usb/usbrequest.h>
#include <circle/usb/usbgamepad.h>
#include <circle/input/mouse.h>
#include <circle/sound/soundbasedevice.h>
#include <SDCard/emmc.h>
#include <fatfs/ff.h>
#include <circle/types.h>

#include "download/zxinfo.h"	// TZXInfoResult (búsqueda en ZXDB)
#include "video.h"
#include "usbport.h"
#include "zxkeyboard.h"
#include "padprofile.h"
#include "tape.h"
#include "spectrum.h"
#include "menu.h"
#include "zipfile.h"
#include "gpiokeyboard.h"
#include "recreated.h"
#include "network.h"
#include "harddisk.h"
#include "tnfsbrowser.h"
#include "earinput.h"
#include "earsource.h"
#include "exclusions.h"
#include "snetcircle.h"
#include "settings.h"
#include "displaymode.h"
#include "esxfolder.h"
#include "if1link.h"
#include "i18n.h"
#include "cores.h"
#include "cpucore.h"
#include "videocore.h"
#include "zx81.h"
#include "zx81machine.h"
#include "jupiterace.h"
#include "samcoupe.h"
#include "pokfile.h"
#include <circle/gpiomanager.h>
#include <circle/sched/scheduler.h>

#define MAX_KEYBOARDS	4

enum TShutdownMode
{
	ShutdownNone,
	ShutdownHalt,
	ShutdownReboot
};

extern const char *JoystickNames[JoystickModeCount];	// sus nombres (N_), en kernel.cpp
extern const char *AYStereoNames[AYStereoModeCount];	// ídem
extern const char *TapeModeNames[TapeModeCount];

// Resultado de la búsqueda de al arrancar (la escribe una tarea aparte)
struct TUpdateBootResult
{
	volatile boolean bDone;
	boolean bFound;
	char Version[16];
	char URL[600];
};

// La CPU de la Pi ahora (kernelsystem.cpp): MHz y temperatura (0 si no se sabe)
unsigned GetCPUMHz (void);
unsigned GetCelsius (void);

// El disco USB que hace de SD: (ver MountUSBAsSD en kernel.cpp)
class CUSBDiskAdapter : public CDevice
{
public:
	CUSBDiskAdapter (CDevice *pDisk);

	int Read (void *pBuffer, size_t nCount) override;
	int Write (const void *pBuffer, size_t nCount) override;
	u64 Seek (u64 ullOffset) override;
	u64 GetSize (void) const override;
	int IOCtl (unsigned long ulCmd, void *pData) override;


private:
	u8 *GetBuffer (const void *pBuffer, size_t nCount);	// 0: vale el de FatFs

	CDevice *m_pDisk;
	u8 *m_pBuffer;
	size_t m_nBufferSize;
	u64 m_ullOffset;
};

class CKernel : public CTapeSaveHandler
{
public:
	CKernel (void);
	~CKernel (void);

	boolean Initialize (void);

	TShutdownMode Run (void);

	// CTapeSaveHandler
	boolean SaveTapeBlock (const u8 *pBlock, unsigned nLength) override;
	boolean DoSaveTapeBlock (const u8 *pBlock, unsigned nLength);

private:
	void ParseOptions (void);
	boolean InitSound (const char *pDevice);
	void UpdateUSB (void);
	boolean MountUSBAsSD (void);		// sin microSD: un pincho USB como SD:
	void ShowUSBSearch (unsigned nSeconds);	// su aviso mientras lo busca
	static boolean HasGPIO26Pins (void);	// Pi 1 A/B: conector de 26 pines
	unsigned ResetButtonPin (void);		// GPIO del pulsador de reset (0 = ninguno)
	void StartResetButton (void);
	void ResetMachine (void);		// F12, Alt+R y el pulsador
	void HandleKeyEvent (const TKeyEvent &rEvent);
	void UpdateKeyRepeat (void);		// repetición de los cursores en los menús
	boolean LoadTape (const char *pPath, boolean bUnit = FALSE);	// (bUnit: solo ponerla)
	boolean LoadSnapshot (const char *pPath);
	// ZIP: cintas y snapshots al vuelo, discos y Microdrive a SD:/tmp
	void LoadTKROMs (const char *pTKROM, const char *pTKLang, const char *pMenu, boolean bReset);
	void OpenZip (const char *pPath, const char *pEntry = 0, int nUnit = -1);	// pEntry: cargar ese, sin preguntar
	void ZipLoaded (const char *pPath);	// cargarlo, o montarlo en la unidad de Alt+U
	void LoadZipEntry (unsigned nEntry);
	void ExtractZipToTmp (unsigned nEntry, boolean bOverwrite);
	int SourceSize (const char *pPath);		// SD o "ZIP:nombre"
	boolean ReadSource (const char *pPath, u8 *pBuffer, unsigned nSize);
	// F8; nFormat: 0 Z80, 1 SNA, 2 SZX (-1 = el de snapformat, preguntando si
	// se perdería algo, como la paleta de la ULAplus)
	boolean SaveSnapshot (int nFormat = -1);
	boolean SnapMenuResult (TMenuResult Result);
	boolean LoadCartridge (const char *pPath);
	boolean LoadDock (const char *pPath);
	boolean LoadScreen (const char *pPath);
	boolean LoadSpec256 (const char *pPath);	// .256 o .GFX (kernelspectrum.cpp)
	int ReadSpec256Part (const char *pGFX, const char *pExt, u8 *pBuffer, unsigned nMax);
	static int Spec256PartCallback (const char *pExt, uint8_t *pBuffer, unsigned nMax, void *pParam);
	// ZX81 con el emulador de Paul Farrow (kernelzx81.cpp)
	boolean StartZX81 (const char *pProgram);	// 0: solo arrancarlo; si no, un .P
	// El ZX81 de verdad (kernelzx81.cpp, zx81machine.h): otra máquina
	boolean StartRealZX81 (TOtherModel Model = OtherZX81);	// el ZX81 o un ZX80
	boolean SnapshotMachine (const char *pPath, const u8 *pData, unsigned nSize);
	boolean LoadZX8xProgram (const char *pPath);	// un .p o un .o (navegador, web)
	void StopRealZX81 (void);			// vuelve al Spectrum (si no lo estaba)
	boolean IsRealZX81Active (void) const		{ return m_pMachine == m_pZX81Machine && m_pZX81Machine != 0; }
	boolean IsRealZX81ROMPresent (TOtherModel Model = OtherZX81);
	// El Jupiter Ace (kernelace.cpp, jupiterace.h): otra máquina
	boolean StartJupiterAce (void);
	boolean IsJupiterAceActive (void) const		{ return m_pMachine == m_pJupiterAce && m_pJupiterAce != 0; }
	boolean IsJupiterAceROMPresent (void);
	void ConfigureJupiterAce (void);		// sus opciones (aceram=), con reset
	// El SAM Coupé (kernelsam.cpp, samcoupe.h): otra máquina
	boolean StartSAM (void);
	// La cinta (m_Tape), en la máquina que la usa: el Spectrum o el SAM Coupé
	void MachineTapePlay (void);
	void MachineTapeStop (void);
	void MachineTapeInserted (void);
	void ApplyTapeMode (void);
	boolean IsSAMActive (void) const		{ return m_pMachine == m_pSAM && m_pSAM != 0; }
	boolean IsSAMROMPresent (void);
	void ConfigureSAM (void);			// sus opciones (samram=), con reset
	void SAMStatusLines (void);
	void InsertSAMDisk (const char *pPath, int nForceUnit);	// 0: disquete nuevo
	void EjectSAMDisk (unsigned nUnit);
	void ConfigureSAMDOS (void);			// samdos=, sin reset
	void ConfigureSAMSound (void);			// samsid= y samblue=, sin reset
	void SaveSAMDisks (void);
	// El Atom Lite: la imagen, su ROM y apagar y encender. 0, o el error (N_)
	void MountSAMHardDisk (const char *pPath);
	const char *AttachSAMHardDisk (const char *pPath, boolean bPowerOn);
	void DetachSAMHardDisk (void);			// sin reset
	void ChangeSAMHardDisk (void);			// samhdd=
	const char *AttachSAMSetting (void);
	void UpdateSAMHardDisk (void);			// en cada vuelta: su uso, lo escrito y la hora
	static boolean IsSAMHardDisk (const char *pPath);
	void PrepareSAMState (void);
	boolean SAMStateLoaded (CString *pMessage);
	boolean LoadAceTape (const char *pPath);	// un .tap o .tzx del Ace: la cinta puesta
	void AceTapeKey (boolean bRewind);		// F2 y F3 con el Ace
	// Cargar algo al encender y el modo kiosco (kernelautorun.cpp)
	void AutorunInit (void);
	void AutorunFrame (void);			// tras cada cuadro emulado
	void AutorunLoad (void);			// el fichero de autorun= (y su carga tecleada)
	void KioskEscapeCheck (void);			// la K al arrancar
	boolean IsKioskKeyHeld (void);
	void KioskReset (void);
	void TypistAdd (u8 nKey1, u8 nKey2);
	void TypistAddText (const char *pText);
	boolean AutorunMenuResult (TMenuResult Result);	// la fila de la configuración
	// Cualquiera de los que no son un Spectrum (la ZX81+, los ZX80/ZX81, el
	// Ace), y cuál corre (OtherModelCount: un Spectrum)
	boolean StartOtherModel (TOtherModel Model);
	TOtherModel ActiveOtherModel (void) const;
	boolean IsSpectrumActive (void) const		{ return m_pMachine == m_pSpectrum; }
	boolean SpectrumOnly (void);			// con otra máquina, avisa y da FALSE
	void SetMachine (CMachine *pMachine);
	void ConfigureZX81 (void);			// sus opciones (zx81rom=...), con reset
	void ConfigureZX81Edition (void);		// (su ROM, según zx81rom=)
	void ConfigureAceSound (void);			// (acesound=)
	void ConfigureZX81Save (void);			// (y el del Ace: savetrap=, zx81save=)
	void ConfigureZX81Sound (void);		// (zx81sound=, zx81tv= y zx81printer=)
	boolean TearPrinterPaper (void);		// F11: graba el papel de la ZX Printer
	void ZX81Frame (void);				// tras cada cuadro: la carga del .P
	void ZX8xTapeFrame (void);			// tras cada cuadro: la carga real del ZX81/ZX80
	// Lo propio de la máquina en el bucle principal (kernelspectrum.cpp)
	void MachineFrame (void);			// tras emular cada cuadro
	void MachineHousekeeping (void);		// una vez por vuelta del bucle
	void NetworkHousekeeping (void);		// la red: también con un menú abierto o en pausa
	boolean MachineAskStateFormat (unsigned nFormat);	// F8: TRUE si pregunta antes
	unsigned MachineStateFormat (unsigned nFormat);		// F8: el que se usa con el elegido
	boolean MachineStateLoaded (CString *pMessage);	// TRUE si da otro mensaje
	void MachineStatusLines (void);			// F1: las líneas 0-6 del estado
	void ZX81StatusLines (void);			// (las del ZX81)
	void UpdateModelAvailable (void);		// para el selector de modelo
	void StopZX81 (void);				// fuera el cartucho del ZX81
	boolean IsZX81Active (void) const;
	boolean IsZX81ROMPresent (void);
	void ToggleRecording (boolean bEarInput = FALSE);
	void StartEarInput (void);
	// MIDI Out del 128K (midi=): usb, gpio14 o gpio8 (Pi 4 y 5); ver
	// midiout.h. StartMIDI, al arrancar (los del puerto serie no cambian
	// sin reiniciar); SendMIDI, en cada cuadro
	enum TMIDIOut { MIDIOutNone, MIDIOutUSB, MIDIOutGPIO14, MIDIOutGPIO8 };
	static TMIDIOut GetMIDIOutOption (const char *pValue);
	void StartMIDI (void);
	void SendMIDI (void);
	void LoadAnyFile (const char *pPath);
	void LoadAnyFileNow (const char *pPath);
	// la máquina de ahora y el fichero que la ha puesto (CSettings::SetRunningModel)
	const char *CurrentModelKey (void);
	static void NetStatsContext (CString *pContext);	// (netstats: el modelo y la red)
	void NoteModelFrom (const char *pBefore, const char *pPath);
	void UpdateRunningModel (void);
	// Búsqueda en ZXDB desde el navegador (la línea de la raíz o F3)
	void ZXDBAsk (void);				// pide el título
	void ZXDBSearchTitle (const char *pQuery);	// busca y enseña los resultados
	void ZXDBShowResults (unsigned nSelected = 0);
	void ZXDBChoose (unsigned nResult);		// descarga y carga
	void InsertDisk (const char *pPath, int nForceUnit = -1);	// 0: disco nuevo en la primera unidad libre
	void EjectDisks (void);
	// F5 y el pulsador de NMI: la NMI, o el navegador si nadie la atiende
	void SendNMI (void);
	// Beta 128 del Pentagon (.TRD y .SCL): desde el navegador, reset a TR-DOS
	// que arranca el «boot» del disco, como Fuse; sin ruta, disco nuevo
	void InsertBetaDisk (const char *pPath, int nForceUnit = -1);
	boolean IsBetaDiskPath (const char *pPath) const;
	boolean UseBetaDisks (void) const;	// las unidades A:/B: son las del Beta 128
	void MountHardDisk (const char *pPath, boolean bSpectrum = FALSE);	// (TRUE: aunque sea del SAM)
	bool IsPathInUse (const char *pPath);		// la web: ¿se usa esta ruta o algo dentro?
	static bool WebInUse (const char *pPath, void *pParam);
	void DownloadAndLoad (const char *pNetPath);
	static void BusyHandler (const char *pText, void *pParam);
	static void NetBusyHandler (const char *pText, void *pParam);
	void ShowFrameNow (const TPixel *pScreen);	// se ve ya (avisos con la emulación parada)
	void LoadROMs (void);
	void CheckCmdLine (void);
	void InitSpectranet (void);
	boolean LoadSpectranetFlash (void);
	void ToggleSpectranet (void);
	const u8 *LoadDivMMCROM (void);
	void LoadDivMMCTimexROM (void);
	void ToggleDivMMC (void);
	void ToggleLEC (void);
	void LoadSettings (void);
	static boolean FindCmdLineOption (const char *pCmdLine, const char *pKey, char *pValue, unsigned nSize);
	void SetVolume (int nVolume);
	void SyncSetting (const char *pKey);
	CString			m_ModelFrom;		// el fichero que ha cambiado la máquina ("" ninguno)
	unsigned		m_nLoadDepth;		// (un ZIP carga lo de dentro: cuenta el de dentro)
	boolean			m_bModelNoted;
	void SyncPeripheralSettings (void);
	void ApplySpeaker (void);
	char			m_Speaker[8];		// speaker=: auto, beeper, tv u off
	void ApplySetting (unsigned nIndex);
	void WebConfigPoll (void);		// la configuración desde la web (ver webserver.h)
	// el depurador de la web (kerneldebug.cpp)
	boolean DebugState (CString *pJSON);
	unsigned DebugRead (unsigned nAddress, int nBank, int nPlane, u8 *pBuffer, unsigned nCount);
	void DebugCommand (const char *pCommand);
	boolean DebugSetRegister (const char *p);
	CDebugTarget *DebugTarget (void);		// la máquina que se depura (0: ninguna)
	void UpdateDebugHooks (void);
	boolean DebugPauseAfterInterrupt (void);	// (ver kerneldebug.cpp)
	boolean DebugFrameOpen (void) const;
	boolean DebugSetMemory (const char *p);
	static boolean WebDebugState (CString *pJSON, void *pParam);
	static unsigned WebDebugRead (unsigned nAddress, int nBank, int nPlane, u8 *pBuffer, unsigned nCount, void *pParam);
	static unsigned WebDebugScreen (u8 *pBuffer, unsigned nSize, void *pParam);
	static unsigned WebDebugLabels (u8 *pBuffer, unsigned nSize, void *pParam);
	static void WebDebugCommand (const char *pCommand, void *pParam);
	static unsigned WebDebugHeat (u8 *pBuffer, unsigned nSize, void *pParam);
	boolean			m_bDebugFrame;		// avanzar un cuadro y volver a la pausa
	unsigned		m_nIntReturnFrames;	// pausa tras la interrupción: cuadros que le quedan para volver
	CDebugControl		m_Debug;		// puntos de parada y paso a paso (debugctl.h)
	void SaveSettings (void);
	boolean WriteConfigTxt (const char *pKey, const char *pValue);
	boolean WriteConfigTxtText (const char *pNew);
	void SetupEsxFolder (void);
	void SetupLanguages (void);
	void OpenUnitsScreen (void);
	void SetupHardDiskList (void);
	void SetupROMLists (void);
	const char *ROMOption (const char *pKey, const char *pDefault);
	const char *CurrentOption (const char *pKey, const char *pDefault);
	static int ParseTimeZone (const char *pTZ);
	// ROMs que se cambian en marcha desde la configuración (sin reiniciar la Pi)
	const u8 *LoadModelROM (unsigned nROM);
	const u8 *LoadUK2086ROM (const char *pName);		// devuelve la anterior
	void ReloadModelROM (unsigned nROM);
	boolean IsSettingsModel (TModel Model);
	void ReloadPeripheralROM (const char *pKey);
	void ShowROMChanged (const char *pKey, boolean bReset);
#define ROM_LISTS 21
	CString			m_ROMValues[ROM_LISTS];	// ROMs de SD:/roms para la configuración
	CString			m_ROMNames[ROM_LISTS];
	CString			m_EsxDirValues;		// carpetas para esxdir=
	CString			m_TKLangValues;		// idiomas de la ROM del TK, por orden alfabético
	CString			m_TKLangNames;
	CString			m_EsxDirNames;
	CString			m_HDDValues;		// imágenes de SD:/hdd para la configuración
	CString			m_HDDNames;
	void UpdateUnitLines (void);
	void MountUnit (unsigned nUnit, const char *pPath);
	void MountUnitNow (unsigned nUnit, const char *pPath);
	void EjectUnit (unsigned nUnit);
	void ShowFrame (const TPixel *pScreen, const TWideLines *pWide = 0);
	void SetVideoMode (TBorderSize Border, boolean bScanlines);
	void SetWideMode (boolean bWide);
	void ApplyHvsScaling (void);	// imagen preparada para las líneas de 512
	static void FillWideTest (TWideLines *pWide);	// test512=1 (kernelbench.cpp)
	void PollVideo (void);
	void CheckTapeModel (void);
	void OpenTapeSelect (void);
	void UpdateRTC (void);
	void LoadCMOS (void);
	void UpdateCMOS (void);
	void SaveCMOS (void);
	void UpdateSystemLines (boolean bOpening);	// pantalla Sistema (kernelsystem.cpp)
	void CheckPowerWarning (void);			// bajo voltaje: aviso la primera vez
	void RebootPi (boolean bSaveSettings);
	void LoadPadAlias (unsigned nPad);		// joysticks/VVVV-PPPP/alias.txt
	unsigned PadInstance (unsigned nPad) const;	// 1 = el primero de su modelo, 2 = el segundo...
	CString PadId (unsigned nPad) const;		// lo de pad1=: «045e:028e@1-1.3»
	CString PadPortName (unsigned nPad) const;	// el alias (o el código) y su puerto USB
	CString PadName (unsigned nPad) const;		// el alias (o "Mando N (VVVV:PPPP)"), con su número
	void PadEditStart (void);
	void PadEditOpen (unsigned nPad);
	void PadEditScanProfiles (void);
	void PadEditLoad (const char *pName);
	void PadEditRefresh (void);
	boolean PadEditSave (void);
	void PadEditClose (void);
	void PadEditKey (u8 nKey, unsigned nRow);
	void PadEditBackToList (unsigned nRow);
	boolean PadEditMenuResult (TMenuResult Result);
	// Pokes (kernelpokes.cpp): Alt+C los trucos del juego, Alt+O un POKE a mano
	// Se ha cargado otro juego (nKind: PokeGame..., de kernelpokes.cpp)
	void PokeSetGame (const char *pPath, unsigned nKind);
	boolean PokeGameStillThere (void);		// tras un reset
	void PokeOpen (void);				// Alt+C
	void PokeOpenManual (boolean bFromList);	// Alt+O, o la línea de la lista
	boolean PokeLoadFile (const char *pPath, boolean bQuiet);	// un .POK
	void PokeShowList (unsigned nSelected);
	void PokeEnterMenu (void);
	void PokeToggle (unsigned nTrainer);
	boolean PokeMenuResult (TMenuResult Result);
	boolean PokeAvailable (void);			// no con el ZX81 (avisa)
	// F2 en el navegador (kernelfiles.cpp): renombrar, borrar, carpeta nueva
	boolean FileMenuResult (TMenuResult Result);
	boolean FileProtected (const char *pPath);
	const char *FileCheckSource (const char *pPath);
	void FileBack (const char *pSelect, const char *pFormat, const char *pName);
	void FileShowOptions (void);
	void FileAskRename (const char *pHelp, const char *pText);	// pText: lo escrito (0 = el nombre)
	void FileAskNewFolder (const char *pHelp, const char *pText);
	void FileAskDelete (void);
	void FileRename (const char *pNewName);
	void FileNewFolder (const char *pName);
	void FileDelete (void);
	static const char *FileBaseName (const char *pPath);
	void FileUpdateClip (void);
	void FileForgetClip (void);
	void FileMark (boolean bMove);
	void FilePaste (void);
	void FilePasteAs (const char *pName, boolean bReplace);
	void FileCopyPoll (void);			// cada cuadro con el menú abierto

	// F2 en el navegador de la cinta (kerneltape.cpp)
	boolean TapeMenuResult (TMenuResult Result);
	boolean TapeCanSaveInPlace (void);
	void TapeBack (unsigned nBlock, const char *pMessage);
	void TapeUpdateClip (void);
	void TapeForgetClip (void);
	boolean TapeClipSame (void);
	void TapeMark (boolean bMove);
	unsigned TapeEditCount (void);
	void TapeShowOptions (boolean bSingle);
	void TapeAskDelete (void);
	void TapeAskRename (void);
	void TapePaste (boolean bAfter);
	void TapeAskLeave (void);
	void TapeSaveDir (char *pDir, unsigned nSize);
	void TapeAskSaveAs (const char *pHelp, const char *pText);
	boolean TapeWrite (const char *pPath, boolean bBackup);
	void TapeLeave (const char *pMessage, boolean bSeek);
	void TapeSaveAs (const char *pName);
	void PokeSetZXDBID (const char *pID);		// el juego vino del buscador de ZXDB
	boolean PokeFetchOnline (void);			// su .pok, de ZXDB
	void PokeAskSearch (void);
	void PokeShowResults (unsigned nSelected);
	void PadEditPoll (void);
	void PadPickPoll (void);		// «Mando del jugador»: un botón pulsado lo elige
	// «Probar mandos» (página 5; kernelpadtest.cpp)
	boolean PadTestMenuResult (TMenuResult Result);
	void PadTestPoll (void);
	static void PadTestDrawHook (TPixel *pScreen, int x, int y, unsigned nCols, unsigned nRows, void *pParam);
	void PadTestDraw (TPixel *pScreen, int x, int y, unsigned nCols, unsigned nRows);
	// «Modo HDMI» (página 2), su cuenta atrás y la recuperación con R al
	// arrancar (kernelhdmi.cpp)
	static const char *HDMIModeName (const char *pMode);
	void LoadHDMIConfig (const char *pConfig);
	boolean SaveDisplay (const char *pMode, const char *pVideo);
	static const char *VideoName (const char *pVideo);
	void PiAction (const char *pKey);		// página 10: reiniciar, apagar, imagen segura, fábrica
	boolean PiChoiceResult (TMenuResult Result);
	void PowerOffPi (boolean bSaveSettings);
	void WebPiPoll (void);
	void HDMIBootCheck (void);
	void HDMIConfirmFooter (void);
	boolean HDMIKeyEvent (const TKeyEvent &rEvent);
	void HDMIPoll (void);
	void RescueCheck (void);
	void DoRescue (boolean bFactory);
	void RescueReboot (unsigned nBlinks);
	boolean CopyTextFile (const char *pFrom, const char *pTo, char *pBuffer, unsigned nSize);
	static void HDMIDrawHook (TPixel *pScreen, int x, int y, unsigned nCols, unsigned nRows, void *pParam);
	void HDMIDraw (TPixel *pScreen, int x, int y, unsigned nCols, unsigned nRows);
	// «Frecuencia de la pantalla» (kernelrefresh.cpp)
	static unsigned RefreshModeFromString (const char *pValue);
	static const char *RefreshModeString (unsigned nMode);
	unsigned RefreshTarget (void);
	boolean RefreshInit (void);
	boolean DisplayGoTo (unsigned nTarget, CString *pResult);
	void AfterDisplayModeChange (void);
	void RestartHDMISound (void);
	void RefreshPoll (void);
	void SetRefreshMode (unsigned nMode);
	// «Frecuencia exacta» (kernelrefresh.cpp)
	void GenlockSetClock (int nPPM);
	void GenlockApply (unsigned nMachineMilliHz);
	void GenlockPoll (void);
	void SetGenlock (boolean bOn);
	// la frecuencia de la pantalla en milésimas de Hz (en la Pi 5, con el
	// contador de cuadros del HVS)
	unsigned MeasureDisplayMilli (unsigned nFrames);
	// Prueba de 50/60 Hz (kernelhztest.cpp)
	boolean HzTestKeyEvent (const TKeyEvent &rEvent);
	void HzTestOpen (void);
	void HzTestUpdate (void);
	static void HzTestHook (TPixel *pScreen, int x, int y, unsigned nCols, unsigned nRows, void *pParam);
	void HzTestDraw (TPixel *pScreen, int x, int y, unsigned nCols, unsigned nRows);
	void UpdatePadPlayers (void);
	void LoadPadProfile (unsigned nPad, TJoystickMode Mode);	// joysticks/VVVV-PPPP/<tipo>.txt		// a qué jugador va cada mando (pad1, pad2, padextra)
	void NextJoystick (unsigned nPlayer);
	void NextCursorMode (void);			// Alt+F4: qué hacen los cursores
	void CheckJoystickPair (void);		// los dos jugadores, nunca el mismo joystick	// F4 / Select: el siguiente joystick de ese jugador
	void FlushToSD (void);			// lo pendiente (discos, Microdrives...) a la SD

	// Actualización desde GitHub (kernelupdate.cpp, página 10 de la configuración)
	boolean UpdateInit (void);		// TRUE: avisa de una instalación a medias
	void UpdateRows (void);
	void UpdateBootCheck (void);
	void UpdateCheck (void);			// a mano, esperando
	void UpdateShowResult (boolean bFound, const char *pVersion, const char *pURL);
	void UpdateConfirm (void);
	void UpdateAction (const char *pKey);
	boolean UpdateMenuResult (TMenuResult Result);

	// Red WiFi y País WiFi en la configuración (kernelwifi.cpp)
	enum TWiFiStep { WiFiStepNone, WiFiStepList, WiFiStepSaved, WiFiStepName, WiFiStepPassword,
			 WiFiStepReboot, WiFiStepCountry };
	void RunBenchmark (void);		// bench=1 (kernelbench.cpp)
	void RunRenderBenchmark (CString *pReport);
	void RunOtherBenchmarks (CString *pReport);	// (las otras máquinas y el General Sound)
	void MeasureAndReport (const char *pName, unsigned nWarmup, CString *pReport);
	void RunSpec256Benchmark (void);	// bench=2 (kernelbench.cpp)
	unsigned MeasureFrames (const char *pName, unsigned nWarmup, unsigned *pMin, unsigned *pMax);

	void WiFiRows (void);
	boolean WiFiLoad (void);
	void WiFiAction (const char *pKey);
	void WiFiScan (void);
	void WiFiOpenList (void);
	void WiFiAskName (const char *pInitial, const char *pError);
	void WiFiAskPassword (const char *pInitial, const char *pError);
	void WiFiSaveAndAsk (void);
	boolean WiFiMenuResult (TMenuResult Result);
	void UpdateRun (void);
	void UpdatePrune (void);
	unsigned UpdateScanPackages (void);
	void UpdateBusy (const char *pText);
	void UpdateMessage (const char *pText);
	static void UpdateShowBusy (void *pParam, const char *pText);
	static void UpdateDownloadProgress (void *pParam, size_t nReceived, size_t nTotal);
	static void UpdateInstallProgress (void *pParam, unsigned nDone, unsigned nTotal);
	boolean IsEsxImageMounted (void) const;
	void EsxCheckSystem (void);
	void EsxFolderToImage (boolean bRemount);
	static void EsxProgressHandler (unsigned nDone, unsigned nTotal, unsigned nMBDone, unsigned nMBTotal,
					void *pParam);
	void SaveSpectranetFlash (void);
	const u8 *LoadROMFile (const char *pName, unsigned nSize);
	void SaveDisks (boolean bForce);
	unsigned ReadWholeFile (const char *pPath, u8 *pBuffer, unsigned nMaxSize);
	void YieldDelay (unsigned nMilliseconds);
	void StartNetwork (void);
	boolean InsertMicrodrive (const char *pPath, int nForceDrive = -1);	// 0 = cartucho en blanco
	void EjectMicrodrives (void);
	void SaveMicrodrives (boolean bForce);		// graba los cartuchos modificados
	unsigned CountMicrodrives (void);
	boolean WriteFile (const char *pPath, const u8 *pData, unsigned nSize, boolean bAppend);
	void ShowMessage (const char *pMessage);
	void DrawMessage (TPixel *pScreen);
	void DrawMessageText (TPixel *pScreen);	// solo el aviso, sin los indicadores
	void MessageRows (int *pFirst, int *pEnd);	// líneas que ocupa el aviso
	void KeyDebugRows (int *pFirst, int *pEnd);	// y el panel de Alt+D
	void UpdateStatusLines (void);
	void OutputAudio (void);
	unsigned RunMachineFrame (void);
	static void MachineFrameJob (void *pParam);
	void WaitMachineIdle (void);
	void WaitFrame (void);
	boolean IsTyping (void) const;		// tecla hace poco y cinta en marcha
	boolean IsAccelerating (void) const;	// carga acelerada, salvo si se escribe
	unsigned GetEffectiveSpeed (void) const;	// m_nSpeed, o 1 si se escribe con la cinta en marcha
	void SetModel (TModel Model);
	void HandleGPIOKeyboard (void);
	void LoadMultifaceROMs (void);
	boolean LoadFile (const char *pPath, u8 *pBuffer, unsigned nSize);
	boolean ReadTextFile (const char *pPath, char *pBuffer, unsigned nSize);
	void DrawIndicators (TPixel *pScreen);
	void OpenMenu (void);		// prepara la pantalla para un menú
	void OpenModelOptionsScreen (void);	// ESPACIO en F7: elegir el modelo y sus opciones
	void DrawKeyDebug (TPixel *pScreen);	// Alt+D: estado del teclado
	void MenuClosed (void);

	static void KeyStatusHandlerRaw (unsigned char ucModifiers, const unsigned char RawKeys[6],
					 void *pArg);
	static void KeyboardRemovedHandler (CDevice *pDevice, void *pContext);
	static void GamePadStatusHandler (unsigned nDeviceIndex, const TGamePadState *pState);
	static void GamePadRemovedHandler (CDevice *pDevice, void *pContext);
	static void MouseStatusHandler (unsigned nButtons, int nDX, int nDY, int nWheel);
	static void MouseRemovedHandler (CDevice *pDevice, void *pContext);

private:
	// no cambiar el orden de construcción
	CActLED			m_ActLED;
	CKernelOptions		m_Options;
	CDeviceNameService	m_DeviceNameService;
	CSerialDevice		m_Serial;
	CNullDevice		m_NullLog;	// el registro, con el MIDI por el GPIO14
	CExceptionHandler	m_ExceptionHandler;
	CInterruptSystem	m_Interrupt;
	CTimer			m_Timer;
	CLogger			m_Logger;
	CScheduler		m_Scheduler;	// necesario para la red (tareas cooperativas)
	CGPIOManager		m_GPIOManager;	// interrupciones de GPIO (entrada EAR)
	CUSBHCIDevice		m_USBHCI;
	CEMMCDevice		m_EMMC;
	FATFS			m_FileSystem;
	boolean			m_bSDMounted;
	boolean			m_bSDOnUSB;		// SD: es un pincho USB (sin microSD)
	int			m_nUSBSDResult;		// sin microSD, el disco USB: 0 bien o sin probar,
							// -1 no apareció, otro: error de FatFs al montarlo
	unsigned		m_nSystemLast;		// pantalla Sistema: segundo de la última vez
	CString			m_SystemSD;		// su línea de la tarjeta (al abrirla)
	unsigned		m_nDisplayHz;		// frecuencia de la pantalla (0 = no se sabe)
	int			m_nSystemRSSI;		// señal de la WiFi (dBm) y cuándo se midió
	unsigned		m_nSystemRSSITime;
	boolean			m_bPowerWarned;		// ya se avisó del bajo voltaje
	unsigned		m_nPowerCheckTime;
	boolean			m_bUSBRescan;		// mirar los aparatos USB aunque no haya cambios

	CVideo			m_Video;
	CHostInput		m_Input;		// teclados USB, cola de teclas y menús (hostinput.h)
	CZXKeyboard		m_Keyboard;		// lo del Spectrum: matriz, joysticks, ratón
	CTape			m_Tape;
	CSpectrum		*m_pSpectrum;
	CMachine		*m_pMachine;	// la misma máquina, por lo que vale para cualquiera
					// (cuadro, imagen, sonido, reset, memoria): ver machinebase.h
	CMenu			m_Menu;
	CNetworkManager		m_Network;
	CSoundBaseDevice	*m_pSound;
	const char		*m_pSoundName;

	CUSBKeyboardDevice * volatile m_pKeyboards[MAX_KEYBOARDS];
	CRecreatedKeyboard	m_Recreated[MAX_KEYBOARDS];	// Recreated ZX (uno por teclado USB)
	TRecreatedMode		m_RecreatedMode;

	// Logitech K400 Plus: F1-F12 sin Fn (logifn=, ver SendLogitechFn)
	void SendLogitechFn (unsigned nIndex);
	boolean			m_bLogitechFn;
	volatile boolean	m_bLogitechRestore;
	boolean			m_bLogitech[MAX_KEYBOARDS];	// en un receptor Unifying
	volatile boolean	m_bLogitechResend[MAX_KEYBOARDS];
	volatile unsigned	m_nLogitechLastReport[MAX_KEYBOARDS];
	// la interfaz HID++ del receptor: avisos y respuestas (kernellogitech.cpp)
	void LogitechAttach (unsigned nIndex);
	boolean LogitechStartRead (unsigned nIndex);
	static void LogitechCompletion (CUSBRequest *pURB, void *pParam, void *pContext);
	void LogitechPoll (void);
	int SendLogitechReport (unsigned nIndex, const u8 *pReport);
	u8			m_nLogitechDevice[MAX_KEYBOARDS];	// aparato del K400 Plus
	unsigned		m_nLogitechTries[MAX_KEYBOARDS];
	unsigned		m_nLogitechRetryAt[MAX_KEYBOARDS];	// (0: ninguna)
	volatile unsigned	m_nLogitechGen[MAX_KEYBOARDS];		// cambia al desconectar
	unsigned		m_nLogitechErrors[MAX_KEYBOARDS];
	CUSBEndpoint		*m_pLogitechEndpoint[MAX_KEYBOARDS];
	u8			*m_pLogitechBuffer[MAX_KEYBOARDS];
#define LOGITECH_QUEUE		8
#define LOGITECH_REPORT		20
	u8			m_LogitechQueue[LOGITECH_QUEUE][LOGITECH_REPORT + 1];	// [0] = teclado
	volatile unsigned	m_nLogitechQueueIn;
	volatile unsigned	m_nLogitechQueueOut;

	// Mandos USB
	CUSBGamePadDevice * volatile m_pGamePads[MAX_GAMEPADS];
	unsigned		m_GamePadProps[MAX_GAMEPADS];
	u16			m_PadVID[MAX_GAMEPADS];		// fabricante y modelo de cada mando
	u16			m_PadPID[MAX_GAMEPADS];
	char			m_PadPort[MAX_GAMEPADS][USB_PORT_PATH_LEN];	// su puerto USB ("1-1.3", usbport.h)
	u8			m_PadLED[MAX_GAMEPADS];		// luz de jugador puesta (0xFF = ninguna aún)
	CPadProfile		m_PadProfile[MAX_GAMEPADS];	// qué hace cada botón (joysticks/VVVV-PPPP/)
	unsigned		m_PadButtonCount[MAX_GAMEPADS];	// botones de cada mando (genéricos)
	char			m_PadAlias[MAX_GAMEPADS][24];	// el alias de su modelo ("" = ninguno)
	volatile u8		m_PadStickJoy[MAX_GAMEPADS];	// direcciones del stick (para Alt+D)
	volatile boolean	m_bPadTest;			// «Probar mandos» abierta
	volatile u8		m_PadTestJoy[MAX_GAMEPADS];	// lo que da cada mando (JOY_*)
	unsigned		m_PadTestHoldButtons[MAX_GAMEPADS];
	unsigned		m_PadTestHoldStart[MAX_GAMEPADS];
	volatile boolean	m_bPadTestQuit;			// un botón 3 s: salir

	// Pantalla "Botones del mando" (kernelpad.cpp)
	#define PAD_EDIT_PROFILES	16
	int			m_nPadEdit;			// el mando que se edita (-1 = ninguno)
	unsigned		m_nPadEditStage;
	TJoystickMode		m_PadEditMode;
	CPadProfile		m_PadEditProfile;
	char			m_PadEditName[PAD_PROFILE_NAME];	// "" = el de por defecto
	char			m_PadEditProfiles[PAD_EDIT_PROFILES][PAD_PROFILE_NAME];
	unsigned		m_nPadEditProfiles;
	u8			m_PadEditRows[PAD_BUTTONS];
	unsigned		m_nPadEditRows;
	boolean			m_bPadEditDirty;
	boolean			m_bPadEditRename;
	unsigned		m_nPadEditKind;
	unsigned		m_nPadEditButton;
	unsigned		m_PadEditChoice[MAX_GAMEPADS];
	volatile boolean	m_bPadPicking;			// la lista de «Mando del jugador» abierta
	volatile int		m_nPadPicked;			// el mando en el que se pulsó un botón (-1)
	volatile unsigned	m_nPadEditPressed;		// botón pulsado + 1 (desde el USB)
	u8			m_PadProfileMode[MAX_GAMEPADS];	// tipo de joystick del perfil cargado (0xFF = ninguno)
	volatile boolean	m_bPadsChanged;		// mandos conectados o quitados: repartir
	unsigned		m_PrevPadButtons[MAX_GAMEPADS];	// para detectar pulsaciones nuevas
	u8			m_PrevPadJoy[MAX_GAMEPADS];

	// Ratón USB (ratón Kempston)
	CMouseDevice * volatile	m_pMouse;

	// Teclado real por GPIO
	CGPIOKeyboard		m_GPIOKeyboard;
	boolean			m_bGPIOKeyboard;
	boolean			m_bExtendedMode;	// 1-0 = F1-F10, SYMBOL SHIFT = Alt
	boolean			m_bWaitRelease;
	boolean			m_bGPIOWasCaptured;	// había un menú (o pantalla) en el cuadro anterior
	boolean			m_bPrevButton;
	boolean			m_bPrevCombo;
	unsigned		m_nNMIReleased;		// cuadros con el botón de NMI suelto
	CGPIOPin		*m_pResetButton;	// pulsador de reset (ResetButtonPin)
	unsigned		m_nResetReleased;	// cuadros con él suelto

	// Audio PWM también por GPIO12 (pin 32)
	CGPIOPin		*m_pAudioGPIO;
	boolean			m_bMonoAudio;
	unsigned		m_nVolume;		// volume=: 0-100 %, en pasos de 10
	boolean			m_bMute;		// Alt+0: silencio (no se guarda)
	u8			m_PrevGPIOMatrix[8];

	// Búferes grandes en el heap: la imagen del kernel (código + datos) no puede
	// pasar de 2 MB en Circle, y CKernel tampoco debe vivir en la pila
	TPixel			*m_pFrozen;		// imagen bajo el menú
	TPixel			*m_pOverlay;
	TWideLines		*m_pTestWide;		// test512=1: líneas de 512 de prueba
	u8			*m_pWork;		// ficheros: snapshots, microdrives
#define WORK_BUFFER_SIZE	(2 * 1024 * 1024)
	boolean			m_bPaused;
	char			m_Message[160];	// (cabe en dos líneas: DrawMessageText)
	unsigned		m_nMessageFrames;
	char			m_TapePath[MENU_PATH_LEN];	// fichero de la cinta actual
	boolean			m_bSaveTape;			// la cinta actual es de grabaciones
	char			m_CartridgeName[48];
	boolean			m_bSaveTZX;		// SAVE en .TZX (si no, .TAP)
	unsigned		m_nSnapFormat;		// 0 = .Z80, 1 = .SNA, 2 = .SZX
	unsigned		m_nIF1Mode;		// 0 = nunca, 1 = siempre, 2 = al insertar un cartucho
	char			m_MDRPath[MICRODRIVES][MENU_PATH_LEN];
	char			m_DSKPath[2][MENU_PATH_LEN];	// discos del +3 (A: y B:)
	char			m_SAMPath[SAM_DRIVES][MENU_PATH_LEN];	// los del SAM Coupé (1 y 2)
	char			m_TRDPath[BETA_DRIVES][MENU_PATH_LEN];	// discos del Beta 128 (A: a D:)
	CHardDiskImage		m_HardDisk;			// tarjeta de la ZXMMC (+3e)
	char			m_HDDPath[MENU_PATH_LEN];
	CHardDiskImage		m_SAMHardDisk;			// la del Atom Lite del SAM Coupé
	char			m_SAMHDDPath[MENU_PATH_LEN];
	u64			m_nHDActivity;
	CString			m_MissingROMs;		// para el aviso al arrancar
	CTNFSBrowser		m_TNFS;			// servidores TNFS en el selector
	CEarInput		m_EarInput;		// casete real (GPIO o USB)
	CExclusions		m_Exclusions;		// excluir.txt (selector y web)
	CSpectranetCircleNet	m_SnetNet;		// red de la Pi para la Spectranet
	CSpectranetCore0Net	m_SnetCore0 {&m_SnetNet};	// (la misma, desde el núcleo de la máquina)
	CSettings		m_Settings;		// pantallas de configuración
	CEsxFolder		m_EsxFolder;		// esxDOS sobre la carpeta SD:/esxdos
	unsigned		m_nEsxProgressTime;	// último aviso de progreso de la importación
	CIF1Link		m_IF1Link;		// RS232 (TCP 2323) y ZX Net (UDP 5050)
	CI18n			m_I18n;			// idiomas (SD:/locales)
#ifdef ARM_ALLOW_MULTI_CORE
	CVideoCore		*m_pVideoCore;		// ampliación de la imagen en el núcleo 1
	CCores			*m_pCores;		// los otros núcleos en marcha (0: todo en el 0)
#endif
	boolean			m_bInFrame;		// la máquina está con un cuadro (núcleo 2)
	unsigned		m_nCPULast;		// lo que tardó en emularse el último cuadro (us)
	unsigned		m_nCPUTime;		// (la media)
	u64			m_nSharedUs;		// núcleo 0 libre mientras el 2 emulaba, en esta vuelta
	unsigned		m_nCore0Time;		// tiempo de cada cuadro en el núcleo 0 (us, media)
	u64			m_nFrameStart;
	CString			m_LangValues;		// "es|en..." para la configuración
	CString			m_LangNames;
	unsigned		m_nSnetSaveFrames;	// cuadros para guardar la flash (0 = nada)
	unsigned		m_nRTCLast;		// segundo de la última hora dada a esxDOS
	s64			m_nCMOSBase[CMOS_CHIPS];	// los relojes sin hora de internet
	u64			m_nLastCMOSSave;
	boolean			m_bModelChoice;		// pregunta: la cinta no va en este modelo
	boolean			m_bDiskChoice;		// pregunta: formato del disco nuevo
	boolean			m_bNewDisk720;		// el disco nuevo es de 720K
	TModel			m_SuggestedModel;
	boolean			m_bRebootChoice;	// la lista abierta es la del reinicio
	TMIDIOut		m_MIDIOut;
	CSerialDevice		*m_pMIDISerial;
	CMIDIMessages		m_MIDIMessages;	// para el USB
	boolean			m_bConfigRebootChoice;	// ... o la de reiniciar por config.txt
	boolean			m_bConfigTxtSaved;	// el último guardado cambió config.txt
	CString			m_ConfigScaling;	// scaling_kernel= de config.txt (8, 6 o 3)
	CString			m_ConfigHDMI;		// el modo HDMI de config.txt (auto, 31... o safe)
	CString			m_ConfigVideo;		// la salida de vídeo de config.txt (hdmi, pal...)
	boolean			m_bHDMISaved;		// el último guardado cambió el modo HDMI
	boolean			m_bVideoSaved;		// o la salida de vídeo (a compuesto: m_bJackChoice)
	boolean			m_bJackChoice;
	unsigned		m_nPiChoice;
	unsigned		m_nWebPiAction;		// desde la web: 1 reiniciar, 2 apagar, 3 imagen segura, 4 fábrica (+8: guardar antes)
	unsigned		m_nWebPiTicks;		// cuándo se pidió (se hace un poco después: la página ya ha contestado)		// la pregunta de reiniciar/apagar/imagen segura/fábrica (0: ninguna)		// en la pregunta de reiniciar, «sonido por el jack»
	CDisplayMode		m_DisplayMode;		// el modo HDMI al vuelo (kernelrefresh.cpp)
	// «Frecuencia de la pantalla» (kernelrefresh.cpp)
	unsigned		m_nRefreshMode;		// 0 sin cambiar, 1 auto, 50, 60
	unsigned		m_nRefreshTarget;	// los Hz de la última vez (0 = el arranque)
	boolean			m_bRefreshInit;
	boolean			m_bRefreshReady;	// hay servicio de TV
	boolean			m_bRefreshChanged;	// la pantalla no está en el modo del arranque
	boolean			m_bHDMISafeBoot;	// este arranque, con hdmi_safe=1: nunca
	boolean			m_bCompositeBoot;	// este arranque, por el compuesto: tampoco
	boolean			m_bHDMIBootKnown;
	TDisplayState		m_RefreshBoot;
	TEDIDInfo		m_RefreshEDID;
	// «Frecuencia exacta» (genlock=)
	boolean			m_bGenlock;
	boolean			m_bGenlockDirty;	// mirar otra vez (opción, modo nuevo)
	int			m_nGenlockPPM;		// el retoque del reloj de ahora
	boolean			m_bPi5CTSFixed;			// Pi 5: el CTS del sonido HDMI, ya corregido
	unsigned		m_nGenlockMachineMilliHz;
	unsigned		m_nDisplayMilliHz;	// la pantalla sin retocar (0: sin medir)
	unsigned		m_nDisplayExactMilliHz;	// y retocada (0: sin retoque)
	boolean			m_bHzTest;		// la pantalla de prueba abierta
#define HZTEST_LINES	8
	CString			m_HzTestLine[HZTEST_LINES];
	CString			m_HzTestResult;
	unsigned		m_nHDMIScreen;		// pantalla de kernelhdmi.cpp abierta (o 0)
	CString			m_HDMINew;		// la cuenta atrás: el modo nuevo y el de antes
	CString			m_HDMIPrev;
	CString			m_VideoNew;		// ídem, la salida de vídeo
	CString			m_VideoPrev;
	unsigned		m_nHDMIStart;
	unsigned		m_nHDMILeft;		// segundos que le quedan
	unsigned		m_nRescueStart;		// R al arrancar: desde cuándo se mira,
	unsigned		m_nRescueHeld;		// desde cuándo está pulsada (o 0)
	boolean			m_bRescueDone;		// y si ya no hay que mirarla
	boolean			m_bRescueShift;		// con mayúsculas
	u8			m_KeyMatrix[8];		// la matriz de los teclados de GPIO y Recreated
	char			m_OptionWarning[96];	// aviso de cmdline.txt al arrancar
	unsigned		m_nWarningFrames;	// cuadros que le quedan al aviso
	CEarSource		*m_pEarSource;
	CSoundBaseDevice	*m_pUSBInput;		// tarjeta USB solo para la entrada
	boolean			m_bUSBSound;		// sounddev=sndusb
	boolean			m_bEarUSB;		// ear=usb
	u8			m_nRepeatKey;		// tecla que se repite en el menú (0 = ninguna)
	u64			m_nRepeatNext;		// próxima repetición (us)
	u64			m_nDiskMotorStop;
	u64			m_nLastDSKSave;
	unsigned		m_nFrames;
	u64			m_nNextFrameTime;	// en nanosegundos
	unsigned		m_nSpeed;		// cuadros emulados por cuadro real (1 = normal)
	volatile u64		m_nLastKeyTime;		// última tecla (µs), para IsTyping
	u64			m_nFPSStart;		// medida de la velocidad real
	unsigned		m_nFPSFrames;
	unsigned		m_nFPSx100;		// cuadros por segundo x 100
	u64			m_nMotorStop;		// último momento con un microdrive girando
	boolean			m_bKeyDebug;		// Alt+D
	CZipFile		m_Zip;
	u8			*m_pZipData;		// el ZIP abierto
	u8			*m_pZipEntry;		// entrada descomprimida (cintas y snapshots)
	unsigned		m_nZipEntrySize;
	char			m_ZipEntryPath[ZIP_NAME_LEN + 8];
	unsigned		m_ZipChoice[MENU_CHOICE_ITEMS];	// entradas que se pueden cargar
	unsigned		m_nZipChoices;
	const u8		*m_pTKROM;		// ROMs del TK cargadas (LoadTKROMs)
	const u8		*m_pTK95ROM;
	boolean			m_bTKROMv3;		// la ROM del TK90X es la v3 (tkrom=)
	boolean			m_bTKTurbo;		// tiempos turbo de la v3 en la cinta (tkturbo=)
	const u8		*m_pModelROMFile[ModelROMCount];	// ROMs de modelo cargadas de roms/ (LoadModelROM)
	boolean			m_bSettingsLoaded;	// desde entonces, las ROMs según la configuración
	boolean			m_bModelList;		// pregunta: F7, lista de modelos
	// ZX81 (kernelzx81.cpp)
	const u8		*m_pZX81ROM;		// roms/zx81.rom, al usarlo la primera vez
	boolean			m_bZX81;		// el cartucho puesto es el del ZX81
	boolean			m_bStartZX81;		// model=zx81plus: arrancar la ZX81+ al empezar
	CZX81Machine		*m_pZX81Machine;	// el ZX81 de verdad (al usarlo la primera vez)
	const u8		*m_pZX81EdROM[3];	// roms/zx81-ed1.rom, -ed2 y -ed3 (al usarlas)
	unsigned		m_nStartOther;		// model=zx81 (o zx80...): arrancarlo al empezar
	const u8		*m_pZX80ROM;		// roms/zx80.rom (al usarla)
	CJupiterAce		*m_pJupiterAce;		// el Jupiter Ace (al usarlo la primera vez)
	const u8		*m_pAceROM;		// roms/jupiterace.rom (al usarla)
	CSAMCoupe		*m_pSAM;		// el SAM Coupé (al usarlo la primera vez)
	const u8		*m_pSAMROM;		// roms/samcoupe.rom (al usarla)
	const u8		*m_pSAMAtomROM;		// roms/samatom.rom (ídem)
	// autorun= y el modo kiosco (kernelautorun.cpp)
	boolean			m_bKiosk;		// kiosk=1 (y sin quitar con la K)
	unsigned		m_nKioskIdleFrames;	// kioskidle= (0: no)
	unsigned		m_nIdleFrames;		// cuadros sin tocar nada
	int			m_nAutorunWait;		// cuadros hasta cargar el autorun (-1: ya)
	unsigned		m_nKioskEscapeStart, m_nKioskEscapeHeld;
	boolean			m_bKioskEscapeDone;
	u8			m_Typist[48][2];	// lo que se teclea solo (matriz: fila * 8 + bit)
	unsigned		m_nTypistCount, m_nTypistPos, m_nTypistFrame;
	int			m_nTypistDelay;
	// LOAD y SAVE del ZX81 y el ZX80 (kernelzx81.cpp): la «cinta» es el
	// último programa cargado desde el navegador o la web
	class CZX8xSD : public CZX8xFiles
	{
	public:
		CZX8xSD (void) : m_pKernel (0), m_nTapeSize (0), m_bTapeP81 (FALSE) {}
		int Load (const char *pName, u8 *pBuffer, unsigned nMax) override;
		int LoadTape (u8 *pBuffer, unsigned nMax, boolean *pP81) override;
		boolean Save (const char *pName, const u8 *pData, unsigned nSize) override;

		int DoLoad (const char *pName, u8 *pBuffer, unsigned nMax);
		int DoLoadTape (u8 *pBuffer, unsigned nMax, boolean *pP81);
		boolean DoSave (const char *pName, const u8 *pData, unsigned nSize);

		CKernel *m_pKernel;
		CString m_TapeDir;		// su carpeta (para LOAD "nombre")
		unsigned m_nTapeSize;
		boolean m_bTapeP81;
		u8 m_Tape[0x10000];
	};
	CZX8xSD			m_ZX8xSD;
	boolean			m_bZX8xTapePlaying;	// (ZX8xTapeFrame)
	boolean			m_bZX8xTapeMessages;	// zx81tapemsg=
	unsigned		m_nZX8xTapeFrames;
	CZX81Loader		m_ZX81Loader;		// carga de un .P
	char			m_UpdateVersion[16];	// versión nueva que hay en GitHub ("" = no se sabe)
	char			m_UpdateURL[600];	// y la dirección de su paquete
	char			m_UpdateTarget[16];	// la que se va a instalar
	char			m_UpdateLocal[64];	// su paquete en update/ ("" = descargarlo)
	char			m_UpdatePackages[MENU_CHOICE_ROWS][16];	// los de update/
	unsigned		m_nUpdatePackages;
	unsigned		m_nUpdateShown;		// progreso ya mostrado
	boolean			m_bUpdateChoice;	// pregunta: instalar
	boolean			m_bUpdateListChoice;	// pregunta: qué paquete
	boolean			m_bUpdateErrorChoice;	// pregunta: falló a medias
	boolean			m_bUpdateBootChecked;
	boolean			m_bUpdateBootRunning;	// la tarea de al arrancar está buscando
	TUpdateBootResult	m_UpdateBootResult;

	TWiFiStep		m_WiFiStep;		// la pantalla de la WiFi abierta
	CWiFiConfig		*m_pWiFiConfig;		// las redes guardadas (al abrir la lista)
	char			m_WiFiSSID[WIFI_SSID_MAX + 1];	// la que se está cambiando
	boolean			m_bWiFiHidden;		// escrita a mano: scan_ssid=1
	char			m_WiFiCountry[3];	// país elegido sin redes guardadas aún
	TWiFiScanEntry		m_WiFiScan[WIFI_SCAN_MAX];	// las redes que se ven (WiFiScan)
	unsigned		m_nWiFiScan;
	boolean			m_bWiFiScanOK;
	const char		*m_pWiFiScanError;
	enum TWiFiRowType { WiFiRowScan, WiFiRowSaved, WiFiRowOther, WiFiRowRescan };
	struct
	{
		TWiFiRowType	nType;
		unsigned	nIndex;			// en m_WiFiScan o en las guardadas
	}			m_WiFiRow[WIFI_SCAN_MAX + WIFI_MAX_NETWORKS + 2];	// filas de la lista
	boolean			m_bZipChoice;		// pregunta: qué fichero del ZIP
	boolean			m_bZXDBInput;		// la línea de texto es el título para ZXDB
	// F2 en el navegador (kernelfiles.cpp)
	unsigned		m_nFileStage;
	char			m_FileDir[MENU_PATH_LEN];	// la carpeta del navegador
	char			m_FileName[MENU_NAME_LEN];	// lo elegido (UTF-8, como en la SD)
	boolean			m_bFileHasEntry;	// hay algo elegido (no "..")
	boolean			m_bFileIsDir;
	unsigned		m_FileOption[10];	// línea de la lista -> opción
	char			m_ClipPath[MENU_PATH_LEN];	// marcado para copiar o mover ("" = nada)
	boolean			m_bClipMove;
	char			m_PasteName[MENU_NAME_LEN];	// con qué nombre se copia
	char			m_PasteFree[MENU_NAME_LEN];	// "nombre (2).ext"
	boolean			m_bPasteCanReplace;
	unsigned		m_nFileOptions;
	unsigned		m_nTapeStage;		// F2 en la cinta
	unsigned		m_nSnapStage;		// F8: ¿grabar en SZX?
	unsigned		m_nTapeEditBlock;	// el bloque elegido
	boolean			m_bTapeSingle;		// solo ese bloque (no con sus datos)
	unsigned		m_TapeOption[8];
	unsigned		m_nTapeOptions;
	unsigned		m_nTapeClipFirst;	// marcado para copiar o mover
	unsigned		m_nTapeClipCount;	// (0 = nada)
	boolean			m_bTapeClipMove;
	u8			*m_pTapeClipData;	// una copia (CTape::ExtractBlocks)
	unsigned		m_nTapeClipSize;
	boolean			m_bTapeClipTZX;		// de un TZX (si no, de un TAP)
	unsigned		m_nTapeClipSerial;	// de qué cinta (CTape::GetSerial)
	char			m_TapeClipName[64];

	// Pokes (kernelpokes.cpp)
	CPokFile		m_Pokes;
	char			m_PokeGame[MENU_NAME_LEN];	// el juego cargado, sin carpeta ni extensión
	char			m_PokeTitle[MENU_NAME_LEN];	// el .POK que se ve
	char			m_PokeGamePath[MENU_PATH_LEN];	// el fichero del juego (para su huella)
	unsigned		m_nPokeGameKind;	// snapshot, cinta, disco o cartucho
	char			m_PokeZXDBID[12];	// su ficha de ZXDB, si vino del buscador
	boolean			m_bPokeOnline;		// ya se ha buscado su .pok en ZXDB
	boolean			m_bPokeTried;		// ya se ha buscado su .POK en pokes/
	unsigned		m_nPokeResets;		// los reset al aplicar (si cambian, se perdieron)
	enum				// lo que se cargó (PokeSetGame)
	{
		PokeGameNone,
		PokeGameSnapshot,	// con un reset se va
		PokeGameTape,		// se queda mientras la cinta siga puesta
		PokeGameDisk,		// mientras el disco siga en la unidad
		PokeGameCartridge	// mientras el cartucho siga puesto
	};
	unsigned		m_nPokeStage;		// qué espera el menú (PokeStage...)
	unsigned		m_nPokePending;		// el truco que pide un valor
	boolean			m_bPokeManualFromList;	// el POKE a mano vuelve a la lista
	boolean			m_bZXDBChoice;		// la lista es la de los resultados de ZXDB
	TZXInfoResult		m_ZXDBResults[ZXINFO_MAX_RESULTS];
	unsigned		m_nZXDBResults;
	char			m_ZXDBQuery[32];
	boolean			m_bZipOverwriteChoice;	// pregunta: usar el de tmp o sobrescribir
	unsigned		m_nZipPending;
	int			m_nZipUnit;		// ZIP abierto desde Alt+U: su unidad (o -1)
	boolean			m_bIndicators;		// indicators=1: D, H, M1-M8 y grabación
	boolean			m_bSpec256Credit;	// spec256credit=1: los créditos del juego al cargarlo
	boolean			m_bF5Files;		// f5=files: F5 abre los ficheros y Alt+F5 hace la NMI
	volatile u8		m_LastReport[8];	// último informe USB (modificadores + 6 teclas)

	// Registro en la SD (logsd=, kernellogsd.cpp): 0 = no, 1 = el registro
	// (lo mismo que sale por el puerto serie) en SD:/registro.txt, 2 =
	// además cada informe de los teclados USB y del receptor Logitech
	void FlushLogSD (void);
	void LogKeyReport (unsigned nIndex, u8 ucModifiers, const u8 *pKeys);
	unsigned		m_nLogSD;
	unsigned		m_nLogSDBytes;
	unsigned		m_nLogSDNext;		// segundo de la siguiente escritura
#define KEYLOG_RING		32
	u8			m_KeyLog[KEYLOG_RING][9];	// [0] = teclado, modificadores, 6 teclas, [8] = 1 lleno
	volatile unsigned	m_nKeyLogIn;
	unsigned		m_nKeyLogOut;
	unsigned		m_nKeyLogLost;
	unsigned		m_nSkippedFrames;	// cuadros no mostrados por ir con retraso
	u64			m_nLastMDRSave;
	TBorderSize		m_BorderSize;		// tamaño de borde elegido
	boolean			m_bScanlines;

	static CKernel *s_pThis;
};

#endif
