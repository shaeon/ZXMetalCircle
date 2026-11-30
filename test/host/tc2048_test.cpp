// Timex Computer 2048 (paso T1a, ver guia-timex.md), con roms/tc2048.rom: lo
// que hace su SCLD en lugar de la ULA (Fuse, notas de tc2048_tech_notes.txt):
//
//  - Arranca (su ROM es la del 48K con 7 bytes cambiados).
//  - Puerto FF: se guarda y se lee lo último escrito; el bit 6 anula la INT.
//  - Puerto F4: se guarda y se lee (la paginación, en el TC2068).
//  - FE decodificado entero: un OUT a otro puerto par no cambia el borde, y
//    leer otro puerto par no lee el teclado. Al leer el FE, bits 5 y 7 a 0.
//  - Kempston integrado (A5 = 0), aunque no se haya elegido ese joystick.
//  - Sin bus flotante (FF) y sin ULAplus (otro chip).
//  - Contención desde 14320 y el papel 15 t-states antes que en el 48K
//    (y la ULA dibuja todo el papel).
//  - Un snapshot de 48K se carga en el TC2048 si es el modelo puesto.
//
//   (con las mismas FLAGS y CORE que las demás pruebas de la Action)
//   g++ $FLAGS -o tc2048_test tc2048_test.cpp $CORE roms_host.S
#include "testutil.h"
#include "snapshot.h"

int main (void)
{
	S = new CSpectrum (&kb, &tape);
	std::vector<u8> ROM = ReadFile (ROMDIR "tc2048.rom");
	chk ("tc2048.rom de 16 KB", ROM.size () == 0x4000);
	if (ROM.size () != 0x4000) return 1;
	S->SetModelROM (ModelTC2048, ROM.data ());
	S->SetULAplusEnabled (TRUE);
	S->SetModel (ModelTC2048);
	chk ("el modelo es el TC2048", S->GetModel () == ModelTC2048);

	// arranque
	S->Reset ();
	run (200);
	bool bText = false;
	for (u16 a = 0x5000; a < 0x5800 && !bText; a++) bText = S->peek8 (a) != 0;
	chk ("arranca (el © abajo en la pantalla)", bText);
	TPixel *pScreen = S->m_ULA.GetScreen ();
	TPixel nPaper = pScreen[(BORDER_TOP + 100) * SCREEN_WIDTH + BORDER_LEFT + 250];
	bool bCorner = true;
	for (int x = 232; x < 256; x++)		// las 3 últimas celdas de la última línea
	{
		bCorner = bCorner && pScreen[(BORDER_TOP + 191) * SCREEN_WIDTH + BORDER_LEFT + x] == nPaper;
	}
	chk ("la ULA dibuja todo el papel (la esquina de abajo a la derecha, del color del papel)", bCorner);

	// puertos FF y F4
	S->outPort (0x00FF, 0x06);
	chk ("OUT (FF),6: se lee 6", S->GetSCLDPortFF () == 0x06 && S->inPort (0x00FF) == 0x06 && S->inPort (0x12FF) == 0x06);
	S->outPort (0x00F4, 0x81);
	chk ("OUT (F4),81: se lee 81", S->inPort (0x00F4) == 0x81);
	chk ("bit 6 a 0: hay INT al principio del cuadro", (S->m_nTstates = 10, S->isActiveINT ()));
	S->outPort (0x00FF, 0x40);
	chk ("bit 6 a 1: no hay INT", (S->m_nTstates = 10, !S->isActiveINT ()));
	S->outPort (0x00FF, 0x00);

	// FE decodificado entero
	S->outPort (0x00FE, 0x02);
	S->outPort (0x00FC, 0x05);
	chk ("OUT (FC) no cambia el borde; OUT (FE) sí", (S->m_nPortFE & 7) == 2);
	chk ("leer FC no es el teclado (FF)", S->inPort (0x00FC) == 0xFF);
	chk ("leer FE: bits 5 y 7 a 0", (S->inPort (0xFEFE) & 0xA0) == 0);

	// Kempston integrado y puertos libres
	kb.SetJoystickMode (JoystickNone);
	chk ("Kempston (1F) sin joystick elegido: 00", S->inPort (0x001F) == 0x00);
	kb.SetJoystickMode (JoystickKempston);
	chk ("Kempston (DF) con el joystick Kempston", S->inPort (0x00DF) == kb.ReadKempston ());
	kb.SetJoystickMode (JoystickNone);
	chk ("puerto libre (FB): FF, sin bus flotante", S->inPort (0x40FB) == 0xFF);

	// ULAplus
	chk ("sin ULAplus en el TC2048", !S->m_ULA.IsULAplusPort (0xBF3B));
	S->SetModel (Model48K);
	chk ("y vuelve en el 48K", S->m_ULA.IsULAplusPort (0xBF3B));
	S->SetModel (ModelTC2048);

	// contención: 15 t-states antes que el 48K
	chk ("contención desde 14320", S->m_ULA.Delay (14320) == 6 && S->m_ULA.Delay (14319) == 0);

	// snapshot de 48K en el TC2048
	static u8 Buffer[SNAPSHOT_MAX_SIZE];
	unsigned nSize = S->SaveState (0, Buffer, sizeof Buffer);
	CSpectrum *T = new CSpectrum (&kb, &tape);
	T->SetModelROM (ModelTC2048, ROM.data ());
	T->SetModel (ModelTC2048);
	chk ("snapshot .z80 del TC2048, de vuelta en el TC2048",
	     nSize > 0 && T->LoadState (Buffer, nSize, "f.z80") == 0 && T->GetModel () == ModelTC2048);

	printf (fails == 0 ? "todo OK\n" : "%d FALLOS\n", fails);
	return fails != 0;
}
