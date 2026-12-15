//
// zxmemory.h - Memoria del Spectrum: RAM, ROMs y paginación
//
// Fase 2b de la capa de máquinas: la memoria sale de CSpectrum. CMemory
// tiene los 8 bancos de RAM, las ROMs del modelo, los puertos de paginación
// (0x7FFD del 128K y 0x1FFD del +2A/+3) y, a partir de ellos, qué página se
// ve en cada uno de los cuatro trozos de 16 KB, cuáles tienen contención y
// cuál es la pantalla.
//
// Los periféricos que tapan un trozo (Multiface, Interface 1 y 2, LEC...)
// lo hacen después con MapSlot; de momento siguen en CSpectrum.
//
// Lo que se usa en cada acceso del Z80 (Read, Write, IsContendedAddr...) es
// inline: CMemory va dentro de CSpectrum y el compilador lo deja como estaba,
// un puntero por trozo.
//
// Trozos de 8 KB: la paginación se calcula por páginas de 16 KB (las de los
// puertos 0x7FFD y 0x1FFD y las de los periféricos, MapSlot), pero cada acceso
// va por uno de los ocho trozos de 8 KB, porque los Timex paginan de 8 KB en
// 8 KB (MapChunk). En los Spectrum, cada página de 16 KB son dos trozos
// seguidos.
//
// TC2068/TS2068 (MODEL_DOCK): la ROM es de 24 KB, 16 de HOME y 8 de EXROM. El
// puerto F4 (HSR) cambia cada trozo de 8 KB de HOME por el mismo trozo de
// DOCK (el cartucho; sin cartucho, FF) o de la EXROM (repetida en los ocho),
// según el bit 7 del puerto FF. Las escrituras en ROM o en DOCK vacío se
// pierden; la contención es la de HOME (0x4000-0x7FFF, también con DOCK o
// EXROM encima) y la pantalla siempre es la de HOME.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _zx_zxmemory_h
#define _zx_zxmemory_h

#include "timexdock.h"
#include "machine.h"
#include <circle/types.h>

#define RAM_BANKS		64	// bancos de 16 KB: los del Pentagon 1024 (512: 32; el resto, 8)
#define TKMEM_LOW_BANK		8	// la RAM interna del TK con la TKMEM-128

class CMemory
{
	friend class CSnapshot;		// los bancos y los puertos en los snapshots

public:
	CMemory (void);

	// Al elegir el modelo: sus ROMs (pROM = la del modelo, o 0 para las de
	// dentro del emulador en el 48K y el 128K)
	void SetModel (TModel Model, const TMachineTiming *pTiming, const u8 *pROM);
	// Reset: RAM a 0 y puertos de paginación a 0 (falta UpdatePaging)
	void Reset (void);

	// Calcula las páginas de los cuatro trozos según el modelo y los puertos
	// (sin periféricos)
	void UpdatePaging (void);
	// Un periférico tapa el trozo nSlot (sin contención; pWrite puede ser
	// GetROMSink () si no se escribe)
	void MapSlot (unsigned nSlot, const u8 *pRead, u8 *pWrite)
	{
		m_pReadPage[nSlot] = pRead;
		m_pWritePage[nSlot] = pWrite;
		m_bContendedRAM[nSlot] = FALSE;
		m_bContendedIO[nSlot] = FALSE;
		SyncChunks (nSlot);
	}
	// Un trozo de 8 KB (0-7): pRead/pWrite apuntan al principio del trozo
	void MapChunk (unsigned nChunk, const u8 *pRead, u8 *pWrite, boolean bContended)
	{
		m_pReadChunk[nChunk] = pRead;
		m_pWriteChunk[nChunk] = pWrite;
		m_bContendedChunk[nChunk] = bContended;
		m_bContendedIOChunk[nChunk] = bContended;
	}

	// Cada acceso del Z80
	u8 Read (u16 nAddress) const		{ return m_pReadChunk[nAddress >> 13][nAddress & 0x1FFF]; }
	void Write (u16 nAddress, u8 nValue)	{ m_pWriteChunk[nAddress >> 13][nAddress & 0x1FFF] = nValue; }
	boolean IsContendedAddr (u16 nAddress) const	{ return m_bContendedChunk[nAddress >> 13]; }
	boolean IsContendedPort (u16 nPort) const	{ return m_bContendedIOChunk[nPort >> 13]; }
	// Se lee de la RAM de la máquina (no de una ROM ni de un periférico)
	boolean IsRAMAddr (u16 nAddress) const
	{
		const u8 *p = m_pReadChunk[nAddress >> 13];
		return p >= m_RAM[0] && p < m_RAM[RAM_BANKS];
	}

	// La página de 16 KB de cada cuarto (para comparar con la pantalla, la
	// ROM de LD-BYTES...; los accesos van por Read y Write)
	const u8 *ReadPage (unsigned nSlot) const	{ return m_pReadPage[nSlot]; }
	u8 *WritePage (unsigned nSlot) const		{ return m_pWritePage[nSlot]; }

	u8 *Bank (unsigned nBank)			{ return m_RAM[nBank]; }
	const u8 *Bank (unsigned nBank) const		{ return m_RAM[nBank]; }
	u8 *GetROMSink (void)				{ return m_ROMSink; }
	// Inves: lo escrito en 0000-3FFF va a la RAM de debajo de la ROM, que es
	// m_ROMSink (en los demás modelos se pierde)
	const u8 *GetLowRAM (void) const		{ return m_ROMSink; }
	const u8 *GetBasicROM (void) const		{ return m_pBasicROM; }	// la de LD-BYTES
	const u8 *GetROMBank (unsigned n) const		{ return m_ROM[n & 3]; }	// (Spec256)
	const u8 *GetScreenPage (void) const		{ return m_pScreenPage; }

	// TC2068/TS2068: puerto F4 (HSR) y bit 7 del FF (EXROM en lugar de DOCK);
	// después, UpdatePaging
	void SetTimexPaging (u8 nHSR, boolean bEXROM)	{ m_nHSR = nHSR; m_bEXROM = bEXROM; }
	// El cartucho .DCK (de CSpectrum): DOCK y EXROM con el F4, y lo de HOME
	// tapa la ROM (y los trozos de ROM, la RAM; los de RAM de HOME de
	// 0x4000 en adelante se copian a la RAM al hacer reset, como Fuse)
	void SetTimexDock (const CTimexDock *pDock)	{ m_pDock = pDock; }
	const u8 *GetEXROM (void) const			{ return m_pEXROM; }
	const u8 *ReadChunk (unsigned nChunk) const	{ return m_pReadChunk[nChunk]; }

	// La ROM de las rutinas de cinta (LD-BYTES, SA-BYTES) está en 0x0000:
	// la de BASIC en los Spectrum (la 1 en el 128K, la 3 en el +2A/+3) y la
	// EXROM en el TC2068/TS2068
	boolean IsTapeROM (void) const			{ return m_pReadChunk[0] == m_pTapeROM; }
	// TC2068/TS2068 con un cartucho con la ROM del Spectrum: sus trampas van
	// en él (0: las de la ROM de la máquina)
	void SetTapeROM (const u8 *pROM)
	{
		m_pTapeROM = pROM != 0 ? pROM : (m_pEXROM != 0 ? m_pEXROM : m_pBasicROM);
	}

	// Puertos de paginación (después de cambiarlos, UpdatePaging)
	u8 GetPort7FFD (void) const			{ return m_nPort7FFD; }
	// El banco de C000 en los 128K: 0-7, o 0-31 en el Pentagon 512 (los bits 6
	// y 7 del 7FFD son los bits 3 y 4 del banco, como en Fuse), o 0-63 en el
	// 1024 (y el bit 5, el bit 5 del banco, salvo en el modo 128K del EFF7),
	// o 0-15 en el Scorpion (el bit 4 del 1FFD suma 8)
	unsigned GetPagedBank (void) const
	{
		return   (m_nPort7FFD & 7)
		       | (ModelHas (m_Model, MODEL_P512) ? (m_nPort7FFD & 0xC0) >> 3 : 0)
		       | (Is1024Mode () ? m_nPort7FFD & 0x20 : 0)
		       | (ModelHas (m_Model, MODEL_SCORPION) ? (m_nPort1FFD & 0x10) >> 1 : 0);
	}
	// Bancos de RAM del modelo
	unsigned GetRAMBanks (void) const
	{
		return   ModelHas (m_Model, MODEL_P1024) ? 64 : ModelHas (m_Model, MODEL_P512) ? 32
		       : ModelHas (m_Model, MODEL_SCORPION) ? 16 : m_bTKMEM ? TKMEM_LOW_BANK + 1 : 8;
	}
	// TK90X/TK95 con la TKMEM-128 (de TK Fan, Flávio Matsumoto y Eduardo
	// Luccas, sobre la de Velesoft): 8 bancos de 16 KB fuera, por el 7FFD.
	// 4000-7FFF es la RAM interna del TK (TKMEM_LOW_BANK, la de la pantalla);
	// 8000-BFFF, el banco 2; C000-FFFF, el que digan los bits 0-2 (y el bit 5
	// bloquea). Lo escrito en 4000-7FFF va también al banco 5 (lo hace
	// CSpectrum); lo escrito en el banco 5 en C000, no a la interna.
	// Después, UpdatePaging
	void SetTKMEM (boolean bOn)			{ m_bTKMEM = bOn; }
	boolean IsTKMEM (void) const			{ return m_bTKMEM; }
	// Pantalla sombra con la TKMEM-128 (tkshadow=, no está en la placa
	// real): el bit 3 del 7FFD pone en la pantalla el banco 7 de fuera, como
	// en el 128K. Después, UpdatePaging
	void SetTKShadow (boolean bOn)			{ m_bTKShadow = bOn; }
	// Pentagon 1024: el puerto EFF7 (se guarda en el sitio del 1FFD, como
	// en el .SZX de Fuse): bit 0, 16 colores; bit 2, modo 128K (el bit 5 del
	// 7FFD bloquea, como siempre); bit 3, la RAM 0 en lugar de la ROM
	u8 GetPortEFF7 (void) const			{ return ModelHas (m_Model, MODEL_P1024) ? m_nPort1FFD : 0; }
	void SetPortEFF7 (u8 nValue)			{ m_nPort1FFD = nValue; }
	boolean Is1024Mode (void) const
		{ return ModelHas (m_Model, MODEL_P1024) && !(m_nPort1FFD & 0x04); }
	void SetPort7FFD (u8 nValue)			{ m_nPort7FFD = nValue; }
	// (y el 1FFD del Scorpion: bit 0, la RAM 0 en 0000; bit 1, la ROM del
	// monitor; bit 4, los bancos 8-15; el bloqueo del 7FFD no lo bloquea)
	u8 GetPort1FFD (void) const			{ return m_nPort1FFD; }
	void SetPort1FFD (u8 nValue)			{ m_nPort1FFD = nValue; }
	// (el Pentagon 1024 no se bloquea en el modo de 1 MB: el bit 5 es del banco)
	boolean IsPagingLocked (void) const		{ return (m_nPort7FFD & 0x20) != 0 && !Is1024Mode (); }
	// +2A/+3 en los modos "todo RAM" (0x1FFD bit 0)
	boolean IsSpecialPaging (void) const
		{ return m_pTiming->CodeModel == CodeModelPlus3 && (m_nPort1FFD & 0x01); }
	TModel GetModel (void) const			{ return m_Model; }
	TCodeModel GetCodeModel (void) const		{ return m_pTiming->CodeModel; }

	// Scorpion: sus cuatro ROMs de 16 KB (las de su ROM o un juego de la
	// ProfROM); después, UpdatePaging
	void SetScorpionROM (const u8 *pROM)
	{
		for (unsigned i = 0; i < 4; i++)
		{
			m_ROM[i] = pROM + i * 0x4000;
		}
		m_pBasicROM = m_ROM[1];
		m_pTapeROM = m_pBasicROM;
	}

	// La ROM que se ve abajo (0-1 en el 128K, 0-3 en el +2A/+3; 0 en el 48K)
	unsigned GetROMNumber (void) const;

	// Para el depurador: el banco de RAM de esa página de 16 KB (-1: no es RAM)
	int RAMBankOf (const u8 *pPage) const
	{
		return pPage >= m_RAM[0] && pPage < m_RAM[RAM_BANKS] ? (int) ((pPage - m_RAM[0]) / 0x4000) : -1;
	}
	// Para el depurador: un trozo sin memoria detrás (16K) y de qué ROM es
	// un puntero (0-3; -1: de ninguna)
	boolean IsNoRAM (const u8 *p) const	{ return p >= m_NoRAM && p < m_NoRAM + sizeof m_NoRAM; }
	int ROMIndexOf (const u8 *p) const
	{
		for (unsigned i = 0; i < 4; i++)
		{
			if (m_ROM[i] != 0 && p >= m_ROM[i] && p < m_ROM[i] + 0x4000)
			{
				return (int) i;
			}
		}
		return -1;
	}

private:
	// Los dos trozos de 8 KB de la página de 16 KB nSlot
	void SyncChunks (unsigned nSlot)
	{
		for (unsigned i = 0; i < 2; i++)
		{
			m_pReadChunk[nSlot * 2 + i] = m_pReadPage[nSlot] + i * 0x2000;
			m_pWriteChunk[nSlot * 2 + i] = m_pWritePage[nSlot] + i * 0x2000;
			m_bContendedChunk[nSlot * 2 + i] = m_bContendedRAM[nSlot];
			m_bContendedIOChunk[nSlot * 2 + i] = m_bContendedIO[nSlot];
		}
	}

private:
	TModel m_Model;
	const TMachineTiming *m_pTiming;

	boolean m_bTKMEM;
	boolean m_bTKShadow;
	u8 m_RAM[RAM_BANKS][0x4000];	// 8 en los 128K; 32 en el Pentagon 512; 64 en el 1024
	u8 m_ROMSink[0x4000];		// destino de las escrituras en ROM
	u8 m_NoRAM[0x4000];		// memoria inexistente (16K): se lee 0xFF
	const u8 *m_ROM[4];
	const u8 *m_pBasicROM;		// ROM de BASIC (la de abajo al grabar un 48K)
	const u8 *m_pTapeROM;		// la de LD-BYTES y SA-BYTES (las trampas de cinta)
	const u8 *m_pEXROM;		// TC2068/TS2068: los 8 KB de la EXROM (si no, 0)

	const u8 *m_pReadPage[4];
	u8 *m_pWritePage[4];
	boolean m_bContendedRAM[4];
	boolean m_bContendedIO[4];
	const u8 *m_pReadChunk[8];	// lo que se usa en cada acceso
	u8 *m_pWriteChunk[8];
	boolean m_bContendedChunk[8];
	boolean m_bContendedIOChunk[8];
	const u8 *m_pScreenPage;

	u8 m_nPort7FFD;
	u8 m_nPort1FFD;			// (y el EFF7 del Pentagon 1024)
	u8 m_nHSR;			// TC2068/TS2068
	boolean m_bEXROM;
	const CTimexDock *m_pDock;	// el cartucho (0 en los demás)
};

#endif
