//
// beta128.cpp - Beta 128 (TR-DOS) del Pentagon: WD1793, cuatro unidades y .TRD/.SCL
//
// Puertos y registro de sistema como en ESPectrum (Ports.cpp), que es de
// donde viene el WD1793 (wd1793.cpp, MIT). Paginación como en Fuse
// (z80/z80_ops.c, peripherals/disk/beta.c).
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "beta128.h"
#include "zxmemory.h"
#include "i18n.h"
#include <circle/util.h>

CBeta128::CBeta128 (void)
:	m_bROM (FALSE),
	m_pModelROM (0),
	m_bServiceROM (FALSE),
	m_bServiceOn (FALSE),
	m_bConnected (FALSE),
	m_bPaged (FALSE),
	m_nSystem (0),
	m_nLastStep (0),
	m_nLastUse (0)
{
	memset (&m_WD, 0, sizeof m_WD);
	memset (m_Disk, 0, sizeof m_Disk);
	for (unsigned i = 0; i < BETA_DRIVES; i++)
	{
		m_pImage[i] = 0;
		m_nImageSize[i] = 0;
		m_bSCL[i] = FALSE;
	}
	memset (m_ROM, 0xFF, sizeof m_ROM);
	rvmWD1793Reset (&m_WD);
}

CBeta128::~CBeta128 (void)
{
	for (unsigned i = 0; i < BETA_DRIVES; i++)
	{
		Eject (i);
	}
}

void CBeta128::SetROM (const u8 *pROM)
{
	memcpy (m_ROM, pROM, sizeof m_ROM);
	m_bROM = TRUE;
}

void CBeta128::SetServiceROM (const u8 *pROM)
{
	memcpy (m_ServiceROM, pROM, sizeof m_ServiceROM);
	m_bServiceROM = TRUE;
}

boolean CBeta128::SetConnected (boolean bConnected)
{
	m_bConnected = bConnected && (m_bROM || m_pModelROM != 0);
	if (!m_bConnected && m_bPaged)
	{
		m_bPaged = FALSE;
		return TRUE;
	}
	return FALSE;
}

void CBeta128::Reset (void)
{
	m_bPaged = FALSE;
	// el reset del Spectrum llega al controlador (como el bit 2 del puerto
	// 0xFF); los discos siguen dentro
	rvmWD1793Reset (&m_WD);
	m_WD.control &= ~(kRVMWD177XINTRQ | kRVMWD177XFINTRQ);
	m_nSystem = 0;
}

void CBeta128::Map (CMemory &rMem) const
{
	if (m_bPaged && m_bConnected)
	{
		boolean bService = m_bServiceOn && !(rMem.GetPort7FFD () & 0x10);
		rMem.MapSlot (0, bService ? m_ServiceROM : GetROM (), rMem.GetROMSink ());
	}
}

// El controlador avanza un paso cada WD177XSTEPSTATES t-states (un bit a 250
// kbit/s con el reloj del Spectrum), solo con el cabezal cargado, como en
// ESPectrum
void CBeta128::Step (u64 nTstates, boolean bForce)
{
	if (nTstates <= m_nLastStep)
	{
		return;
	}
	u64 nSteps = (nTstates - m_nLastStep) / WD177XSTEPSTATES;
	m_nLastStep += nSteps * WD177XSTEPSTATES;
	// tras mucho tiempo sin cabezal cargado (un acceso al puerto 0xFF): con
	// unas vueltas del disco basta para que pase lo pendiente (el contador de
	// índices que apaga el cabezal)
	if (nSteps > 0x20000)
	{
		nSteps = 0x20000;
	}

	if (bForce || (m_WD.control & (kRVMWD177XHLD | kRVMWD177XHLT)) != 0)
	{
		while (nSteps > 0)
		{
			uint32_t n = nSteps > 0x10000 ? 0x10000 : (uint32_t) nSteps;
			rvmWD1793Step (&m_WD, n);
			nSteps -= n;
		}
		if (m_WD.status & kRVMWD177XStatusBusy)
		{
			m_nLastUse = nTstates;
		}
	}
}

void CBeta128::Sync (u64 nTstates)
{
	Step (nTstates, FALSE);
}

boolean CBeta128::RecentlyUsed (u64 nTstates, unsigned nClock) const
{
	return m_nLastUse != 0 && nTstates - m_nLastUse < (u64) nClock * 3 / 10;
}

u8 CBeta128::In (u16 nPort, u64 nTstates)
{
	if ((nPort & 0xE3) == 0xE3)
	{
		// sistema: INTRQ en D7 y DRQ en D6
		Step (nTstates, TRUE);
		u8 nValue = 0;
		if (m_WD.control & kRVMWD177XDRQ)
		{
			nValue |= 0x40;
		}
		if (m_WD.control & (kRVMWD177XINTRQ | kRVMWD177XFINTRQ))
		{
			nValue |= 0x80;
		}
		return nValue;
	}

	Step (nTstates, FALSE);
	m_nLastUse = nTstates;
	return rvmWD1793Read (&m_WD, (nPort >> 5) & 0x03);
}

void CBeta128::Out (u16 nPort, u8 nValue, u64 nTstates)
{
	if ((nPort & 0xE3) == 0xE3)
	{
		Step (nTstates, TRUE);
		WriteSystem (nValue);
		return;
	}

	Step (nTstates, FALSE);
	m_nLastUse = nTstates;
	rvmWD1793Write (&m_WD, (nPort >> 5) & 0x03, nValue);
}

// Puerto 0xFF: D0-D1 unidad, D2 a 0 reinicia el controlador, D3 HLT, D4 cara
// (0: la de arriba), D6 densidad
void CBeta128::WriteSystem (u8 nValue)
{
	m_nSystem = nValue;

	if (m_WD.diskS != (nValue & 0x03))
	{
		m_WD.diskS = nValue & 0x03;
		if (m_WD.disk[m_WD.diskS] != 0 && m_WD.side && m_WD.disk[m_WD.diskS]->sides == 1)
		{
			m_WD.side = 0;
		}
	}

	if (!(nValue & 0x04))
	{
		rvmWD1793Reset (&m_WD);
		m_WD.diskS = nValue & 0x03;	// (el reset la pone a 0)
	}

	if (nValue & 0x08)
	{
		m_WD.control |= kRVMWD177XTest;
	}
	else
	{
		m_WD.control &= ~kRVMWD177XTest;
	}

	if (nValue & 0x10)
	{
		m_WD.side = 0;
	}
	else
	{
		m_WD.side = m_WD.disk[m_WD.diskS] != 0 && m_WD.disk[m_WD.diskS]->sides == 1 ? 0 : 1;
	}

	if (nValue & 0x40)
	{
		m_WD.control |= kRVMWD177XDDEN;
	}
	else
	{
		m_WD.control &= ~kRVMWD177XDDEN;
	}
}

void CBeta128::SetRegisters (u8 nSystem, u8 nTrack, u8 nSector, u8 nData)
{
	rvmWD1793Reset (&m_WD);
	WriteSystem (nSystem | 0x04);
	m_nSystem = nSystem;
	m_WD.track = nTrack;
	m_WD.sector = nSector;
	m_WD.data = nData;
}

////////////////////////////////////////////////////////////////////////////////
// Discos

// Sector 9 de la pista 0 (desplazamiento 0x800): lo que TR-DOS sabe del disco.
// Para un disco de 80 pistas y dos caras (tipo 0x16) con nFiles ficheros que
// ocupan hasta el sector lógico nFirstFree.
void CBeta128::MakeDiskInfo (u8 *pTrack0, unsigned nFiles, unsigned nFirstFree, const char *pLabel)
{
	u8 *pInfo = pTrack0 + 0x800;
	memset (pInfo, 0, 0x100);
	pInfo[0xE1] = nFirstFree % 16;		// primer sector libre
	pInfo[0xE2] = nFirstFree / 16;		// y su pista
	pInfo[0xE3] = 0x16;			// 80 pistas, dos caras
	pInfo[0xE4] = nFiles;
	unsigned nFree = nFirstFree < 2560 ? 2560 - nFirstFree : 0;
	pInfo[0xE5] = nFree & 0xFF;
	pInfo[0xE6] = nFree >> 8;
	pInfo[0xE7] = 0x10;			// TR-DOS
	memset (pInfo + 0xEA, ' ', 9);
	pInfo[0xF4] = 0;			// ficheros borrados
	memset (pInfo + 0xF5, ' ', 8);
	for (unsigned i = 0; i < 8 && pLabel[i] != '\0'; i++)
	{
		pInfo[0xF5 + i] = (u8) pLabel[i];
	}
}

// Prepara la unidad con una imagen vacía de nTracks pistas
boolean CBeta128::Load (unsigned nUnit, unsigned nTracks, unsigned nSides)
{
	Eject (nUnit);

	unsigned nSize = nTracks * nSides * TRD_TRACK_SIZE;
	m_pImage[nUnit] = new u8[nSize];
	if (m_pImage[nUnit] == 0)
	{
		return FALSE;
	}
	memset (m_pImage[nUnit], 0, nSize);
	m_nImageSize[nUnit] = nSize;
	m_bSCL[nUnit] = FALSE;

	rvmwdDisk *pDisk = &m_Disk[nUnit];
	memset (pDisk, 0, sizeof *pDisk);
	pDisk->tracks = nTracks - 1;		// (la última, como en ESPectrum)
	pDisk->sides = nSides;
	pDisk->image = m_pImage[nUnit];
	pDisk->imagesize = nSize;
	pDisk->writeprotect = 0;
	pDisk->modified = false;
	return TRUE;
}

const char *CBeta128::Insert (unsigned nUnit, const u8 *pData, unsigned nSize)
{
	if (nUnit >= BETA_DRIVES)
	{
		return N_("Unidad incorrecta");
	}

	if (nSize >= 9 && memcmp (pData, "SINCLAIR", 8) == 0)
	{
		if (!ConvertSCL (nUnit, pData, nSize))
		{
			return N_("El fichero no es un disco .SCL válido");
		}
	}
	else
	{
		if (nSize < 0x900 || nSize > TRD_MAX_SIZE || nSize % 256 != 0)
		{
			return N_("El fichero no es un disco .TRD válido");
		}
		unsigned nTracks, nSides;
		switch (pData[0x8E3])
		{
		case 0x16:	nTracks = 80; nSides = 2;	break;
		case 0x17:	nTracks = 40; nSides = 2;	break;
		case 0x18:	nTracks = 80; nSides = 1;	break;
		case 0x19:	nTracks = 40; nSides = 1;	break;
		default:	return N_("El fichero no es un disco .TRD válido");
		}
		// con más pistas que las normales (hasta 83, como en ESPectrum)
		while (nSize > nTracks * nSides * TRD_TRACK_SIZE && nTracks < 84)
		{
			nTracks++;
		}
		if (!Load (nUnit, nTracks, nSides))
		{
			return N_("No hay memoria para el disco");
		}
		memcpy (m_pImage[nUnit], pData, nSize);		// (los .TRD cortos: el resto, a 0)
	}

	rvmWD1793InsertDisk (&m_WD, nUnit, &m_Disk[nUnit]);
	return 0;
}

boolean CBeta128::InsertBlank (unsigned nUnit)
{
	if (nUnit >= BETA_DRIVES || !Load (nUnit, 80, 2))
	{
		return FALSE;
	}
	MakeDiskInfo (m_pImage[nUnit], 0, 16, "");
	m_Disk[nUnit].modified = true;		// se graba aunque no se escriba nada
	rvmWD1793InsertDisk (&m_WD, nUnit, &m_Disk[nUnit]);
	return TRUE;
}

// .SCL: "SINCLAIR", el número de ficheros, sus cabeceras de 14 bytes (las 13
// del catálogo de TR-DOS y la longitud en sectores) y los datos seguidos. Se
// pasa a un .TRD de 80 pistas y dos caras con los ficheros desde la pista 1,
// como SCLtoTRD de ESPectrum (de solo lectura, como allí).
boolean CBeta128::ConvertSCL (unsigned nUnit, const u8 *pData, unsigned nSize)
{
	unsigned nFiles = pData[8];
	if (nFiles > 128 || 9 + nFiles * 14 > nSize)
	{
		return FALSE;
	}
	unsigned nSectors = 0;
	for (unsigned i = 0; i < nFiles; i++)
	{
		nSectors += pData[9 + i * 14 + 13];
	}
	unsigned nDataOffset = 9 + nFiles * 14;
	if (nDataOffset + nSectors * 256 > nSize || 16 + nSectors > 2560)
	{
		return FALSE;
	}

	if (!Load (nUnit, 80, 2))
	{
		return FALSE;
	}
	u8 *pImage = m_pImage[nUnit];

	unsigned nNext = 16;			// sector lógico: después de la pista 0
	for (unsigned i = 0; i < nFiles; i++)
	{
		const u8 *pHeader = pData + 9 + i * 14;
		u8 *pEntry = pImage + i * 16;
		memcpy (pEntry, pHeader, 14);
		pEntry[14] = nNext % 16;	// sector
		pEntry[15] = nNext / 16;	// pista lógica
		nNext += pHeader[13];
	}
	MakeDiskInfo (pImage, nFiles, nNext, "SCL_DISK");
	memcpy (pImage + 16 * 256, pData + nDataOffset, nSectors * 256);

	m_bSCL[nUnit] = TRUE;
	m_Disk[nUnit].writeprotect = 1;
	return TRUE;
}

void CBeta128::Eject (unsigned nUnit)
{
	if (nUnit >= BETA_DRIVES)
	{
		return;
	}
	wdDiskEject (&m_WD, nUnit);
	delete [] m_pImage[nUnit];
	m_pImage[nUnit] = 0;
	m_nImageSize[nUnit] = 0;
	m_bSCL[nUnit] = FALSE;
	memset (&m_Disk[nUnit], 0, sizeof m_Disk[nUnit]);
}

const u8 *CBeta128::GetImage (unsigned nUnit, unsigned *pSize) const
{
	if (!HasDisk (nUnit))
	{
		*pSize = 0;
		return 0;
	}
	*pSize = m_nImageSize[nUnit];
	return m_pImage[nUnit];
}
