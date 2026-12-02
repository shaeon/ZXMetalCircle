// Snapshots del TC2048 (paso T1c, ver guia-timex.md), como los de Fuse
// (libspectrum z80.c y szx.c):
//
//  - .Z80: hardware 14 y el último OUT al puerto FF en el byte 36; al
//    cargarlo, el modelo y el modo de vídeo vuelven.
//  - .SZX: máquina 8 y el bloque SCLD (F4 y FF).
//  - Un .Z80 de 48K con el Interface 1 paginado (0xFF en el byte 36) se carga
//    en el TC2048 sin tocar el SCLD.
//  - Uno del TC2048 sin su ROM se carga en el 48K.
//  - El ratón Kempston también funciona en el TC2048 con otro joystick (con
//    el Kempston, su joystick de serie tiene el puerto).
//
//   (con las mismas FLAGS y CORE que las demás pruebas de la Action)
//   g++ $FLAGS -o timex_state_test timex_state_test.cpp $CORE roms_host.S
#include "testutil.h"
#include "snapshot.h"

static u8 Buffer[SNAPSHOT_MAX_SIZE];

int main (void)
{
	S = new CSpectrum (&kb, &tape);
	std::vector<u8> ROM = ReadFile (ROMDIR "tc2048.rom");
	if (ROM.size () != 0x4000) { chk ("tc2048.rom", false); return 1; }
	S->SetModelROM (ModelTC2048, ROM.data ());
	S->SetModel (ModelTC2048);
	S->Reset ();
	run (100);
	S->outPort (0x00FF, 0x06 | (2 << 3));
	S->poke8 (0x6000, 0x5A);

	// .Z80
	unsigned nSize = S->SaveState (0, Buffer, sizeof Buffer);
	chk (".Z80: hardware 14 y el puerto FF en el byte 36", nSize > 0 && Buffer[34] == 14 && Buffer[36] == 0x16);
	CSpectrum *T = new CSpectrum (&kb, &tape);
	T->SetModelROM (ModelTC2048, ROM.data ());
	T->SetModel (Model128K);
	chk (".Z80 cargado desde el 128K: TC2048, con su modo",
	     T->LoadState (Buffer, nSize, "t.z80") == 0 && T->GetModel () == ModelTC2048
	     && T->GetSCLDPortFF () == 0x16 && T->m_ULA.GetTimexMode () == 0x16 && T->peek8 (0x6000) == 0x5A);

	// .SZX
	nSize = S->SaveState (2, Buffer, sizeof Buffer);
	bool bChunk = false;
	for (unsigned i = 8; i + 10 <= nSize; i++)
	{
		if (memcmp (Buffer + i, "SCLD", 4) == 0 && Buffer[i + 4] == 2 && Buffer[i + 9] == 0x16)
		{
			bChunk = true;
		}
	}
	chk (".SZX: máquina 8 y el bloque SCLD", nSize > 0 && Buffer[6] == 8 && bChunk);
	T->SetModel (Model48K);
	chk (".SZX cargado desde el 48K: TC2048, con su modo",
	     T->LoadState (Buffer, nSize, "t.szx") == 0 && T->GetModel () == ModelTC2048 && T->GetSCLDPortFF () == 0x16);

	// .Z80 de 48K con el Interface 1 paginado, en el TC2048
	S->SetModel (Model48K);
	nSize = S->SaveState (0, Buffer, sizeof Buffer);
	Buffer[36] = 0xFF;
	T->SetModel (ModelTC2048);
	chk (".Z80 de 48K con 0xFF en el byte 36: en el TC2048, modo 0",
	     T->LoadState (Buffer, nSize, "t.z80") == 0 && T->GetModel () == ModelTC2048 && T->GetSCLDPortFF () == 0);

	// sin la ROM del TC2048
	S->SetModel (ModelTC2048);
	S->outPort (0x00FF, 0x06);
	nSize = S->SaveState (0, Buffer, sizeof Buffer);
	CSpectrum *U = new CSpectrum (&kb, &tape);
	U->SetModel (Model128K);
	chk (".Z80 del TC2048 sin su ROM: en el 48K",
	     U->LoadState (Buffer, nSize, "t.z80") == 0 && U->GetModel () == Model48K && U->m_ULA.GetTimexMode () == 0);

	// ratón Kempston
	kb.SetJoystickMode (JoystickCursor);
	kb.SetMousePresent (TRUE);
	chk ("ratón con otro joystick: 0xFADF es el ratón", S->inPort (0xFADF) == kb.ReadMouseButtons ());
	kb.SetJoystickMode (JoystickKempston);
	chk ("con el Kempston: el joystick de serie", S->inPort (0x001F) == kb.ReadKempston ());

	printf (fails == 0 ? "todo OK\n" : "%d FALLOS\n", fails);
	return fails != 0;
}
