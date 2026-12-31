//
// jupiterace.h - El Jupiter Ace (Jupiter Cantab, 1982)
//
// Otra máquina, como el ZX81 (zx81machine.h): su Z80 (z80cpp) a 3,25 MHz, su
// ROM de 8K con el Forth y 3K de RAM (1K de pantalla, 1K de caracteres y 1K
// para los programas), ampliables a 51K. Por dentro:
//
//  - La imagen la saca su circuito de vídeo, no la CPU: 32x24 caracteres de la
//    RAM de pantalla (2400), con su dibujo de la RAM de caracteres (2C00, 128
//    de 8x8; la CPU solo los escribe) y el bit 7 como inverso. Blanco sobre
//    negro, sin borde de color.
//  - El cuadro: 416 píxeles (a 6,5 MHz) x 312 líneas = 208 x 312 = 64896
//    t-states (50,08 Hz). Las líneas 0-191 son las de la imagen (los 128
//    primeros t-states de cada una).
//  - La INT es la VSYNC (FIELD): las líneas 248 a 255, desde su principio.
//    En modo 2, el byte del bus lo ponen las RAM de vídeo (interruptVector).
//  - La CPU espera (WAIT) si toca la pantalla o los caracteres en 2400-27FF o
//    2C00-2FFF mientras se dibuja; en 2000-23FF y 2800-2BFF (las mismas RAM)
//    no espera (en el de verdad, ahí se ve «nieve»).
//  - Puerto FE (cualquiera par): al leer, el teclado (bits 0-4, la fila por
//    A8-A15) y la cinta (bit 5), y el altavoz se va a 0; al escribir, el
//    altavoz se va a 1 y el bit 3 sale por la cinta (MIC).
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _zx_jupiterace_h
#define _zx_jupiterace_h

#include "machinebase.h"
#include "machine.h"
#include "audiomixer.h"
#include "z80.h"
#include "z80operations.h"
#include "debugtarget.h"
#include "zx81machine.h"		// (CZX8xFiles: LOAD y SAVE a la SD)

class CZXKeyboard;

#define ACE_CLOCK		3250000		// 6,5 MHz / 2
#define ACE_LINE_TSTATES	208		// 416 píxeles
#define ACE_LINES		312
#define ACE_FRAME_TSTATES	(ACE_LINE_TSTATES * ACE_LINES)	// 64896: 50,08 cuadros por segundo
#define ACE_VISIBLE_LINES	192
#define ACE_VISIBLE_TSTATES	128		// los 256 píxeles de la imagen
// La INT: la señal FIELD, que sale solo del contador de líneas (sus bits 3 a
// 7 a 1: las líneas 248 a 255, desde el principio de la 248, 1664 t-states)
#define ACE_INT_START		(248 * ACE_LINE_TSTATES)
#define ACE_INT_END		(256 * ACE_LINE_TSTATES)

#define ACE_ROM_SIZE		0x2000

class CJupiterAce final : public Z80operations, public CMachine, public CDebugTarget
{
public:
	CJupiterAce (CZXKeyboard *pKeyboard);
	~CJupiterAce (void);

	// La ROM (8K; se copia). Con reset
	void SetROM (const u8 *pROM);
	boolean HasROM (void) const		{ return m_bROM; }
	// La ampliación de RAM, en KB: 0 (los 3K de serie), 16 (4000-7FFF), 32
	// (hasta BFFF) o 48 (hasta FFFF). Con reset
	void SetRAMExpansion (unsigned nKB);
	unsigned GetRAMExpansion (void) const	{ return m_nExpansionKB; }
	// FALSE (por defecto): a 50 Hz justos (0,16 % más despacio); TRUE: a los
	// 3,25 MHz de verdad (50,08 cuadros por segundo)
	void SetExactSpeed (boolean bExact)	{ m_bExactSpeed = bExact; ConfigureAudio (); }
	boolean IsExactSpeed (void) const	{ return m_bExactSpeed; }

	// La entrada de la cinta (bit 5 del puerto FE) sin cinta puesta: nivel
	// alto o bajo
	void SetEar (boolean bHigh)		{ m_bEar = bHigh; }

	// La cinta (fase J3): un .tap del Ace (trozos con su longitud, cada
	// fichero una cabecera de 25 bytes y sus datos, sin el byte de tipo) o
	// un .tzx. FALSE si no lo es (o no cabe)
	boolean InsertTape (const u8 *pData, unsigned nSize);
	void EjectTape (void);
	// F2 y F3: poner en marcha o parar (carga real) y rebobinar al principio
	void TapePlayStop (void);
	void TapeRewind (void)			{ m_bPlaying = FALSE; m_nBlock = 0; }
	unsigned GetTapeBlocks (void) const	{ return m_nBlocks; }
	unsigned GetTapeBlock (void) const	{ return m_nBlock; }	// el siguiente
	boolean IsTapePlaying (void) const	{ return m_bPlaying; }
	// La primera cabecera de la cinta: su tipo (00 diccionario, 20 bytes) y su
	// nombre (sin los espacios del final); FALSE si no empieza por una
	boolean GetFirstHeader (u8 *pType, char *pName, unsigned nSize) const;
	// ¿Es un .tap del Ace? (empieza por 1A 00, una cabecera de diccionario o
	// de bytes con su suma bien, y los trozos llegan justo al final)
	static boolean IsAceTap (const u8 *pData, unsigned nSize);
	// Un .tzx con lo del Ace (bloques 0x10, 0x11 y 0x14; el primero, una
	// cabecera del Ace), como .tap; 0 si no lo es
	static unsigned TZXToTap (const u8 *pTZX, unsigned nSize, u8 *pOut, unsigned nMax);
	// ¿Un .tap o un .tzx del Ace? (InsertTape acepta los dos)
	static boolean IsAceTape (const u8 *pData, unsigned nSize);
	// Un .tap del Ace con el formato del Spectrum (con el byte de tipo de
	// cada bloque, como en la cinta) pasado al del Ace; 0 si no lo es
	static unsigned SpectrumTapToAce (const u8 *pData, unsigned nSize, u8 *pOut, unsigned nOutSize);
	static const u8 *TapeBlocks (const u8 *pData, unsigned *pSize);
	// LOAD, LOAD "", VERIFY, BLOAD... al instante (por defecto) o de verdad,
	// por la entrada de la cinta (se pone a andar sola con la carga de la
	// ROM, con sus tiempos). Sin cinta, LOAD nombre busca nombre.tap
	void SetRealLoad (boolean bReal)	{ m_bRealLoad = bReal; }
	boolean IsRealLoad (void) const		{ return m_bRealLoad; }
	// SAVE y BSAVE: con bTrap (por defecto), a la SD al momento, en
	// nombre.tap; sin él, los hace la ROM por la salida de la cinta (MIC)
	void SetFiles (CZX8xFiles *pFiles)	{ m_pFiles = pFiles; }
	// bAlsoSD (zx81save=real, sin la trampa): lo que sale por el MIC se oye
	// y se guarda igual, en nombre.tap
	void SetSaveTrap (boolean bTrap, boolean bAlsoSD = FALSE)
	{
		m_bSaveTrap = bTrap;
		m_bSaveAlsoSD = bAlsoSD;
		m_bHeaderSaved = FALSE;
		m_nOutBytes = 0;
		m_nOutPilot = 0;
	}
	// Lo que sale por la cinta (MIC, bit 3 del último OUT)
	boolean GetMic (void) const		{ return m_bMic; }
	// Lo que se oye (acesound=): el altavoz (por defecto, como el de
	// verdad), la salida de la cinta (el MIC, lo que oiría un casete: el
	// SAVE suena distinto) o las dos
	enum TSoundSource
	{
		SoundSpeaker,
		SoundMic,
		SoundBoth
	};
	void SetSoundSource (TSoundSource Source);
	TSoundSource GetSoundSource (void) const	{ return m_SoundSource; }

	// CMachine
	const char *GetName (void) const override	{ return "Jupiter Ace"; }
	const char *GetShortName (void) const override	{ return "Ace"; }
	unsigned GetClockFreq (void) const override
		{ return m_bExactSpeed ? ACE_CLOCK : ACE_FRAME_TSTATES * 50; }
	unsigned GetFrameTstates (void) const override	{ return ACE_FRAME_TSTATES; }
	boolean IsAccelerating (void) const override	{ return FALSE; }
	CMachineInput *GetInput (void) override;
	const TFileType *GetFileTypes (void) const override;
	// Snapshots: el .ace (el de ACE32, que leen EightyOne, SpudACE, MAME...)
	unsigned GetStateFormats (void) const override	{ return 1; }
	const char *GetStateExt (unsigned nFormat) const override	{ return "ace"; }
	const char *LoadState (const u8 *pData, unsigned nSize, const char *pFileName) override;
	const char *CanSaveState (void) const override	{ return 0; }
	unsigned SaveState (unsigned nFormat, u8 *pBuffer, unsigned nBufferSize) override;
	void RunFrame (void) override;
	void Reset (void) override;
	unsigned GetResetCount (void) const override	{ return m_nResets; }
	TPixel *GetScreenBuffer (void) override		{ return m_pFront; }
	CAudioMixer *GetAudio (void) override		{ return &m_Audio; }
	u8 ReadMemory (u16 nAddress) const override;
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
	uint8_t interruptVector (void) override;
	uint8_t breakpoint (uint16_t address, uint8_t opcode) override;

	// CDebugTarget (el depurador de la web)
	const Z80Regs *DebugCPU (void) const override	{ return &m_CPU; }
	Z80Regs *DebugCPUWrite (void) override		{ return &m_CPU; }
	const char *DebugModelName (void) const override	{ return GetName (); }
	int DebugTstate (void) const override		{ return m_nTstates; }
	unsigned DebugFrameTstates (void) const override	{ return ACE_FRAME_TSTATES; }
	unsigned DebugLineTstates (void) const override	{ return ACE_LINE_TSTATES; }
	int DebugFirstPaperTstate (void) const override	{ return 0; }
	unsigned DebugFrameCount (void) const override	{ return m_nDebugFrames; }
	boolean DebugIsFrameOpen (void) const override	{ return m_bFrameOpen; }
	uint8_t DebugPeek (uint16_t nAddress) const override	{ return ReadMemory (nAddress); }
	void DebugPoke (uint16_t nAddress, int nBank, uint8_t nValue) override;
	int DebugBank (uint16_t nAddress) const override	{ return -1; }
	unsigned DebugRegions (TDebugRegion *pRegions, unsigned nMax) const override;
	void DebugAttach (CDebugControl *pDebug) override	{ m_pDebug = pDebug; }
	void DebugWatch (CDebugControl *pWatch) override	{ m_pWatch = pWatch; }
	unsigned DebugJSON (char *pBuffer, unsigned nSize) const override;
	// las palabras del diccionario (las de la ROM y las del programa): su
	// campo de código y, en las de la ROM con su código máquina, este
	unsigned DebugLabels (char *pBuffer, unsigned nSize) override;
	unsigned DictionaryWalk (char *pBuffer, unsigned nSize) const;	// (pBuffer 0: solo contarlas)
	static uint16_t DebugReg (unsigned nReg, void *pParam);
	static const char *DebugPortName (uint16_t nPort, unsigned nKind, uint8_t nValue, void *pParam);
	static int DebugBankOf (uint16_t nAddress, void *pParam)	{ return -1; }

	// La matriz del Ace a partir de la del Spectrum (las filas que pide
	// nHighByte, como el puerto FE): SYMBOL SHIFT y V cambian de sitio
	static u8 AceKeys (const CZXKeyboard *pKeyboard, u8 nHighByte);

	// Para las pruebas
	Z80Core<CJupiterAce> *GetCPU (void)	{ return &m_CPU; }
	u64 GetFrameCount (void) const		{ return m_nFrames; }
	int GetTstates (void) const		{ return m_nTstates; }
	u8 GetCharRAM (unsigned nOffset) const	{ return m_CharRAM[nOffset & 0x3FF]; }

private:
	void ConfigureAudio (void);
	void Wait (uint16_t nAddress);		// el WAIT del vídeo
	void RenderTo (int nTstates);		// dibuja las líneas acabadas
	void RenderLine (unsigned nLine);
	void Speaker (boolean bHigh);
	void UpdateSound (void);		// (el altavoz y el MIC, según acesound=)
	u64 Now (void) const			{ return m_nFrames * ACE_FRAME_TSTATES + (unsigned) m_nTstates; }
	uint8_t Return (boolean bCarry);	// vuelve de una rutina de la cinta (trampa)
	void TrapLoad (void);
	void TrapSave (void);
	void SaveBlock (u8 nFlag, const u8 *pData, unsigned nLength);	// (sin la suma)
	void MicEdge (void);			// el SAVE de verdad: un flanco del MIC
	void MicBlockEnd (void);
	void StartPlaying (void);
	boolean TapeLevel (void);		// lo que llega por la cinta ahora
	unsigned NextHalf (void);		// el siguiente semiperiodo (t-states; 0: fin del bloque)
	u8 *Page (u16 nAddress);		// dónde se escribe (0: en ninguna parte)
	u8 Read (u16 nAddress) const;

private:
	CZXKeyboard *m_pKeyboard;
	friend class Z80Core<CJupiterAce>;
	Z80Core<CJupiterAce> m_CPU;
	CDebugControl *m_pDebug;
	CDebugControl *m_pWatch;
	boolean m_bFrameOpen;
	unsigned m_nDebugFrames;
	CAudioMixer m_Audio;

	u8 m_ROM[ACE_ROM_SIZE];
	u8 m_ScreenRAM[1024];			// 2400-27FF (y 2000-23FF)
	u8 m_CharRAM[1024];			// 2C00-2FFF (y 2800-2BFF): la CPU solo escribe
	u8 m_UserRAM[1024];			// 3C00-3FFF (y 3000-3BFF)
	u8 m_ExpRAM[0xC000];			// 4000-FFFF (lo que haya)
	boolean m_bROM;
	unsigned m_nExpansionKB;
	boolean m_bExactSpeed;

	int m_nTstates;				// del cuadro
	int m_nIntAck;				// cuando empezó a atender la INT (para el vector del modo 2)
	u64 m_nFrames;
	unsigned m_nResets;
	unsigned m_nRendered;			// líneas ya dibujadas en este cuadro
	boolean m_bEar;
	boolean m_bMic;
	boolean m_bSpeaker;
	TSoundSource m_SoundSource;

	// la cinta
	CZX8xFiles *m_pFiles;
	boolean m_bSaveTrap;
	boolean m_bRealLoad;
	boolean m_bTraps;			// la ROM es la de siempre (las trampas valen)
	static const unsigned MaxBlocks = 512;
	u8 m_Tape[0x20000];
	unsigned m_nTapeSize;
	struct TBlock { unsigned nOffset, nLength; u8 nFlag; } m_Blocks[MaxBlocks];	// (nLength: con la suma)
	unsigned m_nBlocks, m_nBlock;
	boolean m_bPlaying;
	boolean m_bLevel;
	u64 m_nEdgeAt;				// t-state absoluto del próximo flanco
	enum { PhasePilot, PhaseSync1, PhaseSync2, PhaseData, PhaseEnd, PhaseGap } m_Phase;
	unsigned m_nPilot;			// semiperiodos del tono guía que faltan
	unsigned m_nByte;			// 0: el byte de tipo; luego los del bloque
	unsigned m_nBit;			// 0-15: los dos semiperiodos de cada bit
	u8 m_SavedHeader[25];			// la cabecera del último SAVE (falta su bloque de datos)
	boolean m_bHeaderSaved;
	// el SAVE de verdad, escuchado (SetSaveTrap con bAlsoSD)
	boolean m_bSaveAlsoSD;
	u64 m_nOutLastEdge;
	unsigned m_nOutPilot;			// semiperiodos de tono seguidos
	int m_nOutState;			// 0 tono, 1 la segunda de la sincronía, 2 bits
	unsigned m_nOutHalf;			// el primer semiperiodo de un bit (0: falta)
	unsigned m_nOutBits;
	u8 m_nOutByte;
	unsigned m_nOutBytes;
	u8 m_OutBlock[0x10000 + 2];		// el tipo, los datos y la suma

	TPixel *m_pFront, *m_pBack;
	TPixel m_nInk, m_nPaper;
};

#endif
