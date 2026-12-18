//
// logring.cpp - Lo último del registro, para la página web (ver logring.h)
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "logring.h"
#include <string.h>

CLogRing::CLogRing (void)
:	m_nEnd (0)
{
}

void CLogRing::Append (const char *pData, unsigned nLength)
{
	if (nLength > LOGRING_SIZE)
	{
		pData += nLength - LOGRING_SIZE;	// (solo cabe lo último)
		m_nEnd += nLength - LOGRING_SIZE;
		nLength = LOGRING_SIZE;
	}
	unsigned nPos = (unsigned) (m_nEnd % LOGRING_SIZE);
	unsigned nFirst = LOGRING_SIZE - nPos < nLength ? LOGRING_SIZE - nPos : nLength;
	memcpy (m_Data + nPos, pData, nFirst);
	memcpy (m_Data, pData + nFirst, nLength - nFirst);
	m_nEnd += nLength;
}

uint64_t CLogRing::GetStart (void) const
{
	return m_nEnd > LOGRING_SIZE ? m_nEnd - LOGRING_SIZE : 0;
}

unsigned CLogRing::Read (uint64_t nFrom, char *pBuffer, unsigned nSize, uint64_t *pNext, bool *pLost) const
{
	uint64_t nStart = GetStart ();
	*pLost = nFrom < nStart;
	if (nFrom < nStart || nFrom > m_nEnd)
	{
		nFrom = nFrom > m_nEnd ? m_nEnd : nStart;	// (más allá: otro arranque)
	}
	uint64_t nCount = m_nEnd - nFrom;
	if (nCount > nSize)
	{
		nCount = nSize;
	}
	unsigned nPos = (unsigned) (nFrom % LOGRING_SIZE);
	unsigned nFirst = LOGRING_SIZE - nPos < nCount ? LOGRING_SIZE - nPos : (unsigned) nCount;
	memcpy (pBuffer, m_Data + nPos, nFirst);
	memcpy (pBuffer + nFirst, m_Data, (unsigned) nCount - nFirst);

	// si no cabía todo, hasta el último final de línea (lo demás, la próxima vez)
	unsigned n = (unsigned) nCount;
	if (nFrom + nCount < m_nEnd)
	{
		while (n > 0 && pBuffer[n - 1] != '\n')
		{
			n--;
		}
		if (n == 0)
		{
			n = (unsigned) nCount;		// (una línea más larga que todo)
		}
	}
	*pNext = nFrom + n;
	return n;
}

CLogRing *LogRing (void)
{
	static CLogRing s_Ring;
	return &s_Ring;
}
