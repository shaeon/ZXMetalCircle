// Pentagon 128 (fase P0 de guia-pentagon.md), con roms/pentagon.rom (128p-0
// con el menú y 128p-1, las de MAME, ZEsarUX y ESPectrum):
//
//  - 3,5 MHz, 224 T por línea, 320 líneas: 71680 T (20480 us por cuadro).
//  - Sin contención y sin nieve. Los puertos libres dan FF; con la
//    modificación «puerto #FF» (pentff=1), el FF da el atributo que se pinta.
//  - Paginación del 128K (7FFD, con bloqueo) y AY.
//  - Arranca con su ROM (el menú del Pentagon).
//  - Snapshots: .z80 con hardware 9 y .SZX con la máquina 7; uno de 128K
//    cargado con el Pentagon puesto se queda en el Pentagon.
//
//   (con las mismas FLAGS y CORE que las demás pruebas de la Action)
//   g++ $FLAGS -o pentagon_test pentagon_test.cpp $CORE roms_host.S
#include "testutil.h"
#include "snapshot.h"
#include <string.h>
#include <stdlib.h>
#include <algorithm>

int main (void)
{
	S = new CSpectrum (&kb, &tape);
	std::vector<u8> ROM = ReadFile (ROMDIR "pentagon.rom");
	chk ("pentagon.rom de 32 KB", ROM.size () == 0x8000);
	if (ROM.size () != 0x8000) return 1;
	S->SetModelROM (ModelPentagon, ROM.data ());
	chk ("disponible con su ROM", S->IsModelAvailable (ModelPentagon));
	S->SetModel (ModelPentagon);
	chk ("el modelo es el Pentagon", S->GetModel () == ModelPentagon);
	const TMachineTiming *T = S->GetTiming ();
	chk ("3,5 MHz y 71680 T por cuadro (20480 us)",
	     T->nClockFreq == 3500000 && T->nTstatesFrame == 71680
	     && (u64) T->nTstatesFrame * 1000000 / T->nClockFreq == 20480);

	// sin contención en todo el cuadro
	bool bNoDelay = true;
	for (int t = 0; t < T->nTstatesFrame; t++)
	{
		bNoDelay = bNoDelay && S->m_ULA.Delay (t) == 0;
	}
	chk ("sin contención", bNoDelay);

	// arranca: el menú del Pentagon (la pantalla no está vacía)
	S->Reset ();
	run (150);
	unsigned nInk = 0;
	for (u16 a = 0x4000; a < 0x5800; a++) nInk += S->peek8 (a) != 0;
	chk ("arranca con su ROM (algo en la pantalla)", nInk > 100);
	chk ("la ROM puesta es la del Pentagon (ROM 0)", S->peek8 (0x0000) == ROM[0] && S->peek8 (0x0001) == ROM[1]);

	// paginación del 128K: página 3 arriba, ROM 1, y el bloqueo
	S->outPort (0x7FFD, 0x13);
	S->poke8 (0xC000, 0x5A);
	S->outPort (0x7FFD, 0x10);
	chk ("7FFD: otra página arriba", S->peek8 (0xC000) != 0x5A || S->peek8 (0xC001) != 0x5A);
	S->outPort (0x7FFD, 0x13);
	chk ("7FFD: la página 3 vuelve", S->peek8 (0xC000) == 0x5A);
	chk ("7FFD: ROM 1 (la del 48)", S->peek8 (0x0000) == ROM[0x4000]);
	S->outPort (0x7FFD, 0x33);		// bloqueo
	S->outPort (0x7FFD, 0x00);
	chk ("7FFD: bloqueada (bit 5)", S->peek8 (0xC000) == 0x5A);
	S->Reset ();
	run (20);

	// AY
	S->outPort (0xFFFD, 0);
	S->outPort (0xBFFD, 0x55);
	S->outPort (0xFFFD, 0);
	chk ("AY: se escribe y se lee el registro 0", S->inPort (0xFFFD) == 0x55);

	// puerto FF: de fábrica, FF (la memoria de vídeo va detrás de un
	// registro); con la modificación «puerto #FF» (pentff=1), el atributo de
	// la celda que se pinta (4 T cada una) y FF en el borde. Los demás puertos
	// libres, FF siempre.
	S->outPort (0x7FFD, 0x00);
	for (int i = 0; i < 0x1B00; i++) S->poke8 (0x4000 + i, 0xAA);
	S->poke8 (0x5800, 0x03); S->poke8 (0x5801, 0x04);	// atributos de la fila 0
	// (inPort lee al final del ciclo de E/S, 4 T después; como en ESPectrum,
	// la lectura cae 3 T después del primer byte del papel)
	int t0 = T->nFirstScrByte + T->nOutOffset - 4;
	bool bFF = true;
	for (int t = t0 - 8; t < t0 + 256; t++)
	{
		S->m_nTstates = t;
		bFF = bFF && S->inPort (0x40FF) == 0xFF && S->inPort (0x40FB) == 0xFF;
	}
	chk ("de fábrica: el puerto FF y los libres dan FF, también en el papel", bFF && !S->GetPentagonPortFF ());
	S->SetPentagonPortFF (TRUE);
	const u8 Expected[10] = {0x03, 0x03, 0x03, 0x03, 0x04, 0x04, 0x04, 0x04, 0xAA, 0xAA};
	bool bAttr = true;
	for (int i = 0; i < 10; i++)
	{
		S->m_nTstates = t0 + i;
		bAttr = bAttr && S->inPort (0x40FF) == Expected[i];
	}
	chk ("con la modificación: el atributo de cada celda (4 T)", bAttr);
	S->m_nTstates = t0 - 1;
	chk ("antes del papel de la fila, FF", S->inPort (0x40FF) == 0xFF);
	S->m_nTstates = t0 + 128;
	chk ("en el borde de la derecha, FF", S->inPort (0x40FF) == 0xFF);
	S->m_nTstates = t0 - 224;
	chk ("en el borde de arriba, FF", S->inPort (0x00FF) == 0xFF);
	bFF = true;
	for (int t = t0; t < t0 + 128; t++)
	{
		S->m_nTstates = t;
		bFF = bFF && S->inPort (0x40FB) == 0xFF && S->inPort (0x40F7) == 0xFF;
	}
	chk ("con la modificación, los demás puertos libres siguen en FF", bFF);
	S->SetPentagonPortFF (FALSE);

	// snapshots
	static u8 Buffer[SNAPSHOT_MAX_SIZE];
	S->outPort (0x7FFD, 0x13);
	S->poke8 (0xC000, 0xA5);
	unsigned nSize = S->SaveState (0, Buffer, sizeof Buffer);
	chk (".z80: hardware 9 (Pentagon)", nSize > 34 && Buffer[34] == 9);
	CSpectrum *U = new CSpectrum (&kb, &tape);
	U->SetModelROM (ModelPentagon, ROM.data ());
	U->SetModel (Model48K);
	chk (".z80 del Pentagon: carga en el Pentagon", U->LoadState (Buffer, nSize, "f.z80") == 0
							&& U->GetModel () == ModelPentagon);
	chk (".z80 del Pentagon: su página 3", U->peek8 (0xC000) == 0xA5);
	nSize = S->SaveState (2, Buffer, sizeof Buffer);
	chk (".SZX: máquina 7 (Pentagon 128)", nSize > 6 && Buffer[6] == 7);
	U->SetModel (Model48K);
	chk (".SZX del Pentagon: carga en el Pentagon", U->LoadState (Buffer, nSize, "f.szx") == 0
							 && U->GetModel () == ModelPentagon);

	// uno de 128K con el Pentagon puesto: en el Pentagon; con otro, en el 128K
	CSpectrum *V = new CSpectrum (&kb, &tape);
	V->SetModel (Model128K);
	V->Reset ();
	run (1);
	unsigned n128 = V->SaveState (0, Buffer, sizeof Buffer);
	U->SetModel (ModelPentagon);
	chk ("uno de 128K con el Pentagon puesto: se queda en el Pentagon",
	     U->LoadState (Buffer, n128, "f.z80") == 0 && U->GetModel () == ModelPentagon);
	U->SetModel (Model48K);
	chk ("y con otro modelo, en el 128K", U->LoadState (Buffer, n128, "f.z80") == 0 && U->GetModel () == Model128K);

	// Pentagon 512: 32 bancos; los bits 6 y 7 del 7FFD son los bits 3 y 4 del
	// banco (como Fuse). Bad Apple 512 escribe 0x50-0x57, 0x90-0x97 y 0xD0-0xD7.
	chk ("Pentagon 512: con la ROM del 128", S->IsModelAvailable (ModelPentagon512));
	S->SetModel (ModelPentagon512);
	S->Reset ();
	run (5);
	chk ("es el 512, con sus tiempos", S->GetModel () == ModelPentagon512
	     && S->m_pTiming->nTstatesFrame == 71680);
	for (unsigned b = 0; b < 32; b++)
	{
		S->outPort (0x7FFD, (b & 7) | ((b & 0x18) << 3));
		S->poke8 (0xC000, 0x40 + b);
		S->poke8 (0xFFFF, 0x80 + b);
	}
	bool bBanks = true;
	for (unsigned b = 0; b < 32; b++)
	{
		S->outPort (0x7FFD, (b & 7) | ((b & 0x18) << 3));
		bBanks = bBanks && S->peek8 (0xC000) == 0x40 + b && S->peek8 (0xFFFF) == 0x80 + b
			 && S->m_Mem.GetPagedBank () == b;
	}
	chk ("32 bancos distintos en C000 (bits 0-2, 6 y 7 del 7FFD)", bBanks);
	S->outPort (0x7FFD, 0x00);
	chk ("4000 y 8000: los bancos 5 y 2 de siempre", S->peek8 (0x4000) == S->m_Mem.Bank (5)[0]
	     && S->peek8 (0x8000) == S->m_Mem.Bank (2)[0] && S->m_Mem.Bank (5)[0] == 0x45 && S->m_Mem.Bank (2)[0] == 0x42);
	S->outPort (0x7FFD, 0xC8);			// bit 3: pantalla en el 7, aunque estén los bits 6 y 7
	chk ("pantalla: el banco 5 o el 7 (los bits 6 y 7 no cuentan)", S->m_Mem.m_pScreenPage == S->m_Mem.Bank (7));
	S->outPort (0x7FFD, 0x20 | 0x41);		// banco 9 y bloqueo
	S->outPort (0x7FFD, 0x83);
	chk ("el bit 5 bloquea el puerto (también los bits 6 y 7)", S->m_Mem.GetPagedBank () == 9);
	S->Reset ();
	run (5);
	S->outPort (0x7FFD, 0x07 | 0xC0);		// banco 31
	chk ("tras el reset se desbloquea; banco 31", S->m_Mem.GetPagedBank () == 31 && S->peek8 (0xC000) == 0);
	S->poke8 (0xC000, 0x5F);
	S->outPort (0x7FFD, 0x07);
	S->poke8 (0xC000, 0x07);
	S->outPort (0x7FFD, 0x41);
	S->poke8 (0xC000, 0x49);

	// en el 128 los bits 6 y 7 no hacen nada (por eso Bad Apple 512 sale mal)
	CSpectrum *W = new CSpectrum (&kb, &tape);
	W->SetModelROM (ModelPentagon, ROM.data ());
	W->SetModel (ModelPentagon);
	W->outPort (0x7FFD, 0x47);
	chk ("Pentagon 128: 0x47 es el banco 7", W->m_Mem.GetPagedBank () == 7);

	// snapshots del 512: solo en .SZX (máquina 13 y 32 bloques RAMP)
	S->outPort (0x7FFD, 0xC7);
	chk ("512: el .z80 y el .SNA no se graban (no caben)", S->SaveState (0, Buffer, sizeof Buffer) == 0
	     && S->SaveState (1, Buffer, sizeof Buffer) == 0);
	nSize = S->SaveState (2, Buffer, sizeof Buffer);
	chk (".SZX: máquina 13 (Pentagon 512)", nSize > 32 * 0x4000 && Buffer[6] == 13);
	U->SetModel (Model48K);
	chk (".SZX del 512: carga en el 512, con el banco 31 en C000",
	     U->LoadState (Buffer, nSize, "f.szx") == 0 && U->GetModel () == ModelPentagon512
	     && U->m_Mem.GetPagedBank () == 31 && U->peek8 (0xC000) == 0x5F
	     && U->m_Mem.Bank (7)[0] == 0x07 && U->m_Mem.Bank (9)[0] == 0x49);
	U->SetModel (ModelPentagon512);
	n128 = V->SaveState (0, Buffer, sizeof Buffer);
	chk ("uno de 128K con el 512 puesto: se queda en el 512",
	     U->LoadState (Buffer, n128, "f.z80") == 0 && U->GetModel () == ModelPentagon512);
	nSize = S->SaveState (2, Buffer, sizeof Buffer);
	CSpectrum *X = new CSpectrum (&kb, &tape);
	X->SetModel (Model48K);
	chk ("el .SZX del 512 sin la ROM del Pentagon: en el 128K",
	     X->LoadState (Buffer, nSize, "f.szx") == 0 && X->GetModel () == Model128K);

	// Pentagon 1024SL v2.2 (como Fuse, MiSTer y Xpeccy): 64 bancos; el bit 5 del
	// 7FFD es el bit 5 del banco (no bloquea) salvo en el modo 128K (bit 2 del
	// EFF7); el 7FFD como el del 128 y el EFF7 sin bloqueo (MiSTer y Xpeccy);
	// el EFF7: bit 3, la RAM 0 en 0000; bit 0, 16 colores
	chk ("Pentagon 1024: con la ROM del 128", S->IsModelAvailable (ModelPentagon1024));
	S->SetModel (ModelPentagon1024);
	S->Reset ();
	run (5);
	chk ("es el 1024, con sus tiempos y 64 bancos", S->GetModel () == ModelPentagon1024
	     && S->m_pTiming->nTstatesFrame == 71680 && S->m_Mem.GetRAMBanks () == 64);
	for (unsigned b = 0; b < 64; b++)
	{
		S->outPort (0x7FFD, (b & 7) | ((b & 0x18) << 3) | (b & 0x20));
		S->poke8 (0xC000, b);
	}
	bBanks = true;
	for (unsigned b = 0; b < 64; b++)
	{
		S->outPort (0x7FFD, (b & 7) | ((b & 0x18) << 3) | (b & 0x20));
		bBanks = bBanks && S->peek8 (0xC000) == b && S->m_Mem.GetPagedBank () == b;
	}
	chk ("64 bancos en C000 (bits 0-2, 6, 7 y 5 del 7FFD); el bit 5 no bloquea", bBanks && !S->m_Mem.IsPagingLocked ());
	S->outPort (0x7FFD, 0x00);
	S->outPort (0x3FFD, 0x03);			// sin A14: también (OUT (#FD) del 128)
	chk ("el 7FFD, como el del 128 (sin A14, como MiSTer y Xpeccy)", S->m_Mem.GetPagedBank () == 3);
	S->outPort (0x7FFD, 0x00);
	S->outPort (0xEFF7, 0x04);			// modo 128K
	S->outPort (0x7FFD, 0x23);
	S->outPort (0x7FFD, 0x05);
	chk ("modo 128K (bit 2 del EFF7): el bit 5 bloquea y no cuenta para el banco",
	     S->m_Mem.IsPagingLocked () && S->m_Mem.GetPagedBank () == 3);
	S->outPort (0xEFF7, 0x00);
	chk ("el EFF7 se escribe aunque esté bloqueado (MiSTer y Xpeccy): vuelve al modo de 1 MB",
	     S->m_Mem.GetPortEFF7 () == 0x00 && !S->m_Mem.IsPagingLocked ());
	S->Reset ();
	run (5);
	chk ("el reset lo deja en el modo de 1 MB, sin bloquear", S->m_Mem.GetPortEFF7 () == 0 && !S->m_Mem.IsPagingLocked ());
	u8 nROM0 = S->peek8 (0x0000);
	S->m_Mem.Bank (0)[0] = (u8) ~nROM0;
	S->outPort (0xEFF7, 0x08);
	S->poke8 (0x0001, 0x5A);
	chk ("bit 3 del EFF7: la RAM 0 en 0000, que se escribe", S->peek8 (0x0000) == (u8) ~nROM0
	     && S->m_Mem.Bank (0)[1] == 0x5A);
	S->outPort (0xEFF7, 0x00);
	chk ("y sin él, la ROM", S->peek8 (0x0000) == nROM0);

	// 16 colores: cada byte, dos píxeles (tinta + brillo, papel + flash); la
	// celda, de la página 4, la 5, la 4 + 0x2000 y la 5 + 0x2000
	S->m_Mem.Bank (4)[0] = 0x0A;			// rojo, azul
	S->m_Mem.Bank (5)[0] = 0x47;			// blanco con brillo, negro
	S->m_Mem.Bank (4)[0x2000] = 0x80 | (6 << 3) | 4;	// verde, amarillo con brillo
	S->m_Mem.Bank (5)[0x2000] = 0x45;		// cian con brillo, negro
	S->outPort (0xEFF7, 0x01);
	run (2);
	const TPixel *pCell = &S->m_ULA.GetScreen ()[S->m_ULA.m_BufAddr[0]];
	const unsigned Expect[8] = {2, 1, 15, 0, 4, 14, 13, 0};
	bool b16 = true;
	for (unsigned i = 0; i < 8; i++)
	{
		b16 = b16 && pCell[i] == S->m_ULA.GetStdColor (Expect[i]);
	}
	chk ("16 colores: los 8 píxeles de la primera celda", b16 && S->m_ULA.GetPentagon16Page () == S->m_Mem.Bank (4));
	S->outPort (0x7FFD, 0x08);
	chk ("con la pantalla en el 7, las páginas 6 y 7", S->m_ULA.GetPentagon16Page () == S->m_Mem.Bank (6));
	S->outPort (0x7FFD, 0x00);
	S->outPort (0xEFF7, 0x00);
	run (2);
	chk ("sin el bit 0, la pantalla normal", S->m_ULA.GetPentagon16Page () == 0
	     && pCell[0] == S->m_ULA.GetStdColor ((S->m_Mem.Bank (5)[0x1800] >> 3) & 0x0F)
	     );

	// snapshots del 1024: .SZX, máquina 14, 64 bloques y el EFF7 en el sitio
	// del 1FFD (como Fuse)
	S->outPort (0x7FFD, 0x27);			// banco 39
	S->poke8 (0xC000, 39);
	S->outPort (0xEFF7, 0x09);
	nSize = S->SaveState (2, Buffer, sizeof Buffer);
	chk ("1024: .SZX con la máquina 14; ni .z80 ni .SNA", nSize > 64 * 0x4000 && Buffer[6] == 14
	     && S->SaveState (0, Buffer + nSize, sizeof Buffer - nSize) == 0);
	U->SetModel (Model48K);
	chk (".SZX del 1024: carga en el 1024 con su banco y su EFF7",
	     U->LoadState (Buffer, nSize, "f.szx") == 0 && U->GetModel () == ModelPentagon1024
	     && U->m_Mem.GetPagedBank () == 39 && U->peek8 (0xC000) == 39 && U->m_Mem.GetPortEFF7 () == 0x09
	     && U->m_ULA.GetPentagon16Page () == U->m_Mem.Bank (4));
	U->SetModel (ModelPentagon1024);
	V->outPort (0x7FFD, 0x31);			// 48 BASIC, banco 1 y bloqueado
	n128 = V->SaveState (0, Buffer, sizeof Buffer);
	chk ("uno de 128K con el 1024 puesto: en el 1024, en su modo 128K (el bit 5 bloquea)",
	     U->LoadState (Buffer, n128, "f.z80") == 0 && U->GetModel () == ModelPentagon1024
	     && U->m_Mem.GetPortEFF7 () == 0x04 && U->m_Mem.GetPagedBank () == 1 && U->m_Mem.IsPagingLocked ());

	// La Gluk (roms/gluk.rom, 6.61) en el 512 y el 1024: el reset deja puesta la
	// señal DOS y, con el bit 4 del 7FFD a 0, se ve la Gluk; con él a 1, TR-DOS;
	// al salir (fuera de la ROM), las de siempre. Con «Arranque: menú del
	// Pentagon» o en el 128, el menú.
	std::vector<u8> TRDOS = ReadFile (ROMDIR "trdos.rom"), Gluk = ReadFile (ROMDIR "gluk.rom");
	chk ("gluk.rom de 16 KB", Gluk.size () == 0x4000);
	S->SetBeta128ROM (TRDOS.data ());
	S->SetGlukROM (Gluk.data ());
	S->SetModel (ModelPentagon1024);
	S->Reset ();
	chk ("1024 con la Gluk: el reset arranca en ella", S->IsGlukActive () && S->IsTRDOSPaged ()
	     && memcmp (S->m_Mem.ReadChunk (0), Gluk.data (), 0x2000) == 0);
	S->outPort (0x7FFD, 0x10);
	chk ("con el bit 4 a 1, TR-DOS", memcmp (S->m_Mem.ReadChunk (0), TRDOS.data (), 0x2000) == 0);
	run (50);
	chk ("y la Gluk sigue con su menú (sin salir de la ROM ni colgarse)", S->GetModel () == ModelPentagon1024);
	S->SetModel (ModelPentagon512);
	S->Reset ();
	chk ("en el 512, también", S->IsTRDOSPaged () && memcmp (S->m_Mem.ReadChunk (0), Gluk.data (), 0x2000) == 0);
	S->SetGluk (false);
	S->Reset ();
	chk ("Arranque: menú del Pentagon: sin la Gluk", !S->IsGlukActive () && !S->IsTRDOSPaged ()
	     && memcmp (S->m_Mem.ReadChunk (0), ROM.data (), 0x2000) == 0);
	S->SetGluk (true);
	S->SetModel (ModelPentagon);
	S->Reset ();
	chk ("en el Pentagon 128, nunca", !S->IsGlukActive () && !S->IsTRDOSPaged ());
	S->SetModel (ModelPentagon1024);
	S->Reset ();
	n128 = V->SaveState (0, Buffer, sizeof Buffer);
	chk ("un snapshot cargado en el 1024 con la Gluk no se queda en ella",
	     S->LoadState (Buffer, n128, "f.z80") == 0 && !S->IsTRDOSPaged ()
	     && memcmp (S->m_Mem.ReadChunk (0), Gluk.data (), 0x2000) != 0);

	// Borde del Pentagon como ESPectrum: cambia en cualquier t-state (2
	// píxeles) y un OUT en t (después del primer ciclo de E/S) pinta desde el
	// t + 1, con el píxel 0 del borde en la columna 67 de la línea
	auto FirstRed = [&] (int nLine, int nCol) -> int
	{
		S->SetModel (ModelPentagon);
		S->Reset ();
		run (1);
		S->m_ULA.StartFrame ();
		S->m_nTstates = 10;
		S->outPort (0x00FE, 0);
		S->m_nTstates = nLine * 224 + nCol - 1;	// (PreIO: +1)
		S->outPort (0x00FE, 2);
		S->m_ULA.EndFrame (2);
		const TPixel *pRow = S->m_ULA.GetScreen () + (nLine - (80 - BORDER_TOP)) * SCREEN_WIDTH;
		TPixel Red = S->m_ULA.BorderColor (2);
		for (int x = 0; x < SCREEN_WIDTH; x++)
		{
			if (pRow[x] == Red)
			{
				return x - BORDER_LEFT;
			}
		}
		return -9999;
	};
	int nX1 = FirstRed (60, 100), nX2 = FirstRed (60, 101), nX3 = FirstRed (60, 102);
	printf ("borde: OUT en la columna 100 -> x %d, 101 -> %d, 102 -> %d\n", nX1, nX2, nX3);
	chk ("borde: de 2 en 2 píxeles (un t-state)", nX2 == nX1 + 2 && nX3 == nX1 + 4);
	chk ("borde: el color nuevo desde t + 1, con el píxel 0 en la columna 67 (ESPectrum)",
	     nX1 == 2 * (100 + 1 - 67));

	// Covox (covox=): el DAC de 8 bits en el puerto FB; suena en los dos
	// lados y va en el .SZX (bloque COVX, como Fuse)
	auto Peak = [&] (u8 nValue) -> int
	{
		S->m_Audio.ClearBuffer ();
		S->m_nTstates = 100;
		S->outPort (0x00FB, nValue);
		S->m_Audio.AdvanceTo (S->m_pTiming->nTstatesFrame);
		S->m_Audio.EndFrame (S->m_pTiming->nTstatesFrame);
		int nMax = 0;
		for (unsigned k = 0; k < S->m_Audio.GetFrameCount () * 2; k++)
		{
			nMax = std::max (nMax, abs ((int) S->m_Audio.GetBuffer ()[k]));
		}
		return nMax;
	};
	S->SetModel (ModelPentagon);
	S->Reset ();
	run (5);
	int nQuiet = Peak (0x80);
	int nOff = Peak (0xFF);
	S->SetCovox (TRUE);
	Peak (0x80);
	int nOn = Peak (0xFF);
	printf ("Covox: callado %d, sin él %d, con él %d\n", nQuiet, nOff, nOn);
	chk ("Covox: sin la opción, el FB no suena", nOff <= nQuiet + 50);
	chk ("Covox: con ella, sí (en los dos lados)", nOn > nQuiet + 1000 && S->m_nCovoxValue == 0xFF);
	{
		static u8 Buf[SNAPSHOT_MAX_SIZE];
		unsigned nSz = S->SaveState (2, Buf, sizeof Buf);
		S->SetCovox (FALSE);
		chk (".SZX con COVX: vuelve el Covox con su valor",
		     S->LoadState (Buf, nSz, "c.szx") == 0 && S->GetCovox () && S->m_nCovoxValue == 0xFF);
		S->SetCovox (FALSE);
	}

	// Turbo del 1024 (pentturbo=, el interruptor; bit 4 del EFF7 a 0 lo pone
	// en marcha, como Xpeccy y Unreal Speccy): la CPU a 7 MHz con el cuadro a
	// 3,5 MHz. Un bucle DI / INC HL / JR (18 T por vuelta) cuenta las vueltas
	// de un cuadro
	auto Loops = [&] (u8 nEFF7) -> unsigned
	{
		S->outPort (0xEFF7, nEFF7);
		S->m_Mem.Write (0x8000, 0xF3); S->m_Mem.Write (0x8001, 0x23);
		S->m_Mem.Write (0x8002, 0x18); S->m_Mem.Write (0x8003, 0xFD);
		S->m_CPU.setRegPC (0x8000);
		run (1);
		S->m_CPU.setRegHL (0);
		run (1);
		return S->m_CPU.getRegHL ();
	};
	S->SetModel (ModelPentagon1024);
	S->Reset ();
	unsigned nNormal = Loops (0x10);
	chk ("sin el interruptor: 3,5 MHz (71680 / 18 vueltas)", !S->IsCPUTurbo () && nNormal >= 3980 && nNormal <= 3983
	     && Loops (0x00) == nNormal);
	S->SetPentagonTurbo (TRUE);
	unsigned nTurbo = Loops (0x00);
	chk ("con él y el bit 4 a 0: 7 MHz, el doble de vueltas", S->IsCPUTurbo () && nTurbo >= 2 * nNormal - 2 && nTurbo <= 2 * nNormal + 2);
	chk ("el bit 4 a 1 lo quita", Loops (0x10) == nNormal && !S->IsCPUTurbo ());
	S->outPort (0xEFF7, 0x00);
	S->Reset ();
	chk ("el reset pone el EFF7 a 0: con el interruptor, turbo", S->IsCPUTurbo ());
	S->SetModel (ModelPentagon512);
	S->Reset ();
	chk ("el 512, sin turbo", !S->IsCPUTurbo ());
	S->SetPentagonTurbo (FALSE);

	printf (fails == 0 ? "todo OK\n" : "%d FALLOS\n", fails);
	return fails != 0;
}
