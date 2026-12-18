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
//  - La INT es la VSYNC: de la línea 248 a la 256, desde el píxel 308.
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

class CZXKeyboard;

#define ACE_CLOCK		3250000		// 6,5 MHz / 2
#define ACE_LINE_TSTATES	208		// 416 píxeles
#define ACE_LINES		312
#define ACE_FRAME_TSTATES	(ACE_LINE_TSTATES * ACE_LINES)	// 64896: 50,08 cuadros por segundo
#define ACE_VISIBLE_LINES	192
#define ACE_VISIBLE_TSTATES	128		// los 256 píxeles de la imagen
#define ACE_INT_START		(248 * ACE_LINE_TSTATES + 154)	// la VSYNC (píxel 308 de la línea 248)
#define ACE_INT_END		(256 * ACE_LINE_TSTATES + 154)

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

	// La entrada de la cinta (bit 5 del puerto FE): nivel alto o bajo
	void SetEar (boolean bHigh)		{ m_bEar = bHigh; }
	// Lo que sale por la cinta (MIC, bit 3 del último OUT)
	boolean GetMic (void) const		{ return m_bMic; }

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
	uint8_t breakpoint (uint16_t address, uint8_t opcode) override;

	// CDebugTarget (el depurador de la web)
	const Z80 *DebugCPU (void) const override	{ return &m_CPU; }
	Z80 *DebugCPUWrite (void) override		{ return &m_CPU; }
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
	static uint16_t DebugReg (unsigned nReg, void *pParam);
	static const char *DebugPortName (uint16_t nPort, unsigned nKind, uint8_t nValue, void *pParam);
	static int DebugBankOf (uint16_t nAddress, void *pParam)	{ return -1; }

	// La matriz del Ace a partir de la del Spectrum (las filas que pide
	// nHighByte, como el puerto FE): SYMBOL SHIFT y V cambian de sitio
	static u8 AceKeys (const CZXKeyboard *pKeyboard, u8 nHighByte);

	// Para las pruebas
	Z80 *GetCPU (void)			{ return &m_CPU; }
	u64 GetFrameCount (void) const		{ return m_nFrames; }
	int GetTstates (void) const		{ return m_nTstates; }
	u8 GetCharRAM (unsigned nOffset) const	{ return m_CharRAM[nOffset & 0x3FF]; }

private:
	void ConfigureAudio (void);
	void Wait (uint16_t nAddress);		// el WAIT del vídeo
	void RenderTo (int nTstates);		// dibuja las líneas acabadas
	void RenderLine (unsigned nLine);
	void Speaker (boolean bHigh);
	u8 *Page (u16 nAddress);		// dónde se escribe (0: en ninguna parte)
	u8 Read (u16 nAddress) const;

private:
	CZXKeyboard *m_pKeyboard;
	Z80 m_CPU;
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
	u64 m_nFrames;
	unsigned m_nResets;
	unsigned m_nRendered;			// líneas ya dibujadas en este cuadro
	boolean m_bEar;
	boolean m_bMic;
	boolean m_bSpeaker;

	TPixel *m_pFront, *m_pBack;
	TPixel m_nInk, m_nPaper;
};

#endif
