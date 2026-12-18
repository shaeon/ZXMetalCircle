// El SAVE de verdad del ZX81 (zx8xtapeout.cpp): con «SAVE a la SD» en «no»
// (SetSaveTrap (FALSE)) el SAVE lo hace la ROM y la tele enseña las rayas (la
// señal de la cinta sale por la sincronía); no se guarda nada, como en el
// Spectrum, salvo con «SAVE de verdad, también a la SD» (SetSaveTrap (FALSE,
// TRUE)): lo que sale se oye y se guarda en .P, igual que con el SAVE al
// momento. Antes, con savetrap=0, el ZX81 grababa igual al momento (lo avisó
// Pedro Gimeno).
//
//   (con las mismas FLAGS y CORE que las demás pruebas de la Action, y
//   zx81machine.cpp)
//   g++ $FLAGS -o zx81save_test zx81save_test.cpp $CORE $S/zx81machine.cpp $S/zx8xtapeout.cpp $S/zxprinter.cpp roms_host.S
#include "testutil.h"
#include "zx81machine.h"
#include "zx8xtapeout.h"
#include "palette.h"
#include <string>
#include <algorithm>

static CZX81Machine *Z;

static struct CTestFiles : public CZX8xFiles
{
	std::string Name;
	std::vector<u8> Data;
	int nSaves = 0;
	int Load (const char *pName, u8 *pBuffer, unsigned nMax) override	{ return -1; }
	int LoadTape (u8 *pBuffer, unsigned nMax, boolean *pP81) override	{ return -1; }
	boolean Save (const char *pName, const u8 *pData, unsigned nSize) override
	{
		nSaves++;
		Name = pName;
		Data.assign (pData, pData + nSize);
		return TRUE;
	}
} Files;

static void zrun (int n)
{
	for (int i = 0; i < n; i++)
	{
		Z->RunFrame ();
		Z->GetAudio ()->ClearBuffer ();
	}
}

static void zpress (std::initializer_list<int> Keys, int nHold = 4, int nGap = 6)
{
	u8 m[8] = {0};
	for (int k : Keys) m[k >> 3] |= 1 << (k & 7);
	kb.SetGPIOMatrix (m);
	zrun (nHold);
	u8 z[8] = {0};
	kb.SetGPIOMatrix (z);
	zrun (nGap);
}

// filas de la imagen con negro en medio (las rayas del SAVE)
static int BlackRows (void)
{
	TPixel *p = Z->GetScreenBuffer ();
	TPixel nBlack = p[0];
	for (int i = 0; i < SCREEN_WIDTH * SCREEN_HEIGHT; i++) if (p[i] != p[0]) { nBlack = p[i] < p[0] ? p[i] : p[0]; break; }
	int n = 0;
	for (int y = 0; y < SCREEN_HEIGHT; y++)
	{
		if (p[y * SCREEN_WIDTH + SCREEN_WIDTH / 2] == RGB565 (0x000000) || p[y * SCREEN_WIDTH + SCREEN_WIDTH / 2] == RGB565 (0x080808))
		{
			n++;
		}
	}
	return n;
}

static void TypeSave (void)
{
	zpress ({key ('s')});				// SAVE
	zpress ({CS, key ('p')});			// "
	zpress ({key ('a')});
	zpress ({key ('b')});
	zpress ({CS, key ('p')});
	zpress ({ENTER}, 4, 10);
}

int main (void)
{
	// el oído, solo: 4 pulsos = 0, 9 = 1; un pulso suelto no cuenta
	{
		CZX8xTapeOut T;
		u64 t = 1000000;
		T.Pulse (t);				// (el teclado)
		t += 400000;
		auto Byte = [&] (u8 b)
		{
			for (int i = 7; i >= 0; i--)
			{
				int n = (b >> i) & 1 ? 9 : 4;
				for (int k = 0; k < n; k++) { T.Pulse (t); t += 1000; }
				t += 4200;
			}
		};
		Byte (0xA5);
		Byte (0x3C);
		chk ("oído: aún no ha acabado", !T.Poll (t));
		chk ("oído: tras el silencio, el bloque (A5 3C)", T.Poll (t + 900000) && T.GetSize () == 2
		     && T.GetData ()[0] == 0xA5 && T.GetData ()[1] == 0x3C && T.GetBadBits () == 0);
		chk ("oído: y solo una vez", !T.Poll (t + 1000000));
		// los tres pulsos de cada cuadro en SLOW (100 y 1300 t-states) no son un 0
		CZX8xTapeOut T2;
		u64 u = 0;
		for (int f = 0; f < 50; f++) { T2.Pulse (u); T2.Pulse (u + 100); T2.Pulse (u + 1400); u += 64170; }
		chk ("oído: los cuadros en SLOW no graban nada", !T2.Poll (u + 1000000) && T2.GetSize () == 0);
	}

	std::vector<u8> ROM = ReadFile (ROMDIR "zx81-ed3.rom");
	if (ROM.size () != 0x2000) { chk ("zx81-ed3.rom", false); return 1; }
	Z = new CZX81Machine (&kb);
	Z->SetROM (ROM.data ());
	Z->SetFiles (&Files);
	zrun (150);

	// 10 REM PRUEBA
	zpress ({key ('1')});
	zpress ({key ('0')});
	zpress ({key ('e')});				// REM
	for (char c : std::string ("prueba")) zpress ({key (c)});
	zpress ({ENTER}, 4, 120);
	printf ("      (4081 = %02X)\n", Z->ReadMemory (0x4081));

	// SAVE "AB" al momento (como antes)
	TypeSave ();
	zrun (120);
	chk ("al momento: grabado ab.p", Files.nSaves == 1 && Files.Name == "ab.p" && Files.Data.size () > 100);
	std::vector<u8> Instant = Files.Data;

	// SAVE "AB" de verdad, sin guardarlo: las rayas, y nada en la SD
	Z->SetSaveTrap (FALSE);
	TypeSave ();
	int nNoSD = 0;
	for (int i = 0; i < 1600; i++)
	{
		zrun (1);
		int n = BlackRows ();
		nNoSD = n > nNoSD ? n : nNoSD;
	}
	chk ("de verdad, sin la SD: las rayas, y no se guarda nada", nNoSD > 20 && Files.nSaves == 1);

	// SAVE "AB" de verdad y también a la SD
	Z->SetSaveTrap (FALSE, TRUE);
	TypeSave ();
	zrun (100);					// (los 5 segundos de silencio del principio)
	chk ("de verdad: todavía nada", Files.nSaves == 1);
	int nStripes = 0;
	for (int i = 0; i < 2500 && Files.nSaves == 1; i++)
	{
		zrun (1);
		int n = BlackRows ();
		nStripes = n > nStripes ? n : nStripes;
	}
	printf ("      (filas negras en medio de la imagen, como mucho: %d)\n", nStripes);
	chk ("de verdad: las rayas en la tele", nStripes > 20 && nStripes < SCREEN_HEIGHT - 20);
	zrun (30);
	// (las variables del sistema que cambian solas, FRAMES y DEBOUNCE, no tienen por qué coincidir)
	chk ("de verdad: grabado ab.p, el mismo programa que al momento", Files.nSaves == 2 && Files.Name == "ab.p"
	     && Files.Data.size () == Instant.size ()
	     && std::equal (Instant.begin () + (0x407D - 0x4009), Instant.end (), Files.Data.begin () + (0x407D - 0x4009))
	     && Files.Data[0x4081 - 0x4009] == 0xEA);
	printf ("      (%u bytes; al momento, %u)\n", (unsigned) Files.Data.size (), (unsigned) Instant.size ());

	// leer el teclado (pulsos sueltos) no graba nada
	zrun (300);
	chk ("sin SAVE, nada más", Files.nSaves == 2);

	printf (fails ? "%d fallos\n" : "todo OK\n", fails);
	return fails ? 1 : 0;
}
