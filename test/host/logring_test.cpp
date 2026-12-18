// logring_test.cpp - El anillo del registro de la página web (logring.cpp)
#include "logring.h"
#include <stdio.h>
#include <string.h>
#include <string>

static int fails = 0;
static void chk (const char *pWhat, bool bOK)
{
	printf ("%s  %s\n", bOK ? "ok   " : "FALLO", pWhat);
	if (!bOK) fails++;
}

static char Buf[LOGRING_SIZE + 16];

int main (void)
{
	static CLogRing R;
	uint64_t nNext;
	bool bLost;

	chk ("vacío: nada", R.Read (0, Buf, sizeof Buf, &nNext, &bLost) == 0 && nNext == 0 && !bLost);
	R.Append ("uno\n", 4);
	R.Append ("dos\n", 4);
	unsigned n = R.Read (0, Buf, sizeof Buf, &nNext, &bLost);
	chk ("todo desde 0", n == 8 && memcmp (Buf, "uno\ndos\n", 8) == 0 && nNext == 8);
	n = R.Read (4, Buf, sizeof Buf, &nNext, &bLost);
	chk ("desde la 4: solo lo nuevo", n == 4 && memcmp (Buf, "dos\n", 4) == 0 && nNext == 8);
	chk ("al día: nada", R.Read (8, Buf, sizeof Buf, &nNext, &bLost) == 0 && nNext == 8 && !bLost);
	chk ("más allá (otro arranque): desde el final", R.Read (999, Buf, sizeof Buf, &nNext, &bLost) == 0 && nNext == 8);

	// si no cabe, hasta el último final de línea
	n = R.Read (0, Buf, 6, &nNext, &bLost);
	chk ("búfer pequeño: hasta el fin de línea", n == 4 && nNext == 4);

	// dar la vuelta
	std::string Line (99, 'x');
	Line += '\n';
	for (unsigned i = 0; i < 3000; i++)		// 300 KB > 256 KB
	{
		R.Append (Line.c_str (), 100);
	}
	chk ("el final cuenta todo", R.GetEnd () == 8 + 300000);
	chk ("el principio, 256 KB antes", R.GetStart () == R.GetEnd () - LOGRING_SIZE);
	n = R.Read (0, Buf, sizeof Buf, &nNext, &bLost);
	chk ("lo pisado: se dice y se da lo más antiguo", bLost && n == LOGRING_SIZE && nNext == R.GetEnd ());
	uint64_t nFrom = R.GetEnd () - 250;
	n = R.Read (nFrom, Buf, sizeof Buf, &nNext, &bLost);
	chk ("tras la vuelta, lo último bien", !bLost && n == 250 && Buf[249] == '\n' && Buf[149] == '\n');
	// leer justo cruzando el final del anillo
	nFrom = R.GetEnd () - (R.GetEnd () % LOGRING_SIZE) - 50;
	n = R.Read (nFrom, Buf, 100, &nNext, &bLost);
	bool bSame = true;
	for (unsigned i = 0; i < n; i++)
	{
		uint64_t nAbs = nFrom + i;
		char Want = nAbs < 8 ? '?' : ((nAbs - 8) % 100 == 99 ? '\n' : 'x');
		bSame &= Buf[i] == Want;
	}
	chk ("cruzando el final del anillo", n > 0 && bSame);

	// un trozo más grande que el anillo
	static char Big[LOGRING_SIZE + 1000];
	memset (Big, 'y', sizeof Big);
	Big[sizeof Big - 1] = '\n';
	uint64_t nOld = R.GetEnd ();
	R.Append (Big, sizeof Big);
	n = R.Read (R.GetStart (), Buf, sizeof Buf, &nNext, &bLost);
	chk ("trozo enorme: queda lo último", R.GetEnd () == nOld + sizeof Big && n == LOGRING_SIZE && Buf[n - 1] == '\n' && Buf[0] == 'y');

	printf (fails ? "%d fallos\n" : "todo OK\n", fails);
	return fails ? 1 : 0;
}
