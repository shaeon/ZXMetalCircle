//
// ata.cpp - Un disco IDE (ATA) con el disco de la tarjeta, para la divIDE
// y el Atom Lite del SAM Coupé
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "ata.h"
#include <string.h>

#define ST_BSY		0x80
#define ST_DRDY		0x40
#define ST_DSC		0x10
#define ST_DRQ		0x08
#define ST_ERR		0x01

#define ER_ABRT		0x04
#define ER_IDNF		0x10
#define ER_UNC		0x40

CATADevice::CATADevice (CSDCard *pCard)
:	m_pCard (pCard),
	m_pGeometryDevice (0),
	m_pOwnDevice (0)
{
	Reset ();
}

void CATADevice::Reset (void)
{
	// la firma de un disco ATA tras el reset
	m_nError = 0x01;
	m_nCount = 1;
	m_nSector = 1;
	m_nCylLow = 0;
	m_nCylHigh = 0;
	m_nHead = 0;
	m_nStatus = ST_DRDY | ST_DSC;
	m_nRemaining = 0;
	m_nLBA = 0;
	m_nLastCommand = 0;
	m_Phase = PhaseReady;
	m_nIndex = 0;
	m_pGeometryDevice = 0;		// (se vuelve a calcular)
}

CBlockDevice *CATADevice::Device (void) const
{
	return m_pCard->GetDevice ();
}

// Geometría por defecto, como un disco de hasta 8 GB: 16 cabezas y 63
// sectores por pista (la que se usa al hacer IDENTIFY y con CHS)
void CATADevice::Geometry (void)
{
	CBlockDevice *pDevice = Device ();
	if (pDevice == m_pGeometryDevice)
	{
		return;
	}
	m_pGeometryDevice = pDevice;
	if (pDevice != 0 && pDevice == m_pOwnDevice)
	{
		m_nCylinders = m_OwnGeometry[0];
		m_nHeads = m_OwnGeometry[1];
		m_nSectors = m_OwnGeometry[2];
		return;
	}
	m_nHeads = 16;
	m_nSectors = 63;
	u32 nTotal = pDevice != 0 ? pDevice->GetSectors () : 0;
	u32 nCylinders = nTotal / (m_nHeads * m_nSectors);
	m_nCylinders = nCylinders > 16383 ? 16383 : (nCylinders == 0 ? 1 : nCylinders);
}

void CATADevice::SetGeometry (unsigned nCylinders, unsigned nHeads, unsigned nSectors)
{
	m_pOwnDevice = Device ();
	m_OwnGeometry[0] = nCylinders;
	m_OwnGeometry[1] = nHeads;
	m_OwnGeometry[2] = nSectors;
	m_pGeometryDevice = 0;
}

u8 CATADevice::Read (unsigned nRegister)
{
	switch (nRegister & 7)
	{
	case 0:
		if (m_Phase != PhaseIn)
		{
			return 0xFF;
		}
		else
		{
			u8 nValue = m_Buffer[m_nIndex++];
			if (m_nIndex >= sizeof m_Buffer)
			{
				if (m_nRemaining > 0)
				{
					StartRead ();		// el siguiente sector
				}
				else
				{
					m_Phase = PhaseReady;
					m_nStatus &= ~ST_DRQ;
				}
			}
			return nValue;
		}

	case 1:	return m_nError;
	case 2:	return m_nCount;
	case 3:	return m_nSector;
	case 4:	return m_nCylLow;
	case 5:	return m_nCylHigh;
	case 6:	return m_nHead;
	default:
		// sin disco (o con el esclavo elegido) no hay nadie que conteste
		return MasterSelected () && Device () != 0 ? m_nStatus : 0x00;
	}
}

void CATADevice::Write (unsigned nRegister, u8 nValue)
{
	switch (nRegister & 7)
	{
	case 0:
		if (m_Phase == PhaseOut)
		{
			m_Buffer[m_nIndex++] = nValue;
			if (m_nIndex >= sizeof m_Buffer)
			{
				CBlockDevice *pDevice = Device ();
				if (pDevice == 0 || pDevice->IsReadOnly () || !pDevice->WriteSector (m_nLBA, m_Buffer))
				{
					m_Phase = PhaseReady;
					Abort (ER_ABRT | ER_UNC);
					return;
				}
				m_pCard->NoteActivity ();
				if (m_nRemaining > 0)
				{
					StartWrite ();
				}
				else
				{
					m_Phase = PhaseReady;
					m_nStatus &= ~ST_DRQ;
				}
			}
		}
		break;

	case 1:	break;				// características (no se usan)
	case 2:	m_nCount = nValue; break;
	case 3:	m_nSector = nValue; break;
	case 4:	m_nCylLow = nValue; break;
	case 5:	m_nCylHigh = nValue; break;
	case 6:	m_nHead = nValue; break;
	default:
		Command (nValue);
		break;
	}
}

void CATADevice::Abort (u8 nError)
{
	m_nError = nError;
	m_nStatus = (m_nStatus | ST_ERR) & ~ST_DRQ;
}

void CATADevice::Command (u8 nCommand)
{
	if (!MasterSelected () || Device () == 0)
	{
		return;				// (no hay disco)
	}
	Geometry ();

	m_nLastCommand = nCommand;
	m_Phase = PhaseReady;
	m_nError = 0;
	m_nStatus = ST_DRDY | ST_DSC;

	switch (nCommand)
	{
	case 0x20:				// READ SECTORS (con y sin reintentos)
	case 0x21:
		m_nRemaining = m_nCount != 0 ? m_nCount : 256;
		StartRead ();
		break;

	case 0x30:				// WRITE SECTORS
	case 0x31:
		m_nRemaining = m_nCount != 0 ? m_nCount : 256;
		StartWrite ();
		break;

	case 0xEC:				// IDENTIFY DEVICE
		Identify ();
		break;

	case 0x91:				// INITIALIZE DEVICE PARAMETERS
		if (m_nCount == 0)
		{
			Abort (ER_ABRT);
		}
		else
		{
			u32 nTotal = m_nCylinders * m_nHeads * m_nSectors;
			m_nHeads = (m_nHead & 0x0F) + 1;
			m_nSectors = m_nCount;
			u32 nCylinders = nTotal / (m_nHeads * m_nSectors);
			m_nCylinders = nCylinders > 65535 ? 65535 : (nCylinders == 0 ? 1 : nCylinders);
		}
		break;

	case 0x10: case 0x11: case 0x12: case 0x13:	// recalibrar
	case 0x14: case 0x15: case 0x16: case 0x17:
	case 0x18: case 0x19: case 0x1A: case 0x1B:
	case 0x1C: case 0x1D: case 0x1E: case 0x1F:
	case 0x40: case 0x41:			// verificar
	case 0x70:				// buscar
	case 0xE0: case 0xE1: case 0xE2: case 0xE3:	// energía
	case 0xE5: case 0xE6: case 0xE7:	// (y vaciar la caché)
	case 0xEF:				// SET FEATURES
		break;

	default:
		Abort (ER_ABRT);
		break;
	}
}

boolean CATADevice::Seek (void)
{
	CBlockDevice *pDevice = Device ();
	u32 nLBA;
	if (m_nHead & 0x40)
	{
		nLBA = ((u32) (m_nHead & 0x0F) << 24) | ((u32) m_nCylHigh << 16) | ((u32) m_nCylLow << 8) | m_nSector;
	}
	else
	{
		unsigned nCylinder = (m_nCylHigh << 8) | m_nCylLow;
		unsigned nHead = m_nHead & 0x0F;
		if (nCylinder >= m_nCylinders || nHead >= m_nHeads || m_nSector == 0 || m_nSector > m_nSectors)
		{
			Abort (ER_ABRT | ER_IDNF);
			return FALSE;
		}
		nLBA = (nCylinder * m_nHeads + nHead) * m_nSectors + (m_nSector - 1);
	}
	if (pDevice == 0 || nLBA >= pDevice->GetSectors ())
	{
		Abort (ER_ABRT | ER_IDNF);
		return FALSE;
	}
	m_nLBA = nLBA;
	return TRUE;
}

// Los registros pasan al sector siguiente (al acabar cada uno, como el disco)
void CATADevice::NextSector (void)
{
	m_nCount--;
	if (m_nHead & 0x40)
	{
		u32 nLBA = m_nLBA + 1;
		m_nSector = nLBA & 0xFF;
		m_nCylLow = (nLBA >> 8) & 0xFF;
		m_nCylHigh = (nLBA >> 16) & 0xFF;
		m_nHead = (m_nHead & 0xF0) | ((nLBA >> 24) & 0x0F);
	}
	else if (++m_nSector > m_nSectors)
	{
		m_nSector = 1;
		unsigned nHead = (m_nHead & 0x0F) + 1;
		if (nHead >= m_nHeads)
		{
			nHead = 0;
			unsigned nCylinder = ((m_nCylHigh << 8) | m_nCylLow) + 1;
			m_nCylLow = nCylinder & 0xFF;
			m_nCylHigh = (nCylinder >> 8) & 0xFF;
		}
		m_nHead = (m_nHead & 0xF0) | nHead;
	}
}

void CATADevice::StartRead (void)
{
	if (!Seek ())
	{
		m_Phase = PhaseReady;
		m_nRemaining = 0;
		return;
	}
	if (!Device ()->ReadSector (m_nLBA, m_Buffer))
	{
		m_Phase = PhaseReady;
		m_nRemaining = 0;
		Abort (ER_ABRT | ER_UNC);
		return;
	}
	m_pCard->NoteActivity ();
	m_nRemaining--;
	NextSector ();
	m_Phase = PhaseIn;
	m_nIndex = 0;
	m_nStatus |= ST_DRQ;
}

void CATADevice::StartWrite (void)
{
	if (!Seek ())
	{
		m_Phase = PhaseReady;
		m_nRemaining = 0;
		return;
	}
	m_nRemaining--;
	NextSector ();
	m_Phase = PhaseOut;
	m_nIndex = 0;
	m_nStatus |= ST_DRQ;
}

// Palabra n del sector (little endian, como lo lee la divIDE)
static void SetWord (u8 *pBuffer, unsigned nWord, unsigned nValue)
{
	pBuffer[nWord * 2] = nValue & 0xFF;
	pBuffer[nWord * 2 + 1] = (nValue >> 8) & 0xFF;
}

// Las cadenas de IDENTIFY van con los dos bytes de cada palabra cambiados
static void SetString (u8 *pBuffer, unsigned nWord, unsigned nWords, const char *pString)
{
	for (unsigned i = 0; i < nWords * 2; i++)
	{
		char c = *pString != '\0' ? *pString++ : ' ';
		pBuffer[nWord * 2 + (i ^ 1)] = c;
	}
}

void CATADevice::Identify (void)
{
	u32 nTotal = Device ()->GetSectors ();
	u32 nCHS = m_nCylinders * m_nHeads * m_nSectors;

	memset (m_Buffer, 0, sizeof m_Buffer);
	SetWord (m_Buffer, 0, 0x0040);			// disco fijo
	SetWord (m_Buffer, 1, m_nCylinders);
	SetWord (m_Buffer, 3, m_nHeads);
	SetWord (m_Buffer, 6, m_nSectors);
	SetString (m_Buffer, 10, 10, "ZXMC0001");	// número de serie
	SetString (m_Buffer, 23, 4, "1.0");		// firmware
	SetString (m_Buffer, 27, 20, "ZXMetalCircle IDE");
	SetWord (m_Buffer, 47, 0);			// sin READ MULTIPLE
	SetWord (m_Buffer, 49, 0x0200);			// LBA
	SetWord (m_Buffer, 53, 0x0001);			// las palabras 54-58 valen
	SetWord (m_Buffer, 54, m_nCylinders);
	SetWord (m_Buffer, 55, m_nHeads);
	SetWord (m_Buffer, 56, m_nSectors);
	SetWord (m_Buffer, 57, nCHS & 0xFFFF);
	SetWord (m_Buffer, 58, nCHS >> 16);
	SetWord (m_Buffer, 60, nTotal & 0xFFFF);	// sectores con LBA
	SetWord (m_Buffer, 61, nTotal >> 16);

	m_nRemaining = 0;
	m_Phase = PhaseIn;
	m_nIndex = 0;
	m_nStatus |= ST_DRQ;
}
