//
// smuc.cpp - SMUC, la interfaz de disco duro del Scorpion ZS-256
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "smuc.h"
#include <circle/util.h>

#define SMUC_SDA	0x10
#define SMUC_SCL	0x40

////////////////////////////////////////////////////////////////////////////////
// EEPROM 24C16

CSMUCEEPROM::CSMUCEEPROM (void)
:	m_nAddress (0),
	m_bModified (FALSE)
{
	memset (m_Memory, 0xFF, sizeof m_Memory);	// (borrada)
	Reset ();
}

void CSMUCEEPROM::Reset (void)
{
	m_State = StateIdle;
	m_nPrev = SMUC_SDA | SMUC_SCL;
	m_nShift = 0;
	m_nBits = 0;
	m_bAckSlot = FALSE;
	m_bMasterAck = FALSE;
	m_bOut = TRUE;
}

boolean CSMUCEEPROM::GetSDA (void) const
{
	return (m_nPrev & SMUC_SDA) && m_bOut;		// (colector abierto)
}

void CSMUCEEPROM::Write (u8 nValue)
{
	boolean bSCL = (nValue & SMUC_SCL) != 0;
	boolean bSDA = (nValue & SMUC_SDA) != 0;
	boolean bPrevSCL = (m_nPrev & SMUC_SCL) != 0;
	boolean bPrevSDA = (m_nPrev & SMUC_SDA) != 0;
	m_nPrev = nValue;

	if (bSCL && bPrevSCL && bSDA != bPrevSDA)
	{
		// SDA cambia con SCL arriba: START (baja) o STOP (sube)
		m_State = bSDA ? StateIdle : StateCommand;
		m_nBits = 0;
		m_bAckSlot = FALSE;
		m_bMasterAck = FALSE;
		m_bOut = TRUE;
		return;
	}

	if (m_State == StateIdle)
	{
		return;
	}

	if (bSCL && !bPrevSCL)
	{
		// subida: la EEPROM lee SDA
		if (m_bAckSlot)
		{
			if (m_bMasterAck && bSDA)
			{
				m_State = StateIdle;	// el maestro no da ACK: fin de la lectura
				m_bOut = TRUE;
			}
			return;
		}
		if (m_State != StateRead && m_nBits < 8)
		{
			m_nShift = (m_nShift << 1) | (bSDA ? 1 : 0);
			m_nBits++;
		}
		return;
	}

	if (!bSCL && bPrevSCL)
	{
		// bajada: la EEPROM pone SDA
		if (m_bAckSlot)
		{
			// fin del ACK: la lectura sigue con el byte siguiente
			m_bAckSlot = FALSE;
			m_bMasterAck = FALSE;
			m_bOut = TRUE;
			m_nBits = 0;
			if (m_State == StateRead)
			{
				m_nShift = m_Memory[m_nAddress];
				m_nAddress = (m_nAddress + 1) & (SMUC_NVRAM_SIZE - 1);
				m_bOut = (m_nShift & 0x80) != 0;
				m_nShift <<= 1;
				m_nBits = 1;
			}
			return;
		}
		if (m_State == StateRead)
		{
			if (m_nBits < 8)
			{
				m_bOut = (m_nShift & 0x80) != 0;
				m_nShift <<= 1;
				m_nBits++;
			}
			else
			{
				m_bOut = TRUE;		// suelta SDA: el ACK es del maestro
				m_bAckSlot = TRUE;
				m_bMasterAck = TRUE;
			}
			return;
		}
		if (m_nBits == 8)
		{
			Received ();
		}
	}
}

// Un byte entero (en m_nShift): la EEPROM lo confirma en el pulso siguiente
void CSMUCEEPROM::Received (void)
{
	switch (m_State)
	{
	case StateCommand:
		if ((m_nShift & 0xF0) != 0xA0)
		{
			m_State = StateIdle;		// no es para ella: sin ACK
			return;
		}
		m_nAddress = (m_nAddress & 0xFF) | ((m_nShift & 0x0E) << 7);
		if (m_nShift & 0x01)
		{
			m_State = StateRead;		// lee desde la dirección de ahora
			m_bOut = FALSE;
			m_bAckSlot = TRUE;
			return;
		}
		m_State = StateAddress;
		break;

	case StateAddress:
		m_nAddress = (m_nAddress & 0x700) | m_nShift;
		m_State = StateWrite;
		break;

	case StateWrite:
		if (m_Memory[m_nAddress] != m_nShift)
		{
			m_Memory[m_nAddress] = m_nShift;
			m_bModified = TRUE;
		}
		// (dentro de su página de 16 bytes)
		m_nAddress = (m_nAddress & ~0x0F) | ((m_nAddress + 1) & 0x0F);
		break;

	default:
		return;
	}
	m_bOut = FALSE;		// ACK
	m_bAckSlot = TRUE;
}

////////////////////////////////////////////////////////////////////////////////
// SMUC

CSMUC::CSMUC (CSDCard *pCard)
:	m_ATA (pCard)
{
	Reset ();
}

void CSMUC::Reset (void)
{
	m_ATA.Reset ();
	m_EEPROM.Reset ();
	m_nSystem = 0;
	m_nVirtualFDD = 0;
	m_nReadHigh = 0xFF;
	m_nWriteHigh = 0;
}

u8 CSMUC::In (u16 nPort)
{
	switch (nPort & 0xA044)
	{
	case 0x8000:	return m_CMOS.ReadData ();			// 0xDFBA
	case 0xA000:	return m_EEPROM.GetSDA () ? 0xFF : 0xBF;	// 0xFFBA
	case 0x2000:	return m_nVirtualFDD | 0x3F;			// 0x7FBA
	case 0x0000:	return 0x3F;					// 0x5FBA
	case 0x0004:							// 0x5FBE
	case 0x2004:	return 0x57;					// 0x7FBE
	default:	break;
	}

	if ((nPort & 0x8044) != 0x8004)
	{
		return 0xFF;
	}
	// el IDE
	if (m_nSystem & 0x80)
	{
		// el estado (alternativo); sin disco (o con el esclavo), FF
		return (nPort & 0x0100) || !m_ATA.IsAnswering () ? 0xFF : m_ATA.Read (7);
	}
	if (!(nPort & 0x2000))
	{
		return m_nReadHigh;
	}
	unsigned nRegister = (nPort >> 8) & 7;
	if (nRegister == 7 && !m_ATA.IsAnswering ())
	{
		// sin disco (o con el esclavo), el estado da FF, como Unreal Speccy:
		// la ProfROM no se queda 16 s esperando a un disco que no está
		return 0xFF;
	}
	if (nRegister != 0)
	{
		return m_ATA.Read (nRegister);
	}
	u8 nLow = m_ATA.Read (0);
	m_nReadHigh = m_ATA.Read (0);
	return nLow;
}

void CSMUC::Out (u16 nPort, u8 nValue)
{
	switch (nPort & 0xA044)
	{
	case 0x8000:						// 0xDFBA: el reloj
		if (m_nSystem & 0x80)
		{
			m_CMOS.WriteData (nValue);
		}
		else
		{
			m_CMOS.WriteAddress (nValue);
		}
		return;

	case 0xA000:						// 0xFFBA: sistema
		if (nValue & 0x01)
		{
			m_ATA.Reset ();
		}
		m_EEPROM.Write (nValue);
		m_nSystem = nValue;
		return;

	case 0x2000:						// 0x7FBA
		m_nVirtualFDD = nValue & 0xC0;
		return;

	default:
		break;
	}

	if ((nPort & 0x8044) != 0x8004)
	{
		return;
	}
	if (m_nSystem & 0x80)
	{
		if (!(nPort & 0x0100) && (nValue & 0x04))
		{
			m_ATA.Reset ();		// el control del disco: reinicio
		}
		return;
	}
	if (!(nPort & 0x2000))
	{
		m_nWriteHigh = nValue;
		return;
	}
	unsigned nRegister = (nPort >> 8) & 7;
	if (nRegister != 0)
	{
		m_ATA.Write (nRegister, nValue);
		return;
	}
	m_ATA.Write (0, nValue);
	m_ATA.Write (0, m_nWriteHigh);
}
