//
// timexdock.cpp - Cartuchos .DCK del TC2068/TS2068 (ver timexdock.h)
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "timexdock.h"
#include "i18n.h"
#include <string.h>

CTimexDock::CTimexDock (void)
:	m_bInserted (FALSE)
{
	memset (m_Type, 0, sizeof m_Type);
	memset (m_pChunk, 0, sizeof m_pChunk);
	memset (m_pOriginal, 0, sizeof m_pOriginal);
}

CTimexDock::~CTimexDock (void)
{
	Free ();
}

void CTimexDock::Free (void)
{
	for (unsigned b = 0; b < DockBankCount; b++)
	{
		for (unsigned c = 0; c < 8; c++)
		{
			delete [] m_pChunk[b][c];
			delete [] m_pOriginal[b][c];
			m_pChunk[b][c] = 0;
			m_pOriginal[b][c] = 0;
			m_Type[b][c] = DockChunkNone;
		}
	}
	m_bInserted = FALSE;
}

void CTimexDock::Eject (void)
{
	Free ();
}

const char *CTimexDock::Load (const u8 *pData, unsigned nSize)
{
	// primero se comprueba todo, sin tocar lo que hay puesto
	unsigned nPos = 0;
	boolean bSeen[DockBankCount] = {FALSE, FALSE, FALSE};
	while (nPos < nSize)
	{
		if (nPos + 9 > nSize)
		{
			return N_("Cartucho .DCK incompleto");
		}
		unsigned nBank;
		switch (pData[nPos])
		{
		case 0:		nBank = DockBankDock;	break;
		case 254:	nBank = DockBankEXROM;	break;
		case 255:	nBank = DockBankHome;	break;
		default:	return N_("Cartucho .DCK con bancos que no son del TC2068");
		}
		if (bSeen[nBank])
		{
			return N_("Cartucho .DCK no válido");	// el mismo banco dos veces
		}
		bSeen[nBank] = TRUE;
		unsigned nChunks = 0;
		for (unsigned c = 0; c < 8; c++)
		{
			u8 nType = pData[nPos + 1 + c];
			if (nType > DockChunkRAM)
			{
				return N_("Cartucho .DCK no válido");
			}
			nChunks += nType == DockChunkROM || nType == DockChunkRAM;
		}
		nPos += 9 + nChunks * DOCK_CHUNK_SIZE;
		if (nPos > nSize)
		{
			return N_("Cartucho .DCK incompleto");
		}
	}
	if (nSize == 0)
	{
		return N_("Cartucho .DCK no válido");
	}

	// ahora se pone
	Free ();
	nPos = 0;
	while (nPos < nSize)
	{
		unsigned nBank = pData[nPos] == 0 ? DockBankDock : (pData[nPos] == 254 ? DockBankEXROM : DockBankHome);
		const u8 *pTypes = &pData[nPos + 1];
		nPos += 9;
		for (unsigned c = 0; c < 8; c++)
		{
			u8 nType = pTypes[c];
			m_Type[nBank][c] = nType;
			if (nType == DockChunkNone)
			{
				continue;
			}
			m_pChunk[nBank][c] = new u8[DOCK_CHUNK_SIZE];
			if (nType == DockChunkRAMEmpty)
			{
				memset (m_pChunk[nBank][c], 0, DOCK_CHUNK_SIZE);
			}
			else
			{
				memcpy (m_pChunk[nBank][c], &pData[nPos], DOCK_CHUNK_SIZE);
				nPos += DOCK_CHUNK_SIZE;
			}
			if (nType != DockChunkROM)
			{
				m_pOriginal[nBank][c] = new u8[DOCK_CHUNK_SIZE];
				memcpy (m_pOriginal[nBank][c], m_pChunk[nBank][c], DOCK_CHUNK_SIZE);
			}
		}
	}
	m_bInserted = TRUE;

	return 0;
}

void CTimexDock::SetChunk (unsigned nBank, unsigned nChunk, const u8 *pData, boolean bRAM)
{
	if (nBank >= DockBankCount || nChunk >= 8)
	{
		return;
	}
	delete [] m_pChunk[nBank][nChunk];
	delete [] m_pOriginal[nBank][nChunk];
	m_pOriginal[nBank][nChunk] = 0;
	m_pChunk[nBank][nChunk] = new u8[DOCK_CHUNK_SIZE];
	memcpy (m_pChunk[nBank][nChunk], pData, DOCK_CHUNK_SIZE);
	m_Type[nBank][nChunk] = bRAM ? DockChunkRAM : DockChunkROM;
	if (bRAM)
	{
		// (al hacer reset vuelve a como estaba al grabar el snapshot)
		m_pOriginal[nBank][nChunk] = new u8[DOCK_CHUNK_SIZE];
		memcpy (m_pOriginal[nBank][nChunk], pData, DOCK_CHUNK_SIZE);
	}
	m_bInserted = TRUE;
}

void CTimexDock::Restore (void)
{
	for (unsigned b = 0; b < DockBankCount; b++)
	{
		for (unsigned c = 0; c < 8; c++)
		{
			if (m_pOriginal[b][c] != 0)
			{
				memcpy (m_pChunk[b][c], m_pOriginal[b][c], DOCK_CHUNK_SIZE);
			}
		}
	}
}
