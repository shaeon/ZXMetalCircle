//
// zxprinter.cpp - La impresora ZX Printer de Sinclair (ver zxprinter.h)
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "zxprinter.h"
#include <string.h>

#define ZXP_IDLE_MAX	(400 * 64170)	// (papel en blanco de una vez, como mucho: 400 cuadros)

// Los caracteres del ZX81 en el texto (UTF-8): los gráficos, con los
// cuadrantes de Unicode; los inversos, como los normales salvo los gráficos
static const char *const s_CharsNormal[64] =
{
	" ", "\xE2\x96\x98", "\xE2\x96\x9D", "\xE2\x96\x80", "\xE2\x96\x96", "\xE2\x96\x8C", "\xE2\x96\x9E", "\xE2\x96\x9B",
	"\xE2\x96\x92", "\xE2\x96\x92", "\xE2\x96\x92", "\"", "\xC2\xA3", "$", ":", "?",
	"(", ")", ">", "<", "=", "+", "-", "*", "/", ";", ",", ".",
	"0", "1", "2", "3", "4", "5", "6", "7", "8", "9",
	"A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M",
	"N", "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z"
};

static const char *const s_GraphicsInverse[11] =	// █ ▟ ▙ ▄ ▜ ▐ ▚ ▗ ▒ ▒ ▒
{
	"\xE2\x96\x88", "\xE2\x96\x9F", "\xE2\x96\x99", "\xE2\x96\x84", "\xE2\x96\x9C", "\xE2\x96\x90", "\xE2\x96\x9A",
	"\xE2\x96\x97", "\xE2\x96\x92", "\xE2\x96\x92", "\xE2\x96\x92"
};

CZXPrinter::CZXPrinter (void)
:	m_nCyclesPerPixel (409),
	m_nSpeed (0),
	m_nNewSpeed (0),
	m_nStart (0),
	m_nPixel (-1),
	m_bStylus (FALSE),
	m_nLineOfChar (0),
	m_pFont (0),
	m_nRows (0),
	m_nTextLen (0)
{
	memset (m_Line, 0, sizeof m_Line);
	m_Text[0] = '\0';
}

void CZXPrinter::SetClock (unsigned nClockFreq)
{
	// 440 t-states por punto a 3,5 MHz (Fuse): el mismo tiempo con otro reloj
	m_nCyclesPerPixel = (int) ((u64) 440 * nClockFreq / 3500000);
}

// Dónde va el estilete (picozx81 no la tiene; esto es printer_zxp_read de
// Fuse): el punto de la línea (de -64 a 319; 256 y más, fuera del papel)
void CZXPrinter::Write (u8 nValue, u64 nNow)
{
	if (m_nSpeed == 0)			// parado: arranca (bit 2 a 0)
	{
		if (!(nValue & 4))
		{
			m_nSpeed = (nValue & 2) ? 1 : 2;
			m_nStart = nNow;
			m_bStylus = (nValue & 0x80) != 0;
			m_nPixel = -1;
			m_nLineOfChar = 0;
		}
		return;
	}

	if (nNow - m_nStart > ZXP_IDLE_MAX)
	{
		m_nStart = nNow - ZXP_IDLE_MAX;
	}
	int nCPP = m_nCyclesPerPixel / m_nSpeed;
	int x = (int) ((nNow - m_nStart) / nCPP) - 64;
	for (int i = m_nPixel; i < x && i < ZXP_WIDTH; i++)
	{
		if (i >= 0)
		{
			m_Line[i] = m_bStylus;
		}
	}
	if (x >= ZXP_WIDTH && m_nPixel < ZXP_WIDTH)
	{
		OutputLine ();
	}

	while (x >= 320)			// a la línea siguiente
	{
		m_nStart += (u64) nCPP * 384;
		x -= 384;
		if (m_nNewSpeed != 0)
		{
			m_nSpeed = m_nNewSpeed;
			m_nNewSpeed = 0;
			x = (x + 64) * nCPP;
			nCPP = m_nCyclesPerPixel / m_nSpeed;
			x = x / nCPP - 64;
		}
		for (int i = 0; i < x && i < ZXP_WIDTH; i++)
		{
			m_Line[i] = m_bStylus;
		}
		if (x >= ZXP_WIDTH)
		{
			OutputLine ();
		}
	}
	if (x < 0)
	{
		x = -1;
	}

	if (nValue & 4)				// se para: acaba la línea
	{
		if (x >= 0 && x < ZXP_WIDTH)
		{
			for (int i = x; i < ZXP_WIDTH; i++)
			{
				m_Line[i] = m_bStylus;
			}
			OutputLine ();
		}
		m_nSpeed = 0;
		m_bStylus = FALSE;
		m_nLineOfChar = 0;		// (el fin de una línea de texto o de COPY)
	}
	else
	{
		m_nPixel = x;
		m_bStylus = (nValue & 0x80) != 0;
		int nSpeed = (nValue & 2) ? 1 : 2;
		if (x < 0)
		{
			m_nSpeed = nSpeed;
		}
		else
		{
			m_nNewSpeed = nSpeed != m_nSpeed ? nSpeed : 0;
		}
	}
}

u8 CZXPrinter::Read (u64 nNow) const
{
	if (m_nSpeed == 0)
	{
		return 0x3E;			// está (bit 6 a 0), parada
	}

	u64 nCycles = nNow - m_nStart;
	if (nCycles > ZXP_IDLE_MAX)
	{
		nCycles = ZXP_IDLE_MAX;
	}
	int nCPP = m_nCyclesPerPixel / m_nSpeed;
	int x = (int) (nCycles / nCPP) - 64;
	int nPixel = m_nPixel;
	int nSpeed = m_nNewSpeed;
	while (x > 320)				// en otra línea
	{
		nPixel = -1;
		x -= 384;
		if (nSpeed != 0)
		{
			x = (x + 64) * nCPP;
			nCPP = m_nCyclesPerPixel / nSpeed;
			x = x / nCPP - 64;
			nSpeed = 0;
		}
	}

	u8 nValue = ((x > -10 && x < 0) || m_bStylus) ? 0xBE : 0x3E;
	if (x > nPixel)
	{
		nValue |= 1;			// la rueda: un punto más
	}
	return nValue;
}

void CZXPrinter::Stop (u64 nNow)
{
	Write (4, nNow);
	m_nLineOfChar = 0;
}

void CZXPrinter::OutputLine (void)
{
	if (m_nRows < ZXP_MAX_ROWS)
	{
		u8 *pRow = m_Paper[m_nRows++];
		for (unsigned i = 0; i < ZXP_ROW_BYTES; i++)
		{
			u8 nByte = 0;
			for (unsigned j = 0; j < 8; j++)
			{
				nByte = (nByte << 1) | (m_Line[i * 8 + j] ? 1 : 0);
			}
			pRow[i] = nByte;
		}
	}

	if (++m_nLineOfChar >= 8)
	{
		OutputText ();
		m_nLineOfChar = 0;
	}
}

// Las 8 últimas líneas de puntos, carácter a carácter: el de la ROM (o su
// inverso) que sea igual; si no hay, un espacio (como Fuse)
void CZXPrinter::OutputText (void)
{
	if (m_pFont == 0 || m_nRows < 8 || m_nTextLen + 32 * 3 + 2 >= ZXP_TEXT_MAX)
	{
		return;
	}

	unsigned nLastChar = m_nTextLen;	// (sin los espacios del final)
	for (unsigned nCol = 0; nCol < ZXP_ROW_BYTES; nCol++)
	{
		const char *pChar = " ";
		for (unsigned c = 0; c < 128; c++)
		{
			u8 nInvert = c >= 64 ? 0xFF : 0;
			const u8 *pPattern = m_pFont + (c & 63) * 8;
			unsigned y;
			for (y = 0; y < 8; y++)
			{
				if (m_Paper[m_nRows - 8 + y][nCol] != (pPattern[y] ^ nInvert))
				{
					break;
				}
			}
			if (y == 8)
			{
				pChar = c >= 64 && (c & 63) <= 10 ? s_GraphicsInverse[c & 63] : s_CharsNormal[c & 63];
				break;
			}
		}
		unsigned nLen = strlen (pChar);
		memcpy (m_Text + m_nTextLen, pChar, nLen);
		m_nTextLen += nLen;
		if (strcmp (pChar, " ") != 0)
		{
			nLastChar = m_nTextLen;
		}
	}
	m_nTextLen = nLastChar;
	m_Text[m_nTextLen++] = '\n';
	m_Text[m_nTextLen] = '\0';
}

boolean CZXPrinter::HasText (void) const
{
	for (unsigned i = 0; i < m_nTextLen; i++)
	{
		if (m_Text[i] != ' ' && m_Text[i] != '\n')
		{
			return TRUE;
		}
	}
	return FALSE;
}

void CZXPrinter::Tear (void)
{
	m_nRows = 0;
	m_nTextLen = 0;
	m_Text[0] = '\0';
	m_nLineOfChar = 0;
}

////////////////////////////////////////////////////////////////////////////////
// PNG en blanco y negro, de 1 bit, con los datos sin comprimir (bloques
// «stored» de deflate): no hace falta zlib

static u32 s_CRCTable[256];

static void MakeCRCTable (void)
{
	for (u32 n = 0; n < 256; n++)
	{
		u32 c = n;
		for (unsigned k = 0; k < 8; k++)
		{
			c = (c & 1) ? 0xEDB88320U ^ (c >> 1) : c >> 1;
		}
		s_CRCTable[n] = c;
	}
}

static u32 CRC32 (const u8 *p, unsigned nLen)
{
	if (s_CRCTable[1] == 0)
	{
		MakeCRCTable ();
	}
	u32 c = 0xFFFFFFFFU;
	for (unsigned i = 0; i < nLen; i++)
	{
		c = s_CRCTable[(c ^ p[i]) & 0xFF] ^ (c >> 8);
	}
	return c ^ 0xFFFFFFFFU;
}

static void Put32 (u8 *p, u32 n)
{
	p[0] = n >> 24;
	p[1] = n >> 16;
	p[2] = n >> 8;
	p[3] = n;
}

unsigned CZXPrinter::MakePNG (u8 *pBuffer, unsigned nBufferSize) const
{
	if (m_nRows == 0)
	{
		return 0;
	}

	const unsigned nRaw = m_nRows * (1 + ZXP_ROW_BYTES);		// (filtro 0 y la línea)
	const unsigned nBlocks = (nRaw + 65534) / 65535;
	const unsigned nIDAT = 2 + nBlocks * 5 + nRaw + 4;
	const unsigned nTotal = 8 + (12 + 13) + (12 + nIDAT) + 12;
	if (nTotal > nBufferSize)
	{
		return 0;
	}

	static const u8 Signature[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
	u8 *p = pBuffer;
	memcpy (p, Signature, 8);
	p += 8;

	// IHDR: 256 x filas, 1 bit, escala de grises
	Put32 (p, 13);
	memcpy (p + 4, "IHDR", 4);
	Put32 (p + 8, ZXP_WIDTH);
	Put32 (p + 12, m_nRows);
	p[16] = 1;			// bits
	p[17] = 0;			// gris
	p[18] = p[19] = p[20] = 0;	// deflate, filtro normal, sin entrelazar
	Put32 (p + 21, CRC32 (p + 4, 17));
	p += 25;

	// IDAT: zlib con bloques sin comprimir
	Put32 (p, nIDAT);
	memcpy (p + 4, "IDAT", 4);
	u8 *pData = p + 8;
	u8 *q = pData;
	*q++ = 0x78;
	*q++ = 0x01;
	u32 nA = 1, nB = 0;			// adler32
	unsigned nLeft = nRaw;
	unsigned nRow = 0, nInRow = 0;	// (posición en los datos sin comprimir)
	while (nLeft > 0)
	{
		unsigned nLen = nLeft > 65535 ? 65535 : nLeft;
		nLeft -= nLen;
		*q++ = nLeft == 0 ? 1 : 0;
		*q++ = nLen & 0xFF;
		*q++ = nLen >> 8;
		*q++ = ~nLen & 0xFF;
		*q++ = (~nLen >> 8) & 0xFF;
		for (unsigned i = 0; i < nLen; i++)
		{
			// 0 = negro en el PNG: lo quemado (1) se invierte
			u8 nByte = nInRow == 0 ? 0 : (u8) ~m_Paper[nRow][nInRow - 1];
			if (++nInRow > ZXP_ROW_BYTES)
			{
				nInRow = 0;
				nRow++;
			}
			*q++ = nByte;
			nA = (nA + nByte) % 65521;
			nB = (nB + nA) % 65521;
		}
	}
	Put32 (q, (nB << 16) | nA);
	q += 4;
	Put32 (q, CRC32 (p + 4, 4 + nIDAT));
	p = q + 4;

	Put32 (p, 0);
	memcpy (p + 4, "IEND", 4);
	Put32 (p + 8, CRC32 (p + 4, 4));
	p += 12;

	return (unsigned) (p - pBuffer);
}
