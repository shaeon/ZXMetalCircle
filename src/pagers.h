//
// pagers.h - Periféricos que tapan la memoria: Interface 1 y 2, LEC y Multiface
//
// Fase 2c de la capa de máquinas: los periféricos salen de CSpectrum. Todos
// siguen la misma forma, sin funciones virtuales:
//
//   Reset ()		lo que hace el botón de reset
//   Map (CMemory &)	si está paginado, pone sus páginas encima (MapSlot)
//   y sus puertos	CSpectrum se los pasa cuando le tocan
//
// Cuando su paginación cambia, devuelven TRUE (o lo dicen en *pbPaging) y
// CSpectrum vuelve a calcular las páginas (UpdatePaging).
//
// Lógica portada a C++ desde JSpeccy (machine/Memory.java, Spectrum.java)
// (c) José Luis Sánchez, GPLv3
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _zx_pagers_h
#define _zx_pagers_h

#include "zxmemory.h"
#include <circle/types.h>
#include <circle/util.h>

////////////////////////////////////////////////////////////////////////////////
// Interface 2: un cartucho de 16 KB en lugar de la ROM (no en el +2A/+3)

class CInterface2
{
	friend class CSnapshot;		// los cartuchos de los .z80 y .szx

public:
	CInterface2 (void) : m_bInserted (FALSE) {}

	// FALSE si no vale (vacío, más de 16 KB o un +2A/+3). Falta el reset.
	boolean Insert (const u8 *pROM, unsigned nSize, TCodeModel CodeModel);
	boolean Eject (void)		{ boolean bWas = m_bInserted; m_bInserted = FALSE; return bWas; }
	boolean IsInserted (void) const	{ return m_bInserted; }

	void Map (CMemory &rMem) const
	{
		if (m_bInserted && rMem.GetCodeModel () != CodeModelPlus3)
		{
			rMem.MapSlot (0, m_ROM, rMem.GetROMSink ());
		}
	}

private:
	boolean m_bInserted;
	u8 m_ROM[0x4000];
public:
	boolean Owns (const u8 *p) const	{ return p >= m_ROM && p < m_ROM + sizeof m_ROM; }	// (el depurador)
private:
};

////////////////////////////////////////////////////////////////////////////////
// ROM del Interface 1 (8 KB, repetida en los 16 KB de abajo): entra al leer
// la instrucción de 0x0008 (errores y extensiones del BASIC) o de 0x1708
// (CLOSE#) y sale al leer la de 0x0700. No en el +2A/+3. Sus microdrives,
// su red y su RS232 son CInterface1 (interface1.h).

class CInterface1ROM
{
public:
	CInterface1ROM (void) : m_bROM (FALSE), m_bConnected (FALSE), m_bPaged (FALSE)
		{ memset (m_Page, 0xFF, sizeof m_Page); }	// sin ROM hasta SetROM

	void SetROM (const u8 *pROM)
	{
		memcpy (m_Page, pROM, 0x2000);
		memcpy (m_Page + 0x2000, pROM, 0x2000);
		m_bROM = TRUE;
	}
	boolean HasROM (void) const		{ return m_bROM; }

	// TRUE si deja de estar paginada (hay que recalcular las páginas)
	boolean SetConnected (boolean bConnected)
	{
		m_bConnected = bConnected;
		if (!bConnected && m_bPaged)
		{
			m_bPaged = FALSE;
			return TRUE;
		}
		return FALSE;
	}
	boolean IsConnected (void) const	{ return m_bConnected; }

	void Reset (void)			{ m_bPaged = FALSE; }
	boolean IsPaged (void) const		{ return m_bPaged; }
	void Page (void)			{ m_bPaged = TRUE; }	// falta UpdatePaging
	void Unpage (void)			{ m_bPaged = FALSE; }	// ídem
	u8 Read (u16 nAddress) const		{ return m_Page[nAddress & 0x3FFF]; }
	boolean Owns (const u8 *p) const	{ return p >= m_Page && p < m_Page + sizeof m_Page; }	// (el depurador)

	void Map (CMemory &rMem) const
	{
		if (m_bPaged && m_bConnected && rMem.GetCodeModel () != CodeModelPlus3)
		{
			rMem.MapSlot (0, m_Page, rMem.GetROMSink ());
		}
	}

private:
	boolean m_bROM;
	boolean m_bConnected;
	boolean m_bPaged;
	u8 m_Page[0x4000];
};

////////////////////////////////////////////////////////////////////////////////
// LEC (Lorenzo Electronic Computing): 480 KB en 0x0000-0x7FFF, en el 48K o en
// un 128K en modo 48K, para el CP/M de LEC

class CLEC
{
public:
	CLEC (const CMemory &rMem);
	~CLEC (void);

	// FALSE si no hay memoria. Al desconectar, hay que recalcular las páginas.
	boolean SetConnected (boolean bConnected);
	boolean IsConnected (void) const	{ return m_pRAM != 0; }

	void Reset (void)			{ m_bPaged = FALSE; m_bUsed = FALSE; }
	boolean IsPaged (void) const		{ return m_bPaged; }
	boolean IsUsed (void) const		{ return m_bUsed; }	// desde el reset
	// Para el depurador: la página (0-14) de un puntero a su memoria, o -1
	int PageOf (const u8 *p) const
	{
		return m_pRAM != 0 && p >= m_pRAM && p < m_pRAM + 15 * 0x8000 ? (int) ((p - m_pRAM) / 0x8000) : -1;
	}

	// Conectada y con un modelo en el que funciona
	boolean IsActive (void) const
		{ return m_pRAM != 0 && (IsSinclair48K (m_rMem.GetModel ()) || Is128Mode ()); }
	boolean IsPort (u16 nPort, u8 nValue) const;
	void Write (u8 nValue);			// falta UpdatePaging

	// TRUE si la ha puesto (entonces no se pone nada más encima)
	boolean Map (CMemory &rMem) const;

private:
	boolean Is128Mode (void) const;

	const CMemory &m_rMem;
	u8 *m_pRAM;			// páginas 0-14 (la 15 es la RAM alta del propio 48K)
	boolean m_bPaged;
	boolean m_bUsed;
	unsigned m_nPage;
};

////////////////////////////////////////////////////////////////////////////////
// Multiface (MF1 en 48K, MF128 en 128K, MF3 en +2A/+3): 8 KB de ROM y 8 KB de
// RAM en 0x0000-0x3FFF

class CMultiface
{
public:
	CMultiface (const CMemory &rMem);

	// Las ROMs (8 KB) se cargan desde la SD; sin ROM no hay Multiface para
	// ese modelo
	void SetROM (TCodeModel CodeModel, const u8 *pROM);
	void SetEnabled (boolean bEnabled)	{ m_bEnabled = bEnabled; }
	// Conectado y con ROM para este modelo (la divMMC y la Spectranet, que
	// usan la NMI, las mira CSpectrum)
	boolean IsReady (void) const
		{ return m_bEnabled && m_bHasROM[m_rMem.GetCodeModel ()]; }

	void Reset (void)			{ m_bPaged = FALSE; m_bLocked = TRUE; }
	boolean IsPaged (void) const		{ return m_bPaged; }
	void Unlock (void)			{ m_bLocked = FALSE; }

	// TRUE si cambia la paginación (con el MF listo)
	boolean Page (void);
	boolean Unpage (void);

	// Puertos (con el MF listo). In: TRUE si el MF da el valor
	boolean In (u16 nPort, u8 *pValue, boolean *pbPaging);
	void Out (u16 nPort, u16 nPC);

	// Para el depurador: TRUE si el MF hace algo con ese puerto ahora (los
	// mismos casos que In y Out). En el 48K, IN 1F con el MF paginado lo
	// quita, pero el dato es del Kempston (el MF1 también tenía uno): eso
	// no cuenta como suyo
	boolean IsPort (u16 nPort, boolean bIn) const;

	u8 Read (u16 nAddress) const		{ return m_Page[nAddress]; }
	// Para el depurador: 1 si el puntero es de su ROM, 2 de su RAM, 0 nada
	unsigned PartOf (const u8 *p) const
	{
		return p >= m_Page && p < m_Page + 0x2000 ? 1 : p >= m_Page + 0x2000 && p < m_Page + 0x4000 ? 2 : 0;
	}
	boolean IsROM (u16 nAddress) const	{ return m_bPaged && nAddress < 0x2000; }

	void Map (CMemory &rMem);

private:
	const CMemory &m_rMem;
	boolean m_bEnabled;
	boolean m_bPaged;
	boolean m_bLocked;
	boolean m_bHasROM[3];
	u8 m_ROM[3][0x2000];
	u8 m_Page[0x4000];		// 0x0000-0x1FFF ROM, 0x2000-0x3FFF RAM
};

#endif
