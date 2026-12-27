//
// ata.h - Un disco IDE (ATA) con el disco de la tarjeta, para la divIDE
// y el Atom Lite del SAM Coupé (atomlite.h)
//
// Solo el maestro: con el esclavo elegido (bit 4 del registro de cabeza y
// unidad) no hay disco y el estado da 0. Modo PIO, sin esperas (BSY nunca
// se ve). Órdenes: leer y escribir sectores (0x20/0x21, 0x30/0x31; 0 =
// 256 sectores), IDENTIFY (0xEC), INITIALIZE DEVICE PARAMETERS (0x91) y las
// que no hacen nada en un disco en memoria (0x10 recalibrar, 0x40/0x41
// verificar, 0x70 buscar, 0xE0-0xE7 energía, 0xEF SET FEATURES); las demás
// dan error (ABRT). Direcciones LBA (bit 6 del registro de cabeza) o CHS,
// con la geometría de IDENTIFY o la que fije 0x91. Como Fuse (libspectrum)
// y ZEsarUX.
//
// El registro de datos es de 16 bits: la divIDE lee y escribe los dos bytes
// de cada palabra por el mismo puerto (0xA3), el bajo primero, así que aquí
// va byte a byte por el sector.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _zx_ata_h
#define _zx_ata_h

#include "sdcard.h"
#include <circle/types.h>

class CATADevice
{
public:
	CATADevice (CSDCard *pCard);	// (su disco, el de la tarjeta)

	void Reset (void);

	// Registros 0-7: datos, error/características, número de sectores,
	// sector (LBA 0-7), cilindro bajo (LBA 8-15), cilindro alto (LBA 16-23),
	// cabeza y unidad (LBA 24-27), estado/orden
	u8 Read (unsigned nRegister);
	void Write (unsigned nRegister, u8 nValue);

	// Los cilindros, cabezas y sectores que dice tener, si no son los de
	// siempre (hasta que se cambie de disco)
	void SetGeometry (unsigned nCylinders, unsigned nHeads, unsigned nSectors);

	// A medias con un sector
	boolean IsTransferring (void) const	{ return m_Phase != PhaseReady; }

	// ¿Contesta alguien? (el maestro elegido y con disco)
	boolean IsAnswering (void) const	{ return MasterSelected () && Device () != 0; }

	// (para las pruebas)
	u32 GetLastSector (void) const		{ return m_nLBA; }
	u8 GetLastCommand (void) const		{ return m_nLastCommand; }

private:
	CBlockDevice *Device (void) const;
	boolean MasterSelected (void) const	{ return !(m_nHead & 0x10); }
	void Command (u8 nCommand);
	void Geometry (void);
	boolean Seek (void);		// la dirección de los registros en m_nLBA
	void NextSector (void);		// los registros, al siguiente
	void StartRead (void);
	void StartWrite (void);
	void Identify (void);
	void Abort (u8 nError);

	CSDCard *m_pCard;

	u8 m_nError, m_nCount, m_nSector, m_nCylLow, m_nCylHigh, m_nHead, m_nStatus;
	unsigned m_nRemaining;		// sectores que quedan de la orden
	u32 m_nLBA;
	u8 m_nLastCommand;

	enum TPhase {PhaseReady, PhaseIn, PhaseOut} m_Phase;
	unsigned m_nIndex;
	u8 m_Buffer[512];

	// geometría (CHS)
	unsigned m_nCylinders, m_nHeads, m_nSectors;
	CBlockDevice *m_pGeometryDevice;	// el disco de esa geometría
	CBlockDevice *m_pOwnDevice;		// el de la de SetGeometry (0: ninguno)
	unsigned m_OwnGeometry[3];
};

#endif
