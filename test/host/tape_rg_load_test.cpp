// Carga turbo de la v3 (tkturbo=): un TK90X con la ROM v3 de Rodolfo Guerra
// carga por pulsos, a velocidad real y sin acelerar cargadores, una cinta .TAP
// sonando con los tiempos turbo (CTape::SetRGTimings), y tarda unas 2,6 veces
// menos que con los normales. La v1 original no la carga (prueba de que son
// los tiempos de la v3).
//
//   (con las mismas FLAGS y CORE que las demás pruebas de la Action)
//   g++ $FLAGS -o tape_rg_load_test tape_rg_load_test.cpp $CORE roms_host.S
#include "testutil.h"

static std::vector<u8> TAP, Expected;

static void AddBlock (std::vector<u8> &T, const std::vector<u8> &B)
{
	u8 nParity = 0;
	for (u8 b : B) nParity ^= b;
	T.push_back ((B.size () + 1) & 0xFF);
	T.push_back ((B.size () + 1) >> 8);
	T.insert (T.end (), B.begin (), B.end ());
	T.push_back (nParity);
}

// 10 REM AAA... hasta 100 REM JJJ..., sin autoarranque (unos 3 KB)
static void MakeTAP (void)
{
	for (int i = 1; i <= 10; i++)
	{
		unsigned nLength = 1 + 290 + 1;
		Expected.push_back (0); Expected.push_back (i * 10);
		Expected.push_back (nLength & 0xFF); Expected.push_back (nLength >> 8);
		Expected.push_back (0xEA);		// REM
		for (int j = 0; j < 290; j++) Expected.push_back ('A' + i - 1);
		Expected.push_back (0x0D);
	}
	unsigned n = Expected.size ();
	std::vector<u8> H = {0x00, 0x00, 'p', 'r', 'u', 'e', 'b', 'a', ' ', ' ', ' ', ' ',
			     (u8) n, (u8) (n >> 8), 0x00, 0x80, (u8) n, (u8) (n >> 8)};
	AddBlock (TAP, H);
	std::vector<u8> D = {0xFF};
	D.insert (D.end (), Expected.begin (), Expected.end ());
	AddBlock (TAP, D);
}

static std::vector<u8> Program (void)
{
	u16 nProg = S->peek8 (0x5C53) | (S->peek8 (0x5C54) << 8);
	u16 nVars = S->peek8 (0x5C4B) | (S->peek8 (0x5C4C) << 8);
	std::vector<u8> v;
	for (u16 a = nProg; a < nVars; a++) v.push_back (S->peek8 (a));
	return v;
}

// LOAD "" a velocidad real hasta el final de la cinta: el programa y los
// cuadros que ha tardado
struct TLoad { std::vector<u8> Prog; unsigned nFrames; };
static TLoad Load (const u8 *pROM, bool bRG)
{
	S->SetModelROM (ModelTK90X, pROM);
	S->SetModel (ModelTK90X);
	S->SetTapeMode (TapeModeNormal);
	S->SetLoaderAcceleration (FALSE);
	S->Reset ();
	run (150);
	tape.InsertTAP (TAP.data (), TAP.size (), "t");
	tape.SetRGTimings (bRG);
	S->TapeInserted ();
	press ({K (6, 3)});		// J: LOAD
	press ({SS, K (5, 0)});		// "
	press ({SS, K (5, 0)});
	press ({ENTER});
	TLoad L;
	unsigned n;
	for (n = 0; n < 5000 && tape.IsPlaying (); n++)
	{
		run (1);
	}
	run (100);			// (que acabe de colocar el programa)
	L.nFrames = n;
	L.Prog = Program ();
	return L;
}

int main (void)
{
	S = new CSpectrum (&kb, &tape);
	MakeTAP ();
	static std::vector<u8> V3 = ReadFile (ROMDIR "tk90x-v3-es.rom");
	static std::vector<u8> V1 = ReadFile (ROMDIR "tk90x-v1.rom");
	if (V3.size () != 0x4000 || V1.size () != 0x4000)
	{
		printf ("faltan las ROM del TK90X\n");
		return 1;
	}

	TLoad Std = Load (V3.data (), false);
	TLoad RG = Load (V3.data (), true);
	TLoad V1RG = Load (V1.data (), true);
	printf ("        v3 con tiempos normales: %u cuadros; con los de la v3: %u cuadros (%.2f veces)\n",
		Std.nFrames, RG.nFrames, RG.nFrames ? (double) Std.nFrames / RG.nFrames : 0.0);

	chk ("v3 con los tiempos normales: carga el programa", Std.Prog == Expected);
	chk ("v3 con los tiempos turbo: carga el programa", RG.Prog == Expected);
	chk ("v3 con los tiempos turbo: más de 2 veces más deprisa",
	     RG.nFrames > 0 && Std.nFrames > 2 * RG.nFrames);
	chk ("la v1 original no la carga con los tiempos turbo", V1RG.Prog != Expected);

	printf (fails ? "%d fallos\n" : "todo OK\n", fails);
	return fails ? 1 : 0;
}
