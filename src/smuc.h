//
// smuc.h - SMUC, la interfaz de disco duro del Scorpion ZS-256
//
// SMUC («Scorpion & MOA Universal Controller») va en el bus del Scorpion y
// solo se ve con TR-DOS puesto (los puertos de DOS), como el Beta 128. Lleva:
//  - un disco IDE (aquí, el disco de la tarjeta: el mismo que la divIDE,
//    CATADevice, solo el maestro);
//  - un reloj CMOS (el MC146818, CCMOS) para la hora de la ProfROM;
//  - una EEPROM 24C16 (2 KB por I2C) donde la ProfROM guarda su
//    configuración.
//
// Los puertos, como Unreal Speccy (los de la familia (puerto & 0x18A3) ==
// 0x18A2, xxBA y xxBE):
//  - 0xFFBA, sistema. Al escribir: bit 0 reinicia el disco, bit 4 SDA y bit 6
//    SCL de la EEPROM; bit 7 elige qué ve 0xDFBA y si el IDE ve los registros
//    de control. Al leer: bit 6 es SDA (0xFF o 0xBF).
//  - 0xDFBA, el reloj: con el bit 7 de 0xFFBA, el valor; sin él, el registro.
//  - 0x7FBA, la «disquetera virtual» (bits 6 y 7; leído, | 0x3F); 0x5FBA da
//    0x3F, 0x5FBE y 0x7FBE dan 0x57 (versión y revisión).
//  - El IDE en 0xF8BE-0xFFBE (A8-A10, el registro): el de datos (0xF8BE) es
//    de 16 bits, con el byte alto en 0xD8BE (A13 = 0): al leer el de datos,
//    el alto se guarda para leerlo después ahí; al escribir, se escribe
//    antes ahí. Con el bit 7 de 0xFFBA, 0xFEBE es el control del disco
//    (bit 2, reinicio) y al leer, el estado sin efectos.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _zx_smuc_h
#define _zx_smuc_h

#include "ata.h"
#include "cmos.h"
#include <circle/types.h>

#define SMUC_NVRAM_SIZE		2048

// La EEPROM 24C16 (I2C): 8 bloques de 256 bytes; el bloque va en los bits
// 1-3 del byte de dirección del dispositivo (0xA0-0xAF), la escritura avanza
// dentro de 16 bytes y la lectura sigue por toda la memoria.
class CSMUCEEPROM
{
public:
	CSMUCEEPROM (void);

	void Reset (void);			// (la memoria se queda)
	void Write (u8 nValue);			// bit 4 SDA, bit 6 SCL (del puerto)
	boolean GetSDA (void) const;		// la línea (el maestro y la EEPROM)

	const u8 *GetMemory (void) const	{ return m_Memory; }
	void SetMemory (const u8 *pData)	{ for (unsigned i = 0; i < SMUC_NVRAM_SIZE; i++) m_Memory[i] = pData[i]; }
	boolean IsModified (void) const		{ return m_bModified; }
	void ClearModified (void)		{ m_bModified = FALSE; }

private:
	void Received (void);			// un byte entero

	enum TState {StateIdle, StateCommand, StateAddress, StateWrite, StateRead};
	TState m_State;
	u8 m_nPrev;			// el último valor del puerto
	u8 m_nShift;
	unsigned m_nBits;
	boolean m_bAckSlot;		// el noveno pulso (ACK)
	boolean m_bMasterAck;		// y el ACK es del maestro (al leer)
	boolean m_bOut;			// lo que pone la EEPROM en SDA (1: suelta)
	unsigned m_nAddress;
	u8 m_Memory[SMUC_NVRAM_SIZE];
	boolean m_bModified;
};

class CSMUC
{
public:
	CSMUC (CSDCard *pCard);

	void Reset (void);

	static boolean IsPort (u16 nPort)	{ return (nPort & 0x18A3) == 0x18A2; }
	u8 In (u16 nPort);
	void Out (u16 nPort, u8 nValue);

	CCMOS *GetCMOS (void)			{ return &m_CMOS; }
	CSMUCEEPROM *GetEEPROM (void)		{ return &m_EEPROM; }
	CATADevice *GetATA (void)		{ return &m_ATA; }

private:
	CATADevice m_ATA;
	CCMOS m_CMOS;
	CSMUCEEPROM m_EEPROM;
	u8 m_nSystem;			// 0xFFBA
	u8 m_nVirtualFDD;		// 0x7FBA
	u8 m_nReadHigh;			// el byte alto del último dato leído
	u8 m_nWriteHigh;		// y el del próximo que se escriba
};

#endif
