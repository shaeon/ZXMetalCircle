// Tiempos turbo de la ROM v3 del TK90X (tkturbo=, CTape::SetRGTimings): los
// bloques estándar (TAP y TZX 0x10) suenan con los tiempos de Rodolfo Guerra
// (guía 1408, sincronía 397+317, bits 325/649, pausa 318 ms) y los turbo
// (0x11) siguen con los suyos.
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

static void W16 (std::vector<u8> &v, unsigned n) { v.push_back (n & 0xFF); v.push_back (n >> 8); }

// TAP con una cabecera (19 bytes) y un bloque de datos de nData bytes
static std::vector<u8> MakeTAP (unsigned nData)
{
	std::vector<u8> t;
	W16 (t, 19);
	t.push_back (0x00);
	for (unsigned i = 0; i < 17; i++) t.push_back (i < 1 ? 3 : 'A');
	t.push_back (0x5A);
	W16 (t, nData + 2);
	t.push_back (0xFF);
	for (unsigned i = 0; i < nData; i++) t.push_back ((u8) (i * 37 + 11));
	t.push_back (0x99);
	return t;
}

struct TRun
{
	std::vector<unsigned> Pulses;	// duración de cada pulso (T)
	u64 nEnd;			// instante del último flanco
};

static TRun Play (CTape &T)
{
	TRun R;
	T.Play (0);
	u64 nLast = 0;
	for (unsigned nGuard = 0; T.IsPlaying () && nGuard < 2000000; nGuard++)
	{
		u64 nEdge = T.m_nNextEdge;
		if (nEdge > nLast)
		{
			R.Pulses.push_back ((unsigned) (nEdge - nLast));
		}
		nLast = nEdge;
		T.GetEarBit (nEdge);
	}
	R.nEnd = nLast;
	return R;
}

static unsigned CountFrom (const TRun &R, unsigned nFirst, unsigned nLen)
{
	unsigned n = 0;
	for (unsigned i = nFirst; i < R.Pulses.size () && R.Pulses[i] == nLen; i++) n++;
	return n;
}

int main (void)
{
	std::vector<u8> Tap = MakeTAP (6912);

	CTape A;
	A.InsertTAP (Tap.data (), Tap.size (), "std");
	TRun Std = Play (A);

	CTape B;
	B.InsertTAP (Tap.data (), Tap.size (), "rg");
	B.SetRGTimings (TRUE);
	TRun RG = Play (B);

	printf ("        estándar: %.2f s; tiempos de la v3: %.2f s (%.2f veces)\n",
		Std.nEnd / 3.5e6, RG.nEnd / 3.5e6, (double) Std.nEnd / RG.nEnd);

	// estándar, como siempre
	chk ("sin ellos: guía de 2168 T, 8063 pulsos en la cabecera", CountFrom (Std, 0, 2168) == 8063);
	chk ("sin ellos: sincronía 667 + 735", Std.Pulses[8063] == 667 && Std.Pulses[8064] == 735);

	// v3
	chk ("con ellos: guía de 1408 T, 4835 pulsos en la cabecera", CountFrom (RG, 0, 1408) == 4835);
	chk ("con ellos: sincronía 397 + 317", RG.Pulses[4835] == 397 && RG.Pulses[4836] == 317);
	bool bBits = true;
	for (unsigned i = 4837; i < 4837 + 19 * 16; i++)
	{
		bBits &= RG.Pulses[i] == 325 || RG.Pulses[i] == 649;
	}
	chk ("con ellos: los bits de la cabecera, de 325 y 649 T", bBits);
	unsigned nData = 4837 + 19 * 16;
	while (nData < RG.Pulses.size () && RG.Pulses[nData] != 1408) nData++;	// tras la pausa
	chk ("con ellos: guía del bloque de datos de 1930 pulsos", CountFrom (RG, nData, 1408) == 1930);
	double fRatio = (double) Std.nEnd / RG.nEnd;
	chk ("con ellos: la cinta dura unas 2,6 veces menos", fRatio > 2.4 && fRatio < 2.9);

	// un bloque turbo (0x11) no cambia
	{
		std::vector<u8> t = {'Z', 'X', 'T', 'a', 'p', 'e', '!', 0x1A, 1, 20};
		t.push_back (0x11);
		W16 (t, 2000); W16 (t, 600); W16 (t, 700); W16 (t, 800); W16 (t, 1600);
		W16 (t, 100); t.push_back (8); W16 (t, 0);
		t.push_back (2); t.push_back (0); t.push_back (0);
		t.push_back (0xFF); t.push_back (0x00);
		CTape C;
		C.InsertTZX (t.data (), t.size (), "turbo");
		C.SetRGTimings (TRUE);
		TRun R = Play (C);
		chk ("un bloque turbo (0x11) sigue con sus tiempos",
		     CountFrom (R, 0, 2000) == 100 && R.Pulses[100] == 600 && R.Pulses[101] == 700
		     && R.Pulses[102] == 1600);	// (el primer bit del FF, un 1)
	}

	// TZX 0x10: pausa de 1000 → 318; pausa 0 se queda en 0
	{
		std::vector<u8> t = {'Z', 'X', 'T', 'a', 'p', 'e', '!', 0x1A, 1, 20};
		u8 b1[] = {0x10, 0xE8, 0x03, 0x03, 0x00, 0xFF, 0x55, 0xAA};
		t.insert (t.end (), b1, b1 + sizeof b1);
		u8 b2[] = {0x10, 0x00, 0x00, 0x03, 0x00, 0xFF, 0x55, 0xAA};
		t.insert (t.end (), b2, b2 + sizeof b2);
		CTape D;
		D.InsertTZX (t.data (), t.size (), "tzx");
		D.SetRGTimings (TRUE);
		D.Play (0);
		chk ("TZX 0x10 de 1000 ms: pausa de 318 ms", D.m_nPauseMs == 318 && D.m_nPilotLen == 1408);
		D.m_nBlock = 1;
		D.PrepareBlock ();
		chk ("TZX 0x10 sin pausa: sigue sin pausa", D.m_nPauseMs == 0 && D.m_nZeroLen == 325);
	}

	printf (fails ? "%d fallos\n" : "todo OK\n", fails);
	return fails ? 1 : 0;
}
