// CTape::HasCustomBlocks: si la cinta lleva datos que la ROM no puede leer
// (para un cargador propio). Con ellos, la carga instantánea pasa a cargar por
// pulsos también los bloques estándar (CTapeDeck::Inserted), como la rápida:
// así la cinta suena seguida y el cargador propio la encuentra donde en la
// máquina real (1999, de Summit, fallaba siempre en carga instantánea).
#include "tape.h"
#include <stdio.h>
#include <vector>

static int fails = 0;
static void chk (const char *pWhat, bool bOK)
{
	printf ("%s  %s\n", bOK ? "ok   " : "FALLO", pWhat);
	if (!bOK) fails++;
}

static void W16 (std::vector<u8> &v, unsigned n) { v.push_back (n & 0xFF); v.push_back (n >> 8); }

static std::vector<u8> Header (void)
{
	return {'Z', 'X', 'T', 'a', 'p', 'e', '!', 0x1A, 1, 20};
}

static void Std (std::vector<u8> &t)		// 0x10: FF 12 ED
{
	u8 b[] = {0x10, 0xE8, 0x03, 0x03, 0x00, 0xFF, 0x12, 0xED};
	t.insert (t.end (), b, b + sizeof b);
}

static void Turbo (std::vector<u8> &t, unsigned nPilot, unsigned nSync1, unsigned nSync2,
		   unsigned nZero, unsigned nOne)	// 0x11 con 3 bytes
{
	t.push_back (0x11);
	W16 (t, nPilot); W16 (t, nSync1); W16 (t, nSync2); W16 (t, nZero); W16 (t, nOne);
	W16 (t, 3223); t.push_back (8); W16 (t, 1000);
	t.push_back (3); t.push_back (0); t.push_back (0);
	t.push_back (0xFF); t.push_back (0x12); t.push_back (0xED);
}

static bool Custom (const std::vector<u8> &t)
{
	CTape T;
	T.InsertTZX (t.data (), t.size (), "test");
	unsigned nBlock = T.GetBlock ();
	bool b = T.HasCustomBlocks ();
	chk ("  (no mueve la cinta)", T.GetBlock () == nBlock);
	return b;
}

int main (void)
{
	{
		std::vector<u8> t = Header ();
		Std (t); Std (t);
		chk ("TZX solo con bloques estándar: no", !Custom (t));
	}
	{
		std::vector<u8> t = Header ();
		u8 Text[] = {0x30, 3, 'a', 'b', 'c'};
		t.insert (t.end (), Text, Text + sizeof Text);
		Std (t);
		u8 Pause[] = {0x20, 0xE8, 0x03};
		t.insert (t.end (), Pause, Pause + sizeof Pause);
		Std (t);
		chk ("TZX con texto y pausa entre los estándar: no", !Custom (t));
	}
	{
		std::vector<u8> t = Header ();
		Std (t);
		Turbo (t, 2168, 667, 735, 855, 1710);
		chk ("TZX con un 0x11 con los tiempos de la ROM: no (va al instante)", !Custom (t));
	}
	{
		std::vector<u8> t = Header ();
		Std (t); Std (t);
		Turbo (t, 2165, 714, 714, 673, 1346);		// los de 1999 (Summit)
		chk ("TZX con un bloque turbo: sí", Custom (t));
	}
	{
		std::vector<u8> t = Header ();
		Std (t);
		u8 Tone[] = {0x12, 0x78, 0x08, 0x10, 0x00};
		t.insert (t.end (), Tone, Tone + sizeof Tone);
		chk ("TZX con un tono (0x12): sí", Custom (t));
	}
	{
		std::vector<u8> t = Header ();
		Std (t);
		u8 Pulses[] = {0x13, 2, 0x9B, 0x02, 0xDF, 0x02};
		t.insert (t.end (), Pulses, Pulses + sizeof Pulses);
		chk ("TZX con pulsos sueltos (0x13): sí", Custom (t));
	}
	{
		std::vector<u8> t = Header ();
		u8 Pure[] = {0x14, 0x57, 0x03, 0xAE, 0x06, 8, 0xE8, 0x03, 2, 0, 0, 0x12, 0x34};
		t.insert (t.end (), Pure, Pure + sizeof Pure);
		chk ("TZX con datos puros (0x14): sí", Custom (t));
	}
	{
		u8 Tap[] = {3, 0, 0xFF, 0x12, 0xED, 3, 0, 0xFF, 0x34, 0xCB};
		CTape T;
		T.InsertTAP (Tap, sizeof Tap, "test");
		chk ("TAP: no", !T.HasCustomBlocks ());
	}

	printf (fails ? "\n%d FALLOS\n" : "\ntodo OK\n", fails);
	return fails ? 1 : 0;
}
