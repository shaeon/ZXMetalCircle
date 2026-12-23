// blockwriter_test.cpp - Las subidas por la web, a la SD en bloques grandes
// (blockwriter.h): lo que llega en segmentos de red sale en f_write de 64 KB
#include "blockwriter.h"
#include <stdio.h>
#include <vector>

static int fails = 0;
static void chk (const char *pWhat, bool bOK)
{
	printf ("%s  %s\n", bOK ? "ok   " : "FALLO", pWhat);
	if (!bOK) fails++;
}

// la SD: lo escrito, los tamaños y cuándo se llena
static std::vector<u8> Card;
static std::vector<unsigned> Sizes;
static size_t nRoom = (size_t) -1;
static FRESULT Result = FR_OK;

extern "C" FRESULT f_write (FIL *, const void *pData, UINT nSize, UINT *pWritten)
{
	Sizes.push_back (nSize);
	UINT n = Card.size () + nSize > nRoom ? (UINT) (nRoom - Card.size ()) : nSize;
	Card.insert (Card.end (), (const u8 *) pData, (const u8 *) pData + n);
	*pWritten = n;			// (disco lleno: FR_OK con menos)
	return Result;
}

// como CZXWebServer::UploadData y UploadEnd
static bool Upload (const std::vector<u8> &Data, unsigned nSegment)
{
	Card.clear ();
	Sizes.clear ();
	FIL File;
	CBlockWriter Writer;
	Writer.Begin (&File);
	for (size_t i = 0; i < Data.size (); i += nSegment)
	{
		unsigned nLength = Data.size () - i < nSegment ? (unsigned) (Data.size () - i) : nSegment;
		for (unsigned nDone = 0; nDone < nLength;)
		{
			nDone += Writer.Add (&Data[i] + nDone, nLength - nDone);
			if (Writer.IsFull () && !Writer.Flush ()) return false;
		}
	}
	return Writer.Flush ();
}

int main (void)
{
	std::vector<u8> Data (1000003);
	for (size_t i = 0; i < Data.size (); i++) Data[i] = (u8) (i * 7 + (i >> 9));

	bool bSame = true, bBlocks = true;
	for (unsigned nSegment : {1u, 536u, 1460u, 14600u, 65536u, 200000u})
	{
		bSame = bSame && Upload (Data, nSegment) && Card == Data;
		for (size_t i = 0; i + 1 < Sizes.size (); i++) bBlocks = bBlocks && Sizes[i] == BLOCKWRITER_SIZE;
		bBlocks = bBlocks && Sizes.size () == Data.size () / BLOCKWRITER_SIZE + 1;
	}
	chk ("llega entero, con trozos de 1 a 200000 bytes", bSame);
	chk ("en bloques de 64 KB y el último con lo que queda", bBlocks);

	std::vector<u8> Exact (Data.begin (), Data.begin () + 2 * BLOCKWRITER_SIZE);
	chk ("un múltiplo de 64 KB: sin escritura vacía al final", Upload (Exact, 1460) && Card == Exact && Sizes.size () == 2);
	std::vector<u8> Small (Data.begin (), Data.begin () + 100);
	chk ("un fichero pequeño: una escritura", Upload (Small, 1460) && Card == Small && Sizes.size () == 1);
	chk ("un fichero vacío: ninguna", Upload (std::vector<u8> (), 1460) && Sizes.empty ());

	nRoom = 100000;
	chk ("la tarjeta llena a mitad: error", !Upload (Data, 1460));
	nRoom = 50;
	chk ("la tarjeta llena en el último trozo: error", !Upload (Small, 1460));
	nRoom = (size_t) -1;
	Result = FR_DISK_ERR;
	chk ("un error de la tarjeta: error", !Upload (Small, 1460));

	printf (fails ? "%d fallos\n" : "todo OK\n", fails);
	return fails != 0;
}
