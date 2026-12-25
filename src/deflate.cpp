//
// deflate.cpp - Compresor zlib (ver deflate.h)
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "deflate.h"
#include <string.h>

#define HASH_BITS	12
#define MAX_SOURCE	32768		// (lo más lejos que llega una repetición)
#define MIN_MATCH	3
#define MAX_MATCH	258
#define NOWHERE		0xFFFF

namespace
{

struct TWriter
{
	u8 *p;
	unsigned nMax, n;
	u32 nBits;			// los que aún no hacen un byte, desde el bit 0
	unsigned nCount;

	void Byte (u8 nByte)
	{
		if (n < nMax)
		{
			p[n] = nByte;
		}
		n++;
	}
	void Bits (unsigned nValue, unsigned nLength)
	{
		nBits |= (u32) nValue << nCount;
		for (nCount += nLength; nCount >= 8; nCount -= 8)
		{
			Byte ((u8) nBits);
			nBits >>= 8;
		}
	}
	void Code (unsigned nValue, unsigned nLength)	// los Huffman van del revés
	{
		unsigned nReverse = 0;
		for (unsigned i = 0; i < nLength; i++)
		{
			nReverse = nReverse << 1 | ((nValue >> i) & 1);
		}
		Bits (nReverse, nLength);
	}
	void Symbol (unsigned nSymbol)			// con la tabla fija
	{
		if (nSymbol < 144)	Code (0x30 + nSymbol, 8);
		else if (nSymbol < 256)	Code (0x190 + nSymbol - 144, 9);
		else if (nSymbol < 280)	Code (nSymbol - 256, 7);
		else			Code (0xC0 + nSymbol - 280, 8);
	}
	void Match (unsigned nLength, unsigned nDistance)
	{
		static const u16 LBase[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51,
					      59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
		unsigned i = 28;
		while (nLength < LBase[i])
		{
			i--;
		}
		Symbol (257 + i);
		Bits (nLength - LBase[i], i < 4 || i == 28 ? 0 : (i - 4) >> 2);

		// distancias: de dos en dos, cada pareja con un bit más
		unsigned d = nDistance - 1, nCode = d, nExtra = 0;
		if (d >= 4)
		{
			unsigned nTop = 31 - __builtin_clz (d);
			nExtra = nTop - 1;
			nCode = 2 * nTop + ((d >> nExtra) & 1);
		}
		Code (nCode, 5);
		Bits (d & ((1U << nExtra) - 1), nExtra);
	}
};

}

unsigned ZlibDeflate (const u8 *pSource, unsigned nLength, u8 *pDest, unsigned nMax)
{
	if (nLength > MAX_SOURCE)
	{
		return 0;
	}
	static u16 Last[1 << HASH_BITS];
	memset (Last, 0xFF, sizeof Last);

	TWriter W = {pDest, nMax, 0, 0, 0};
	W.Byte (0x78);
	W.Byte (0x01);
	W.Bits (1, 1);			// el último bloque,
	W.Bits (1, 2);			// con los códigos fijos

	unsigned i = 0;
	while (i < nLength)
	{
		unsigned nMatch = 0, nFrom = NOWHERE;
		if (i + MIN_MATCH <= nLength)
		{
			unsigned nHash = ((pSource[i] | pSource[i + 1] << 8 | (u32) pSource[i + 2] << 16) * 2654435761U)
					 >> (32 - HASH_BITS);
			nFrom = Last[nHash];
			Last[nHash] = i;
			if (nFrom != NOWHERE)
			{
				while (   nMatch < MAX_MATCH && i + nMatch < nLength
				       && pSource[nFrom + nMatch] == pSource[i + nMatch])
				{
					nMatch++;
				}
			}
		}
		if (nMatch >= MIN_MATCH)
		{
			W.Match (nMatch, i - nFrom);
			i += nMatch;
		}
		else
		{
			W.Symbol (pSource[i++]);
		}
	}
	W.Symbol (256);
	W.Bits (0, W.nCount != 0 ? 8 - W.nCount : 0);

	u32 a = 1, b = 0;		// Adler-32
	for (i = 0; i < nLength; i++)
	{
		a = (a + pSource[i]) % 65521;
		b = (b + a) % 65521;
	}
	W.Byte (b >> 8);
	W.Byte (b);
	W.Byte (a >> 8);
	W.Byte (a);
	return W.n <= nMax ? W.n : 0;
}
