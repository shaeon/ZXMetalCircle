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

#include "machinebase.h"
#include "machine.h"
#include "audiomixer.h"
#include "z80.h"
#include "z80operations.h"

class CZXKeyboard;

#define ZX81_CLOCK		3250000		// 6,5 MHz / 2
#define ZX81_LINE_TSTATES	207
#define ZX81_LINES_PAL		310
#define ZX81_FRAME_TSTATES	(ZX81_LINE_TSTATES * ZX81_LINES_PAL)	// 64170: 50,65 por segundo

#define ZX81_ROM_SIZE_8K	0x2000

class CZX81Machine final : public Z80operations, public CMachine
{
public:
	CZX81Machine (CZXKeyboard *pKeyboard);
	~CZX81Machine (void);

	// Su ROM (8K, se copia) y la RAM, en KB: 1, 2, 3, 4, 16 (la habitual),
	// 32 o 48. Con reset
	void SetROM (const u8 *pROM);
	boolean HasROM (void) const		{ return m_bROM; }
	void SetRAMSize (unsigned nKB);
	unsigned GetRAMSize (void) const	{ return m_nRAMKB; }

	// CMachine
	const char *GetName (void) const override;
	const char *GetShortName (void) const override;
	// A 50 Hz justos (1,3 % más despacio que el real, sin tirones): el
	// cuadro de 64170 t-states dura 20 ms
	unsigned GetClockFreq (void) const override	{ return ZX81_FRAME_TSTATES * 50; }
	unsigned GetFrameTstates (void) const override	{ return ZX81_FRAME_TSTATES; }
	boolean IsAccelerating (void) const override	{ return FALSE; }
	CMachineInput *GetInput (void) override;
	const TFileType *GetFileTypes (void) const override;
	unsigned GetStateFormats (void) const override	{ return 0; }
	const char *GetStateExt (unsigned nFormat) const override	{ return ""; }
	const char *LoadState (const u8 *pData, unsigned nSize, const char *pFileName) override;
	const char *CanSaveState (void) const override;
	unsigned SaveState (unsigned nFormat, u8 *pBuffer, unsigned nBufferSize) override	{ return 0; }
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
	uint8_t breakpoint (uint16_t address, uint8_t opcode) override	{ return opcode; }
	void execDone (void) override;

	// Para las pruebas
	Z80 *GetCPU (void)			{ return &m_CPU; }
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

private:
	CZXKeyboard *m_pKeyboard;
	Z80 m_CPU;
	CAudioMixer m_Audio;

	u8 m_Memory[0x10000];		// ROM (0x0000-0x1FFF) y RAM, cada cosa en su sitio
	u8 *m_pPage[64];		// cada KB de los 64, como se ve
	boolean m_bWritable[64];
	boolean m_bROM;
	unsigned m_nRAMKB;
	unsigned m_nResets;
	u64 m_nFrames;

	int m_nTstates;			// del cuadro (0..64170)
	int m_nDone;			// t-states que ya ha visto la ULA
	boolean m_bIntAck;		// la INT se acaba de aceptar
	boolean m_bNMIRequest;		// la HSYNC pide la NMI (modo SLOW)
	boolean m_bNMITaking;		// la próxima lectura de instrucción es la de la NMI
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

	TPixel *m_pFront, *m_pBack;
	TPixel m_nInk, m_nPaper;
};

#endif
