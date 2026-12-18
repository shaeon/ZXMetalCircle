// Una pausa de 1 ms en un TZX dura 1 ms, no 2. Un bloque con pausa N baja el
// nivel 1 ms y espera N - 1 ms más; con N = 1 se esperaba otro ms de propina
// y el tono guía del bloque siguiente llegaba tarde. Into the Eagle's Nest
// (Pandora) lee un byte de más tras la pantalla de carga, que sale del tono
// guía del bloque siguiente detrás de una pausa de 1 ms: con 2 ms se le
// acababa la espera del flanco y se reiniciaba, en cualquier modo de carga.
#define private public
#include "tape.h"
#undef private
#include <stdio.h>
#include <vector>

static int fails = 0;
static void chk (const char *pWhat, bool bOK)
{
	printf ("%s  %s\n", bOK ? "ok   " : "FALLO", pWhat);
	if (!bOK) fails++;
}

// Dos bloques 0x10; el primero con nPauseMs de pausa detrás.
// Devuelve el instante del último flanco de la cinta: lo único que cambia
// entre una pausa y otra es lo que dura la pausa
static u64 TapeLength (unsigned nPauseMs)
{
	std::vector<u8> t = {'Z', 'X', 'T', 'a', 'p', 'e', '!', 0x1A, 1, 20};
	u8 b1[] = {0x10, (u8) nPauseMs, (u8) (nPauseMs >> 8), 0x03, 0x00, 0xFF, 0x55, 0xAA};
	t.insert (t.end (), b1, b1 + sizeof b1);
	u8 b2[] = {0x10, 0x00, 0x00, 0x02, 0x00, 0xFF, 0x00};
	t.insert (t.end (), b2, b2 + sizeof b2);

	CTape T;
	T.InsertTZX (t.data (), t.size (), "test");
	T.Play (0);
	unsigned nEdges = T.GetEdgeCount ();
	u64 nLast = 0;
	for (unsigned nGuard = 0; T.IsPlaying () && nGuard < 1000000; nGuard++)
	{
		u64 nNow = T.m_nNextEdge;
		T.GetEarBit (nNow);
		if (T.GetEdgeCount () != nEdges)
		{
			nEdges = T.GetEdgeCount ();
			nLast = nNow;
		}
	}
	return nLast;
}

int main (void)
{
	u64 n1 = TapeLength (1), n2 = TapeLength (2), n3 = TapeLength (3);
	printf ("la cinta acaba en: 1 ms %llu T, 2 ms %llu T, 3 ms %llu T\n",
		(unsigned long long) n1, (unsigned long long) n2, (unsigned long long) n3);

	u64 nMs = n3 - n2;
	chk ("cada ms de pausa son unos 3500 T", nMs > 3400 && nMs < 3600);
	chk ("la pausa de 1 ms es un ms más corta que la de 2", n2 - n1 == nMs);

	printf (fails ? "\n%d FALLOS\n" : "\ntodo OK\n", fails);
	return fails ? 1 : 0;
}
