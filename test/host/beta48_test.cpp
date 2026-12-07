// El Beta 128 en los 48K y 128K (beta128=, de cada modelo), como ESPectrum:
// TR-DOS entra al leer una instrucción en 0x3D00-0x3DFF con el BASIC de 48K
// puesto y sale en 0x4000 o más.
//
//  - Las listas: «1» son los 16K, 48K, 48ES, TK, 128K, 128ES y +2 (ni el
//    +2A/+3/+3e, ni los Timex, ni el Inves, ni el Pentagon, que lo lleva).
//  - Sin ponerlo, el 48K no tiene Beta 128; con él, sí, y el +2A nunca.
//  - Reset a TR-DOS en el 48K y en el 128K (la ROM 1): TR-DOS arranca y
//    escribe su registro de sistema (el puerto FF).
//  - En el 128K, con la ROM 0 (la del 128) puesta, 0x3D00 no lo pagina.
//  - .SZX: un 48K con el Beta 128 se lo pone a su modelo al cargarlo.
//
//   (con las mismas FLAGS y CORE que las demás pruebas de la Action)
//   g++ $FLAGS -o beta48_test beta48_test.cpp $CORE roms_host.S
//
#include "testutil.h"
#include "snapshot.h"
#include <string.h>

// Un JP 0x3D2F en 0x8000 (TR-DOS: un RET a 0x8003, donde hay un bucle)
static void JumpTo3D (void)
{
	S->m_Mem.Write (0x8000, 0xC3); S->m_Mem.Write (0x8001, 0x2F); S->m_Mem.Write (0x8002, 0x3D);
	S->m_Mem.Write (0x8003, 0x18); S->m_Mem.Write (0x8004, 0xFE);
	S->m_Mem.Write (0x9000, 0x03); S->m_Mem.Write (0x9001, 0x80);
	S->m_CPU.setRegSP (0x9000);
	S->m_CPU.setRegPC (0x8000);
}

int main (void)
{
	char List[64];
	unsigned nAll = ModelMaskFromList ("1", ModelCanBeta);
	ModelListFromMask (nAll, List, sizeof List, ModelCanBeta);
	chk ("lista «1»: los 48K y 128K, sin +2A, Pentagon, Timex ni Inves",
	     strcmp (List, "1") == 0 && (nAll & (1U << Model48K)) && (nAll & (1U << Model128K)) && (nAll & (1U << ModelPlus2))
	     && (nAll & (1U << ModelTK90X)) && !(nAll & (1U << ModelPlus2A)) && !(nAll & (1U << ModelPentagon))
	     && !(nAll & (1U << ModelTC2048)) && !(nAll & (1U << ModelInves)));
	ModelListFromMask (ModelMaskFromList ("48k,pentagon,plus3", ModelCanBeta), List, sizeof List, ModelCanBeta);
	chk ("lista: solo los que pueden («48k»)", strcmp (List, "48k") == 0);

	S = new CSpectrum (&kb, &tape);
	std::vector<u8> TRDOS = ReadFile (ROMDIR "trdos.rom");
	S->SetBeta128ROM (TRDOS.data ());
	S->SetModel (Model48K);
	S->Reset ();
	chk ("48K sin beta128: sin Beta 128", !S->HasBeta128 ());
	JumpTo3D ();
	run (1);
	chk ("y 0x3D2F es la ROM del 48K (no entra TR-DOS)", !S->IsTRDOSPaged () && S->m_CPU.getRegPC () != 0x8003);

	S->SetBeta128Models (1U << Model48K);
	chk ("con beta128=48k: el Beta 128", S->HasBeta128 ());
	S->ResetToTRDOS ();
	chk ("reset a TR-DOS en el 48K", S->IsTRDOSPaged () && memcmp (S->m_Mem.ReadChunk (0), TRDOS.data (), 0x2000) == 0);
	run (100);
	chk ("TR-DOS arranca y escribe su registro de sistema (puerto FF)", S->GetBeta128 ()->GetSystemRegister () != 0);
	JumpTo3D ();
	run (1);
	chk ("0x3D2F: entra y sale de TR-DOS (RET a 0x8003)", !S->IsTRDOSPaged () && S->m_CPU.getRegPC () >= 0x8003 && S->m_CPU.getRegPC () <= 0x8004);

	// .SZX de un 48K con el Beta 128
	static u8 Buffer[SNAPSHOT_MAX_SIZE];
	unsigned nSize = S->SaveState (2, Buffer, sizeof Buffer);
	CSpectrum *U = new CSpectrum (&kb, &tape);
	U->SetBeta128ROM (TRDOS.data ());
	U->SetModel (Model48K);
	chk (".SZX de un 48K con Beta 128: se lo pone al 48K", U->LoadState (Buffer, nSize, "f.szx") == 0
	     && U->GetModel () == Model48K && U->HasBeta128 () && U->GetBeta128Models () == (1U << Model48K));

	// 128K: con la ROM 1 (el BASIC de 48K)
	S->SetModel (Model128K);
	S->Reset ();
	chk ("el 128K, sin ponerlo, no", !S->HasBeta128 ());
	S->SetBeta128Models (nAll);
	chk ("con «1», el 128K sí", S->HasBeta128 ());
	S->ResetToTRDOS ();
	chk ("reset a TR-DOS en el 128K: la ROM 1", S->IsTRDOSPaged () && (S->m_Mem.GetPort7FFD () & 0x10));
	run (100);
	chk ("TR-DOS arranca en el 128K", S->IsTRDOSPaged () || S->GetBeta128 ()->GetSystemRegister () != 0);
	S->Reset ();
	run (50);
	S->outPort (0x7FFD, 0x00);			// la ROM 0 (la del 128)
	JumpTo3D ();
	run (1);
	chk ("con la ROM 0, 0x3D2F no entra en TR-DOS", !S->IsTRDOSPaged () && S->m_CPU.getRegPC () != 0x8003);

	S->SetModelROM (ModelPlus2A, LoadROM ("plus2a", 4));
	S->SetModel (ModelPlus2A);
	chk ("el +2A, nunca", S->GetModel () == ModelPlus2A && !S->HasBeta128 ());
	std::vector<u8> PROM = ReadFile (ROMDIR "pentagon.rom");
	S->SetModelROM (ModelPentagon, PROM.data ());
	S->SetBeta128Models (0);
	S->SetModel (ModelPentagon);
	chk ("el Pentagon, siempre (sin beta128=)", S->HasBeta128 ());

	printf ("%s\n", fails ? "HAY FALLOS" : "todo bien");
	return fails ? 1 : 0;
}
