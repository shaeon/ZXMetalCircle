//
// zipfile.cpp - Lector de ficheros ZIP (solo lectura)
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "zipfile.h"
#include "inflate.h"
#include <circle/util.h>

#define SIG_LOCAL	0x04034B50
#define SIG_CENTRAL	0x02014B50
#define SIG_END		0x06054B50

static u16 Get16 (const u8 *p)	{ return p[0] | (p[1] << 8); }
static u32 Get32 (const u8 *p)	{ return p[0] | (p[1] << 8) | (p[2] << 16) | ((u32) p[3] << 24); }

// ¿Caben nLen bytes desde nPos? Restando: con posiciones enormes (un zip
// dañado), la suma daría la vuelta
static boolean Fits (u32 nPos, u32 nLen, u32 nSize)
	{ return nPos <= nSize && nLen <= nSize - nPos; }

CZipFile::CZipFile (unsigned nMaxEntries)
:	m_pData (0),
	m_nSize (0),
	m_nEntries (0)
{
	m_nMaxEntries = nMaxEntries;
	m_Entry = new TEntry[nMaxEntries];
}

CZipFile::~CZipFile (void)
{
	delete [] m_Entry;
}

boolean CZipFile::Open (const u8 *pData, unsigned nSize)
{
	m_pData = pData;
	m_nSize = nSize;
	m_nEntries = 0;

	if (pData == 0 || nSize < 22)
	{
		return FALSE;
	}

	// fin del directorio central: al final, tras un comentario de hasta 64K
	int nEnd = -1;
	unsigned nLowest = nSize > 22 + 0xFFFF ? nSize - 22 - 0xFFFF : 0;
	for (unsigned i = nSize - 22; ; i--)
	{
		if (Get32 (pData + i) == SIG_END)
		{
			nEnd = (int) i;
			break;
		}
		if (i == nLowest)
		{
			break;
		}
	}
	if (nEnd < 0)
	{
		return FALSE;
	}

	unsigned nCount = Get16 (pData + nEnd + 10);
	u32 nDirSize = Get32 (pData + nEnd + 12);
	u32 nDirOffset = Get32 (pData + nEnd + 16);
	if (nDirOffset > nSize || nDirSize > nSize - nDirOffset)
	{
		return FALSE;
	}

	unsigned nPos = nDirOffset;
	for (unsigned n = 0; n < nCount && m_nEntries < m_nMaxEntries; n++)
	{
		if (!Fits (nPos, 46, nSize) || Get32 (pData + nPos) != SIG_CENTRAL)
		{
			break;
		}

		unsigned nNameLen = Get16 (pData + nPos + 28);
		unsigned nExtraLen = Get16 (pData + nPos + 30);
		unsigned nCommentLen = Get16 (pData + nPos + 32);
		if (!Fits (nPos, 46 + nNameLen, nSize))
		{
			break;
		}

		TEntry &E = m_Entry[m_nEntries];
		E.nFlags = Get16 (pData + nPos + 8);
		E.nMethod = Get16 (pData + nPos + 10);
		E.nCRC = Get32 (pData + nPos + 16);
		E.nCompressed = Get32 (pData + nPos + 20);
		E.nSize = Get32 (pData + nPos + 24);
		E.nLocalOffset = Get32 (pData + nPos + 42);

		NameToUTF8 (pData + nPos + 46, nNameLen, (E.nFlags & 0x800) != 0, E.Name, sizeof E.Name);

		m_nEntries++;
		nPos += 46 + nNameLen + nExtraLen + nCommentLen;
	}

	return m_nEntries > 0;
}

// La segunda mitad de la página de códigos 437 (la de los nombres de los ZIP
// sin el bit 11, «el nombre va en UTF-8»)
static const u16 CP437High[128] =
{
	0x00C7, 0x00FC, 0x00E9, 0x00E2, 0x00E4, 0x00E0, 0x00E5, 0x00E7,
	0x00EA, 0x00EB, 0x00E8, 0x00EF, 0x00EE, 0x00EC, 0x00C4, 0x00C5,
	0x00C9, 0x00E6, 0x00C6, 0x00F4, 0x00F6, 0x00F2, 0x00FB, 0x00F9,
	0x00FF, 0x00D6, 0x00DC, 0x00A2, 0x00A3, 0x00A5, 0x20A7, 0x0192,
	0x00E1, 0x00ED, 0x00F3, 0x00FA, 0x00F1, 0x00D1, 0x00AA, 0x00BA,
	0x00BF, 0x2310, 0x00AC, 0x00BD, 0x00BC, 0x00A1, 0x00AB, 0x00BB,
	0x2591, 0x2592, 0x2593, 0x2502, 0x2524, 0x2561, 0x2562, 0x2556,
	0x2555, 0x2563, 0x2551, 0x2557, 0x255D, 0x255C, 0x255B, 0x2510,
	0x2514, 0x2534, 0x252C, 0x251C, 0x2500, 0x253C, 0x255E, 0x255F,
	0x255A, 0x2554, 0x2569, 0x2566, 0x2560, 0x2550, 0x256C, 0x2567,
	0x2568, 0x2564, 0x2565, 0x2559, 0x2558, 0x2552, 0x2553, 0x256B,
	0x256A, 0x2518, 0x250C, 0x2588, 0x2584, 0x258C, 0x2590, 0x2580,
	0x03B1, 0x00DF, 0x0393, 0x03C0, 0x03A3, 0x03C3, 0x00B5, 0x03C4,
	0x03A6, 0x0398, 0x03A9, 0x03B4, 0x221E, 0x03C6, 0x03B5, 0x2229,
	0x2261, 0x00B1, 0x2265, 0x2264, 0x2320, 0x2321, 0x00F7, 0x2248,
	0x00B0, 0x2219, 0x00B7, 0x221A, 0x207F, 0x00B2, 0x25A0, 0x00A0,
};

// El nombre de una entrada, en UTF-8 como los de la SD: con el bit 11 ya lo
// es (lo que no sea UTF-8 válido, '?'); si no, va en la página 437. Sin
// cortar una letra por la mitad si no cabe.
void CZipFile::NameToUTF8 (const u8 *pName, unsigned nLen, boolean bUTF8, char *pOut, unsigned nSize)
{
	unsigned n = 0;
	for (unsigned i = 0; i < nLen; )
	{
		char Buf[4];
		unsigned nOut = 0;
		u8 c = pName[i];
		if (c < 0x80)
		{
			Buf[nOut++] = (char) c;
			i++;
		}
		else if (bUTF8)
		{
			unsigned nSeq = (c & 0xE0) == 0xC0 && c >= 0xC2 ? 2 : (c & 0xF0) == 0xE0 ? 3
				      : (c & 0xF8) == 0xF0 && c <= 0xF4 ? 4 : 0;
			for (unsigned k = 1; k < nSeq; k++)
			{
				if (i + k >= nLen || (pName[i + k] & 0xC0) != 0x80)
				{
					nSeq = 0;
					break;
				}
			}
			if (nSeq == 0)
			{
				Buf[nOut++] = '?';
				i++;
			}
			else
			{
				for (unsigned k = 0; k < nSeq; k++)
				{
					Buf[nOut++] = (char) pName[i++];
				}
			}
		}
		else
		{
			unsigned u = CP437High[c - 0x80];
			if (u < 0x800)
			{
				Buf[nOut++] = (char) (0xC0 | (u >> 6));
			}
			else
			{
				Buf[nOut++] = (char) (0xE0 | (u >> 12));
				Buf[nOut++] = (char) (0x80 | ((u >> 6) & 0x3F));
			}
			Buf[nOut++] = (char) (0x80 | (u & 0x3F));
			i++;
		}
		if (n + nOut >= nSize)
		{
			break;
		}
		memcpy (pOut + n, Buf, nOut);
		n += nOut;
	}
	pOut[n] = '\0';
}

const char *CZipFile::GetName (unsigned nEntry) const
{
	return nEntry < m_nEntries ? m_Entry[nEntry].Name : "";
}

const char *CZipFile::GetBaseName (unsigned nEntry) const
{
	const char *pName = GetName (nEntry);
	const char *pBase = pName;
	for (const char *p = pName; *p != '\0'; p++)
	{
		if ((*p == '/' || *p == '\\') && p[1] != '\0')
		{
			pBase = p + 1;
		}
	}
	return pBase;
}

unsigned CZipFile::GetSize (unsigned nEntry) const
{
	return nEntry < m_nEntries ? m_Entry[nEntry].nSize : 0;
}

u32 CZipFile::GetCRC (unsigned nEntry) const
{
	return nEntry < m_nEntries ? m_Entry[nEntry].nCRC : 0;
}

boolean CZipFile::IsDirectory (unsigned nEntry) const
{
	const char *pName = GetName (nEntry);
	unsigned nLen = strlen (pName);
	return nLen == 0 || pName[nLen - 1] == '/' || pName[nLen - 1] == '\\';
}

int CZipFile::Extract (unsigned nEntry, u8 *pDest, unsigned nDestSize) const
{
	if (nEntry >= m_nEntries || pDest == 0)
	{
		return -1;
	}

	const TEntry &E = m_Entry[nEntry];
	if ((E.nFlags & 0x01) || E.nSize > nDestSize)		// cifrado, o no cabe
	{
		return -1;
	}

	unsigned nLocal = E.nLocalOffset;
	if (!Fits (nLocal, 30, m_nSize) || Get32 (m_pData + nLocal) != SIG_LOCAL)
	{
		return -1;
	}
	unsigned nStart = nLocal + 30 + Get16 (m_pData + nLocal + 26) + Get16 (m_pData + nLocal + 28);
	if (!Fits (nStart, E.nCompressed, m_nSize))
	{
		return -1;
	}

	int nLength;
	if (E.nMethod == 0)
	{
		if (E.nCompressed != E.nSize)
		{
			return -1;
		}
		memcpy (pDest, m_pData + nStart, E.nSize);
		nLength = (int) E.nSize;
	}
	else if (E.nMethod == 8)
	{
		nLength = RawInflate (m_pData + nStart, E.nCompressed, pDest, nDestSize);
	}
	else
	{
		return -1;					// método no admitido
	}

	if (nLength != (int) E.nSize || CRC32 (pDest, E.nSize) != E.nCRC)
	{
		return -1;
	}

	return nLength;
}

u32 CZipFile::CRC32 (const u8 *pData, unsigned nLength)
{
	static u32 Table[256];
	static boolean bTable = FALSE;
	if (!bTable)
	{
		for (u32 i = 0; i < 256; i++)
		{
			u32 c = i;
			for (unsigned k = 0; k < 8; k++)
			{
				c = (c & 1) ? 0xEDB88320 ^ (c >> 1) : c >> 1;
			}
			Table[i] = c;
		}
		bTable = TRUE;
	}

	u32 nCRC = 0xFFFFFFFF;
	for (unsigned i = 0; i < nLength; i++)
	{
		nCRC = Table[(nCRC ^ pData[i]) & 0xFF] ^ (nCRC >> 8);
	}
	return nCRC ^ 0xFFFFFFFF;
}
