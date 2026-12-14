//
// beta128.h - Beta 128 (TR-DOS) del Pentagon: WD1793, cuatro unidades y .TRD/.SCL
//
// El controlador es el WD1793 de ESPectrum (wd1793.cpp, MIT); aquí van la ROM
// de TR-DOS, su paginación, los puertos y los discos en memoria.
//
// Paginación, como en Fuse y ESPectrum: la ROM de TR-DOS entra al leer una
// instrucción en 0x3D00-0x3DFF con la ROM del BASIC de 48K puesta (bit 4 del
// 0x7FFD) y sale al leer una de 0x4000 en adelante. Los puertos del
// controlador (0x1F, 0x3F, 0x5F, 0x7F) y el de sistema (0xFF) solo responden
// con TR-DOS paginado.
//
// Los discos van enteros en memoria: un .TRD tal cual (con las pistas que
// falten a cero) y un .SCL convertido a .TRD al insertarlo (de solo lectura,
// como en ESPectrum). Lo que se graba se nota en IsModified; el kernel lo
// guarda en la SD (SaveDisks).
//
// El tiempo del controlador avanza con los t-states del Z80: en cada acceso a
// sus puertos y al final de cada cuadro (Sync).
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _zx_beta128_h
#define _zx_beta128_h

#include <circle/types.h>
#include "wd1793.h"

#define BETA_DRIVES		4
#define TRD_TRACK_SIZE		4096		// una pista lógica: 16 sectores de 256
#define TRD_MAX_SIZE		(84 * 2 * TRD_TRACK_SIZE)

class CMemory;

class CBeta128
{
public:
	CBeta128 (void);
	~CBeta128 (void);

	// ROM de TR-DOS (16 KB): sin ella no hay Beta 128
	void SetROM (const u8 *pROM);
	boolean HasROM (void) const		{ return m_bROM; }

	// Scorpion ZS-256: TR-DOS va en la página 3 de su ROM (0: la de
	// trdos.rom). Con ella no hace falta trdos.rom.
	void SetModelROM (const u8 *pROM)	{ m_pModelROM = pROM; }

	// Pentagon 512 y 1024 con la ROM de servicio Gluk (MiSTer, Xpeccy,
	// Unreal Speccy): con TR-DOS paginado (la señal DOS), el bit 4 del 7FFD
	// elige la Gluk (0) o TR-DOS (1); al hacer reset, la señal DOS está
	// puesta y arranca la Gluk. Al salir de TR-DOS (fuera de la ROM), las de
	// siempre.
	void SetServiceROM (const u8 *pROM);
	boolean HasServiceROM (void) const	{ return m_bServiceROM; }
	void SetServiceActive (boolean bOn)	{ m_bServiceOn = bOn && m_bServiceROM; }
	boolean IsServiceActive (void) const	{ return m_bServiceOn && m_bConnected; }

	// Conectada (el modelo la lleva y hay ROM). TRUE si deja de estar
	// paginada (hay que recalcular las páginas).
	boolean SetConnected (boolean bConnected);
	boolean IsConnected (void) const	{ return m_bConnected; }

	void Reset (void);			// despagina y reinicia el controlador
	boolean IsPaged (void) const		{ return m_bPaged; }
	// Para el depurador: el puntero es de su ROM (la del TR-DOS o la de servicio)
	boolean OwnsROM (const u8 *p) const
	{
		const u8 *pROM = GetROM ();
		return (p >= pROM && p < pROM + 0x4000) || (p >= m_ServiceROM && p < m_ServiceROM + sizeof m_ServiceROM);
	}
	void Page (void)			{ m_bPaged = m_bConnected; }	// falta UpdatePaging
	void Unpage (void)			{ m_bPaged = FALSE; }		// ídem
	u8 Read (u16 nAddress) const		{ return GetROM ()[nAddress & 0x3FFF]; }
	void Map (CMemory &rMem) const;

	// Puertos: TRUE si es suyo (con TR-DOS paginado)
	boolean IsPort (u16 nPort) const
	{
		if (!m_bPaged)
		{
			return FALSE;
		}
		u8 n = nPort & 0xE3;
		return n == 0x03 || n == 0x23 || n == 0x43 || n == 0x63 || n == 0xE3;
	}
	u8 In (u16 nPort, u64 nTstates);
	// El registro de sistema (INTRQ en D7, DRQ en D6) sin TR-DOS paginado: el
	// Scorpion lo lee también en su puerto 1F
	u8 ReadSystem (u64 nTstates)		{ return In (0xFF, nTstates); }
	void Out (u16 nPort, u8 nValue, u64 nTstates);

	// Avanza el controlador hasta nTstates (al final de cada cuadro)
	void Sync (u64 nTstates);
	// ¿En uso? (disco acelerado y grabación de los discos al pararse)
	boolean RecentlyUsed (u64 nTstates, unsigned nClock) const;

	// Discos. Insert devuelve 0 o el error (N_).
	const char *Insert (unsigned nUnit, const u8 *pData, unsigned nSize);
	boolean InsertBlank (unsigned nUnit);		// 80 pistas, dos caras, formateado
	void Eject (unsigned nUnit);
	boolean HasDisk (unsigned nUnit) const		{ return nUnit < BETA_DRIVES && m_pImage[nUnit] != 0; }
	boolean IsSCL (unsigned nUnit) const		{ return HasDisk (nUnit) && m_bSCL[nUnit]; }
	boolean IsModified (unsigned nUnit) const	{ return HasDisk (nUnit) && m_Disk[nUnit].modified; }
	void ClearModified (unsigned nUnit)		{ if (HasDisk (nUnit)) m_Disk[nUnit].modified = false; }
	// La imagen .TRD (para grabarla)
	const u8 *GetImage (unsigned nUnit, unsigned *pSize) const;

	// Estado para los snapshots (SZX)
	u8 GetSystemRegister (void) const	{ return m_nSystem; }
	u8 GetTrackRegister (void) const	{ return m_WD.track; }
	u8 GetSectorRegister (void) const	{ return m_WD.sector; }
	u8 GetDataRegister (void) const		{ return m_WD.data; }
	u8 GetStatusRegister (void) const	{ return m_WD.status & 0xFF; }
	void SetRegisters (u8 nSystem, u8 nTrack, u8 nSector, u8 nData);

	// Cabecera de un .TRD (disco vacío o de un .SCL): sector 9 de la pista 0
	static void MakeDiskInfo (u8 *pTrack0, unsigned nFiles, unsigned nFirstFree, const char *pLabel);

private:
	void Step (u64 nTstates, boolean bForce);
	void WriteSystem (u8 nValue);
	boolean Load (unsigned nUnit, unsigned nTracks, unsigned nSides);
	boolean ConvertSCL (unsigned nUnit, const u8 *pData, unsigned nSize);

private:
	boolean m_bROM;
	const u8 *m_pModelROM;		// la TR-DOS del modelo (o 0)
	boolean m_bServiceROM;
	boolean m_bServiceOn;
	u8 m_ServiceROM[0x4000];
	boolean m_bConnected;
	boolean m_bPaged;
	u8 m_nSystem;			// último valor del puerto 0xFF

	rvmWD1793 m_WD;
	rvmwdDisk m_Disk[BETA_DRIVES];
	u8 *m_pImage[BETA_DRIVES];
	unsigned m_nImageSize[BETA_DRIVES];
	boolean m_bSCL[BETA_DRIVES];

	u64 m_nLastStep;		// t-states hasta los que ha avanzado
	u64 m_nLastUse;			// último acceso con el disco en marcha

	u8 m_ROM[0x4000];
	const u8 *GetROM (void) const		{ return m_pModelROM != 0 ? m_pModelROM : m_ROM; }
};

#endif
