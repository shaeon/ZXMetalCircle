// ZX Spectrum+ español (Investrónica, 1985), con roms/48es.rom: el Spectrum+
// de Sinclair (Issue 6A) con la ROM de 48K traducida. Es un 48K en todo lo
// demás:
//
//  - Arranca con su ROM (los mensajes de error en castellano).
//  - Tiempos, contención y nieve del 48K.
//  - Snapshots de 48K: se cargan en él si es el modelo puesto; se graban
//    como 48K (.z80 hardware 0, .SZX 1).
//  - La memoria LEC funciona como en el 48K.
//
//   (con las mismas FLAGS y CORE que las demás pruebas de la Action)
//   g++ $FLAGS -o spectrum48es_test spectrum48es_test.cpp $CORE roms_host.S
#include "testutil.h"
#include "snapshot.h"
#include <string.h>

int main (void)
{
	S = new CSpectrum (&kb, &tape);
	std::vector<u8> ROM = ReadFile (ROMDIR "48es.rom");
	chk ("48es.rom de 16 KB", ROM.size () == 0x4000);
	if (ROM.size () != 0x4000) return 1;
	S->SetModelROM (Model48KEs, ROM.data ());
	chk ("disponible con su ROM", S->IsModelAvailable (Model48KEs));
	S->SetModel (Model48KEs);
	chk ("el modelo es el Spectrum+ español", S->GetModel () == Model48KEs);
	chk ("con los tiempos del 48K", S->GetTiming ()->nTstatesFrame == 69888
				     && S->GetTiming ()->CodeModel == CodeModel48K);

	// su ROM: los mensajes en castellano
	char Msg[13];
	for (unsigned i = 0; i < 12; i++) Msg[i] = (char) (S->peek8 (0x1397 + i) & 0x7F);
	Msg[12] = '\0';
	chk ("la ROM puesta es la española («NEXT SIN FOR»)", strcmp (Msg, "NEXT SIN FOR") == 0);
	chk ("y no se puede escribir en ella", (S->poke8 (0x1395, 0), S->peek8 (0x1395) == ROM[0x1395]));

	S->Reset ();
	run (200);
	bool bText = false;
	for (u16 a = 0x50E0; a < 0x5100 && !bText; a++) bText = S->peek8 (a) != 0;
	chk ("arranca (el © abajo en la pantalla)", bText);

	// contención: la del 48K (el Inves no tiene)
	chk ("con contención (la del 48K)", S->m_ULA.Delay (14335) != 0 || S->m_ULA.Delay (14336) != 0);

	// snapshots
	static u8 Buffer[SNAPSHOT_MAX_SIZE];
	unsigned nSize = S->SaveState (0, Buffer, sizeof Buffer);
	chk ("se graba como 48K (.z80, hardware 0)", nSize > 34 && Buffer[34] == 0);
	CSpectrum *T = new CSpectrum (&kb, &tape);
	T->SetModelROM (Model48KEs, ROM.data ());
	T->SetModel (Model48KEs);
	chk ("snapshot .z80 de 48K en el Spectrum+ español: se queda en él",
	     nSize > 0 && T->LoadState (Buffer, nSize, "f.z80") == 0 && T->GetModel () == Model48KEs);
	T->SetModel (Model128K);
	T->LoadState (Buffer, nSize, "f.z80");
	chk ("y en otro modelo, en el 48K", T->GetModel () == Model48K);

	printf (fails == 0 ? "todo OK\n" : "%d FALLOS\n", fails);
	return fails != 0;
}
