//
// rawfloppy.cpp - Un disquete de doble densidad, con sus pistas en bruto
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "rawfloppy.h"
#include "i18n.h"
#include <circle/util.h>

#define CODE_SECTORS		((160 - 4) * 10)	// los que caben detrás del directorio
#define MGT_SIZE		(80 * 2 * 10 * 512)
#define DOS_SIZE		(80 * 2 * 9 * 512)
#define SAD_SIGNATURE		"Aley's disk backup"
#define SAD_HEADER		22
#define DSK_HEADER		256
#define MAX_SECTORS		32		// por pista
#define DSK_MAX_SECTORS		29		// los que caben en la cabecera de la pista

// lo que ocupa un sector además de sus datos: 12 ceros, la cabecera (4 + 4 +
// 2), 22 de hueco, 12 ceros, la marca (4) y el CRC (2)
#define SECTOR_OVERHEAD		62
#define TRACK_START		60		// el hueco del principio
#define GAP3			24		// el de entre sectores (el de SAMDOS)

CRawFloppy::CRawFloppy (void)
:	m_bModified (FALSE),
	m_bProtected (FALSE),
	m_Format (FormatDSK),
	m_nCyls (0),
	m_nSides (0),
	m_nSectors (0),
	m_nSizeCode (2)
{
	memset (m_Track, 0, sizeof m_Track);
}

CRawFloppy::~CRawFloppy (void)
{
	Clear ();
}

void CRawFloppy::Clear (void)
{
	for (unsigned i = 0; i < RAWFLOPPY_CYLS * 2; i++)
	{
		delete [] m_Track[i].pData;
		m_Track[i].pData = 0;
		m_Track[i].nLength = 0;
	}
	m_bModified = FALSE;
	m_bProtected = FALSE;
}

u16 CRawFloppy::CRC (u16 nCRC, u8 nByte)
{
	nCRC = (u16) (nCRC >> 8 | nCRC << 8);
	nCRC ^= nByte;
	nCRC ^= (nCRC & 0xFF) >> 4;
	nCRC ^= (u16) (nCRC << 12);
	nCRC ^= (u16) ((nCRC & 0xFF) << 5);
	return nCRC;
}

boolean CRawFloppy::AllocTrack (unsigned nCyl, unsigned nSide, unsigned nLength)
{
	TTrack &T = Track (nCyl, nSide);
	delete [] T.pData;
	unsigned nMarks = (nLength + 7) / 8;
	T.pData = new u8[nLength + nMarks];
	if (T.pData == 0)
	{
		T.nLength = 0;
		return FALSE;
	}
	T.nLength = nLength;
	memset (T.pData, 0x4E, nLength);
	memset (T.pData + nLength, 0, nMarks);
	return TRUE;
}

unsigned CRawFloppy::GetLength (unsigned nCyl, unsigned nSide) const
{
	return nCyl < RAWFLOPPY_CYLS && nSide < 2 ? Track (nCyl, nSide).nLength : 0;
}

u8 CRawFloppy::ReadByte (unsigned nCyl, unsigned nSide, unsigned nPos, boolean *pMark) const
{
	*pMark = FALSE;
	if (nPos >= GetLength (nCyl, nSide))
	{
		return 0;
	}
	const TTrack &T = Track (nCyl, nSide);
	*pMark = (T.pData[T.nLength + nPos / 8] >> (nPos & 7)) & 1;
	return T.pData[nPos];
}

void CRawFloppy::WriteByte (unsigned nCyl, unsigned nSide, unsigned nPos, u8 nByte, boolean bMark)
{
	if (nCyl >= RAWFLOPPY_CYLS || nSide >= 2)
	{
		return;
	}
	TTrack &T = Track (nCyl, nSide);
	if (T.nLength == 0 && !AllocTrack (nCyl, nSide, RAWFLOPPY_TRACK))
	{
		return;
	}
	if (nPos < T.nLength)
	{
		T.pData[nPos] = nByte;
		u8 &rMarks = T.pData[T.nLength + nPos / 8];
		u8 nBit = 1 << (nPos & 7);
		rMarks = bMark ? rMarks | nBit : rMarks & ~nBit;
		m_bModified = TRUE;
	}
}

////////////////////////////////////////////////////////////////////////////////
// De los sectores a la pista

struct CRawFloppy::TWriter		// escribe seguido en una pista, con su CRC
{
	TTrack &T;
	unsigned nPos;
	u16 nCRC;

	void Put (u8 nByte, boolean bMark = FALSE)
	{
		if (nPos < T.nLength)
		{
			T.pData[nPos] = nByte;
			if (bMark)
			{
				T.pData[T.nLength + nPos / 8] |= 1 << (nPos & 7);
			}
		}
		nPos++;
		nCRC = CRC (nCRC, nByte);
	}
	void Fill (u8 nByte, unsigned nCount)
	{
		while (nCount-- > 0)
		{
			Put (nByte);
		}
	}
	void Mark (u8 nType)
	{
		Fill (0x00, 12);
		nCRC = 0xFFFF;
		for (unsigned i = 0; i < 3; i++)
		{
			Put (0xA1, TRUE);
		}
		Put (nType);
	}
	void PutCRC (boolean bWrong)
	{
		u16 n = bWrong ? nCRC ^ 0x5555 : nCRC;
		Put (n >> 8);
		Put (n & 0xFF);
	}
};

boolean CRawFloppy::BuildTrack (unsigned nCyl, unsigned nSide, const TSector *pSectors,
				const u8 *const *ppData, unsigned nCount)
{
	unsigned nBytes = 0;
	for (unsigned i = 0; i < nCount; i++)
	{
		nBytes += SECTOR_OVERHEAD + (pSectors[i].bNoData ? 0 : pSectors[i].nSize);
	}
	// los huecos, los normales; si no caben, se encogen, y las pistas con más
	// de lo que cabe (protecciones) son más largas, en la misma vuelta
	unsigned nStart = TRACK_START, nGap = GAP3;
	if (nCount > 0 && nStart + nBytes + nCount * nGap > RAWFLOPPY_TRACK)
	{
		nStart = 32;
		unsigned nFree = nStart + nBytes < RAWFLOPPY_TRACK ? RAWFLOPPY_TRACK - nStart - nBytes : 0;
		nGap = nFree / nCount;
		nGap = nGap < 8 ? 8 : nGap > GAP3 ? GAP3 : nGap;
	}
	unsigned nLength = nStart + nBytes + nCount * nGap;
	if (!AllocTrack (nCyl, nSide, nLength < RAWFLOPPY_TRACK ? RAWFLOPPY_TRACK : nLength))
	{
		return FALSE;
	}

	TWriter W = {Track (nCyl, nSide), 0, 0};
	W.Fill (0x4E, nStart);
	for (unsigned i = 0; i < nCount; i++)
	{
		const TSector &S = pSectors[i];
		W.Mark (0xFE);
		for (unsigned j = 0; j < 4; j++)
		{
			W.Put (S.ID[j]);
		}
		W.PutCRC (S.bIDError);
		W.Fill (0x4E, 22);
		if (S.bNoData)
		{
			W.Fill (0x4E, 18);
		}
		else
		{
			W.Mark (S.bDeleted ? 0xF8 : 0xFB);
			for (unsigned j = 0; j < S.nSize; j++)
			{
				W.Put (ppData[i][j]);
			}
			W.PutCRC (S.bDataError);
		}
		W.Fill (0x4E, nGap);
	}
	return TRUE;
}

unsigned CRawFloppy::RegularOffset (unsigned nCyl, unsigned nSide) const
{
	unsigned nTrack = m_Format == FormatSAD ? nSide * m_nCyls + nCyl : nCyl * m_nSides + nSide;
	return (m_Format == FormatSAD ? SAD_HEADER : 0) + nTrack * m_nSectors * (128 << m_nSizeCode);
}

boolean CRawFloppy::BuildRegular (const u8 *pData)
{
	TSector Sectors[MAX_SECTORS];
	const u8 *Data[MAX_SECTORS];
	for (unsigned nCyl = 0; nCyl < m_nCyls; nCyl++)
	{
		for (unsigned nSide = 0; nSide < m_nSides; nSide++)
		{
			for (unsigned i = 0; i < m_nSectors; i++)
			{
				TSector &S = Sectors[i];
				memset (&S, 0, sizeof S);
				S.ID[0] = nCyl;
				S.ID[1] = nSide;
				// cada pista empieza dos sectores más tarde que la
				// anterior, como las formatea SAMDOS: al cambiar de
				// pista no se pierde una vuelta
				unsigned nSector = (i + m_nSectors * RAWFLOPPY_CYLS - 2 * nCyl) % m_nSectors;
				S.ID[2] = nSector + 1;
				S.ID[3] = m_nSizeCode;
				S.nSize = 128 << m_nSizeCode;
				Data[i] = pData + RegularOffset (nCyl, nSide) + nSector * S.nSize;
			}
			if (!BuildTrack (nCyl, nSide, Sectors, Data, m_nSectors))
			{
				return FALSE;
			}
		}
	}
	return TRUE;
}

const char *CRawFloppy::Load (const u8 *pData, unsigned nSize)
{
	static const char *NotADisk = N_("El fichero no es un disquete del SAM válido");
	static const char *NoMemory = N_("No hay memoria para el disco");

	Clear ();
	if (nSize >= DSK_HEADER && (memcmp (pData, "EXTENDED", 8) == 0 || memcmp (pData, "MV - CPC", 8) == 0))
	{
		return LoadDSK (pData, nSize);
	}
	if (nSize > SAD_HEADER && memcmp (pData, SAD_SIGNATURE, sizeof SAD_SIGNATURE - 1) == 0)
	{
		m_Format = FormatSAD;
		m_nSides = pData[18];
		m_nCyls = pData[19];
		m_nSectors = pData[20];
		m_nSizeCode = 0;
		while (m_nSizeCode < 4 && (2u << m_nSizeCode) != pData[21])
		{
			m_nSizeCode++;
		}
		if (   m_nSides < 1 || m_nSides > 2 || m_nCyls < 1 || m_nCyls > RAWFLOPPY_CYLS
		    || m_nSectors < 1 || m_nSectors > MAX_SECTORS || m_nSizeCode > 3
		    || nSize < SAD_HEADER + m_nSides * m_nCyls * m_nSectors * (128 << m_nSizeCode))
		{
			return NotADisk;
		}
	}
	else if (nSize == MGT_SIZE || nSize == DOS_SIZE)
	{
		m_Format = FormatMGT;
		m_nSides = 2;
		m_nCyls = 80;
		m_nSectors = nSize == MGT_SIZE ? 10 : 9;
		m_nSizeCode = 2;
	}
	else
	{
		return NotADisk;
	}
	return BuildRegular (pData) ? 0 : NoMemory;
}

boolean CRawFloppy::LoadBlank (void)
{
	u8 *pData = new u8[MGT_SIZE];
	if (pData == 0)
	{
		return FALSE;
	}
	memset (pData, 0, MGT_SIZE);
	boolean bOK = Load (pData, MGT_SIZE) == 0;
	delete [] pData;
	m_bModified = bOK;		// (se graba aunque no se escriba nada)
	return bOK;
}

boolean CRawFloppy::LoadCode (const u8 *pCode, unsigned nSize, const char *pName, boolean bRun)
{
	// cada sector lleva 510 bytes y la pista y el sector del siguiente; el
	// fichero empieza con 9 de cabecera, que también van en el directorio
	unsigned nTotal = nSize + 9;
	unsigned nCount = (nTotal + 509) / 510;
	if (nSize == 0 || nCount > CODE_SECTORS)
	{
		return FALSE;
	}
	u8 *pData = new u8[MGT_SIZE];
	if (pData == 0)
	{
		return FALSE;
	}
	memset (pData, 0, MGT_SIZE);

	const u8 Header[9] = {19, (u8) nSize, (u8) ((nSize >> 8) & 0x3F), 0x00, 0x80, 0xFF, 0xFF, (u8) (nSize >> 14), 0x01};
	pData[0] = Header[0];
	memset (pData + 1, ' ', 10);
	memcpy (pData + 1, pName, strlen (pName) < 10 ? strlen (pName) : 10);
	pData[11] = nCount >> 8;
	pData[12] = nCount & 0xFF;
	pData[13] = 4;
	pData[14] = 1;
	for (unsigned i = 0; i < nCount; i++)
	{
		pData[15 + i / 8] |= 1 << (i & 7);
	}
	pData[236] = Header[8];
	pData[238] = Header[4];
	pData[239] = Header[7];
	pData[240] = Header[1];
	pData[241] = Header[2];
	pData[242] = 0xFF;
	if (bRun)			// el DOS, al cargarlo, salta a él
	{
		pData[242] = 2;
		pData[243] = Header[3];
		pData[244] = Header[4];
	}

	for (unsigned i = 0; i < nCount; i++)
	{
		// primero una cara y después la otra (sus pistas, desde la 128); en
		// el .MGT van alternas
		unsigned nTrack = 4 + i / 10, nSector = i % 10;
		u8 *p = pData + ((nTrack % 80 * 2 + nTrack / 80) * 10 + nSector) * 512;
		for (unsigned j = 0; j < 510 && i * 510 + j < nTotal; j++)
		{
			unsigned n = i * 510 + j;
			p[j] = n < 9 ? Header[n] : pCode[n - 9];
		}
		if (i + 1 < nCount)
		{
			unsigned nNext = 4 + (i + 1) / 10;
			p[510] = nNext < 80 ? nNext : nNext - 80 + 128;
			p[511] = (i + 1) % 10 + 1;
		}
	}
	boolean bOK = Load (pData, MGT_SIZE) == 0;
	m_bProtected = bRun;
	delete [] pData;
	return bOK;
}

const char *CRawFloppy::LoadDSK (const u8 *pData, unsigned nSize)
{
	static const char *NotADisk = N_("El fichero no es un disquete del SAM válido");

	boolean bExtended = pData[0] == 'E';
	unsigned nCyls = pData[0x30], nSides = pData[0x31];
	if (nCyls == 0 || nCyls > RAWFLOPPY_CYLS || nSides < 1 || nSides > 2)
	{
		return NotADisk;
	}
	m_Format = FormatDSK;
	m_nCyls = nCyls;
	m_nSides = nSides;

	unsigned nOffset = DSK_HEADER;
	for (unsigned t = 0; t < nCyls * nSides; t++)
	{
		unsigned nTrackSize = bExtended ? pData[0x34 + t] * 256 : pData[0x32] | pData[0x33] << 8;
		if (nTrackSize == 0)
		{
			continue;		// sin formatear
		}
		if (nOffset + 256 > nSize)
		{
			break;			// (cortado: lo que haya)
		}
		const u8 *pTrack = pData + nOffset;
		unsigned nEnd = nOffset + nTrackSize < nSize ? nOffset + nTrackSize : nSize;
		if (memcmp (pTrack, "Track-Info", 10) != 0)
		{
			return NotADisk;
		}
		unsigned nCount = pTrack[0x15];
		if (nCount > DSK_MAX_SECTORS)
		{
			return NotADisk;
		}
		TSector Sectors[MAX_SECTORS];
		const u8 *Data[MAX_SECTORS];
		unsigned nData = nOffset + 256;
		for (unsigned i = 0; i < nCount; i++)
		{
			const u8 *p = pTrack + 0x18 + i * 8;
			TSector &S = Sectors[i];
			memset (&S, 0, sizeof S);
			memcpy (S.ID, p, 4);
			unsigned nReal = 128 << (p[3] & 7);
			unsigned nStored = bExtended ? p[6] | p[7] << 8 : 128 << (pTrack[0x14] & 7);
			S.bDataError = (p[5] & 0x20) != 0;
			S.bIDError = (p[4] & 0x20) != 0 && !S.bDataError;
			S.bDeleted = (p[5] & 0x40) != 0;
			S.bNoData = (p[5] & 0x01) != 0 || nStored == 0;
			S.nSize = nStored < nReal ? nStored : nReal;	// (de varias copias, la primera)
			Data[i] = pData + nData;
			if (!S.bNoData && nData + S.nSize > nEnd)
			{
				return NotADisk;
			}
			nData += nStored;
		}
		if (!BuildTrack (t / nSides, t % nSides, Sectors, Data, nCount))
		{
			return N_("No hay memoria para el disco");
		}
		nOffset += nTrackSize;
	}
	return 0;
}

////////////////////////////////////////////////////////////////////////////////
// De la pista a los sectores, para grabar el fichero

void CRawFloppy::CopyOut (unsigned nCyl, unsigned nSide, unsigned nPos, u8 *pTo, unsigned nCount) const
{
	const TTrack &T = Track (nCyl, nSide);
	for (unsigned i = 0; i < nCount; i++)
	{
		pTo[i] = T.pData[(nPos + i) % T.nLength];
	}
}

unsigned CRawFloppy::FindSectors (unsigned nCyl, unsigned nSide, TSector *pSectors, unsigned nMax) const
{
	unsigned nLength = GetLength (nCyl, nSide);
	if (nLength == 0)
	{
		return 0;
	}
	const u8 *pData = Track (nCyl, nSide).pData;
	unsigned nFound = 0, nMarks = 0;
	// (tres más: una marca puede empezar al final y seguir al principio)
	for (unsigned i = 0; i < nLength + 3 && nFound < nMax; i++)
	{
		boolean bMark;
		u8 nByte = ReadByte (nCyl, nSide, i % nLength, &bMark);
		if (bMark && nByte == 0xA1)
		{
			nMarks++;
			continue;
		}
		boolean bID = nMarks >= 3 && nByte == 0xFE;
		nMarks = 0;
		if (!bID)
		{
			continue;
		}

		TSector &S = pSectors[nFound];
		memset (&S, 0, sizeof S);
		u16 nCRC = 0xFFFF;
		nCRC = CRC (CRC (CRC (CRC (nCRC, 0xA1), 0xA1), 0xA1), 0xFE);
		for (unsigned j = 0; j < 6; j++)
		{
			u8 b = pData[(i + 1 + j) % nLength];
			nCRC = CRC (nCRC, b);
			if (j < 4)
			{
				S.ID[j] = b;
			}
		}
		S.bIDError = nCRC != 0;
		S.bNoData = TRUE;
		unsigned nDataMarks = 0;
		for (unsigned j = 7; j < 7 + 43 + 4; j++)
		{
			nByte = ReadByte (nCyl, nSide, (i + j) % nLength, &bMark);
			if (bMark && nByte == 0xA1)
			{
				nDataMarks++;
				continue;
			}
			if (nDataMarks >= 3)
			{
				if ((nByte & 0xFC) != 0xF8)
				{
					break;
				}
				S.bNoData = FALSE;
				S.bDeleted = nByte < 0xFA;
				S.nPos = (i + j + 1) % nLength;
				S.nSize = 128 << (S.ID[3] & 7);
				if (S.nSize > nLength)
				{
					S.nSize = nLength;
				}
				nCRC = CRC (CRC (CRC (CRC (0xFFFF, 0xA1), 0xA1), 0xA1), nByte);
				for (unsigned k = 0; k < S.nSize + 2; k++)
				{
					nCRC = CRC (nCRC, pData[(S.nPos + k) % nLength]);
				}
				S.bDataError = nCRC != 0;
				break;
			}
			nDataMarks = 0;
		}
		nFound++;
	}
	return nFound;
}

unsigned CRawFloppy::SaveRegular (u8 *pBuffer, unsigned nSize) const
{
	unsigned nTotal = (m_Format == FormatSAD ? SAD_HEADER : 0) + m_nCyls * m_nSides * m_nSectors * (128 << m_nSizeCode);
	if (nTotal > nSize)
	{
		return 0;
	}
	if (m_Format == FormatSAD)
	{
		memcpy (pBuffer, SAD_SIGNATURE, 18);
		pBuffer[18] = m_nSides;
		pBuffer[19] = m_nCyls;
		pBuffer[20] = m_nSectors;
		pBuffer[21] = 2 << m_nSizeCode;
	}
	for (unsigned nCyl = 0; nCyl < RAWFLOPPY_CYLS; nCyl++)
	{
		for (unsigned nSide = 0; nSide < 2; nSide++)
		{
			TSector Sectors[MAX_SECTORS + 1];
			unsigned nCount = FindSectors (nCyl, nSide, Sectors, MAX_SECTORS + 1);
			if (nCyl >= m_nCyls || nSide >= m_nSides)
			{
				if (nCount != 0)
				{
					return 0;	// (se ha formateado de más)
				}
				continue;
			}
			if (nCount != m_nSectors)
			{
				return 0;
			}
			u32 nSeen = 0;
			for (unsigned i = 0; i < nCount; i++)
			{
				const TSector &S = Sectors[i];
				if (   S.ID[0] != nCyl || S.ID[1] != nSide || S.ID[3] != m_nSizeCode
				    || S.ID[2] < 1 || S.ID[2] > m_nSectors || (nSeen & (1u << (S.ID[2] - 1)))
				    || S.bIDError || S.bNoData || S.bDataError || S.bDeleted)
				{
					return 0;
				}
				nSeen |= 1u << (S.ID[2] - 1);
				CopyOut (nCyl, nSide, S.nPos,
					 pBuffer + RegularOffset (nCyl, nSide) + (S.ID[2] - 1) * S.nSize, S.nSize);
			}
		}
	}
	return nTotal;
}

unsigned CRawFloppy::SaveDSK (u8 *pBuffer, unsigned nSize) const
{
	unsigned nCyls = 0, nSides = 1;
	for (unsigned t = 0; t < RAWFLOPPY_CYLS * 2; t++)
	{
		if (m_Track[t].nLength != 0)
		{
			nCyls = t / 2 + 1;
			if (t & 1)
			{
				nSides = 2;
			}
		}
	}
	if (nSize < DSK_HEADER)
	{
		return 0;
	}
	memset (pBuffer, 0, DSK_HEADER);
	memcpy (pBuffer, "EXTENDED CPC DSK File\r\nDisk-Info\r\n", 34);
	memcpy (pBuffer + 0x22, "ZXMetalCircle", 13);
	pBuffer[0x30] = nCyls;
	pBuffer[0x31] = nSides;

	unsigned nOffset = DSK_HEADER;
	for (unsigned t = 0; t < nCyls * nSides; t++)
	{
		unsigned nCyl = t / nSides, nSide = t % nSides;
		if (GetLength (nCyl, nSide) == 0)
		{
			continue;
		}
		TSector Sectors[DSK_MAX_SECTORS];
		unsigned nCount = FindSectors (nCyl, nSide, Sectors, DSK_MAX_SECTORS);
		unsigned nTrackSize = 256;
		for (unsigned i = 0; i < nCount; i++)
		{
			nTrackSize += Sectors[i].bNoData ? 0 : Sectors[i].nSize;
		}
		nTrackSize = (nTrackSize + 255) & ~255u;
		if (nOffset + nTrackSize > nSize || nTrackSize > 0xFF00)
		{
			return 0;
		}
		u8 *pTrack = pBuffer + nOffset;
		memset (pTrack, 0, nTrackSize);
		memcpy (pTrack, "Track-Info\r\n", 12);
		pTrack[0x10] = nCyl;
		pTrack[0x11] = nSide;
		pTrack[0x12] = 1;			// 250 kbit/s
		pTrack[0x13] = 2;			// MFM
		pTrack[0x14] = nCount > 0 ? Sectors[0].ID[3] : 2;
		pTrack[0x15] = nCount;
		pTrack[0x16] = GAP3;
		u8 *pTo = pTrack + 256;
		for (unsigned i = 0; i < nCount; i++)
		{
			const TSector &S = Sectors[i];
			u8 *p = pTrack + 0x18 + i * 8;
			unsigned nStored = S.bNoData ? 0 : S.nSize;
			memcpy (p, S.ID, 4);
			p[4] = S.bIDError || S.bDataError ? 0x20 : S.bNoData ? 0x01 : 0x00;
			p[5] = (S.bDataError ? 0x20 : 0) | (S.bDeleted ? 0x40 : 0) | (S.bNoData ? 0x01 : 0);
			p[6] = nStored & 0xFF;
			p[7] = nStored >> 8;
			CopyOut (nCyl, nSide, S.nPos, pTo, nStored);
			pTo += nStored;
		}
		pBuffer[0x34 + t] = nTrackSize >> 8;
		nOffset += nTrackSize;
	}
	return nOffset;
}

unsigned CRawFloppy::Save (u8 *pBuffer, unsigned nSize, const char **ppExt) const
{
	*ppExt = "";
	if (m_Format != FormatDSK)
	{
		unsigned nSaved = SaveRegular (pBuffer, nSize);
		if (nSaved != 0)
		{
			return nSaved;
		}
		*ppExt = ".dsk";
	}
	return SaveDSK (pBuffer, nSize);
}
