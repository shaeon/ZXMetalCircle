//
// samcoupe.h - El SAM Coupé (Miles Gordon Technology, 1989)
//
// Otra máquina, como el ZX81 y el Jupiter Ace: su Z80 (z80cpp) a 6 MHz, 256K
// o 512K de RAM en páginas de 16K, 32K de ROM y su ASIC, que hace la imagen,
// las interrupciones, el teclado y la paginación. Por dentro (lo que sabemos
// de sus tiempos es de SimCoupe, de Simon Owen y otros):
//
//  - El cuadro: 384 t-states x 312 líneas = 119808 (50,08 Hz). La INT del
//    cuadro, al principio (128 t-states); la de línea (puerto F9), al empezar
//    la línea que se pida (0-191).
//  - La imagen: 256 x 192 (512 x 192 en el modo 3), 16 colores a la vez de 128.
//    Cada celda de 8 t-states son 8 píxeles (16 en el modo 3). Va 64 t-states
//    por detrás: la línea L empieza a verse en L x 384 + 64.
//      modo 1: el del Spectrum; modo 2: igual, con un atributo por línea;
//      modo 3: 512 x 192 con 4 colores; modo 4: 256 x 192 con 16 colores.
//  - La memoria: cuatro zonas de 16K. A y B, por LMPR (FA); C y D, por HMPR
//    (FB). La ROM 0 va en A y la ROM 1 en D, si LMPR lo dice.
//  - La espera: el ASIC deja la RAM interna a la CPU uno de cada 8 t-states
//    mientras dibuja la imagen y uno de cada 4 en el borde o con la pantalla
//    apagada; en el modo 1, además, en franjas como las del Spectrum. La ROM,
//    sin espera. Los puertos del ASIC (F8-FF), uno de cada 8.
//  - El sonido: el SAA1099 (saa1099.h; puerto FF, y con A8, el registro) y el
//    altavoz (el bit 4 de FE). Y dos ampliaciones: el SID (samsid.h; puerto D4)
//    y el Blue Alpha Sampler (bluealpha.h; 7C7F-7F7F).
//  - El ratón: en la fila del teclado FFFE, nueve lecturas seguidas dan los
//    botones y lo que se ha movido, de cuatro en cuatro bits; a los 38 us sin
//    leer, vuelve a empezar.
//  - MIDI Out: el puerto FD. Cada byte tarda 320 us; mientras, el bit 1 de
//    LPEN está a 1, y al acabar da una INT (el bit 4 de F9). MIDI In no hay.
//  - Los disquetes: dos unidades de 3,5", cada una con su VL1772 (wd1772.h) en
//    los puertos E0-E7 y F0-F7 (A2 es la cara). En lugar de la segunda puede
//    ir un Atom Lite (atomlite.h), con su ROM, que arranca de él.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _zx_samcoupe_h
#define _zx_samcoupe_h

#include "machinebase.h"
#include "machine.h"
#include "audiomixer.h"
#include "z80.h"
#include "z80operations.h"
#include "debugtarget.h"
#include "wd1772.h"
#include "atomlite.h"
#include "saa1099.h"
#include "samsid.h"
#include "bluealpha.h"
#include "tape.h"
#include "tapedeck.h"
#include "earinput.h"
#include "zxkeyboard.h"

#define SAM_CLOCK		6000000
#define SAM_LINE_TSTATES	384
#define SAM_LINES		312
#define SAM_FRAME_TSTATES	(SAM_LINE_TSTATES * SAM_LINES)	// 119808
#define SAM_TOP_LINES		68		// líneas de borde antes de la imagen
#define SAM_SCREEN_LINES	192
#define SAM_CELL_TSTATES	8		// 8 píxeles (16 en el modo 3)
#define SAM_CELLS		(SAM_LINE_TSTATES / SAM_CELL_TSTATES)	// 48: 8 + 32 + 8
#define SAM_BORDER_CELLS	8		// a cada lado
#define SAM_VIDEO_DELAY		64		// lo que va la imagen por detrás
#define SAM_INT_TSTATES		128
#define SAM_ASIC_STARTUP	291675		// t-states del ASIC dormido al encender (~49 ms)

#define SAM_ROM_SIZE		0x8000
#define SAM_PAGE_SIZE		0x4000
#define SAM_PAGES		32		// 512K
#define SAM_PAGES_PER_MB	64
#define SAM_MAX_EXT_MB		4		// la externa: cartuchos de 1 MB, hasta cuatro
#define SAM_DRIVES		2
#define SAM_MIDI_BUFFER		256		// bytes sin recoger (potencia de 2)

// El teclado del SAM: 9 filas (la 8 son CONTROL y los cursores), 1 = pulsada.
// Lo del PC llega por aquí (CHostInput) y va tecla a tecla a las del SAM; lo
// demás (el teclado del GPIO, los mandos y lo que se teclea solo) viene de la
// matriz del Spectrum, y se traduce con sus combinaciones: SYMBOL SHIFT y una
// tecla dan el mismo signo que en el Spectrum; CAPS SHIFT + 5-8, los cursores,
// + 0 DELETE, + 1 EDIT, + 2 CAPS, + 3 TAB, + 4 INV y + ESPACIO, ESC; y con los
// dos a la vez, un número es F0-F9 y una letra, con CONTROL.
//
// Los joysticks del SAM son teclas: el 1, 6 izquierda, 7 derecha, 8 abajo, 9
// arriba y 0 disparo; el 2, de la 1 a la 5. El Sinclair 1 y el 2 son esos
// mismos; los que en el Spectrum van por un puerto (Kempston, Fuller y Timex),
// el del jugador, o el otro si lo tiene cogido el Sinclair del compañero. Los
// cursores del PC son teclas, salvo con cursors=joystick (Alt+F4): entonces
// mueven el del jugador 1, con las teclas de disparo de siempre.
class CSAMKeyboard : public CMachineInput
{
public:
	CSAMKeyboard (CZXKeyboard *pKeyboard);

	// CMachineInput (contexto del manejador USB)
	void SetPCKeys (u8 nModifiers, const u8 RawKeys[6]) override;
	void ReleasePCKeys (void) override;
	void SetCaptured (boolean bCaptured) override;
	void ReleaseAll (void) override;
	boolean IsRAltFire (void) const override
		{ return CursorsAreJoystick () && m_pKeyboard->GetEffectiveRole (RoleKeyAltGr) == KeyRoleFire; }

	// Las 9 filas ahora mismo (1 = pulsada)
	void Read (u8 Matrix[9]) const;
	// Una matriz de 8x5 del Spectrum, con sus combinaciones, a la del SAM
	static void FromSpectrum (const u8 Spectrum[8], u8 Matrix[9]);
	// A qué joystick del SAM (0 o 1) va cada jugador
	unsigned JoystickOf (unsigned nPlayer) const;
	boolean CursorsAreJoystick (void) const
		{ return m_pKeyboard->GetCursorMode () == CursorJoystickOnly && m_pKeyboard->GetJoystickMode () != JoystickNone; }

private:
	TJoystickMode PlayerMode (unsigned nPlayer) const
		{ return nPlayer == 0 ? m_pKeyboard->GetJoystickMode () : m_pKeyboard->GetJoystickMode2 (); }
	static void PressJoystick (u8 Matrix[9], unsigned nJoystick, u8 nState);	// (bits JOY_*)

	CZXKeyboard *m_pKeyboard;
	volatile u8 m_PC[9];
};

class CSAMCoupe final : public Z80operations, public CMachine, public CDebugTarget
{
public:
	CSAMCoupe (CZXKeyboard *pKeyboard);
	~CSAMCoupe (void);

	// La ROM (32K; se copia). Con reset
	void SetROM (const u8 *pROM)		{ SetROM (pROM, TRUE); }
	// (bPowerOn a FALSE: solo la cambia, sin reset)
	void SetROM (const u8 *pROM, boolean bPowerOn);
	boolean HasROM (void) const		{ return m_bROM; }
	// 256 o 512 (KB). Apaga y enciende
	void SetRAMSize (unsigned nKB);
	unsigned GetRAMSize (void) const	{ return m_nPages * 16; }
	// La externa, de 0 a 4 MB (sin memoria para ella, 0). Apaga y enciende
	void SetExternalRAM (unsigned nMB);
	unsigned GetExternalRAM (void) const	{ return m_nExtPages / SAM_PAGES_PER_MB; }
	// FALSE (por defecto): a 50 Hz justos; TRUE: a sus 6 MHz (50,08)
	void SetExactSpeed (boolean bExact)	{ m_bExactSpeed = bExact; ConfigureAudio (); }
	boolean IsExactSpeed (void) const	{ return m_bExactSpeed; }

	// CMachine
	const char *GetName (void) const override	{ return "SAM Coupé"; }
	const char *GetShortName (void) const override	{ return "SAM"; }
	unsigned GetClockFreq (void) const override
		{ return m_bExactSpeed ? SAM_CLOCK : SAM_FRAME_TSTATES * 50; }
	unsigned GetFrameTstates (void) const override	{ return SAM_FRAME_TSTATES; }
	boolean IsAccelerating (void) const override
		{ return (m_bDiskAccel && IsDiskBusy ()) || (m_TapeMode != TapeModeNormal && m_pTape != 0 && m_pTape->IsPlaying ()); }
	CMachineInput *GetInput (void) override		{ return &m_Keyboard; }
	const TFileType *GetFileTypes (void) const override;
	// Snapshots: el .ssn, un formato nuestro (samstate.cpp, docs/14_sam_snapshot.md)
	unsigned GetStateFormats (void) const override	{ return 1; }
	const char *GetStateExt (unsigned nFormat) const override	{ return "ssn"; }
	const char *LoadState (const u8 *pData, unsigned nSize, const char *pFileName) override;
	const char *CanSaveState (void) const override;
	unsigned SaveState (unsigned nFormat, u8 *pBuffer, unsigned nBufferSize) override;
	// Los disquetes no van en el snapshot, solo su nombre ("": uno nuevo). Lo
	// pone quien los lee de la SD antes de grabarlo, y al cargarlo mira qué
	// unidades llevaban uno, y cuál
	boolean SetDiskName (unsigned nUnit, const char *pPath);
	const char *GetDiskName (unsigned nUnit) const	{ return m_DiskName[nUnit]; }
	boolean IsDiskWanted (unsigned nUnit) const	{ return m_bDiskWanted[nUnit]; }
	void RunFrame (void) override;
	void Reset (void) override;		// (el botón: la RAM se queda)
	void PowerOn (void);			// (con la RAM como al encender)
	unsigned GetResetCount (void) const override	{ return m_nResets; }

	// El botón BREAK: una NMI. La ROM para el programa y vuelve al BASIC, si el
	// programa no ha puesto su propia rutina
	void PressBreak (void)				{ m_CPU.triggerNMI (); }

	// Las ampliaciones de sonido. Sin reset
	void SetSID (boolean bOn, boolean b8580);
	void SetBlueAlpha (boolean bOn);

	// Los disquetes (0 y 1). InsertDisk da 0 o el error (N_)
	// (bProgram: no es un disco, sino un programa que arranca solo, un .sbt)
	const char *InsertDisk (unsigned nUnit, const u8 *pData, unsigned nSize, boolean bProgram = FALSE);
	boolean InsertBlankDisk (unsigned nUnit);
	void EjectDisk (unsigned nUnit);
	boolean HasDisk (unsigned nUnit) const		{ return nUnit < SAM_DRIVES && m_pDisk[nUnit] != 0; }
	CRawFloppy *GetDisk (unsigned nUnit)		{ return m_pDisk[nUnit]; }
	boolean IsDiskSpinning (void) const;		// el motor, con un disco dentro
	boolean IsDiskBusy (void) const;		// en uso (hace menos de 0,3 s)
	// El Atom Lite: con una tarjeta, va en lugar de la segunda disquetera (que
	// se saca antes). Sin reset
	CAtomLite *GetAtomLite (void)			{ return &m_AtomLite; }
	boolean HasAtomLite (void) const		{ return m_AtomLite.HasDisk (); }
	// El nombre de su imagen, para los snapshots, como el de los disquetes
	boolean SetAtomName (const char *pPath);
	const char *GetAtomName (void) const		{ return m_AtomName; }
	// Reset, y F9 (BOOT) pulsada hasta que se mueva el disco: arranca de él
	// (y hasta entonces el Atom Lite no contesta: la suya iría al disco duro)
	void BootDisk (void);
	// El DOS para los discos que no lo llevan (0: ninguno, y la ROM dice «No
	// DOS», como la de verdad): al ir a decirlo, se cambia el disco por uno
	// con él, se repite el arranque y se devuelve el suyo
	void SetBootDOS (const u8 *pCode, unsigned nSize, const char *pName);
	// Las cintas (samtape.cpp): la del Spectrum, que es de quien llama. UseTape,
	// al pasar a esta máquina (el reloj de la cinta es el suyo)
	void SetTape (CTape *pTape);
	void UseTape (void);
	void SetTapeMode (TTapeMode Mode)		{ m_TapeMode = Mode; }
	void SetSaveHandler (CTapeSaveHandler *pHandler)	{ m_pSaveHandler = pHandler; }	// 0: SAVE «al aire»
	void SetEarInput (CEarInput *pEarInput)		{ m_pEarInput = pEarInput; m_Audio.SetEarInput (pEarInput); }
	void TapePlay (void);
	void TapeStop (void);				// a mano
	void TapeInserted (void);			// (o rebobinada)

	// MIDI Out: los bytes que ha mandado, para sacarlos fuera (SetMIDIOut: si
	// hay por dónde). El SAM los da por enviados igual
	void SetMIDIOut (boolean bOn)			{ m_bMIDIOut = bOn; m_nMIDIOut = m_nMIDIIn; }
	unsigned ReadMIDI (u8 *pBuffer, unsigned nMax);
	void SetDiskAcceleration (boolean bOn)		{ m_bDiskAccel = bOn; }
	boolean GetDiskAcceleration (void) const	{ return m_bDiskAccel; }

	TPixel *GetScreenBuffer (void) override		{ return m_pFront; }
	TWideLines *GetWideLines (void) override	{ return m_pFrontWide; }
	CAudioMixer *GetAudio (void) override		{ return &m_Audio; }
	u8 ReadMemory (u16 nAddress) const override	{ return m_pRead[nAddress >> 14][nAddress & 0x3FFF]; }
	void WriteMemory (u16 nAddress, u8 nValue) override;

	// Z80operations
	uint8_t fetchOpcode (uint16_t address) override;
	uint8_t peek8 (uint16_t address) override;
	void poke8 (uint16_t address, uint8_t value) override;
	uint16_t peek16 (uint16_t address) override;
	void poke16 (uint16_t address, RegisterPair word) override;
	uint8_t inPort (uint16_t port) override;
	void outPort (uint16_t port, uint8_t value) override;
	void addressOnBus (uint16_t address, int32_t wstates) override	{ m_nTstates += wstates; }
	void interruptHandlingTime (int32_t wstates) override		{ m_nTstates += wstates; }
	bool isActiveINT (void) override;
	uint8_t breakpoint (uint16_t address, uint8_t opcode) override;

	// CDebugTarget (el depurador de la web)
	const Z80Regs *DebugCPU (void) const override	{ return &m_CPU; }
	Z80Regs *DebugCPUWrite (void) override		{ return &m_CPU; }
	const char *DebugModelName (void) const override	{ return GetName (); }
	int DebugTstate (void) const override		{ return m_nTstates; }
	unsigned DebugFrameTstates (void) const override	{ return SAM_FRAME_TSTATES; }
	unsigned DebugLineTstates (void) const override	{ return SAM_LINE_TSTATES; }
	int DebugFirstPaperTstate (void) const override
		{ return SAM_TOP_LINES * SAM_LINE_TSTATES + SAM_VIDEO_DELAY + SAM_BORDER_CELLS * SAM_CELL_TSTATES; }
	unsigned DebugFrameCount (void) const override	{ return m_nDebugFrames; }
	boolean DebugIsFrameOpen (void) const override	{ return m_bFrameOpen; }
	uint8_t DebugPeek (uint16_t nAddress) const override	{ return ReadMemory (nAddress); }
	void DebugPoke (uint16_t nAddress, int nBank, uint8_t nValue) override;
	// (las páginas de la externa, detrás de las suyas)
	int DebugBank (uint16_t nAddress) const override	{ return BankOfSection (nAddress >> 14); }
	unsigned DebugBankCount (void) const override	{ return m_nPages + m_nExtPages; }
	uint8_t DebugBankPeek (unsigned nBank, uint16_t nOffset) const override
		{ const u8 *p = DebugPage (nBank); return p != 0 ? p[nOffset & 0x3FFF] : 0xFF; }
	unsigned DebugRegions (TDebugRegion *pRegions, unsigned nMax) const override;
	void DebugAttach (CDebugControl *pDebug) override	{ m_pDebug = pDebug; }
	void DebugWatch (CDebugControl *pWatch) override	{ m_pWatch = pWatch; }
	unsigned DebugJSON (char *pBuffer, unsigned nSize) const override;
	static uint16_t DebugReg (unsigned nReg, void *pParam);
	static const char *DebugPortName (uint16_t nPort, unsigned nKind, uint8_t nValue, void *pParam);

	// Para las pruebas
	Z80Core<CSAMCoupe> *GetCPU (void)	{ return &m_CPU; }
	CSAMKeyboard *GetSAMKeyboard (void)	{ return &m_Keyboard; }
	int GetTstates (void) const		{ return m_nTstates; }
	void SetTstates (int nTstates)		{ m_nTstates = nTstates; m_nLineStart = 0; m_bLineVisible = FALSE; }
	u8 *GetPage (unsigned nPage)		{ return m_pRAM + nPage * SAM_PAGE_SIZE; }
	unsigned GetMode (void) const		{ return ((m_nVMPR >> 5) & 3) + 1; }
	u8 GetPalette (unsigned nIndex) const	{ return m_CLUT[nIndex & 15]; }
	static u32 ColorRGB (u8 nColor);	// uno de los 128, en RGB de 24 bits

private:
	void ConfigureAudio (void);
	void UpdatePaging (void);
	void ConfigureExternalRAM (unsigned nMB);
	int BankOfSection (unsigned nSection) const
		{ int n = m_nSection[nSection]; return n < SectionExt ? n : (int) m_nPages + n - SectionExt; }
	u8 *DebugPage (unsigned nBank) const
		{ return   nBank < m_nPages ? m_pRAM + nBank * SAM_PAGE_SIZE
			 : nBank < m_nPages + m_nExtPages ? m_pExtRAM + (nBank - m_nPages) * SAM_PAGE_SIZE : 0; }
	void UpdateContention (void);
	u8 Status (void) const;			// el puerto F9 (las INT, a 0 las que hay)
	u8 IntStatus (void) const;		// (lo mismo, para integrarlo en el Z80)
	void WaitRAM (uint16_t nAddress);	// la espera de la RAM (con el acceso a los 2 t-states)
	void WriteRAM (uint16_t nAddress, u8 nValue);
	boolean IsScreenOff (void) const	{ return (m_nBorder & 0x80) && (m_nVMPR & 0x40); }
	unsigned ScreenPage (void) const	{ return m_nVMPR & (m_nVMPR & 0x40 ? 0x1E : 0x1F); }
	const u8 *ScreenData (void) const;
	void RenderTo (int nTstates);		// dibuja hasta donde va el haz
	void RenderCells (unsigned nLine, unsigned nFrom, unsigned nTo);
	void FillCells (unsigned nLine, unsigned nFrom, unsigned nTo, TPixel nColor);
	void PixelCell (unsigned nLine, unsigned nCell, const TPixel Colors[8]);
	void WideCell (unsigned nLine, unsigned nCell, const TPixel Colors[16]);
	void ModeArtefact (u8 nNewVMPR);
	void OutBorder (u8 nValue);
	void RestoreBeeper (void);		// el altavoz, según el borde
	void OutVMPR (u8 nValue);
	void OutHMPR (u8 nValue);
	void AsicData (u8 Data[4]) const;	// lo que lee el ASIC ahora mismo
	void SetDisk (unsigned nUnit, CRawFloppy *pDisk);
	void RemoveBootDOS (void);
	u64 Now (void) const			{ return m_nFrameStart + m_nTstates; }
	void FindTapeROM (void);
	boolean IsTapeReady (void) const;	// puesta, parada y por leer
	void CountTapeRead (uint16_t nPort);
	void EndTapeFrame (void);
	boolean TapeTrap (uint16_t nAddress);
	boolean LoadTrap (void);
	boolean SaveTrap (void);
	u8 ReadMouse (void);			// el siguiente de sus nueve valores
	boolean IsMIDIBusy (void) const		{ return m_nTstates < m_nMIDIInt + MIDI_BUSY_TSTATES; }
	u8 LightPen (boolean bLine) const;	// los puertos F8 (LPEN) y 1F8 (HPEN)

private:
	CSAMKeyboard m_Keyboard;
	friend class Z80Core<CSAMCoupe>;
	Z80Core<CSAMCoupe> m_CPU;
	CDebugControl *m_pDebug;
	CDebugControl *m_pWatch;
	boolean m_bFrameOpen;
	unsigned m_nDebugFrames;
	CAudioMixer m_Audio;
	CSAA1099 m_SAA;
	CSAMSID m_SID;
	boolean m_bSID;
	CBlueAlpha m_BlueAlpha;
	boolean m_bBlueAlpha;

	u8 m_ROM[SAM_ROM_SIZE];
	u8 *m_pRAM;				// 512K
	u8 m_NoRead[SAM_PAGE_SIZE];		// lo que se lee donde no hay nada (FF)
	u8 m_NoWrite[SAM_PAGE_SIZE];		// y donde se escribe
	boolean m_bROM;
	unsigned m_nPages;			// 16 o 32
	u8 *m_pExtRAM;				// la externa (0: no hay)
	unsigned m_nExtPages;
	boolean m_bExactSpeed;

	// las cuatro zonas de 16K
	const u8 *m_pRead[4];
	u8 *m_pWrite[4];
	int m_nSection[4];			// la página de RAM, o SectionROM0...
	boolean m_bWait[4];			// es RAM interna (con espera)
	enum { SectionROM0 = 100, SectionROM1, SectionExt = 0x200 };	// (y la página de la externa)

	// los registros del ASIC
	u8 m_nLMPR, m_nHMPR, m_nVMPR, m_nLEPR, m_nHEPR;
	u8 m_nBorder, m_nLine, m_nAttr, m_nHPEN;
	u8 m_CLUT[16];
	TPixel m_Color[16];			// los de la CLUT, ya en RGB565
	TPixel m_RGB[128];

	int m_nTstates;				// del cuadro
	u64 m_nFrameStart;			// los de los cuadros de antes (el disco)
	CWD1772 m_FDC1, m_FDC2;
	CWD1772 *m_pFDC[SAM_DRIVES];
	CRawFloppy *m_pDisk[SAM_DRIVES];
	CAtomLite m_AtomLite;
	char m_AtomName[512];
	char m_DiskName[SAM_DRIVES][512];	// (como MENU_PATH_LEN)
	boolean m_bDiskWanted[SAM_DRIVES];
	boolean m_bDiskAccel;
	CRawFloppy *m_pBootDOS;
	boolean m_bBootDOSIn;			// está puesto en la unidad 1
	u16 m_nROMBoot;				// BOOTEX, en la ROM (0: no se conoce)
	unsigned m_nBootFrames;			// los que quedan para que arranque el disco
	// las cintas
	CTape *m_pTape;
	CEarInput *m_pEarInput;
	CTapeSaveHandler *m_pSaveHandler;
	TTapeMode m_TapeMode;
	boolean m_bTapeHeld;			// parada a mano: no arranca sola
	unsigned m_nTapeFrames;			// para arrancarla o pararla
	unsigned m_nTapeReads;			// lecturas de un cargador en este cuadro
	u16 m_nTapePC, m_nTapePort;		// la última
	u8 m_TapeRegs[6];
	u16 m_nROMLoadStart, m_nROMLoadExit, m_nROMLoadFail, m_nROMSave;	// (0: no se conocen)
	// el ratón
	CZXKeyboard *m_pPorts;			// (de donde salen sus movimientos)
	u64 m_nMouseAt;				// la última lectura
	unsigned m_nMouseByte;			// cuál toca (0-8)
	u8 m_Mouse[9];
	int m_nMouseX, m_nMouseY;		// lo recorrido que ya se ha contado
	int m_nMouseReadX, m_nMouseReadY;	// lo que se está contando ahora
	// el MIDI
	enum { MIDI_BUSY_TSTATES = 192, MIDI_IDLE = -1000000 };
	int m_nMIDIInt;				// la INT del byte que sale (t-state del cuadro), o MIDI_IDLE
	boolean m_bMIDIOut;
	u8 m_MIDI[SAM_MIDI_BUFFER];
	volatile unsigned m_nMIDIIn, m_nMIDIOut;	// (lo recoge el núcleo 0)
	int m_nAsicWake;			// el ASIC despierta en este t-state (contando desde este cuadro)
	u8 m_Keys[9];				// el teclado, leído hace poco (cada milisegundo)
	int m_nKeysAt;
	unsigned m_nResets;
	unsigned m_nFlash;
	boolean m_bFlash;

	// la espera de la RAM ahora: 4T siempre, o la de la imagen
	boolean m_bWaitScreen;			// se dibuja: 8T en la imagen
	boolean m_bWaitMode1;			// y las franjas del modo 1
	int m_nLineStart;			// el principio de la línea de m_nTstates
	boolean m_bLineVisible;

	// la imagen: por dónde va
	unsigned m_nDrawLine, m_nDrawCell;
	TPixel *m_pFront, *m_pBack;
	TWideLines *m_pFrontWide, *m_pBackWide;
};

#endif
