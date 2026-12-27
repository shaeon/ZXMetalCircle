//
// atomlite.h - El Atom Lite del SAM Coupé: una tarjeta CompactFlash y un reloj
//
// La interfaz de Edwin Blink, en lugar de la segunda disquetera (puertos
// F0-F7). Con A0-A2:
//  - F5, el registro: 10-17, los del disco (ATA); 0E, el estado sin más y el
//    reset; 1D, el reloj;
//  - F6 y F7, su valor. En el reloj, F6 es la dirección y F7 el dato.
// La tarjeta va siempre en 8 bits, como la ponen el B-DOS y la ROM (SET
// FEATURES 01): los dos bytes de cada palabra, seguidos.
//
// El reloj es un DS17887, que por fuera es el MC146818 (cmos.h) con otro banco
// (el bit 4 del registro A) donde van su modelo, su número y el siglo. Se pone
// con la hora de la Pi al encenderla.
//
// El B-DOS calcula dónde empieza todo con los cilindros, cabezas y sectores del
// disco: han de ser los del que hizo la imagen (los de la cabecera de un .hdf;
// si no la hay, los que calcula SimCoupe). Lo demás, también de SimCoupe
// (Simon Owen) y de nuestro core para MiST.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _zx_atomlite_h
#define _zx_atomlite_h

#include "ata.h"
#include "cmos.h"
#include "sdcard.h"
#include <circle/types.h>

class CAtomLite
{
public:
	CAtomLite (void);

	// La tarjeta (0: sin ella, y sin Atom Lite). Con la geometría de quien la
	// hizo, o a 0 si no se sabe
	void SetDisk (CBlockDevice *pDisk, unsigned nCylinders = 0, unsigned nHeads = 0, unsigned nSectors = 0);
	boolean HasDisk (void) const		{ return m_Card.IsInserted (); }

	void Reset (void);
	u8 Read (unsigned nPort);		// (A0-A2)
	void Write (unsigned nPort, u8 nValue);

	void SetHostTime (u64 nSeconds)		{ m_Clock.SetHostTime (nSeconds); }
	boolean IsActive (void)			{ return m_Card.IsActive (); }	// ¿se ha usado hace poco?
	boolean IsBusy (void) const		{ return HasDisk () && m_ATA.IsTransferring (); }
	u8 GetRegister (void) const		{ return m_nRegister; }
	void SetRegister (u8 nValue)		{ m_nRegister = nValue & 0x1F; }

	enum TKind { KindNone, KindAtomLite, KindAtom };
	// De qué es un disco, por lo que deja el B-DOS (el Atom, el primero, lleva
	// los bytes de cada palabra cambiados)
	static TKind GetKind (CBlockDevice *pDisk, unsigned nCylinders = 0, unsigned nHeads = 0, unsigned nSectors = 0);
	static void Geometry (u32 nTotal, unsigned *pCylinders, unsigned *pHeads, unsigned *pSectors);

private:
	u8 ReadClock (void);
	void WriteClock (u8 nValue);
	boolean IsClockBank1 (void)		{ return (m_nClockA & 0x10) != 0; }

	CSDCard m_Card;
	CATADevice m_ATA;
	CCMOS m_Clock;
	u8 m_nRegister;
	u8 m_nClockAddress;
	u8 m_nClockA;
	u8 m_ClockRAM[64];			// 40-7F del banco 0
};

#endif
