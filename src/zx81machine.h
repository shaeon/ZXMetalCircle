//
// zx81machine.h - El Sinclair ZX81 de verdad (fase Z1, ver guia-zx81.md)
//
// La primera máquina que no es un Spectrum: su propio Z80 (el mismo z80cpp),
// su memoria (ROM de 8K y de 1K a 48K de RAM) y su «ULA», que no lee la
// memoria por su cuenta: la imagen la hace la CPU. Al leer una instrucción
// (M1) por encima de 0x8000 con el bit 6 a 0, la ULA le da un NOP y se queda
// con el byte como carácter; su dibujo sale de la ROM (I x 256 + código x 8 +
// contador de línea). La INT llega con el bit 6 de R; la HSYNC, cada 207
// t-states; la VSYNC empieza con un IN del puerto FE y acaba con cualquier
// OUT; OUT FE y OUT FD encienden y apagan el generador de NMI (modo SLOW), que
// mete sus estados de espera.
//
// Todo eso, ciclo a ciclo, y el «televisor» que busca las sincronías para
// colocar las líneas, es el de picozx81 (Ian Jordan, GPL 2 o posterior), que
// viene de sz81/z81 (Russell Marks) y de EightyOne. Así salen solos la alta
// resolución, las pantallas de más de 32x24 y el parpadeo del modo FAST.
//
// La imagen: el área de 320x240 del televisor queda en (32, 32) de la nuestra
// de 384x304, con los 256x192 de siempre donde el papel del Spectrum.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _zx_zx81machine_h
#define _zx_zx81machine_h

#include "zx8xtapeout.h"
#include "machinebase.h"
#include "machine.h"
#include "audiomixer.h"
#include "z80.h"
#include "z80operations.h"
#include "zxprinter.h"
#include "debugtarget.h"

// El gris del televisor sin sincronía (BlankScreen)
#define ZX81_NOSYNC_RGB		0xA0A0A0

class CZXKeyboard;

// Los ficheros de LOAD y SAVE (fase Z3): los da quien tenga la tarjeta (el
// kernel; las pruebas, el disco del PC). Los nombres, ya en ASCII.
class CZX8xFiles
{
public:
	virtual ~CZX8xFiles (void) {}
	// LOAD "nombre": el fichero (con su extensión); los bytes leídos (hasta
	// nMax) o -1 si no está
	virtual int Load (const char *pName, u8 *pBuffer, unsigned nMax) = 0;
	// LOAD "" (o el ZX80 de 4K, que no tiene nombres): la «cinta» puesta,
	// el último programa elegido; -1 si no hay
	virtual int LoadTape (u8 *pBuffer, unsigned nMax, boolean *pP81) = 0;
	// SAVE "nombre": FALSE si no se pudo
	virtual boolean Save (const char *pName, const u8 *pData, unsigned nSize) = 0;
};

#define ZX81_CLOCK		3250000		// 6,5 MHz / 2
#define ZX81_LINE_TSTATES	207
#define ZX81_LINES_PAL		310		// 64170 t-states: 50,65 cuadros por segundo
#define ZX81_LINES_NTSC		262		// 54234: 59,93
#define ZX81_FRAME_TSTATES	(ZX81_LINE_TSTATES * ZX81_LINES_PAL)

#define ZX81_ROM_SIZE_8K	0x2000
#define ZX80_ROM_SIZE_4K	0x1000

// La placa: la del ZX81, o la del ZX80 (sin generador de NMI: solo modo
// FAST; su imagen la hacen unos biestables con la INT y los IN/OUT) con su
// ROM de 4K o con la de 8K (la del ZX81, que se vendió para ponérsela)
enum TZX8xBoard		// (en el orden de OtherModelList, machine.h)
{
	BoardZX80,
	BoardZX80ROM8K,
	BoardZX81
};

class CZX81Machine final : public Z80operations, public CMachine, public CDebugTarget
{
public:
	CZX81Machine (CZXKeyboard *pKeyboard);
	~CZX81Machine (void);

	// La placa (con reset); la ROM, de 8K o de 4K con el ZX80 (se copia); y
	// la RAM, en KB: 1, 2, 3, 4, 16 (la habitual), 32 o 48. Con reset
	void SetBoard (TZX8xBoard Board);
	TZX8xBoard GetBoard (void) const	{ return m_Board; }
	boolean IsZX80 (void) const		{ return m_Board != BoardZX81; }
	void SetROM (const u8 *pROM);
	boolean HasROM (void) const		{ return m_bROM; }
	void SetRAMSize (unsigned nKB);
	unsigned GetRAMSize (void) const	{ return m_nRAMKB; }
	// El puente de 50/60 Hz de la placa (el bit 6 del puerto FE: la ROM lo
	// mira al arrancar y hace 310 o 262 líneas). Con reset
	void SetNTSC (boolean bNTSC);
	boolean IsNTSC (void) const		{ return m_bNTSC; }
	// FALSE (por defecto): a 50 o 60 Hz justos (1,3 % más despacio a 50 Hz,
	// 0,1 % más deprisa a 60), sin tirones; TRUE: a los 3,25 MHz del de
	// verdad (50,65 o 59,93 cuadros por segundo)
	void SetExactSpeed (boolean bExact);
	boolean IsExactSpeed (void) const	{ return m_bExactSpeed; }
	// La retención vertical del televisor (el mando V-HOLD): FALSE (por
	// defecto), fija: engancha con cuadros de 310 (o 262) líneas ±25, de
	// 46,5 a 55 Hz; TRUE, automática: si llegan sincronías verticales
	// regulares fuera de ese margen (QS Defenda: 354 líneas, 44 Hz), lo
	// centra en ellas, como quien gira el mando, y vuelve al de siempre
	// cuando el programa vuelve a 50 Hz. Sin reset
	void SetVHoldAuto (boolean bAuto);
	int GetVHoldLines (void) const		{ return m_nVHoldCenter; }	// (el centro del margen)

	// Alta resolución y gráficos (fase Z4a; como picozx81, que viene de sz81
	// y EightyOne). Todo con reset:
	//  - WRX: con I fuera de la ROM, el dibujo de cada carácter sale de la
	//    RAM, de I:R (la dirección del refresco). Automática: solo con 2K o
	//    menos (donde no estorba), como en picozx81
	//  - RAM baja: 8K de RAM en 0x2000-0x3FFF (la usan el CHR$128 y algunos
	//    programas WRX)
	//  - M1NOT: se puede ejecutar código en 0x8000-0xBFFF (con 32K o 48K;
	//    no con el QS UDG, que está en 0x8400)
	//  - tarjetas de caracteres: CHR$128 (128 caracteres en la RAM baja, con
	//    I impar) y QS UDG de Quicksilva (1K de RAM en 0x8400: al escribir en
	//    ella sustituye a los caracteres de la ROM)
	enum TWRX { WRXAuto, WRXOn, WRXOff };
	enum TCharBoard { CharNone, CharCHR128, CharQSUDG };
	void SetHiRes (TWRX WRX, boolean bLowRAM, boolean bM1NOT, TCharBoard Board);
	boolean IsWRX (void) const		{ return m_bWRX; }
	boolean IsLowRAM (void) const		{ return m_bLowRAM; }
	boolean IsM1NOT (void) const		{ return m_bM1NOT; }
	TCharBoard GetCharBoard (void) const	{ return m_CharBoard; }
	boolean IsQSUDGEnabled (void) const	{ return m_bQSEnabled; }

	// Sonido (fase Z4b; como picozx81): el ZX81 no tiene; se le ponía un AY
	// en una tarjeta. ZON X-81 de Bi-Pak (puertos: 0xBF, 0xCF o 0xDF eligen
	// el registro y 0x0F o 0x1F lo escriben; a 1,625 MHz) o la de Quicksilva
	// (en la memoria: 0x7FFF elige y 0x7FFE escribe; a 812,5 kHz). Y el
	// sonido del televisor: la VSYNC se oye (el IN del puerto FE la empieza
	// y cualquier OUT la acaba). Sin reset
	enum TSoundBoard { SoundNone, SoundZONX, SoundQuicksilva };
	void SetSound (TSoundBoard Board, boolean bTV);
	TSoundBoard GetSoundBoard (void) const	{ return m_SoundBoard; }
	boolean IsTVSound (void) const		{ return m_bTVSound; }
	CAY8912 *GetAY (void)			{ return &m_AY; }

	// La impresora ZX Printer (fase Z5a; puerto FB). Lo impreso se queda en
	// su papel aunque se haga reset (como en la de verdad), hasta que se
	// arranca (CZXPrinter::Tear). Sin reset
	void SetPrinter (boolean bOn)		{ m_bPrinter = bOn; }
	boolean HasPrinter (void) const		{ return m_bPrinter; }
	CZXPrinter *GetPrinter (void)		{ return &m_Printer; }

	// Chroma 81 / Chroma 80 de Paul Farrow (fase Z5b; como picozx81): color.
	// Con 48K y la RAM baja (la del interfaz; el kernel los pone). Se ve en
	// el puerto 7FEF (al leer: 0x02, está); al escribir, el bit 5 lo enciende,
	// el 4 elige el modo y los bits 0-3 son el borde. Cada carácter lleva un
	// byte de color (tinta abajo, papel arriba, con los 16 del Spectrum):
	// modo 1, el «fichero de atributos», el de la dirección del carácter que
	// se ejecuta (D_FILE + 0x8000); modo 0, por carácter, de la tabla de
	// 0xC000 (código x 8 + línea). Sin reset
	void SetChroma (boolean bOn)		{ m_bChroma = bOn; if (!bOn) m_nChromaMode = 0; }
	boolean HasChroma (void) const		{ return m_bChroma; }
	u8 GetChromaMode (void) const		{ return m_nChromaMode; }

	// LOAD y SAVE al instante, con trampas en la ROM (como picozx81): con
	// pFiles = 0, la ROM sigue a lo suyo (la cinta de verdad)
	void SetFiles (CZX8xFiles *pFiles)	{ m_pFiles = pFiles; }
	// bTrap TRUE (por defecto): el SAVE de la ROM, a la SD al momento;
	// FALSE (savetrap=0): lo hace la ROM, con las rayas en la tele, y no se
	// guarda (como en el Spectrum: sale por el sonido, para un casete de
	// verdad), salvo con bAlsoSD (zx81save=real): lo que sale se oye
	// (zx8xtapeout.h) y se guarda en .P (.O)
	void SetSaveTrap (boolean bTrap, boolean bAlsoSD = FALSE)
	{
		m_bSaveTrap = bTrap;
		m_bSaveAlsoSD = bAlsoSD;
		m_TapeOut.Reset ();
	}
	// Un programa cargado desde fuera (el navegador, la web): como si se
	// acabara de encender la máquina y de hacer LOAD, como en picozx81 (sus
	// registros y variables del sistema). bP81: con su nombre delante. Con
	// reset. FALSE si no es de esta ROM o no cabe
	boolean LoadProgram (const u8 *pData, unsigned nSize, boolean bP81);

	// Carga real (fase Z3b): LOAD sigue en la ROM, que lee la señal de la
	// cinta en el bit 7 del puerto FE, con su imagen (las rayas) y su sonido
	// (el del televisor, con SetTapeSound). La trampa de LOAD solo pone la
	// cinta: el programa (o la cinta puesta), con el nombre pedido delante
	// (como picozx81: loadp.c). SAVE sigue siendo al instante
	void SetRealLoad (boolean bReal)	{ m_bRealLoad = bReal; }
	boolean IsRealLoad (void) const		{ return m_bRealLoad; }
	boolean IsTapePlaying (void) const	{ return m_bTapePlaying; }
	// LOAD sin la cinta puesta (carga real, sin nombre): la ROM se queda
	// esperando la señal, como el de verdad, hasta que se elige un programa
	// (InsertTape) o BREAK
	boolean IsTapeWaiting (void) const	{ return m_bTapeWaiting; }
	void InsertTape (const u8 *pData, unsigned nSize, boolean bP81);
	// lo que lleva la cinta en marcha, de 0 a 100
	unsigned GetTapeProgress (void) const;

	// Los bytes de un TZX del ZX81 (bloque 0x19, datos generalizados: el
	// nombre y el programa, como van en la cinta); 0 si no tiene
	static unsigned TZXToBytes (const u8 *pTZX, unsigned nSize, u8 *pOut, unsigned nMax);

	// CMachine
	const char *GetName (void) const override;
	const char *GetShortName (void) const override;
	// El cuadro de 310 (o 262) líneas: a 50 (o 60) Hz justos, o al reloj de
	// verdad (SetExactSpeed)
	unsigned GetClockFreq (void) const override
		{ return m_bExactSpeed ? ZX81_CLOCK : GetFrameTstates () * (m_bNTSC ? 60 : 50); }
	unsigned GetFrameTstates (void) const override	{ return ZX81_LINE_TSTATES * m_nLines; }
	boolean IsAccelerating (void) const override	{ return FALSE; }
	CMachineInput *GetInput (void) override;
	const TFileType *GetFileTypes (void) const override;
	// Snapshots (fase Z3c): el .z81 de EightyOne (texto: [MACHINE], [CPU],
	// [ZX81], [MEMORY], [ADVANCED]...; lo demás se ignora al cargar)
	unsigned GetStateFormats (void) const override	{ return 1; }
	const char *GetStateExt (unsigned nFormat) const override	{ return "z81"; }
	const char *LoadState (const u8 *pData, unsigned nSize, const char *pFileName) override;
	const char *CanSaveState (void) const override	{ return 0; }
	unsigned SaveState (unsigned nFormat, u8 *pBuffer, unsigned nBufferSize) override;
	// La placa de un .z81 (MODEL y ROM), para ponerla antes de cargarlo
	static TZX8xBoard Z81Board (const u8 *pData, unsigned nSize);
	void RunFrame (void) override;
	void Reset (void) override;
	unsigned GetResetCount (void) const override	{ return m_nResets; }
	TPixel *GetScreenBuffer (void) override		{ return m_pFront; }
	CAudioMixer *GetAudio (void) override		{ return &m_Audio; }
	u8 ReadMemory (u16 nAddress) const override	{ return m_pPage[nAddress >> 10][nAddress & 0x3FF]; }
	void WriteMemory (u16 nAddress, u8 nValue) override;

	// Z80operations
	uint8_t fetchOpcode (uint16_t address) override;
	uint8_t peek8 (uint16_t address) override;
	void poke8 (uint16_t address, uint8_t value) override;
	uint16_t peek16 (uint16_t address) override;
	void poke16 (uint16_t address, RegisterPair word) override;
	uint8_t inPort (uint16_t port) override;
	void outPort (uint16_t port, uint8_t value) override;
	void addressOnBus (uint16_t address, int32_t wstates) override;
	void interruptHandlingTime (int32_t wstates) override;
	bool isActiveINT (void) override;
	uint8_t breakpoint (uint16_t address, uint8_t opcode) override;
	void execDone (void) override;
	boolean IntActive (int nRAdd);		// la INT, con R + nRAdd

	// CDebugTarget (el depurador de la web): como el Spectrum. La memoria,
	// por KB (ROM, sus ecos, RAM, sus ecos, RAM baja, QS UDG); sin bancos
	const Z80Regs *DebugCPU (void) const override	{ return &m_CPU; }
	Z80Regs *DebugCPUWrite (void) override		{ return &m_CPU; }
	const char *DebugModelName (void) const override	{ return GetName (); }
	int DebugTstate (void) const override		{ return m_nTstates; }
	unsigned DebugFrameTstates (void) const override	{ return GetFrameTstates (); }
	unsigned DebugLineTstates (void) const override	{ return ZX81_LINE_TSTATES; }
	int DebugFirstPaperTstate (void) const override	{ return -1; }
	unsigned DebugFrameCount (void) const override	{ return m_nDebugFrames; }
	boolean DebugIsFrameOpen (void) const override	{ return m_bFrameOpen; }
	uint8_t DebugPeek (uint16_t nAddress) const override	{ return ReadMemory (nAddress); }
	void DebugPoke (uint16_t nAddress, int nBank, uint8_t nValue) override;
	int DebugBank (uint16_t nAddress) const override	{ return -1; }
	unsigned DebugRegions (TDebugRegion *pRegions, unsigned nMax) const override;
	void DebugAttach (CDebugControl *pDebug) override	{ m_pDebug = pDebug; }
	void DebugWatch (CDebugControl *pWatch) override	{ m_pWatch = pWatch; }
	unsigned DebugJSON (char *pBuffer, unsigned nSize) const override;
	static uint16_t DebugReg (unsigned nReg, void *pParam);
	static const char *DebugPortName (uint16_t nPort, unsigned nKind, uint8_t nValue, void *pParam);
	static int DebugBankOf (uint16_t nAddress, void *pParam)	{ return -1; }

	// Para las pruebas
	Z80Core<CZX81Machine> *GetCPU (void)	{ return &m_CPU; }
	u64 GetFrameCount (void) const		{ return m_nFrames; }
	boolean IsNMIGenerator (void) const	{ return m_bNMIGenerator; }

private:
	void SetupMemory (void);
	void ResetULA (void);

	// la ULA y el televisor (picozx81: z80.c)
	void Advance (int nTstates, boolean bFourStates);
	void VSyncRaise (int nTstates);
	void VSyncLower (int nTstates);
	void AnyOut (int nTstates);
	void TakeNMIRequest (void);
	void CheckSync (int nInc);
	void CheckHSync (boolean bTolerance);
	void CheckVSync (boolean bTolerance);
	void NewScreen (void);
	void BlankScreen (void);
	void FillBlack (int x0, int y0, int x1, int y1);
	void DrawChar (u8 nCode, u16 nAddress);
	// LOAD y SAVE (picozx81: load_p y save_p)
	void TrapLoad (u16 nName);
	void TrapSave (u16 nName);
	void PutProgram (const u8 *pData, unsigned nSize, boolean bP81);
	unsigned NameToASCII (u16 nName, char *pBuffer, unsigned nSize);
	void SetError (u8 nCode);
	void StartTape (const u8 *pData, unsigned nSize, boolean bP81, u16 nName);
	int TapeBit (void);
	void TVSound (int nLevel);
	void ConfigureAudio (void);
	void AYWrite (u8 nValue);
	// el ZX80 (picozx81: execZX80)
	void ZX80Step (int nTstates, unsigned nM1Cycles, boolean bInt);

private:
	CZXKeyboard *m_pKeyboard;
	CZX8xFiles *m_pFiles;
	boolean m_bSaveTrap;
	boolean m_bSaveAlsoSD;
	CZX8xTapeOut m_TapeOut;		// (el SAVE de verdad)
	void TapeOutSave (void);
	void ZX80SaveName (char *Name, unsigned nSize);

	// la cinta de la carga real (picozx81: loadp.c)
	boolean m_bRealLoad;
	boolean m_bTapePlaying;
	boolean m_bTapeWaiting;
	u16 m_nTapeWaitName;
	u8 m_TapeName[32];
	unsigned m_nTapeNameLen, m_nTapeNamePos;
	unsigned m_nTapeSize, m_nTapePos;
	u64 m_nTapeLast;		// t-state absoluto de la última lectura
	u32 m_nTapePulse;		// lo que lleva el pulso actual
	u32 m_nTapePulseMax;
	int m_nTapeState;		// 0 bajo, 1 alto, 2 silencio
	int m_nTapeBit;			// 0 o 1
	int m_nTapeBitPos;
	unsigned m_nTapePulseCount;
	u8 m_nTapeByte;
	u8 m_TapeData[0x10000];
	friend class Z80Core<CZX81Machine>;
	Z80Core<CZX81Machine> m_CPU;
	CDebugControl *m_pDebug;	// el depurador (DebugAttach)
	CDebugControl *m_pWatch;	// el mismo, si quiere ver cada acceso (DebugWatch)
	boolean m_bFrameOpen;		// RunFrame paró a medias (el depurador)
	unsigned m_nDebugFrames;	// cuadros desde el reset (el del depurador)
	uint8_t FetchOpcode (uint16_t address);	// (fetchOpcode avisa al depurador)
	uint8_t InPort (uint16_t port);
	CAudioMixer m_Audio;
	CAY8912 m_AY;
	CZXPrinter m_Printer;
	boolean m_bPrinter;
	boolean m_bChroma;
	u8 m_nChromaMode;		// 0x20 encendido, 0x10 modo; 0: apagado
	u8 m_nChromaBorder, m_nChromaBorderNew;
	TPixel m_ChromaColor[16];
	u64 Now (void) const			{ return m_nFrames * GetFrameTstates () + m_nTstates; }
	TSoundBoard m_SoundBoard;
	boolean m_bTVSound;

	u8 m_Memory[0x10000];		// ROM (0x0000-0x1FFF) y RAM, cada cosa en su sitio
	u8 *m_pPage[64];		// cada KB de los 64, como se ve
	boolean m_bWritable[64];
	boolean m_bROM;
	TZX8xBoard m_Board;
	unsigned m_nRAMKB;
	boolean m_bNTSC;
	boolean m_bExactSpeed;
	int m_nLines;			// 310 o 262: lo que espera el televisor
	int m_nVSyncTolMin, m_nVSyncTolMax;
	boolean m_bVHoldAuto;		// (SetVHoldAuto)
	int m_nVHoldCenter;		// el centro del margen (m_nLines si no se ha movido)
	int m_nVHoldCandidate;		// el periodo que se repite (líneas)
	unsigned m_nVHoldCount;		// cuántas veces seguidas
	u64 m_nVHoldClock;		// t-states desde el arranque (para medir el periodo)
	u64 m_nVHoldLast;		// los de la última sincronía vertical
	void VHoldObserve (int nLines);	// una sincronía vertical tras nLines líneas
	void VHoldCenter (int nLines);
	unsigned m_nResets;
	u64 m_nFrames;

	int m_nTstates;			// del cuadro (0..64170)
	int m_nDone;			// t-states que ya ha visto la ULA
	boolean m_bIntAck;		// la INT se acaba de aceptar
	boolean m_bNMIRequest;		// la HSYNC pide la NMI (modo SLOW)
	boolean m_bNMITaking;		// la próxima lectura de instrucción es la de la NMI
	boolean m_bHaltWait;		// esta instrucción es una espera de la HALT (ya contada)
	boolean m_bPrefix;		// la última lectura de instrucción fue un prefijo (CB, DD, ED, FD)
	enum { LastNone, LastInFE, LastOutFE, LastOutFD, LastOutFF } m_LastIO;

	// la ULA
	boolean m_bNMIGenerator;
	boolean m_bVSync, m_bHSync, m_bSync;
	int m_nHSyncCounter, m_nHSyncPending;
	int m_nRowCounter;
	boolean m_bRowCounterHold;

	// el televisor
	int m_nRasterX, m_nRasterY;
	int m_nSyncLen;
	boolean m_bPrevSync;
	int m_nVSX, m_nVSY;
	boolean m_bVSyncFound, m_bFrameNotSync;

	// el ZX80: sus biestables y el televisor que busca sus sincronías
	unsigned m_nM1Cycles;		// lecturas de instrucción (M1) de la instrucción
	boolean m_bFF1, m_bFF2, m_bFF3, m_bFF3Clear, m_bPrevFF3;
	int m_nLineCarry;
	int m_nScanlineLen;
	int m_nSyncType;
	int m_nNoSyncLines;
	int m_nScanlineCounter;
	int m_nSRasterX, m_nSRasterY;

	// la alta resolución (SetHiRes)
	TWRX m_WRXOption;
	boolean m_bLowRAMOption, m_bM1NOTOption;
	TCharBoard m_CharBoard;
	boolean m_bWRX, m_bLowRAM, m_bM1NOT;
	boolean m_bQSEnabled;		// se ha escrito en la RAM del QS UDG
	u8 m_QSRAM[1024];		// la del QS UDG (0x8400-0x87FF)

	TPixel *m_pFront, *m_pBack;
	TPixel m_nInk, m_nPaper;
};

#endif
