//
// gsound.h - General Sound, la tarjeta de sonido de X-Trade (1997)
//
// Lleva su propio Z80 a 12 MHz, una ROM de 32 KB (aquí la 1.05a, la de
// ZEsarUX y Unreal Speccy), RAM (128 KB de fábrica, 512 KB con el módulo;
// aquí también 1 y 2 MB, como la ZX Multisound) y cuatro canales de 8 bits
// con volumen de 6 bits: 1 y 2 a la izquierda, 3 y 4 a la derecha.
//
// Para el Spectrum (en cualquier modelo, como una tarjeta del bus):
//  - 0xBB al escribir, el registro de órdenes (pone el bit 0 del estado);
//    al leer, el estado (bit 7, «dato»; bit 0, «orden»; los demás a 1);
//  - 0xB3 al escribir, el registro de datos (pone el bit 7); al leer, el
//    registro de salida de la tarjeta (quita el bit 7);
//  - 0x33 al escribir: el bit 7 reinicia la tarjeta (como Unreal Speccy).
//
// Para su Z80 (A0-A3):
//  - 0x00, la página de 32 KB de 0x8000-0xFFFF: 0 la ROM, n la RAM n - 1;
//    0x0000-0x3FFF es la ROM y 0x4000-0x7FFF, los primeros 16 KB de la RAM;
//  - 0x01, la orden; 0x02, el dato (quita el bit 7); 0x03, la salida (pone
//    el bit 7); 0x04, el estado; 0x05, quita el bit 0; 0x06-0x09, los
//    volúmenes; 0x0A, el bit 7 del estado = el bit 0 de la página; 0x0B, el
//    bit 0 = el bit 5 del volumen del canal 1.
//  - Leer de la memoria en 0x6000-0x7FFF pone el byte leído en el DAC del
//    canal de A8-A9.
//  - La INT, a 37,5 kHz (cada 320 ciclos), hasta que la atiende.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _zx_gsound_h
#define _zx_gsound_h

#include "z80.h"
#include <circle/types.h>

#include "gsavail.h"

#define GS_CLOCK		12000000
#define GS_INT_CYCLES		320		// 37,5 kHz
#define GS_ROM_SIZE		0x8000
#define GS_MAX_RAM_KB		2048
#define GS_SLOTS		1024		// tramos del cuadro para el sonido

class CGeneralSound final : public Z80operations
{
public:
	CGeneralSound (void);
	~CGeneralSound (void);

	// nRAMKB: 128, 512, 1024 o 2048; 0 la quita (y su memoria)
	void Configure (unsigned nRAMKB);
	unsigned GetRAMKB (void) const		{ return m_nRAMKB; }
	boolean IsEnabled (void) const		{ return m_nRAMKB != 0 && m_bROM; }
	void SetROM (const u8 *pROM);		// (la copia; 32 KB)
	boolean HasROM (void) const		{ return m_bROM; }

	void Reset (void);

	// El reloj del Spectrum: los t-states por segundo (para pasar a los 12 MHz)
	void SetHostClock (unsigned nClockFreq)	{ m_nHostClock = nClockFreq; }

	// Puertos del Spectrum (nTstates: los t-states absolutos del Spectrum)
	static boolean IsPort (u16 nPort)	{ return (nPort & 0xF7) == 0xB3; }
	u8 In (u16 nPort, u64 nTstates);
	void Out (u16 nPort, u8 nValue, u64 nTstates);

	// El cuadro del Spectrum: hace funcionar la tarjeta hasta su final y deja
	// el sonido del cuadro en tramos (GetLevel)
	void StartFrame (u64 nFrameStart, unsigned nFrameTstates);
	void EndFrame (void);
	// El sonido del tramo n del último cuadro (estéreo)
	void GetLevel (unsigned nSlot, int *pLeft, int *pRight) const
		{ *pLeft = m_SlotLeft[nSlot]; *pRight = m_SlotRight[nSlot]; }
	const int *GetSlotsLeft (void) const	{ return m_SlotLeft; }
	const int *GetSlotsRight (void) const	{ return m_SlotRight; }

	// Para las pruebas y el depurador
	Z80Core<CGeneralSound> *GetCPU (void)	{ return &m_CPU; }
	u8 GetStatus (void) const		{ return m_nStatus; }
	u64 GetCycles (void) const		{ return m_nCycles; }

	// Z80operations
	uint8_t fetchOpcode (uint16_t address) override;
	uint8_t peek8 (uint16_t address) override;
	void poke8 (uint16_t address, uint8_t value) override;
	uint16_t peek16 (uint16_t address) override;
	void poke16 (uint16_t address, RegisterPair word) override;
	uint8_t inPort (uint16_t port) override;
	void outPort (uint16_t port, uint8_t value) override;
	void addressOnBus (uint16_t address, int32_t wstates) override	{ m_nCycles += wstates; }
	void interruptHandlingTime (int32_t wstates) override;
	bool isActiveINT (void) override;
	uint8_t breakpoint (uint16_t address, uint8_t opcode) override	{ return opcode; }

private:
	void SyncTo (u64 nTstates);		// hasta ese t-state del Spectrum
	void SetPage (u8 nValue);
	void DAC (uint16_t address, u8 nValue);
	void UpdateLevel (void);
	void FillSlots (unsigned nUpTo);
	unsigned CurrentSlot (void) const;

	u8 Read (uint16_t address) const
		{ return m_pRead[address >> 14][address & 0x3FFF]; }

private:
	friend class Z80Core<CGeneralSound>;
	Z80Core<CGeneralSound> m_CPU;
	unsigned m_nRAMKB;
	unsigned m_nPageMask;		// las páginas de 32 KB (bits del puerto 0)
	u8 *m_pROM;
	boolean m_bROM;
	u8 *m_pRAM;
	const u8 *m_pRead[4];
	u8 *m_pWrite[4];		// (0: la escritura se pierde)
	u8 m_Trash[0x4000];

	unsigned m_nHostClock;
	u64 m_nCycles;			// ciclos de su Z80 (a 12 MHz)
	u64 m_nBaseCycles;		// los ciclos que tocan en...
	u64 m_nBaseTstates;		// ... este t-state del Spectrum (fin del último cuadro)
	boolean m_bBase;
	u64 m_nNextINT;
	boolean m_bINT;

	u8 m_nPage;
	u8 m_nCommand;			// del Spectrum (0xBB)
	u8 m_nDataIn;			// del Spectrum (0xB3)
	u8 m_nDataOut;			// de la tarjeta (0xB3 al leer)
	u8 m_nStatus;			// bit 7 dato, bit 0 orden
	u8 m_Volume[4];
	u8 m_Sample[4];
	int m_nLeft, m_nRight;		// la salida ahora

	// el cuadro del Spectrum
	u64 m_nFrameStart;
	unsigned m_nFrameTstates;
	unsigned m_nSlot;		// los tramos rellenos hasta aquí
	int m_SlotLeft[GS_SLOTS];
	int m_SlotRight[GS_SLOTS];
};

#endif
