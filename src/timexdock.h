//
// timexdock.h - Cartuchos .DCK del TC2068/TS2068 (paso T2c, guia-timex.md)
//
// Un .DCK (formato de Warajevo, el de Fuse y libspectrum) son bloques de una
// cabecera de 9 bytes y sus trozos de 8 KB:
//
//   byte 0	el banco: 0 DOCK, 254 EXROM, 255 HOME
//   bytes 1-8	cada trozo de 8 KB (0x0000, 0x2000... 0xE000):
//		0 no está, 1 RAM vacía (no viene), 2 ROM y 3 RAM (vienen sus
//		8 KB, en orden, detrás de la cabecera)
//
// El DOCK y la EXROM salen con el puerto F4 (ver zxmemory.h); en HOME, lo que
// venga tapa la ROM o la RAM de siempre. Al hacer reset, la RAM del cartucho
// vuelve a ser la del fichero (como Fuse, que lo vuelve a leer).
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _zx_timexdock_h
#define _zx_timexdock_h

#include <circle/types.h>

enum TDockBank
{
	DockBankDock,
	DockBankEXROM,
	DockBankHome,
	DockBankCount
};

enum TDockChunk
{
	DockChunkNone,		// no está
	DockChunkRAMEmpty,	// RAM vacía (a 0)
	DockChunkROM,
	DockChunkRAM		// RAM con lo del fichero
};

#define DOCK_CHUNK_SIZE		0x2000
#define DOCK_MAX_FILE		(3 * (9 + 8 * DOCK_CHUNK_SIZE))	// los tres bancos llenos

class CTimexDock
{
public:
	CTimexDock (void);
	~CTimexDock (void);

	// Lee un .DCK y lo pone; 0 si va bien o el error (N_, para T ()). Si
	// falla, lo que hubiera sigue puesto
	const char *Load (const u8 *pData, unsigned nSize);
	void Eject (void);
	boolean IsInserted (void) const		{ return m_bInserted; }

	// La RAM del cartucho, otra vez como en el fichero (al hacer reset)
	void Restore (void);

	// Un trozo suelto (snapshots .SZX: bloques DOCK y ROM); lo pone puesto
	void SetChunk (unsigned nBank, unsigned nChunk, const u8 *pData, boolean bRAM);

	// El trozo nChunk del banco (0 si no está) y si se puede escribir
	u8 *GetChunk (unsigned nBank, unsigned nChunk) const	{ return m_pChunk[nBank][nChunk]; }
	boolean IsRAM (unsigned nBank, unsigned nChunk) const
	{
		return m_Type[nBank][nChunk] == DockChunkRAM || m_Type[nBank][nChunk] == DockChunkRAMEmpty;
	}

private:
	void Free (void);

private:
	boolean m_bInserted;
	u8 m_Type[DockBankCount][8];
	u8 *m_pChunk[DockBankCount][8];		// lo que se usa
	u8 *m_pOriginal[DockBankCount][8];	// RAM: lo del fichero, para el reset
};

#endif
