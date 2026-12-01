// Pantallas .SCR en el navegador (paso T4 de los Timex, ver guia-timex.md),
// como Fuse (screenshot_scr_read):
//
//  - 6912 bytes: la pantalla normal, en la que se ve (también el banco 7 del
//    128K). Un Timex en otro modo vuelve a la normal.
//  - 12288: color extendido de los Timex (dibujo en 0x4000, atributos en
//    0x6000): un Timex pasa a ese modo; los demás, solo el dibujo (aviso).
//  - 12289: 512 de los Timex (pares en 0x4000, impares en 0x6000 y el byte
//    del puerto FF con la tinta): un Timex pasa al modo de 512 con ese color;
//    los demás, reducida a 256 (cada dos píxeles, juntos) con los colores
//    del modo de 512 (aviso).
//  - Otro tamaño: error, y no se toca nada.
//
//   (con las mismas FLAGS y CORE que las demás pruebas de la Action)
//   g++ $FLAGS -o scr_test scr_test.cpp $CORE roms_host.S
#include "testutil.h"
#include "filetypes.h"

static std::vector<u8> Pattern (unsigned nSize, u8 nSeed)
{
	std::vector<u8> v (nSize);
	for (unsigned i = 0; i < nSize; i++) v[i] = (u8) (i * 7 + nSeed);
	return v;
}

static bool Same (u16 nAddr, const u8 *p, unsigned n)
{
	for (unsigned i = 0; i < n; i++) if (S->peek8 (nAddr + i) != p[i]) return false;
	return true;
}

int main (void)
{
	S = new CSpectrum (&kb, &tape);
	std::vector<u8> TC = ReadFile (ROMDIR "tc2048.rom");
	if (TC.size () != 0x4000) { chk ("tc2048.rom", false); return 1; }
	S->SetModelROM (ModelTC2048, TC.data ());
	S->SetModel (Model48K);
	SetFileTypes (S->GetFileTypes ());
	chk (".scr es una pantalla", GetFileKind ("juego.SCR") == FileScreen && IsBrowserFile ("a.scr")
				     && IsWebLoadable ("a.scr") && IsZipLoadable ("a.scr"));

	boolean bError;
	std::vector<u8> Std = Pattern (6912, 1);
	chk ("48K, 6912: la pantalla", S->LoadScreen (Std.data (), 6912, &bError) == 0 && !bError
				       && Same (0x4000, Std.data (), 6912));

	std::vector<u8> Hi = Pattern (12288, 3);
	S->poke8 (0x5800, 0x47);
	chk ("48K, color extendido: solo el dibujo, con aviso",
	     S->LoadScreen (Hi.data (), 12288, &bError) != 0 && !bError && Same (0x4000, Hi.data (), 6144)
	     && S->peek8 (0x5800) == 0x47);

	std::vector<u8> Hires (12289, 0);
	Hires[0] = 0xC0;		// columna par: los dos primeros píxeles
	Hires[6144] = 0x03;		// columna impar: los dos últimos
	Hires[1] = 0x24;		// 00 10 01 00: los del medio
	Hires[12288] = 0x06 | (1 << 3);	// tinta azul
	chk ("48K, 512: reducida a 256, con aviso",
	     S->LoadScreen (Hires.data (), 12289, &bError) != 0 && !bError
	     && S->peek8 (0x4000) == 0x81 && S->peek8 (0x4001) == 0x60);
	chk ("y los colores del modo de 512 (tinta azul, papel amarillo, brillo)", S->peek8 (0x5800) == (0x40 | (6 << 3) | 1)
										 && S->peek8 (0x5AFF) == (0x40 | (6 << 3) | 1));

	std::vector<u8> Bad = Pattern (7000, 5);
	chk ("otro tamaño: error y no se toca", S->LoadScreen (Bad.data (), 7000, &bError) != 0 && bError
					       && S->peek8 (0x4000) == 0x81);

	// 128K con la pantalla en el banco 7
	S->SetModel (Model128K);
	S->outPort (0x7FFD, 0x08);
	S->LoadScreen (Std.data (), 6912, &bError);
	chk ("128K con la pantalla del banco 7: en el banco 7", memcmp (S->m_Mem.Bank (7), Std.data (), 6912) == 0);

	// Timex
	S->SetModel (ModelTC2048);
	S->LoadScreen (Hires.data (), 12289, &bError);
	chk ("TC2048, 512: los dos medios y el modo de 512 con su color",
	     !bError && S->peek8 (0x4000) == 0xC0 && S->peek8 (0x6000) == 0x03
	     && S->GetSCLDPortFF () == (0x06 | (1 << 3)));
	S->LoadScreen (Hi.data (), 12288, &bError);
	chk ("TC2048, color extendido: dibujo, atributos y su modo",
	     !bError && Same (0x4000, Hi.data (), 6144) && Same (0x6000, Hi.data () + 6144, 6144)
	     && (S->GetSCLDPortFF () & 0x07) == 0x02);
	S->LoadScreen (Std.data (), 6912, &bError);
	chk ("TC2048, 6912: vuelve a la pantalla normal", !bError && Same (0x4000, Std.data (), 6912)
						     && (S->GetSCLDPortFF () & 0x07) == 0);

	printf (fails == 0 ? "todo OK\n" : "%d FALLOS\n", fails);
	return fails != 0;
}
