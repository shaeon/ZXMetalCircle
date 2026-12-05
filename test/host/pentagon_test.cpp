// Pentagon 128 (fase P0 de guia-pentagon.md), con roms/pentagon.rom (128p-0
// con el menú y 128p-1, las de MAME, ZEsarUX y ESPectrum):
//
//  - 3,5 MHz, 224 T por línea, 320 líneas: 71680 T (20480 us por cuadro).
//  - Sin contención, sin nieve y sin bus flotante (los puertos libres, FF).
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

	// sin bus flotante: un puerto libre con A0 = 1 da FF, también en el papel
	// (en el 48K y el 128K daría lo que lee la ULA)
	bool bFF = true;
	for (int t = T->nFirstScrByte; t < T->nFirstScrByte + 128; t++)
	{
		S->m_nTstates = t;
		bFF = bFF && S->inPort (0x40FF) == 0xFF;
	}
	chk ("sin bus flotante (FF en el papel)", bFF);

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

	printf (fails == 0 ? "todo OK\n" : "%d FALLOS\n", fails);
	return fails != 0;
}
