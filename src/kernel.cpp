//
// kernel.cpp - ZXCircle: emulador ZX Spectrum bare-metal para Raspberry Pi
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "kernel.h"
#include <circle/usb/usbmidi.h>
#include "configtxt.h"
#include "netstats.h"

extern "C" const u8 rom_48[];		// roms.S (su letra, para el aviso del USB)

#define CONFIG_TXT_MAX	16384		// lo más grande de config.txt que se lee

extern unsigned g_nZXTCPWindow;		// la ventana de TCP de Circle (build.sh, tcpwin=)
extern unsigned g_nZXTCPResent, g_nZXTCPOutOfOrder;	// sus contadores (build.sh, netstats.h)
extern "C" int ether4330_get_rssi (void);		// la señal (dBm), 0 si no se sabe
extern "C" int ether4330_get_link (int *pRate, int *pChannel);	// en 500 kbit/s; 0 si no hay WiFi

// Los búferes estáticos en los que se lee al arrancar (cmdline.txt,
// config.txt, perfiles de mandos), alineados a la línea de caché
// (CACHE_ALIGN): FatFs lee los sectores enteros directamente en ellos, y así
// la lectura es igual sea cual sea el sitio donde caigan al compilar
#include "webserver.h"
#include "webfiles.h"
#include <circle/sound/pwmsoundbasedevice.h>
#include <circle/sound/hdmisoundbasedevice.h>
#include <circle/string.h>
#include <circle/gpiopin.h>
#include <circle/synchronize.h>
#include <circle/memorymap.h>
#include <circle/util.h>

#include "version.h"
#include "padassign.h"
#include "padprofile.h"
#include "harddisk.h"
#include "tnfsbrowser.h"
#include "optcheck.h"
#include "i18n.h"
#include <stdlib.h>
#include <circle/time.h>
#include <circle/startup.h>
#if RASPPI >= 4
#include <circle/sound/usbsoundbasedevice.h>
#include <circle/devicenameservice.h>	// sonido USB: solo Pi 4 y 400 (xHCI)
#endif
#include <circle/machineinfo.h>

static const char FromKernel[] = "zxcircle";

#define RECREATED_VID	0x0F39		// Recreated ZX Spectrum por cable USB (TG3 Electronics)
#define RECREATED_PID	0x0404
#define LOGITECH_VID		0x046D		// receptor Unifying de Logitech (K400 Plus)
#define LOGITECH_UNIFYING_PID	0xC52B
#define LOGITECH_IDLE_US	3000000		// sin teclas: puede haberse dormido

#define SOUND_CHUNK_SIZE	(384 * 4)	// múltiplo de 384 (requisito HDMI), ~16 ms
#define SOUND_QUEUE_MS		120
#define SOUND_TARGET_FRAMES	(AUDIO_SAMPLE_RATE * 50 / 1000)	// ~50 ms en cola
#define SOUND_MAX_QUEUED_FRAMES	(AUDIO_SAMPLE_RATE * 90 / 1000)	// más de ~90 ms: se descarta

#define MESSAGE_FRAMES		150	// 3 s
#define ACCEL_PRESENT_EVERY	8	// en carga acelerada se muestra 1 de cada 8 cuadros

const char *JoystickNames[JoystickModeCount] =
{
	N_("ninguno"), "Kempston", "Fuller", "Sinclair 1", "Sinclair 2", "Cursor/AGF/Protek", "QAOPSpaceM", "Timex"
};

// Pseudotecla generada por el botón Select/Share/View/Capture de los mandos
#define KEY_PAD_SELECT	0xF0
#define KEY_PAD_SELECT2	0xF3		// Select en un mando del jugador 2
#define KEY_PAD_FILES	0xF4		// acción "ficheros" de un mando (Select por defecto)
#define KEY_PAD_SETTINGS	0xF5		// acción "configuracion" de un mando (Start por defecto)

const char *AYStereoNames[AYStereoModeCount] =
{
	"ABC", "ACB", "BAC", "mono"
};

const char *TapeModeNames[TapeModeCount] =
{
	N_("instantánea"), N_("rápida"), N_("real")
};

// Teclas de función. Para cambiar una asignación basta con tocar esta tabla:
// la ayuda (F1) se genera a partir de ella.
#define MULTIKEY_FRAMES		75		// Alt+V: las teclas se mantienen 1,5 s
#define VOLUME_STEP		10		// Alt + +/-: el volumen, de 10 en 10 %

enum TAction
{
	ActionListOnly,			// solo en la lista de teclas
	ActionHelp,
	ActionKeyHelp,
	ActionTapePlayStop,
	ActionTapeRewind,
	ActionJoystick,
	ActionJoystick2,		// Select en un mando del jugador 2
	ActionCursors,			// Alt+F4 (o Mayúsculas+F4): qué hacen los cursores
	ActionNMI,
	ActionTapeMode,
	ActionSettings,			// Alt+F1: la configuración directamente
	ActionModel,			// F7: lista de modelos
	ActionModelNext,		// Alt+F7: el siguiente modelo
	ActionReset,
	ActionPause,
	ActionSaveSnapshot,
	ActionAYStereo,
	ActionSpeed,
	ActionIssue,
	ActionEjectCartridge,
	ActionBorder,
	ActionScanlines,
	ActionRecord,
	ActionRecordEar,
	ActionKeyDebug,
	ActionMultiKey,			// Alt+V: pulsar varias teclas a la vez
	ActionFiles,			// Alt+F5 (o F5 con f5=files): navegador de ficheros
	ActionBlankDisk,
	ActionEjectDisks,
	ActionBlankMicrodrive,
	ActionEjectMicrodrives,
	ActionLEC,
	ActionSpectranet,
	ActionDivMMC,
	ActionUnits,
	ActionVolumeUp,			// Alt + +: subir el volumen
	ActionVolumeDown,		// Alt + -: bajarlo
	ActionMute,			// Alt+0: silencio sí/no
	ActionPokes,			// Alt+C: pokes y trucos del juego
	ActionPokeManual		// Alt+O: un POKE a mano
};

static const unsigned Speeds[] = {1, 2, 4, 10};

// Grupos de la lista de todas las teclas (T en la ayuda); cada página lleva los
// suyos (KeyListPages)
enum TKeyGroup
{
	GroupNone,		// no sale en la lista (atajo repetido)
	GroupTape,
	GroupUnits,
	GroupMachine,
	GroupPeripherals,
	GroupJoystick,
	GroupVideoSound,
	GroupOther,
	GroupCount
};

static const char *KeyGroupNames[GroupCount] =
{
	0, N_("Cintas"), N_("Unidades"), N_("Máquina"), N_("Periféricos"),
	N_("Joystick y mandos"), N_("Imagen y sonido"), N_("Otros")
};

static const struct
{
	const char *pTitle;
	TKeyGroup Groups[3];		// GroupNone: no hay más
}
KeyListPages[] =
{
	{N_("Cintas y unidades"),	{GroupTape, GroupUnits, GroupNone}},
	{N_("Máquina y periféricos"),	{GroupMachine, GroupPeripherals, GroupJoystick}},
	{N_("Imagen, sonido y otros"),	{GroupVideoSound, GroupOther, GroupNone}},
};

struct TKeyBinding
{
	u8 nKey;		// código HID (0: solo para la lista, no es un atajo)
	boolean bAlt;		// requiere Alt
	TAction Action;
	const char *pKeyName;	// en la lista de todas las teclas
	TKeyGroup Group;	// GroupNone: no sale en la lista
	const char *pDescription;
};

// Todas las teclas del emulador: los atajos y, en el orden de la tabla, la
// lista de todas las teclas de la ayuda (T). La ayuda corta (F1) va aparte,
// en ShortHelp.
static const TKeyBinding KeyBindings[] =
{
	// Cintas
	{0,              FALSE, ActionListOnly,         "F1 ENTER",  GroupTape,  N_("Elegir cinta, disquete...")},
	{HID_KEY_F1 + 1, FALSE, ActionTapePlayStop, "F2",        GroupTape,  N_("Cinta: play / stop")},
	{HID_KEY_F1 + 2, FALSE, ActionTapeRewind,   "F3",        GroupTape,  N_("Cinta: lista de bloques")},
	{HID_KEY_F1 + 5, FALSE, ActionTapeMode,     "F6",        GroupTape,  N_("Velocidad de carga")},
	{0x1A,           TRUE,  ActionRecord,       "Alt+W",     GroupTape,  N_("Grabar la salida MIC")},
	{0x0A,           TRUE,  ActionRecordEar,    "Alt+G",     GroupTape,  N_("Grabar la entrada (casete)")},
	// Unidades
	{0x18,           TRUE,  ActionUnits,        "Alt+U",     GroupUnits, N_("Ver, montar y vaciar")},
	{HID_KEY_F1 + 4, TRUE,  ActionFiles,        "Alt+F5",    GroupUnits, N_("Navegador de ficheros")},	// ver f5=
	{0x09,           TRUE,  ActionBlankDisk,    "Alt+F",     GroupUnits, N_("Disquete +3/TR-DOS: nuevo")},
	{0x08,           TRUE,  ActionEjectDisks,   "Alt+E",     GroupUnits, N_("Disquetes: expulsar")},
	{0x11,           TRUE,  ActionBlankMicrodrive, "Alt+N",  GroupUnits, N_("Microdrive: cartucho nuevo")},
	{0x10,           TRUE,  ActionEjectMicrodrives, "Alt+M", GroupUnits, N_("Microdrives: grabar y sacar")},
	{HID_KEY_F1 + 10, FALSE, ActionEjectCartridge, "F11",    GroupUnits, N_("Quitar cartucho (IF2/DCK)")},
	{HID_KEY_F1 + 7, FALSE, ActionSaveSnapshot, "F8",        GroupUnits, N_("Grabar snapshot")},
	// Máquina
	{HID_KEY_F1 + 6, FALSE, ActionModel,        "F7",        GroupMachine, N_("Lista de modelos")},
	{HID_KEY_F1 + 6, TRUE,  ActionModelNext,    "Alt+F7",    GroupMachine, N_("Siguiente modelo")},
	{HID_KEY_F1 + 9, FALSE, ActionSpeed,        "F10",       GroupMachine, N_("Velocidad x1/x2/x4/x10")},
	{HID_KEY_F12,    FALSE, ActionReset,        "F12/Alt+R", GroupMachine, N_("Reset")},
	{0x15,           TRUE,  ActionReset,        "Alt+R",     GroupNone,  0},
	{HID_KEY_PAUSE,  FALSE, ActionPause,        N_("Pausa/Alt+P"), GroupMachine, N_("Pausa")},
	{0x13,           TRUE,  ActionPause,        "Alt+P",     GroupNone,  0},
	// Periféricos
	{HID_KEY_F1 + 4, FALSE, ActionNMI,          "F5",        GroupPeripherals, N_("NMI (Multiface)")},	// ver f5=
	{0x0F,           TRUE,  ActionLEC,          "Alt+L",     GroupPeripherals, N_("Memoria LEC sí/no (reset)")},
	{0x17,           TRUE,  ActionSpectranet,   "Alt+T",     GroupPeripherals, N_("Spectranet sí/no (reset)")},
	{0x1B,           TRUE,  ActionDivMMC,       "Alt+X",     GroupPeripherals, N_("divMMC sí/no (reset)")},
	// Joystick y mandos
	{HID_KEY_F1 + 3, FALSE, ActionJoystick,     "F4",        GroupJoystick, N_("Cambiar joystick")},
	{HID_KEY_F1 + 3, TRUE,  ActionCursors,      "Alt+F4",    GroupJoystick, N_("Cursores: teclas/joystick")},
	{KEY_PAD_SELECT, FALSE, ActionJoystick,     "Select",    GroupJoystick, N_("Joystick (desde el mando)")},	// botón del mando
	{KEY_PAD_SELECT2, FALSE, ActionJoystick2,   "Select",    GroupNone,  0},	// botón de un mando del jugador 2
	{KEY_PAD_FILES,   FALSE, ActionFiles,       "Select",    GroupNone,  0},	// navegador de ficheros, desde un mando
	{KEY_PAD_SETTINGS, FALSE, ActionSettings,   "Start",     GroupJoystick, N_("Configuración (mando)")},
	// Imagen y sonido. Volumen: + y - del teclado numérico, y las teclas + y -
	// del teclado español (y = y - del inglés); 0 es el silencio
	{HID_KEY_F1 + 8, FALSE, ActionAYStereo,     "F9",        GroupVideoSound, N_("Sonido AY: ABC/ACB/BAC/mono")},
	{0x30,           TRUE,  ActionVolumeUp,     "Alt+ +",    GroupVideoSound, N_("Subir el volumen")},
	{0x57,           TRUE,  ActionVolumeUp,     "Alt+ +",    GroupNone,  0},
	{0x2E,           TRUE,  ActionVolumeUp,     "Alt+ +",    GroupNone,  0},
	{0x38,           TRUE,  ActionVolumeDown,   "Alt+ -",    GroupVideoSound, N_("Bajar el volumen")},
	{0x56,           TRUE,  ActionVolumeDown,   "Alt+ -",    GroupNone,  0},
	{0x2D,           TRUE,  ActionVolumeDown,   "Alt+ -",    GroupNone,  0},
	{0x27,           TRUE,  ActionMute,         "Alt+0",     GroupVideoSound, N_("Silencio sí/no")},
	{0x62,           TRUE,  ActionMute,         "Alt+0",     GroupNone,  0},
	{0x05,           TRUE,  ActionBorder,       "Alt+B",     GroupVideoSound, N_("Tamaño del borde")},
	{0x16,           TRUE,  ActionScanlines,    "Alt+S",     GroupVideoSound, N_("Scanlines sí/no")},
	// Otros
	{HID_KEY_F1,     FALSE, ActionHelp,         "F1",        GroupNone,  0},
	{HID_KEY_F1,     TRUE,  ActionSettings,     "Alt+F1",    GroupOther, N_("Configuración directamente")},
	{0x0E,           TRUE,  ActionKeyHelp,      "Alt+K",     GroupOther, N_("Teclado del Spectrum/ZX81")},
	{0x07,           TRUE,  ActionKeyDebug,     "Alt+D",     GroupOther, N_("Diagnóstico del teclado")},
	{0x19,           TRUE,  ActionMultiKey,     "Alt+V",     GroupOther, N_("Pulsar teclas simultáneas")},
	{0x06,           TRUE,  ActionPokes,        "Alt+C",     GroupOther, N_("Pokes y trucos")},
	{0x12,           TRUE,  ActionPokeManual,   "Alt+O",     GroupOther, N_("POKE a mano")},
};

// Ayuda corta (F1): las teclas de todos los días. Las demás, en la lista (T).
// Alt+I (Issue 2/3) se quitó: solo en la configuración (F1, C, página 1).
static const struct { const char *pKey; const char *pDescription; } ShortHelp[] =
{
	{"F1",      N_("Ayuda, cintas / configuración")},
	{"F2/F3",   N_("Cinta: play-stop / bloques")},
	{"F4",      N_("Joystick (Alt+F4: cursores)")},
	{"F5",      N_("NMI (Multiface)")},		// con f5=files, "Ficheros"
	{"F6",      N_("Velocidad de carga")},
	{"F7",      N_("Modelo")},
	{"F8",      N_("Grabar snapshot")},
	{"F9",      N_("Sonido AY: ABC/ACB/BAC/mono")},
	{"F10",     N_("Velocidad x1/x2/x4/x10")},
	{"F11",     N_("Quitar cartucho (IF2/DCK)")},
	{"F12",     N_("Reset")},
	{N_("Pausa"), N_("Pausa")},
};

// ROMs de los modelos: salen del registro (machine.h, GetModelROMInfo). Las
// del 48K y el 128K, si no están en roms/, van en el kernel.
static_assert (ModelROMCount + 7 == ROM_LISTS, "listas de ROMs: las de los modelos y IF1, TR-DOS, esxDOS, Spectranet, Gluk, ProfROM y General Sound");

CKernel *CKernel::s_pThis = 0;

CKernel::CKernel (void)
	// el puerto serie del GPIO14: con el MIDI por él, con interrupciones (para
	// no esperar al mandar) y abierto en StartMIDI; si no, el del registro.
	// Circle solo deja un objeto por puerto
:	m_Serial (GetMIDIOutOption (m_Options.GetAppOptionString ("midi", "0")) == MIDIOutGPIO14
		  ? &m_Interrupt : 0, FALSE),
	m_Timer (&m_Interrupt),
	m_Logger (m_Options.GetLogLevel (), &m_Timer),
	m_GPIOManager (&m_Interrupt),
	m_USBHCI (&m_Interrupt, &m_Timer, TRUE),	// TRUE: conexión en caliente
	m_EMMC (&m_Interrupt, &m_Timer, &m_ActLED),
	m_bSDMounted (FALSE),
	m_bUSBRescan (FALSE),
	m_pSpectrum (0),
	m_pMachine (0),
	m_Menu (&m_Video),
	m_pSound (0),
	m_pSoundName (N_("ninguno")),
	m_bPaused (FALSE),
	m_nMessageFrames (0),
	m_nFrames (0),
	m_nNextFrameTime (0)
{
	m_nSpeed = 1;
	m_nLastKeyTime = 0;
	m_bF5Files = FALSE;
	m_bModelList = FALSE;
	m_bPadsChanged = FALSE;
	for (unsigned i = 0; i < MAX_GAMEPADS; i++)
	{
		m_PadVID[i] = m_PadPID[i] = 0;
		m_PadPort[i][0] = '\0';
		m_PadLED[i] = 0xFF;
		m_PadProfileMode[i] = 0xFF;
		m_PadButtonCount[i] = 0;
		m_PadAlias[i][0] = '\0';
		m_PadStickJoy[i] = 0;
	}
	m_nPadEdit = -1;
	m_bPadTest = FALSE;
	m_bPadTestQuit = FALSE;
	for (unsigned i = 0; i < MAX_GAMEPADS; i++)
	{
		m_PadTestJoy[i] = 0;
		m_PadTestHoldButtons[i] = 0;
		m_PadTestHoldStart[i] = 0;
	}
	m_nPadEditStage = 0;
	m_nPadEditPressed = 0;
	m_bPadPicking = FALSE;
	m_nPadPicked = -1;
	m_nPadEditProfiles = 0;
	m_nPadEditRows = 0;
	m_bPadEditDirty = FALSE;
	m_bPadEditRename = FALSE;
	m_PadEditName[0] = '\0';
	m_UpdateVersion[0] = '\0';
	m_UpdateURL[0] = '\0';
	m_UpdateTarget[0] = '\0';
	m_UpdateLocal[0] = '\0';
	m_nUpdatePackages = 0;
	m_nUpdateShown = 0;
	m_bUpdateChoice = FALSE;
	m_bUpdateListChoice = FALSE;
	m_bUpdateErrorChoice = FALSE;
	m_bUpdateBootChecked = FALSE;
	m_bUpdateBootRunning = FALSE;
	m_pTKROM = 0;
	for (unsigned i = 0; i < sizeof m_pModelROMFile / sizeof m_pModelROMFile[0]; i++)
	{
		m_pModelROMFile[i] = 0;
	}
	m_bSettingsLoaded = FALSE;
	m_pTK95ROM = 0;
	m_nLogSD = 0;
	m_nLogSDBytes = 0;
	m_nLogSDNext = 0;
	m_nKeyLogIn = 0;
	m_nLoadDepth = 0;
	m_bModelNoted = FALSE;
	m_bDebugFrame = FALSE;
	m_nIntReturnFrames = 0;
	m_nKeyLogOut = 0;
	m_nKeyLogLost = 0;
	m_bTKROMv3 = TRUE;
	m_bTKTurbo = FALSE;
	m_pZX81ROM = 0;
	m_bZX81 = FALSE;
	m_bStartZX81 = FALSE;
	m_pZX81Machine = 0;
	m_pJupiterAce = 0;
	m_pAceROM = 0;
	m_pSAM = 0;
	m_pSAMROM = 0;
	m_pSAMAtomROM = 0;
	m_bKiosk = FALSE;
	m_nKioskIdleFrames = m_nIdleFrames = 0;
	m_nAutorunWait = -1;
	m_nKioskEscapeStart = m_nKioskEscapeHeld = 0;
	m_bKioskEscapeDone = TRUE;
	m_nTypistCount = m_nTypistPos = m_nTypistFrame = 0;
	m_nTypistDelay = 0;
	m_pZX81EdROM[0] = m_pZX81EdROM[1] = m_pZX81EdROM[2] = 0;
	m_nStartOther = OtherModelCount;
	m_pZX80ROM = 0;
	m_ZX8xSD.m_pKernel = this;
	m_bZX8xTapePlaying = FALSE;
	m_bZX8xTapeMessages = FALSE;
	m_nZX8xTapeFrames = 0;
	m_bIndicators = TRUE;
	m_bSpec256Credit = TRUE;
	m_pZipData = 0;
	m_pZipEntry = 0;
	m_nZipEntrySize = 0;
	m_ZipEntryPath[0] = '\0';
	m_nZipChoices = 0;
	m_bZipChoice = FALSE;
	m_bZXDBInput = FALSE;
	m_nFileStage = 0;
	m_FileDir[0] = m_FileName[0] = '\0';
	m_bFileHasEntry = m_bFileIsDir = FALSE;
	m_nFileOptions = 0;
	m_ClipPath[0] = m_PasteName[0] = m_PasteFree[0] = '\0';
	m_bClipMove = m_bPasteCanReplace = FALSE;
	m_PokeGame[0] = '\0';
	m_PokeTitle[0] = '\0';
	m_PokeGamePath[0] = '\0';
	m_nPokeGameKind = 0;
	m_PokeZXDBID[0] = '\0';
	m_bPokeOnline = FALSE;
	m_bPokeTried = FALSE;
	m_nPokeResets = 0;
	m_nPokeStage = 0;
	m_nTapeStage = 0;
	m_nSnapStage = 0;
	m_nTapeEditBlock = 0;
	m_bTapeSingle = FALSE;
	m_nTapeOptions = 0;
	m_nTapeClipFirst = 0;
	m_nTapeClipCount = 0;
	m_bTapeClipMove = FALSE;
	m_pTapeClipData = 0;
	m_nTapeClipSize = 0;
	m_bTapeClipTZX = FALSE;
	m_nTapeClipSerial = 0;
	m_TapeClipName[0] = '\0';
	m_nPokePending = 0;
	m_bPokeManualFromList = FALSE;
	m_bZXDBChoice = FALSE;
	m_nZXDBResults = 0;
	m_ZXDBQuery[0] = '\0';
	m_bZipOverwriteChoice = FALSE;
	m_nZipPending = 0;
	m_nZipUnit = -1;
	m_nFPSStart = 0;
	m_nFPSFrames = 0;
	m_nFPSx100 = 0;
	m_nMotorStop = 0;
	m_nLastMDRSave = 0;
	m_nDiskMotorStop = 0;
	m_nLastDSKSave = 0;
	m_nHDActivity = 0;
	m_HDDPath[0] = '\0';
	m_nEsxProgressTime = 0;
	m_pEarSource = 0;
	m_pUSBInput = 0;
	m_bUSBSound = FALSE;
	m_bEarUSB = FALSE;
	m_nRepeatKey = 0;
	m_nRepeatNext = 0;
	m_nWarningFrames = 0;
	m_bSDOnUSB = FALSE;
	m_nUSBSDResult = 0;
	m_nSystemLast = 0;
	m_nDisplayHz = 0;
	m_nSystemRSSI = 0;
	m_nSystemRSSITime = 0;
	m_bPowerWarned = FALSE;
	m_nPowerCheckTime = 0;
	m_OptionWarning[0] = '\0';
	m_nSnetSaveFrames = 0;
	m_nRTCLast = 0;
	m_nCMOSBase[0] = m_nCMOSBase[1] = 0;
	m_nLastCMOSSave = 0;
	m_bRebootChoice = FALSE;
	m_bConfigRebootChoice = FALSE;
	m_bConfigTxtSaved = FALSE;
	m_bHDMISaved = FALSE;
	m_bVideoSaved = FALSE;
	m_bJackChoice = FALSE;
	m_nPiChoice = 0;
	m_nWebPiAction = 0;
	m_nWebPiTicks = 0;
	m_nHDMIScreen = 0;
	m_nRefreshMode = 0;
	m_bGenlock = FALSE;
	m_bHzTest = FALSE;
	m_bGenlockDirty = FALSE;
	m_nGenlockPPM = 0;
	m_bPi5CTSFixed = FALSE;
	m_nGenlockMachineMilliHz = 0;
	m_nDisplayMilliHz = 0;
	m_nDisplayExactMilliHz = 0;
	m_nRefreshTarget = 0;
	m_bRefreshInit = FALSE;
	m_bRefreshReady = FALSE;
	m_bRefreshChanged = FALSE;
	m_bHDMISafeBoot = FALSE;
	m_bCompositeBoot = FALSE;
	m_bHDMIBootKnown = FALSE;
	memset (&m_RefreshBoot, 0, sizeof m_RefreshBoot);
	memset (&m_RefreshEDID, 0, sizeof m_RefreshEDID);
	m_nHDMIStart = 0;
	m_nHDMILeft = 0;
	m_nRescueStart = 0;
	m_nRescueHeld = 0;
	m_bRescueDone = TRUE;			// (hasta Run)
	m_bRescueShift = FALSE;
	memset (m_KeyMatrix, 0, sizeof m_KeyMatrix);
	m_MIDIOut = GetMIDIOutOption (m_Options.GetAppOptionString ("midi", "0"));
	m_pMIDISerial = 0;
	m_WiFiStep = WiFiStepNone;
	m_pWiFiConfig = 0;
	m_WiFiSSID[0] = '\0';
	m_bWiFiHidden = FALSE;
	m_WiFiCountry[0] = '\0';
	m_nWiFiScan = 0;
	m_bWiFiScanOK = FALSE;
	m_pWiFiScanError = "";
	m_bModelChoice = FALSE;
	m_SuggestedModel = Model48K;
	m_bDiskChoice = FALSE;
	m_bNewDisk720 = FALSE;
#ifdef ARM_ALLOW_MULTI_CORE
	m_pVideoCore = 0;
	m_pCores = 0;
#endif
	m_bInFrame = FALSE;
	m_nCPULast = 0;
	m_nCPUTime = 0;
	m_nSharedUs = 0;
	m_nCore0Time = 0;
	m_nFrameStart = 0;
	m_DSKPath[0][0] = m_DSKPath[1][0] = '\0';
	m_SAMPath[0][0] = m_SAMPath[1][0] = '\0';
	m_SAMHDDPath[0] = '\0';
	for (unsigned i = 0; i < BETA_DRIVES; i++)
	{
		m_TRDPath[i][0] = '\0';
	}
	m_bKeyDebug = FALSE;
	m_nSkippedFrames = 0;
	for (unsigned i = 0; i < 8; i++)
	{
		m_LastReport[i] = 0;
	}
	m_BorderSize = BorderFull;
	m_RecreatedMode = RecreatedOff;
	m_bLogitechFn = FALSE;
	m_bLogitechRestore = FALSE;
	m_nLogitechQueueIn = 0;
	m_nLogitechQueueOut = 0;
	for (unsigned i = 0; i < MAX_KEYBOARDS; i++)
	{
		m_bLogitech[i] = FALSE;
		m_bLogitechResend[i] = FALSE;
		m_nLogitechLastReport[i] = 0;
		m_nLogitechDevice[i] = 1;
		m_nLogitechTries[i] = 0;
		m_nLogitechRetryAt[i] = 0;
		m_nLogitechGen[i] = 0;
		m_nLogitechErrors[i] = 0;
		m_pLogitechEndpoint[i] = 0;
		m_pLogitechBuffer[i] = 0;
	}
	m_bScanlines = FALSE;
	m_RecreatedMode = RecreatedOff;
	m_bGPIOKeyboard = FALSE;
	m_bExtendedMode = FALSE;
	m_bWaitRelease = FALSE;
	m_bGPIOWasCaptured = FALSE;
	m_bPrevButton = FALSE;
	m_bPrevCombo = FALSE;
	m_nNMIReleased = 0;
	m_pResetButton = 0;
	m_nResetReleased = 0;
	m_pAudioGPIO = 0;
	m_bMonoAudio = FALSE;
	m_nVolume = 100;
	m_bMute = FALSE;
	memset (m_PrevGPIOMatrix, 0, sizeof m_PrevGPIOMatrix);
	s_pThis = this;
	CNetStats::s_pContext = NetStatsContext;
	CNetStats::s_pResent = &g_nZXTCPResent;
	CNetStats::s_pOutOfOrder = &g_nZXTCPOutOfOrder;

	for (unsigned i = 0; i < MAX_KEYBOARDS; i++)
	{
		m_pKeyboards[i] = 0;
	}

	m_pMouse = 0;

	for (unsigned i = 0; i < MAX_GAMEPADS; i++)
	{
		m_pGamePads[i] = 0;
		m_GamePadProps[i] = 0;
		m_PrevPadButtons[i] = 0;
		m_PrevPadJoy[i] = 0;
	}

	m_pFrozen = new TPixel[SCREEN_WIDTH * SCREEN_HEIGHT];
	m_pOverlay = new TPixel[SCREEN_WIDTH * SCREEN_HEIGHT];
	m_pTestWide = 0;
	m_pWork = new u8[WORK_BUFFER_SIZE];

	m_Message[0] = '\0';
	m_TapePath[0] = '\0';
	m_CartridgeName[0] = '\0';
	m_bSaveTZX = FALSE;
	m_nSnapFormat = 0;
	m_nIF1Mode = 2;
	for (unsigned i = 0; i < MICRODRIVES; i++)
	{
		m_MDRPath[i][0] = '\0';
	}
	m_bSaveTape = FALSE;
	m_ActLED.Blink (2);
}

CKernel::~CKernel (void)
{
	s_pThis = 0;
}

boolean CKernel::Initialize (void)
{
	// con el MIDI por el GPIO14 (el TX del puerto serie), el puerto es suyo
	// (StartMIDI) y el registro no va al puerto serie; con el pulsador de reset
	// en el GPIO14 (teclado del +3, ResetButtonPin), tampoco
	boolean bSerialFree = m_MIDIOut == MIDIOutGPIO14 || ResetButtonPin () == 14;
	boolean bOK = bSerialFree || m_Serial.Initialize (115200);

	if (bOK)
	{
		CDevice *pTarget = m_DeviceNameService.GetDevice (m_Options.GetLogDevice (), FALSE);
		if (pTarget == 0)
		{
			pTarget = bSerialFree ? (CDevice *) &m_NullLog : &m_Serial;
		}
		bOK = m_Logger.Initialize (pTarget);
	}

	if (bOK)
	{
		bOK = m_Interrupt.Initialize ();
	}

	if (bOK)
	{
		bOK = m_Timer.Initialize ();
	}

	if (bOK)
	{
		static const char *BorderOptions[BorderSizeCount] = {"none", "standard", "full", "huge"};
		const char *pBorder = m_Options.GetAppOptionString ("border", "full");
		for (unsigned i = 0; i < BorderSizeCount; i++)
		{
			if (strcasecmp (pBorder, BorderOptions[i]) == 0)
			{
				m_BorderSize = (TBorderSize) i;
			}
		}
		m_bScanlines = m_Options.GetAppOptionDecimal ("scanlines", 0) != 0;
		m_Video.SetIntegerScale (m_Options.GetAppOptionDecimal ("intscale", 0) != 0);
		m_nRefreshMode = RefreshModeFromString (m_Options.GetAppOptionString ("refresh", "0"));
		m_bGenlock = m_Options.GetAppOptionDecimal ("genlock", 0) == 1;

		bOK = m_Video.Initialize (m_BorderSize, m_bScanlines);
		if (!bOK)
		{
			m_Logger.Write (FromKernel, LogError, "Cannot initialize frame buffer");
		}
#ifdef ARM_ALLOW_MULTI_CORE
		else
		{
			// Cada núcleo, a lo suyo (cores.h): la máquina emulada va siempre
			// en el 2, y la ampliación de la imagen en el 1 (multicore=0 la
			// deja en el 0; en la Pi 5 la hace el HVS)
			CVideoCore *pVideoCore = 0;
#if RASPPI <= 4
			if (m_Options.GetAppOptionDecimal ("multicore", 1) != 0)
			{
				pVideoCore = new CVideoCore (&m_Video);
			}
#endif
			CCores *pCores = new CCores (pVideoCore);
			if (pCores->Start ())
			{
				m_pVideoCore = pVideoCore;
				m_pCores = pCores;
				m_Logger.Write (FromKernel, LogNotice, "Maquina en el nucleo 2%s",
						pVideoCore != 0 ? ", imagen en el 1" : "");
			}
			else
			{
				// (todo en el 0; sin borrarlos, por si alguno sí arrancó)
				m_Logger.Write (FromKernel, LogWarning, "No arrancan los otros nucleos");
			}
		}
#endif
	}

	// La tarjeta SD no es imprescindible: sin ella no hay cintas, pero el
	// emulador arranca. Se mira antes que el USB: sin ella, el disco USB (un
	// pincho o un lector de tarjetas) hace de SD, y mientras el USB lo busca
	// (con un lector puede tardar varios segundos) se avisa en la pantalla
	boolean bSDCard = FALSE;
	if (bOK)
	{
		bSDCard =    m_EMMC.Initialize ()
			  && f_mount (&m_FileSystem, "SD:", 1) == FR_OK;
		if (!bSDCard)
		{
			m_Logger.Write (FromKernel, LogWarning, "Cannot mount SD card");
			ShowUSBSearch (0);
		}
	}

	if (bOK)
	{
		bOK = m_USBHCI.Initialize ();
	}

	if (bOK)
	{
		bOK = m_GPIOManager.Initialize ();
	}

	if (bOK)
	{
		if (bSDCard)
		{
			m_bSDMounted = TRUE;
		}
		else
		{
			m_bSDMounted = MountUSBAsSD ();
			m_bSDOnUSB = m_bSDMounted;
		}
	}

	if (bOK)
	{
		m_pSpectrum = new CSpectrum (&m_Keyboard, &m_Tape);
		m_pMachine = m_pSpectrum;
		bOK = m_pSpectrum != 0;
	}

	if (bOK)
	{
		SetFileTypes (m_pMachine->GetFileTypes ());	// navegador, web y ZIP
		m_Input.SetMachineInput (m_pMachine->GetInput ());
	}

	if (bOK)
	{
		m_Video.SetFont (m_pSpectrum->GetROMFont ());
		ParseOptions ();
	}

	return bOK;
}

// Las Pi 1 Model A y Model B (las de antes del B+) tienen el conector GPIO de
// 26 pines; todas las demás, el de 40
boolean CKernel::HasGPIO26Pins (void)
{
	switch (CMachineInfo::Get ()->GetMachineModel ())
	{
	case MachineModelA:
	case MachineModelBRelease1MB256:
	case MachineModelBRelease2MB256:
	case MachineModelBRelease2MB512:
		return TRUE;

	default:
		return FALSE;
	}
}

// Entre FatFs y el disco USB que hace de SD: las lecturas y escrituras van
// por un búfer propio (del heap, alineado a 64) cuando el de FatFs no
// está alineado a la línea de caché o está en la zona del kernel (los
// estáticos): el xHCI de Circle (Pi 4 y 5) hace la DMA directamente en el
// búfer que recibe y espera que esté encima de MEM_KERNEL_END (un assert en
// xhciendpoint.cpp), y con un búfer estático la Pi 5 se quedaba colgada al
// arrancar desde un lector USB (se veía con el registro en la pantalla del
// arranque: la tarjeta se montaba y el arranque se paraba en las primeras
// lecturas)

CUSBDiskAdapter::CUSBDiskAdapter (CDevice *pDisk)
:	m_pDisk (pDisk),
	m_pBuffer (0),
	m_nBufferSize (0),
	m_ullOffset (0)
{
}

u8 *CUSBDiskAdapter::GetBuffer (const void *pBuffer, size_t nCount)
{
	if (   ((uintptr) pBuffer & (DATA_CACHE_LINE_LENGTH_MAX - 1)) == 0
	    && (nCount & (DATA_CACHE_LINE_LENGTH_MAX - 1)) == 0
	    && (uintptr) pBuffer > MEM_KERNEL_END)
	{
		return 0;			// ese mismo vale
	}
	if (m_nBufferSize < nCount)
	{
		delete [] m_pBuffer;
		m_nBufferSize = (nCount + 4095) & ~4095;
		m_pBuffer = new u8[m_nBufferSize];	// (los bloques del heap van alineados a 64)
	}
	return m_pBuffer;
}

int CUSBDiskAdapter::Read (void *pBuffer, size_t nCount)
{
	u8 *pOwn = GetBuffer (pBuffer, nCount);
	int nResult = m_pDisk->Read (pOwn != 0 ? pOwn : pBuffer, nCount);
	if (nResult > 0 && pOwn != 0)
	{
		memcpy (pBuffer, pOwn, nResult);
	}
	m_ullOffset += nCount;
	return nResult;
}

int CUSBDiskAdapter::Write (const void *pBuffer, size_t nCount)
{
	u8 *pOwn = GetBuffer (pBuffer, nCount);
	if (pOwn != 0)
	{
		memcpy (pOwn, pBuffer, nCount);
	}
	int nResult = m_pDisk->Write (pOwn != 0 ? pOwn : pBuffer, nCount);
	m_ullOffset += nCount;
	return nResult;
}

u64 CUSBDiskAdapter::Seek (u64 ullOffset)
{
	m_ullOffset = ullOffset;
	return m_pDisk->Seek (ullOffset);
}

u64 CUSBDiskAdapter::GetSize (void) const
{
	return m_pDisk->GetSize ();
}

int CUSBDiskAdapter::IOCtl (unsigned long ulCmd, void *pData)
{
	return m_pDisk->IOCtl (ulCmd, pData);
}

// Sin microSD (arranque desde un pincho USB): el primer disco USB hace de
// SD:. FatFs busca la unidad SD: con el nombre "emmc1", así que el pincho se
// apunta también con ese nombre, y todo lo que usa SD:/... (ajustes, ROMs,
// WiFi, juegos) va al pincho sin cambiar nada más.
// webedit=: 1 (sí), ro (solo ver) o 0 (no), como lo quiere CNetworkManager
static unsigned WebEditValue (const char *pValue)
{
	return strcmp (pValue, "0") == 0 ? 0 : (strcasecmp (pValue, "ro") == 0 ? 1 : 2);
}

static void USBDiskRemoved (CDevice *pDevice, void *pContext)
{
	CDeviceNameService::Get ()->RemoveDevice ("emmc1", TRUE);	// no dejarlo apuntando a nada
}

// Sin microSD, mientras se busca el disco USB que hace de SD: un aviso en el
// centro de la pantalla en vez de dejarla en negro (aún no hay máquina ni
// traducciones: el texto en castellano o, con otro lang=, en inglés, y la
// letra de la ROM del 48K). nSeconds: los que quedan (0: no se dice)
void CKernel::ShowUSBSearch (unsigned nSeconds)
{
	static TPixel Screen[SCREEN_WIDTH * SCREEN_HEIGHT];
	boolean bSpanish = strcmp (m_Options.GetAppOptionString ("lang", "es"), "es") == 0;
	CString Text (bSpanish ? "Buscando la tarjeta en el USB..." : "Looking for the card on USB...");
	if (nSeconds != 0)
	{
		CString Seconds;
		Seconds.Format (" %u", nSeconds);
		Text.Append (Seconds);
	}
	m_Video.SetFont (rom_48 + 0x3D00);
	m_Video.FillRect (Screen, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 0);
	int x = (SCREEN_WIDTH - 8 * (int) Text.GetLength ()) / 2;
	m_Video.DrawText (Screen, x > 0 ? x : 0, SCREEN_HEIGHT / 2 - 4, Text, 15, 0);
	ShowFrameNow (Screen);
}

boolean CKernel::MountUSBAsSD (void)
{
	CDeviceNameService *pNames = CDeviceNameService::Get ();
	CDevice *pDisk = pNames->GetDevice ("umsd1", TRUE);
	// hasta 10 s: los lectores de tarjetas y los discos lentos, y en la Pi 4/5
	// (xHCI) detrás de otros aparatos (el teclado de la Pi 400/500) tardan más
	unsigned nWaited = 0;
	while (pDisk == 0 && nWaited < 10000)
	{
		m_Timer.MsDelay (100);
		nWaited += 100;
		if (nWaited % 1000 == 0)
		{
			ShowUSBSearch (10 - nWaited / 1000);	// los segundos que quedan
		}
		m_USBHCI.UpdatePlugAndPlay ();
		pDisk = pNames->GetDevice ("umsd1", TRUE);
	}
	m_bUSBRescan = TRUE;		// teclados y mandos ya vistos aquí: que se miren en UpdateUSB
	if (pDisk == 0)
	{
		m_Logger.Write (FromKernel, LogWarning, "No SD card and no USB disk after %u ms", nWaited);
		m_nUSBSDResult = -1;
		return FALSE;
	}

	CDevice *pAdapter = new CUSBDiskAdapter (pDisk);
	pNames->AddDevice ("emmc1", pAdapter, TRUE);
	pDisk->RegisterRemovedHandler (USBDiskRemoved, 0);
	FRESULT Result = f_mount (&m_FileSystem, "SD:", 1);
	if (Result != FR_OK)
	{
		pNames->RemoveDevice ("emmc1", TRUE);
		m_Logger.Write (FromKernel, LogWarning, "Cannot mount USB disk as SD: (%d)", Result);
		m_nUSBSDResult = (int) Result;
		return FALSE;
	}
	m_Logger.Write (FromKernel, LogNotice, "No SD card: using the USB disk as SD: (after %u ms)", nWaited);
	return TRUE;
}

// Las opciones de las teclas que se pueden cambiar, en el orden de TRoleKey,
// y sus valores: ext (modo extendido), fire (disparo), ss (SYMBOL SHIFT),
// none (nada) y alt (el Alt de los atajos)
static const char *KeyRoleOptions[RoleKeyCount] = {"tabkey", "winkeys", "rctrlkey", "altgrkey"};

static int FindKeyRoleOption (const char *pKey)
{
	for (unsigned i = 0; i < RoleKeyCount; i++)
	{
		if (strcasecmp (pKey, KeyRoleOptions[i]) == 0)
		{
			return (int) i;
		}
	}
	return -1;
}

static TKeyRole ParseKeyRole (const char *pValue)
{
	return   strcasecmp (pValue, "fire") == 0 ? KeyRoleFire
	       : strcasecmp (pValue, "ss") == 0 ? KeyRoleSymbolShift
	       : strcasecmp (pValue, "none") == 0 ? KeyRoleNone
	       : strcasecmp (pValue, "alt") == 0 ? KeyRoleAlt : KeyRoleExtended;
}

// ulatiming=: la INT de los 128K y el +2
static TINTTiming ParseINTTiming (const char *pValue)
{
	return   strcmp (pValue, "late") == 0 ? INTTimingLate
	       : strcmp (pValue, "early") == 0 ? INTTimingEarly : INTTimingAuto;
}

// kbdfire=, la opción de antes (hasta la 1.14)
static TKbdFire ParseKbdFire (const char *pValue)
{
	return   strcasecmp (pValue, "rctrl") == 0 ? KbdFireRightCtrl
	       : strcasecmp (pValue, "none") == 0 ? KbdFireNone
	       : strcasecmp (pValue, "tab") == 0 ? KbdFireTab : KbdFireWindows;
}

// El valor de la opción de una tecla según kbdfire= (lo mismo que
// CZXKeyboard::SetKbdFire)
static const char *LegacyKeyRole (const char *pKbdFire, TRoleKey Key)
{
	static const char *Values[4][RoleKeyCount] =
	{	// tabkey  winkeys  rctrlkey  altgrkey
		{"ext",  "fire", "ss",   "fire"},	// win (y por defecto)
		{"ext",  "none", "fire", "fire"},	// rctrl
		{"ext",  "none", "ss",   "alt"},	// none
		{"fire", "ext",  "ss",   "fire"}	// tab
	};
	return Values[ParseKbdFire (pKbdFire)][Key];
}

void CKernel::ParseOptions (void)
{
	const char *pModel = m_Options.GetAppOptionString ("model", "128k");
	TModel Model = Model128K;
	const TModelInfo *pInfo = FindModel (pModel);
	if (pInfo != 0)
	{
		Model = pInfo->Model;
	}
	else if (FindOtherModel (pModel) == OtherZX81Plus)
	{
		m_bStartZX81 = TRUE;		// el 128K, y la ZX81+ al empezar (Run)
	}
	else if (FindOtherModel (pModel) < OtherModelCount)
	{
		m_nStartOther = FindOtherModel (pModel);	// el ZX81, el ZX80, el Ace o el SAM, al empezar (Run)
	}
	m_bKiosk = m_Options.GetAppOptionDecimal ("kiosk", 0) == 1;	// (modo kiosco: kernelautorun.cpp)

	// Idioma (lang=, SD:/locales): antes de los avisos de las opciones
	SetupLanguages ();
	SetupHardDiskList ();
	SetupROMLists ();

	// Ficheros y carpetas que no se muestran en el selector ni en la web
	m_Exclusions.Load ();

	// Opciones de cmdline.txt mal escritas (se avisa al arrancar)
	CheckCmdLine ();

	// ROMs de la carpeta roms de la SD (todas salvo las del 48K y el 128K)
	LoadROMs ();

	// divMMC con esxDOS: divmmc=esxdos (ROM en roms/esxmmc.bin o romesx=); o
	// divIDE: divmmc=divide (ROM en roms/esxide.bin)
	m_pSpectrum->SetDivIDE (strcasecmp (m_Options.GetAppOptionString ("divmmc", "0"), "divide") == 0);
#ifdef ZX_TEST_DIVMMC
	if (TRUE)		// solo pruebas en QEMU (no lee cmdline.txt)
#else
	if (   strcasecmp (m_Options.GetAppOptionString ("divmmc", "0"), "esxdos") == 0
	    || m_pSpectrum->IsDivIDE ())
#endif
	{
		const u8 *pESX = LoadDivMMCROM ();
		if (pESX != 0)
		{
			m_pSpectrum->SetDivMMCROM (pESX);
			LoadDivMMCTimexROM ();
			m_pSpectrum->SetDivMMCEnabled (TRUE);
			m_Logger.Write (FromKernel, LogNotice, m_pSpectrum->IsDivIDE () ? "divIDE con esxDOS" : "divMMC con esxDOS");
		}
		else
		{
			m_MissingROMs.Append (m_MissingROMs.GetLength () > 0 ? " esxDOS" : "esxDOS");
		}
	}

	// Spectranet: spectranet=1
	InitSpectranet ();

	if (!m_pSpectrum->IsModelAvailable (Model))
	{
		m_Logger.Write (FromKernel, LogWarning, "Falta la ROM de %s: se arranca en 48K",
				MachineTiming[Model].pName);
		Model = Model48K;
	}
	// ULA de los TK (antes de elegir el modelo: de ella dependen sus tiempos)
	{
		const char *pULA = m_Options.GetAppOptionString ("tkula", "50");
		m_pSpectrum->SetTKULA (strcasecmp (pULA, "60") == 0 ? TKULA60Hz
				       : strcasecmp (pULA, "ferranti") == 0 ? TKULAFerranti : TKULA50Hz);
	}
	m_pSpectrum->SetModel (Model);
	// la SMUC del Scorpion, antes de montar el disco duro (es suyo)
	m_pSpectrum->SetSMUC (m_Options.GetAppOptionDecimal ("smuc", 0) != 0);

	// Tarjeta SD: hdd=hdd/imagen.vhd. Con divmmc=esxdos y sin hdd=, se usa
	// hdd/esxdos.img (la tarjeta de esxDOS que viene en la SD)
	const char *pHDD = m_Options.GetAppOptionString ("hdd", "");
	if (strcmp (pHDD, "none") == 0 || strcmp (pHDD, "0") == 0)
	{
		pHDD = "";			// "ninguno" en la configuración
	}
	SetupEsxFolder ();
	if (*pHDD == '\0' && m_pSpectrum->IsDivMMCActive ())
	{
		if (m_EsxFolder.IsEnabled ())
		{
			EsxCheckSystem ();		// el sistema de esxDOS de esta versión
			EsxFolderToImage (FALSE);	// crea o pone al día la imagen
		}
		FILINFO Info;
		if (f_stat ("SD:/hdd/esxdos.img", &Info) == FR_OK)
		{
			pHDD = "hdd/esxdos.img";
		}
	}
	if (*pHDD != '\0' && m_bSDMounted)
	{
		CString Path;
		Path.Format (strncmp (pHDD, "SD:", 3) == 0 ? "%s" : "SD:/%s", pHDD);
		MountHardDisk (Path, TRUE);
	}

	// Aceleración de cargadores (como en Fuse), en carga rápida e instantánea
	m_pSpectrum->SetLoaderAcceleration (m_Options.GetAppOptionDecimal ("tapeaccel", 1) != 0);
	m_pSpectrum->SetDiskAcceleration (m_Options.GetAppOptionDecimal ("diskaccel", 0) != 0);

	const char *pTape = m_Options.GetAppOptionString ("tape", "flash");
	if (strcasecmp (pTape, "flash") == 0)
	{
		m_pSpectrum->SetTapeMode (TapeModeFlash);
	}
	else if (strcasecmp (pTape, "normal") == 0)
	{
		m_pSpectrum->SetTapeMode (TapeModeNormal);
	}
	else
	{
		m_pSpectrum->SetTapeMode (TapeModeFast);
	}

	const char *const *JoyOptions = JoystickKeys;
	// Sonido: reparto estéreo del AY y sonido de la carga
	static const char *StereoOptions[AYStereoModeCount] = {"abc", "acb", "bac", "mono"};
	const char *pStereo = m_Options.GetAppOptionString ("aystereo", "abc");
	for (unsigned i = 0; i < AYStereoModeCount; i++)
	{
		if (strcasecmp (pStereo, StereoOptions[i]) == 0)
		{
			m_pSpectrum->GetAY ()->SetStereoMode ((TAYStereoMode) i);
		}
	}
	m_pMachine->GetAudio ()->SetTapeSound (m_Options.GetAppOptionDecimal ("tapesound", 1) != 0);
	SetVolume (m_Options.GetAppOptionDecimal ("volume", 100));
	m_pMachine->GetAudio ()->SetBeeperFilter (m_Options.GetAppOptionDecimal ("beeperfilter", 1) != 0);
	strncpy (m_Speaker, m_Options.GetAppOptionString ("speaker", "auto"), sizeof m_Speaker - 1);
	m_Speaker[sizeof m_Speaker - 1] = '\0';
	ApplySpeaker ();

	// Indicadores de unidad (D, H, M1-M8, grabación): sí por defecto
	m_bIndicators = m_Options.GetAppOptionDecimal ("indicators", 1) != 0;

	// F5: NMI (por defecto) o navegador de ficheros; Alt+F5 hace lo otro
	m_bF5Files = strcasecmp (m_Options.GetAppOptionString ("f5", "nmi"), "files") == 0;

	// Sensibilidad del ratón (Kempston Mouse): 10-200 %
	m_Keyboard.SetMouseSensitivity (m_Options.GetAppOptionDecimal ("mousesens", 100));

	// Cursores del PC: both (por defecto), keys o joystick
	const char *pCursors = m_Options.GetAppOptionString ("cursors", "both");
	m_Keyboard.SetCursorMode (strcasecmp (pCursors, "keys") == 0 ? CursorKeysOnly
				  : (strcasecmp (pCursors, "joystick") == 0 ? CursorJoystickOnly : CursorBoth));

	// Lo que hacen TAB, las teclas Windows, el Ctrl derecho y AltGr (tabkey=,
	// winkeys=, rctrlkey=, altgrkey=); sin ellas, lo que decía kbdfire= (la
	// opción de antes; por defecto, win: TAB modo extendido y Windows y AltGr
	// disparo)
	const char *pKbdFire = m_Options.GetAppOptionString ("kbdfire", "win");
	m_Keyboard.SetKbdFire (ParseKbdFire (pKbdFire));
	for (unsigned i = 0; i < RoleKeyCount; i++)
	{
		const char *pRole = m_Options.GetAppOptionString (KeyRoleOptions[i], 0);
		if (pRole != 0)
		{
			m_Keyboard.SetKeyRole ((TRoleKey) i, ParseKeyRole (pRole));
		}
	}

	// Teclado Issue 2/3 y velocidad inicial
	m_pSpectrum->SetIssue2 (m_Options.GetAppOptionDecimal ("issue", 3) == 2);
	m_pSpectrum->SetAYInterface (m_Options.GetAppOptionDecimal ("ay48", 0) != 0);
	m_pSpectrum->SetPentagonPortFF (m_Options.GetAppOptionDecimal ("pentff", 0) != 0);
	m_pSpectrum->SetCovox (m_Options.GetAppOptionDecimal ("covox", 0) != 0);
	m_pSpectrum->SetGeneralSound (m_Options.GetAppOptionDecimal ("gs", 0));
	m_pSpectrum->SetSoundriveModels (ModelMaskFromList (m_Options.GetAppOptionString ("soundrive", "0"), ModelCanSoundrive));
	m_pSpectrum->SetSoundriveMode (m_Options.GetAppOptionDecimal ("sdmode", 1));
	m_pSpectrum->SetSpecDrumModels (ModelMaskFromList (m_Options.GetAppOptionString ("specdrum", "0"), ModelCanSpecDrum));
	m_pSpectrum->SetPentagonTurbo (m_Options.GetAppOptionDecimal ("pentturbo", 0) != 0);
	m_pSpectrum->SetTKMEM (m_Options.GetAppOptionDecimal ("tkmem", 0) != 0);
	m_pSpectrum->SetTKShadow (m_Options.GetAppOptionDecimal ("tkshadow", 0) != 0);
	m_bTKTurbo = m_Options.GetAppOptionDecimal ("tkturbo", 0) != 0;
	m_pSpectrum->SetScorpionTurbo (m_Options.GetAppOptionDecimal ("scorpturbo", 0) != 0);
	m_pSpectrum->SetScorpionProfROM (m_Options.GetAppOptionDecimal ("scorpprof", 0) != 0);
	m_pSpectrum->SetGluk (m_Options.GetAppOptionDecimal ("gluk", 1) != 0);
	m_pSpectrum->SetTurboSoundModels (ModelMaskFromList (m_Options.GetAppOptionString ("turbosound", "0")));
	m_pSpectrum->SetTSFMModels (ModelMaskFromList (m_Options.GetAppOptionString ("tsfm", "0")));
	m_pSpectrum->SetBeta128Models (ModelMaskFromList (m_Options.GetAppOptionString ("beta128", "0"), ModelCanBeta));
	unsigned nSpeed = m_Options.GetAppOptionDecimal ("speed", 1);
	for (unsigned i = 0; i < sizeof Speeds / sizeof Speeds[0]; i++)
	{
		if (Speeds[i] == nSpeed)
		{
			m_nSpeed = nSpeed;
		}
	}

	// ULAplus (64 colores); ulaplus=0 lo desactiva
	m_pSpectrum->SetULAplusEnabled (m_Options.GetAppOptionDecimal ("ulaplus", 1) != 0);
	// efecto nieve del 16K, 48K, 128K y +2; snow=0 lo quita
	m_pSpectrum->SetSnowEnabled (m_Options.GetAppOptionDecimal ("snow", 1) != 0);
	// la INT de los 128K y el +2, temprana o tardía
	m_pSpectrum->SetINTTiming (ParseINTTiming (m_Options.GetAppOptionString ("ulatiming", "auto")));
	m_pSpectrum->SetPureBlack (m_Options.GetAppOptionDecimal ("pureblack", 0) != 0);
	m_pSpectrum->SetInvesBrightError (m_Options.GetAppOptionDecimal ("invesbright", 0) != 0);
	m_pSpectrum->SetSpectrumCartridge (m_Options.GetAppOptionDecimal ("spectrumcart", 0) != 0);
	// Spec256: los colores del juego u originales, la mezcla con los
	// atributos y los créditos al cargar
	m_pSpectrum->SetSpec256Original (m_Options.GetAppOptionDecimal ("spec256col", 0) != 0);
	m_pSpectrum->SetSpec256Mix (m_Options.GetAppOptionDecimal ("spec256mix", 1) != 0);
	m_bSpec256Credit = m_Options.GetAppOptionDecimal ("spec256credit", 1) != 0;

	// Recreated ZX: recreated=0 (por defecto: teclado normal sin ningún retardo),
	// auto (detección automática) o 1 (todos los teclados USB son Recreated)
	const char *pRecreated = m_Options.GetAppOptionString ("recreated", "auto");
	if (strcasecmp (pRecreated, "auto") == 0)
	{
		m_RecreatedMode = RecreatedAuto;
	}
	else if (strcmp (pRecreated, "1") == 0)
	{
		m_RecreatedMode = RecreatedForced;
	}
	else
	{
		m_RecreatedMode = RecreatedOff;
	}
	for (unsigned i = 0; i < MAX_KEYBOARDS; i++)
	{
		m_Recreated[i].Reset (m_RecreatedMode);
	}

	// Logitech K400 Plus: teclas F1-F12 sin Fn (ver SendLogitechFn)
	m_bLogitechFn = m_Options.GetAppOptionDecimal ("logifn", 0) != 0;

	// Interface 1: if1=auto (se conecta al insertar un cartucho), 1 (siempre), 0 (nunca)
	const char *pIF1 = m_Options.GetAppOptionString ("if1", "auto");
	m_nIF1Mode = strcmp (pIF1, "0") == 0 ? 0 : (strcmp (pIF1, "1") == 0 ? 1 : 2);
	m_pSpectrum->SetIF1Connected (m_nIF1Mode == 1);

	// RS232 y ZX Net del Interface 1 (rs232=0 / zxnet=0 los desactivan)
	m_IF1Link.Setup (m_Options.GetAppOptionDecimal ("rs232", 1) != 0,
			 m_Options.GetAppOptionDecimal ("zxnet", 1) != 0);
	m_pSpectrum->GetInterface1 ()->GetZXNet ()->GetSocket ()->SetTransport (&m_IF1Link);

	// Ampliación de memoria LEC (48K): lec=1 la conecta
	if (m_Options.GetAppOptionDecimal ("lec", 0) != 0)
	{
		m_pSpectrum->SetLECConnected (TRUE);
	}

	// Formatos de grabación
	m_bSaveTZX = strcasecmp (m_Options.GetAppOptionString ("savefmt", "tap"), "tzx") == 0;
	const char *pSnapFormat = m_Options.GetAppOptionString ("snapformat", "z80");
	m_nSnapFormat = strcasecmp (pSnapFormat, "sna") == 0 ? 1 : (strcasecmp (pSnapFormat, "szx") == 0 ? 2 : 0);

	// F2 en el navegador: renombrar, borrar, carpeta nueva (filechanges=0 lo quita)
	m_Menu.SetFileChanges (m_Options.GetAppOptionDecimal ("filechanges", 1) != 0);

	// Grabación con SAVE en la carpeta "saves" de la SD; savetrap=0 la desactiva
	if (m_bSDMounted && m_Options.GetAppOptionDecimal ("savetrap", 1) != 0)
	{
		m_pSpectrum->SetSaveHandler (this);
	}

	// Multiface: ROMs desde la SD; multiface=0 lo desactiva
	m_pSpectrum->SetMultifaceEnabled (m_Options.GetAppOptionDecimal ("multiface", 1) != 0);
	LoadMultifaceROMs ();
	LoadCMOS ();

	// Teclado real por GPIO (montaje de pastbytes): gpiokbd=48 (o 1, 128) para
	// los de 8 x 5 (48K, Spectrum+, 128, +2 gris), plus3 (o plus2a) para el del
	// +2A/+3 (13 x 11) y 0 para no usarlo
	// En las Pi 1 A y B (conector de 26 pines) no se puede montar: sus columnas
	// (GPIO 5, 6, 13, 19 y 26) no llegan al conector, y el 16 (LED ACT) y el 6
	// (reset del chip de USB y red del Model B) se usan dentro de la placa; si
	// se tocan, la Pi se puede quedar sin USB. Ahí, por defecto, ninguno
	// (gpiokbd= puesto a mano se respeta)
	const char *pGPIOKbd = m_Options.GetAppOptionString ("gpiokbd", HasGPIO26Pins () ? "0" : "48");
	if (HasGPIO26Pins () && strcmp (pGPIOKbd, "0") == 0)
	{
		m_Logger.Write (FromKernel, LogNotice, "26-pin GPIO header: no GPIO keyboard (gpiokbd=0)");
	}
	if (strcmp (pGPIOKbd, "0") != 0 && strcasecmp (pGPIOKbd, "off") != 0)
	{
		boolean bPlus3 =    strcasecmp (pGPIOKbd, "plus3") == 0 || strcasecmp (pGPIOKbd, "plus2a") == 0
				 || strcasecmp (pGPIOKbd, "+3") == 0 || strcasecmp (pGPIOKbd, "+2a") == 0;
		m_bGPIOKeyboard = m_GPIOKeyboard.Initialize (bPlus3 ? GPIOKeyboardPlus3 : GPIOKeyboard48);
	}

	const char *pJoy = m_Options.GetAppOptionString ("joystick", "kempston");
	const char *pJoy2 = m_Options.GetAppOptionString ("joystick2", "none");
	for (unsigned i = 0; i < JoystickModeCount; i++)
	{
		if (strcasecmp (pJoy, JoyOptions[i]) == 0)
		{
			m_Keyboard.SetJoystickMode ((TJoystickMode) i);
		}
		if (strcasecmp (pJoy2, JoyOptions[i]) == 0)
		{
			m_Keyboard.SetJoystickMode2 ((TJoystickMode) i);
		}
	}
	if (!CZXKeyboard::CanCombine (m_Keyboard.GetJoystickMode (), m_Keyboard.GetJoystickMode2 ()))
	{
		m_Keyboard.SetJoystickMode2 (JoystickNone);	// no pueden ir juntos
	}

	LoadSettings ();
	UpdatePadPlayers ();
}

boolean CKernel::InitSound (const char *pDevice)
{
	m_bUSBSound = strcmp (pDevice, "sndusb") == 0;
	if (m_bUSBSound)
	{
#if RASPPI >= 4
		// tarjeta de sonido USB; con ear=usb, la misma tarjeta da la entrada
		m_pSound = new CUSBSoundBaseDevice (AUDIO_SAMPLE_RATE,
						    m_bEarUSB ? CUSBSoundBaseDevice::DeviceModeTXRX
							      : CUSBSoundBaseDevice::DeviceModeTXOnly);
		m_pSoundName = "USB";
#else
		// Circle solo tiene sonido USB en la Pi 4/400 (controlador xHCI)
		m_Logger.Write (FromKernel, LogWarning, "sndusb: solo en la Pi 4/400");
		m_bUSBSound = FALSE;
		return FALSE;
#endif
	}
	else if (strcmp (pDevice, "sndpwm") == 0)
	{
#if RASPPI >= 5
		// La Pi 5 no tiene jack: Circle saca el PWM por el GPIO12 y el GPIO13
		// del conector, que son líneas del teclado por GPIO (el 13 es una
		// columna: con el PWM sonando parecían teclas pulsándose sin parar)
		if (m_bGPIOKeyboard)
		{
			m_Logger.Write (FromKernel, LogWarning,
					"sndpwm: GPIO12/13 are used by the GPIO keyboard (gpiokbd=0 to use PWM)");
			return FALSE;
		}
		m_pSound = new CPWMSoundBaseDevice (&m_Interrupt, AUDIO_SAMPLE_RATE, SOUND_CHUNK_SIZE);
		m_pSoundName = N_("PWM (GPIO12 y GPIO13)");
#else
		m_pSound = new CPWMSoundBaseDevice (&m_Interrupt, AUDIO_SAMPLE_RATE, SOUND_CHUNK_SIZE);
		m_pSoundName = N_("PWM (jack 3,5 mm)");
#endif
	}
	else
	{
		m_pSound = new CHDMISoundBaseDevice (&m_Interrupt, AUDIO_SAMPLE_RATE, SOUND_CHUNK_SIZE);
		m_pSoundName = "HDMI";
		m_bPi5CTSFixed = FALSE;		// (Pi 5: su CTS, en RefreshPoll)
	}

	if (   m_pSound == 0
	    || !m_pSound->AllocateQueue (SOUND_QUEUE_MS))
	{
		delete m_pSound;
		m_pSound = 0;
		return FALSE;
	}

	m_pSound->SetWriteFormat (SoundFormatSigned16, 2);

	// Un poco de silencio inicial para no quedarse sin datos al arrancar
	static s16 Silence[SOUND_TARGET_FRAMES * 2];
	memset (Silence, 0, sizeof Silence);
	m_pSound->Write (Silence, sizeof Silence);

	if (!m_pSound->Start ())
	{
		delete m_pSound;
		m_pSound = 0;
		return FALSE;
	}

	// Con PWM, la señal se copia también al GPIO12 (pin 32) para sacar el audio
	// por el conector (Pi Zero sin jack, carcasas...). El GPIO12 es el canal 1 del
	// PWM0; como en unos modelos es el izquierdo y en otros el derecho, el sonido
	// pasa a ser mono. En la Pi 4 el audio usa el PWM1, que no llega al conector.
	if (   strcmp (pDevice, "sndpwm") == 0
	    && m_Options.GetAppOptionDecimal ("gpioaudio", 1) != 0
	    && !(m_bGPIOKeyboard && m_GPIOKeyboard.GetType () == GPIOKeyboardPlus3))	// usa el GPIO12
	{
#if RASPPI <= 3
		m_pAudioGPIO = new CGPIOPin (12, GPIOModeAlternateFunction0);
		m_bMonoAudio = TRUE;
		m_pSoundName = N_("PWM (jack y GPIO12, mono)");
#else
		m_Logger.Write (FromKernel, LogWarning, "GPIO12 audio not available on this model");
#endif
	}

	return TRUE;
}

void CKernel::KeyStatusHandlerRaw (unsigned char ucModifiers, const unsigned char RawKeys[6],
				   void *pArg)
{
	if (s_pThis == 0)
	{
		return;
	}

	s_pThis->m_LastReport[0] = ucModifiers;
	for (unsigned i = 0; i < 6; i++)
	{
		s_pThis->m_LastReport[1 + i] = RawKeys[i];
	}
	// Teclas para el Spectrum (letras, números, ENTER, espacio, símbolos y
	// cursores; no las de función del emulador ni con un menú abierto): ver
	// IsTyping
	if (!s_pThis->m_Input.IsCaptured ())
	{
		for (unsigned i = 0; i < 6; i++)
		{
			u8 k = RawKeys[i];
			if ((k >= 0x04 && k <= 0x38) || (k >= 0x4F && k <= 0x52))
			{
				s_pThis->m_nLastKeyTime = CTimer::GetClockTicks64 ();
				break;
			}
		}
	}

	unsigned nIndex = (unsigned) (uintptr) pArg;
	if (s_pThis->m_nLogSD >= 2)
	{
		s_pThis->LogKeyReport (nIndex, ucModifiers, RawKeys);
	}
	if (nIndex >= MAX_KEYBOARDS)
	{
		s_pThis->m_Input.UpdateFromReport (ucModifiers, RawKeys);
		return;
	}

	// Logitech: la primera tecla tras un rato sin ninguna puede ser la del
	// despertar del teclado, que olvida el ajuste de las teclas F
	unsigned nNow = CTimer::GetClockTicks ();
	if (   s_pThis->m_bLogitech[nIndex]
	    && nNow - s_pThis->m_nLogitechLastReport[nIndex] > LOGITECH_IDLE_US)
	{
		s_pThis->m_bLogitechResend[nIndex] = TRUE;
		s_pThis->m_nLogitechTries[nIndex] = 0;
	}
	s_pThis->m_nLogitechLastReport[nIndex] = nNow;

	// El detector del Recreated ZX decide qué informes llegan como teclado
	// normal; con varios teclados, las teclas de cada uno se juntan
	CRecreatedKeyboard::TOutput Out;
	s_pThis->m_Recreated[nIndex].ProcessReport (ucModifiers, RawKeys, CTimer::GetClockTicks (), &Out);
	for (unsigned i = 0; i < Out.nCount; i++)
	{
		s_pThis->m_Input.UpdateFromKeyboard (nIndex, Out.Modifiers[i], Out.Keys[i]);
	}
}

void CKernel::KeyboardRemovedHandler (CDevice *pDevice, void *pContext)
{
	if (s_pThis == 0)
	{
		return;
	}

	unsigned nIndex = (unsigned) (uintptr) pContext;
	if (nIndex < MAX_KEYBOARDS)
	{
		s_pThis->m_pKeyboards[nIndex] = 0;
		s_pThis->m_bLogitech[nIndex] = FALSE;
		s_pThis->m_bLogitechResend[nIndex] = FALSE;
		s_pThis->m_nLogitechRetryAt[nIndex] = 0;
		s_pThis->m_nLogitechGen[nIndex]++;	// (su lectura se para)
		s_pThis->m_Recreated[nIndex].Reset (s_pThis->m_RecreatedMode);
	}

	s_pThis->m_Input.ForgetKeyboard (nIndex);	// sus teclas se sueltan; las de los demás, no
}

// Logitech K400 Plus: de fábrica, la fila de arriba manda las funciones de
// navegación y multimedia, y F1-F12 van con Fn. En el PC lo cambia el programa
// de Logitech (Options; en Linux, Solaar: «fn-swap»), con una orden HID++ al
// teclado por su receptor Unifying, y el teclado la olvida al apagarse o
// dormirse. Con logifn=1 se manda aquí: al conectarlo y con la primera tecla
// tras LOGITECH_IDLE_US sin ninguna (al despertar); al cambiar la opción, en
// los dos sentidos.
//
// La orden: informe HID++ corto (0x10) para el aparato 1 del receptor, a la
// función FN_INVERSION (0x40A0) del K400 Plus, que es la 9 de su lista,
// función 1 (setFnInversion), y el valor: 10 01 09 19 00 = F1-F12 sin Fn;
// 10 01 09 18 01 = como viene (el último nibble del cuarto byte es solo el
// identificador del programa). Son los bytes de tres programas que lo hacen
// en el PC: k400_plus_conf (github.com/lenisko/k400_plus, Linux),
// fn_key_k400_for_logitech (github.com/sginne, Linux, de donde salen) y
// k400p-fn-lock-win (github.com/h8man, Windows, con hidapi: escribe en la
// colección 0xFF00/1 del receptor 046D:C52B). La interfaz HID++ del receptor
// (la 2) no tiene punto de salida: se manda con SET_REPORT (informe de salida
// 0x10), que es lo que hacen hidapi y hidraw al escribir en ella.
// La respuesta y los avisos del receptor (al despertar el teclado) se leen
// en kernellogitech.cpp.
void CKernel::SendLogitechFn (unsigned nIndex)
{
	if (m_pKeyboards[nIndex] == 0 || !m_bLogitech[nIndex])
	{
		return;
	}

	u8 Report[7];
	Report[0] = 0x10;			// HID++ corto
	Report[1] = m_nLogitechDevice[nIndex];	// aparato del receptor (1, o el del aviso)
	Report[2] = 0x09;			// FN_INVERSION en el K400 Plus
	Report[3] = m_bLogitechFn ? 0x19 : 0x18;	// función 1 (y el programa)
	Report[4] = m_bLogitechFn ? 0x00 : 0x01;
	Report[5] = 0x00;
	Report[6] = 0x00;

	m_nLogitechTries[nIndex]++;
	int nResult = SendLogitechReport (nIndex, Report);
	m_Logger.Write (FromKernel, LogNotice, "Logitech ukbd%u: F1-F12 %s (%d)",
			nIndex + 1, m_bLogitechFn ? "sin Fn" : "con Fn", nResult);
}

void CKernel::UpdateUSB (void)
{
	for (unsigned i = 0; i < MAX_KEYBOARDS; i++)
	{
		if (m_bLogitechResend[i])
		{
			m_bLogitechResend[i] = FALSE;
			// Sin la opción solo se manda al cambiarla (para volver a
			// como viene); al conectarlo o al despertar, nada
			if (m_bLogitechFn || m_bLogitechRestore)
			{
				SendLogitechFn (i);
			}
		}
	}
	m_bLogitechRestore = FALSE;
	LogitechPoll ();			// avisos del receptor y repeticiones

	if (m_bPadsChanged)
	{
		m_bPadsChanged = FALSE;
		UpdatePadPlayers ();
	}

	if (!m_USBHCI.UpdatePlugAndPlay () && !m_bUSBRescan)
	{
		return;
	}
	m_bUSBRescan = FALSE;

	for (unsigned i = 0; i < MAX_KEYBOARDS; i++)
	{
		if (m_pKeyboards[i] != 0)
		{
			continue;
		}

		CString Name;
		Name.Format ("ukbd%u", i + 1);

		CUSBKeyboardDevice *pKeyboard =
			(CUSBKeyboardDevice *) m_DeviceNameService.GetDevice (Name, FALSE);
		if (pKeyboard != 0)
		{
			pKeyboard->RegisterRemovedHandler (KeyboardRemovedHandler, (void *) (uintptr) i);
			m_Recreated[i].Reset (m_RecreatedMode);

			// El Recreated ZX Spectrum por cable USB se reconoce por su
			// VID:PID (0F39:0404, TG3 Electronics; dato de José Luis Sánchez)
			const TUSBDeviceDescriptor *pDesc = pKeyboard->GetDevice ()->GetDeviceDescriptor ();
			if (pDesc != 0 && pDesc->idVendor == RECREATED_VID && pDesc->idProduct == RECREATED_PID)
			{
				m_Recreated[i].ActivateByID ();
			}
			m_bLogitech[i] =    pDesc != 0 && pDesc->idVendor == LOGITECH_VID
					 && pDesc->idProduct == LOGITECH_UNIFYING_PID;
			m_bLogitechResend[i] = m_bLogitech[i];
			m_nLogitechLastReport[i] = CTimer::GetClockTicks ();
			pKeyboard->RegisterKeyStatusHandlerRaw (KeyStatusHandlerRaw, FALSE, (void *) (uintptr) i);
			m_pKeyboards[i] = pKeyboard;
			if (m_bLogitech[i])
			{
				LogitechAttach (i);	// la interfaz HID++ (kernellogitech.cpp)
			}

			char Port[USB_PORT_PATH_LEN];
			USBPortPath (pKeyboard->GetDevice (), Port, sizeof Port);
			m_Logger.Write (FromKernel, LogNotice, "Keyboard %s attached (USB port %s)", (const char *) Name,
					Port[0] != '\0' ? Port : "?");
		}
	}

	for (unsigned i = 0; i < MAX_GAMEPADS; i++)
	{
		if (m_pGamePads[i] != 0)
		{
			continue;
		}

		CUSBGamePadDevice *pGamePad =
			(CUSBGamePadDevice *) m_DeviceNameService.GetDevice ("upad", i + 1, FALSE);
		if (pGamePad == 0)
		{
			continue;
		}

		m_GamePadProps[i] = pGamePad->GetProperties ();
		m_PrevPadButtons[i] = 0;
		m_PrevPadJoy[i] = 0;
		const TUSBDeviceDescriptor *pPadDesc = pGamePad->GetDevice ()->GetDeviceDescriptor ();
		m_PadVID[i] = pPadDesc != 0 ? pPadDesc->idVendor : 0;
		m_PadPID[i] = pPadDesc != 0 ? pPadDesc->idProduct : 0;
		USBPortPath (pGamePad->GetDevice (), m_PadPort[i], sizeof m_PadPort[i]);
		m_PadLED[i] = 0xFF;			// la luz se pone al asignarle jugador
		m_PadProfile[i].SetDefault ((m_GamePadProps[i] & GamePadPropertyIsKnown) != 0);
		m_PadProfileMode[i] = 0xFF;		// el suyo, al asignarle jugador
		LoadPadAlias (i);
		m_pGamePads[i] = pGamePad;
		m_bPadsChanged = TRUE;

		pGamePad->RegisterRemovedHandler (GamePadRemovedHandler, (void *) (uintptr) i);
		pGamePad->RegisterStatusHandler (GamePadStatusHandler);


		const TGamePadState *pState = pGamePad->GetInitialState ();
		m_PadButtonCount[i] = pState != 0 ? pState->nbuttons : 0;
		m_Logger.Write (FromKernel, LogNotice, "Gamepad %u attached (%04x:%04x at USB port %s, %s mapping, "
				"%d buttons, %d axes, %d hats)", i + 1, m_PadVID[i], m_PadPID[i],
				m_PadPort[i][0] != '\0' ? m_PadPort[i] : "?",
				(m_GamePadProps[i] & GamePadPropertyIsKnown) ? "known" : "generic",
				pState->nbuttons, pState->naxes, pState->nhats);

		CString Message;
		Message.Format (T ("Mando %u conectado"), i + 1);
		ShowMessage (Message);
	}

	if (m_pMouse == 0)
	{
		CMouseDevice *pMouse = (CMouseDevice *) m_DeviceNameService.GetDevice ("mouse", 1, FALSE);
		if (pMouse != 0)
		{
			m_pMouse = pMouse;
			pMouse->RegisterRemovedHandler (MouseRemovedHandler, 0);
			pMouse->RegisterStatusHandler (MouseStatusHandler);
			m_Keyboard.SetMousePresent (TRUE);
			m_Settings.SetMousePresent (TRUE);

			m_Logger.Write (FromKernel, LogNotice, "Mouse attached");
			ShowMessage (  IsSAMActive () ? T ("Ratón conectado")
				     : m_Keyboard.GetJoystickMode () == JoystickKempston
				     ? T ("Ratón: inactivo con joystick Kempston")
				     : T ("Ratón Kempston conectado"));
		}
	}
}

void CKernel::MouseStatusHandler (unsigned nButtons, int nDX, int nDY, int nWheel)
{
	if (s_pThis != 0)
	{
		s_pThis->m_Keyboard.MouseUpdate (nButtons, nDX, nDY, nWheel);
	}
}

void CKernel::MouseRemovedHandler (CDevice *pDevice, void *pContext)
{
	if (s_pThis != 0)
	{
		s_pThis->m_pMouse = 0;
		s_pThis->m_Keyboard.SetMousePresent (FALSE);
		s_pThis->m_Settings.SetMousePresent (FALSE);
	}
}

// Fuera del centro más de un 40 % del recorrido
static int AxisDirection (const TGamePadState *pState, int nAxis)
{
	if (nAxis >= pState->naxes)
	{
		return 0;
	}

	int nMin = pState->axes[nAxis].minimum;
	int nMax = pState->axes[nAxis].maximum;
	if (nMax <= nMin)
	{
		return 0;
	}

	int nCenter = (nMin + nMax) / 2;
	int nThreshold = (nMax - nMin) * 2 / 10;	// 40 % de medio recorrido
	int nValue = pState->axes[nAxis].value;

	if (nValue < nCenter - nThreshold)	return -1;
	if (nValue > nCenter + nThreshold)	return 1;
	return 0;
}

void CKernel::GamePadStatusHandler (unsigned nDeviceIndex, const TGamePadState *pState)
{
	if (s_pThis == 0 || nDeviceIndex >= MAX_GAMEPADS || pState == 0)
	{
		return;
	}

	CKernel *pThis = s_pThis;
	unsigned nButtons = pState->buttons;
	u8 nJoy = 0;

	// Direcciones: el stick izquierdo y, en los genéricos, el primer "hat"
	// (la cruceta de los conocidos son botones: van por el perfil)
	boolean bKnown = (pThis->m_GamePadProps[nDeviceIndex] & GamePadPropertyIsKnown) != 0;
	if (!bKnown && pState->nhats > 0)
	{
		int nHat = pState->hats[0];	// 0 = arriba, en sentido horario; fuera de rango = centro
		if (nHat == 7 || nHat == 0 || nHat == 1)	nJoy |= JOY_UP;
		if (nHat >= 1 && nHat <= 3)			nJoy |= JOY_RIGHT;
		if (nHat >= 3 && nHat <= 5)			nJoy |= JOY_DOWN;
		if (nHat >= 5 && nHat <= 7)			nJoy |= JOY_LEFT;
	}
	int nAxisX = GamePadAxisLeftX;
	int nAxisY = GamePadAxisLeftY;
	if (!bKnown)
	{
		CPadProfile::StickAxes (pThis->m_PadVID[nDeviceIndex], pThis->m_PadPID[nDeviceIndex],
					pState->naxes, &nAxisX, &nAxisY);
	}
	int nX = AxisDirection (pState, nAxisX);
	int nY = AxisDirection (pState, nAxisY);
	if (nX < 0) nJoy |= JOY_LEFT;
	if (nX > 0) nJoy |= JOY_RIGHT;
	if (nY < 0) nJoy |= JOY_UP;
	if (nY > 0) nJoy |= JOY_DOWN;

	unsigned nOldButtons = pThis->m_PrevPadButtons[nDeviceIndex];

	// La lista de «Mando del jugador» abierta: un botón nuevo elige este
	// mando (y no navega ni juega)
	if (pThis->m_bPadPicking)
	{
		if ((nButtons & ~nOldButtons) != 0)
		{
			pThis->m_nPadPicked = nDeviceIndex;
		}
		pThis->m_PrevPadButtons[nDeviceIndex] = nButtons;
		pThis->m_PrevPadJoy[nDeviceIndex] = 0;
		pThis->m_Keyboard.SetGamePadState (nDeviceIndex, 0);
		return;
	}

	// "Botones del mando" abierto para este mando: sus botones solo marcan
	// su fila (ni juegan ni navegan)
	if ((int) nDeviceIndex == pThis->m_nPadEdit)
	{
		unsigned nNew = nButtons & ~nOldButtons;
		for (unsigned i = 0; i < 32 && nNew != 0; i++)
		{
			if (nNew & (1U << i))
			{
				pThis->m_nPadEditPressed = i + 1;
				break;
			}
		}
		pThis->m_PrevPadButtons[nDeviceIndex] = nButtons;
		pThis->m_Keyboard.SetGamePadState (nDeviceIndex, 0);
		return;
	}

	pThis->m_PadStickJoy[nDeviceIndex] = nJoy;		// para Alt+D

	// Los botones, por el perfil del mando (padprofile.cpp)
	TPadOutput Out;
	pThis->m_PadProfile[nDeviceIndex].Evaluate (nButtons, nOldButtons, &Out);
	u8 nStick = nJoy;
	nJoy |= Out.nJoy;

	// En los menús, L y R (LB y RB; en los genéricos, los botones 5 y 6)
	// cambian de página, y no cuentan para navegar
	u32 nL = bKnown ? GamePadButtonLB : BIT (4);
	u32 nR = bKnown ? GamePadButtonRB : BIT (5);
	u8 nNavJoy = nJoy;
	if (pThis->m_Input.IsCaptured ())
	{
		TPadOutput Nav;
		pThis->m_PadProfile[nDeviceIndex].Evaluate (nButtons & ~(nL | nR), nOldButtons & ~(nL | nR), &Nav);
		nNavJoy = nStick | Nav.nJoy;
		if ((nButtons & nL) && !(nOldButtons & nL))	pThis->m_Input.InjectKeyEvent (0x4B, 0);	// RePág
		if ((nButtons & nR) && !(nOldButtons & nR))	pThis->m_Input.InjectKeyEvent (0x4E, 0);	// AvPág
	}

	pThis->m_Keyboard.SetGamePadState (nDeviceIndex, nJoy);
	pThis->m_Keyboard.SetPadKeys (nDeviceIndex, Out.Matrix);	// teclas del Spectrum

	// «Probar mandos» abierta: los botones solo se ven (ni navegan ni hacen
	// nada); el mismo botón (o los mismos) 3 s, sale
	if (pThis->m_bPadTest)
	{
		pThis->m_PadTestJoy[nDeviceIndex] = nJoy;
		unsigned nNow = CTimer::GetClockTicks ();
		if (nButtons != pThis->m_PadTestHoldButtons[nDeviceIndex])
		{
			pThis->m_PadTestHoldButtons[nDeviceIndex] = nButtons;
			pThis->m_PadTestHoldStart[nDeviceIndex] = nNow;
		}
		else if (nButtons != 0 && nNow - pThis->m_PadTestHoldStart[nDeviceIndex] >= 3 * CLOCKHZ)
		{
			pThis->m_bPadTestQuit = TRUE;
			pThis->m_PadTestHoldButtons[nDeviceIndex] = 0;
		}
		pThis->m_PrevPadButtons[nDeviceIndex] = nButtons;
		pThis->m_PrevPadJoy[nDeviceIndex] = nJoy;
		return;
	}

	for (unsigned i = 0; i < Out.nPCKeys; i++)
	{
		pThis->m_Input.InjectKeyEvent (Out.PCKey[i], Out.PCMods[i]);	// teclas del emulador
	}

	// Pulsaciones nuevas
	u8 nOldJoy = pThis->m_PrevPadJoy[nDeviceIndex];
	if (Out.bNextJoy)
	{
		pThis->m_Input.InjectKeyEvent (pThis->m_Keyboard.GetPadPlayer (nDeviceIndex) == 1 ? KEY_PAD_SELECT2 : KEY_PAD_SELECT, 0);
	}

	if (pThis->m_Input.IsCaptured ())
	{
		// En los menús: cruceta = cursores, disparo = ENTER, disparo 2 = ESC
		u8 nNew = nNavJoy & ~nOldJoy;
		if (nNew & JOY_UP)	pThis->m_Input.InjectKeyEvent (HID_KEY_UP, 0);
		if (nNew & JOY_DOWN)	pThis->m_Input.InjectKeyEvent (HID_KEY_DOWN, 0);
		if (nNew & JOY_LEFT)	pThis->m_Input.InjectKeyEvent (HID_KEY_LEFT, 0);
		if (nNew & JOY_RIGHT)	pThis->m_Input.InjectKeyEvent (HID_KEY_RIGHT, 0);
		if (nNew & JOY_FIRE)	pThis->m_Input.InjectKeyEvent (HID_KEY_ENTER, 0);
		if (nNew & JOY_FIRE2)	pThis->m_Input.InjectKeyEvent (HID_KEY_ESC, 0);
	}
	else
	{
		if (Out.bMenu)
		{
			pThis->m_Input.InjectKeyEvent (HID_KEY_F1, 0);		// la ayuda
		}
		if (Out.bSettings)
		{
			pThis->m_Input.InjectKeyEvent (KEY_PAD_SETTINGS, 0);	// la configuración (Start)
		}
		if (Out.bFiles)
		{
			pThis->m_Input.InjectKeyEvent (KEY_PAD_FILES, 0);	// los ficheros (Select)
		}
	}

	pThis->m_PrevPadButtons[nDeviceIndex] = nButtons;
	pThis->m_PrevPadJoy[nDeviceIndex] = pThis->m_Input.IsCaptured () ? nNavJoy : nJoy;
}

void CKernel::GamePadRemovedHandler (CDevice *pDevice, void *pContext)
{
	if (s_pThis == 0)
	{
		return;
	}

	unsigned nIndex = (unsigned) (uintptr) pContext;
	if (nIndex < MAX_GAMEPADS)
	{
		s_pThis->m_pGamePads[nIndex] = 0;
		s_pThis->m_Keyboard.SetGamePadState (nIndex, 0);
		static const u8 NoKeys[8] = {0};
		s_pThis->m_Keyboard.SetPadKeys (nIndex, NoKeys);
		s_pThis->m_bPadsChanged = TRUE;		// se reparte en UpdateUSB
	}
}

// El perfil de un mando para un tipo de joystick: joysticks/VVVV-PPPP/ y,
// dentro, <tipo>.txt (el de ese tipo) o, si activo.txt dice
// "<tipo> = <nombre>", <tipo>-<nombre>.txt. Sin fichero, el de siempre.
void CKernel::LoadPadProfile (unsigned nPad, TJoystickMode Mode)
{
	boolean bKnown = (m_GamePadProps[nPad] & GamePadPropertyIsKnown) != 0;
	CPadProfile Profile;
	Profile.SetDefault (bKnown);
	m_PadProfileMode[nPad] = (u8) Mode;

	CString Dir;
	Dir.Format ("SD:/joysticks/%04x-%04x", m_PadVID[nPad], m_PadPID[nPad]);
	const char *const *Types = JoystickKeys;		// como joystick=
	const char *pType = Types[Mode % JoystickModeCount];

	// el perfil activo de este tipo (activo.txt)
	static char Buffer[4096] CACHE_ALIGN;
	FIL File;
	UINT nRead = 0;
	CString Path;
	Path.Format ("%s/activo.txt", (const char *) Dir);
	if (f_open (&File, Path, FA_READ) == FR_OK)
	{
		f_read (&File, Buffer, sizeof Buffer, &nRead);
		f_close (&File);
	}
	char Name[64];
	CPadProfile::ActiveFile (Buffer, nRead, pType, Name, sizeof Name);
	Path.Format ("%s/%s", (const char *) Dir, Name);
	if (f_open (&File, Path, FA_READ) == FR_OK)
	{
		nRead = 0;
		f_read (&File, Buffer, sizeof Buffer, &nRead);
		f_close (&File);
		if (!Profile.Parse (Buffer, nRead, bKnown))
		{
			CString Message;
			Message.Format (T ("Perfil con errores: %s"), Name);
			ShowMessage (Message);
		}
		m_Logger.Write (FromKernel, LogNotice, "Gamepad %u: perfil %s", nPad + 1, (const char *) Path);
	}
	m_PadProfile[nPad] = Profile;
}

// A qué jugador va cada mando conectado (pad1=, pad2=, padextra=):
// - jugador 1: el mando elegido en pad1 o, con "auto", el primero conectado
//   (que no sea el elegido para el jugador 2);
// - jugador 2 (solo si joystick2 no es "ninguno"): el de pad2 o, con "auto",
//   el siguiente;
// - los demás: padextra (solo menús, o se suman al jugador 1 o al 2).
// Pone también la luz de jugador en los mandos que la tienen, y la lista de
// mandos conectados para la configuración.
// Los joysticks de los dos jugadores nunca pueden chocar (el mismo dos veces,
// o Cursor con Sinclair 1): si chocan, el jugador 2 se queda sin joystick
void CKernel::CheckJoystickPair (void)
{
	if (!CZXKeyboard::CanCombine (m_Keyboard.GetJoystickMode (), m_Keyboard.GetJoystickMode2 ()))
	{
		m_Keyboard.SetJoystickMode2 (JoystickNone);
		SyncSetting ("joystick2");
		ShowMessage (T ("Jugador 2 sin joystick: ese es del 1"));
	}
}

// F4 o Select: el siguiente joystick del jugador (0 o 1), saltando los que
// no pueden ir con el del otro jugador. El jugador 2 pasa también por
// "ninguno" (sin jugador 2).
void CKernel::NextJoystick (unsigned nPlayer)
{
	TJoystickMode Mode = nPlayer == 0 ? m_Keyboard.GetJoystickMode () : m_Keyboard.GetJoystickMode2 ();
	TJoystickMode Other = nPlayer == 0 ? m_Keyboard.GetJoystickMode2 () : m_Keyboard.GetJoystickMode ();
	for (unsigned i = 0; i < JoystickModeCount; i++)
	{
		Mode = (TJoystickMode) ((Mode + 1) % JoystickModeCount);
		if (CZXKeyboard::CanCombine (Mode, Other))
		{
			break;
		}
	}
	CString Message;
	if (nPlayer == 0)
	{
		m_Keyboard.SetJoystickMode (Mode);
		Message.Format (T ("Joystick: %s"), T (JoystickNames[Mode]));
		// con un joystick que se lee como teclas y los cursores en «teclas y
		// joystick», los cursores pasan a ser solo joystick: se dice
		if (   Mode != JoystickNone && m_Keyboard.GetCursorMode () == CursorBoth
		    && m_Keyboard.CursorsAreJoystickOnly ())
		{
			Message.Append (T (" (cursores)"));
		}
		SyncSetting ("joystick");
		UpdatePadPlayers ();		// los perfiles de los mandos, los de este joystick
	}
	else
	{
		m_Keyboard.SetJoystickMode2 (Mode);
		Message.Format (T ("Joystick del jugador 2: %s"), T (JoystickNames[Mode]));
		SyncSetting ("joystick2");
		UpdatePadPlayers ();		// con o sin jugador 2, los mandos cambian
	}
	ShowMessage (Message);
}

// Alt+F4 (o Mayúsculas+F4): qué hacen los cursores del PC, por turno:
// automático (por defecto), solo joystick y solo teclas
void CKernel::NextCursorMode (void)
{
	if (IsSAMActive ())		// en el SAM, joystick o teclas («automático» son teclas)
	{
		boolean bJoystick = m_Keyboard.GetCursorMode () != CursorJoystickOnly;
		m_Keyboard.SetCursorMode (bJoystick ? CursorJoystickOnly : CursorBoth);
		SyncSetting ("cursors");
		ShowMessage (  m_Keyboard.GetJoystickMode () == JoystickNone ? T ("Cursores: teclas (no hay joystick: F4)")
			     : !bJoystick ? T ("Cursores: teclas")
			     : m_Keyboard.GetKeyRole (RoleKeyTab) == KeyRoleFire ? T ("Cursores: joystick (TAB dispara)")
										 : T ("Cursores: joystick"));
		return;
	}

	// por turno: automático, joystick, teclas; se salta el que haría lo mismo
	// que el de ahora (en el Spectrum, «automático» con un joystick ya es solo
	// joystick: queda joystick <-> teclas; en el ZX81 con Kempston, Fuller o
	// Timex es «teclas y joystick»)
	static const TCursorMode Order[CursorModeCount] = {CursorBoth, CursorJoystickOnly, CursorKeysOnly};
	TCursorMode Old = m_Keyboard.GetCursorMode ();
	unsigned nOld = 0;
	while (Order[nOld] != Old)
	{
		nOld++;
	}
	boolean bOldJoyOnly = m_Keyboard.CursorsAreJoystickOnly ();
	for (unsigned i = 1; i < CursorModeCount; i++)
	{
		TCursorMode Mode = Order[(nOld + i) % CursorModeCount];
		m_Keyboard.SetCursorMode (Mode);
		if (   (Mode == CursorKeysOnly) != (Old == CursorKeysOnly)
		    || m_Keyboard.CursorsAreJoystickOnly () != bOldJoyOnly)
		{
			break;
		}
	}
	TCursorMode Mode = m_Keyboard.GetCursorMode ();
	SyncSetting ("cursors");

	CString Message;
	if (m_Keyboard.GetJoystickMode () == JoystickNone)
	{
		Message = T ("Cursores: teclas (no hay joystick: F4)");
	}
	else if (m_Keyboard.CursorsAreJoystickOnly ())
	{
		Message = m_Keyboard.GetKeyRole (RoleKeyTab) == KeyRoleFire ? T ("Cursores: joystick (TAB dispara)")
									     : T ("Cursores: joystick");
	}
	else if (Mode == CursorKeysOnly)
	{
		Message = T ("Cursores: teclas del Spectrum");
	}
	else
	{
		Message = T ("Cursores: teclas y joystick");
	}
	ShowMessage (Message);
}

void CKernel::UpdatePadPlayers (void)
{
	static const char *pNone = "";
	int n1 = m_Settings.Find ("pad1"), n2 = m_Settings.Find ("pad2"), nX = m_Settings.Find ("padextra");
	const char *pPad1 = n1 >= 0 ? m_Settings.GetValue (n1) : pNone;
	const char *pPad2 = n2 >= 0 ? m_Settings.GetValue (n2) : pNone;
	const char *pExtra = nX >= 0 ? m_Settings.GetValue (nX) : pNone;
	// Hay jugador 2 si tiene joystick o un mando concreto (sin joystick, ese mando
	// sirve con un perfil de teclas); con "auto" y sin joystick, no lo hay y los
	// mandos de más van con el jugador 1, como siempre
	boolean bPlayer2 =    m_Keyboard.GetJoystickMode2 () != JoystickNone
			   || (pPad2[0] != '\0' && strcmp (pPad2, "auto") != 0);

	char Ids[MAX_GAMEPADS][SETTING_PAD_ID];
	char Names[MAX_GAMEPADS][SETTING_NAME_LEN];
	unsigned nPads = 0;
	for (unsigned i = 0; i < MAX_GAMEPADS; i++)
	{
		CString Id (PadId (i));
		strncpy (Ids[i], Id, SETTING_PAD_ID - 1);
		Ids[i][SETTING_PAD_ID - 1] = '\0';
	}

	// el reparto (padassign.cpp, con su prueba en el PC)
	const char *IdPtr[MAX_GAMEPADS];
	boolean bConnected[MAX_GAMEPADS];
	u8 Players[MAX_GAMEPADS];
	for (unsigned i = 0; i < MAX_GAMEPADS; i++)
	{
		IdPtr[i] = Ids[i];
		bConnected[i] = m_pGamePads[i] != 0;
	}
	AssignPads (MAX_GAMEPADS, IdPtr, bConnected, pPad1, pPad2, pExtra, bPlayer2, Players);

	for (unsigned i = 0; i < MAX_GAMEPADS; i++)
	{
		if (m_pGamePads[i] == 0)
		{
			m_Keyboard.SetPadPlayer (i, 0);
			continue;
		}
		u8 nPlayer = Players[i] == PAD_ASSIGN_MENU ? PAD_MENU_ONLY : Players[i];
		m_Keyboard.SetPadPlayer (i, nPlayer);

		// su perfil: el del joystick de su jugador (los de solo menús, el del 1)
		TJoystickMode Mode = nPlayer == 1 ? m_Keyboard.GetJoystickMode2 () : m_Keyboard.GetJoystickMode ();
		if (m_PadProfileMode[i] != (u8) Mode)
		{
			LoadPadProfile (i, Mode);
		}

		// la luz del jugador (1 o 2); apagada si solo sirve en los menús
		u8 nLED = nPlayer == PAD_MENU_ONLY ? 0 : nPlayer + 1;
		if ((m_GamePadProps[i] & GamePadPropertyHasLED) && nLED != m_PadLED[i])
		{
			m_pGamePads[i]->SetLEDMode (nLED == 0 ? GamePadLEDModeOff
							     : (TGamePadLEDMode) (GamePadLEDModeOn1 + nLED - 1));
			m_PadLED[i] = nLED;
		}

		if (nPads < MAX_GAMEPADS)
		{
			strcpy (Ids[nPads], Ids[i]);
			CString Name (PadPortName (i));
			strncpy (Names[nPads], Name, SETTING_NAME_LEN - 1);
			Names[nPads][SETTING_NAME_LEN - 1] = '\0';
			nPads++;
		}
	}
	m_Settings.SetPads (nPads, Ids, Names);
}

// Copia el aviso sin dejar a medias un carácter UTF-8 si no cabe entero
static void CopyMessage (char *pOut, unsigned nSize, const char *pText)
{
	strncpy (pOut, pText, nSize - 1);
	pOut[nSize - 1] = '\0';
	if (strlen (pText) >= nSize)
	{
		unsigned n = nSize - 1;
		while (n > 0 && ((u8) pOut[n - 1] & 0xC0) == 0x80)
		{
			n--;			// (los bytes de continuación)
		}
		if (n > 0 && ((u8) pOut[n - 1] & 0xC0) == 0xC0)
		{
			n--;			// (y el primero del carácter cortado)
		}
		pOut[n] = '\0';
	}
}

void CKernel::ShowMessage (const char *pMessage)
{
	if (m_bKiosk)
	{
		return;				// (el modo kiosco: sin avisos)
	}
	CopyMessage (m_Message, sizeof m_Message, pMessage);
	m_nMessageFrames = MESSAGE_FRAMES;
}

// Los primeros nBytes de p (CString::Format de Circle no entiende "%.*s")
static void CopyPrefix (CString *pOut, const char *p, unsigned nBytes)
{
	char Buf[256];
	if (nBytes > sizeof Buf - 1)
	{
		nBytes = sizeof Buf - 1;
	}
	memcpy (Buf, p, nBytes);
	Buf[nBytes] = '\0';
	*pOut = Buf;
}

// Bytes de los primeros nChars caracteres (UTF-8) de p
static unsigned UTF8Bytes (const char *p, unsigned nChars)
{
	const char *pStart = p;
	while (*p != '\0' && nChars > 0)
	{
		p++;
		while ((*p & 0xC0) == 0x80)
		{
			p++;
		}
		nChars--;
	}
	return p - pStart;
}

// El aviso de abajo, en una o dos líneas de como mucho nMax caracteres: si
// no cabe, lo que va entre paréntesis al final (los KB de «Red: guardando
// fichero (512 de 5120 KB)») o lo que sigue al último espacio que cabe pasa
// a la segunda; un nombre que sigue sin caber se corta por en medio (con
// «...»), para que se vea el principio y la extensión. Cuenta caracteres, no
// bytes (UTF-8). Devuelve las líneas
static unsigned SplitMessage (const char *pText, unsigned nMax, CString *pLine1, CString *pLine2)
{
	*pLine2 = "";
	if (UTF8Length (pText) <= nMax || nMax < 8)
	{
		*pLine1 = pText;
		return 1;
	}

	// dónde se parte (en bytes): antes del último " (", o en el último
	// espacio que cabe
	unsigned nCut = 0;
	const char *pParen = strrchr (pText, '(');
	if (pParen != 0 && pParen > pText && pParen[-1] == ' ' && UTF8Length (pParen) <= nMax)
	{
		nCut = pParen - pText;
	}
	else
	{
		unsigned nMaxBytes = UTF8Bytes (pText, nMax);
		for (unsigned i = nMaxBytes; i > 0; i--)
		{
			if (pText[i] == ' ')
			{
				nCut = i;
				break;
			}
		}
		if (nCut == 0)
		{
			nCut = nMaxBytes;
		}
	}

	const char *pRest = pText + nCut;
	while (nCut > 0 && pText[nCut - 1] == ' ')
	{
		nCut--;
	}
	CString First;
	CopyPrefix (&First, pText, nCut);
	while (*pRest == ' ')
	{
		pRest++;
	}

	// primera línea: si no cabe, se corta por en medio
	unsigned nFirst = UTF8Length (First);
	if (nFirst > nMax)
	{
		unsigned nTail = (nMax - 3) / 2;
		unsigned nHead = nMax - 3 - nTail;
		const char *pFirst = First;
		unsigned nTailStart = UTF8Bytes (pFirst, nFirst - nTail);
		CopyPrefix (pLine1, pFirst, UTF8Bytes (pFirst, nHead));
		pLine1->Append ("...");
		pLine1->Append (pFirst + nTailStart);
	}
	else
	{
		*pLine1 = First;
	}

	// segunda: lo que quede, cortado al final si hace falta
	CopyPrefix (pLine2, pRest, UTF8Bytes (pRest, nMax));
	return pLine2->GetLength () > 0 ? 2 : 1;
}

// Las líneas de la imagen que ocupa el aviso de abajo: [*pFirst, *pEnd). Con
// dos líneas de texto, la de arriba sube 12 y la de abajo sigue en su sitio
void CKernel::MessageRows (int *pFirst, int *pEnd)
{
	const TVisibleRect &rVisible = m_Video.GetVisibleRect ();
	*pFirst = rVisible.y + rVisible.nHeight - 20 - 3;
	*pEnd = *pFirst + 14;

	const char *pText = m_bPaused ? T ("PAUSA - Pausa o Alt+P para seguir") : m_Message;
	CString Line1, Line2;
	if (SplitMessage (pText, rVisible.nWidth / 8 - 1, &Line1, &Line2) == 2)
	{
		*pFirst -= 12;
	}
}

// Las del panel de Alt+D (12 líneas de texto y una por mando)
void CKernel::KeyDebugRows (int *pFirst, int *pEnd)
{
	const TVisibleRect &rVisible = m_Video.GetVisibleRect ();
	unsigned nPadLines = 0;
	for (unsigned i = 0; i < MAX_GAMEPADS; i++)
	{
		nPadLines += m_pGamePads[i] != 0;
	}
	*pFirst = rVisible.y + 4 - 2;
	*pEnd = *pFirst + (12 + nPadLines) * 8 + 4;
}

void CKernel::DrawMessage (TPixel *pScreen)
{
	DrawIndicators (pScreen);
	DrawMessageText (pScreen);
}

// Solo el aviso de abajo (sin los indicadores)
void CKernel::DrawMessageText (TPixel *pScreen)
{
	if (m_nMessageFrames == 0 && !m_bPaused)
	{
		return;
	}

	const char *pText = m_bPaused ? T ("PAUSA - Pausa o Alt+P para seguir") : m_Message;

	const TVisibleRect &rVisible = m_Video.GetVisibleRect ();
	CString Lines[2];
	unsigned nLines = SplitMessage (pText, rVisible.nWidth / 8 - 1, &Lines[0], &Lines[1]);
	int nFirst, nEnd;
	MessageRows (&nFirst, &nEnd);

	// un solo fondo del ancho de la más larga, con las líneas centradas
	int nWidest = 0;
	for (unsigned i = 0; i < nLines; i++)
	{
		int n = UTF8Length (Lines[i]);
		nWidest = n > nWidest ? n : nWidest;
	}
	int x0 = rVisible.x + (rVisible.nWidth - nWidest * 8) / 2;
	m_Video.FillRect (pScreen, x0 - 4, nFirst, nWidest * 8 + 8, nEnd - nFirst, COLOR_UI_PANEL);
	for (unsigned i = 0; i < nLines; i++)
	{
		int nLen = UTF8Length (Lines[i]);
		int x = rVisible.x + (rVisible.nWidth - nLen * 8) / 2;
		m_Video.DrawText (pScreen, x, nFirst + 3 + 12 * i, Lines[i], COLOR_UI_TITLE, COLOR_UI_PANEL, nLen);
	}
}

void CKernel::UpdateStatusLines (void)
{

	CString Line;

	// ayuda corta (F1)
	unsigned nHelpLine = 0;
	CString NotHere;
	NotHere.Format (T ("(no con el %s)"), m_pMachine->GetShortName ());
	for (unsigned i = 0; i < sizeof ShortHelp / sizeof ShortHelp[0]; i++)
	{
		const char *pDescription = T (ShortHelp[i].pDescription);
		if (strcmp (ShortHelp[i].pKey, "F5") == 0 && m_bF5Files)
		{
			pDescription = T ("Navegador de ficheros");	// f5=files
		}
		if (!IsSpectrumActive ())
		{
			// el ZX81 y el ZX80: F5, el navegador; sin AY ni cartuchos
			if (strcmp (ShortHelp[i].pKey, "F5") == 0)
			{
				pDescription = T ("Navegador de ficheros");
			}
			else if (strcmp (ShortHelp[i].pKey, "F11") == 0)
			{
				pDescription =   IsSAMActive () ? T ("Botón BREAK (NMI)")
					       : IsJupiterAceActive () ? (const char *) NotHere : T ("Arrancar el papel (impresora)");
			}
			else if (strcmp (ShortHelp[i].pKey, "F9") == 0)
			{
				pDescription = NotHere;
			}
		}
		Line.Format ("%-7s %s", T (ShortHelp[i].pKey), pDescription);
		m_Menu.SetHelpLine (nHelpLine++, Line);
	}

	// todas las teclas (T en la ayuda), por páginas y grupos
	m_Menu.ClearKeyList ();
	for (unsigned nPage = 0; nPage < sizeof KeyListPages / sizeof KeyListPages[0]; nPage++)
	{
		m_Menu.AddKeyListPage (T (KeyListPages[nPage].pTitle));
		for (unsigned g = 0; g < 3 && KeyListPages[nPage].Groups[g] != GroupNone; g++)
		{
			TKeyGroup Group = KeyListPages[nPage].Groups[g];
			if (g > 0)
			{
				m_Menu.AddKeyListLine ("", "");			// separación
			}
			m_Menu.AddKeyListLine (0, T (KeyGroupNames[Group]));	// título del grupo
			for (unsigned i = 0; i < sizeof KeyBindings / sizeof KeyBindings[0]; i++)
			{
				if (KeyBindings[i].Group != Group || KeyBindings[i].pDescription == 0)
				{
					continue;
				}
				const char *pDescription = T (KeyBindings[i].pDescription);
				if (KeyBindings[i].nKey == HID_KEY_F1 + 4 && m_bF5Files)	// f5=files: al revés
				{
					pDescription = KeyBindings[i].Action == ActionNMI ? T ("Navegador de ficheros")
											 : T ("NMI (Multiface)");
				}
				m_Menu.AddKeyListLine (T (KeyBindings[i].pKeyName), pDescription);
			}
		}
	}

	MachineStatusLines ();		// líneas 0-7, lo de la máquina (kernelspectrum.cpp)

	if (m_UpdateVersion[0] != '\0')
	{
		Line.Format (T ("Nueva versión: |%s| (Alt+F1, pág. 10)"), m_UpdateVersion);	// en lugar de la red
	}
	else
	{
		Line.Format (T ("Red: |%s|"), m_Network.GetStateText ());
	}
	m_Menu.SetStatusLine (8, Line);

	char Now[20];
	if (CMenu::FormatNow (Now, sizeof Now))
	{
		Line.Format (T ("Hora: |%s|"), Now);
	}
	else
	{
		Line = T ("Hora: |sin hora (se toma de internet)|");
	}
	m_Menu.SetStatusLine (9, Line);
}

// Un fichero de texto entero, terminado en 0; FALSE si no está o no cabe
boolean CKernel::ReadTextFile (const char *pPath, char *pBuffer, unsigned nSize)
{
	FIL File;
	if (f_open (&File, pPath, FA_READ | FA_OPEN_EXISTING) != FR_OK)
	{
		return FALSE;
	}
	UINT nRead = 0;
	boolean bOK =    f_size (&File) < nSize
		      && f_read (&File, pBuffer, nSize - 1, &nRead) == FR_OK;
	f_close (&File);
	pBuffer[bOK ? nRead : 0] = '\0';
	return bOK;
}

boolean CKernel::LoadFile (const char *pPath, u8 *pBuffer, unsigned nSize)
{
	FIL File;
	if (f_open (&File, pPath, FA_READ | FA_OPEN_EXISTING) != FR_OK)
	{
		return FALSE;
	}

	unsigned nRead = 0;
	boolean bOK =    f_size (&File) == nSize
		      && f_read (&File, pBuffer, nSize, &nRead) == FR_OK
		      && nRead == nSize;
	f_close (&File);

	return bOK;
}

// Las ROMs del Multiface (de Romantic Robot, tomadas de JSpeccy) se cargan de la
// carpeta "roms" de la tarjeta SD (8192 bytes cada una).
void CKernel::LoadMultifaceROMs (void)
{
	if (!m_bSDMounted)
	{
		return;
	}

	static const char *ROMFiles[3][2] =
	{
		{"SD:/roms/mf1.rom",     0},				// Multiface One (48K)
		{"SD:/roms/mf128.rom",   0},				// Multiface 128 (128K)
		{"SD:/roms/mfplus3.rom", "SD:/roms/mf3.rom"},		// Multiface 3 (+2A/+3)
	};

	static u8 Buffer[0x2000];
	for (unsigned i = 0; i < 3; i++)
	{
		boolean bLoaded = FALSE;
		for (unsigned j = 0; j < 2 && !bLoaded; j++)
		{
			if (ROMFiles[i][j] != 0 && LoadFile (ROMFiles[i][j], Buffer, sizeof Buffer))
			{
				m_pSpectrum->SetMultifaceROM ((TCodeModel) i, Buffer);
				m_Logger.Write (FromKernel, LogNotice, "Multiface ROM %s loaded", ROMFiles[i][j]);
				bLoaded = TRUE;
			}
		}
	}
}

// SAVE: los bloques se añaden a la cinta de grabaciones actual (un .TAP en la
// carpeta "saves"). Si la cinta actual no es de grabaciones, se crea un fichero
// nuevo con el nombre de la cabecera y pasa a ser la cinta actual. Así nunca se
// modifican las cintas de los juegos.
boolean CKernel::SaveTapeBlock (const u8 *pBlock, unsigned nLength)
{
	boolean bOK = FALSE;			// (a mitad del cuadro: la tarjeta, el núcleo 0)
	OnCore0 ([&] { bOK = DoSaveTapeBlock (pBlock, nLength); });
	return bOK;
}

boolean CKernel::DoSaveTapeBlock (const u8 *pBlock, unsigned nLength)
{
	if (!m_bSDMounted || (nLength > 0xFFFF && !IsSAMActive ()))
	{
		return FALSE;
	}

	// El SAM Coupé graba siempre en .TZX: sus bloques pueden pasar de 64K
	boolean bSaveTZX = m_bSaveTZX || IsSAMActive ();
	size_t nPath = strlen (m_TapePath);
	boolean bIsTZX = nPath > 4 && strcasecmp (m_TapePath + nPath - 4, ".tzx") == 0;
	if (!m_bSaveTape || !m_Tape.IsInserted () || (IsSAMActive () && !bIsTZX))
	{
		// Nombre a partir de la cabecera (bloque de 19 bytes con flag 0; la del
		// SAM, de 82, con el 1)
		char Name[16];
		unsigned n = 0;
		if ((pBlock[0] == 0x00 && nLength == 19) || (IsSAMActive () && pBlock[0] == 0x01 && nLength == 82))
		{
			for (unsigned i = 2; i < 12; i++)
			{
				char ch = (char) pBlock[i];
				if (   (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z')
				    || (ch >= '0' && ch <= '9') || ch == '-' || ch == '_')
				{
					Name[n++] = ch;
				}
				else if (ch == ' ' || ch == '.')
				{
					Name[n++] = '_';
				}
			}
			while (n > 0 && Name[n - 1] == '_')
			{
				n--;
			}
		}
		if (n == 0)
		{
			strcpy (Name, "save");
			n = 4;
		}
		Name[n] = '\0';

		f_mkdir ("SD:/saves");

		CString Path;
		FILINFO Info;
		const char *pExt = bSaveTZX ? "tzx" : "tap";
		Path.Format ("SD:/saves/%s.%s", Name, pExt);
		for (unsigned nTry = 2; f_stat (Path, &Info) == FR_OK; nTry++)
		{
			if (nTry > 999)
			{
				return FALSE;
			}
			Path.Format ("SD:/saves/%s_%u.%s", Name, nTry, pExt);
		}

		strncpy (m_TapePath, Path, sizeof m_TapePath - 1);
		m_TapePath[sizeof m_TapePath - 1] = '\0';
		m_bSaveTape = TRUE;

		m_Tape.Eject ();

		// un .TZX nuevo empieza con su cabecera
		if (bSaveTZX && !WriteFile (m_TapePath, (const u8 *) "ZXTape!\x1A\x01\x14", 10, FALSE))
		{
			ShowMessage (T ("Error al grabar en la SD"));
			return FALSE;
		}
	}

	boolean bTZXFile = strcasecmp (m_TapePath + strlen (m_TapePath) - 4, ".tzx") == 0;

	// .TAP: longitud + bloque; .TZX: bloque 0x10 (pausa de 1 s; o 0x11) + longitud + bloque
	u8 Header[CTape::TZX_HEADER_MAX];
	unsigned nHeader;
	if (bTZXFile)
	{
		nHeader = CTape::TZXHeader (Header, nLength);
	}
	else
	{
		Header[0] = nLength & 0xFF;
		Header[1] = nLength >> 8;
		nHeader = 2;
	}

	if (   !WriteFile (m_TapePath, Header, nHeader, TRUE)
	    || !WriteFile (m_TapePath, pBlock, nLength, TRUE))
	{
		ShowMessage (T ("Error al grabar en la SD"));
		return FALSE;
	}

	const char *pName = m_TapePath;
	for (const char *p = m_TapePath; *p != '\0'; p++)
	{
		if (*p == '/')
		{
			pName = p + 1;
		}
	}

	if (bTZXFile)
	{
		m_Tape.AppendTZXBlock (pBlock, nLength, pName);
	}
	else
	{
		m_Tape.AppendTAPBlock (pBlock, nLength, pName);
	}

	CString Message;
	Message.Format (T ("Grabado en saves/%s"), pName);
	ShowMessage (Message);

	return TRUE;
}

// "a.b.c.d" -> 4 bytes; FALSE si no es una dirección válida
static boolean ParseIP (const char *pText, u8 *pIP)
{
	unsigned nPart = 0, nValue = 0, nDigits = 0;
	for (const char *p = pText; ; p++)
	{
		if (*p >= '0' && *p <= '9')
		{
			nValue = nValue * 10 + (*p - '0');
			if (++nDigits > 3 || nValue > 255)
			{
				return FALSE;
			}
		}
		else if ((*p == '.' || *p == '\0') && nDigits > 0 && nPart < 4)
		{
			pIP[nPart++] = nValue;
			nValue = nDigits = 0;
			if (*p == '\0')
			{
				return nPart == 4;
			}
		}
		else
		{
			return FALSE;
		}
	}
}

// MIDI Out (midi=): por USB (el primer aparato USB MIDI, umidi1, cuando se
// enchufe) o por el puerto serie a 31250 baudios: el del GPIO14 (pin 8; en
// todas las Pi, sin registro por el puerto serie) o, en la Pi 4 y la 5, el
// del GPIO8 (pin 24; no con el teclado del +3, que lo usa)
CKernel::TMIDIOut CKernel::GetMIDIOutOption (const char *pValue)
{
	return   strcmp (pValue, "usb") == 0 ? MIDIOutUSB
	       : strcmp (pValue, "gpio14") == 0 ? MIDIOutGPIO14
	       : strcmp (pValue, "gpio8") == 0 ? MIDIOutGPIO8 : MIDIOutNone;
}

void CKernel::StartMIDI (void)
{
	if (m_MIDIOut == MIDIOutGPIO8)
	{
#if RASPPI >= 4
		if (m_bGPIOKeyboard && m_GPIOKeyboard.GetType () == GPIOKeyboardPlus3)
		{
			m_Logger.Write (FromKernel, LogWarning, "midi=gpio8: el GPIO8 es del teclado del +3");
			ShowMessage (T ("MIDI por el GPIO8: lo usa el teclado del +3"));
			m_MIDIOut = MIDIOutNone;
		}
		else
		{
			m_pMIDISerial = new CSerialDevice (&m_Interrupt, FALSE, RASPPI == 4 ? 4 : 3);
		}
#else
		m_Logger.Write (FromKernel, LogWarning, "midi=gpio8: solo en la Pi 4 y la 5");
		ShowMessage (T ("MIDI por el GPIO8: solo en la Pi 4 y la 5"));
		m_MIDIOut = MIDIOutNone;
#endif
	}
	else if (m_MIDIOut == MIDIOutGPIO14)
	{
		m_pMIDISerial = &m_Serial;		// (con interrupciones: ver el constructor)
	}

	if (m_pMIDISerial != 0 && !m_pMIDISerial->Initialize (MIDI_BAUD))
	{
		m_Logger.Write (FromKernel, LogWarning, "MIDI: no se pudo abrir el puerto serie");
		if (m_pMIDISerial != &m_Serial)
		{
			delete m_pMIDISerial;
		}
		m_pMIDISerial = 0;
		m_MIDIOut = MIDIOutNone;
	}

	m_pSpectrum->SetMIDIOut (m_MIDIOut != MIDIOutNone);
	if (m_pSAM != 0)
	{
		m_pSAM->SetMIDIOut (m_MIDIOut != MIDIOutNone);
	}
	if (m_MIDIOut != MIDIOutNone)
	{
		m_Logger.Write (FromKernel, LogNotice, "MIDI Out: %s",
				m_MIDIOut == MIDIOutUSB ? "USB" : m_MIDIOut == MIDIOutGPIO14 ? "GPIO14" : "GPIO8");
	}
}

void CKernel::SendMIDI (void)
{
	u8 Buffer[MIDI_OUT_BUFFER];
	unsigned nBytes = IsSAMActive () ? m_pSAM->ReadMIDI (Buffer, sizeof Buffer)
					 : m_pSpectrum->ReadMIDI (Buffer, sizeof Buffer);
	if (nBytes == 0)
	{
		return;
	}

	if (m_pMIDISerial != 0)
	{
		m_pMIDISerial->Write (Buffer, nBytes);	// (con interrupciones: no espera)
		return;
	}

	// USB: mensajes enteros, si hay un aparato enchufado
	CUSBMIDIDevice *pMIDI = (CUSBMIDIDevice *) m_DeviceNameService.GetDevice ("umidi1", FALSE);
	static u8 Message[MIDI_SYSEX_MAX];
	for (unsigned i = 0; i < nBytes; i++)
	{
		unsigned nLength = m_MIDIMessages.Feed (Buffer[i], Message);
		if (nLength != 0 && pMIDI != 0)
		{
			pMIDI->SendPlainMIDI (0, Message, nLength);
		}
	}
}

// Entrada de cinta (casete real): ear=gpio (comparador en earpin=, 20 por
// defecto; earinvert=1 si la señal llega invertida) o ear=usb (entrada de una
// tarjeta de sonido USB); ear=0, sin entrada (por defecto)
void CKernel::StartEarInput (void)
{
	const char *pEar = m_Options.GetAppOptionString ("ear", "0");

	if (strcasecmp (pEar, "gpio") == 0)
	{
		// Con el teclado del +3 todos los GPIO están ocupados salvo el 14 y el 15
		// (el puerto serie): se usa el GPIO15 (pin 10), que es la entrada RX del
		// puerto serie. El registro por el puerto serie (logdev=ttyS1) solo usa
		// la salida TX (GPIO14), así que sigue funcionando.
		boolean bPlus3Kbd = m_bGPIOKeyboard && m_GPIOKeyboard.GetType () == GPIOKeyboardPlus3;
		// (el GPIO20 tampoco llega al conector de 26 pines de las Pi 1 A y B)
		unsigned nPin = m_Options.GetAppOptionDecimal ("earpin", bPlus3Kbd || HasGPIO26Pins () ? 15 : 20);
		boolean bInvert = m_Options.GetAppOptionDecimal ("earinvert", 0) != 0;

		// Pines que ya están en uso
		static const unsigned Keyboard48[] = {18, 23, 24, 25, 22, 27, 17, 4, 26, 19, 13, 6, 5, 21, 16};
		static const unsigned Plus3Extra[] = {20, 21, 16, 12, 7, 8, 9, 10, 11, 2, 3};
		boolean bBusy =    nPin < 2 || nPin > 27 || nPin == 14 || (nPin == 12 && m_pAudioGPIO != 0)
				|| nPin == ResetButtonPin ()	// el pulsador de reset (StartResetButton)
				|| (m_MIDIOut == MIDIOutGPIO8 && (nPin == 8 || nPin == 9));	// (su TX y su RX)
		if (m_bGPIOKeyboard)
		{
			for (unsigned i = 0; i < sizeof Keyboard48 / sizeof Keyboard48[0]; i++)
			{
				bBusy = bBusy || nPin == Keyboard48[i];
			}
			for (unsigned i = 0; bPlus3Kbd && i < sizeof Plus3Extra / sizeof Plus3Extra[0]; i++)
			{
				bBusy = bBusy || nPin == Plus3Extra[i];
			}
		}

		if (bBusy)
		{
			m_Logger.Write (FromKernel, LogWarning, "ear=gpio: el GPIO%u esta en uso", nPin);
			CString Message;
			Message.Format (T ("earpin=%u: ese GPIO ya se usa"), nPin);
			ShowMessage (Message);
			return;
		}

		CGPIOEarSource *pSource = new CGPIOEarSource (nPin, bInvert, &m_GPIOManager);
		if (pSource != 0 && pSource->Initialize ())
		{
			m_pEarSource = pSource;
		}
		else
		{
			delete pSource;
		}
	}
	else if (strcasecmp (pEar, "usb") == 0)
	{
#if RASPPI < 4
		// Circle solo tiene audio USB en la Pi 4/400
		ShowMessage (T ("ear=usb: solo en la Pi 4/400 (usa ear=gpio)"));
		m_Logger.Write (FromKernel, LogWarning, "ear=usb: solo en la Pi 4/400");
#else
		CSoundBaseDevice *pDevice = m_bUSBSound ? m_pSound : 0;
		if (pDevice == 0)
		{
			// la tarjeta USB solo para la entrada (el sonido sale por HDMI o jack)
			m_pUSBInput = new CUSBSoundBaseDevice (48000, CUSBSoundBaseDevice::DeviceModeRXOnly);
			pDevice = m_pUSBInput;
		}

		CUSBEarSource *pSource = new CUSBEarSource (pDevice);
		if (   pSource != 0 && pSource->Initialize ()
		    && (pDevice != m_pUSBInput || m_pUSBInput->Start ()))
		{
			m_pEarSource = pSource;
		}
		else
		{
			delete pSource;
			m_Logger.Write (FromKernel, LogWarning, "ear=usb: no hay tarjeta de sonido USB");
			ShowMessage (T ("ear=usb: no se encuentra la tarjeta de sonido USB"));
		}
#endif
	}

	if (m_pEarSource != 0)
	{
		m_EarInput.SetEnabled (TRUE);
		m_pSpectrum->SetEarInput (&m_EarInput);
		if (m_pSAM != 0)
		{
			m_pSAM->SetEarInput (&m_EarInput);
		}
		m_Logger.Write (FromKernel, LogNotice, "Entrada de cinta: %s", pEar);
	}
}

// Red: net=auto (WiFi si hay wpa_supplicant.conf, si no cable), wifi, eth o 0;
// tz= en minutos, con signo (por ejemplo tz=-300 para Nueva York)
int CKernel::ParseTimeZone (const char *pTZ)
{
	int nSign = 1;
	if (*pTZ == '-' || *pTZ == '+')
	{
		nSign = *pTZ == '-' ? -1 : 1;
		pTZ++;
	}
	int nTimeZone = 0;
	while (*pTZ >= '0' && *pTZ <= '9')
	{
		nTimeZone = nTimeZone * 10 + (*pTZ++ - '0');
	}
	return nTimeZone * nSign;
}

// tz= diferencia horaria en minutos (60 = España peninsular); dst=1 horario de verano europeo
void CKernel::StartNetwork (void)
{
	if (!m_bSDMounted)
	{
		return;
	}

	const char *pMode = m_Options.GetAppOptionString ("net", "auto");
	TNetMode Mode = NetModeAuto;
	if (strcmp (pMode, "0") == 0 || strcasecmp (pMode, "off") == 0)	Mode = NetModeOff;
	else if (strcasecmp (pMode, "wifi") == 0)				Mode = NetModeWiFi;
	else if (strcasecmp (pMode, "eth") == 0)				Mode = NetModeEthernet;

	int nTimeZone = ParseTimeZone (m_Options.GetAppOptionString ("tz", "60"));
	CNetworkManager::TSummerTime DST = CNetworkManager::ParseSummerTime (m_Options.GetAppOptionString ("dst", "1"));

	// IP fija opcional: ip=192.168.1.50 mask=255.255.255.0 gw=192.168.1.1 dns=192.168.1.1
	u8 IP[4], Mask[4] = {255, 255, 255, 0}, Gateway[4], DNS[4];
#ifdef ZX_QEMU
	boolean bStatic = ParseIP ("10.0.2.15", IP);	// QEMU: red de usuario (su DHCP no responde)
#else
	boolean bStatic = ParseIP (m_Options.GetAppOptionString ("ip", ""), IP);
#endif
	if (bStatic)
	{
		ParseIP (m_Options.GetAppOptionString ("mask", "255.255.255.0"), Mask);
		memcpy (Gateway, IP, 4);
		Gateway[3] = 1;
		ParseIP (m_Options.GetAppOptionString ("gw", ""), Gateway);
#ifdef ZX_QEMU
		Gateway[3] = 2;
#endif
		memcpy (DNS, Gateway, 4);
		ParseIP (m_Options.GetAppOptionString ("dns", ""), DNS);
	}

	m_Network.SetTLSVerify (m_Options.GetAppOptionDecimal ("tlsverify", 1) != 0);
	m_Network.SetWiFiLog (m_Options.GetAppOptionDecimal ("wifilog", 0));
	m_nLogSD = m_Options.GetAppOptionDecimal ("logsd", 0);
	// web=1 (completa), ro (solo lectura) o 0 (apagada); webpass= contraseña
	const char *pWeb = m_Options.GetAppOptionString ("web", "1");
	WebSetInUseCheck (WebInUse, this);
	unsigned nWebMode = strcmp (pWeb, "0") == 0 ? 0 : (strcasecmp (pWeb, "ro") == 0 ? 2 : 1);
	if (m_bKiosk && nWebMode == 1)
	{
		nWebMode = 2;			// (el kiosco: la web, en solo lectura)
	}
	m_Network.SetWebOptions (nWebMode, m_Options.GetAppOptionString ("webpass", ""));
	m_Network.SetWebProtect (strcmp (m_Options.GetAppOptionString ("webprotect", "1"), "0") != 0);
	m_Network.SetWebEdit (WebEditValue (m_Options.GetAppOptionString ("webedit", "1")));
	m_Network.SetWebConfig (!m_bKiosk && strcmp (m_Options.GetAppOptionString ("webconfig", "1"), "0") != 0);
	m_Network.SetWebLog (strcmp (m_Options.GetAppOptionString ("weblog", "0"), "1") == 0);
	WebSetSettings (&m_Settings);
	m_Network.SetWebDebug (!m_bKiosk && strcmp (m_Options.GetAppOptionString ("debugweb", "0"), "1") == 0);
	static const TWebDebug Debug = {WebDebugState, WebDebugRead, WebDebugCommand, WebDebugHeat, WebDebugScreen, WebDebugLabels, 0};
	static TWebDebug DebugHere;
	DebugHere = Debug;
	DebugHere.pParam = this;
	WebSetDebug (&DebugHere);
	m_pSpectrum->SetDebug (&m_Debug);
	// ntp=: el servidor de hora (un nombre o una IP; si no, pool.ntp.org)
	const char *pNTP = m_Options.GetAppOptionString ("ntp", "");
	if (!CSettings::IsValidHost (pNTP))
	{
		m_Logger.Write (FromKernel, LogWarning, "ntp=%s is not a valid server: using pool.ntp.org", pNTP);
		pNTP = "";
	}
	m_Network.SetNTPServer (pNTP);
	// tcpwin=: la ventana de recepción de TCP, en segmentos de 1460 bytes
	// (Circle, 10; parcheada en build.sh). De fábrica la mayor, 44: por WiFi,
	// las subidas por la web van más deprisa
	unsigned nTCPWin = m_Options.GetAppOptionDecimal ("tcpwin", 44);
	if (nTCPWin >= 10 && nTCPWin <= 44)
	{
		g_nZXTCPWindow = nTCPWin * 1460;
		m_Logger.Write (FromKernel, LogNotice, "TCP window: %u segments (%u bytes)", nTCPWin, g_nZXTCPWindow);
	}
	m_Network.Start (Mode, "zxmetalcircle", nTimeZone, DST,
			 bStatic ? IP : 0, Mask, Gateway, DNS);

	if (   m_Network.IsWiFi ()
	    && CMachineInfo::Get ()->GetMachineModel () == MachineModelZeroW)
	{
		// La Zero W tiene un solo núcleo: la WiFi le quita tiempo a la emulación
		ShowMessage (T ("Zero W: con WiFi puede haber cortes breves"));
	}
}

// Carga cualquier fichero según su extensión (selector y web)
// Para la web: si el emulador usa pPath o algo dentro de ella (si es una
// carpeta). En uso es lo que se escribirá en su sitio: los discos del +3, los
// microdrives, el disco duro montado y la cinta si los SAVE van a la SD
bool CKernel::IsPathInUse (const char *pPath)
{
	auto Used = [&] (const char *pUsed)
	{
		return pUsed[0] != '\0' && strncmp (pUsed, "ZIP:", 4) != 0 && WebPathIsUnder (pUsed, pPath);
	};
	for (unsigned i = 0; i < 2; i++)
	{
		if (Used (m_DSKPath[i]) || Used (m_SAMPath[i]))
		{
			return true;
		}
	}
	for (unsigned i = 0; i < BETA_DRIVES; i++)
	{
		if (Used (m_TRDPath[i]))
		{
			return true;
		}
	}
	for (unsigned i = 0; i < MICRODRIVES; i++)
	{
		if (Used (m_MDRPath[i]))
		{
			return true;
		}
	}
	if (Used (m_HDDPath) || Used (m_SAMHDDPath))
	{
		return true;
	}
	int nSave = m_Settings.Find ("savetrap");
	return    m_Tape.IsInserted () && nSave >= 0 && strcmp (m_Settings.GetValue (nSave), "1") == 0
	       && Used (m_TapePath);
}

bool CKernel::WebInUse (const char *pPath, void *pParam)
{
	return static_cast<CKernel *> (pParam)->IsPathInUse (pPath);
}

// Cargar un fichero puede cambiar la máquina (un snapshot de otro modelo, un
// disco duro, un cartucho…): se apunta cuál, para decirlo en la configuración
// (ver CSettings::SetRunningModel)
void CKernel::LoadAnyFile (const char *pPath)
{
	CString Before (CurrentModelKey ());
	if (m_nLoadDepth == 0)
	{
		m_bModelNoted = FALSE;
	}
	m_nLoadDepth++;
	LoadAnyFileNow (pPath);
	m_nLoadDepth--;
	NoteModelFrom (Before, pPath);
}

void CKernel::MountUnit (unsigned nUnit, const char *pPath)
{
	CString Before (CurrentModelKey ());
	if (m_nLoadDepth == 0)
	{
		m_bModelNoted = FALSE;
	}
	m_nLoadDepth++;
	MountUnitNow (nUnit, pPath);
	m_nLoadDepth--;
	NoteModelFrom (Before, pPath);
}

// El modelo que va ahora, como en cmdline.txt (model=)
// Para la línea de cada copia por la red (netstats.h)
void CKernel::NetStatsContext (CString *pContext)
{
	CKernel *pThis = s_pThis;
	pContext->Format ("%s, model %s, %s, %u MHz", CMachineInfo::Get ()->GetMachineName (),
			  pThis->CurrentModelKey (), pThis->m_Network.IsWiFi () ? "WiFi" : "cable",
			  CMachineInfo::Get ()->GetClockRate (CLOCK_ID_ARM) / 1000000);
	CString Part;
	Part.Format (", tcpwin %u", g_nZXTCPWindow / 1460);
	pContext->Append (Part);
	if (pThis->m_Network.IsWiFi ())
	{
		// Son tres órdenes al chip, en mitad del tráfico: como mucho cada 30 s,
		// y una tarea cada vez (al subir muchos ficheros, se pedía en cada uno)
		static CString Link;
		static unsigned nAsked = 0;
		static boolean bAsking = FALSE;
		unsigned nNow = CTimer::Get ()->GetUptime ();
		if (!bAsking && (nAsked == 0 || nNow - nAsked >= 30))
		{
			bAsking = TRUE;
			nAsked = nNow;
			int nRate, nChannel;
			CString New;
			if (ether4330_get_link (&nRate, &nChannel))
			{
				New.Format (", signal %d dBm, link %d Mbit/s, channel %d",
					    ether4330_get_rssi (), nRate / 2, nChannel);
			}
			Link = New;
			bAsking = FALSE;
		}
		pContext->Append (Link);
	}
}

const char *CKernel::CurrentModelKey (void)
{
	TOtherModel Other = ActiveOtherModel ();
	if (Other < OtherModelCount)
	{
		return OtherModelList[Other].pKey;
	}
	return GetModelInfo (m_pSpectrum->GetModel ()).pKey;
}

// Tras cargar: si la máquina ha cambiado, el nombre del fichero (sin carpetas;
// el de dentro del ZIP, que es el que se carga el último)
void CKernel::NoteModelFrom (const char *pBefore, const char *pPath)
{
	if (strcmp (pBefore, CurrentModelKey ()) == 0 || m_bModelNoted)
	{
		return;
	}
	m_bModelNoted = TRUE;
	const char *pName = pPath;
	for (const char *p = pPath; *p != '\0'; p++)
	{
		if (*p == '/' || *p == ':' || *p == '|')
		{
			pName = p + 1;
		}
	}
	m_ModelFrom = pName;
}

// En cada vuelta: la máquina de ahora, para la configuración (menú y web)
void CKernel::UpdateRunningModel (void)
{
	const char *pKey = CurrentModelKey ();
	int nModel = m_Settings.Find ("model");
	if (nModel >= 0 && strcasecmp (pKey, m_Settings.GetValue (nModel)) == 0)
	{
		m_ModelFrom = "";		// (vuelve a ser la de arrancar)
	}
	m_Settings.SetRunningModel (pKey, m_ModelFrom);
}

void CKernel::LoadAnyFileNow (const char *pPath)
{
	// "SD:/carpeta/pack.zip|dentro/juego.tap" (desde la web): ese fichero del ZIP
	for (const char *p = pPath; *p != '\0'; p++)
	{
		if (*p == '|' && p - pPath > 4 && strncasecmp (p - 4, ".zip", 4) == 0)
		{
			CString Zip;
			for (const char *q = pPath; q < p; q++)
			{
				char c[2] = {*q, '\0'};
				Zip.Append (c);
			}
			OpenZip (Zip, p + 1);
			return;
		}
	}

	if (strncmp (pPath, "NET:", 4) == 0)
	{
		DownloadAndLoad (pPath);
		return;
	}

	switch (GetFileKind (pPath))		// la lista de la máquina (filetypes.h)
	{
	case FilePokes:
		// pokes: los del juego que hay cargado, en su pantalla
		if (PokeAvailable () && PokeLoadFile (pPath, FALSE))
		{
			PokeShowList (0);
		}
		break;

	case FileProgramZX81:	LoadZX8xProgram (pPath);	break;
	case FileTapeAce:	LoadAceTape (pPath);		break;
	case FileSnapshot:	LoadSnapshot (pPath);		break;
	case FileCartridge:	LoadCartridge (pPath);		break;
	case FileMicrodrive:	InsertMicrodrive (pPath);	break;
	case FileDisk:		InsertDisk (pPath);		break;
	case FileZip:		OpenZip (pPath);		break;
	case FileHardDisk:	MountHardDisk (pPath);		break;
	case FileScreen:	LoadScreen (pPath);		break;
	case FileSpec256:	LoadSpec256 (pPath);		break;

	case FileTape:
	case FileUnknown:	// lo demás, como cinta (ella dice si no la entiende)
		LoadTape (pPath);
		break;
	}
}

// ---------------------------------------------------------------------------
// Ficheros ZIP. Las cintas, snapshots y cartuchos se cargan al vuelo, desde la
// entrada descomprimida en memoria (ruta "ZIP:nombre"); los discos y los
// cartuchos de Microdrive, que el programa puede escribir, se sacan a SD:/tmp
// (se crea si no existe) y se cargan desde ahí. Si en el ZIP hay varios
// ficheros que se pueden cargar, se elige uno en una lista.

#define ZIP_MAX_SIZE		(32 * 1024 * 1024)
#define ZIP_TMP_DIR		"SD:/tmp"
#define ZIP_PREFIX		"ZIP:"
#define ZIP_MAX_HARDDISK	(64 * 1024 * 1024)	// un disco duro de un ZIP, a SD:/tmp

// Tamaño de un fichero de la SD o de la entrada del ZIP ya descomprimida
int CKernel::SourceSize (const char *pPath)
{
	if (strncmp (pPath, ZIP_PREFIX, 4) == 0)
	{
		return m_pZipEntry != 0 && strcmp (pPath, m_ZipEntryPath) == 0 ? (int) m_nZipEntrySize : -1;
	}

	FILINFO Info;
	if (f_stat (pPath, &Info) != FR_OK)
	{
		return -1;
	}
	return (int) Info.fsize;
}

boolean CKernel::ReadSource (const char *pPath, u8 *pBuffer, unsigned nSize)
{
	if (strncmp (pPath, ZIP_PREFIX, 4) == 0)
	{
		if (m_pZipEntry == 0 || strcmp (pPath, m_ZipEntryPath) != 0 || nSize > m_nZipEntrySize)
		{
			return FALSE;
		}
		memcpy (pBuffer, m_pZipEntry, nSize);
		return TRUE;
	}

	FIL File;
	if (f_open (&File, pPath, FA_READ | FA_OPEN_EXISTING) != FR_OK)
	{
		return FALSE;
	}
	unsigned nRead = 0;
	boolean bOK = f_read (&File, pBuffer, nSize, &nRead) == FR_OK && nRead == nSize;
	f_close (&File);
	return bOK;
}

// nUnit >= 0: desde la pantalla de unidades (Alt+U): solo los ficheros de esa
// unidad, y el elegido se monta en ella, sin reset
void CKernel::OpenZip (const char *pPath, const char *pEntry, int nUnit)
{
	m_nZipUnit = nUnit;

	FIL File;
	if (f_open (&File, pPath, FA_READ | FA_OPEN_EXISTING) != FR_OK)
	{
		ShowMessage (T ("No se puede abrir el fichero"));
		return;
	}
	unsigned nSize = f_size (&File);
	if (nSize == 0 || nSize > ZIP_MAX_SIZE)
	{
		f_close (&File);
		ShowMessage (T ("ZIP demasiado grande"));
		return;
	}

	delete [] m_pZipData;
	m_pZipData = new u8[nSize];
	unsigned nRead = 0;
	boolean bOK = m_pZipData != 0 && f_read (&File, m_pZipData, nSize, &nRead) == FR_OK && nRead == nSize;
	f_close (&File);
	if (!bOK || !m_Zip.Open (m_pZipData, nSize))
	{
		ShowMessage (T ("ZIP no válido"));
		return;
	}

	// uno concreto (lo ha elegido la web): por su nombre completo dentro del ZIP
	if (pEntry != 0)
	{
		for (unsigned i = 0; i < m_Zip.GetCount (); i++)
		{
			if (!m_Zip.IsDirectory (i) && strcmp (m_Zip.GetName (i), pEntry) == 0)
			{
				if (!IsZipLoadable (m_Zip.GetBaseName (i), 0))
				{
					break;
				}
				LoadZipEntry (i);
				return;
			}
		}
		ShowMessage (T ("No está en el ZIP"));
		return;
	}

	// ficheros que se pueden cargar (sin carpetas ni restos de macOS)
	m_nZipChoices = 0;
	for (unsigned i = 0; i < m_Zip.GetCount () && m_nZipChoices < MENU_CHOICE_ITEMS; i++)
	{
		const char *pName = m_Zip.GetName (i);
		const char *pBase = m_Zip.GetBaseName (i);
		if (   m_Zip.IsDirectory (i) || strncmp (pName, "__MACOSX", 8) == 0
		    || pBase[0] == '.' || !IsZipLoadable (pBase, 0)
		    || (nUnit >= 0 && !CMenu::IsUnitFile (nUnit, pBase)))
		{
			continue;
		}
		m_ZipChoice[m_nZipChoices++] = i;
	}

	if (m_nZipChoices == 0)
	{
		ShowMessage (nUnit >= 0 ? T ("El ZIP no tiene nada para esta unidad") : T ("El ZIP no tiene nada que cargar"));
		m_nZipUnit = -1;
		return;
	}
	if (m_nZipChoices == 1)
	{
		LoadZipEntry (m_ZipChoice[0]);
		return;
	}

	// varios: se elige en una lista
	if (!m_Menu.IsOpen ())
	{
		memcpy (m_pFrozen, m_pMachine->GetScreenBuffer (), SCREEN_WIDTH * SCREEN_HEIGHT * sizeof (TPixel));
		OpenMenu ();
		m_Input.SetCaptured (TRUE);
	}
	m_bZipChoice = TRUE;
	m_Menu.OpenChoice (T ("Elige el fichero del ZIP"));
	for (unsigned i = 0; i < m_nZipChoices; i++)
	{
		m_Menu.SetChoiceItem (i, m_Zip.GetBaseName (m_ZipChoice[i]));
	}
}

// Búsqueda en ZXDB desde el navegador de ficheros (la línea «Buscar en
// internet (ZXDB)» de la raíz, o F3): la misma búsqueda y descarga que la web
// (ZXInfo y Spectrum Computing), en su tarea de red. ZXInfo encuentra los
// títulos aunque se escriban en mayúsculas y con espacios («R TYPE»), así que
// basta la línea de texto del menú (letras, números y espacio)
void CKernel::ZXDBAsk (void)
{
	m_bZXDBInput = TRUE;
	m_Menu.OpenInput (T ("Buscar en internet (ZXDB)"), T ("Escribe el título, o una parte"),
			  T ("(letras, números y espacios)"), T ("ENTER buscar  BORRAR corregir  ESC salir"));
}

void CKernel::ZXDBSearchTitle (const char *pQuery)
{
	strncpy (m_ZXDBQuery, pQuery, sizeof m_ZXDBQuery - 1);
	m_ZXDBQuery[sizeof m_ZXDBQuery - 1] = '\0';

	CString Error;
	int nCount = ZXDBSearch (m_ZXDBQuery, m_ZXDBResults, ZXINFO_MAX_RESULTS, &Error);
	if (nCount < 0)
	{
		ShowMessage (Error);
		ZXDBAsk ();
		return;
	}
	if (nCount == 0)
	{
		ShowMessage (T ("ZXDB: no se ha encontrado nada"));
		ZXDBAsk ();
		return;
	}
	m_nZXDBResults = nCount;
	ZXDBShowResults ();
}

void CKernel::ZXDBShowResults (unsigned nSelected)
{
	m_bZXDBChoice = TRUE;
	CString Title;
	Title.Format (T ("ZXDB: %s"), m_ZXDBQuery);
	m_Menu.OpenChoice (Title);
	for (unsigned i = 0; i < m_nZXDBResults; i++)
	{
		const TZXInfoResult &R = m_ZXDBResults[i];
		CString Item, Year;
		if (R.nYear != 0)
		{
			Year.Format ("%u, ", R.nYear);
		}
		if (R.Path[0] != '\0')
		{
			Item.Format ("%s (%s%s) %s", R.Title, (const char *) Year, R.Publisher, R.Format);
		}
		else
		{
			Item.Format ("%s (%s%s) - %s", R.Title, (const char *) Year, R.Publisher, T ("sin fichero"));
		}
		m_Menu.SetChoiceItem (i, Item);
	}
	m_Menu.SetChoiceSelected (nSelected);		// al volver tras un aviso, en la misma
}

void CKernel::ZXDBChoose (unsigned nResult)
{
	if (nResult >= m_nZXDBResults)
	{
		return;
	}
	const TZXInfoResult &R = m_ZXDBResults[nResult];
	if (R.Path[0] == '\0')
	{
		ShowMessage (T ("Ese programa no tiene fichero en ZXDB"));
		ZXDBShowResults (nResult);
		return;
	}

	CString SDPath, Message;
	if (!ZXDBDownload (R.Path, &SDPath, &Message))
	{
		ShowMessage (Message);
		ZXDBShowResults (nResult);
		return;
	}
	m_Menu.Close ();
	LoadAnyFile (SDPath);			// queda en SD:/descargas para la próxima vez
	if (strcmp (m_PokeGamePath, SDPath) == 0)
	{
		PokeSetZXDBID (R.ID);		// sus pokes, por su ficha (Alt+C)
	}
}

void CKernel::LoadZipEntry (unsigned nEntry)
{
	const char *pBase = m_Zip.GetBaseName (nEntry);
	boolean bWritable = FALSE;
	if (!IsZipLoadable (pBase, &bWritable))
	{
		return;
	}

	if (bWritable && GetFileKind (pBase) == FileHardDisk && m_Zip.GetSize (nEntry) > ZIP_MAX_HARDDISK)
	{
		ShowMessage (T ("Disco duro demasiado grande para un ZIP (64 MB como mucho)"));
		m_nZipUnit = -1;
		return;
	}

	if (bWritable)
	{
		// discos, Microdrive y discos duros: a SD:/tmp, preguntando si ya están
		f_mkdir (ZIP_TMP_DIR);
		CString Path;
		Path.Format ("%s/%s", ZIP_TMP_DIR, pBase);
		FILINFO Info;
		if (f_stat (Path, &Info) == FR_OK)
		{
			if (!m_Menu.IsOpen ())
			{
				memcpy (m_pFrozen, m_pMachine->GetScreenBuffer (), SCREEN_WIDTH * SCREEN_HEIGHT * sizeof (TPixel));
				OpenMenu ();
				m_Input.SetCaptured (TRUE);
			}
			m_nZipPending = nEntry;
			m_bZipOverwriteChoice = TRUE;
			CString Title;
			Title.Format (T ("Ya está en tmp: %s"), pBase);
			m_Menu.OpenChoice (Title);
			m_Menu.SetChoiceItem (0, T ("Usar el que hay (con sus cambios)"));
			m_Menu.SetChoiceItem (1, T ("Sobrescribir con el del ZIP"));
			return;
		}
		ExtractZipToTmp (nEntry, TRUE);
		return;
	}

	// cintas, snapshots y cartuchos: al vuelo, desde memoria
	delete [] m_pZipEntry;
	m_nZipEntrySize = m_Zip.GetSize (nEntry);
	m_pZipEntry = new u8[m_nZipEntrySize > 0 ? m_nZipEntrySize : 1];
	if (m_pZipEntry == 0 || m_Zip.Extract (nEntry, m_pZipEntry, m_nZipEntrySize) != (int) m_nZipEntrySize)
	{
		delete [] m_pZipEntry;
		m_pZipEntry = 0;
		ShowMessage (T ("No se pudo descomprimir el fichero"));
		return;
	}
	strcpy (m_ZipEntryPath, ZIP_PREFIX);
	strncat (m_ZipEntryPath, pBase, sizeof m_ZipEntryPath - strlen (m_ZipEntryPath) - 1);
	ZipLoaded (m_ZipEntryPath);
}

// Lo sacado del ZIP: como al abrirlo en el navegador o, desde Alt+U, a su
// unidad (y vuelta a la pantalla de unidades)
void CKernel::ZipLoaded (const char *pPath)
{
	int nUnit = m_nZipUnit;
	m_nZipUnit = -1;
	if (nUnit < 0)
	{
		LoadAnyFile (pPath);
		return;
	}
	if (!m_Menu.IsOpen ())
	{
		memcpy (m_pFrozen, m_pMachine->GetScreenBuffer (), SCREEN_WIDTH * SCREEN_HEIGHT * sizeof (TPixel));
		OpenMenu ();
		m_Input.SetCaptured (TRUE);
	}
	MountUnit ((unsigned) nUnit, pPath);
	UpdateUnitLines ();
	m_Menu.OpenUnits ();
}

// Saca un disco o cartucho de Microdrive a SD:/tmp (si bOverwrite, o si no
// está) y lo carga desde ahí
void CKernel::ExtractZipToTmp (unsigned nEntry, boolean bOverwrite)
{
	const char *pBase = m_Zip.GetBaseName (nEntry);
	CString Path;
	Path.Format ("%s/%s", ZIP_TMP_DIR, pBase);

	if (bOverwrite)
	{
		unsigned nSize = m_Zip.GetSize (nEntry);
		u8 *pData = new u8[nSize > 0 ? nSize : 1];
		boolean bOK = pData != 0 && m_Zip.Extract (nEntry, pData, nSize) == (int) nSize;
		if (bOK)
		{
			f_mkdir (ZIP_TMP_DIR);
			FIL File;
			unsigned nWritten = 0;
			bOK =    f_open (&File, Path, FA_WRITE | FA_CREATE_ALWAYS) == FR_OK
			      && f_write (&File, pData, nSize, &nWritten) == FR_OK && nWritten == nSize;
			f_close (&File);
		}
		delete [] pData;
		if (!bOK)
		{
			ShowMessage (T ("No se pudo sacar el fichero a tmp"));
			m_nZipUnit = -1;
			return;
		}
	}

	ZipLoaded (Path);
}

// Spectranet: la flash (firmware y ajustes) está en SD:/spectranet.flash; la
// primera vez se copia de roms/spectranet.rom, que trae el firmware ya
// instalado y configurado con DHCP. No convive con la divMMC (las dos se
// paginan en 0x0008), ni con el Interface 1 ni el Multiface.
#define SNET_FLASH_FILE		"SD:/spectranet.flash"

void CKernel::InitSpectranet (void)
{
#ifndef ZX_TEST_SNET
	if (m_Options.GetAppOptionDecimal ("spectranet", 0) == 0)
	{
		return;
	}
#endif

	if (!LoadSpectranetFlash ())
	{
		m_MissingROMs.Append (m_MissingROMs.GetLength () > 0 ? " Spectranet" : "Spectranet");
		return;
	}

	if (m_pSpectrum->IsDivMMCActive ())
	{
		m_pSpectrum->SetDivMMCEnabled (FALSE);
		m_Logger.Write (FromKernel, LogWarning, "Spectranet: divMMC desactivada");
	}

	m_pSpectrum->SetSpectranetEnabled (TRUE);
	m_Logger.Write (FromKernel, LogNotice, "Spectranet activa");
}

// Carga la flash (la primera vez, o tras haberla desconectado)
boolean CKernel::LoadSpectranetFlash (void)
{
	static boolean bLoaded = FALSE;
	if (bLoaded)
	{
		return TRUE;
	}

	static u8 Flash[SNET_FLASH_SIZE];
	boolean bFromFile = FALSE;
	FIL File;
	UINT nRead = 0;
	if (f_open (&File, SNET_FLASH_FILE, FA_READ | FA_OPEN_EXISTING) == FR_OK)
	{
		bFromFile = f_read (&File, Flash, sizeof Flash, &nRead) == FR_OK && nRead == sizeof Flash;
		f_close (&File);
	}
	if (!bFromFile)
	{
		const u8 *pROM = LoadROMFile (ROMOption ("romsnet", "spectranet.rom"),
					      SNET_FLASH_SIZE);
		if (pROM == 0)
		{
			return FALSE;
		}
		memcpy (Flash, pROM, sizeof Flash);
	}

	CSpectranet *pSnet = m_pSpectrum->GetSpectranet ();
	pSnet->SetNet (&m_SnetCore0);
	pSnet->LoadFlash (Flash, sizeof Flash);
	bLoaded = TRUE;
	m_Logger.Write (FromKernel, LogNotice, "Spectranet: flash de %s",
			bFromFile ? SNET_FLASH_FILE : "roms/spectranet.rom");
	return TRUE;
}

// Periféricos que se paginan sobre la ROM (Spectranet, divMMC, memoria LEC) e
// Interface 1: no conviven, así que al conectar uno se desconectan los demás.
// Cada cambio reinicia el Spectrum. Alt+T, Alt+X y Alt+L, o el menú de
// periféricos (P en la ayuda).
void CKernel::ToggleSpectranet (void)
{
	if (m_pSpectrum->IsSpectranetEnabled ())
	{
		if (m_nSnetSaveFrames > 0)
		{
			m_nSnetSaveFrames = 0;
			SaveSpectranetFlash ();
		}
		m_pSpectrum->SetSpectranetEnabled (FALSE);
		m_pMachine->Reset ();
		ShowMessage (T ("Spectranet desconectada"));
		SyncPeripheralSettings ();
		return;
	}

	if (!LoadSpectranetFlash ())
	{
		ShowMessage (T ("Falta roms/spectranet.rom (ver LEEME)"));
		SyncPeripheralSettings ();
		return;
	}

	m_pSpectrum->SetDivMMCEnabled (FALSE);
	m_pSpectrum->SetLECConnected (FALSE);
	m_pSpectrum->SetIF1Connected (FALSE);
	m_pSpectrum->SetSpectranetEnabled (TRUE);
	m_pMachine->Reset ();
	ShowMessage (CNetworkManager::IsNetRunning () ? T ("Spectranet conectada")
						      : T ("Spectranet conectada (sin red)"));
	SyncPeripheralSettings ();
}

// La ROM de esxDOS de la interfaz: la de la divMMC (roms/esxmmc.bin o
// romesx=) o la de la divIDE (roms/esxide.bin)
const u8 *CKernel::LoadDivMMCROM (void)
{
	return m_pSpectrum->IsDivIDE () ? LoadROMFile ("esxide.bin", 0x2000)
					: LoadROMFile (ROMOption ("romesx", "esxmmc.bin"), 0x2000);
}

// esxDOS 0.9.0 para el TC2068 (roms/esxmmc2068.bin y esxide2068.bin, de Hugo
// Pinto): la divMMC o la divIDE con la ROM del 2068. Sin ella, con esa ROM
// la interfaz no está (como antes)
void CKernel::LoadDivMMCTimexROM (void)
{
	const u8 *pROM = LoadROMFile (m_pSpectrum->IsDivIDE () ? "esxide2068.bin" : "esxmmc2068.bin", 0x2000);
	if (pROM != 0)
	{
		m_pSpectrum->SetDivMMCTimexROM (pROM);	// (la copia)
		delete [] pROM;
	}
}

void CKernel::ToggleDivMMC (void)
{
	if (m_pSpectrum->IsDivMMCActive ())
	{
		m_pSpectrum->SetDivMMCEnabled (FALSE);
		m_pMachine->Reset ();
		ShowMessage (m_pSpectrum->IsDivIDE () ? T ("divIDE desconectada") : T ("divMMC desconectada"));
		SyncPeripheralSettings ();
		return;
	}

	if (m_pSpectrum->GetModel () == ModelPlus3E)
	{
		ShowMessage (T ("La divMMC no se usa en el +3e"));
		SyncPeripheralSettings ();
		return;
	}

	const u8 *pESX = LoadDivMMCROM ();
	if (pESX == 0)
	{
		ShowMessage (m_pSpectrum->IsDivIDE () ? T ("Falta roms/esxide.bin (ver LEEME)")
						      : T ("Falta roms/esxmmc.bin (ver LEEME)"));
		SyncPeripheralSettings ();
		return;
	}

	if (m_pSpectrum->IsSpectranetEnabled ())
	{
		ToggleSpectranet ();		// la desconecta (y guarda su flash)
	}
	m_pSpectrum->SetLECConnected (FALSE);
	m_pSpectrum->SetIF1Connected (FALSE);
	m_pSpectrum->SetDivMMCROM (pESX);
	LoadDivMMCTimexROM ();
	m_pSpectrum->SetDivMMCEnabled (TRUE);

	// sin tarjeta montada, la de esxDOS (con lo que haya en la carpeta esxdos_i)
	if (m_HDDPath[0] == '\0')
	{
		if (m_EsxFolder.IsEnabled ())
		{
			EsxCheckSystem ();
			EsxFolderToImage (FALSE);
		}
		FILINFO Info;
		if (f_stat ("SD:/hdd/esxdos.img", &Info) == FR_OK)
		{
			MountHardDisk ("hdd/esxdos.img", TRUE);	// reinicia la máquina
			ShowMessage (m_pSpectrum->IsDivIDE () ? T ("divIDE conectada (hdd/esxdos.img)")
							      : T ("divMMC conectada (hdd/esxdos.img)"));
			SyncPeripheralSettings ();
		return;
		}
	}

	m_pMachine->Reset ();
	if (m_pSpectrum->IsDivIDE ())
	{
		ShowMessage (m_HDDPath[0] != '\0' ? T ("divIDE conectada") : T ("divIDE conectada (sin disco)"));
	}
	else
	{
		ShowMessage (m_HDDPath[0] != '\0' ? T ("divMMC conectada") : T ("divMMC conectada (sin tarjeta)"));
	}
	SyncPeripheralSettings ();
}

void CKernel::ToggleLEC (void)
{
	if (m_pSpectrum->IsLECConnected ())
	{
		m_pSpectrum->SetLECConnected (FALSE);
		m_pMachine->Reset ();
		ShowMessage (T ("Memoria LEC desconectada"));
		SyncPeripheralSettings ();
		return;
	}

	if (m_pSpectrum->GetModel () == Model16K)
	{
		ShowMessage (T ("La memoria LEC necesita 48K o más"));
		SyncPeripheralSettings ();
		return;
	}

	if (m_pSpectrum->IsSpectranetEnabled ())
	{
		ToggleSpectranet ();
	}
	m_pSpectrum->SetDivMMCEnabled (FALSE);

	if (m_pSpectrum->SetLECConnected (TRUE))
	{
		m_pMachine->Reset ();
		ShowMessage (IsSinclair48K (m_pSpectrum->GetModel ()) ? T ("Memoria LEC conectada (528 KB)")
				 : T ("Memoria LEC conectada: úsala desde 48 BASIC"));
	}
	SyncPeripheralSettings ();
}

void CKernel::SaveSpectranetFlash (void)
{
	FIL File;
	UINT nWritten = 0;
	if (f_open (&File, SNET_FLASH_FILE, FA_WRITE | FA_CREATE_ALWAYS) == FR_OK)
	{
		f_write (&File, m_pSpectrum->GetSpectranet ()->GetFlash (), SNET_FLASH_SIZE, &nWritten);
		f_close (&File);
	}
	m_Logger.Write (FromKernel, LogNotice, "Spectranet: flash guardada (%u bytes)", nWritten);
}

////////////////////////////////////////////////////////////////////////////////
// Pantallas de configuración (F1 y luego C)

// Valores de arranque: los de cmdline.txt
void CKernel::LoadSettings (void)
{
	// Se leen del propio cmdline.txt: es donde se guardan, y Circle se queda
	// algunas opciones para sí (sounddev) y no las devuelve como opciones de
	// la aplicación, así que con m_Options saldría siempre el valor por defecto
	// (y al guardar se perdería, por ejemplo, la salida por el jack)
	static char CmdLine[1024] CACHE_ALIGN;
	CmdLine[0] = '\0';
	FIL File;
	UINT nRead = 0;
	if (m_bSDMounted && f_open (&File, "SD:/cmdline.txt", FA_READ | FA_OPEN_EXISTING) == FR_OK)
	{
		f_read (&File, CmdLine, sizeof CmdLine - 1, &nRead);
		f_close (&File);
	}
	CmdLine[nRead] = '\0';

	for (unsigned i = 0; i < m_Settings.GetCount (); i++)
	{
		const TSettingDef &Def = m_Settings.GetDef (i);
		char Value[SETTING_VALUE_LEN];
		if (FindCmdLineOption (CmdLine, Def.pKey, Value, sizeof Value))
		{
			m_Settings.SetValue (i, Value);
		}
		else if (strcmp (Def.pKey, "sounddev") == 0 && *m_Options.GetSoundDevice () != '\0')
		{
			m_Settings.SetValue (i, m_Options.GetSoundDevice ());
		}
		else if (FindKeyRoleOption (Def.pKey) >= 0)
		{
			// sin ella, lo que decía kbdfire= (la opción de antes, que al
			// guardar se quita: ver CSettings::Merge)
			char Old[SETTING_VALUE_LEN];
			m_Settings.SetValue (i, LegacyKeyRole (FindCmdLineOption (CmdLine, "kbdfire", Old, sizeof Old) ? Old : "win",
							      (TRoleKey) FindKeyRoleOption (Def.pKey)));
		}
		else if (strcmp (Def.pKey, "gpiokbd") == 0 && HasGPIO26Pins ())
		{
			m_Settings.SetValue (i, m_Options.GetAppOptionString (Def.pKey, "0"));	// (como al arrancar)
		}
		else
		{
			m_Settings.SetValue (i, m_Options.GetAppOptionString (Def.pKey, Def.pDefault));
		}
	}
	m_Settings.SetGPIO26Pins (HasGPIO26Pins ());
	m_Settings.SetTV (m_Video.IsTV ());
	switch (CMachineInfo::Get ()->GetMachineModel ())	// (sin compuesto sin Linux)
	{
	case MachineModel400:
	case MachineModel5:
	case MachineModel500:
	case MachineModelCM5:
	case MachineModelCM5Lite:
		m_Settings.SetComposite (FALSE);
		break;
	default:
		break;
	}

	// el escalado de la GPU, de config.txt (sin la línea, la GPU usa el 6;
	// con otro valor, sale el parecido, pero solo se escribe si se cambia)
	m_ConfigScaling = "6";
	static char Config[CONFIG_TXT_MAX] CACHE_ALIGN;
	Config[0] = '\0';
	if (m_bSDMounted && ReadTextFile ("SD:/config.txt", Config, sizeof Config))
	{
		char Value[8];
		if (ConfigTxtGet (Config, "scaling_kernel", Value, sizeof Value))
		{
			int n = atoi (Value);
			m_ConfigScaling = n >= 8 ? "8" : n >= 5 ? "6" : "3";
		}
	}
	m_Settings.SetValue ("scaling_kernel", m_ConfigScaling);
	ApplyHvsScaling ();

	// el modo HDMI, también de config.txt (con hdmi_safe=1, «seguro», que en
	// el menú es «automático»: guardar entonces quita hdmi_safe)
	LoadHDMIConfig (m_bSDMounted && Config[0] != '\0' ? Config : 0);
	if (!m_bHDMIBootKnown)			// (el de este arranque: «Frecuencia de la pantalla»)
	{
		m_bHDMIBootKnown = TRUE;
		m_bHDMISafeBoot = strcmp (m_ConfigHDMI, "safe") == 0;
		m_bCompositeBoot = strcmp (m_ConfigVideo, "hdmi") != 0;
	}
	m_Settings.SetValue ("hdmi_mode", strcmp (m_ConfigHDMI, "safe") == 0 ? "auto" : (const char *) m_ConfigHDMI);
	m_Settings.SetValue ("video", m_ConfigVideo);

	m_Settings.ClearDirty ();
	m_bSettingsLoaded = TRUE;
	m_Menu.SetSettings (&m_Settings);
	UpdateRows ();				// lo que dicen las filas de la página 10
}

// Valor de una opción en la primera línea de cmdline.txt (la última si se repite)
boolean CKernel::FindCmdLineOption (const char *pCmdLine, const char *pKey, char *pValue, unsigned nSize)
{
	boolean bFound = FALSE;
	unsigned nKey = strlen (pKey);
	const char *p = pCmdLine;
	while (*p != '\0' && *p != '\r' && *p != '\n')
	{
		while (*p == ' ' || *p == '\t')
		{
			p++;
		}
		const char *pToken = p;
		p = CmdLineTokenEnd (p);		// (autorun="a b.tap": una sola)
		if (   (unsigned) (p - pToken) > nKey && strncmp (pToken, pKey, nKey) == 0
		    && pToken[nKey] == '=')
		{
			CmdLineUnquote (pToken + nKey + 1, p - pToken - nKey - 1, pValue, nSize);
			bFound = TRUE;
		}
	}
	return bFound;
}

// Lo que se cambia con las teclas (F4, F6, F7, F9, F10, Alt+B, Alt+S, Alt+I y
// los periféricos) pasa a la configuración, para poder guardarlo con G. Solo
// lo que cambia el usuario: lo que cambia solo (por ejemplo, el modelo al
// cargar un snapshot de 128K) no se toca, para no guardarlo sin querer.
void CKernel::SyncSetting (const char *pKey)
{
	const char *pValue = 0;
	CString Value;

	if (strcmp (pKey, "model") == 0)
	{
		pValue = CurrentModelKey ();
	}
	else if (strcmp (pKey, "issue") == 0)		pValue = m_pSpectrum->IsIssue2 () ? "2" : "3";
	else if (strcmp (pKey, "ay48") == 0)		pValue = m_pSpectrum->GetAYInterface () ? "1" : "0";
	else if (strcmp (pKey, "pentff") == 0)		pValue = m_pSpectrum->GetPentagonPortFF () ? "1" : "0";
	else if (strcmp (pKey, "covox") == 0)		pValue = m_pSpectrum->GetCovox () ? "1" : "0";
	else if (strcmp (pKey, "pentturbo") == 0)	pValue = m_pSpectrum->GetPentagonTurbo () ? "1" : "0";
	else if (strcmp (pKey, "tkmem") == 0)		pValue = m_pSpectrum->GetTKMEM () ? "1" : "0";
	else if (strcmp (pKey, "tkshadow") == 0)	pValue = m_pSpectrum->GetTKShadow () ? "1" : "0";
	else if (strcmp (pKey, "tkturbo") == 0)		pValue = m_bTKTurbo ? "1" : "0";
	else if (strcmp (pKey, "logsd") == 0)		pValue = m_nLogSD >= 2 ? "2" : m_nLogSD == 1 ? "1" : "0";
	else if (strcmp (pKey, "scorpturbo") == 0)	pValue = m_pSpectrum->GetScorpionTurbo () ? "1" : "0";
	else if (strcmp (pKey, "scorpprof") == 0)	pValue = m_pSpectrum->GetScorpionProfROM () ? "1" : "0";
	else if (strcmp (pKey, "smuc") == 0)		pValue = m_pSpectrum->GetSMUC () ? "1" : "0";
	else if (strcmp (pKey, "gs") == 0)
	{
		Value.Format ("%u", m_pSpectrum->GetGeneralSound ());
		pValue = Value;
	}
	else if (strcmp (pKey, "aceram") == 0 && m_pJupiterAce != 0)
	{
		Value.Format ("%u", m_pJupiterAce->GetRAMExpansion ());	// (un .ace la sube)
		pValue = Value;
	}
	else if (strcmp (pKey, "samram") == 0 && m_pSAM != 0)	pValue = m_pSAM->GetRAMSize () == 256 ? "256" : "512";
	else if (strcmp (pKey, "samext") == 0 && m_pSAM != 0)
	{
		Value.Format ("%u", m_pSAM->GetExternalRAM ());
		pValue = Value;
	}
	else if (strcmp (pKey, "gluk") == 0)		pValue = m_pSpectrum->GetGluk () ? "1" : "0";
	else if (strcmp (pKey, "specdrum") == 0)
	{
		static char List[SETTING_VALUE_LEN];
		ModelListFromMask (m_pSpectrum->GetSpecDrumModels (), List, sizeof List, ModelCanSpecDrum);
		pValue = List;
	}
	else if (strcmp (pKey, "soundrive") == 0)
	{
		static char List[SETTING_VALUE_LEN];
		ModelListFromMask (m_pSpectrum->GetSoundriveModels (), List, sizeof List, ModelCanSoundrive);
		pValue = List;
	}
	else if (strcmp (pKey, "sdmode") == 0)		pValue = m_pSpectrum->GetSoundriveMode () == 2 ? "2" : "1";
	else if (strcmp (pKey, "turbosound") == 0)
	{
		static char List[SETTING_VALUE_LEN];
		ModelListFromMask (m_pSpectrum->GetTurboSoundModels (), List, sizeof List);
		pValue = List;
	}
	else if (strcmp (pKey, "tsfm") == 0)
	{
		static char List[SETTING_VALUE_LEN];
		ModelListFromMask (m_pSpectrum->GetTSFMModels (), List, sizeof List);
		pValue = List;
	}
	else if (strcmp (pKey, "beta128") == 0)
	{
		static char List[SETTING_VALUE_LEN];
		ModelListFromMask (m_pSpectrum->GetBeta128Models (), List, sizeof List, ModelCanBeta);
		pValue = List;
	}
	else if (strcmp (pKey, "speed") == 0)
	{
		Value.Format ("%u", m_nSpeed);
		pValue = Value;
	}
	else if (strcmp (pKey, "border") == 0)
	{
		static const char *Borders[] = {"none", "standard", "full", "huge"};
		pValue = Borders[m_BorderSize % 4];
	}
	else if (strcmp (pKey, "scanlines") == 0)	pValue = m_bScanlines ? "1" : "0";
	else if (strcmp (pKey, "intscale") == 0)	pValue = m_Video.GetIntegerScale () ? "1" : "0";
	else if (strcmp (pKey, "refresh") == 0)		pValue = RefreshModeString (m_nRefreshMode);
	else if (strcmp (pKey, "genlock") == 0)		pValue = m_bGenlock ? "1" : "0";
	else if (strcmp (pKey, "pureblack") == 0)	pValue = m_pSpectrum->IsPureBlack () ? "1" : "0";
	else if (strcmp (pKey, "invesbright") == 0)	pValue = m_pSpectrum->IsInvesBrightError () ? "1" : "0";
	else if (strcmp (pKey, "spectrumcart") == 0)	pValue = m_pSpectrum->IsSpectrumCartridge () ? "1" : "0";
	else if (strcmp (pKey, "spec256col") == 0)	pValue = m_pSpectrum->IsSpec256Original () ? "1" : "0";
	else if (strcmp (pKey, "spec256mix") == 0)	pValue = m_pSpectrum->IsSpec256Mix () ? "1" : "0";
	else if (strcmp (pKey, "spec256credit") == 0)	pValue = m_bSpec256Credit ? "1" : "0";
	else if (strcmp (pKey, "indicators") == 0)	pValue = m_bIndicators ? "1" : "0";
	else if (strcmp (pKey, "volume") == 0)
	{
		Value.Format ("%u", m_nVolume);
		pValue = Value;
	}
	else if (strcmp (pKey, "aystereo") == 0)
	{
		static const char *Stereo[] = {"abc", "acb", "bac", "mono"};
		pValue = Stereo[m_pSpectrum->GetAY ()->GetStereoMode () % 4];
	}
	else if (strcmp (pKey, "tape") == 0)
	{
		TTapeMode TapeMode = m_pSpectrum->GetTapeMode ();
		pValue = TapeMode == TapeModeFlash ? "flash" : (TapeMode == TapeModeNormal ? "normal" : "fast");
	}
	else if (strcmp (pKey, "tapeaccel") == 0)	pValue = m_pSpectrum->GetLoaderAcceleration () ? "1" : "0";
	else if (strcmp (pKey, "diskaccel") == 0)	pValue = m_pSpectrum->GetDiskAcceleration () ? "1" : "0";
	else if (strcmp (pKey, "tkula") == 0)
	{
		static const char *ULAs[] = {"50", "60", "ferranti"};
		pValue = ULAs[m_pSpectrum->GetTKULA ()];
	}
	else if (strcmp (pKey, "joystick") == 0)
	{
		const char *const *Joy = JoystickKeys;
		pValue = Joy[m_Keyboard.GetJoystickMode () % JoystickModeCount];
	}
	else if (strcmp (pKey, "joystick2") == 0)
	{
		const char *const *Joy = JoystickKeys;
		pValue = Joy[m_Keyboard.GetJoystickMode2 () % JoystickModeCount];
	}
	else if (strcmp (pKey, "cursors") == 0)
	{
		static const char *Cursors[CursorModeCount] = {"both", "keys", "joystick"};
		pValue = Cursors[m_Keyboard.GetCursorMode () % CursorModeCount];
	}
	else if (strcmp (pKey, "spectranet") == 0)	pValue = m_pSpectrum->IsSpectranetEnabled () ? "1" : "0";
	else if (strcmp (pKey, "divmmc") == 0)
		pValue = !m_pSpectrum->IsDivMMCActive () ? "0" : m_pSpectrum->IsDivIDE () ? "divide" : "esxdos";
	else if (strcmp (pKey, "lec") == 0)		pValue = m_pSpectrum->IsLECConnected () ? "1" : "0";

	int n = m_Settings.Find (pKey);
	if (pValue != 0 && n >= 0 && strcmp (m_Settings.GetValue (n), pValue) != 0)
	{
		m_Settings.SetValue (pKey, pValue);	// (marca "sin guardar")
	}
}

// Los periféricos que se paginan sobre la ROM: al conectar uno se desconectan
// los demás
void CKernel::SyncPeripheralSettings (void)
{
	SyncSetting ("spectranet");
	SyncSetting ("divmmc");
	SyncSetting ("lec");
}

// Aplica en vivo una opción recién cambiada (las que no son "en vivo" se
// quedan para el próximo arranque)
void CKernel::ApplySetting (unsigned nIndex)
{
	const TSettingDef &Def = m_Settings.GetDef (nIndex);
	const char *pKey = Def.pKey;
	const char *pValue = m_Settings.GetValue (nIndex);
	CString Message;

	if (!Def.bLive)
	{
		Message.Format (T ("%s: %s (al reiniciar)"), T (Def.pLabel), m_Settings.GetValueName (nIndex));
		ShowMessage (Message);
		return;
	}

	if (strcmp (pKey, "webprotect") == 0)
	{
		m_Network.SetWebProtect (strcmp (pValue, "0") != 0);
	}
	else if (strcmp (pKey, "webedit") == 0)
	{
		m_Network.SetWebEdit (WebEditValue (pValue));
	}
	else if (strcmp (pKey, "webconfig") == 0)
	{
		m_Network.SetWebConfig (strcmp (pValue, "0") != 0);
	}
	else if (strcmp (pKey, "weblog") == 0)
	{
		m_Network.SetWebLog (strcmp (pValue, "1") == 0);
	}
	else if (strcmp (pKey, "debugweb") == 0)
	{
		m_Network.SetWebDebug (strcmp (pValue, "1") == 0);
		if (strcmp (pValue, "1") != 0)
		{
			m_Debug.ClearBreaks ();		// (apagado: que no pare nada)
			m_Debug.ClearWatches ();
			m_Debug.ClearRasters ();
			m_Debug.SetTrace (false);
			m_Debug.SetHeat (false);
			m_Debug.SetPortLog (false);
			UpdateDebugHooks ();
			m_Debug.Stop ();
		}
	}
	else if (strcmp (pKey, "lang") == 0)
	{
		m_I18n.SetLanguage (pValue);
		SetupHardDiskList ();		// ("ninguno" en el idioma nuevo)
		SetupROMLists ();
	}
	else if (strcmp (pKey, "model") == 0)
	{
		const TModelInfo *pInfo = FindModel (pValue);
		if (pInfo != 0)
		{
			if (m_pSpectrum->IsModelAvailable (pInfo->Model))
			{
				SetModel (pInfo->Model);
			}
			else
			{
				ShowMessage (T ("Falta la ROM de ese modelo (se guarda igual)"));
			}
		}
		unsigned nOther = FindOtherModel (pValue);
		if (nOther < OtherModelCount && ActiveOtherModel () != (TOtherModel) nOther)
		{
			StartOtherModel ((TOtherModel) nOther);	// (si falta la ROM, lo avisa)
		}
	}
	else if (strcmp (pKey, "issue") == 0)		m_pSpectrum->SetIssue2 (strcmp (pValue, "2") == 0);
	else if (strcmp (pKey, "ay48") == 0)		m_pSpectrum->SetAYInterface (strcmp (pValue, "1") == 0);
	else if (strcmp (pKey, "pentff") == 0)		m_pSpectrum->SetPentagonPortFF (strcmp (pValue, "1") == 0);
	else if (strcmp (pKey, "covox") == 0)		m_pSpectrum->SetCovox (strcmp (pValue, "1") == 0);
	else if (strcmp (pKey, "pentturbo") == 0)	m_pSpectrum->SetPentagonTurbo (strcmp (pValue, "1") == 0);
	else if (strcmp (pKey, "tkmem") == 0)		m_pSpectrum->SetTKMEM (strcmp (pValue, "1") == 0);	// (con un TK, reset)
	else if (strcmp (pKey, "tkshadow") == 0)	m_pSpectrum->SetTKShadow (strcmp (pValue, "1") == 0);
	else if (strcmp (pKey, "tkturbo") == 0)		m_bTKTurbo = strcmp (pValue, "1") == 0;	// (desde el bloque siguiente)
	else if (strcmp (pKey, "logsd") == 0)		m_nLogSD = atoi (pValue);
	else if (strcmp (pKey, "scorpturbo") == 0)	m_pSpectrum->SetScorpionTurbo (strcmp (pValue, "1") == 0);
	else if (strcmp (pKey, "scorpprof") == 0)	m_pSpectrum->SetScorpionProfROM (strcmp (pValue, "1") == 0);	// (reset)
	else if (strcmp (pKey, "smuc") == 0)		m_pSpectrum->SetSMUC (strcmp (pValue, "1") == 0);
	else if (strcmp (pKey, "gs") == 0)		m_pSpectrum->SetGeneralSound (atoi (pValue));
	else if (strcmp (pKey, "soundrive") == 0)	m_pSpectrum->SetSoundriveModels (ModelMaskFromList (pValue, ModelCanSoundrive));
	else if (strcmp (pKey, "sdmode") == 0)		m_pSpectrum->SetSoundriveMode (atoi (pValue));
	else if (strcmp (pKey, "specdrum") == 0)	m_pSpectrum->SetSpecDrumModels (ModelMaskFromList (pValue, ModelCanSpecDrum));
	else if (strcmp (pKey, "gluk") == 0)		m_pSpectrum->SetGluk (strcmp (pValue, "1") == 0);	// (al hacer reset)
	else if (strcmp (pKey, "turbosound") == 0)	m_pSpectrum->SetTurboSoundModels (ModelMaskFromList (pValue));
	else if (strcmp (pKey, "tsfm") == 0)		m_pSpectrum->SetTSFMModels (ModelMaskFromList (pValue));
	else if (strcmp (pKey, "beta128") == 0)		m_pSpectrum->SetBeta128Models (ModelMaskFromList (pValue, ModelCanBeta));
	else if (strcmp (pKey, "speed") == 0)		m_nSpeed = atoi (pValue);
	else if (strcmp (pKey, "ulaplus") == 0)		m_pSpectrum->SetULAplusEnabled (strcmp (pValue, "1") == 0);
	else if (strcmp (pKey, "snow") == 0)		m_pSpectrum->SetSnowEnabled (strcmp (pValue, "0") != 0);
	else if (strcmp (pKey, "ulatiming") == 0)	m_pSpectrum->SetINTTiming (ParseINTTiming (pValue));
	else if (strcmp (pKey, "pureblack") == 0)	m_pSpectrum->SetPureBlack (strcmp (pValue, "1") == 0);
	else if (strcmp (pKey, "invesbright") == 0)	m_pSpectrum->SetInvesBrightError (strcmp (pValue, "1") == 0);
	else if (strcmp (pKey, "spec256col") == 0)	m_pSpectrum->SetSpec256Original (strcmp (pValue, "1") == 0);
	else if (strcmp (pKey, "spec256mix") == 0)	m_pSpectrum->SetSpec256Mix (strcmp (pValue, "1") == 0);
	else if (strcmp (pKey, "spec256credit") == 0)	m_bSpec256Credit = strcmp (pValue, "1") == 0;
	else if (strcmp (pKey, "spectrumcart") == 0)
	{
		m_pSpectrum->SetSpectrumCartridge (strcmp (pValue, "1") == 0);
		if (strcmp (pValue, "1") == 0 && !m_pSpectrum->IsModelAvailable (ModelTC2048))
		{
			ShowMessage (T ("Falta roms/tc2048.rom (ver LEEME)"));
		}
	}
	else if (strcmp (pKey, "indicators") == 0)	m_bIndicators = strcmp (pValue, "1") == 0;
	else if (strcmp (pKey, "border") == 0 || strcmp (pKey, "scanlines") == 0 || strcmp (pKey, "intscale") == 0)
	{
		m_Video.SetIntegerScale (strcmp (m_Settings.GetValue (m_Settings.Find ("intscale")), "1") == 0);
		static const char *Borders[] = {"none", "standard", "full", "huge"};
		const char *pBorder = m_Settings.GetValue (m_Settings.Find ("border"));
		for (unsigned i = 0; i < 4; i++)
		{
			if (strcmp (pBorder, Borders[i]) == 0)
			{
				m_BorderSize = (TBorderSize) i;
			}
		}
		m_bScanlines = strcmp (m_Settings.GetValue (m_Settings.Find ("scanlines")), "1") == 0;
		SetVideoMode (m_BorderSize, m_bScanlines);
		if (m_bScanlines && !m_Video.GetScanlines ())
		{
			m_bScanlines = FALSE;
			ShowMessage (T ("Scanlines: pantalla demasiado pequeña"));
		}
	}
	else if (strcmp (pKey, "volume") == 0)
	{
		SetVolume (atoi (pValue));
		m_bMute = FALSE;
	}
	else if (strcmp (pKey, "refresh") == 0)
	{
		SetRefreshMode (RefreshModeFromString (pValue));
	}
	else if (strcmp (pKey, "genlock") == 0)
	{
		SetGenlock (strcmp (pValue, "1") == 0);
	}
	else if (strcmp (pKey, "aystereo") == 0)
	{
		static const char *Stereo[] = {"abc", "acb", "bac", "mono"};
		for (unsigned i = 0; i < 4; i++)
		{
			if (strcmp (pValue, Stereo[i]) == 0)
			{
				m_pSpectrum->GetAY ()->SetStereoMode ((TAYStereoMode) i);
			}
		}
	}
	else if (strcmp (pKey, "tapesound") == 0)
	{
		m_pSpectrum->GetAudio ()->SetTapeSound (strcmp (pValue, "1") == 0);
		if (m_pZX81Machine != 0)
		{
			m_pZX81Machine->GetAudio ()->SetTapeSound (strcmp (pValue, "1") == 0);
		}
		if (m_pJupiterAce != 0)
		{
			m_pJupiterAce->GetAudio ()->SetTapeSound (strcmp (pValue, "1") == 0);
		}
		if (m_pSAM != 0)
		{
			m_pSAM->GetAudio ()->SetTapeSound (strcmp (pValue, "1") == 0);
		}
	}
	else if (strcmp (pKey, "tapeaccel") == 0)	m_pSpectrum->SetLoaderAcceleration (strcmp (pValue, "1") == 0);
	else if (strcmp (pKey, "diskaccel") == 0)
	{
		m_pSpectrum->SetDiskAcceleration (strcmp (pValue, "1") == 0);
		if (m_pSAM != 0)
		{
			m_pSAM->SetDiskAcceleration (strcmp (pValue, "1") == 0);
		}
	}
	else if (   strcmp (pKey, "p3elang") == 0 || strncmp (pKey, "rom", 3) == 0
		 || strcmp (pKey, "plus2aver") == 0 || strcmp (pKey, "plus3ver") == 0)
	{
		// ROMs: se cargan ya; la del modelo en uso reinicia el Spectrum
		if (   strcmp (pKey, "romif1") == 0 || strcmp (pKey, "romesx") == 0
		    || strcmp (pKey, "romtrdos") == 0 || strcmp (pKey, "romgluk") == 0
		    || strcmp (pKey, "romprof") == 0 || strcmp (pKey, "romgs") == 0)
		{
			ReloadPeripheralROM (pKey);
		}
		for (unsigned i = 0; i < ModelROMCount; i++)
		{
			const char *pVersionKey = ModelROMVersionOption (GetModelROMInfo (i).Model);
			if (   strcmp (pKey, GetModelROMInfo (i).pROMOption) == 0
			    || (strcmp (pKey, "p3elang") == 0 && GetModelROMInfo (i).Model == ModelPlus3E)
			    || (pVersionKey != 0 && strcmp (pKey, pVersionKey) == 0))
			{
				ReloadModelROM (i);
			}
		}
	}
	else if (strcmp (pKey, "hdd") == 0)
	{
		// disco duro: se monta ya (como al arrancar); "ninguno" no desmonta el
		// que haya (eso, con Alt+U)
		if (m_bSDMounted && *pValue != '\0' && strcmp (pValue, "none") != 0 && strcmp (pValue, "0") != 0)
		{
			if (m_HDDPath[0] != '\0')
			{
				m_pSpectrum->GetSDCard ()->Insert (0);
				m_HardDisk.Flush ();
				m_HardDisk.Close ();
				m_HDDPath[0] = '\0';
			}
			CString Path;
			Path.Format (strncmp (pValue, "SD:", 3) == 0 ? "%s" : "SD:/%s", pValue);
			MountHardDisk (Path, TRUE);
		}
	}
	else if (strcmp (pKey, "tz") == 0 || strcmp (pKey, "dst") == 0)
	{
		m_Network.SetTimeZone (ParseTimeZone (m_Settings.GetValue (m_Settings.Find ("tz"))),
				       CNetworkManager::ParseSummerTime (m_Settings.GetValue (m_Settings.Find ("dst"))));
	}
	else if (strcmp (pKey, "tlsverify") == 0)	m_Network.SetTLSVerify (strcmp (pValue, "0") != 0);
	else if (strcmp (pKey, "filechanges") == 0)	m_Menu.SetFileChanges (strcmp (pValue, "0") != 0);
	else if (strcmp (pKey, "earinvert") == 0)
	{
		if (m_pEarSource != 0)
		{
			m_pEarSource->SetInvert (strcmp (pValue, "1") == 0);	// (solo la del GPIO)
		}
	}
	else if (strcmp (pKey, "tkrom") == 0 || strcmp (pKey, "tklang") == 0)
	{
		// la ROM o su idioma: se cargan ya y, con un TK, se reinicia con ella
		const char *pROM = strcmp (pKey, "tkrom") == 0 ? pValue : m_Settings.GetValue (m_Settings.Find ("tkrom"));
		const char *pLang = strcmp (pKey, "tklang") == 0 ? pValue : m_Settings.GetValue (m_Settings.Find ("tklang"));
		LoadTKROMs (pROM, pLang, m_Settings.GetValue (m_Settings.Find ("lang")), TRUE);
	}
	else if (strcmp (pKey, "zx81save") == 0)
	{
		ConfigureZX81Save ();
	}
	else if (strcmp (pKey, "aceram") == 0)
	{
		if (m_pJupiterAce != 0)
		{
			ConfigureJupiterAce ();	// (la memoria: con reset)
		}
	}
	else if (strcmp (pKey, "samram") == 0 || strcmp (pKey, "samext") == 0)
	{
		if (m_pSAM != 0)
		{
			ConfigureSAM ();	// (la memoria: apaga y enciende)
		}
	}
	else if (strcmp (pKey, "samhdd") == 0)
	{
		if (m_pSAM != 0)
		{
			ChangeSAMHardDisk ();	// (ídem, si cambia)
		}
	}
	else if (strcmp (pKey, "samdos") == 0)
	{
		if (m_pSAM != 0)
		{
			ConfigureSAMDOS ();
		}
	}
	else if (strcmp (pKey, "samsid") == 0 || strcmp (pKey, "samblue") == 0)
	{
		if (m_pSAM != 0)
		{
			ConfigureSAMSound ();
		}
	}
	else if (strcmp (pKey, "acesound") == 0)
	{
		if (m_pJupiterAce != 0)
		{
			ConfigureAceSound ();
		}
	}
	else if (strcmp (pKey, "zx81tapemsg") == 0)
	{
		m_bZX8xTapeMessages = strcmp (pValue, "1") == 0;	// (los avisos de la carga real)
	}
	else if (strcmp (pKey, "zx81vhold") == 0)
	{
		if (m_pZX81Machine != 0)
		{
			m_pZX81Machine->SetVHoldAuto (strcmp (pValue, "auto") == 0);	// (el mando de la tele: sin reset)
		}
	}
	else if (strcmp (pKey, "zx81sound") == 0 || strcmp (pKey, "zx81tv") == 0 || strcmp (pKey, "zx81printer") == 0)
	{
		if (m_pZX81Machine != 0)
		{
			ConfigureZX81Sound ();	// (sin reset)
		}
	}
	else if (strncmp (pKey, "zx81", 4) == 0 && strcmp (pKey, "zx81kbd") != 0)
	{
		if (m_pZX81Machine != 0)
		{
			ConfigureZX81 ();	// (la placa cambia: con reset)
		}
	}
	else if (strcmp (pKey, "tkula") == 0)
	{
		m_pSpectrum->SetTKULA (strcmp (pValue, "60") == 0 ? TKULA60Hz
				       : strcmp (pValue, "ferranti") == 0 ? TKULAFerranti : TKULA50Hz);
		TModel Current = m_pSpectrum->GetModel ();
		if (ModelHas (Current, MODEL_TK))
		{
			SetModel (Current);		// con los tiempos de la ULA nueva
		}
	}
	else if (strcmp (pKey, "beeperfilter") == 0)	m_pMachine->GetAudio ()->SetBeeperFilter (strcmp (pValue, "1") == 0);
	else if (strcmp (pKey, "speaker") == 0)
	{
		strncpy (m_Speaker, pValue, sizeof m_Speaker - 1);
		m_Speaker[sizeof m_Speaker - 1] = '\0';
		ApplySpeaker ();
	}
	else if (strcmp (pKey, "tape") == 0)
	{
		m_pSpectrum->SetTapeMode (strcmp (pValue, "flash") == 0 ? TapeModeFlash
					  : (strcmp (pValue, "normal") == 0 ? TapeModeNormal : TapeModeFast));
		ApplyTapeMode ();
		if (m_pZX81Machine != 0)
		{
			m_pZX81Machine->SetRealLoad (strcmp (pValue, "normal") == 0);
		}
		if (m_pJupiterAce != 0)
		{
			m_pJupiterAce->SetRealLoad (strcmp (pValue, "normal") == 0);
		}
	}
	else if (strcmp (pKey, "savetrap") == 0)
	{
		m_pSpectrum->SetSaveHandler (m_bSDMounted && strcmp (pValue, "1") == 0 ? this : 0);
		if (m_pSAM != 0)
		{
			m_pSAM->SetSaveHandler (m_bSDMounted && strcmp (pValue, "1") == 0 ? this : 0);
		}
		ConfigureZX81Save ();	// (el ZX80/ZX81 y el Ace de verdad)
	}
	else if (strcmp (pKey, "savefmt") == 0)		m_bSaveTZX = strcmp (pValue, "tzx") == 0;
	else if (strcmp (pKey, "snapformat") == 0)
	{
		m_nSnapFormat = strcmp (pValue, "sna") == 0 ? 1 : (strcmp (pValue, "szx") == 0 ? 2 : 0);
	}
	else if (strcmp (pKey, "joystick") == 0)
	{
		const char *const *Joy = JoystickKeys;
		for (unsigned i = 0; i < JoystickModeCount; i++)
		{
			if (strcmp (pValue, Joy[i]) == 0)
			{
				m_Keyboard.SetJoystickMode ((TJoystickMode) i);
			}
		}
		CheckJoystickPair ();
		UpdatePadPlayers ();
	}
	else if (strcmp (pKey, "joystick2") == 0)
	{
		const char *const *Joy = JoystickKeys;
		for (unsigned i = 0; i < JoystickModeCount; i++)
		{
			if (strcmp (pValue, Joy[i]) == 0)
			{
				m_Keyboard.SetJoystickMode2 ((TJoystickMode) i);
			}
		}
		CheckJoystickPair ();
		UpdatePadPlayers ();
	}
	else if (strcmp (pKey, "pad1") == 0 || strcmp (pKey, "pad2") == 0 || strcmp (pKey, "padextra") == 0)
	{
		UpdatePadPlayers ();			// el valor ya está en m_Settings
	}
	else if (strcmp (pKey, "f5") == 0)
	{
		m_bF5Files = strcmp (pValue, "files") == 0;
	}
	else if (strcmp (pKey, "zx81kbd") == 0)
	{
		// la ROM lo mira al arrancar; con el ZX81 puesto, PRINT USR 8255/8252
		if (IsZX81Active ())
		{
			ShowMessage (T ("Teclado del ZX81: al volver a arrancarlo"));
		}
	}
	else if (strcmp (pKey, "mousesens") == 0)
	{
		m_Keyboard.SetMouseSensitivity (atoi (pValue));
	}
	else if (strcmp (pKey, "cursors") == 0)
	{
		m_Keyboard.SetCursorMode (strcmp (pValue, "keys") == 0 ? CursorKeysOnly
					  : (strcmp (pValue, "joystick") == 0 ? CursorJoystickOnly : CursorBoth));
	}
	else if (FindKeyRoleOption (pKey) >= 0)		// tabkey=, winkeys=...
	{
		m_Keyboard.SetKeyRole ((TRoleKey) FindKeyRoleOption (pKey), ParseKeyRole (pValue));
	}
	else if (strcmp (pKey, "logifn") == 0)
	{
		m_bLogitechFn = strcmp (pValue, "1") == 0;
		m_bLogitechRestore = TRUE;		// también para volver a «con Fn»
		for (unsigned i = 0; i < MAX_KEYBOARDS; i++)
		{
			m_bLogitechResend[i] = TRUE;
		}
	}
	else if (strcmp (pKey, "recreated") == 0)
	{
		m_RecreatedMode = strcmp (pValue, "auto") == 0 ? RecreatedAuto
				: (strcmp (pValue, "1") == 0 ? RecreatedForced : RecreatedOff);
		for (unsigned i = 0; i < MAX_KEYBOARDS; i++)
		{
			m_Recreated[i].Reset (m_RecreatedMode);
		}
	}
	else if (strcmp (pKey, "spectranet") == 0)
	{
		if ((strcmp (pValue, "1") == 0) != m_pSpectrum->IsSpectranetEnabled ())
		{
			ToggleSpectranet ();
		}
	}
	else if (strcmp (pKey, "divmmc") == 0)
	{
		// no, divMMC (esxdos) o divIDE (divide): se desconecta la que haya y
		// se conecta la elegida
		boolean bWant = strcmp (pValue, "0") != 0;
		boolean bIDE = strcmp (pValue, "divide") == 0;
		if (m_pSpectrum->IsDivMMCActive () && (!bWant || bIDE != m_pSpectrum->IsDivIDE ()))
		{
			ToggleDivMMC ();
		}
		if (bWant && !m_pSpectrum->IsDivMMCActive ())
		{
			m_pSpectrum->SetDivIDE (bIDE);
			ToggleDivMMC ();
		}
	}
	else if (strcmp (pKey, "lec") == 0)
	{
		if ((strcmp (pValue, "1") == 0) != m_pSpectrum->IsLECConnected ())
		{
			ToggleLEC ();
		}
	}
	else if (strcmp (pKey, "if1") == 0)
	{
		m_nIF1Mode = strcmp (pValue, "0") == 0 ? 0 : (strcmp (pValue, "1") == 0 ? 1 : 2);
		m_pSpectrum->SetIF1Connected (m_nIF1Mode == 1);
	}
	else if (strcmp (pKey, "multiface") == 0)	m_pSpectrum->SetMultifaceEnabled (strcmp (pValue, "1") == 0);

	// los periféricos pueden haber desconectado otros: la pantalla lo refleja
	if (   strcmp (pKey, "spectranet") == 0 || strcmp (pKey, "divmmc") == 0
	    || strcmp (pKey, "lec") == 0)
	{
		SyncPeripheralSettings ();
	}
	UpdateStatusLines ();
}

// Escribe los valores en cmdline.txt (con copia en cmdline.bak). Si no se
// puede, dice por qué (antes solo «No se ha podido guardar»); si cmdline.txt es de solo lectura (copiado de un ZIP,
// marcado en Windows...), se le quita el atributo, porque guardar es
// justo lo que se ha pedido.
// La configuración desde la web: la página deja aquí lo que se cambia (o solo
// pide volver a leer cmdline.txt antes de enseñarla) y se hace como desde el
// menú: cada opción con ApplySetting y luego se guarda, como con G
void CKernel::WebConfigPoll (void)
{
	CString Changes;
	if (!WebConfigTake (&Changes))
	{
		return;
	}
	boolean bBusy = m_Menu.IsOpen () && m_Settings.IsDirty ();
	const char *pBusy = T ("En la Pi hay cambios sin guardar en la configuración: guárdalos (G) o descártalos antes.");
	if (!bBusy && !m_Settings.IsDirty ())
	{
		LoadSettings ();		// cmdline.txt puede haber cambiado (el editor de la web)
	}
	UpdateModelAvailable ();		// (los modelos con su ROM)
	if (Changes.GetLength () == 0)
	{
		WebConfigDone (bBusy ? pBusy : "");
		return;
	}
	if (bBusy)
	{
		WebConfigDone (pBusy);
		return;
	}

	// "clave=valor" por línea; "!save": además, guardar (si no, solo aplicar)
	unsigned nChanged = 0;
	boolean bSave = FALSE;
	CString Restart, Rejected;
	const char *p = Changes;
	while (*p != '\0')
	{
		const char *pEnd = p;
		while (*pEnd != '\0' && *pEnd != '\n')
		{
			pEnd++;
		}
		char Line[SETTING_VALUE_LEN + 32];
		unsigned nLen = pEnd - p < (int) sizeof Line - 1 ? pEnd - p : sizeof Line - 1;
		memcpy (Line, p, nLen);
		Line[nLen] = '\0';
		p = *pEnd != '\0' ? pEnd + 1 : pEnd;

		if (strcmp (Line, "!save") == 0)
		{
			bSave = TRUE;
			continue;
		}
		if (strncmp (Line, "!pi=", 4) == 0)	// reiniciar, apagar... (ver WebPiPoll)
		{
			static const char *Actions[] = {"reboot", "poweroff", "safe", "factory"};
			for (unsigned i = 0; i < sizeof Actions / sizeof Actions[0]; i++)
			{
				if (strncmp (Line + 4, Actions[i], strlen (Actions[i])) == 0)
				{
					m_nWebPiAction = (i + 1) | (strstr (Line, ",save") != 0 ? 8 : 0);
					m_nWebPiTicks = CTimer::GetClockTicks ();
					m_Logger.Write (FromKernel, LogNotice, "Web: %s", Line + 4);
				}
			}
			continue;
		}
		char *pValue = strchr (Line, '=');
		if (pValue == 0)
		{
			continue;
		}
		*pValue++ = '\0';
		int nIndex = m_Settings.Find (Line);
		if (nIndex < 0)
		{
			continue;
		}
		char Old[SETTING_VALUE_LEN];
		strcpy (Old, m_Settings.GetValue (nIndex));
		const TSettingDef &Def = m_Settings.GetDef (nIndex);
		if (!m_Settings.SetFromWeb (nIndex, pValue))
		{
			if (strcmp (Old, pValue) != 0)
			{
				Rejected.Append (Rejected.GetLength () > 0 ? ", " : "");
				Rejected.Append (T (Def.pLabel));
			}
			continue;
		}
		if (strcmp (Old, m_Settings.GetValue (nIndex)) == 0)
		{
			continue;			// (sin cambios)
		}
		nChanged++;
		ApplySetting (nIndex);
		if (!Def.bLive)
		{
			Restart.Append (Restart.GetLength () > 0 ? ", " : "");
			Restart.Append (T (Def.pLabel));
		}
	}

	CString Result, Part;
	if (m_nWebPiAction != 0)
	{
		WebConfigDone ("");			// (lo hace WebPiPoll dentro de un momento)
		return;
	}
	if (bSave && (nChanged > 0 || m_Settings.IsDirty ()))
	{
		SaveSettings ();
		m_bConfigTxtSaved = FALSE;		// (en la Pi no se pregunta si reiniciar)
		if (m_Settings.IsDirty ())
		{
			Result = T ("No se ha podido guardar cmdline.txt.");
		}
		else
		{
			if (nChanged > 0)
			{
				Result.Format (T ("Guardado: %u cambio(s)."), nChanged);
			}
			else
			{
				Result = T ("Guardado.");
			}
			if (Restart.GetLength () > 0)
			{
				Part.Format (T (" Al reiniciar la Pi: %s."), (const char *) Restart);
				Result.Append (Part);
			}
		}
	}
	else if (nChanged > 0)
	{
		// solo aplicado, como en el menú sin G: se pierde al reiniciar
		Result.Format (T ("Aplicado: %u cambio(s), sin guardar."), nChanged);
		if (Restart.GetLength () > 0)
		{
			Part.Format (T (" Al reiniciar la Pi, si se guarda: %s."), (const char *) Restart);
			Result.Append (Part);
		}
	}
	else
	{
		Result = T ("Sin cambios.");
	}
	if (Rejected.GetLength () > 0)
	{
		Part.Format (T (" No se ha podido poner: %s."), (const char *) Rejected);
		Result.Append (Part);
	}
	WebConfigDone (Result);
}

void CKernel::SaveSettings (void)
{
	static char Old[1024] CACHE_ALIGN;
	static char New[1100];
	FIL File;
	UINT nBytes = 0;

	Old[0] = '\0';
	if (f_open (&File, "SD:/cmdline.txt", FA_READ | FA_OPEN_EXISTING) == FR_OK)
	{
		f_read (&File, Old, sizeof Old - 1, &nBytes);
		f_close (&File);
		Old[nBytes] = '\0';

		f_chmod ("SD:/cmdline.bak", 0, AM_RDO);
		if (f_open (&File, "SD:/cmdline.bak", FA_WRITE | FA_CREATE_ALWAYS) == FR_OK)
		{
			f_write (&File, Old, nBytes, &nBytes);
			f_close (&File);
		}
	}

	m_Settings.Merge (Old, New, sizeof New);
	unsigned nLength = strlen (New);

	FRESULT Result = f_open (&File, "SD:/cmdline.txt", FA_WRITE | FA_CREATE_ALWAYS);
	if (Result == FR_DENIED)
	{
		// de solo lectura: se quita el atributo y se vuelve a intentar
		m_Logger.Write (FromKernel, LogNotice, "cmdline.txt is read-only: clearing the attribute");
		if (f_chmod ("SD:/cmdline.txt", 0, AM_RDO) == FR_OK)
		{
			Result = f_open (&File, "SD:/cmdline.txt", FA_WRITE | FA_CREATE_ALWAYS);
		}
	}
	boolean bFull = FALSE;
	if (Result == FR_OK)
	{
		Result = f_write (&File, New, nLength, &nBytes);
		bFull = Result == FR_OK && nBytes < nLength;
		FRESULT CloseResult = f_close (&File);	// aquí se escribe de verdad
		if (Result == FR_OK)
		{
			Result = CloseResult;
		}
	}

	if (Result != FR_OK || bFull)
	{
		// por qué, en pocas palabras (el aviso de abajo no da para más de 31
		// caracteres con el borde quitado); el número de FatFs, en el registro
		m_Logger.Write (FromKernel, LogWarning, "Cannot write cmdline.txt (FatFs error %d%s)",
				(int) Result, bFull ? ", disk full" : "");
		CString Message;
		switch (bFull ? FR_OK : Result)
		{
		case FR_OK:			Message = T ("La SD está llena");			break;
		case FR_DENIED:			Message = T ("cmdline.txt es de solo lectura");	break;
		case FR_WRITE_PROTECTED:	Message = T ("La tarjeta está protegida");		break;
		case FR_DISK_ERR:
		case FR_NOT_READY:		Message = T ("No se puede escribir en la SD");	break;
		case FR_NOT_ENABLED:		Message = T ("No hay tarjeta SD");			break;
		default:			Message.Format (T ("Error %d al guardar cmdline.txt"), (int) Result); break;
		}
		ShowMessage (Message);
		return;
	}

	m_Settings.ClearDirty ();
	m_Logger.Write (FromKernel, LogNotice, "cmdline.txt: %s", New);

	// el escalado de la GPU va en config.txt, y solo si ha cambiado
	m_bConfigTxtSaved = FALSE;
	int nScaling = m_Settings.Find ("scaling_kernel");
	if (nScaling >= 0 && strcmp (m_Settings.GetValue (nScaling), m_ConfigScaling) != 0)
	{
		if (!WriteConfigTxt ("scaling_kernel", m_Settings.GetValue (nScaling)))
		{
			ShowMessage (T ("No se ha podido cambiar config.txt"));
			return;
		}
		m_ConfigScaling = m_Settings.GetValue (nScaling);
		m_bConfigTxtSaved = TRUE;
		ApplyHvsScaling ();
	}
	// el modo HDMI y la salida de vídeo, los últimos (su copia de config.txt
	// ya lleva el escalado): en el arranque siguiente hay que confirmarlos
	// (ver kernelhdmi.cpp)
	m_bHDMISaved = FALSE;
	m_bVideoSaved = FALSE;
	int nHDMI = m_Settings.Find ("hdmi_mode");
	int nVideo = m_Settings.Find ("video");
	if (   nHDMI >= 0 && nVideo >= 0
	    && (   strcmp (m_Settings.GetValue (nHDMI), m_ConfigHDMI) != 0
		|| strcmp (m_Settings.GetValue (nVideo), m_ConfigVideo) != 0))
	{
		boolean bVideo = strcmp (m_Settings.GetValue (nVideo), m_ConfigVideo) != 0;
		if (!SaveDisplay (m_Settings.GetValue (nHDMI), m_Settings.GetValue (nVideo)))
		{
			ShowMessage (T ("No se ha podido cambiar config.txt"));
			return;
		}
		m_bConfigTxtSaved = TRUE;
		m_bHDMISaved = !bVideo;
		m_bVideoSaved = bVideo;
	}
	ShowMessage (m_bConfigTxtSaved ? T ("Guardado en cmdline.txt y config.txt")
				       : T ("Guardado en cmdline.txt (copia: cmdline.bak)"));
}

// Cambia una opción de config.txt (ver configtxt.h) sin dejar la SD sin él:
// el nuevo va a config.tmp; si se ha escrito entero, el de antes pasa a
// config.bak y config.tmp a config.txt. TRUE si ha ido bien
boolean CKernel::WriteConfigTxt (const char *pKey, const char *pValue)
{
	static char Old[CONFIG_TXT_MAX] CACHE_ALIGN;
	static char New[CONFIG_TXT_MAX + 64];
	if (!m_bSDMounted || !ReadTextFile ("SD:/config.txt", Old, sizeof Old))
	{
		return FALSE;			// (o es más grande de lo que cabe)
	}
	if (!ConfigTxtSet (Old, pKey, pValue, New, sizeof New) || !WriteConfigTxtText (New))
	{
		return FALSE;
	}
	m_Logger.Write (FromKernel, LogNotice, "config.txt: %s=%s", pKey, pValue);
	return TRUE;
}

// config.txt nuevo entero (como en WriteConfigTxt: config.tmp, config.bak)
boolean CKernel::WriteConfigTxtText (const char *pNew)
{
	const char *New = pNew;
	unsigned nLength = strlen (New);

	f_chmod ("SD:/config.tmp", 0, AM_RDO);
	if (!WriteFile ("SD:/config.tmp", (const u8 *) New, nLength, FALSE))
	{
		f_unlink ("SD:/config.tmp");
		return FALSE;
	}
	FILINFO Info;
	if (f_stat ("SD:/config.tmp", &Info) != FR_OK || Info.fsize != nLength)
	{
		f_unlink ("SD:/config.tmp");
		return FALSE;
	}
	f_chmod ("SD:/config.bak", 0, AM_RDO);
	f_unlink ("SD:/config.bak");
	f_chmod ("SD:/config.txt", 0, AM_RDO);
	if (f_rename ("SD:/config.txt", "SD:/config.bak") != FR_OK)
	{
		f_unlink ("SD:/config.tmp");
		return FALSE;
	}
	if (f_rename ("SD:/config.tmp", "SD:/config.txt") != FR_OK)
	{
		f_rename ("SD:/config.bak", "SD:/config.txt");	// (el de antes, otra vez)
		return FALSE;
	}
	return TRUE;
}

// Reinicia la Raspberry Pi desde la configuración (tras confirmarlo): antes
// se guarda todo lo que el emulador deja para más tarde (discos, cartuchos,
// flash de la Spectranet, carpeta de esxDOS, salida del RS232)
// Lo que está pendiente de escribir en la SD (antes de reiniciar o de
// instalar una actualización)
void CKernel::FlushToSD (void)
{
	SaveDisks (TRUE);
	SaveCMOS ();
	SaveMicrodrives (TRUE);
	if (m_pSpectrum->IsSpectranetEnabled () && m_nSnetSaveFrames > 0)
	{
		SaveSpectranetFlash ();
	}
	if (m_HardDisk.IsDirty ())
	{
		m_HardDisk.Flush ();
	}
	m_SAMHardDisk.Flush ();
	m_IF1Link.Flush ();
}

void CKernel::RebootPi (boolean bSaveSettings)
{
	if (bSaveSettings)
	{
		SaveSettings ();
	}

	ShowMessage (T ("Reiniciando..."));
	m_Logger.Write (FromKernel, LogNotice, "Reinicio pedido desde la configuracion");

	FlushToSD ();

	m_HardDisk.Close ();
	m_SAMHardDisk.Close ();
	f_mount (0, "SD:", 1);			// cierra la SD con todo escrito

	CTimer::Get ()->MsDelay (200);
	reboot ();
}

// Fecha y hora en formato MS-DOS para el RTC.SYS de esxDOS (una vez por segundo)
void CKernel::UpdateRTC (void)
{
	unsigned nNow = CTimer::Get ()->GetLocalTime ();
	if (nNow == m_nRTCLast)
	{
		return;
	}
	m_nRTCLast = nNow;

	CTime Time;
	Time.Set (nNow);
	if (Time.GetYear () < 2024)		// la Pi aún no tiene hora (sin NTP)
	{
		m_pSpectrum->SetRTC (0, 0);
		return;
	}
	u16 nDate = ((Time.GetYear () - 1980) << 9) | (Time.GetMonth () << 5) | Time.GetMonthDay ();
	u16 nTime = (Time.GetHours () << 11) | (Time.GetMinutes () << 5) | (Time.GetSeconds () / 2);
	m_pSpectrum->SetRTC (nDate, nTime);
}

// Relojes CMOS (ver cmos.h): el del Pentagon 1024 y el de la SMUC del
// Scorpion. Lo que guarda su pila va en saves/pentagon1024.cmos o
// saves/scorpion.cmos: los registros y la diferencia con la hora de la Pi
// (CMOS_STATE_SIZE) y la hora del chip al grabarlo (8 bytes), que se usa
// para seguir contando mientras la Pi no tiene la hora de internet. La
// EEPROM de la SMUC (la configuración de la ProfROM), en saves/scorpion.nvram.
static const char *CMOSFile[CMOS_CHIPS] = {"SD:/saves/pentagon1024.cmos", "SD:/saves/scorpion.cmos"};
#define NVRAM_FILE	"SD:/saves/scorpion.nvram"

void CKernel::LoadCMOS (void)
{
	for (unsigned nChip = 0; nChip < CMOS_CHIPS; nChip++)
	{
		u8 Buffer[CMOS_STATE_SIZE + 8];
		if (!m_bSDMounted || !LoadFile (CMOSFile[nChip], Buffer, sizeof Buffer))
		{
			continue;
		}
		CCMOS *pCMOS = m_pSpectrum->GetCMOS (nChip);
		if (!pCMOS->SetState (Buffer, CMOS_STATE_SIZE))
		{
			continue;
		}
		u64 nTime = 0, nOffset = 0;
		for (unsigned i = 0; i < 8; i++)
		{
			nTime |= (u64) Buffer[CMOS_STATE_SIZE + i] << (i * 8);
			nOffset |= (u64) Buffer[CMOS_SIZE + i] << (i * 8);
		}
		m_nCMOSBase[nChip] = (s64) nTime - (s64) nOffset;
	}

	static u8 NVRAM[SMUC_NVRAM_SIZE];
	if (m_bSDMounted && LoadFile (NVRAM_FILE, NVRAM, sizeof NVRAM))
	{
		m_pSpectrum->GetSMUCDevice ()->GetEEPROM ()->SetMemory (NVRAM);
	}
}

// La hora de la Pi para los relojes: la de internet o, sin ella, la del
// chip al grabarlo más lo que lleva encendida
void CKernel::UpdateCMOS (void)
{
	unsigned nNow = CTimer::Get ()->GetLocalTime ();
	CTime Time;
	Time.Set (nNow);
	boolean bInternet = Time.GetYear () >= 2024;
	boolean bModified = m_pSpectrum->GetSMUCDevice ()->GetEEPROM ()->IsModified ();
	for (unsigned nChip = 0; nChip < CMOS_CHIPS; nChip++)
	{
		s64 nHost = bInternet ? (s64) nNow : m_nCMOSBase[nChip] + (s64) CTimer::Get ()->GetUptime ();
		CCMOS *pCMOS = m_pSpectrum->GetCMOS (nChip);
		pCMOS->SetHostTime ((u64) nHost);
		bModified = bModified || pCMOS->IsModified ();
	}

	// lo que ha cambiado el programa, como mucho cada 3 s
	u64 nTicks = CTimer::GetClockTicks64 ();
	if (bModified && nTicks - m_nLastCMOSSave >= 3000000)
	{
		m_nLastCMOSSave = nTicks;
		SaveCMOS ();
	}
}

void CKernel::SaveCMOS (void)
{
	if (!m_bSDMounted)
	{
		return;
	}
	for (unsigned nChip = 0; nChip < CMOS_CHIPS; nChip++)
	{
		CCMOS *pCMOS = m_pSpectrum->GetCMOS (nChip);
		if (!pCMOS->IsModified ())
		{
			continue;
		}
		u8 Buffer[CMOS_STATE_SIZE + 8];
		pCMOS->GetState (Buffer);
		u64 nTime = 0;
		for (unsigned i = 0; i < 8; i++)
		{
			nTime |= (u64) Buffer[CMOS_SIZE + i] << (i * 8);		// la diferencia...
		}
		nTime += (u64) pCMOS->GetHostTime ();				// ... más la hora de la Pi
		for (unsigned i = 0; i < 8; i++)
		{
			Buffer[CMOS_STATE_SIZE + i] = (u8) (nTime >> (i * 8));
		}
		f_mkdir ("SD:/saves");
		if (WriteFile (CMOSFile[nChip], Buffer, sizeof Buffer, FALSE))
		{
			pCMOS->ClearModified ();
		}
	}

	CSMUCEEPROM *pEEPROM = m_pSpectrum->GetSMUCDevice ()->GetEEPROM ();
	if (pEEPROM->IsModified ())
	{
		f_mkdir ("SD:/saves");
		if (WriteFile (NVRAM_FILE, pEEPROM->GetMemory (), SMUC_NVRAM_SIZE, FALSE))
		{
			pEEPROM->ClearModified ();
		}
	}
}

// Bloque 0x28 de una cinta TZX: lista de opciones (por ejemplo, la parte
// del juego que se quiere cargar)
void CKernel::OpenTapeSelect (void)
{
	memcpy (m_pFrozen, m_pMachine->GetScreenBuffer (), SCREEN_WIDTH * SCREEN_HEIGHT * sizeof (TPixel));
	OpenMenu ();
	m_Menu.OpenChoice (T ("La cinta pide elegir qué cargar:"));
	for (unsigned i = 0; i < m_Tape.GetSelectCount () && i < MENU_CHOICE_ITEMS; i++)
	{
		char Text[40];
		if (!m_Tape.GetSelectItem (i, Text, sizeof Text))
		{
			strcpy (Text, "?");
		}
		m_Menu.SetChoiceItem (i, Text);
	}
	m_Input.SetCaptured (TRUE);
}

// Nombre de la ROM de una opción (rom...=): "default" (o nada) es la de siempre
// Una opción: la de cmdline.txt hasta leer la configuración y, desde entonces,
// la de la configuración (que se puede cambiar en marcha)
const char *CKernel::CurrentOption (const char *pKey, const char *pDefault)
{
	int nIndex = m_bSettingsLoaded ? m_Settings.Find (pKey) : -1;
	return nIndex >= 0 ? m_Settings.GetValue (nIndex) : m_Options.GetAppOptionString (pKey, pDefault);
}

const char *CKernel::ROMOption (const char *pKey, const char *pDefault)
{
	const char *pName = CurrentOption (pKey, pDefault);
	return (pName == 0 || *pName == '\0' || strcasecmp (pName, "default") == 0) ? pDefault : pName;
}

// Página "ROMs y carpetas" de la configuración: para cada ROM, las de la
// carpeta roms con su tamaño; para esxDOS, las carpetas de la raíz de la SD
// Ordena una lista de valores de la configuración ("a|b|c" y sus nombres) por
// el nombre, sin tildes ni mayúsculas. Las nFirst primeras y las nLast
// últimas (como "ninguno" o "no") se quedan donde están.
static void SortValueList (CString &rValues, CString &rNames, unsigned nFirst, unsigned nLast)
{
	static char Value[64][72], Name[64][128];
	unsigned n = 0;
	const char *pV = rValues, *pN = rNames;
	while (n < 64 && *pV != '\0')
	{
		unsigned k = 0;
		while (*pV != '\0' && *pV != '|')
		{
			if (k < sizeof Value[n] - 1) Value[n][k++] = *pV;
			pV++;
		}
		Value[n][k] = '\0';
		k = 0;
		while (*pN != '\0' && *pN != '|')
		{
			if (k < sizeof Name[n] - 1) Name[n][k++] = *pN;
			pN++;
		}
		Name[n][k] = '\0';
		n++;
		if (*pV == '|') pV++;
		if (*pN == '|') pN++;
	}
	if (n <= nFirst + nLast)
	{
		return;
	}

	for (unsigned i = nFirst + 1; i < n - nLast; i++)
	{
		for (unsigned j = i; j > nFirst && CI18n::CompareNames (Name[j - 1], Name[j]) > 0; j--)
		{
			char T1[72], T2[128];
			strcpy (T1, Value[j]);	strcpy (Value[j], Value[j - 1]);	strcpy (Value[j - 1], T1);
			strcpy (T2, Name[j]);	strcpy (Name[j], Name[j - 1]);		strcpy (Name[j - 1], T2);
		}
	}

	rValues = "";
	rNames = "";
	for (unsigned i = 0; i < n; i++)
	{
		if (i > 0)
		{
			rValues.Append ("|");
			rNames.Append ("|");
		}
		rValues.Append (Value[i]);
		rNames.Append (Name[i]);
	}
}

void CKernel::SetupROMLists (void)
{
	// las de los modelos (del registro: la incluida, según el idioma o su
	// fichero) y las de los periféricos
	struct TROMList { const char *pKey; unsigned nSize; const char *pDefaultName; };
	static TROMList ROMs[ModelROMCount + 7];
	for (unsigned i = 0; i < ModelROMCount; i++)
	{
		const TModelInfo &Info = GetModelROMInfo (i);
		ROMs[i] = {Info.pROMOption, Info.nROMSize,
			   Info.pROMShort == 0 ? N_("la incluida")
			   : Info.pROMFile == 0 ? N_("según el idioma")
			   : ModelROMVersionOption (Info.Model) != 0 ? N_("según la versión") : Info.pROMFile};
	}
	ROMs[ModelROMCount + 0] = {"romif1",  0x2000,  "if1.rom"};
	ROMs[ModelROMCount + 1] = {"romesx",  0x2000,  "esxmmc.bin"};
	ROMs[ModelROMCount + 2] = {"romsnet", 0x20000, "spectranet.rom"};
	ROMs[ModelROMCount + 3] = {"romtrdos", 0x4000, "trdos.rom"};
	ROMs[ModelROMCount + 4] = {"romgluk", 0x4000, "gluk.rom"};
	ROMs[ModelROMCount + 5] = {"romprof", 0x40000, "profrom.rom"};
	ROMs[ModelROMCount + 6] = {"romgs", 0x8000, "gs.rom"};
	for (unsigned i = 0; i < sizeof ROMs / sizeof ROMs[0] && i < ROM_LISTS; i++)
	{
		m_ROMValues[i] = "default";
		m_ROMNames[i] = T (ROMs[i].pDefaultName);
		DIR Dir;
		FILINFO Info;
		if (m_bSDMounted && f_opendir (&Dir, "SD:/roms") == FR_OK)
		{
			// las de ese tamaño, por orden alfabético (en la tarjeta están en
			// cualquier orden); en la lista caben 24
			static char Names[64][61];
			unsigned nFound = 0;
			while (nFound < 64 && f_readdir (&Dir, &Info) == FR_OK && Info.fname[0] != '\0')
			{
				if (   (Info.fattrib & AM_DIR) || Info.fsize != ROMs[i].nSize
				    || strchr (Info.fname, ' ') != 0 || strlen (Info.fname) > 60
				    || strcasecmp (Info.fname, ZX81_ROM_NAME) == 0	// el ZX81 va por F7
				    || strcasecmp (Info.fname, ROMs[i].pDefaultName) == 0	// ya es la primera
				    || strncasecmp (Info.fname, "tk90x-", 6) == 0		// las de los TK (por
				    || strncasecmp (Info.fname, "tk95-", 5) == 0)		// versión e idioma)
				{
					continue;
				}

				// ni las de otros modelos o periféricos (inves.rom, trdos.rom,
				// gluk.rom...): con ellas la de 48K pasaba de 24 y las últimas
				// (zx48k_hsp.rom) no salían
				boolean bOther = FALSE;
				for (unsigned k = 0; k < sizeof ROMs / sizeof ROMs[0]; k++)
				{
					if (   k != i && strchr (ROMs[k].pDefaultName, '.') != 0
					    && strcasecmp (Info.fname, ROMs[k].pDefaultName) == 0)
					{
						bOther = TRUE;
					}
				}
				if (bOther)
				{
					continue;
				}

				// las de 8 KB: en la de esxDOS no salen las del Interface 1 ni
				// las del Multiface, y en la del Interface 1, ni las de esxDOS
				// ni las del Multiface
				if (   ROMs[i].nSize == 0x2000
				    && (   strncasecmp (Info.fname, "mf", 2) == 0
					|| strncasecmp (Info.fname, strcmp (ROMs[i].pKey, "romesx") == 0 ? "if1" : "esx", 3) == 0))
				{
					continue;
				}
				unsigned j = nFound++;
				for (; j > 0 && strcasecmp (Names[j - 1], Info.fname) > 0; j--)
				{
					strcpy (Names[j], Names[j - 1]);
				}
				strcpy (Names[j], Info.fname);
			}
			f_closedir (&Dir);

			for (unsigned j = 0; j < nFound && j < 24; j++)
			{
				char UTF8[128];
				SDNameToUTF8 (Names[j], UTF8, sizeof UTF8);
				m_ROMValues[i].Append ("|");
				m_ROMValues[i].Append (Names[j]);
				m_ROMNames[i].Append ("|");
				m_ROMNames[i].Append (UTF8);
			}
		}
		CSettings::SetValueList (ROMs[i].pKey, m_ROMValues[i], m_ROMNames[i]);
	}

	// carpeta de importación de esxDOS: esxdos_i, las demás carpetas de la raíz y "no"
	static const char *Skip[] = {ESX_IMPORT_DIR, "esxdos", "roms", "hdd", "firmware", "certs", "locales",
				     "saves", "snaps", "descargas", "utils", "cpm", 0};
	m_EsxDirValues = ESX_IMPORT_DIR;
	m_EsxDirNames = ESX_IMPORT_DIR;
	DIR Dir;
	FILINFO Info;
	if (m_bSDMounted && f_opendir (&Dir, "SD:/") == FR_OK)
	{
		unsigned nCount = 0;
		while (nCount < 16 && f_readdir (&Dir, &Info) == FR_OK && Info.fname[0] != '\0')
		{
			if (!(Info.fattrib & AM_DIR) || strchr (Info.fname, ' ') != 0 || strlen (Info.fname) > 40)
			{
				continue;
			}
			boolean bSkip = FALSE;
			for (unsigned k = 0; Skip[k] != 0; k++)
			{
				bSkip |= strcasecmp (Info.fname, Skip[k]) == 0;
			}
			if (bSkip)
			{
				continue;
			}
			char UTF8[96];
			SDNameToUTF8 (Info.fname, UTF8, sizeof UTF8);
			m_EsxDirValues.Append ("|");
			m_EsxDirValues.Append (Info.fname);
			m_EsxDirNames.Append ("|");
			m_EsxDirNames.Append (UTF8);
			nCount++;
		}
		f_closedir (&Dir);
	}
	m_EsxDirValues.Append ("|0");
	m_EsxDirNames.Append ("|");
	m_EsxDirNames.Append (T ("no"));
	SortValueList (m_EsxDirValues, m_EsxDirNames, 1, 1);	// esxdos_i primero y "no" al final
	CSettings::SetValueList ("esxdir", m_EsxDirValues, m_EsxDirNames);

	// idioma de la ROM del TK: "automático" primero y los demás por el nombre
	// en el idioma del menú (se vuelve a ordenar al cambiarlo)
	static const char *pTKLangValues = 0, *pTKLangNames = 0;
	int nTKLang = m_Settings.Find ("tklang");
	if (nTKLang >= 0)
	{
		if (pTKLangValues == 0)
		{
			pTKLangValues = m_Settings.GetDef (nTKLang).pValues;	// los de settings.cpp
			pTKLangNames = m_Settings.GetDef (nTKLang).pNames;
		}
		m_TKLangValues = pTKLangValues;
		m_TKLangNames = T (pTKLangNames);
		SortValueList (m_TKLangValues, m_TKLangNames, 1, 0);
		CSettings::SetValueList ("tklang", m_TKLangValues, m_TKLangNames);
	}
}

// "Disco duro al arrancar" (hdd=) y el del SAM (samhdd=) en la configuración: las imágenes de la
// carpeta hdd de la SD. Las que tienen espacios en el nombre no se pueden
// poner en cmdline.txt (separa las opciones con espacios), y esxdos.img la
// lleva la propia divMMC.
void CKernel::SetupHardDiskList (void)
{
	m_HDDValues = "none";
	m_HDDNames = T ("ninguno");

	DIR Dir;
	FILINFO Info;
	if (!m_bSDMounted || f_opendir (&Dir, "SD:/hdd") != FR_OK)
	{
		CSettings::SetValueList ("hdd", m_HDDValues, m_HDDNames);
		CSettings::SetValueList ("samhdd", m_HDDValues, m_HDDNames);
		return;
	}
	unsigned nCount = 0;
	while (nCount < 32 && f_readdir (&Dir, &Info) == FR_OK && Info.fname[0] != '\0')
	{
		const char *pName = Info.fname;
		size_t nLen = strlen (pName);
		const char *pExt = nLen > 4 ? pName + nLen - 4 : "";
		if (   (Info.fattrib & AM_DIR) || strchr (pName, ' ') != 0 || nLen > 60
		    || strcasecmp (pName, "esxdos.img") == 0
		    || !(   strcasecmp (pExt, ".vhd") == 0 || strcasecmp (pExt, ".img") == 0
			 || strcasecmp (pExt, ".raw") == 0 || strcasecmp (pExt, ".hdf") == 0))
		{
			continue;
		}
		char UTF8[128];
		SDNameToUTF8 (pName, UTF8, sizeof UTF8);
		m_HDDValues.Append ("|hdd/");
		m_HDDValues.Append (pName);
		m_HDDNames.Append ("|");
		m_HDDNames.Append (UTF8);
		nCount++;
	}
	f_closedir (&Dir);
	SortValueList (m_HDDValues, m_HDDNames, 1, 0);		// "ninguno" primero
	CSettings::SetValueList ("hdd", m_HDDValues, m_HDDNames);
	CSettings::SetValueList ("samhdd", m_HDDValues, m_HDDNames);
}

////////////////////////////////////////////////////////////////////////////////
// Pantalla de unidades (U desde la ayuda o Alt+U)

void CKernel::OpenUnitsScreen (void)
{
	if (!m_Menu.IsOpen ())
	{
		memcpy (m_pFrozen, m_pMachine->GetScreenBuffer (), SCREEN_WIDTH * SCREEN_HEIGHT * sizeof (TPixel));
		OpenMenu ();
		m_Input.SetCaptured (TRUE);
	}
	UpdateUnitLines ();
	m_Menu.OpenUnits ();
}

void CKernel::UpdateUnitLines (void)
{
	m_Menu.SetSAMDrives (IsSAMActive ());
	if (IsSAMActive ())
	{
		m_Menu.SetUnitLine (UNIT_TAPE, m_Tape.IsInserted () ? m_Tape.GetName () : "");
		for (unsigned i = 0; i < SAM_DRIVES; i++)
		{
			m_Menu.SetUnitLine (UNIT_DISK_A + i, !m_pSAM->HasDisk (i) ? "" :
							     m_SAMPath[i][0] != '\0' ? m_SAMPath[i] : T ("disquete nuevo"));
		}
		m_Menu.SetUnitLine (UNIT_HARDDISK, m_SAMHDDPath);
		return;
	}
	m_Menu.SetUnitLine (UNIT_TAPE, m_Tape.IsInserted () ? m_Tape.GetName () : "");

	CPlus3Disk *pDisk = m_pSpectrum->GetDisk ();
	CBeta128 *pBeta = m_pSpectrum->GetBeta128 ();
	m_Menu.SetFourDrives (UseBetaDisks ());
	for (unsigned i = 2; i < BETA_DRIVES; i++)	// C: y D:, solo del Beta 128
	{
		const char *pName = "";
		if (UseBetaDisks () && pBeta->HasDisk (i))
		{
			pName = m_TRDPath[i][0] != '\0' ? m_TRDPath[i] : T ("disquete nuevo");
		}
		m_Menu.SetUnitLine (i == 2 ? UNIT_DISK_C : UNIT_DISK_D, pName);
	}
	for (unsigned i = 0; i < 2; i++)
	{
		const char *pName = "";
		CString Line;
		if (UseBetaDisks ())
		{
			if (pBeta->HasDisk (i))
			{
				pName = m_TRDPath[i][0] != '\0' ? m_TRDPath[i] : T ("disquete nuevo");
			}
		}
		else if (pDisk->HasDisk (i))
		{
			pName = m_DSKPath[i][0] != '\0' ? m_DSKPath[i] : T ("disquete nuevo");
			if (pDisk->Is35 (i))
			{
				Line.Format ("%s%s", pName, T (" (unidad de 3,5\")"));
				pName = Line;
			}
		}
		m_Menu.SetUnitLine (UNIT_DISK_A + i, pName);
	}

	m_Menu.SetUnitLine (UNIT_HARDDISK, m_HDDPath);
	m_Menu.SetUnitLine (UNIT_CARTRIDGE, m_pSpectrum->IsCartridgeInserted () ? m_CartridgeName : "");

	CInterface1 *pIF1 = m_pSpectrum->GetInterface1 ();
	for (unsigned i = 0; i < MICRODRIVES; i++)
	{
		const char *pName = "";
		if (pIF1->GetDrive (i)->IsCartridge ())
		{
			pName = m_MDRPath[i][0] != '\0' ? m_MDRPath[i] : T ("cartucho nuevo");
		}
		m_Menu.SetUnitLine (UNIT_MICRODRIVE + i, pName);
	}
}

// Monta un fichero en una unidad concreta (el selector ya solo muestra los de
// su tipo)
void CKernel::MountUnitNow (unsigned nUnit, const char *pPath)
{
	if (nUnit == UNIT_TAPE)
	{
		LoadTape (pPath, TRUE);
	}
	else if (IS_UNIT_DISK (nUnit))
	{
		if (UNIT_DISK_INDEX (nUnit) >= 2 && !IsBetaDiskPath (pPath))
		{
			ShowMessage (T ("C: y D: son de TR-DOS: solo .TRD y .SCL"));
			return;
		}
		InsertDisk (pPath, (int) UNIT_DISK_INDEX (nUnit));
	}
	else if (nUnit == UNIT_HARDDISK)
	{
		MountHardDisk (pPath);
	}
	else if (nUnit == UNIT_CARTRIDGE)
	{
		LoadCartridge (pPath);
	}
	else if (nUnit >= UNIT_MICRODRIVE && nUnit < UNIT_MICRODRIVE + MICRODRIVES)
	{
		InsertMicrodrive (pPath, (int) (nUnit - UNIT_MICRODRIVE));
	}
}

// Deja una unidad vacía (grabando antes lo pendiente)
void CKernel::EjectUnit (unsigned nUnit)
{
	if (nUnit == UNIT_TAPE)
	{
		if (m_Tape.IsInserted ())
		{
			MachineTapeStop ();
			m_Tape.Eject ();
			ShowMessage (T ("Cinta sacada"));
		}
	}
	else if (IS_UNIT_DISK (nUnit) && IsSAMActive ())
	{
		EjectSAMDisk (UNIT_DISK_INDEX (nUnit));
	}
	else if (IS_UNIT_DISK (nUnit) && UseBetaDisks ())
	{
		unsigned i = UNIT_DISK_INDEX (nUnit);
		CBeta128 *pBeta = m_pSpectrum->GetBeta128 ();
		if (pBeta->HasDisk (i))
		{
			static const char *Ejected[BETA_DRIVES] =
				{N_("Disquete A: expulsado"), N_("Disquete B: expulsado"),
				 N_("Disquete C: expulsado"), N_("Disquete D: expulsado")};
			SaveDisks (TRUE);
			pBeta->Eject (i);
			m_TRDPath[i][0] = '\0';
			ShowMessage (T (Ejected[i]));
		}
	}
	else if (nUnit == UNIT_DISK_A || nUnit == UNIT_DISK_B)
	{
		unsigned i = nUnit - UNIT_DISK_A;
		CPlus3Disk *pDisk = m_pSpectrum->GetDisk ();
		if (pDisk->HasDisk (i))
		{
			SaveDisks (TRUE);
			pDisk->Eject (i);
			m_DSKPath[i][0] = '\0';
			ShowMessage (i == 0 ? T ("Disquete A: expulsado") : T ("Disquete B: expulsado"));
		}
	}
	else if (nUnit == UNIT_HARDDISK && IsSAMActive ())
	{
		if (m_SAMHDDPath[0] != '\0')
		{
			DetachSAMHardDisk ();
			m_pSAM->PowerOn ();
			ShowMessage (T ("Disco duro desmontado"));
		}
	}
	else if (nUnit == UNIT_HARDDISK)
	{
		if (m_HDDPath[0] != '\0')
		{
			m_pSpectrum->GetSDCard ()->Insert (0);
			m_HardDisk.Flush ();
			m_HardDisk.Close ();
			m_HDDPath[0] = '\0';
			ShowMessage (T ("Disco duro desmontado"));
		}
	}
	else if (nUnit == UNIT_CARTRIDGE)
	{
		if (m_pSpectrum->IsCartridgeInserted ())
		{
			boolean bZX81 = IsZX81Active ();
			StopZX81 ();
			m_pSpectrum->EjectCartridge ();
			m_CartridgeName[0] = '\0';
			ShowMessage (T ("Cartucho retirado"));
			if (bZX81)
			{
				SyncSetting ("model");		// se sale del ZX81: el 128K
			}
		}
	}
	else if (nUnit >= UNIT_MICRODRIVE && nUnit < UNIT_MICRODRIVE + MICRODRIVES)
	{
		unsigned i = nUnit - UNIT_MICRODRIVE;
		CInterface1 *pIF1 = m_pSpectrum->GetInterface1 ();
		if (pIF1->GetDrive (i)->IsCartridge ())
		{
			SaveMicrodrives (TRUE);
			pIF1->GetDrive (i)->Eject ();
			m_MDRPath[i][0] = '\0';

			boolean bAny = FALSE;
			for (unsigned j = 0; j < MICRODRIVES; j++)
			{
				bAny |= pIF1->GetDrive (j)->IsCartridge ();
			}
			if (!bAny && m_nIF1Mode == 2)
			{
				m_pSpectrum->SetIF1Connected (FALSE);
			}

			CString Message;
			Message.Format (T ("Microdrive %u vacío"), i + 1);
			ShowMessage (Message);
		}
	}
}

// Idiomas: los de SD:/locales, en la configuración (página 1) y con lang=
void CKernel::SetupLanguages (void)
{
	if (m_bSDMounted)
	{
		m_I18n.ScanLanguages ();
	}
	m_LangValues = "";
	m_LangNames = "";
	for (unsigned i = 0; i < m_I18n.GetLanguageCount (); i++)
	{
		if (i > 0)
		{
			m_LangValues.Append ("|");
			m_LangNames.Append ("|");
		}
		m_LangValues.Append (m_I18n.GetLanguageCode (i));
		m_LangNames.Append (m_I18n.GetLanguageName (i));
	}
	CSettings::SetValueList ("lang", m_LangValues, m_LangNames);
	m_I18n.SetLanguage (m_Options.GetAppOptionString ("lang", "es"));
}

////////////////////////////////////////////////////////////////////////////////
// esxDOS: imagen hdd/esxdos.img y carpeta de importación SD:/esxdos_i (ver esxfolder.h)

void CKernel::SetupEsxFolder (void)
{
	const char *pDir = m_Options.GetAppOptionString ("esxdir", ESX_IMPORT_DIR);
	if (!m_bSDMounted || strcmp (pDir, "0") == 0 || *pDir == '\0')
	{
		return;
	}

	// Hasta la 0.94 la carpeta era "esxdos" y se sincronizaba con la imagen en
	// los dos sentidos. Ahora es una carpeta para importar: la vieja se
	// renombra y su contenido se importa como cualquier otro (lo que ya
	// estaba en la imagen se sustituye por lo mismo y deja de estar repetido).
	if (strcasecmp (pDir, "esxdos") == 0)
	{
		pDir = ESX_IMPORT_DIR;
	}
	if (strcasecmp (pDir, ESX_IMPORT_DIR) == 0)
	{
		FILINFO Old, New;
		if (   f_stat ("SD:/esxdos", &Old) == FR_OK && (Old.fattrib & AM_DIR)
		    && f_stat ("SD:/" ESX_IMPORT_DIR, &New) != FR_OK)
		{
			if (f_rename ("SD:/esxdos", "SD:/" ESX_IMPORT_DIR) == FR_OK)
			{
				m_Logger.Write (FromKernel, LogNotice, "esxDOS: carpeta esxdos renombrada a " ESX_IMPORT_DIR);
			}
		}
		f_unlink ("SD:/hdd/esxdos.img.sync");	// la lista de la sincronización vieja
		f_mkdir ("SD:/" ESX_IMPORT_DIR);
	}

	CString Folder;
	Folder.Format ("SD:/%s", pDir);
	FILINFO Info;
	if (f_stat (Folder, &Info) == FR_OK && (Info.fattrib & AM_DIR))
	{
		m_EsxFolder.Setup (Folder, "hdd/esxdos.img");
		m_Logger.Write (FromKernel, LogNotice, "esxDOS: carpeta %s", (const char *) Folder);
	}
}

boolean CKernel::IsEsxImageMounted (void) const
{
	const char *pPath = m_HDDPath;
	if (strncmp (pPath, "SD:/", 4) == 0)
	{
		pPath += 4;
	}
	return m_EsxFolder.IsEnabled () && strcasecmp (pPath, m_EsxFolder.GetImagePath ()) == 0;
}

// Carpeta -> imagen. Si la imagen está montada en la tarjeta del Spectrum, se
// saca mientras tanto (y se vuelve a poner si bRemount).
// Antes de arrancar esxDOS: si la tarjeta no tiene el sistema (SYS y BIN) de la
// copia de referencia de la SD (roms/esxdos, la de esta versión), se pone en la
// carpeta de importación y entra en la tarjeta con lo demás. Así, al actualizar
// el emulador, la tarjeta pasa a la versión nueva de esxDOS (con la ROM nueva no
// arranca el ESXDOS.SYS de otra). Solo con la ROM de esxDOS de serie y la
// carpeta esxdos_i; con la tarjeta montada no se mira.
void CKernel::EsxCheckSystem (void)
{
	const char *pROM = CurrentOption ("romesx", "default");
	if (   !m_EsxFolder.IsEnabled ()
	    || strcasecmp (m_EsxFolder.GetFolder (), "SD:/" ESX_IMPORT_DIR) != 0
	    || (strcasecmp (pROM, "default") != 0 && strcasecmp (pROM, "esxmmc.bin") != 0)
	    || IsEsxImageMounted ()
	    || m_EsxFolder.SystemUpToDate ("SD:/roms/esxdos"))
	{
		return;
	}

	FILINFO Info;
	boolean bNoCard = f_stat ("SD:/hdd/esxdos.img", &Info) != FR_OK;
	if (m_EsxFolder.StageSystem ("SD:/roms/esxdos", bNoCard))
	{
		m_Logger.Write (FromKernel, LogNotice, "esxDOS: se pone al día el sistema de la tarjeta");
	}
}

void CKernel::EsxFolderToImage (boolean bRemount)
{
	if (!m_EsxFolder.IsEnabled ())
	{
		return;
	}

	// Sin la divMMC (ni la imagen montada) no se importa: no la usa nadie
	boolean bMounted = IsEsxImageMounted ();
	if (!bMounted && !m_pSpectrum->IsDivMMCActive ())
	{
		return;
	}

	// carpeta vacía: nada que hacer (sin montar la imagen)
	if (!m_EsxFolder.HasPending ())
	{
		return;
	}

	if (bMounted)
	{
		if (!bRemount)
		{
			return;			// en uso y sin poder desmontarla ahora
		}
		m_pSpectrum->GetSDCard ()->Insert (0);
		m_HardDisk.Flush ();
		m_HardDisk.Close ();
	}

	m_nEsxProgressTime = 0;
	boolean bOK = m_EsxFolder.Import (EsxProgressHandler, this);

	if (bMounted)
	{
		if (m_HardDisk.Open (m_HDDPath) == 0)
		{
			m_pSpectrum->GetSDCard ()->Insert (&m_HardDisk);
		}
	}

	CString Message;
	unsigned nImported = m_EsxFolder.GetImported ();
	unsigned nFailed = m_EsxFolder.GetFailed ();
	if (!bOK && nImported == 0 && nFailed == 0 && m_EsxFolder.GetError () != 0)
	{
		Message.Format (T ("esxDOS: %s"), T (m_EsxFolder.GetError ()));
	}
	else if (nFailed > 0)
	{
		Message.Format (T ("esxDOS: %u importados, %u no (%s)"), nImported, nFailed,
				m_EsxFolder.GetError () != 0 ? T (m_EsxFolder.GetError ()) : "?");
	}
	else if (m_EsxFolder.GetReplaced () > 0)
	{
		Message.Format (T ("esxDOS: %u importados (%u sustituidos)"), nImported, m_EsxFolder.GetReplaced ());
	}
	else if (nImported > 0)
	{
		Message.Format (T ("esxDOS: %u importados"), nImported);
	}
	if (Message.GetLength () > 0)
	{
		ShowMessage (Message);
	}
}

// Progreso de la importación: la emulación está parada mientras tanto, así
// que se pinta y se muestra al momento (como mucho cada 200 ms)
void CKernel::EsxProgressHandler (unsigned nDone, unsigned nTotal, unsigned nMBDone, unsigned nMBTotal,
				  void *pParam)
{
	CKernel *pThis = static_cast<CKernel *> (pParam);
	unsigned nNow = CTimer::GetClockTicks ();
	if (pThis->m_nEsxProgressTime != 0 && nNow - pThis->m_nEsxProgressTime < 200000 && nDone < nTotal)
	{
		return;
	}
	pThis->m_nEsxProgressTime = nNow == 0 ? 1 : nNow;

	CString Text;
	if (nTotal == 0)
	{
		Text = T ("esxDOS: preparando una tarjeta mayor...");
	}
	else
	{
		Text.Format (T ("esxDOS: importando %u de %u..."), nDone, nTotal);	// (los MB, con ficheros
										// pequeños, salían "0 de 0 MB")
	}
	NetBusyHandler (Text, pThis);
}

// Busca en cmdline.txt opciones desconocidas o con valores no admitidos: un
// valor mal escrito (sounddev=sndpwn) no da error, el emulador usa el valor por
// defecto sin avisar. El primero se muestra al arrancar; todos van al registro.
static void LogOptionProblem (const char *pText)
{
	CLogger::Get ()->Write ("zxcircle", LogWarning, "cmdline.txt: %s", pText);
}

void CKernel::CheckCmdLine (void)
{
	m_OptionWarning[0] = '\0';
	if (!m_bSDMounted)
	{
		return;
	}

	static char Buffer[1024] CACHE_ALIGN;
	FIL File;
	UINT nRead = 0;
	if (f_open (&File, "SD:/cmdline.txt", FA_READ | FA_OPEN_EXISTING) != FR_OK)
	{
		return;
	}
	f_read (&File, Buffer, sizeof Buffer - 1, &nRead);
	f_close (&File);
	Buffer[nRead] = '\0';

	char Problem[sizeof m_OptionWarning];
	unsigned nProblems = CheckOptions (Buffer, Problem, sizeof Problem, LogOptionProblem);
	if (nProblems > 1)
	{
		CString Message;
		Message.Format ("%s (+%u)", Problem, nProblems - 1);
		strncpy (m_OptionWarning, Message, sizeof m_OptionWarning - 1);
		m_OptionWarning[sizeof m_OptionWarning - 1] = '\0';
	}
	else
	{
		strcpy (m_OptionWarning, Problem);
	}
}

// ROMs del TK90X y el TK95 según tkrom, tklang y el idioma del menú (para
// tklang=auto). Al arrancar y al cambiar esas opciones (bReset: si el modelo
// actual es un TK, se reinicia con la ROM nueva).
void CKernel::LoadTKROMs (const char *pTKROM, const char *pTKLang, const char *pMenu, boolean bReset)
{
	// TK90X y TK95 (Microdigital). Idioma (tklang, "auto" = el del menú):
	// - TK90X v3 (Rodolfo Guerra, por defecto): una ROM por idioma, en 17.
	// - TK90X v1: una sola ROM con español y portugués; elige al
	//   arrancar con el bit 7 del puerto 254, que en los vendidos en Brasil un
	//   diodo pone a 0 (portugués). Sin el diodo sale en español.
	// - TK90X v2 y TK95 (siempre v2): una ROM por idioma, español o brasileña
	//   (solo cambia el byte 0x04BB).
	// Las originales solo tienen español y portugués: otro idioma = español.
	// Son opcionales: si no están, el modelo sale como "falta la ROM".
	{
		const char *pLang = pTKLang;
		if (strcasecmp (pLang, "auto") == 0)
		{
			pLang = strcasecmp (pMenu, "en") == 0 ? "en" : strncasecmp (pMenu, "pt", 2) == 0 ? "pt"	// pt y pt-br
			      : strcasecmp (pMenu, "ru") == 0 && strcasecmp (pTKROM, "v1") != 0 && strcasecmp (pTKROM, "v2") != 0 ? "ru"
			      : "es";			// (la v3 también tiene el ruso)
		}
		boolean bPT = strcasecmp (pLang, "pt") == 0;

		CString TKName;
		boolean bDiode = FALSE;
		if (strcasecmp (pTKROM, "v1") == 0)
		{
			TKName = "tk90x-v1.rom";
			bDiode = bPT;
		}
		else if (strcasecmp (pTKROM, "v2") == 0)
		{
			TKName = bPT ? "tk90x-v2-br.rom" : "tk90x-v2-es.rom";
		}
		else
		{
			TKName.Format ("tk90x-v3-%s.rom", pLang);
		}
		m_bTKROMv3 = strcasecmp (pTKROM, "v1") != 0 && strcasecmp (pTKROM, "v2") != 0;
		m_pSpectrum->SetTKDiode (bDiode);

		// las anteriores se liberan cuando ya no las usa el Spectrum
		const u8 *pOldTK = m_pTKROM, *pOldTK95 = m_pTK95ROM;
		m_pTKROM = LoadROMFile (TKName, 0x4000);
		m_pSpectrum->SetModelROM (ModelTK90X, m_pTKROM);
		m_pTK95ROM = LoadROMFile (bPT ? "tk95-br.rom" : "tk95-es.rom", 0x4000);
		m_pSpectrum->SetModelROM (ModelTK95, m_pTK95ROM);

		TModel Current = m_pSpectrum->GetModel ();
		if (bReset && ModelHas (Current, MODEL_TK))
		{
			if (m_pSpectrum->IsModelAvailable (Current))
			{
				SetModel (Current);		// con la ROM nueva
			}
			else
			{
				SetModel (Model48K);		// esa ROM no está en roms/
				ShowMessage (T ("Falta la ROM de ese modelo (mira el README)"));
			}
		}
		delete [] pOldTK;
		delete [] pOldTK95;
	}
}

// ROMs de la carpeta roms de la SD. Solo las del 48K y el 128K van dentro del
// kernel; las demás se cargan aquí y, si falta alguna, la máquina o el
// periférico que la necesita no está disponible (ver roms/LEEME.txt):
//   48.rom      16 KB  opcional, sustituye a la del 16K/48K incluida
//   128.rom     32 KB  opcional, sustituye a la del 128K incluida
//   48es.rom    16 KB  Spectrum+ español
//   pentagon.rom 32 KB Pentagon 128
//   128es.rom   32 KB  128K español
//   inves.rom   16 KB  Inves Spectrum+
//   tc2048.rom  16 KB  Timex TC2048
//   ts2068.rom  24 KB  Timex TC2068 (y TS2068): HOME (16 KB) + EXROM (8 KB)
//   plus2.rom   32 KB  +2 gris
//   plus3-41.rom / plus3-40.rom / plus3-es.rom  64 KB  +2A y +3 (y discos
//               .DSK), según su «Versión de la ROM» (plus2aver=, plus3ver=). Si
//               falta la de la versión por defecto, plus2a.rom / plus3.rom (los
//               nombres de antes).
//   plus3e-es.rom / plus3e-en.rom  64 KB  +3e (y disco duro); p3elang=es|en.
//               Si existe plus3e.rom, tiene preferencia.
//   if1.rom      8 KB  Interface 1 (microdrives y CP/M de LEC)
//   trdos.rom   16 KB  TR-DOS del Beta 128 (Pentagon: discos .TRD y .SCL)
//   gluk.rom    16 KB  la ROM de servicio Gluk 6.61 (Pentagon 512 y 1024)
// Con rom48=, rom48es=, rom128=, rom128es=, romplus2=, romplus2a=, romplus3=, romplus3e=,
// rominves=, romtc2048=, romts2068=, romif1=, romtrdos= y romgluk=
// se puede indicar otro fichero de la carpeta roms.
const u8 *CKernel::LoadROMFile (const char *pName, unsigned nSize)
{
	CString Path;
	Path.Format ("SD:/roms/%s", pName);

	FILINFO Info;
	if (f_stat (Path, &Info) != FR_OK)
	{
		return 0;
	}

	if (Info.fsize != nSize)
	{
		m_Logger.Write (FromKernel, LogWarning, "%s: tamano incorrecto (debe ser %u bytes)",
				(const char *) Path, nSize);
		return 0;
	}

	u8 *pROM = new u8[nSize];
	if (pROM != 0 && !LoadFile (Path, pROM, nSize))
	{
		delete [] pROM;
		pROM = 0;
	}
	return pROM;
}

// UK2086 con solo los 16 KB de HOME (uk2086_h.rom de MAME): la EXROM es la
// del TS2068, que va detrás en ts2068.rom (se carga antes: va antes en el
// registro). 0 si falta alguna
const u8 *CKernel::LoadUK2086ROM (const char *pName)
{
	const u8 *pHome = LoadROMFile (pName, 0x4000);
	const u8 *pTS = 0;
	for (unsigned i = 0; i < ModelROMCount; i++)
	{
		if (GetModelROMInfo (i).Model == ModelTC2068)
		{
			pTS = m_pModelROMFile[i];
		}
	}
	if (pHome == 0 || pTS == 0)
	{
		delete [] pHome;
		return 0;
	}
	u8 *pROM = new u8[0x6000];
	memcpy (pROM, pHome, 0x4000);
	memcpy (pROM + 0x4000, pTS + 0x4000, 0x2000);
	delete [] pHome;
	return pROM;
}

// Carga la ROM de un modelo según la configuración y se la da al Spectrum (0 si
// no está: el 48K y el 128K usan entonces la incluida). Devuelve la anterior,
// para liberarla cuando el Spectrum ya no la use.
const u8 *CKernel::LoadModelROM (unsigned nROM)
{
	const TModelInfo &Info = GetModelROMInfo (nROM);
	const char *pName = CurrentOption (Info.pROMOption, Info.pROMFile);
	if (   pName != 0
	    && (   strcasecmp (pName, "default") == 0
		|| strcasecmp (pName, ZX81_ROM_NAME) == 0))	// (el ZX81 no es una ROM de Spectrum)
	{
		pName = Info.pROMFile;			// "la incluida" en la configuración
	}
	const u8 *pROM = 0;

	const char *pVersionKey = ModelROMVersionOption (Info.Model);
	if (pName != 0 && pVersionKey != 0 && pName == Info.pROMFile)
	{
		// +2A y +3: la de su versión; si falta la de la versión por defecto,
		// la del nombre de antes (plus2a.rom, plus3.rom)
		const char *pDefault = ModelROMVersionDefault (Info.Model);
		const char *pVersion = CurrentOption (pVersionKey, pDefault);
		CString File;
		File.Format ("plus3-%s.rom", pVersion);
		pROM = LoadROMFile (File, Info.nROMSize);
		if (pROM == 0 && strcasecmp (pVersion, pDefault) == 0)
		{
			pROM = LoadROMFile (Info.pROMFile, Info.nROMSize);
		}
	}
	else if (pName != 0)
	{
		// (el UK2086, también con solo los 16 KB de HOME)
		CString Path;
		Path.Format ("SD:/roms/%s", pName);
		FILINFO FileInfo;
		if (   Info.Model == ModelUK2086 && f_stat (Path, &FileInfo) == FR_OK
		    && FileInfo.fsize == 0x4000)
		{
			pROM = LoadUK2086ROM (pName);
		}
		else
		{
			pROM = LoadROMFile (pName, Info.nROMSize);
		}
	}
	else
	{
		// +3e: plus3e.rom si existe; si no, la del idioma elegido
		pROM = LoadROMFile ("plus3e.rom", Info.nROMSize);
		if (pROM == 0)
		{
			boolean bEnglish = strcasecmp (CurrentOption ("p3elang", "es"), "en") == 0;
			pROM = LoadROMFile (bEnglish ? "plus3e-en.rom" : "plus3e-es.rom", Info.nROMSize);
		}
	}

	const u8 *pOld = m_pModelROMFile[nROM];
	m_pModelROMFile[nROM] = pROM;
	m_pSpectrum->SetModelROM (Info.Model, pROM);
	return pOld;
}

void CKernel::LoadROMs (void)
{
	m_MissingROMs = "";
	if (!m_bSDMounted)
	{
		m_MissingROMs = "48K+ ES 128K ES +2 +2A +3 +3e Inves IF1";
		return;
	}

	for (unsigned i = 0; i < ModelROMCount; i++)
	{
		LoadModelROM (i);
		if (m_pModelROMFile[i] == 0 && GetModelROMInfo (i).pROMShort != 0)
		{
			m_MissingROMs.Append (m_MissingROMs.GetLength () > 0 ? " " : "");
			m_MissingROMs.Append (GetModelROMInfo (i).pROMShort);
		}
	}

	LoadTKROMs (m_Options.GetAppOptionString ("tkrom", "v3"),
		    m_Options.GetAppOptionString ("tklang", "auto"),
		    m_Options.GetAppOptionString ("lang", "es"), FALSE);

	const u8 *pIF1 = LoadROMFile (ROMOption ("romif1", "if1.rom"), 0x2000);
	if (pIF1 != 0)
	{
		m_pSpectrum->SetIF1ROM (pIF1);
	}
	else
	{
		m_MissingROMs.Append (m_MissingROMs.GetLength () > 0 ? " IF1" : "IF1");
	}

	const u8 *pTRDOS = LoadROMFile (ROMOption ("romtrdos", "trdos.rom"), 0x4000);
	if (pTRDOS != 0)
	{
		m_pSpectrum->SetBeta128ROM (pTRDOS);	// (la copia)
		delete [] pTRDOS;
	}
	else
	{
		m_MissingROMs.Append (m_MissingROMs.GetLength () > 0 ? " TR-DOS" : "TR-DOS");
	}

	const u8 *pGluk = LoadROMFile (ROMOption ("romgluk", "gluk.rom"), 0x4000);
	if (pGluk != 0)
	{
		m_pSpectrum->SetGlukROM (pGluk);	// (la copia)
		delete [] pGluk;
	}
	else
	{
		m_MissingROMs.Append (m_MissingROMs.GetLength () > 0 ? " Gluk" : "Gluk");
	}

	// la del General Sound (32 KB; sin ella, gs= no hace nada)
	const u8 *pGS = LoadROMFile (ROMOption ("romgs", "gs.rom"), 0x8000);
	if (pGS != 0)
	{
		m_pSpectrum->SetGeneralSoundROM (pGS);	// (la copia)
		delete [] pGS;
	}
	else
	{
		m_MissingROMs.Append (m_MissingROMs.GetLength () > 0 ? " GS" : "GS");
	}

	// la ProfROM del Scorpion (256 KB; sin ella, scorpprof= no hace nada)
	const u8 *pProf = LoadROMFile (ROMOption ("romprof", "profrom.rom"), 0x40000);
	if (pProf != 0)
	{
		m_pSpectrum->SetProfROM (pProf);	// (la copia)
		delete [] pProf;
	}
	else
	{
		m_MissingROMs.Append (m_MissingROMs.GetLength () > 0 ? " ProfROM" : "ProfROM");
	}

	if (m_MissingROMs.GetLength () > 0)
	{
		m_Logger.Write (FromKernel, LogWarning, "Faltan ROMs en SD:/roms: %s",
				(const char *) m_MissingROMs);
	}
}

// Cambio de una ROM de modelo en la configuración: se carga ya y, si el
// Spectrum está en ese modelo, se reinicia con ella (como las del TK)
void CKernel::ReloadModelROM (unsigned nROM)
{
	const u8 *pOld = LoadModelROM (nROM);

	TModel Model = GetModelROMInfo (nROM).Model;
	TModel Current = m_pSpectrum->GetModel ();
	boolean bInUse = ModelROMOwner (Current) == Model;
	if (bInUse)
	{
		if (m_pSpectrum->IsModelAvailable (Current))
		{
			SetModel (Current);		// con la ROM nueva
			ShowROMChanged (GetModelROMInfo (nROM).pROMOption, TRUE);
		}
		else
		{
			SetModel (Model48K);		// esa ROM no está en roms/
			ShowMessage (T ("Falta la ROM de ese modelo (mira el README)"));
		}
	}
	else if (!m_pSpectrum->IsModelAvailable (Model))
	{
		ShowMessage (T ("Falta la ROM de ese modelo (mira el README)"));
	}
	else if (IsSettingsModel (Model))
	{
		// el modelo elegido en la configuración, que no arrancó porque le
		// faltaba la ROM: ya la tiene, se pasa a él
		SetModel (Model);
		ShowROMChanged (GetModelROMInfo (nROM).pROMOption, TRUE);
	}
	else
	{
		ShowROMChanged (GetModelROMInfo (nROM).pROMOption, FALSE);
	}

	delete [] pOld;				// el Spectrum ya no la usa
}

// ROM del Interface 1 o de esxDOS: se carga ya y, si el periférico está
// conectado, se reinicia el Spectrum con ella. Si no lo está, se usará al
// conectarlo.
void CKernel::ReloadPeripheralROM (const char *pKey)
{
	if (strcmp (pKey, "romgs") == 0)
	{
		const u8 *pGS = LoadROMFile (ROMOption ("romgs", "gs.rom"), 0x8000);
		if (pGS == 0)
		{
			ShowMessage (T ("Falta esa ROM en roms/ (o no tiene 32 KB)"));
			return;
		}
		m_pSpectrum->SetGeneralSoundROM (pGS);	// (la copia; reinicia la tarjeta)
		delete [] pGS;
		ShowROMChanged (pKey, FALSE);
		return;
	}
	if (strcmp (pKey, "romprof") == 0)
	{
		const u8 *pProf = LoadROMFile (ROMOption ("romprof", "profrom.rom"), 0x40000);
		if (pProf == 0)
		{
			ShowMessage (T ("Falta esa ROM en roms/ (o no tiene 256 KB)"));
			return;
		}
		m_pSpectrum->SetProfROM (pProf);	// (la copia)
		delete [] pProf;
		boolean bReset = m_pSpectrum->IsProfROMActive ();
		if (bReset)
		{
			m_pSpectrum->Reset ();
		}
		ShowROMChanged (pKey, bReset);
		return;
	}
	if (strcmp (pKey, "romgluk") == 0)
	{
		const u8 *pGluk = LoadROMFile (ROMOption ("romgluk", "gluk.rom"), 0x4000);
		if (pGluk == 0)
		{
			ShowMessage (T ("Falta esa ROM en roms/ (o no tiene 16 KB)"));
			return;
		}
		m_pSpectrum->SetGlukROM (pGluk);	// (la copia)
		delete [] pGluk;
		boolean bReset = m_pSpectrum->IsGlukActive ();
		if (bReset)
		{
			m_pSpectrum->Reset ();
		}
		ShowROMChanged (pKey, bReset);
		return;
	}
	if (strcmp (pKey, "romtrdos") == 0)
	{
		const u8 *pTRDOS = LoadROMFile (ROMOption ("romtrdos", "trdos.rom"), 0x4000);
		if (pTRDOS == 0)
		{
			ShowMessage (T ("Falta esa ROM en roms/ (o no tiene 16 KB)"));
			return;
		}
		m_pSpectrum->SetBeta128ROM (pTRDOS);	// (la copia)
		delete [] pTRDOS;
		boolean bReset = m_pSpectrum->HasBeta128 ();
		if (bReset)
		{
			m_pSpectrum->Reset ();
		}
		ShowROMChanged (pKey, bReset);
		return;
	}

	boolean bIF1 = strcmp (pKey, "romif1") == 0;
	const u8 *pROM = LoadROMFile (bIF1 ? ROMOption ("romif1", "if1.rom") : ROMOption ("romesx", "esxmmc.bin"),
				      0x2000);
	if (pROM == 0)
	{
		ShowMessage (T ("Falta esa ROM en roms/ (o no tiene 8 KB)"));
		return;
	}

	boolean bReset;
	if (bIF1)
	{
		m_pSpectrum->SetIF1ROM (pROM);		// (la copia)
		bReset = m_pSpectrum->IsIF1Connected () || m_pSpectrum->IsLECConnected ();
	}
	else
	{
		if (!m_pSpectrum->IsDivMMCEnabled () || m_pSpectrum->IsDivIDE ())
		{
			delete [] pROM;			// se carga al conectar la divMMC (la divIDE tiene la suya)
			ShowROMChanged (pKey, FALSE);
			return;
		}
		m_pSpectrum->SetDivMMCROM (pROM);	// (la copia)
		bReset = m_pSpectrum->IsDivMMCActive ();
	}
	delete [] pROM;

	if (bReset)
	{
		SetModel (m_pSpectrum->GetModel ());
	}
	ShowROMChanged (pKey, bReset);
}

// Aviso: "ROM 128K: 128-es.rom" y, si se ha reiniciado, que se ha reiniciado
void CKernel::ShowROMChanged (const char *pKey, boolean bReset)
{
	int nIndex = m_Settings.Find (pKey);
	if (nIndex < 0)
	{
		return;
	}
	// las de los modelos se llaman «ROM» en sus opciones: aquí, «ROM +3»; y
	// la del +2A y el +3 «según la versión» dice cuál
	CString Label (T (m_Settings.GetDef (nIndex).pLabel));
	const char *pName = m_Settings.GetValueName (nIndex);
	for (unsigned i = 0; i < ModelROMCount; i++)
	{
		if (strcmp (pKey, GetModelROMInfo (i).pROMOption) == 0)
		{
			Label.Format ("ROM %s", GetModelROMInfo (i).pLabel);
			const char *pVersionKey = ModelROMVersionOption (GetModelROMInfo (i).Model);
			int nVersion = pVersionKey != 0 ? m_Settings.Find (pVersionKey) : -1;
			if (nVersion >= 0 && strcmp (m_Settings.GetValue (nIndex), "default") == 0)
			{
				pName = m_Settings.GetValueName ((unsigned) nVersion);
			}
		}
	}
	CString Message;
	Message.Format (bReset ? T ("%s: %s (Spectrum reiniciado)") : "%s: %s",
			(const char *) Label, pName);
	ShowMessage (Message);
}

// ¿Es el modelo elegido en la configuración? (el 16K usa la ROM del 48K)
boolean CKernel::IsSettingsModel (TModel Model)
{
	int nIndex = m_Settings.Find ("model");
	const TModelInfo *pInfo = nIndex >= 0 ? FindModel (m_Settings.GetValue ((unsigned) nIndex)) : 0;
	return pInfo != 0 && ModelROMOwner (pInfo->Model) == Model;
}

// Disco duro del +3e (tarjeta de la ZXMMC): abre la imagen y arranca el +3e
// La imagen es la tarjeta de la ZXMMC (+3e) y de la divMMC (esxDOS). Si
// lleva tabla del +3e (PLUSIDEDOS) o no hay divMMC, se arranca el +3e; si no,
// con la divMMC activa, se reinicia la máquina actual para que esxDOS la lea.
// Con el SAM Coupé, o si es de un Atom Lite, va a él (kernelsam.cpp).
void CKernel::MountHardDisk (const char *pPath, boolean bSpectrum)
{
	if (!bSpectrum && (IsSAMActive () || IsSAMHardDisk (pPath)))
	{
		MountSAMHardDisk (pPath);
		return;
	}
	if (strcasecmp (pPath, m_SAMHDDPath) == 0)
	{
		DetachSAMHardDisk ();		// (la misma imagen, solo en un sitio)
	}

	m_pSpectrum->GetSDCard ()->Insert (0);

	const char *pError = m_HardDisk.Open (pPath);
	if (pError != 0)
	{
		pError = T (pError);
		m_HDDPath[0] = '\0';
		ShowMessage (pError);
		return;
	}

	u8 Sector[512];
	boolean bPlus3e =    m_HardDisk.ReadSector (0, Sector)
			  && memcmp (Sector, "PLUSIDEDOS", 10) == 0;
	// (o de la SMUC del Scorpion)
	boolean bEsxDOS = !bPlus3e && (m_pSpectrum->IsDivMMCActive () || m_pSpectrum->IsSMUCActive ());

	if (!bEsxDOS && !m_pSpectrum->IsModelAvailable (ModelPlus3E))
	{
		m_HardDisk.Close ();
		m_HDDPath[0] = '\0';
		ShowMessage (T ("Falta roms/plus3e-es.rom (ver LEEME)"));
		return;
	}

	strncpy (m_HDDPath, pPath, MENU_PATH_LEN - 1);
	m_HDDPath[MENU_PATH_LEN - 1] = '\0';
	m_pSpectrum->GetSDCard ()->Insert (&m_HardDisk);

	// el +3e y esxDOS leen la tarjeta al arrancar
	SetModel (bEsxDOS ? m_pSpectrum->GetModel () : ModelPlus3E);

	const char *pName = pPath;
	for (const char *p = pPath; *p != '\0'; p++)
	{
		if (*p == '/')
		{
			pName = p + 1;
		}
	}
	CString Message;
	Message.Format ("%s  SD: %s (%u MB)", bEsxDOS ? "esxDOS" : "+3e", pName,
			m_HardDisk.GetSectors () / 2048);
	ShowMessage (Message);
}

// Mientras se habla con un servidor TNFS el bucle principal está parado: se
// dibuja el menú con un aviso para que se vea qué está pasando
void CKernel::BusyHandler (const char *pText, void *pParam)
{
	CKernel *pThis = static_cast<CKernel *> (pParam);
	TPixel *Overlay = pThis->m_pOverlay;
	memcpy (Overlay, pThis->m_pFrozen, SCREEN_WIDTH * SCREEN_HEIGHT * sizeof (TPixel));
	if (pThis->m_Menu.IsOpen ())
	{
		pThis->m_Menu.Draw (Overlay);
	}
	else
	{
		pThis->MenuClosed ();		// ver NetBusyHandler
	}
	CopyMessage (pThis->m_Message, sizeof pThis->m_Message, pText);
	pThis->m_nMessageFrames = 1;
	pThis->DrawMessage (Overlay);
	// al momento: con ShowFrame, si el núcleo 1 estaba ocupado el cuadro se
	// descartaba y durante una descarga por TNFS no se veía ningún aviso
	pThis->ShowFrameNow (Overlay);
}

// Aviso de la red: lo llama una tarea de red (la web, las descargas de ZXDB)
// antes de una operación larga, mientras el bucle principal está cedido y la
// emulación parada. Se pinta y se muestra al momento y además se deja como
// mensaje, para que siga viéndose un poco cuando la emulación vuelva.
void CKernel::NetBusyHandler (const char *pText, void *pParam)
{
	CKernel *pThis = static_cast<CKernel *> (pParam);
	TPixel *Overlay = pThis->m_pOverlay;
	if (pThis->m_Menu.IsOpen ())
	{
		memcpy (Overlay, pThis->m_pFrozen, SCREEN_WIDTH * SCREEN_HEIGHT * sizeof (TPixel));
		pThis->m_Menu.Draw (Overlay);
	}
	else
	{
		// Recién cerrado el menú (al elegir algo que se descarga y se carga),
		// el borde sigue siendo el de los menús hasta que vuelve el bucle
		// principal: con "sin borde" o "estándar", la imagen se veía un
		// momento más pequeña, con el borde completo. Se vuelve ya al del
		// usuario (si ya está, no hace nada).
		pThis->MenuClosed ();
		memcpy (Overlay, pThis->m_pMachine->GetScreenBuffer (), SCREEN_WIDTH * SCREEN_HEIGHT * sizeof (TPixel));
	}
	pThis->ShowMessage (pText);
	pThis->DrawMessage (Overlay);
	pThis->ShowFrameNow (Overlay);
}

void CKernel::ShowFrameNow (const TPixel *pScreen)
{
#ifdef ARM_ALLOW_MULTI_CORE
	if (m_pVideoCore != 0)
	{
		m_pVideoCore->SubmitAndWait (pScreen, 100);
		return;
	}
#endif
	m_Video.Present (pScreen);
}

// "NET:servidor/ruta/fichero": se descarga a SD:/descargas/<servidor>/ y se carga
void CKernel::DownloadAndLoad (const char *pNetPath)
{
	unsigned nSize = m_TNFS.Download (pNetPath, m_pWork, WORK_BUFFER_SIZE);
	if (nSize == 0)
	{
		CString Message;
		Message.Format (T ("Error: %s"), T (m_TNFS.GetError ()));
		ShowMessage (Message);
		return;
	}

	// SD:/descargas/servidor/fichero
	const char *pHost = pNetPath + 4;
	const char *pSlash = strchr (pHost, '/');
	const char *pName = pSlash;
	for (const char *p = pSlash; *p != '\0'; p++)
	{
		if (*p == '/')
		{
			pName = p + 1;
		}
	}

	CString Dir, Path;
	Dir.Format ("SD:/descargas");
	f_mkdir (Dir);
	char Host[64];
	unsigned nHostLen = pSlash - pHost < (int) sizeof Host ? pSlash - pHost : sizeof Host - 1;
	memcpy (Host, pHost, nHostLen);
	Host[nHostLen] = '\0';
	Dir.Format ("SD:/descargas/%s", Host);
	f_mkdir (Dir);
	Path.Format ("%s/%s", (const char *) Dir, pName);

	if (!WriteFile (Path, m_pWork, nSize, FALSE))
	{
		ShowMessage (T ("No se pudo guardar la descarga en la SD"));
		return;
	}

	LoadAnyFile (Path);
}

unsigned CKernel::ReadWholeFile (const char *pPath, u8 *pBuffer, unsigned nMaxSize)
{
	FIL File;
	if (f_open (&File, pPath, FA_READ | FA_OPEN_EXISTING) != FR_OK)
	{
		return 0;
	}

	unsigned nSize = f_size (&File), nRead = 0;
	boolean bOK =    nSize > 0 && nSize <= nMaxSize
		      && f_read (&File, pBuffer, nSize, &nRead) == FR_OK && nRead == nSize;
	f_close (&File);

	return bOK ? nSize : 0;
}

// Disco del +3: el .DSK va a la unidad A: (si el modelo no es el +3, se cambia
// al +3 antes, con el disco ya dentro, para que "Loader" arranque de él).
// Sin ruta: disco nuevo formateado en la primera unidad libre (A:, luego B:).
void CKernel::InsertDisk (const char *pPath, int nForceUnit)
{
	size_t nLen = pPath != 0 ? strlen (pPath) : 0;
	if (nLen > 4 && strcasecmp (pPath + nLen - 4, ".sdf") == 0)
	{
		// un formato provisional del SAM que ya no se usa: los dos juegos que
		// salieron en él están también en .DSK
		ShowMessage (T ("Formato .sdf no admitido: búscalo en .dsk"));
		return;
	}
	if (   IsSAMActive ()
	    || (nLen > 4 && (   strcasecmp (pPath + nLen - 4, ".mgt") == 0
			     || strcasecmp (pPath + nLen - 4, ".sad") == 0
			     || strcasecmp (pPath + nLen - 4, ".sbt") == 0)))
	{
		InsertSAMDisk (pPath, nForceUnit);
		return;
	}
	if (pPath != 0 ? IsBetaDiskPath (pPath) : UseBetaDisks ())
	{
		InsertBetaDisk (pPath, nForceUnit);
		return;
	}

	if (!m_pSpectrum->HasDiskDrive () && !m_pSpectrum->IsModelAvailable (ModelPlus3))
	{
		ShowMessage (T ("Falta la ROM del +3 (ver LEEME)"));
		return;
	}

	SaveDisks (TRUE);

	CPlus3Disk *pDisk = m_pSpectrum->GetDisk ();
	unsigned nUnit = 0;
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
	else if (pDisk->HasDisk (0))
	{
		nUnit = pDisk->HasDisk (1) ? 0 : 1;
	}
	if (nForceUnit >= 0)
	{
		nUnit = (unsigned) nForceUnit;	// desde la pantalla de unidades
	}

	boolean bChangeModel = !m_pSpectrum->HasDiskDrive ();
	if (bChangeModel)
	{
		SetModel (ModelPlus3);
	}

	boolean bOK = pPath != 0 ? pDisk->InsertDSK (nUnit, m_pWork, nSize) : pDisk->InsertBlank (nUnit, m_bNewDisk720);
	if (!bOK)
	{
		ShowMessage (pPath != 0 ? T ("El fichero no es un disquete .DSK válido") : T ("No se pudo crear el disquete"));
		return;
	}

	if (pPath != 0)
	{
		strncpy (m_DSKPath[nUnit], pPath, MENU_PATH_LEN - 1);
		m_DSKPath[nUnit][MENU_PATH_LEN - 1] = '\0';
	}
	else
	{
		m_DSKPath[nUnit][0] = '\0';	// se le dará nombre al grabarlo
	}

	if (pPath != 0)
	{
		PokeSetGame (pPath, PokeGameDisk);
	}

	CString Message;
	const char *pName = pPath != 0 ? pPath : T ("disquete nuevo");
	for (const char *p = pName; *p != '\0'; p++)
	{
		if (*p == '/')
		{
			pName = p + 1;
		}
	}
	Message.Format ("%s%s: %s%s", bChangeModel ? "Spectrum +3  " : "", nUnit == 0 ? "A" : "B", pName,
			pDisk->Is35 (nUnit) ? T (" (unidad de 3,5\")") : "");
	ShowMessage (Message);
}

void CKernel::EjectDisks (void)
{
	SaveDisks (TRUE);

	if (IsSAMActive ())
	{
		EjectSAMDisk (0);
		EjectSAMDisk (1);
		ShowMessage (T ("Disquetes expulsados"));
		return;
	}

	if (UseBetaDisks ())
	{
		for (unsigned i = 0; i < BETA_DRIVES; i++)
		{
			m_pSpectrum->GetBeta128 ()->Eject (i);
			m_TRDPath[i][0] = '\0';
		}
		ShowMessage (T ("Disquetes expulsados"));
		return;
	}

	CPlus3Disk *pDisk = m_pSpectrum->GetDisk ();
	pDisk->Eject (0);
	pDisk->Eject (1);
	m_DSKPath[0][0] = m_DSKPath[1][0] = '\0';
	ShowMessage (T ("Disquetes expulsados"));
}

// La NMI (F5, o Alt+F5 con f5=files, y el pulsador del teclado GPIO). Si no
// la atiende nadie (sin Multiface, divMMC ni Spectranet), la NMI sola solo
// resetearía el 48K (su ROM salta a 0) o no haría nada (128K): se abre el
// navegador de ficheros, como Alt+F5. En el SAM Coupé (también con F11), su
// botón BREAK.
void CKernel::SendNMI (void)
{
	if (IsSAMActive ())
	{
		m_pSAM->PressBreak ();
		ShowMessage ("BREAK (NMI)");
		return;
	}
	if (!IsSpectrumActive () || !m_pSpectrum->IsNMIAttended ())
	{
		memcpy (m_pFrozen, m_pMachine->GetScreenBuffer (), SCREEN_WIDTH * SCREEN_HEIGHT * sizeof (TPixel));
		UpdateStatusLines ();
		OpenMenu ();
		m_Menu.OpenBrowser ();
		m_Input.SetCaptured (TRUE);
		if (IsSpectrumActive ())
		{
			ShowMessage (T ("Sin Multiface: navegador de ficheros"));
		}
		return;
	}
	m_pSpectrum->TriggerNMI ();
	ShowMessage (m_pSpectrum->IsMultifaceAvailable () ? "Multiface" : m_pSpectrum->IsMagic () ? "MAGIC" : "NMI");
}

// Las unidades A: y B: son las del Beta 128 con el Pentagon puesto
boolean CKernel::UseBetaDisks (void) const
{
	return IsSpectrumActive () && m_pSpectrum->HasBeta128 ();
}

boolean CKernel::IsBetaDiskPath (const char *pPath) const
{
	size_t nLen = strlen (pPath);
	return nLen > 4 && (   strcasecmp (pPath + nLen - 4, ".trd") == 0
			    || strcasecmp (pPath + nLen - 4, ".scl") == 0);
}

// Disco del Beta 128: el .TRD o .SCL va a la unidad A: (si el modelo no lleva
// el Beta 128, ni el Pentagon ni un 48K/128K con beta128=, se cambia al
// Pentagon). Desde el navegador, como Fuse: reset a TR-DOS,
// que arranca el «boot» del disco. Desde la pantalla de unidades solo se
// pone (salvo que haya que cambiar de modelo). Sin ruta: disco nuevo
// formateado en la primera unidad libre (A:, luego B:).
void CKernel::InsertBetaDisk (const char *pPath, int nForceUnit)
{
	// (el Scorpion lleva su TR-DOS en su ROM)
	if (!m_pSpectrum->HasBeta128ROM () && !UseBetaDisks ())
	{
		ShowMessage (T ("Falta la ROM de TR-DOS (ver LEEME)"));
		return;
	}
	// sin el Beta 128 en el modelo de ahora (beta128=), se pasa al Pentagon
	if (!UseBetaDisks () && !m_pSpectrum->IsModelAvailable (ModelPentagon))
	{
		ShowMessage (T ("Falta la ROM del Pentagon (ver LEEME)"));
		return;
	}

	SaveDisks (TRUE);

	CBeta128 *pBeta = m_pSpectrum->GetBeta128 ();
	unsigned nUnit = 0;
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
	else if (pBeta->HasDisk (0))
	{
		nUnit = pBeta->HasDisk (1) ? 0 : 1;
	}
	if (nForceUnit >= 0)
	{
		nUnit = (unsigned) nForceUnit;	// desde la pantalla de unidades
	}

	boolean bChangeModel = !UseBetaDisks ();
	if (bChangeModel)
	{
		StopZX81 ();
		StopRealZX81 ();
		SetModel (ModelPentagon);
	}

	if (pPath != 0)
	{
		const char *pError = pBeta->Insert (nUnit, m_pWork, nSize);
		if (pError != 0)
		{
			ShowMessage (T (pError));
			return;
		}
		strncpy (m_TRDPath[nUnit], pPath, MENU_PATH_LEN - 1);
		m_TRDPath[nUnit][MENU_PATH_LEN - 1] = '\0';
		PokeSetGame (pPath, PokeGameDisk);
	}
	else
	{
		if (!pBeta->InsertBlank (nUnit))
		{
			ShowMessage (T ("No se pudo crear el disquete"));
			return;
		}
		m_TRDPath[nUnit][0] = '\0';	// se le dará nombre al grabarlo
	}

	boolean bBoot = pPath != 0 && nUnit == 0 && (nForceUnit < 0 || bChangeModel);
	if (bBoot)
	{
		m_ZX81Loader.Cancel (&m_Keyboard);
		m_pSpectrum->ResetToTRDOS ();
	}

	CString Message;
	const char *pName = pPath != 0 ? pPath : T ("disquete nuevo");
	for (const char *p = pName; *p != '\0'; p++)
	{
		if (*p == '/')
		{
			pName = p + 1;
		}
	}
	Message.Format ("%s%c: %s%s", bChangeModel ? "Pentagon  " : "", 'A' + nUnit, pName,
			pBeta->IsSCL (nUnit) ? T (" (solo lectura)") : "");
	ShowMessage (Message);
}

// Graba los discos modificados en su fichero (los nuevos, en saves/disk_NNN.dsk
// o .trd)
void CKernel::SaveDisks (boolean bForce)
{
	if (m_pSAM != 0 && (bForce || !m_pSAM->IsDiskSpinning ()))
	{
		SaveSAMDisks ();
	}

	CBeta128 *pBeta = m_pSpectrum->GetBeta128 ();
	if (bForce || !m_pSpectrum->IsBetaInUse ())
	{
		for (unsigned i = 0; i < BETA_DRIVES; i++)
		{
			if (!pBeta->IsModified (i) || pBeta->IsSCL (i))
			{
				continue;
			}
			if (m_TRDPath[i][0] == '\0')
			{
				f_mkdir ("SD:/saves");
				CString Path;
				FILINFO Info;
				unsigned nNumber = 1;
				do
				{
					Path.Format ("SD:/saves/disk_%03u.trd", nNumber++);
				}
				while (f_stat (Path, &Info) == FR_OK && nNumber < 1000);
				strncpy (m_TRDPath[i], Path, MENU_PATH_LEN - 1);
			}
			unsigned nSize;
			const u8 *pImage = pBeta->GetImage (i, &nSize);
			CString Message;
			if (WriteFile (m_TRDPath[i], pImage, nSize, FALSE))
			{
				pBeta->ClearModified (i);
				Message.Format (T ("Disquete %c: grabado en %s"), 'A' + i, m_TRDPath[i] + 4);
			}
			else
			{
				Message.Format (T ("Error al grabar el disquete %c:"), 'A' + i);
			}
			ShowMessage (Message);
		}
	}

	CPlus3Disk *pDisk = m_pSpectrum->GetDisk ();
	if (!bForce && pDisk->IsMotorOn ())
	{
		return;
	}

	for (unsigned i = 0; i < 2; i++)
	{
		if (!pDisk->IsModified (i))
		{
			continue;
		}

		unsigned nSize = pDisk->Save (i, m_pWork, WORK_BUFFER_SIZE);
		if (nSize == 0)
		{
			continue;
		}

		if (m_DSKPath[i][0] == '\0')
		{
			f_mkdir ("SD:/saves");
			CString Path;
			FILINFO Info;
			unsigned nNumber = 1;
			do
			{
				Path.Format ("SD:/saves/disk_%03u.dsk", nNumber++);
			}
			while (f_stat (Path, &Info) == FR_OK && nNumber < 1000);
			strncpy (m_DSKPath[i], Path, MENU_PATH_LEN - 1);
		}

		CString Message;
		if (WriteFile (m_DSKPath[i], m_pWork, nSize, FALSE))
		{
			pDisk->ClearModified (i);
			Message.Format (T ("Disquete %c: grabado en %s"), 'A' + i, m_DSKPath[i] + 4);
		}
		else
		{
			Message.Format (T ("Error al grabar el disquete %c:"), 'A' + i);
		}
		ShowMessage (Message);
	}
}

// Espera cediendo el control a las tareas de red
void CKernel::YieldDelay (unsigned nMilliseconds)
{
	u64 nEnd = CTimer::GetClockTicks64 () + nMilliseconds * 1000;
	while (CTimer::GetClockTicks64 () < nEnd)
	{
		m_Scheduler.Yield ();
		PollVideo ();
	}
}

// Un cuadro de la máquina, en el núcleo 2 (cpucore.h). Mientras, el 0 hace lo
// que le pida (la tarjeta, la red) y cede el control a las tareas de la red.
// Devuelve lo que ha tardado en emularse (us)
unsigned CKernel::RunMachineFrame (void)
{
#ifdef ARM_ALLOW_MULTI_CORE
	if (m_pCores != 0)
	{
		m_bInFrame = TRUE;
		CCPUCore::Start (MachineFrameJob, this);
		while (!CCPUCore::IsDone ())
		{
			if (!CCPUCore::Serve ())
			{
				u64 nStart = CTimer::GetClockTicks64 ();
				m_Scheduler.Yield ();
				PollVideo ();
				m_nSharedUs += CTimer::GetClockTicks64 () - nStart;
			}
		}
		m_bInFrame = FALSE;
		return m_nCPULast;
	}
#endif
	MachineFrameJob (this);
	return m_nCPULast;
}

void CKernel::MachineFrameJob (void *pParam)
{
	CKernel *pThis = static_cast<CKernel *> (pParam);
	unsigned nStart = CTimer::GetClockTicks ();
	pThis->m_pMachine->RunFrame ();
	pThis->m_nCPULast = CTimer::GetClockTicks () - nStart;
}

// Las tareas de Circle (el depurador de la web), antes de tocar la máquina:
// hasta la próxima vez que cedan el control no empieza otro cuadro
void CKernel::WaitMachineIdle (void)
{
	while (m_bInFrame)
	{
		m_Scheduler.Yield ();
	}
}

// Muestra un cuadro: en la Pi 2-4 lo amplía el núcleo 1; si no, aquí mismo
void CKernel::ShowFrame (const TPixel *pScreen, const TWideLines *pWide)
{
#ifdef ARM_ALLOW_MULTI_CORE
	if (m_pVideoCore != 0)
	{
		m_pVideoCore->Submit (pScreen, pWide);
		return;
	}
#endif
	m_Video.Present (pScreen, pWide);
}

void CKernel::PollVideo (void)
{
#ifdef ARM_ALLOW_MULTI_CORE
	if (m_pVideoCore != 0)
	{
		m_pVideoCore->Poll ();
	}
#endif
}

// Cambio de borde o scanlines: con el núcleo 1 parado mientras tanto
void CKernel::SetVideoMode (TBorderSize Border, boolean bScanlines)
{
#ifdef ARM_ALLOW_MULTI_CORE
	if (m_pVideoCore != 0)
	{
		m_pVideoCore->Pause ();
		m_Video.SetMode (Border, bScanlines);
		m_pVideoCore->Resume ();
		return;
	}
#endif
	m_Video.SetMode (Border, bScanlines);
}

// Pi 5: el escalado de la GPU lo hace el HVS (CVideo), al momento: nítido
// con el 8, filtrado con el 6 o el 3. En las otras Pi lo hace el firmware
// con scaling_kernel de config.txt, al reiniciar
void CKernel::ApplyHvsScaling (void)
{
#if RASPPI >= 5
	if (m_Video.SetSmooth (m_ConfigScaling.Compare ("8") != 0))
	{
		SetVideoMode (m_Video.GetBorderSize (), m_Video.GetScanlines ());
	}
#endif
}

void CKernel::SetWideMode (boolean bWide)
{
#ifdef ARM_ALLOW_MULTI_CORE
	if (m_pVideoCore != 0)
	{
		m_pVideoCore->Pause ();
		m_Video.SetWideMode (bWide);
		m_pVideoCore->Resume ();
		return;
	}
#endif
	m_Video.SetWideMode (bWide);
}

boolean CKernel::WriteFile (const char *pPath, const u8 *pData, unsigned nSize, boolean bAppend)
{
	FIL File;
	if (f_open (&File, pPath, FA_WRITE | (bAppend ? FA_OPEN_APPEND : FA_CREATE_ALWAYS)) != FR_OK)
	{
		return FALSE;
	}

	unsigned nWritten = 0;
	FRESULT Result = f_write (&File, pData, nSize, &nWritten);
	f_close (&File);

	return Result == FR_OK && nWritten == nSize;
}

// Alt+W: graba la señal de la salida MIC (cualquier rutina de grabación, también
// las turbo) y la guarda como .TZX con un bloque CSW (0x18) en "saves"
// Alt+W graba la salida MIC del Spectrum; Alt+G, la entrada EAR (un casete real)
void CKernel::ToggleRecording (boolean bEarInput)
{
	if (!m_pSpectrum->IsRecording ())
	{
		if (!m_bSDMounted)
		{
			ShowMessage (T ("No hay tarjeta SD montada"));
			return;
		}

		if (bEarInput && m_pEarSource == 0)
		{
			ShowMessage (T ("Sin entrada de cinta (ear=gpio o ear=usb)"));
			return;
		}

		if (m_pSpectrum->StartRecording (bEarInput))
		{
			ShowMessage (bEarInput ? T ("Grabando el casete (Alt+G para parar)")
					       : T ("Grabando la salida MIC (Alt+W para parar)"));
		}
		return;
	}

	m_pSpectrum->StopRecording ();

	unsigned nLength, nPulses, nRate;
	const u8 *pData = m_pSpectrum->GetRecording (&nLength, &nPulses, &nRate);
	if (pData == 0 || nPulses < 100)
	{
		m_pSpectrum->FreeRecording ();
		ShowMessage (T ("No se ha grabado nada"));
		return;
	}

	f_mkdir ("SD:/saves");

	CString Path;
	FILINFO Info;
	unsigned nNumber = 1;
	do
	{
		Path.Format ("SD:/saves/rec_%03u.tzx", nNumber++);
	}
	while (f_stat (Path, &Info) == FR_OK && nNumber < 1000);

	// Cabecera TZX + bloque 0x18 (CSW, RLE)
	u8 Header[10 + 15];
	memcpy (Header, "ZXTape!\x1A\x01\x14", 10);
	u8 *p = Header + 10;
	u32 nBlockLen = 10 + nLength;
	p[0] = 0x18;
	p[1] = nBlockLen; p[2] = nBlockLen >> 8; p[3] = nBlockLen >> 16; p[4] = nBlockLen >> 24;
	p[5] = 0; p[6] = 0;
	p[7] = nRate; p[8] = nRate >> 8; p[9] = nRate >> 16;
	p[10] = 1;
	p[11] = nPulses; p[12] = nPulses >> 8; p[13] = nPulses >> 16; p[14] = nPulses >> 24;

	boolean bOK =    WriteFile (Path, Header, sizeof Header, FALSE)
		      && WriteFile (Path, pData, nLength, TRUE);

	// la grabación pasa a ser la cinta actual, rebobinada
	if (bOK)
	{
		u8 *pTZX = new u8[sizeof Header + nLength];
		if (pTZX != 0)
		{
			memcpy (pTZX, Header, sizeof Header);
			memcpy (pTZX + sizeof Header, pData, nLength);
			if (m_Tape.InsertTZX (pTZX, sizeof Header + nLength, (const char *) Path + 10))
			{
				MachineTapeInserted ();
				strncpy (m_TapePath, Path, sizeof m_TapePath - 1);
				m_TapePath[sizeof m_TapePath - 1] = '\0';
				m_bSaveTape = FALSE;
			}
			delete [] pTZX;
		}
	}

	m_pSpectrum->FreeRecording ();

	CString Message;
	if (bOK)
	{
		Message.Format (T ("Grabado: saves/%s (%u pulsos)"), (const char *) Path + 10, nPulses);
	}
	else
	{
		Message = T ("Error al grabar en la SD");
	}
	ShowMessage (Message);
}

unsigned CKernel::CountMicrodrives (void)
{
	unsigned nCount = 0;
	for (unsigned i = 0; i < MICRODRIVES; i++)
	{
		if (m_pSpectrum->GetInterface1 ()->GetDrive (i)->IsCartridge ())
		{
			nCount++;
		}
	}
	return nCount;
}

// Inserta un .MDR (o un cartucho en blanco si pPath es 0) en la primera unidad libre
boolean CKernel::InsertMicrodrive (const char *pPath, int nForceDrive)
{
	if (!m_pSpectrum->HasIF1ROM ())
	{
		ShowMessage (T ("Falta roms/if1.rom (ver LEEME)"));
		return FALSE;
	}

	if (m_pSpectrum->IsDivMMCActive ())
	{
		// los dos usan los puertos 0xE7/0xEB y se paginan en 0x0008
		ShowMessage (T ("El Interface 1 no convive con la divMMC"));
		return FALSE;
	}

	if (m_pSpectrum->IsSpectranetEnabled ())
	{
		ShowMessage (T ("El Interface 1 no convive con la Spectranet"));
		return FALSE;
	}

	if (m_nIF1Mode == 0 || m_pSpectrum->GetTiming ()->CodeModel == CodeModelPlus3)
	{
		ShowMessage (m_nIF1Mode == 0 ? T ("Interface 1 desactivado (if1=0)")
					     : T ("El +2A no admite el Interface 1"));
		return FALSE;
	}

	CInterface1 *pIF1 = m_pSpectrum->GetInterface1 ();
	unsigned nDrive = 0;
	if (nForceDrive >= 0 && nForceDrive < MICRODRIVES)
	{
		// desde la pantalla de unidades: si ya tenía cartucho, se graba y se saca
		nDrive = (unsigned) nForceDrive;
		if (pIF1->GetDrive (nDrive)->IsCartridge ())
		{
			SaveMicrodrives (TRUE);
			pIF1->GetDrive (nDrive)->Eject ();
			m_MDRPath[nDrive][0] = '\0';
		}
	}
	while (nForceDrive < 0 && nDrive < MICRODRIVES && pIF1->GetDrive (nDrive)->IsCartridge ())
	{
		nDrive++;
	}
	if (nDrive >= MICRODRIVES)
	{
		ShowMessage (T ("8 unidades ocupadas (Alt+M las vacía)"));
		return FALSE;
	}

	CMicrodrive *pDrive = pIF1->GetDrive (nDrive);
	CString Message;

	if (pPath == 0)
	{
		if (!pDrive->InsertBlank ())
		{
			ShowMessage (T ("Sin memoria"));
			return FALSE;
		}
		m_MDRPath[nDrive][0] = '\0';	// se le dará nombre al grabarlo
		Message.Format (T ("Microdrive %u: cartucho nuevo (FORMAT \"m\";%u;\"nombre\")"),
				nDrive + 1, nDrive + 1);
	}
	else
	{
		u8 *Buffer = m_pWork;
		const unsigned nBufferSize = WORK_BUFFER_SIZE;
		FIL File;
		unsigned nRead = 0;
		boolean bOK = f_open (&File, pPath, FA_READ | FA_OPEN_EXISTING) == FR_OK;
		if (bOK)
		{
			unsigned nSize = f_size (&File);
			bOK =    nSize <= nBufferSize
			      && f_read (&File, Buffer, nSize, &nRead) == FR_OK && nRead == nSize;
			f_close (&File);
		}

		size_t nPathLen = strlen (pPath);
		boolean bMDV = nPathLen > 4 && strcasecmp (pPath + nPathLen - 4, ".mdv") == 0;
		if (!bOK || !(bMDV ? pDrive->InsertMDV (Buffer, nRead) : pDrive->InsertMDR (Buffer, nRead)))
		{
			ShowMessage (bMDV ? T ("Fichero .MDV no válido") : T ("Fichero .MDR no válido"));
			return FALSE;
		}

		strncpy (m_MDRPath[nDrive], pPath, MENU_PATH_LEN - 1);
		m_MDRPath[nDrive][MENU_PATH_LEN - 1] = '\0';

		const char *pName = pPath;
		for (const char *p = pPath; *p != '\0'; p++)
		{
			if (*p == '/')
			{
				pName = p + 1;
			}
		}
		Message.Format (T ("Microdrive %u: %s%s"), nDrive + 1, pName,
				pDrive->IsWriteProtected () ? T (" (protegido)") : "");
	}

	m_pSpectrum->SetIF1Connected (TRUE);
	ShowMessage (Message);

	return TRUE;
}

// Graba en la SD los cartuchos modificados, cuando su motor está parado
void CKernel::SaveMicrodrives (boolean bForce)
{
	CInterface1 *pIF1 = m_pSpectrum->GetInterface1 ();
	int nRunning = pIF1->GetRunningDrive ();

	for (unsigned i = 0; i < MICRODRIVES; i++)
	{
		CMicrodrive *pDrive = pIF1->GetDrive (i);
		if (   !pDrive->IsCartridge () || !pDrive->IsModified ()
		    || (!bForce && (int) i == nRunning))
		{
			continue;
		}

		// Un cartucho que vino de un .MDV (JSpeccy, CP/M de LEC) se graba
		// siempre como .MDV. Los nuevos y los .MDR: .MDR si todo son sectores
		// de Sinclair; si no (CP/M de LEC...), .MDV en bruto.
		u8 *Buffer = m_pWork;
		size_t nPathLen = strlen (m_MDRPath[i]);
		boolean bWasMDV = nPathLen > 4 && strcasecmp (m_MDRPath[i] + nPathLen - 4, ".mdv") == 0;
		boolean bSinclair = !bWasMDV && pDrive->IsSinclairFormat ();
		unsigned nSize = bSinclair ? pDrive->ExportMDR (Buffer, WORK_BUFFER_SIZE)
					   : pDrive->ExportMDV (Buffer, WORK_BUFFER_SIZE);
		if (nSize == 0)
		{
			continue;
		}
		const char *pExt = bSinclair ? "mdr" : "mdv";
		boolean bToMDV = FALSE;		// era un .mdr y ahora va a .mdv

		if (m_MDRPath[i][0] == '\0')
		{
			f_mkdir ("SD:/saves");
			CString Path;
			FILINFO Info;
			unsigned nNumber = 1;
			do
			{
				Path.Format ("SD:/saves/mdr_%03u.%s", nNumber++, pExt);
			}
			while (f_stat (Path, &Info) == FR_OK && nNumber < 1000);
			strncpy (m_MDRPath[i], Path, MENU_PATH_LEN - 1);
		}
		else
		{
			// mismo nombre con la extensión del formato que toca
			size_t nLen = strlen (m_MDRPath[i]);
			if (nLen > 4 && m_MDRPath[i][nLen - 4] == '.')
			{
				bToMDV = strcasecmp (m_MDRPath[i] + nLen - 3, "mdr") == 0 && !bSinclair;
				strcpy (m_MDRPath[i] + nLen - 3, pExt);
			}
		}

		CString Message;
		if (WriteFile (m_MDRPath[i], Buffer, nSize, FALSE))
		{
			pDrive->ClearModified ();
			if (bToMDV)		// el .mdr de antes se queda como estaba: avisarlo
			{
				Message.Format (T ("Microdrive %u: no cabe en .MDR, grabado en %s"), i + 1, m_MDRPath[i] + 4);
			}
			else
			{
				Message.Format (T ("Microdrive %u grabado en %s"), i + 1, m_MDRPath[i] + 4);
			}
		}
		else
		{
			Message.Format (T ("Error al grabar el microdrive %u"), i + 1);
		}
		ShowMessage (Message);
	}
}

void CKernel::EjectMicrodrives (void)
{
	SaveMicrodrives (TRUE);

	for (unsigned i = 0; i < MICRODRIVES; i++)
	{
		m_pSpectrum->GetInterface1 ()->GetDrive (i)->Eject ();
		m_MDRPath[i][0] = '\0';
	}

	if (m_nIF1Mode == 2)
	{
		m_pSpectrum->SetIF1Connected (FALSE);
	}

	ShowMessage (T ("Microdrives vacíos"));
}

// Cartucho del Interface 2 (.ROM de hasta 16 KB)
boolean CKernel::LoadCartridge (const char *pPath)
{
	static u8 Buffer[0x4000];

	unsigned nLen = strlen (pPath);
	if (nLen >= 4 && strcasecmp (pPath + nLen - 4, ".dck") == 0)
	{
		return LoadDock (pPath);
	}
	if (ModelHas (m_pSpectrum->GetModel (), MODEL_DOCK))
	{
		ShowMessage (T ("El TC2068 usa cartuchos .DCK"));
		return FALSE;
	}

	if (m_pSpectrum->GetTiming ()->CodeModel == CodeModelPlus3)
	{
		ShowMessage (T ("El +2A no admite cartuchos"));
		return FALSE;
	}

	int nSourceSize = SourceSize (pPath);
	if (nSourceSize < 0)
	{
		ShowMessage (T ("No se puede abrir el fichero"));
		return FALSE;
	}

	unsigned nSize = (unsigned) nSourceSize;
	boolean bOK =    nSize > 0 && nSize <= sizeof Buffer
		      && ReadSource (pPath, Buffer, nSize);

	if (!bOK || !m_pSpectrum->InsertCartridge (Buffer, nSize))
	{
		ShowMessage (T ("Cartucho no válido (máximo 16 KB)"));
		return FALSE;
	}
	m_bZX81 = FALSE;		// otro cartucho en lugar del ZX81
	m_ZX81Loader.Cancel (&m_Keyboard);

	const char *pName = pPath;
	for (const char *p = pPath; *p != '\0'; p++)
	{
		if (*p == '/')
		{
			pName = p + 1;
		}
	}
	strncpy (m_CartridgeName, pName, sizeof m_CartridgeName - 1);
	m_CartridgeName[sizeof m_CartridgeName - 1] = '\0';
	PokeSetGame (pPath, PokeGameCartridge);

	m_nNextFrameTime = 0;

	CString Message;
	Message.Format (T ("Cartucho: %s"), pName);
	ShowMessage (Message);

	return TRUE;
}

// Cartucho .DCK del TC2068/TS2068 (timexdock.h). Con otro modelo, se pasa al
// TC2068 si está su ROM. Se hace reset y arranca lo que traiga.
// Una pantalla .SCR, a la memoria de vídeo (ver CSpectrum::LoadScreen)
boolean CKernel::LoadScreen (const char *pPath)
{
	int nSourceSize = SourceSize (pPath);
	if (nSourceSize < 0)
	{
		ShowMessage (T ("No se puede abrir el fichero"));
		return FALSE;
	}
	unsigned nSize = (unsigned) nSourceSize;
	if (nSize > 12289 || !ReadSource (pPath, m_pWork, nSize))
	{
		ShowMessage (T ("No es una pantalla .SCR"));
		return FALSE;
	}
	if (IsZX81Active ())
	{
		ShowMessage (T ("Pantallas .SCR: no con el ZX81"));
		return FALSE;
	}

	boolean bError;
	const char *pWarning = m_pSpectrum->LoadScreen (m_pWork, nSize, &bError);
	if (pWarning != 0)
	{
		ShowMessage (T (pWarning));
		return !bError;
	}

	const char *pName = pPath;
	for (const char *p = pPath; *p != '\0'; p++)
	{
		if (*p == '/')
		{
			pName = p + 1;
		}
	}
	CString Message;
	Message.Format (T ("Pantalla: %s"), pName);
	ShowMessage (Message);
	return TRUE;
}

boolean CKernel::LoadDock (const char *pPath)
{
	int nSourceSize = SourceSize (pPath);
	if (nSourceSize < 0)
	{
		ShowMessage (T ("No se puede abrir el fichero"));
		return FALSE;
	}
	unsigned nSize = (unsigned) nSourceSize;
	if (nSize == 0 || nSize > DOCK_MAX_FILE || !ReadSource (pPath, m_pWork, nSize))
	{
		ShowMessage (T ("Cartucho .DCK no válido"));
		return FALSE;
	}

	if (!ModelHas (m_pSpectrum->GetModel (), MODEL_DOCK))
	{
		if (!m_pSpectrum->IsModelAvailable (ModelTC2068))
		{
			ShowMessage (T ("Los .DCK necesitan el TC2068: falta roms/ts2068.rom"));
			return FALSE;
		}
		SetModel (ModelTC2068);
		SyncSetting ("model");
	}

	const char *pError = m_pSpectrum->InsertDock (m_pWork, nSize);
	if (pError != 0)
	{
		ShowMessage (T (pError));
		return FALSE;
	}
	StopZX81 ();

	const char *pName = pPath;
	for (const char *p = pPath; *p != '\0'; p++)
	{
		if (*p == '/')
		{
			pName = p + 1;
		}
	}
	strncpy (m_CartridgeName, pName, sizeof m_CartridgeName - 1);
	m_CartridgeName[sizeof m_CartridgeName - 1] = '\0';
	PokeSetGame (pPath, PokeGameCartridge);
	m_nNextFrameTime = 0;

	CString Message;
	Message.Format (T ("Cartucho: %s"), pName);
	ShowMessage (Message);

	return TRUE;
}

boolean CKernel::LoadSnapshot (const char *pPath)
{
	if (m_pSAM != 0)
	{
		SaveSAMDisks ();	// (un .ssn puede cambiarlos; antes de leerlo, que usa m_pWork)
	}
	u8 *Buffer = m_pWork;

	int nSourceSize = SourceSize (pPath);
	if (nSourceSize < 0)
	{
		ShowMessage (T ("No se puede abrir el fichero"));
		return FALSE;
	}

	unsigned nSize = (unsigned) nSourceSize;
	boolean bOK =    nSize > 0 && nSize <= WORK_BUFFER_SIZE	// (un .ssn con memoria externa)
		      && ReadSource (pPath, Buffer, nSize);

	if (!bOK)
	{
		ShowMessage (T ("Snapshot no válido"));
		return FALSE;
	}

	if (!SnapshotMachine (pPath, Buffer, nSize))	// el .z81 pasa al ZX81 o al ZX80 (kernelzx81.cpp)
	{
		return FALSE;
	}

	const char *pError = m_pMachine->LoadState (Buffer, nSize, pPath);
	if (pError != 0)
	{
		pError = T (pError);
		ShowMessage (pError);
		return FALSE;
	}

	ApplySpeaker ();		// el snapshot puede haber cambiado de máquina
	SyncSetting ("ay48");		// un 48K con AY la pone (sin grabarla)
	SyncSetting ("turbosound");	// y uno con TurboSound (.SZX), el de su modelo
	SyncSetting ("tsfm");		// (y la FM)
	SyncSetting ("beta128");	// y uno de 48K/128K con el Beta 128 (.SZX)
	SyncSetting ("covox");		// y un Pentagon con Covox (.SZX)
	SyncSetting ("specdrum");	// y uno con SpecDrum o Soundrive (.SZX)
	SyncSetting ("soundrive");
	SyncSetting ("sdmode");
	SyncSetting ("aceram");		// (un .ace con más memoria la sube)
	SyncSetting ("samram");		// (y un .ssn trae la suya)
	SyncSetting ("samext");
	PokeSetGame (pPath, PokeGameSnapshot);
	m_nNextFrameTime = 0;

	const char *pName = pPath;
	for (const char *p = pPath; *p != '\0'; p++)
	{
		if (*p == '/')
		{
			pName = p + 1;
		}
	}

	CString Message;
	if (!MachineStateLoaded (&Message))	// lo propio de la máquina (kernelspectrum.cpp)
	{
		Message.Format ("%s (%s)", pName, m_pMachine->GetShortName ());
	}
	ShowMessage (Message);

	return TRUE;
}

// F8: graba el estado en SD:/snaps/<nombre>_NNN.z80, con el nombre de la cinta
// actual (o "snap" si no hay ninguna)
boolean CKernel::SaveSnapshot (int nFormat)
{
	if (!m_bSDMounted)
	{
		ShowMessage (T ("No hay tarjeta SD montada"));
		return FALSE;
	}

	if (nFormat < 0)
	{
		nFormat = MachineStateFormat (m_nSnapFormat);
		// el formato elegido pierde algo: se pregunta (kernelspectrum.cpp)
		if (MachineAskStateFormat ((unsigned) nFormat))
		{
			return TRUE;
		}
	}

	u8 *Buffer = m_pWork;	// SNAPSHOT_MAX_SIZE < WORK_BUFFER_SIZE
	const char *pWhyNot = m_pMachine->CanSaveState ();
	if (pWhyNot != 0)
	{
		ShowMessage (T (pWhyNot));
		return FALSE;
	}

	if ((unsigned) nFormat >= m_pMachine->GetStateFormats ())
	{
		nFormat = 0;
	}
	if (IsSAMActive ())
	{
		PrepareSAMState ();
	}
	unsigned nSize = m_pMachine->SaveState ((unsigned) nFormat, Buffer, WORK_BUFFER_SIZE);	// (el .256 de Spec256 no cabe en SNAPSHOT_MAX_SIZE)
	if (nSize == 0)
	{
		ShowMessage (T ("Error al crear el snapshot"));
		return FALSE;
	}

	char Base[32];
	unsigned n = 0;
	const char *pTapeName = m_Tape.IsInserted () ? m_Tape.GetName () : "";
	if (IsSAMActive () && m_SAMPath[0][0] != '\0')	// (el de su disquete)
	{
		const char *pSlash = strrchr (m_SAMPath[0], '/');
		pTapeName = pSlash != 0 ? pSlash + 1 : "";
	}
	for (const char *p = pTapeName; *p != '\0' && *p != '.' && n < sizeof Base - 1; p++)
	{
		char ch = *p;
		if (   (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z')
		    || (ch >= '0' && ch <= '9') || ch == '-' || ch == '_')
		{
			Base[n++] = ch;
		}
		else if (ch == ' ')
		{
			Base[n++] = '_';
		}
	}
	if (n == 0)
	{
		strcpy (Base, "snap");
		n = 4;
	}
	Base[n] = '\0';

	f_mkdir ("SD:/snaps");

	CString Path;
	FILINFO Info;
	unsigned nNumber = 1;
	do
	{
		Path.Format ("SD:/snaps/%s_%03u.%s", Base, nNumber++, m_pMachine->GetStateExt ((unsigned) nFormat));
	}
	while (f_stat (Path, &Info) == FR_OK && nNumber < 1000);

	FIL File;
	unsigned nWritten = 0;
	boolean bOK =    f_open (&File, Path, FA_WRITE | FA_CREATE_ALWAYS) == FR_OK
		      && f_write (&File, Buffer, nSize, &nWritten) == FR_OK
		      && nWritten == nSize;
	f_close (&File);

	if (!bOK)
	{
		ShowMessage (T ("Error al grabar el snapshot"));
		return FALSE;
	}

	CString Message;
	Message.Format (T ("Snapshot: %s"), (const char *) Path + 4);	// sin "SD:/"
	ShowMessage (Message);

	return TRUE;
}

// La pregunta de F8 con la ULAplus en uso
boolean CKernel::LoadTape (const char *pPath, boolean bUnit)
{
	int nSourceSize = SourceSize (pPath);
	if (nSourceSize < 0)
	{
		ShowMessage (T ("No se puede abrir el fichero"));
		return FALSE;
	}

	unsigned nSize = (unsigned) nSourceSize;
	if (nSize == 0 || nSize > TAPE_MAX_SIZE)
	{
		ShowMessage (T ("Tamaño de cinta no válido"));
		return FALSE;
	}

	u8 *pBuffer = new u8[nSize];
	if (pBuffer == 0)
	{
		ShowMessage (T ("Sin memoria"));
		return FALSE;
	}

	unsigned nRead = ReadSource (pPath, pBuffer, nSize) ? nSize : 0;
	FRESULT Result = nRead == nSize ? FR_OK : FR_DISK_ERR;

	// un .tap del Jupiter Ace (se parece al del Spectrum, pero sin el byte
	// de tipo) o un .tzx con sus bloques: al Ace
	if (Result == FR_OK && CJupiterAce::IsAceTape (pBuffer, nSize))
	{
		delete [] pBuffer;
		return LoadAceTape (pPath);
	}

	// nombre sin la ruta
	const char *pName = pPath;
	for (const char *p = pPath; *p != '\0'; p++)
	{
		if (*p == '/' || *p == ':')
		{
			pName = p + 1;
		}
	}

	size_t nNameLen = strlen (pName);
	boolean bTZX = nNameLen > 4 && strcasecmp (pName + nNameLen - 4, ".tzx") == 0;
	boolean bCSW = nNameLen > 4 && strcasecmp (pName + nNameLen - 4, ".csw") == 0;
	boolean bPZX = nNameLen > 4 && strcasecmp (pName + nNameLen - 4, ".pzx") == 0;

	boolean bOK = Result == FR_OK && nRead == nSize;
	if (bOK)
	{
		if (bPZX)
		{
			bOK = m_Tape.InsertPZX (pBuffer, nSize, pName);
		}
		else if (bTZX)
		{
			bOK = m_Tape.InsertTZX (pBuffer, nSize, pName);
		}
		else if (bCSW)
		{
			bOK = m_Tape.InsertCSW (pBuffer, nSize, pName);
			bTZX = TRUE;	// no es un .TAP: SAVE no debe añadir a ella
		}
		else
		{
			bOK = m_Tape.InsertTAP (pBuffer, nSize, pName);
		}
	}
	delete [] pBuffer;

	if (!bOK)
	{
		ShowMessage (bPZX ? T ("Fichero PZX no válido")
				  : bCSW ? T ("Fichero CSW no válido") : (bTZX ? T ("Fichero TZX no válido") : T ("Fichero TAP no válido")));
		return FALSE;
	}

	if (m_Tape.GetUnsupportedBlocks () > 0)
	{
		m_Logger.Write (FromKernel, LogWarning, "%s: %u unsupported TZX blocks",
				pName, m_Tape.GetUnsupportedBlocks ());
	}

	// una cinta del SAM Coupé pasa a él; una del Spectrum, con el SAM en marcha,
	// al Spectrum, salvo desde Unidades (el SAM también las lee)
	CTape::TOwner Owner = m_Tape.GetOwner ();
	if (Owner == CTape::OwnerSAM && !IsSAMActive ())
	{
		if (!StartSAM ())
		{
			m_Tape.Eject ();
			return FALSE;
		}
		SyncSetting ("model");
	}
	else if (Owner == CTape::OwnerSpectrum && IsSAMActive () && !bUnit)
	{
		StopRealZX81 ();
		SyncSetting ("model");
	}
	MachineTapeInserted ();
	if (!IsSAMActive ())
	{
		PokeSetGame (pPath, PokeGameTape);
	}

	strncpy (m_TapePath, pPath, sizeof m_TapePath - 1);
	m_TapePath[sizeof m_TapePath - 1] = '\0';
	// las cintas de "saves" admiten más grabaciones (si son del formato elegido)
	m_bSaveTape =    !bCSW && !bPZX && strncasecmp (pPath, "SD:/saves/", 10) == 0
		      && bTZX == m_bSaveTZX;

	CString Message;
	Message.Format (T ("Cinta: %s"), pName);
	ShowMessage (Message);

	if (!IsSAMActive ())
	{
		CheckTapeModel ();
	}

	return TRUE;
}

// Modelos y su número en el bloque 0x33 del TZX (información de hardware,
// tipo 0 = ordenadores)
static const struct { TModel Model; u8 nId; } TZXMachines[] =
{
	{Model48K,	0x01},		// en este orden se busca uno en el que funcione
	{Model128K,	0x03},
	{Model128KEs,	0x0E},		// 128K español
	{Model48KEs,	0x01},		// Spectrum+ español (para el TZX, un 48K)
	{ModelInves,	0x1E},		// Inves Spectrum+
	{ModelTC2048,	0x06},		// Timex TC2048
	{ModelTC2068,	0x07},		// Timex TS2068 (el TC2068 no tiene código propio)
	{ModelTS2068,	0x07},
	{ModelUK2086,	0x07},
	{ModelPentagon,	0x08},		// Pentagon 128
	{ModelPentagon512, 0x08},	// (el TZX no tiene código para el 512)
	{ModelPentagon1024, 0x08},
	{ModelScorpion,	0x14},		// ZS Scorpion 256
	{ModelPlus2,	0x04},
	{ModelPlus3,	0x05},		// +2A/+3
	{ModelPlus2A,	0x05},
	{ModelPlus3E,	0x05},
	{Model16K,	0x00},
};

// Si el TZX dice que no funciona en el modelo actual (bloque 0x33), se
// pregunta si se cambia a uno en el que sí funcione. No se cambia solo.
void CKernel::CheckTapeModel (void)
{
	TModel Current = m_pSpectrum->GetModel ();
	int nCurrent = -1;
	for (const auto &M : TZXMachines)
	{
		if (M.Model == Current)
		{
			nCurrent = m_Tape.GetHardwareInfo (0, M.nId);
			break;
		}
	}
	if (nCurrent != 3)
	{
		return;				// no dice nada, o funciona
	}

	// uno que la cinta diga que funciona; si no dice ninguno, el 48K
	TModel Suggested = Current;
	for (const auto &M : TZXMachines)
	{
		int nInfo = m_Tape.GetHardwareInfo (0, M.nId);
		if (M.Model != Current && nInfo >= 0 && nInfo <= 2)
		{
			Suggested = M.Model;
			break;
		}
	}
	if (Suggested == Current && Current != Model48K && m_Tape.GetHardwareInfo (0, 0x01) != 3)
	{
		Suggested = Model48K;
	}
	if (Suggested == Current)
	{
		ShowMessage (T ("Esta cinta no funciona en este modelo"));
		return;
	}

	m_SuggestedModel = Suggested;
	m_bModelChoice = TRUE;
	if (!m_Menu.IsOpen ())
	{
		memcpy (m_pFrozen, m_pMachine->GetScreenBuffer (), SCREEN_WIDTH * SCREEN_HEIGHT * sizeof (TPixel));
		OpenMenu ();
		m_Input.SetCaptured (TRUE);
	}
	CString Title, Change, Keep;
	Title.Format (T ("Esta cinta no va en el %s"), m_pMachine->GetName ());
	Change.Format (T ("Cambiar al %s"), MachineTiming[Suggested].pName);
	Keep.Format (T ("Seguir con el %s"), m_pMachine->GetName ());
	m_Menu.OpenChoice (Title);
	m_Menu.SetChoiceItem (0, Change);
	m_Menu.SetChoiceItem (1, Keep);
}

// Modelo del altavoz (ver CAudioMixer::TSpeaker). Automático, como en Fuse:
// el 16K y el 48K suenan por su altavoz interno; el 128K, el +2 y el +3, por
// el televisor. El ZX80 y el ZX81 no tienen altavoz: todo lo suyo (el
// zumbido de la sincronía, la carga, el SAVE) suena por el televisor; con el
// del 48K (paso alto de 750 Hz) el zumbido de 50 Hz se quedaba en chasquidos.
// El Jupiter Ace tiene el suyo dentro, como el 48K
void CKernel::ApplySpeaker (void)
{
	CAudioMixer::TSpeaker Speaker;
	if (strcmp (m_Speaker, "beeper") == 0)		Speaker = CAudioMixer::SpeakerBeeper;
	else if (strcmp (m_Speaker, "tv") == 0)		Speaker = CAudioMixer::SpeakerTV;
	else if (strcmp (m_Speaker, "off") == 0)	Speaker = CAudioMixer::SpeakerOff;
	else if ((m_pZX81Machine != 0 && m_pMachine == m_pZX81Machine) || IsSAMActive ())	// (el SAM, también)
	{
		Speaker = CAudioMixer::SpeakerTV;
	}
	else if (IsJupiterAceActive ())
	{
		Speaker = CAudioMixer::SpeakerBeeper;	// (el Ace lleva su altavoz, como el 48K)
	}
	else
	{
		TModel Model = m_pSpectrum->GetModel ();
		Speaker = Model == Model16K || IsSinclair48K (Model) ? CAudioMixer::SpeakerBeeper
								  : CAudioMixer::SpeakerTV;
	}
	m_pMachine->GetAudio ()->SetSpeaker (Speaker);
}

void CKernel::SetModel (TModel Model)
{
	StopZX81 ();			// cambiar de modelo vuelve al Spectrum
	StopRealZX81 ();
	EsxFolderToImage (TRUE);
	m_pSpectrum->SetModel (Model);
	ApplySpeaker ();
	m_nNextFrameTime = 0;

	CString Message;
	Message.Format (T ("Modelo: %s"), m_pMachine->GetName ());
	ShowMessage (Message);
}

// En los menús, los cursores y RePág/AvPág se repiten si se mantienen pulsados:
// la primera vez a los 400 ms y luego cada 60 ms. Vale para el teclado USB y
// para el teclado GPIO (CAPS SHIFT + 5/6/7/8).
#define REPEAT_DELAY_US		400000
#define REPEAT_RATE_US		60000

void CKernel::UpdateKeyRepeat (void)
{
	if (!m_Menu.IsOpen ())
	{
		m_nRepeatKey = 0;
		return;
	}

	u8 nHeld = m_Input.GetHeldNavKey ();

	// teclado GPIO (en el menú las teclas van capturadas): CAPS SHIFT + 5..8
	if (nHeld == 0 && m_bGPIOKeyboard && (m_PrevGPIOMatrix[0] & 0x01))
	{
		if (m_PrevGPIOMatrix[4] & 0x10)		nHeld = HID_KEY_DOWN;	// 6
		else if (m_PrevGPIOMatrix[4] & 0x08)	nHeld = HID_KEY_UP;	// 7
		else if (m_PrevGPIOMatrix[4] & 0x04)	nHeld = HID_KEY_RIGHT;	// 8
		else if (m_PrevGPIOMatrix[3] & 0x10)	nHeld = HID_KEY_LEFT;	// 5
	}

	u64 nNow = CTimer::GetClockTicks64 ();
	if (nHeld == 0)
	{
		m_nRepeatKey = 0;
		return;
	}

	if (nHeld != m_nRepeatKey)
	{
		// recién pulsada: la primera pulsación ya llegó como evento normal
		m_nRepeatKey = nHeld;
		m_nRepeatNext = nNow + REPEAT_DELAY_US;
		return;
	}

	// si el bucle va lento (por ejemplo, al dibujar), se recuperan las
	// repeticiones atrasadas, hasta 8 de golpe, para que el ritmo no dependa de él
	for (unsigned n = 0; n < 8 && nNow >= m_nRepeatNext; n++)
	{
		TKeyEvent Event;
		Event.nKey = nHeld;
		Event.nModifiers = 0;
		HandleKeyEvent (Event);
		m_nRepeatNext += REPEAT_RATE_US;
	}
	if (nNow >= m_nRepeatNext)
	{
		m_nRepeatNext = nNow + REPEAT_RATE_US;
	}
}

// F12, Alt+R y el pulsador de reset
void CKernel::ResetMachine (void)
{
	m_ZX81Loader.Cancel (&m_Keyboard);	// una carga de .P a medias se abandona
	EsxFolderToImage (TRUE);		// esxDOS: lo nuevo de la carpeta, antes de arrancar
	m_pMachine->Reset ();
	ShowMessage (T ("Reset"));
}

// Pulsador de reset (resetbtn=1, de fábrica): del GPIO a GND, con la resistencia
// interna. En el GPIO10 (pin 19), libre sin teclado por GPIO o con el del
// 48K/128; con el teclado del +2A/+3, que los ocupa todos, en el GPIO14 (pin
// 8), el TX del puerto serie: entonces el registro no sale por él. Si el
// GPIO14 es de la salida MIDI (midi=gpio14), no hay pulsador. 0 = sin pulsador
unsigned CKernel::ResetButtonPin (void)
{
	if (m_Options.GetAppOptionDecimal ("resetbtn", 1) == 0)
	{
		return 0;
	}
	const char *pKbd = m_Options.GetAppOptionString ("gpiokbd", HasGPIO26Pins () ? "0" : "48");
	boolean bPlus3 =    strcasecmp (pKbd, "plus3") == 0 || strcasecmp (pKbd, "plus2a") == 0
			 || strcasecmp (pKbd, "+3") == 0 || strcasecmp (pKbd, "+2a") == 0;
	if (!bPlus3)
	{
		return 10;
	}
	// (gana al registro por el puerto serie, que el cmdline.txt de fábrica
	// pide con logdev=ttyS1: quien lo quiera, resetbtn=0)
	if (GetMIDIOutOption (m_Options.GetAppOptionString ("midi", "0")) == MIDIOutGPIO14)
	{
		return 0;
	}
	return 14;
}

void CKernel::StartResetButton (void)
{
	unsigned nPin = ResetButtonPin ();
	if (nPin == 0)
	{
		if (   m_Options.GetAppOptionDecimal ("resetbtn", 1) != 0
		    && m_bGPIOKeyboard && m_GPIOKeyboard.GetType () == GPIOKeyboardPlus3)
		{
			m_Logger.Write (FromKernel, LogWarning, "Reset button: GPIO14 is used by MIDI");
			ShowMessage (T ("Pulsador de reset: el GPIO14 ya se usa"));
		}
		return;
	}
	// (si earpin= lo pide a mano, el casete no se pone: StartEarInput)
	m_pResetButton = new CGPIOPin (nPin, GPIOModeInputPullUp);
	m_Logger.Write (FromKernel, LogNotice, "Reset button on GPIO%u", nPin);
}

void CKernel::HandleKeyEvent (const TKeyEvent &rEvent)
{
	if (m_Menu.IsOpen ())
	{
		// (la cuenta atrás del modo HDMI y las pantallas de recuperación
		// van antes que el menú)
		TMenuResult Result = HDMIKeyEvent (rEvent) || HzTestKeyEvent (rEvent)
				     ? MenuResultNone : m_Menu.HandleKey (rEvent);
		if (PadTestMenuResult (Result))
		{
			// página 5: «Probar mandos»
		}
		else if (PadEditMenuResult (Result))
		{
			// página 5: la pantalla de botones del mando (antes que nada: usa
			// listas y la línea de texto, como otras pantallas)
		}
		else if (PokeMenuResult (Result))
		{
			// pokes (Alt+C, Alt+O, P en la ayuda): su lista y sus líneas de texto
		}
		else if (AutorunMenuResult (Result))
		{
			// «Cargar al arrancar»: quitarlo
		}
		else if (FileMenuResult (Result))
		{
			// F2 en el navegador: renombrar, borrar, carpeta nueva
		}
		else if (TapeMenuResult (Result))
		{
			// F2 en el navegador de la cinta: copiar, mover, borrar bloques
		}
		else if (SnapMenuResult (Result))
		{
			// F8 con la ULAplus en uso: ¿en SZX?
		}
		else if (WiFiMenuResult (Result))
		{
			// página 7: Red WiFi, País WiFi y sus pantallas (listas y
			// líneas de texto)
		}
		else if (Result == MenuResultOpenSystem)
		{
			UpdateSystemLines (TRUE);		// S en la ayuda
		}
		else if (Result == MenuResultFileSelected)
		{
			int nUnit = m_Menu.TakeUnitTarget ();
			if (nUnit >= 0 && GetFileKind (m_Menu.GetSelectedPath ()) == FileZip)
			{
				OpenZip (m_Menu.GetSelectedPath (), 0, nUnit);	// de dentro, los de la unidad
				if (!m_bZipChoice && !m_bZipOverwriteChoice)
				{
					m_nZipUnit = -1;
					m_Menu.OpenUnits ();	// montado, o no se pudo: a las unidades
				}
			}
			else if (nUnit >= 0)
			{
				MountUnit ((unsigned) nUnit, m_Menu.GetSelectedPath ());
				UpdateUnitLines ();
				m_Menu.OpenUnits ();		// vuelta a la pantalla de unidades
			}
			else
			{
				LoadAnyFile (m_Menu.GetSelectedPath ());
			}
		}
		else if (Result == MenuResultTapeInvert)
		{
			m_Tape.SetInverted (!m_Tape.IsInverted ());
			ShowMessage (m_Tape.IsInverted () ? T ("Cinta: polaridad invertida") : T ("Cinta: polaridad normal"));
		}
		else if (Result == MenuResultTapeSeek)
		{
			// la cinta se queda parada al principio del bloque elegido; la
			// carga instantánea lee desde ahí y en rápida o real arranca sola
			// cuando el programa la lee
			unsigned nBlock = m_Menu.GetSelectedTapeBlock ();
			m_Tape.SeekBlock (nBlock);
			MachineTapeInserted ();
			CString Message;
			Message.Format (T ("Cinta en el bloque %u"), nBlock + 1);
			ShowMessage (Message);
		}
		else if (Result == MenuResultUnitEject)
		{
			EjectUnit (m_Menu.GetSelectedUnit ());
			UpdateUnitLines ();
		}
		else if (Result == MenuResultZXDBSearch)
		{
			ZXDBAsk ();
		}
		else if ((Result == MenuResultInput || Result == MenuResultInputCancel) && m_bZXDBInput)
		{
			m_bZXDBInput = FALSE;
			if (Result == MenuResultInput && m_Menu.GetInput ()[0] != '\0')
			{
				ZXDBSearchTitle (m_Menu.GetInput ());
			}
			else
			{
				m_Menu.OpenBrowser ();		// ESC (o nada escrito): al navegador
			}
		}
		else if ((Result == MenuResultChoice || Result == MenuResultChoiceCancel) && m_bZXDBChoice)
		{
			m_bZXDBChoice = FALSE;
			if (Result == MenuResultChoice)
			{
				ZXDBChoose (m_Menu.GetChoice ());
			}
			else
			{
				ZXDBAsk ();			// ESC: otra búsqueda
			}
		}
		else if (Result == MenuResultInput)
		{
			// Alt+V: las teclas escritas se pulsan a la vez al volver al Spectrum
			const char *pKeys = m_Menu.GetInput ();
			if (m_Keyboard.HoldKeys (pKeys, MULTIKEY_FRAMES) != 0)
			{
				CString Message;
				Message.Format (T ("Pulsando a la vez: %s"), pKeys);
				ShowMessage (Message);
			}
			else
			{
				ShowMessage (T ("No hay teclas que pulsar"));
			}
		}
		else if ((Result == MenuResultChoice || Result == MenuResultChoiceCancel) && m_bModelList)
		{
			m_bModelList = FALSE;
			boolean bEdit = m_Menu.TakeModelEdit ();	// ESPACIO: y sus opciones
			boolean bChosen = FALSE;
			if (   Result == MenuResultChoice && m_Menu.GetChoice () >= ModelCount
			    && m_Menu.GetChoice () < ModelCount + OtherModelCount)
			{
				m_Menu.Close ();
				if (StartOtherModel ((TOtherModel) (m_Menu.GetChoice () - ModelCount)))
				{
					SyncSetting ("model");
					bChosen = TRUE;
				}
			}
			else if (Result == MenuResultChoice && m_Menu.GetChoice () < ModelCount)
			{
				TModel Model = ModelList[m_Menu.GetChoice ()].Model;
				m_Menu.Close ();
				if (!m_pSpectrum->IsModelAvailable (Model))
				{
					ShowMessage (T ("Falta la ROM de ese modelo (mira el README)"));
				}
				else
				{
					if (Model != m_pSpectrum->GetModel () || IsZX81Active () || !IsSpectrumActive ())
					{
						SetModel (Model);
						SyncSetting ("model");
					}
					bChosen = TRUE;
				}
			}

			// ESPACIO en F7: el modelo elegido y, ya puesto, sus opciones en la
			// configuración (ESC vuelve a «Máquina»; F1 o ESC, al Spectrum)
			if (bEdit && bChosen)
			{
				OpenModelOptionsScreen ();
			}
		}
		else if ((Result == MenuResultChoice || Result == MenuResultChoiceCancel) && m_bZipChoice)
		{
			m_bZipChoice = FALSE;
			if (Result == MenuResultChoice && m_Menu.GetChoice () < m_nZipChoices)
			{
				if (m_nZipUnit < 0)
				{
					m_Menu.Close ();
				}
				LoadZipEntry (m_ZipChoice[m_Menu.GetChoice ()]);
			}
			else if (m_nZipUnit >= 0)
			{
				m_nZipUnit = -1;
				m_Menu.OpenUnits ();		// ESC: vuelta a las unidades
			}
		}
		else if ((Result == MenuResultChoice || Result == MenuResultChoiceCancel) && m_bZipOverwriteChoice)
		{
			m_bZipOverwriteChoice = FALSE;
			if (Result == MenuResultChoice)
			{
				if (m_nZipUnit < 0)
				{
					m_Menu.Close ();
				}
				ExtractZipToTmp (m_nZipPending, m_Menu.GetChoice () == 1);
			}
			else if (m_nZipUnit >= 0)
			{
				m_nZipUnit = -1;
				m_Menu.OpenUnits ();
			}
		}
		else if ((Result == MenuResultChoice || Result == MenuResultChoiceCancel) && m_bDiskChoice)
		{
			m_bDiskChoice = FALSE;
			if (Result == MenuResultChoice)
			{
				m_bNewDisk720 = m_Menu.GetChoice () == 1;
				m_Menu.Close ();
				InsertDisk (0);
				m_bNewDisk720 = FALSE;
			}
		}
		else if ((Result == MenuResultChoice || Result == MenuResultChoiceCancel) && m_bModelChoice)
		{
			// la cinta no funciona en este modelo (bloque 0x33 del TZX)
			m_bModelChoice = FALSE;
			if (Result == MenuResultChoice && m_Menu.GetChoice () == 0)
			{
				m_Menu.Close ();
				SetModel (m_SuggestedModel);
			}
		}
		else if (UpdateMenuResult (Result))
		{
			// página 10 (actualización) y sus preguntas
		}
		else if ((Result == MenuResultChoice || Result == MenuResultChoiceCancel) && m_bConfigRebootChoice)
		{
			m_bConfigRebootChoice = FALSE;
			if (Result == MenuResultChoice && m_Menu.GetChoice () == 0)
			{
				RebootPi (FALSE);		// (ya está todo guardado)
			}
			else if (Result == MenuResultChoice && m_Menu.GetChoice () == 2 && m_bJackChoice)
			{
				m_Settings.SetValue ("sounddev", "sndpwm");	// (en cmdline.txt)
				SaveSettings ();
				RebootPi (FALSE);
			}
			else
			{
				m_Menu.OpenSettings ();
			}
		}
		else if (Result == MenuResultChoice && m_bRebootChoice)
		{
			m_bRebootChoice = FALSE;
			unsigned nChoice = m_Menu.GetChoice ();
			if (nChoice == 0)			// no: vuelta a la configuración
			{
				m_Menu.OpenSettings ();
			}
			else
			{
				RebootPi (m_Settings.IsDirty () && nChoice == 1);
			}
		}
		else if (Result == MenuResultChoiceCancel && m_bRebootChoice)
		{
			m_bRebootChoice = FALSE;
			m_Menu.OpenSettings ();
		}
		else if (Result == MenuResultChoice)
		{
			m_Tape.Select (m_Menu.GetChoice ());	// bloque 0x28: sigue la carga
			MachineTapePlay ();
		}
		else if (Result == MenuResultChoiceCancel)
		{
			m_Tape.CancelSelect ();
			MachineTapePlay ();
		}
		else if (Result == MenuResultReboot)
		{
			// confirmación (y aviso si hay cambios sin guardar)
			m_bRebootChoice = TRUE;
			if (m_Settings.IsDirty ())
			{
				m_Menu.OpenChoice (T ("¿Reiniciar? Hay cambios sin guardar"));
				m_Menu.SetChoiceItem (0, T ("No, volver a la configuración"));
				m_Menu.SetChoiceItem (1, T ("Guardar los cambios y reiniciar"));
				m_Menu.SetChoiceItem (2, T ("Reiniciar sin guardar"));
			}
			else
			{
				m_Menu.OpenChoice (T ("¿Reiniciar la Raspberry Pi?"));
				m_Menu.SetChoiceItem (0, T ("No, volver a la configuración"));
				m_Menu.SetChoiceItem (1, T ("Sí, reiniciar"));
			}
		}
		else if (Result == MenuResultOpenUnits)
		{
			// desde la ayuda (U): sin esto se veían las unidades como estaban
			// la última vez que se abrió la pantalla con Alt+U
			OpenUnitsScreen ();
		}
		else if (Result == MenuResultOpenSettings)
		{
			// sin cambios pendientes, se vuelve a leer cmdline.txt (puede
			// haberse cambiado desde la web)
			if (!m_Settings.IsDirty ())
			{
				LoadSettings ();
			}
			WiFiRows ();
			UpdateModelAvailable ();		// el selector de "Modelo"
			m_Menu.OpenSettings ();
		}
		else if (Result == MenuResultSetting)
		{
			ApplySetting (m_Menu.GetChangedSetting ());
		}
		else if (Result == MenuResultSaveSettings)
		{
			SaveSettings ();
			if (m_bConfigTxtSaved)
			{
				// lo de config.txt (el escalado), al reiniciar: se pregunta
				m_bConfigTxtSaved = FALSE;
				m_bConfigRebootChoice = TRUE;
				m_Menu.OpenChoice (  m_bVideoSaved ? T ("Salida de vídeo guardada en config.txt")
						   : m_bHDMISaved ? T ("Modo HDMI guardado en config.txt")
						   : T ("Escalado guardado en config.txt"));
				m_Menu.SetChoiceNote (T ("Se aplica al reiniciar la Pi"));
				m_Menu.SetChoiceItem (0, T ("Reiniciar ahora"));
				m_Menu.SetChoiceItem (1, T ("Más tarde"));
				// al compuesto: el sonido por el mismo jack, si se quiere
				int nSound = m_Settings.Find ("sounddev");
				m_bJackChoice =    m_bVideoSaved && strcmp (m_ConfigVideo, "hdmi") != 0
						&& nSound >= 0 && strcmp (m_Settings.GetValue (nSound), "sndpwm") != 0;
				if (m_bJackChoice)
				{
					m_Menu.SetChoiceItem (2, T ("Sonido por el jack y reiniciar"));
				}
			}
		}

		if (!m_Menu.IsOpen ())
		{
			m_nPokeStage = 0;		// ninguna pantalla de pokes a medias
			m_nFileStage = 0;		// ni de F2
			m_nTapeStage = 0;		// ni de F2 en la cinta
			m_nSnapStage = 0;		// ni de F8
			MenuClosed ();
			m_Input.SetCaptured (FALSE);
			m_Keyboard.ReleaseAll ();
			m_nNextFrameTime = 0;
		}
		return;
	}

	boolean bAlt = (rEvent.nModifiers & (HID_MOD_LALT | HID_MOD_RALT)) != 0;

	// En el SAM, Windows + F1-F10 son sus F1-F9 y F0 (CSAMKeyboard::SetPCKeys)
	if (   IsSAMActive () && !bAlt && (rEvent.nModifiers & (HID_MOD_LGUI | HID_MOD_RGUI))
	    && rEvent.nKey >= HID_KEY_F1 && rEvent.nKey <= HID_KEY_F1 + 9)
	{
		return;
	}

	const TKeyBinding *pBinding = 0;
	for (unsigned i = 0; i < sizeof KeyBindings / sizeof KeyBindings[0]; i++)
	{
		if (   KeyBindings[i].nKey == rEvent.nKey && KeyBindings[i].bAlt == bAlt
		    && KeyBindings[i].Action != ActionListOnly)
		{
			pBinding = &KeyBindings[i];
			break;
		}
	}

	if (pBinding == 0)
	{
		return;
	}

	CString Message;

	// F5 y Alt+F5: NMI y navegador de ficheros; f5=files los intercambia
	TAction Action = pBinding->Action;

	// Mayúsculas+F4, como Alt+F4: los cursores (en el teclado GPIO, modo
	// extendido + SYMBOL SHIFT + 4)
	if (   Action == ActionJoystick && rEvent.nKey == HID_KEY_F1 + 3
	    && (rEvent.nModifiers & (HID_MOD_LSHIFT | HID_MOD_RSHIFT)))
	{
		Action = ActionCursors;
	}
	if (rEvent.nKey == HID_KEY_F1 + 4)
	{
		Action = (bAlt != m_bF5Files || !IsSpectrumActive ()) ? ActionFiles : ActionNMI;
	}

	// el modo kiosco: solo reset (que vuelve a cargar el autorun), pausa y
	// volumen
	if (m_bKiosk)
	{
		if (Action == ActionReset)
		{
			KioskReset ();
			return;
		}
		if (   Action != ActionPause && Action != ActionVolumeUp && Action != ActionVolumeDown
		    && Action != ActionMute)
		{
			return;
		}
	}

	// F11 con el ZX81 o el ZX80: arrancar el papel de la impresora
	if (Action == ActionEjectCartridge && IsRealZX81Active ())
	{
		TearPrinterPaper ();
		return;
	}

	// F11 con el SAM Coupé: su botón BREAK
	if (Action == ActionEjectCartridge && IsSAMActive ())
	{
		SendNMI ();
		return;
	}

	// F2 y F3 con el Jupiter Ace: su cinta
	if (IsJupiterAceActive () && (Action == ActionTapePlayStop || Action == ActionTapeRewind))
	{
		AceTapeKey (Action == ActionTapeRewind);
		return;
	}

	// F2 con el ZX81 o el ZX80: su cinta arranca sola con LOAD
	if (Action == ActionTapePlayStop && IsRealZX81Active ())
	{
		ShowMessage (T ("La cinta arranca sola con LOAD"));
		return;
	}

	// Con otra máquina (el ZX81), lo que solo es del Spectrum se avisa
	switch (Action)
	{
	case ActionNMI:
	case ActionPokes:
	case ActionPokeManual:
	case ActionSpectranet:
	case ActionDivMMC:
	case ActionLEC:
	case ActionBlankMicrodrive:
	case ActionEjectMicrodrives:
	case ActionRecord:
	case ActionRecordEar:
	case ActionEjectCartridge:
	case ActionIssue:
	case ActionAYStereo:
		if (!SpectrumOnly ())
		{
			return;
		}
		break;

	case ActionTapePlayStop:			// (el SAM Coupé también lleva cintas
	case ActionTapeRewind:				//  y disquetes)
	case ActionBlankDisk:
	case ActionEjectDisks:
	case ActionUnits:
		if (!IsSAMActive () && !SpectrumOnly ())
		{
			return;
		}
		break;

	default:
		break;
	}

	switch (Action)
	{
	case ActionListOnly:
		break;

	case ActionHelp:
		memcpy (m_pFrozen, m_pMachine->GetScreenBuffer (), SCREEN_WIDTH * SCREEN_HEIGHT * sizeof (TPixel));
		UpdateStatusLines ();
		OpenMenu ();
		m_Menu.OpenHelp ();
		m_Input.SetCaptured (TRUE);
		break;

	case ActionSettings:
		// Alt+F1: la configuración directamente; ESC vuelve al Spectrum
		// (ESPACIO en F7: OpenModelOptionsScreen)
		memcpy (m_pFrozen, m_pMachine->GetScreenBuffer (), SCREEN_WIDTH * SCREEN_HEIGHT * sizeof (TPixel));
		UpdateStatusLines ();
		OpenMenu ();
		if (!m_Settings.IsDirty ())
		{
			LoadSettings ();		// cmdline.txt puede haber cambiado desde la web
		}
		WiFiRows ();
		m_Menu.OpenSettings ();
		m_Menu.SetSettingsFromShortcut (TRUE);
		m_Input.SetCaptured (TRUE);
		break;

	case ActionKeyHelp:
		memcpy (m_pFrozen, m_pMachine->GetScreenBuffer (), SCREEN_WIDTH * SCREEN_HEIGHT * sizeof (TPixel));
		OpenMenu ();
		// (con la ROM del 2068: sin ella, los periféricos del Spectrum)
		m_Menu.OpenKeyHelp (IsZX81Active (),
				    ModelHas (m_pSpectrum->GetModel (), MODEL_DOCK) && !m_pSpectrum->ArePeripheralsAllowed (),
				    IsRealZX81Active ());
		m_Input.SetCaptured (TRUE);
		break;

	case ActionTapePlayStop:
		if (!m_Tape.IsInserted ())
		{
			ShowMessage (T ("No hay cinta"));
		}
		else if (m_Tape.IsPlaying ())
		{
			MachineTapeStop ();
			ShowMessage (T ("Cinta parada"));
		}
		else
		{
			MachineTapePlay ();
			ShowMessage (m_Tape.IsPlaying () ? T ("Cinta en marcha") : T ("Fin de la cinta"));
		}
		break;

	case ActionTapeRewind:		// F3: navegador de bloques (Inicio = rebobinar)
		if (!m_Tape.IsInserted ())
		{
			ShowMessage (T ("No hay ninguna cinta puesta"));
			break;
		}
		if (!m_Menu.IsOpen ())
		{
			memcpy (m_pFrozen, m_pMachine->GetScreenBuffer (), SCREEN_WIDTH * SCREEN_HEIGHT * sizeof (TPixel));
			OpenMenu ();
			m_Input.SetCaptured (TRUE);
		}
		TapeUpdateClip ();		// lo marcado: de esta cinta o de otra
		m_Menu.OpenTape (&m_Tape);
		break;

	case ActionJoystick:
		NextJoystick (0);
		break;

	case ActionJoystick2:			// Select en un mando del jugador 2
		NextJoystick (1);
		break;

	case ActionCursors:
		NextCursorMode ();
		break;

	case ActionFiles:
		// el navegador de ficheros directamente, como F1 y ENTER
		memcpy (m_pFrozen, m_pMachine->GetScreenBuffer (), SCREEN_WIDTH * SCREEN_HEIGHT * sizeof (TPixel));
		UpdateStatusLines ();
		OpenMenu ();
		m_Menu.OpenBrowser ();
		m_Input.SetCaptured (TRUE);
		break;

	case ActionNMI:
		SendNMI ();
		break;

	case ActionTapeMode:
		m_pSpectrum->SetTapeMode ((TTapeMode) ((m_pSpectrum->GetTapeMode () + 1) % TapeModeCount));
		if (!IsSpectrumActive () && !IsSAMActive () && m_pSpectrum->GetTapeMode () == TapeModeFast)
		{
			// (el ZX81 y el ZX80: instantánea o real)
			m_pSpectrum->SetTapeMode (TapeModeNormal);
		}
		Message.Format (T ("Carga: %s"), T (TapeModeNames[m_pSpectrum->GetTapeMode ()]));
		ShowMessage (Message);
		SyncSetting ("tape");
		ApplyTapeMode ();
		if (m_pZX81Machine != 0)
		{
			m_pZX81Machine->SetRealLoad (m_pSpectrum->GetTapeMode () == TapeModeNormal);
		}
		break;

	case ActionModel:
		// F7: lista de modelos, con el actual marcado; los que no tienen ROM
		// salen con un aviso y no se pueden elegir
		if (!m_Menu.IsOpen ())
		{
			memcpy (m_pFrozen, m_pMachine->GetScreenBuffer (), SCREEN_WIDTH * SCREEN_HEIGHT * sizeof (TPixel));
			OpenMenu ();
			m_Input.SetCaptured (TRUE);
		}
		m_bModelList = TRUE;
		UpdateModelAvailable ();
		{
			TOtherModel Other = ActiveOtherModel ();
			unsigned nCurrent = Other < OtherModelCount ? ModelCount + Other : ModelRow[m_pSpectrum->GetModel ()];
			m_Menu.OpenModelChoice (T ("Elige el modelo"), nCurrent);
		}
		break;

	case ActionModelNext:
	{
		unsigned nIndex = 0;
		while (nIndex < ModelCount && ModelList[nIndex].Model != m_pSpectrum->GetModel ())
		{
			nIndex++;
		}
		// siguiente modelo con ROM (los que no tienen se saltan)
		do
		{
			nIndex = (nIndex + 1) % ModelCount;
		}
		while (!m_pSpectrum->IsModelAvailable (ModelList[nIndex].Model));
		SetModel (ModelList[nIndex].Model);
	}
		SyncSetting ("model");
		break;

	case ActionReset:
		ResetMachine ();
		break;

	case ActionPokes:
		PokeOpen ();
		break;

	case ActionPokeManual:
		PokeOpenManual (FALSE);
		break;

	case ActionPause:
		m_bPaused = !m_bPaused;
		m_nNextFrameTime = 0;
		if (m_bPaused && m_Network.GetWebDebug () && !DebugFrameOpen ())
		{
			DebugPauseAfterInterrupt ();	// (con el depurador: como «Pausa» en la web)
		}
		break;

	case ActionSaveSnapshot:
		SaveSnapshot ();
		break;

	case ActionSpeed:
	{
		unsigned nIndex = 0;
		while (nIndex < sizeof Speeds / sizeof Speeds[0] && Speeds[nIndex] != m_nSpeed)
		{
			nIndex++;
		}
		m_nSpeed = Speeds[(nIndex + 1) % (sizeof Speeds / sizeof Speeds[0])];
		m_nNextFrameTime = 0;
		Message.Format (T ("Velocidad: x%u%s"), m_nSpeed, m_nSpeed > 1 ? T (" (sin sonido)") : "");
		ShowMessage (Message);
		SyncSetting ("speed");
		break;
	}

	case ActionSpectranet:
		ToggleSpectranet ();
		break;

	case ActionDivMMC:
		ToggleDivMMC ();
		break;

	case ActionLEC:
		ToggleLEC ();
		break;

	case ActionBlankMicrodrive:
		InsertMicrodrive (0);
		break;

	case ActionEjectMicrodrives:
		EjectMicrodrives ();
		break;

	case ActionRecord:
		ToggleRecording (FALSE);
		break;

	case ActionRecordEar:
		ToggleRecording (TRUE);
		break;

	case ActionKeyDebug:
		m_bKeyDebug = !m_bKeyDebug;
		break;

	case ActionMultiKey:
		// Alt+V: se escriben las teclas y se pulsan todas a la vez (trucos como
		// VICTOR en Profanation, con teclados que no registran tantas juntas)
		if (!m_Menu.IsOpen ())
		{
			memcpy (m_pFrozen, m_pMachine->GetScreenBuffer (), SCREEN_WIDTH * SCREEN_HEIGHT * sizeof (TPixel));
			OpenMenu ();
			m_Input.SetCaptured (TRUE);
		}
		m_Menu.OpenInput (T ("Pulsar teclas simultáneas"),
				  T ("Teclas que se pulsan a la vez (1,5 s):"),
				  T ("letras, números y espacio. Ej.: VICTOR"));
		break;

	case ActionBlankDisk:
		// Pentagon: disco de TR-DOS de 80 pistas y dos caras; el SAM, de 800K
		if (UseBetaDisks () || IsSAMActive ())
		{
			InsertDisk (0);
			break;
		}
		// disco nuevo: se pregunta el formato (3" de siempre o 3,5" de 720K)
		if (!m_Menu.IsOpen ())
		{
			memcpy (m_pFrozen, m_pMachine->GetScreenBuffer (), SCREEN_WIDTH * SCREEN_HEIGHT * sizeof (TPixel));
			OpenMenu ();
			m_Input.SetCaptured (TRUE);
		}
		m_bDiskChoice = TRUE;
		m_Menu.OpenChoice (T ("Disquete nuevo del +3"));
		m_Menu.SetChoiceItem (0, T ("180K (3\", una cara, 40 pistas)"));
		m_Menu.SetChoiceItem (1, T ("720K (3,5\", dos caras, 80 pistas)"));
		break;

	case ActionEjectDisks:
		EjectDisks ();
		break;

	case ActionBorder:
		m_BorderSize = (TBorderSize) ((m_BorderSize + 1) % BorderSizeCount);
		SetVideoMode (m_BorderSize, m_bScanlines);
		Message.Format (T ("Borde: %s"), T (CVideo::GetBorderName (m_BorderSize)));
		ShowMessage (Message);
		SyncSetting ("border");
		break;

	case ActionScanlines:
		m_bScanlines = !m_bScanlines;
		SetVideoMode (m_BorderSize, m_bScanlines);
		if (m_bScanlines && !m_Video.GetScanlines ())
		{
			m_bScanlines = FALSE;
			ShowMessage (T ("Scanlines: pantalla demasiado pequeña"));
		}
		else
		{
			ShowMessage (m_bScanlines ? T ("Scanlines: sí") : T ("Scanlines: no"));
		}
		SyncSetting ("scanlines");
		break;

	case ActionUnits:
		{
			boolean bFromShortcut = !m_Menu.IsOpen ();	// Alt+U con el Spectrum en marcha
			OpenUnitsScreen ();
			m_Menu.SetUnitsFromShortcut (bFromShortcut);
		}
		break;

	case ActionEjectCartridge:
		if (m_pSpectrum->IsCartridgeInserted ())
		{
			boolean bZX81 = IsZX81Active ();
			StopZX81 ();
			m_pSpectrum->EjectCartridge ();
			m_CartridgeName[0] = '\0';
			ShowMessage (T ("Cartucho retirado"));
			if (bZX81)
			{
				SyncSetting ("model");		// se sale del ZX81: el 128K
			}
		}
		else
		{
			ShowMessage (T ("No hay cartucho"));
		}
		break;

	case ActionIssue:
		m_pSpectrum->SetIssue2 (!m_pSpectrum->IsIssue2 ());
		ShowMessage (m_pSpectrum->IsIssue2 () ? T ("Teclado Issue 2") : T ("Teclado Issue 3"));
		SyncSetting ("issue");
		break;

	case ActionAYStereo:
	{
		CAY8912 *pAY = m_pSpectrum->GetAY ();
		pAY->SetStereoMode ((TAYStereoMode) ((pAY->GetStereoMode () + 1) % AYStereoModeCount));
		Message.Format (T ("Sonido AY: %s%s"), AYStereoNames[pAY->GetStereoMode ()],
				m_bMonoAudio ? T (" (salida mono)") : "");
		ShowMessage (Message);
		SyncSetting ("aystereo");
		break;
	}

	case ActionVolumeUp:
	case ActionVolumeDown:
		if (!m_bMute)			// con silencio, la primera pulsación solo lo quita
		{
			int nVolume = (int) m_nVolume + (Action == ActionVolumeUp ? VOLUME_STEP : -VOLUME_STEP);
			SetVolume (nVolume < 0 ? 0 : nVolume);
		}
		m_bMute = FALSE;
		Message.Format (T ("Volumen: %u %%"), m_nVolume);
		ShowMessage (Message);
		SyncSetting ("volume");
		break;

	case ActionMute:
		m_bMute = !m_bMute;		// (no se guarda)
		if (m_bMute)
		{
			ShowMessage (T ("Sonido: silencio (Alt+0 lo quita)"));
		}
		else
		{
			Message.Format (T ("Volumen: %u %%"), m_nVolume);
			ShowMessage (Message);
		}
		break;
	}
}

// Volumen de 0 a 100, en pasos de VOLUME_STEP
void CKernel::SetVolume (int nVolume)
{
	if (nVolume < 0)		nVolume = 0;
	if (nVolume > 100)		nVolume = 100;
	m_nVolume = (unsigned) ((nVolume + VOLUME_STEP / 2) / VOLUME_STEP * VOLUME_STEP);
}

// Teclado real por GPIO:
//  - normal: la matriz va directamente al Spectrum
//  - modo extendido (pulsador en GPIO21 o CAPS SHIFT + SYMBOL SHIFT + ENTER):
//    1-0 hacen de F1-F10 y SYMBOL SHIFT de Alt, como en ZXBaremulator
//  - con un menú abierto, las teclas sirven para navegar
void CKernel::HandleGPIOKeyboard (void)
{
	// Teclados "de matriz": el real por GPIO y los Recreated ZX. Se combinan y
	// comparten el modo extendido (CAPS SHIFT + SYMBOL SHIFT + ENTER).
	u8 Combined[8] = {0, 0, 0, 0, 0, 0, 0, 0};
	boolean bAny = FALSE;

	if (m_bGPIOKeyboard)
	{
		m_GPIOKeyboard.Scan ();
		const u8 *pGPIO = m_GPIOKeyboard.GetMatrix ();
		for (unsigned i = 0; i < 8; i++)
		{
			Combined[i] |= pGPIO[i];
		}
		bAny = TRUE;
	}

	for (unsigned k = 0; k < MAX_KEYBOARDS; k++)
	{
		// pulsaciones retenidas por el detector que ya han caducado
		CRecreatedKeyboard::TOutput Out;
		EnterCritical ();
		m_Recreated[k].CheckTimeout (CTimer::GetClockTicks (), &Out);
		for (unsigned i = 0; i < Out.nCount; i++)
		{
			m_Input.UpdateFromKeyboard (k, Out.Modifiers[i], Out.Keys[i]);
		}
		LeaveCritical ();

		if (m_Recreated[k].CheckJustDetected ())
		{
			ShowMessage (T ("Teclado Recreated ZX detectado"));
			m_Logger.Write (FromKernel, LogNotice, "Recreated ZX keyboard on ukbd%u", k + 1);
		}

		if (m_pKeyboards[k] != 0 && m_Recreated[k].IsActive ())
		{
			const u8 *pRec = m_Recreated[k].GetMatrix ();
			for (unsigned i = 0; i < 8; i++)
			{
				Combined[i] |= pRec[i];
			}
			bAny = TRUE;
		}
	}

	memcpy (m_KeyMatrix, Combined, sizeof m_KeyMatrix);	// (para RescueCheck)
	if (!bAny)
	{
		return;
	}

	const u8 *pMatrix = Combined;

	boolean bCS = (pMatrix[0] & 0x01) != 0;
	boolean bSS = (pMatrix[7] & 0x02) != 0;
	boolean bEnter = (pMatrix[6] & 0x01) != 0;
	boolean bCombo = bCS && bSS && bEnter;
	boolean bButton = m_bGPIOKeyboard && m_GPIOKeyboard.IsButtonPressed ();

	if ((bButton && !m_bPrevButton) || (bCombo && !m_bPrevCombo))
	{
		m_bExtendedMode = !m_bExtendedMode;
		m_bWaitRelease = TRUE;		// no pasar al Spectrum las teclas de la combinación
		ShowMessage (m_bExtendedMode ? T ("Modo extendido: 1-0, Q, W = F1-F12")
					     : T ("Teclado: modo normal"));
	}
	m_bPrevButton = bButton;
	m_bPrevCombo = bCombo;

	// Pulsador de reset (GPIO10, o GPIO14 con el teclado del +3), igual
	if (m_pResetButton != 0 && m_pResetButton->Read () == LOW)
	{
		if (m_nResetReleased >= 3 && !m_Menu.IsOpen () && !m_bPaused)
		{
			if (m_bKiosk)
			{
				KioskReset ();		// (el kiosco: vuelve a cargar el autorun)
			}
			else
			{
				ResetMachine ();
			}
		}
		m_nResetReleased = 0;
	}
	else if (m_nResetReleased < 3)
	{
		m_nResetReleased++;
	}

	// Pulsador de NMI, con antirrebote: hay que soltarlo 3 cuadros antes de repetir
	if (m_bGPIOKeyboard && m_GPIOKeyboard.IsNMIPressed ())
	{
		if (m_nNMIReleased >= 3 && !m_Menu.IsOpen () && !m_bPaused)
		{
			SendNMI ();
		}
		m_nNMIReleased = 0;
	}
	else if (m_nNMIReleased < 3)
	{
		m_nNMIReleased++;
	}

	boolean bAnyKey = FALSE;
	for (unsigned i = 0; i < 8; i++)
	{
		if (pMatrix[i] != 0)
		{
			bAnyKey = TRUE;
		}
	}

	// Al cerrarse un menú (o cualquier pantalla del emulador) con una tecla del
	// teclado por GPIO, esa tecla (el ENTER que elige el fichero) sigue pulsada
	// unos cuadros: no se pasa al Spectrum hasta que se suelten todas. Si no,
	// con la carga instantánea el juego ya cargado la veía y se saltaba su
	// «pulsa una tecla». Con USB no pasa: al cerrarse se sueltan todas y el
	// teclado solo vuelve a informar cuando cambia algo
	boolean bCapturedNow = m_Input.IsCaptured ();
	if (m_bGPIOWasCaptured && !bCapturedNow && bAnyKey)
	{
		m_bWaitRelease = TRUE;
	}
	m_bGPIOWasCaptured = bCapturedNow;

	if (m_bWaitRelease)
	{
		static const u8 Empty[8] = {0};
		m_Keyboard.SetGPIOMatrix (Empty);
		memcpy (m_PrevGPIOMatrix, pMatrix, sizeof m_PrevGPIOMatrix);
		if (!bAnyKey)
		{
			m_bWaitRelease = FALSE;
		}
		return;
	}

	if (bAnyKey && !m_Input.IsCaptured ())
	{
		m_nLastKeyTime = CTimer::GetClockTicks64 ();		// ver IsTyping
	}

	boolean bCaptured = m_Input.IsCaptured ();
	if (!m_bExtendedMode && !bCaptured)
	{
		m_Keyboard.SetGPIOMatrix (pMatrix);
		memcpy (m_PrevGPIOMatrix, pMatrix, sizeof m_PrevGPIOMatrix);
		return;
	}

	static const u8 Empty[8] = {0};
	m_Keyboard.SetGPIOMatrix (Empty);

	// Traduce las pulsaciones nuevas a eventos de teclado
	for (unsigned nRow = 0; nRow < 8; nRow++)
	{
		u8 nNew = pMatrix[nRow] & ~m_PrevGPIOMatrix[nRow];

		for (unsigned nBit = 0; nBit < 5; nBit++)
		{
			if ((nNew & (1 << nBit)) == 0)
			{
				continue;
			}

			u8 nHID = CZXKeyboard::MatrixKeyToHID (nRow, nBit);
			if (nHID == 0)
			{
				continue;	// CAPS SHIFT / SYMBOL SHIFT solos
			}

			u8 nModifiers = 0;

			// Escribiendo en un campo de la configuración (una IP): SYMBOL
			// SHIFT + M es el punto, como en el Spectrum (no Alt+M)
			if (bSS && nHID == 0x10 && m_Menu.IsOpen () && m_Menu.IsEditing ())
			{
				m_Input.InjectKeyEvent (0x37, 0);	// '.'
				continue;
			}
			if (bSS && nHID == 0x0D && m_Menu.IsOpen () && m_Menu.IsEditing ())
			{
				m_Input.InjectKeyEvent (0x2D, 0);	// '-' (SYMBOL SHIFT + J; ntp=)
				continue;
			}

			// Escribiendo un nombre (línea de texto libre, p. ej. renombrar
			// con F2): CAPS SHIFT + letra es la mayúscula y SYMBOL SHIFT +
			// tecla el símbolo, como en el Spectrum (el menú los ve como
			// Mayúsculas y Ctrl, igual que con un teclado USB)
			if (m_Menu.IsOpen () && m_Menu.IsTyping () && !m_bExtendedMode)
			{
				if (bCS && nHID >= 0x04 && nHID <= 0x1D)
				{
					m_Input.InjectKeyEvent (nHID, HID_MOD_LSHIFT);
					continue;
				}
				if (bSS)
				{
					m_Input.InjectKeyEvent (nHID, HID_MOD_LCTRL);
					continue;
				}
			}

			nHID = CZXKeyboard::TranslateGPIOKey (nHID, bCS, m_bExtendedMode);

			if (m_bExtendedMode && bSS)
			{
				nModifiers = HID_MOD_LALT;		// SYMBOL SHIFT = Alt
			}

			m_Input.InjectKeyEvent (nHID, nModifiers);
		}
	}

	memcpy (m_PrevGPIOMatrix, pMatrix, sizeof m_PrevGPIOMatrix);
}

// Alt+D: muestra lo que llega del teclado USB y las teclas que ve el Spectrum
void CKernel::DrawKeyDebug (TPixel *pScreen)
{
	static const char *Rows[8][5] =
	{
		{"CS", "Z", "X", "C", "V"},   {"A", "S", "D", "F", "G"},
		{"Q", "W", "E", "R", "T"},    {"1", "2", "3", "4", "5"},
		{"0", "9", "8", "7", "6"},    {"P", "O", "I", "U", "Y"},
		{"EN", "L", "K", "J", "H"},   {"SP", "SS", "M", "N", "B"}
	};

	const TVisibleRect &rVisible = m_Video.GetVisibleRect ();
	int x0 = rVisible.x + 4, y0 = rVisible.y + 4;

	int nFirst, nEnd;				// una línea por mando, debajo
	KeyDebugRows (&nFirst, &nEnd);
	m_Video.FillRect (pScreen, x0 - 2, nFirst, 34 * 8 + 4, nEnd - nFirst, COLOR_UI_PANEL);

	CString Line;
	Line.Format ("USB mod %02X teclas %02X %02X %02X %02X %02X %02X",
		     m_LastReport[0], m_LastReport[1], m_LastReport[2], m_LastReport[3],
		     m_LastReport[4], m_LastReport[5], m_LastReport[6]);
	m_Video.DrawText (pScreen, x0, y0, Line, COLOR_UI_TEXT, COLOR_UI_PANEL);

	unsigned nRender = 0;
#ifdef ARM_ALLOW_MULTI_CORE
	if (m_pVideoCore != 0)
	{
		nRender = m_pVideoCore->GetRenderTime ();
	}
#endif
	Line.Format (T ("%u.%02u c/s  Alt+D cierra"), m_nFPSx100 / 100, m_nFPSx100 % 100);
	m_Video.DrawText (pScreen, x0, y0 + 8, Line, COLOR_UI_DIM, COLOR_UI_PANEL);

	// Tiempo por cuadro (de 20 ms) en cada núcleo: el bucle (0), la máquina (2)
	// y la ampliación de la imagen (1). Con uno solo, todo junto
#ifdef ARM_ALLOW_MULTI_CORE
	if (m_pCores != 0 && nRender != 0)
	{
		Line.Format (T ("N0 %u.%u  CPU %u.%u  Imagen %u.%u ms"),
			     m_nCore0Time / 1000, (m_nCore0Time / 100) % 10,
			     m_nCPUTime / 1000, (m_nCPUTime / 100) % 10, nRender / 1000, (nRender / 100) % 10);
	}
	else if (m_pCores != 0)
	{
		Line.Format (T ("Núcleo 0: %u.%u ms  CPU: %u.%u ms"),
			     m_nCore0Time / 1000, (m_nCore0Time / 100) % 10,
			     m_nCPUTime / 1000, (m_nCPUTime / 100) % 10);
	}
	else
#endif
	if (nRender != 0)
	{
		Line.Format (T ("Núcleo 0: %u.%u ms  Imagen: %u.%u ms"),
			     m_nCore0Time / 1000, (m_nCore0Time / 100) % 10, nRender / 1000, (nRender / 100) % 10);
	}
	else
	{
		Line.Format (T ("Núcleo 0: %u.%u ms (con la imagen)"), m_nCore0Time / 1000, (m_nCore0Time / 100) % 10);
	}
	m_Video.DrawText (pScreen, x0, y0 + 10 * 8, Line, COLOR_UI_DIM, COLOR_UI_PANEL, 34);

	// Teclado del +3 por GPIO: estado de sus filas de más (para comprobar el cableado)
	if (m_bGPIOKeyboard && m_GPIOKeyboard.GetType () == GPIOKeyboardPlus3)
	{
		const u16 *pRaw = m_GPIOKeyboard.GetRawMatrix ();
		Line.Format ("+3 R8-12: %03X %03X %03X %03X %03X",
			     pRaw[8] >> 5, pRaw[9] >> 5, pRaw[10] >> 5, pRaw[11] >> 5, pRaw[12] >> 5);
		m_Video.DrawText (pScreen, x0, y0 + 11 * 8, Line, COLOR_UI_DIM, COLOR_UI_PANEL);
	}

	// Mandos: a qué jugador van, los botones pulsados (su nombre o número,
	// el mismo que en los perfiles) y el stick
	unsigned nPadLine = 0;
	for (unsigned i = 0; i < MAX_GAMEPADS; i++)
	{
		if (m_pGamePads[i] == 0)
		{
			continue;
		}
		boolean bKnown = (m_GamePadProps[i] & GamePadPropertyIsKnown) != 0;
		u8 nPlayer = m_Keyboard.GetPadPlayer (i);
		const char *pPlayer = nPlayer == PAD_MENU_ONLY ? T ("menú") : (nPlayer == 1 ? "J2" : "J1");
		if (m_PadAlias[i][0] != '\0')
		{
			Line.Format ("%u %s %s:", i + 1, (const char *) PadName (i), pPlayer);
		}
		else
		{
			Line.Format ("%u %04X:%04X %s:", i + 1, m_PadVID[i], m_PadPID[i], pPlayer);
		}
		unsigned nButtons = m_PrevPadButtons[i];
		for (unsigned b = 0; b < 32; b++)
		{
			if (nButtons & (1U << b))
			{
				const char *pName = CPadProfile::ButtonName (b, bKnown);
				CString Name;
				Name.Format (" %s", pName != 0 ? pName : "?");
				Line.Append (Name);
			}
		}
		u8 nStick = m_PadStickJoy[i];
		if (nStick != 0)
		{
			Line.Append (" stick ");
			if (nStick & JOY_UP)	Line.Append ("^");
			if (nStick & JOY_DOWN)	Line.Append ("v");
			if (nStick & JOY_LEFT)	Line.Append ("<");
			if (nStick & JOY_RIGHT)	Line.Append (">");
		}
		m_Video.DrawText (pScreen, x0, y0 + (12 + nPadLine++) * 8, Line, COLOR_UI_TEXT, COLOR_UI_PANEL, 34);
	}

	// Matriz del Spectrum (todas las fuentes juntas): pulsadas en vídeo inverso
	for (unsigned nRow = 0; nRow < 8; nRow++)
	{
		u8 nBits = m_Keyboard.ReadPort ((u8) ~(1 << nRow));
		for (unsigned nBit = 0; nBit < 5; nBit++)
		{
			boolean bPressed = !(nBits & (1 << nBit));
			int x = x0 + ((nRow & 1) ? 17 : 0) * 8 + nBit * 3 * 8;
			int y = y0 + (3 + nRow / 2 * 2) * 8;
			m_Video.DrawText (pScreen, x, y, Rows[nRow][nBit],
					  bPressed ? COLOR_UI_HILITE_TEXT : COLOR_UI_TEXT,
					  bPressed ? COLOR_UI_HILITE : COLOR_UI_PANEL);
		}
	}
}

// Los menús necesitan al menos el borde "completo": con bordes más pequeños se
// amplía la imagen mientras están abiertos
// ESPACIO en F7, con el modelo ya puesto: la configuración en sus opciones
// (como Alt+F1 y ENTER en «Opciones del modelo»)
void CKernel::OpenModelOptionsScreen (void)
{
	memcpy (m_pFrozen, m_pMachine->GetScreenBuffer (), SCREEN_WIDTH * SCREEN_HEIGHT * sizeof (TPixel));
	UpdateStatusLines ();
	OpenMenu ();
	if (!m_Settings.IsDirty ())
	{
		LoadSettings ();		// cmdline.txt puede haber cambiado desde la web
	}
	SyncSetting ("model");		// las opciones, las del modelo puesto (si no es
					// el de cmdline.txt, queda «sin guardar»)
	WiFiRows ();
	UpdateModelAvailable ();
	m_Menu.OpenModelOptions ();
	m_Menu.SetSettingsFromShortcut (TRUE);
	m_Input.SetCaptured (TRUE);
}

void CKernel::OpenMenu (void)
{
	m_Video.SetMenuMode (TRUE);
	if (m_BorderSize == BorderNone || m_BorderSize == BorderStandard || m_Video.IsTV ())
	{
		SetVideoMode (BorderFull, m_bScanlines);
	}
}

void CKernel::MenuClosed (void)
{
	m_Video.SetMenuMode (FALSE);
	if (m_Video.GetBorderSize () != m_BorderSize || m_Video.IsTV ())
	{
		SetVideoMode (m_BorderSize, m_bScanlines);
	}
}

void CKernel::DrawIndicators (TPixel *pScreen)
{
	// indicators=0: sin los de las unidades ni el de grabación; el icono del
	// modo extendido del teclado se ve siempre (es un estado del teclado)
	if (m_bIndicators)
	{
		int nRunning = m_pSpectrum->IsIF1Connected () ? m_pSpectrum->GetInterface1 ()->GetRunningDrive () : -1;
		if (nRunning >= 0)
		{
			// "M1".."M8" arriba a la derecha mientras gira un microdrive
			const TVisibleRect &rVisible = m_Video.GetVisibleRect ();
			char Text[3] = {'M', (char) ('1' + nRunning), '\0'};
			m_Video.DrawText (pScreen, rVisible.x + rVisible.nWidth - 24, rVisible.y + 6, Text,
					  COLOR_UI_HILITE_TEXT, 4 /* verde */);
		}

		if (   (IsSAMActive () ? m_SAMHardDisk.IsOpen () : m_HardDisk.IsOpen ())
		    && CTimer::GetClockTicks64 () - m_nHDActivity < 200000)
		{
			// "H" arriba a la derecha mientras se usa el disco duro
			const TVisibleRect &rVisible = m_Video.GetVisibleRect ();
			m_Video.DrawText (pScreen, rVisible.x + rVisible.nWidth - 56, rVisible.y + 6, "H",
					  COLOR_UI_HILITE_TEXT, 1 /* azul */);
		}

		if (  IsSAMActive () ? m_pSAM->IsDiskSpinning ()
				     : m_pSpectrum->HasDiskDrive () && m_pSpectrum->GetDisk ()->IsMotorOn ())
		{
			// "D" arriba a la derecha mientras gira el disco del +3 o del SAM
			const TVisibleRect &rVisible = m_Video.GetVisibleRect ();
			m_Video.DrawText (pScreen, rVisible.x + rVisible.nWidth - 40, rVisible.y + 6, "D",
					  COLOR_UI_HILITE_TEXT, 2 /* rojo */);
		}

		if (m_pSpectrum->IsRecording ())
		{
			// punto rojo arriba a la izquierda mientras se graba
			const TVisibleRect &rVisible = m_Video.GetVisibleRect ();
			m_Video.FillRect (pScreen, rVisible.x + 6, rVisible.y + 6, 10, 10, 15);
			m_Video.FillRect (pScreen, rVisible.x + 7, rVisible.y + 7, 8, 8, 10);
		}
	}

	if (!m_bExtendedMode)
	{
		return;
	}

	// Icono de teclado azul abajo a la derecha (modo extendido)
	const TVisibleRect &rVisible = m_Video.GetVisibleRect ();
	int x = rVisible.x + rVisible.nWidth - 28, y = rVisible.y + rVisible.nHeight - 16;
	m_Video.FillRect (pScreen, x, y, 20, 10, 9);		// azul brillante
	for (int nRow = 0; nRow < 3; nRow++)
	{
		for (int nKey = 0; nKey < 6; nKey++)
		{
			m_Video.FillRect (pScreen, x + 2 + nKey * 3 + (nRow & 1), y + 2 + nRow * 2, 2, 1, 15);
		}
	}
}

void CKernel::OutputAudio (void)
{
	CAudioMixer *pAudio = m_pMachine->GetAudio ();

	// Si la cola de audio va llena (la tarjeta consume algo más despacio que el
	// emulador), se descarta este cuadro de sonido para no acumular retraso
	boolean bQueueFull =    m_pSound != 0
			     && m_pSound->GetQueueFramesAvail () > SOUND_MAX_QUEUED_FRAMES;

	if (m_pSound != 0 && !IsAccelerating () && !bQueueFull)
	{
		// Volumen: el factor va al cuadrado (como el oído: el 50 % suena a la
		// mitad), en 1/4096. El 100 % deja las muestras como están.
		unsigned nVolume = m_bMute ? 0 : m_nVolume;
		int nGain = (int) (nVolume * nVolume * 4096 / 10000);
		if (m_bMonoAudio || nVolume < 100)
		{
			static s16 Out[AUDIO_MAX_FRAME_SAMPLES * 2];
			const s16 *pIn = pAudio->GetBuffer ();
			unsigned nFrames = pAudio->GetFrameCount ();
			for (unsigned i = 0; i < nFrames; i++)
			{
				int nLeft = pIn[2 * i];
				int nRight = pIn[2 * i + 1];
				if (m_bMonoAudio)
				{
					nLeft = nRight = (nLeft + nRight) / 2;
				}
				Out[2 * i] = (s16) (nLeft * nGain / 4096);
				Out[2 * i + 1] = (s16) (nRight * nGain / 4096);
			}
			m_pSound->Write (Out, nFrames * 2 * sizeof (s16));
		}
		else
		{
			m_pSound->Write (pAudio->GetBuffer (), pAudio->GetFrameCount () * 2 * sizeof (s16));
		}
	}

	pAudio->ClearBuffer ();
}

// El ritmo lo marca siempre el temporizador de 1 MHz de la Raspberry, con la
// duración exacta del cuadro del modelo (19968 us en el 48K, 19991,5 us en el
// 128K). Antes lo marcaba la cola de audio, pero si la tarjeta o el monitor no
// consumen el sonido al ritmo esperado (por ejemplo, un monitor DVI sin audio),
// el emulador podía ir demasiado deprisa o demasiado despacio.
// Juegos durante la carga (el Master Mind de Astro Marine Corps, de Dinamic):
// en carga instantánea o rápida, o a velocidad x2 o más, mientras la cinta
// está en marcha se emula más deprisa que el Spectrum real, y una pulsación de
// unas décimas de segundo le duraba al juego varios segundos: escribía cada
// número dos o más veces. Mientras se escribe (hasta 3 s después de la última
// tecla) y la cinta está en marcha, se va a la velocidad del Spectrum real. La
// carga instantánea sigue cargando cada bloque al momento, como JSpeccy, y sin
// cinta en marcha la velocidad xN no cambia.
#define TYPING_SLOWDOWN_US	3000000

boolean CKernel::IsTyping (void) const
{
	return    m_nLastKeyTime != 0
	       && CTimer::GetClockTicks64 () - m_nLastKeyTime < TYPING_SLOWDOWN_US
	       && (IsSAMActive () ? m_pSAM->IsAccelerating () : m_Tape.IsPlaying () || m_pSpectrum->IsDiskAccelerating ());
}

// Cinta en carga rápida o instantánea, o disco acelerado (diskaccel=1) con la
// disquetera en uso; salvo mientras se escribe (ver IsTyping)
boolean CKernel::IsAccelerating (void) const
{
	return m_pMachine->IsAccelerating () && !IsTyping ();
}

unsigned CKernel::GetEffectiveSpeed (void) const
{
	return IsTyping () ? 1 : m_nSpeed;
}

void CKernel::WaitFrame (void)
{
	u64 nFrameNs = m_pMachine->GetFrameNs ();

	u64 nNowNs = CTimer::GetClockTicks64 () * 1000;
	if (m_nNextFrameTime == 0 || nNowNs > m_nNextFrameTime + 100000000ULL)
	{
		m_nNextFrameTime = nNowNs;	// arranque o retraso grande: se resincroniza
	}

	// tiempo que ha necesitado el núcleo 0 para este cuadro (media)
	u64 nBusyUs = CTimer::GetClockTicks64 ();
	if (m_nFrameStart != 0 && nBusyUs > m_nFrameStart)
	{
		unsigned nBusy = (unsigned) (nBusyUs - m_nFrameStart);
		nBusy = nBusy > m_nSharedUs ? nBusy - (unsigned) m_nSharedUs : 0;	// (sin lo que dio a la red)
		m_nCore0Time = m_nCore0Time == 0 ? nBusy : (m_nCore0Time * 15 + nBusy) / 16;
	}

	m_nNextFrameTime += nFrameNs;
	u64 nWaitStart = CTimer::GetClockTicks64 ();
	if (nWaitStart * 1000 > m_nNextFrameTime + 1000000)	// (netstats: el cuadro empieza tarde)
	{
		CNetStats::FrameLate ((unsigned) ((nWaitStart * 1000 - m_nNextFrameTime) / 1000));
	}
	while (CTimer::GetClockTicks64 () * 1000 < m_nNextFrameTime)
	{
		// mientras se espera, avanzan las tareas de red (si no hay, vuelve
		// enseguida) y se muestra el cuadro si el núcleo 1 ya lo ha ampliado
		m_Scheduler.Yield ();
		PollVideo ();
	}
	m_nCPUTime = m_nCPUTime == 0 ? m_nCPULast : (m_nCPUTime * 15 + m_nCPULast) / 16;
	m_nFrameStart = CTimer::GetClockTicks64 ();
	CNetStats::s_Frames.nIdleUs += m_nFrameStart - nWaitStart;

	// Medida de la velocidad real (cuadros emulados por segundo)
	u64 nNowUs = CTimer::GetClockTicks64 ();
	if (m_nFPSStart == 0)
	{
		m_nFPSStart = nNowUs;
		m_nFPSFrames = 0;
	}
	m_nFPSFrames += GetEffectiveSpeed ();
	if (nNowUs - m_nFPSStart >= 2000000)
	{
		m_nFPSx100 = (unsigned) ((u64) m_nFPSFrames * 100000000ULL / (nNowUs - m_nFPSStart));
		m_nFPSStart = nNowUs;
		m_nFPSFrames = 0;
	}
}

// La red del emulador, en cada vuelta del bucle, también con un menú abierto
// o en pausa (si no, con F1 abierto el estado se quedaba en «conectada,
// esperando IP» aunque ya la tuviera, la web y la hora no arrancaban hasta
// cerrarlo y el registro de la WiFi no se grababa): servicios al conectar
// (con un mensaje con la dirección) y los avisos de la WiFi (contraseña
// rechazada o sin conectar tras dos minutos)
void CKernel::NetworkHousekeeping (void)
{
	if (m_Network.Process ())
	{
		CString Message;
		Message.Format ("%s", m_Network.GetStateText ());
		ShowMessage (Message);
	}

	CString Warning;
	if (m_Network.TakeWarning (&Warning))
	{
		size_t nLen = strnlen (Warning, sizeof m_OptionWarning - 1);
		memcpy (m_OptionWarning, (const char *) Warning, nLen);
		m_OptionWarning[nLen] = '\0';
		ShowMessage (m_OptionWarning);
		m_nWarningFrames = 500;
		m_nMessageFrames = m_nWarningFrames;
	}
}

TShutdownMode CKernel::Run (void)
{
	m_Logger.Write (FromKernel, LogNotice, "ZXMetalCircle " ZXCIRCLE_VERSION " - compiled " __DATE__ " " __TIME__);

	// ear=usb con sounddev=sndusb: una sola tarjeta para entrada y salida
	m_bEarUSB = strcasecmp (m_Options.GetAppOptionString ("ear", "0"), "usb") == 0;

	const char *pSoundDevice = m_Options.GetSoundDevice ();
#ifdef ZX_QEMU
	pSoundDevice = "none";		// QEMU no emula el sonido HDMI/PWM
#endif
	if (strcmp (pSoundDevice, "none") == 0)
	{
		m_pSoundName = N_("desactivado");
	}
	else if (!InitSound (pSoundDevice))
	{
		// si falla el HDMI se prueba el jack (y viceversa)
		if (!InitSound (strcmp (pSoundDevice, "sndhdmi") == 0 ? "sndpwm" : "sndhdmi"))
		{
			m_pSoundName = N_("ninguno");
			m_Logger.Write (FromKernel, LogWarning, "No sound device available");
		}
	}

	StartEarInput ();
	StartResetButton ();
	StartMIDI ();

	if (m_bStartZX81)
	{
		StartZX81 (0);			// model=zx81plus (los avisos de abajo van después)
	}
	if (m_nStartOther < OtherModelCount)
	{
		StartOtherModel ((TOtherModel) m_nStartOther);	// model=zx81, zx80, ace...
	}
	AutorunInit ();				// autorun= y el kiosco (kernelautorun.cpp)

	if (UpdateInit ())
	{
		// una actualización no terminó: es lo primero que hay que decir
	}
	else if (m_OptionWarning[0] != '\0')
	{
		ShowMessage (m_OptionWarning);		// opción mal escrita en cmdline.txt
		m_nWarningFrames = 500;			// unos 10 s
		m_nMessageFrames = m_nWarningFrames;
	}
	else if (m_MissingROMs.GetLength () > 0)
	{
		CString Message;
		Message.Format (T ("Faltan ROMs: %s (roms/LEEME.txt)"), (const char *) m_MissingROMs);
		ShowMessage (Message);
	}
	else
	{
		{
		CString Welcome;
		Welcome.Format ("ZXMetalCircle %s  %s", ZXCIRCLE_VERSION, T ("F1 ayuda"));
		ShowMessage (Welcome);
	}
	}

	// test512=1: líneas de 512 de prueba en la mitad de arriba del papel
	// (para ver y medir el camino de las líneas de 512 sin los Timex)
	if (m_Options.GetAppOptionDecimal ("test512", 0) != 0)
	{
		m_pTestWide = new TWideLines;
		if (m_pTestWide != 0)
		{
			FillWideTest (m_pTestWide);
			SetWideMode (TRUE);
		}
	}

	// bench=1: medir la velocidad de la emulación (con la red aún parada,
	// para que no moleste)
	// (bench=2: la del motor de Spec256)
	unsigned nBench = m_Options.GetAppOptionDecimal ("bench", 0);
	if (nBench == 2)
	{
		RunSpec256Benchmark ();
	}
	else if (nBench != 0)
	{
		RunBenchmark ();
	}

	StartNetwork ();

	// Servidores TNFS en el selector
	m_TNFS.LoadServers ();
	m_TNFS.SetBusyHandler (BusyHandler, this);
	m_Network.SetBusyHandler (NetBusyHandler, this);
	m_Menu.SetRemoteSource (&m_TNFS);

	HDMIBootCheck ();		// cuenta atrás del modo HDMI o aviso de la recuperación

	while (TRUE)
	{
		UpdateUSB ();
		FlushLogSD ();			// el registro, a la web y a la SD (logsd=)
		HandleGPIOKeyboard ();
		RescueCheck ();		// R al arrancar (los primeros segundos)
		KioskEscapeCheck ();	// y la K, que quita el modo kiosco
		RefreshPoll ();		// «Frecuencia de la pantalla»
		GenlockPoll ();		// «Frecuencia exacta»
		WebConfigPoll ();	// cambios de la configuración desde la web
		WebPiPoll ();		// y reiniciar o apagar la Pi desde ella
		UpdateRunningModel ();	// la máquina de ahora, para la configuración

		TKeyEvent Event;
		while (m_Input.GetKeyEvent (&Event))
		{
			HandleKeyEvent (Event);
		}
		UpdateKeyRepeat ();

		// Menú abierto o pausa: la emulación se detiene (salvo un cuadro que
		// pida el depurador de la web, que luego vuelve a la pausa)
		boolean bDebugFrame = m_bDebugFrame && m_bPaused && !m_Menu.IsOpen ();
		m_bDebugFrame = FALSE;
		if ((m_Menu.IsOpen () || m_bPaused) && !bDebugFrame)
		{
			TPixel *Overlay = m_pOverlay;
			const unsigned nOverlayBytes = SCREEN_WIDTH * SCREEN_HEIGHT * sizeof (TPixel);

			if (m_Menu.IsOpen ())
			{
				PadPickPoll ();		// «Mando del jugador»: el mando de un botón
				PadEditPoll ();		// "Botones del mando": el botón pulsado (aquí,
							// porque con el menú abierto el bucle no sigue)
				PadTestPoll ();		// «Probar mandos»: salir con un botón
				HDMIPoll ();		// la cuenta atrás del modo HDMI
				FileCopyPoll ();	// copiar un fichero (F2), a trozos
				NetworkHousekeeping ();	// (antes de pintar: su mensaje sale ya)
				UpdateStatusLines ();
				if (m_Menu.IsSystemOpen ())
				{
					UpdateSystemLines (FALSE);	// una vez por segundo
				}
				memcpy (Overlay, m_pFrozen, nOverlayBytes);
				m_Menu.Draw (Overlay);
				DrawMessage (Overlay);		// los avisos también con el menú abierto
				if (m_nMessageFrames > 0)	// (y su tiempo corre)
				{
					m_nMessageFrames--;
				}
			}
			else
			{
				NetworkHousekeeping ();		// (en pausa)
				memcpy (Overlay, m_pMachine->GetScreenBuffer (), nOverlayBytes);
				DrawMessage (Overlay);
			}

			ShowFrame (Overlay);
			YieldDelay (20);
			CNetStats::s_Frames.nMenuFrames++;

			// las medidas empiezan de nuevo al volver: si no, el tiempo con el
			// menú abierto (sin emular) contaba como cuadros perdidos (c/s muy
			// bajos tras un rato en F1) o como tiempo de un cuadro del núcleo 0
			// (más de 200 ms en Alt+D, que tardaba en bajar)
			m_nFPSStart = 0;
			m_nFrameStart = 0;

			if (m_pEarSource != 0)
			{
				m_pEarSource->Resync ();	// al volver, la señal sigue en tiempo real
			}
			continue;
		}

		// A velocidad xN se emulan N cuadros por cada cuadro real, sin sonido
		u64 nEmuStart = CTimer::GetClockTicks64 ();	// (netstats)
		m_nSharedUs = 0;
		unsigned nSpeed = bDebugFrame ? 1 : GetEffectiveSpeed ();
		for (unsigned nFrame = 0; nFrame < nSpeed; nFrame++)
		{
			// Casete real: los cambios de su señal que caen en este cuadro (solo a
			// velocidad normal; si no, se resincroniza al volver)
			m_EarInput.BeginFrame ();
			if (m_pEarSource != 0)
			{
				if (nSpeed == 1 && !IsAccelerating ())
				{
					m_pEarSource->FillFrame (&m_EarInput, m_pMachine->GetFrameNs (),
								 m_pMachine->GetFrameTstates (),
								 m_pMachine->GetClockFreq ());
				}
				else
				{
					m_pEarSource->Resync ();
				}
			}

			RunMachineFrame ();
			if (DebugFrameOpen ())
			{
				m_bPaused = TRUE;		// el depurador ha parado a mitad del cuadro
				m_nIntReturnFrames = 0;
				break;
			}
			if (m_nIntReturnFrames > 0)		// pausa tras la interrupción: si no ha vuelto
			{
				if (!m_Debug.IsIntReturning ())
				{
					m_nIntReturnFrames = 0;
				}
				else if (--m_nIntReturnFrames == 0)
				{
					m_Debug.Stop ();
					m_Debug.SetReason (7);
					m_bPaused = TRUE;
				}
			}
			if (bDebugFrame)
			{
				DebugPauseAfterInterrupt ();	// «Avanzar un cuadro»: sin parar en la interrupción
			}
			m_Keyboard.TickHeld ();			// Alt+V: teclas mantenidas
			MachineFrame ();			// lo propio de la máquina (kernelspectrum.cpp)

			CheckPowerWarning ();			// bajo voltaje (cada pocos segundos)
			m_nFrames++;

			if (nSpeed == 1)
			{
				OutputAudio ();
			}
			else
			{
				m_pMachine->GetAudio ()->ClearBuffer ();
			}
		}

		boolean bAccelerating = IsAccelerating ();

		MachineHousekeeping ();		// lo propio de la máquina, una vez por vuelta

		// Al menos una vez por cuadro se cede el control a las tareas de red,
		// aunque la emulación vaya justa y WaitFrame no llegue a esperar
		u64 nYieldStart = CTimer::GetClockTicks64 ();
		m_Scheduler.Yield ();
		u64 nYieldEnd = CTimer::GetClockTicks64 ();
		CNetStats::s_Frames.nFrames++;
		CNetStats::s_Frames.nEmuUs += nYieldStart - nEmuStart;
		CNetStats::s_Frames.nSharedUs += m_nSharedUs;
		CNetStats::s_Frames.nYieldAfterUs += nYieldEnd - nYieldStart;

		// Red: servicios al conectar, avisos de la WiFi
		NetworkHousekeeping ();
		{
			UpdateBootCheck ();		// "Buscar al arrancar", la primera vez que hay red
			CString LoadPath;
			if (m_Network.TakeLoadRequest (&LoadPath))
			{
				LoadAnyFile (LoadPath);
			}
		}
		if (m_nFrames % 50 == 0)
		{
			CString Status;
			Status.Format (T ("%s | Cinta: %s | %u.%02u c/s"),
				       m_pMachine->GetName (),
				       m_Tape.IsInserted () ? m_Tape.GetName () : T ("(ninguna)"),
				       m_nFPSx100 / 100, m_nFPSx100 % 100);
			m_Network.SetEmulatorStatus (Status);
		}

		// Disco duro: confirma las escrituras tras 1 s sin actividad
		if (m_HardDisk.IsOpen ())
		{
			u64 nNow = CTimer::GetClockTicks64 ();
			if (m_pSpectrum->GetSDCard ()->IsActive ())
			{
				m_nHDActivity = nNow;
			}
			else if (m_HardDisk.IsDirty () && nNow - m_nHDActivity >= 1000000)
			{
				m_HardDisk.Flush ();
			}
		}

		UpdateSAMHardDisk ();

		// Discos del Beta 128 modificados: 2 s después de usarlos, como mucho
		// cada 3 s
		if (UseBetaDisks ())
		{
			u64 nNow = CTimer::GetClockTicks64 ();
			if (m_pSpectrum->IsBetaInUse ())
			{
				m_nDiskMotorStop = nNow;
			}
			else if (   nNow - m_nDiskMotorStop >= 2000000
				 && nNow - m_nLastDSKSave >= 3000000)
			{
				m_nLastDSKSave = nNow;
				SaveDisks (FALSE);
			}
		}

		// Los del SAM Coupé: en cuanto para el motor (2 s después de usarlo)
		if (IsSAMActive () && !m_pSAM->IsDiskSpinning () && CTimer::GetClockTicks64 () - m_nLastDSKSave >= 3000000)
		{
			m_nLastDSKSave = CTimer::GetClockTicks64 ();
			SaveSAMDisks ();
		}

		// Discos del +3 modificados: con el motor parado 2 s, como mucho cada 3 s
		if (m_pSpectrum->HasDiskDrive ())
		{
			u64 nNow = CTimer::GetClockTicks64 ();
			if (m_pSpectrum->GetDisk ()->IsMotorOn ())
			{
				m_nDiskMotorStop = nNow;
			}
			else if (   nNow - m_nDiskMotorStop >= 2000000
				 && nNow - m_nLastDSKSave >= 3000000)
			{
				m_nLastDSKSave = nNow;
				SaveDisks (FALSE);
			}
		}

		// CP/M de LEC en marcha: la tecla de borrar hace de retroceso
		m_Keyboard.SetBackspaceAsLeft (m_pSpectrum->IsLECInUse ());

		// El aviso de cmdline.txt se mantiene unos 10 s aunque salgan otros
		// mensajes al arrancar (teclado o ratón conectado, red...): cuando
		// acaba otro mensaje, vuelve a mostrarse durante lo que le quede
		if (m_nWarningFrames > 0)
		{
			m_nWarningFrames--;
			if (m_nMessageFrames <= 1 && m_nWarningFrames > 0)
			{
				ShowMessage (m_OptionWarning);
				m_nMessageFrames = m_nWarningFrames;
			}
		}

		if (m_nMessageFrames > 0)
		{
			m_nMessageFrames--;
		}

		// Si la emulación va con más de un cuadro de retraso (por ejemplo, porque
		// la Pi no da abasto con las scanlines), no se muestra este cuadro: así la
		// velocidad del Spectrum, y la del teclado, se mantienen
		u64 nNowNs = CTimer::GetClockTicks64 () * 1000;
		u64 nFrameNs = m_pMachine->GetFrameNs ();
		boolean bLate =    !bAccelerating && m_nNextFrameTime != 0
				&& nNowNs > m_nNextFrameTime + nFrameNs;

		if (bLate && m_nSkippedFrames < 4)
		{
			m_nSkippedFrames++;
		}
		else if (!bAccelerating || (m_nFrames % ACCEL_PRESENT_EVERY) == 0)
		{
			m_nSkippedFrames = 0;
			// El aviso y el panel de Alt+D no deben quedarse en la imagen del
			// Spectrum: al abrir el menú (o una operación larga) esa imagen se
			// congela como fondo, y un aviso más corto dejaría a la derecha los
			// restos del anterior. Se guardan las líneas que van a ocupar, se
			// pinta, se muestra (ShowFrame la copia o la escala al momento) y
			// se reponen: solo esas líneas, no la imagen entera. Los indicadores
			// (pequeños) siguen en la imagen, como siempre
			TPixel *pScreen = m_pMachine->GetScreenBuffer ();
			DrawIndicators (pScreen);
			int Band[2][2];
			unsigned nBands = 0;
			if (m_nMessageFrames > 0)
			{
				MessageRows (&Band[nBands][0], &Band[nBands][1]);
				nBands++;
			}
			if (m_bKeyDebug)
			{
				KeyDebugRows (&Band[nBands][0], &Band[nBands][1]);
				nBands++;
			}
			TPixel *pSave = m_pOverlay;		// libre mientras se emula
			for (unsigned i = 0; i < nBands; i++)
			{
				if (Band[i][0] < 0) Band[i][0] = 0;
				if (Band[i][1] > SCREEN_HEIGHT) Band[i][1] = SCREEN_HEIGHT;
				if (Band[i][1] < Band[i][0]) Band[i][1] = Band[i][0];
				unsigned nPixels = (Band[i][1] - Band[i][0]) * SCREEN_WIDTH;
				memcpy (pSave, pScreen + Band[i][0] * SCREEN_WIDTH, nPixels * sizeof (TPixel));
				pSave += nPixels;
			}
			DrawMessageText (pScreen);
			if (m_bKeyDebug)
			{
				DrawKeyDebug (pScreen);
			}
			// Las líneas de 512: las de los avisos se ven de la imagen normal
			TWideLines *pWide = m_pTestWide != 0 ? m_pTestWide : m_pMachine->GetWideLines ();
			if ((pWide != 0) != (m_Video.IsWideMode () != 0))
			{
				// la imagen, preparada para ellas solo con un Timex (o test512)
				SetWideMode (pWide != 0);
			}
			u8 SavedWide[SCREEN_HEIGHT];
			if (pWide != 0)
			{
				memcpy (SavedWide, pWide->Wide, sizeof SavedWide);
				for (unsigned i = 0; i < nBands; i++)
				{
					memset (pWide->Wide + Band[i][0], 0, Band[i][1] - Band[i][0]);
				}
			}
			ShowFrame (pScreen, pWide);
			if (pWide != 0)
			{
				memcpy (pWide->Wide, SavedWide, sizeof SavedWide);
			}
			pSave = m_pOverlay;			// en el mismo orden en que se guardaron
			for (unsigned i = 0; i < nBands; i++)
			{
				unsigned nPixels = (Band[i][1] - Band[i][0]) * SCREEN_WIDTH;
				memcpy (pScreen + Band[i][0] * SCREEN_WIDTH, pSave, nPixels * sizeof (TPixel));
				pSave += nPixels;
			}
		}

		if (!bAccelerating)
		{
			WaitFrame ();
		}
		else
		{
			m_nNextFrameTime = 0;
		}
	}

	return ShutdownHalt;
}
