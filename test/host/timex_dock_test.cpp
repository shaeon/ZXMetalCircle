// Cartuchos .DCK del TC2068 (paso T2c, ver guia-timex.md y timexdock.h), con
// cartuchos hechos en la prueba con la forma de los de verdad:
//
//  - HOME con ROM en los trozos 0 y 1 (como Time Word o el «Cartucho
//    Spectrum»): al ponerlo, reset, y arranca su ROM en lugar de la de la
//    máquina. Al quitarlo, vuelve la de la máquina.
//  - DOCK con ROM en el trozo 4 (como Crazy Bugs, 0x8000-0x9FFF): sale con
//    el F4 y el bit 7 del FF a 0; no se escribe. Los trozos que no trae
//    siguen dando FF.
//  - DOCK con RAM: se escribe, y al hacer reset vuelve a lo del fichero.
//  - EXROM del cartucho: tapa la de la máquina en sus trozos.
//  - HOME con RAM en 0x4000: se copia a la RAM (se ve en la pantalla).
//  - Ficheros que no valen (incompleto, banco raro, tipo raro, el mismo
//    banco dos veces): error y no se toca lo que había.
//  - Solo en los modelos con DOCK; al cambiar a otro modelo se quita.
//
//   (con las mismas FLAGS y CORE que las demás pruebas de la Action)
//   g++ $FLAGS -o timex_dock_test timex_dock_test.cpp $CORE roms_host.S
#include "testutil.h"

static std::vector<u8> Block (u8 nBank, const u8 Types[8], u8 nFill)
{
	std::vector<u8> v = {nBank};
	v.insert (v.end (), Types, Types + 8);
	for (int c = 0; c < 8; c++)
	{
		if (Types[c] == 2 || Types[c] == 3)
		{
			for (int i = 0; i < 0x2000; i++) v.push_back ((u8) (nFill + c));
		}
	}
	return v;
}

int main (void)
{
	S = new CSpectrum (&kb, &tape);
	std::vector<u8> ROM = ReadFile (ROMDIR "ts2068.rom");
	if (ROM.size () != 0x6000) { chk ("ts2068.rom", false); return 1; }
	S->SetModelROM (ModelTC2068, ROM.data ());
	S->SetModel (Model48K);

	// HOME con ROM en 0x0000-0x3FFF: JR $ en 0x0000 (y un valor en 0x2000)
	const u8 HomeTypes[8] = {2, 2, 0, 0, 0, 0, 0, 0};
	std::vector<u8> Home = Block (255, HomeTypes, 0x40);
	Home[9 + 0] = 0x18; Home[9 + 1] = 0xFE;
	chk ("en el 48K no se puede", S->InsertDock (Home.data (), Home.size ()) != 0 && !S->IsDockInserted ());
	S->SetModel (ModelTC2068);
	run (5);
	chk ("TC2068: HOME con su ROM (Time Word, «Cartucho Spectrum»)",
	     S->InsertDock (Home.data (), Home.size ()) == 0 && S->IsDockInserted ());
	chk ("reset al ponerlo: el PC en su ROM", S->m_CPU.getRegPC () == 0x0000);
	run (2);
	chk ("y arranca su ROM (JR $ en 0x0000)", S->m_CPU.getRegPC () == 0x0000
					      && S->peek8 (0x0000) == 0x18 && S->peek8 (0x2000) == 0x41);
	S->poke8 (0x2000, 0x99);
	chk ("su ROM no se escribe", S->peek8 (0x2000) == 0x41);
	S->EjectDock ();
	chk ("al quitarlo, la ROM de la máquina", !S->IsDockInserted () && S->peek8 (0x0000) == ROM[0]);

	// DOCK con ROM en el trozo 4
	const u8 DockTypes[8] = {0, 0, 0, 0, 2, 0, 0, 0};
	std::vector<u8> Dock = Block (0, DockTypes, 0x10);
	chk ("DOCK con ROM en 0x8000 (Crazy Bugs)", S->InsertDock (Dock.data (), Dock.size ()) == 0);
	S->m_CPU.setRegPC (0x6000);
	S->poke8 (0x6000, 0x18); S->poke8 (0x6001, 0xFE);
	S->m_CPU.setIFF1 (false);
	S->poke8 (0x8000, 0x55);
	chk ("sin el F4, HOME (RAM)", S->peek8 (0x8000) == 0x55);
	S->outPort (0x00FF, 0x00);
	S->outPort (0x00F4, 0x30);			// trozos 4 y 5: DOCK
	chk ("F4 = 30: el trozo 4 del cartucho", S->peek8 (0x8000) == 0x14 && S->peek8 (0x9FFF) == 0x14);
	chk ("el 5 no lo trae: FF", S->peek8 (0xA000) == 0xFF);
	S->poke8 (0x8000, 0x77);
	chk ("su ROM no se escribe", S->peek8 (0x8000) == 0x14);
	S->outPort (0x00FF, 0x80);
	chk ("con el bit 7 del FF, la EXROM de la máquina", S->peek8 (0x8000) == ROM[0x4000]);
	S->outPort (0x00F4, 0x00);
	chk ("F4 = 00: la RAM de siempre", S->peek8 (0x8000) == 0x55);

	// DOCK con RAM (vacía y con datos) y EXROM del cartucho
	const u8 RamTypes[8] = {0, 0, 0, 0, 0, 0, 3, 1};
	const u8 ExTypes[8] = {2, 0, 0, 0, 0, 0, 0, 0};
	std::vector<u8> Both = Block (0, RamTypes, 0x20);
	std::vector<u8> Ex = Block (254, ExTypes, 0x60);
	Both.insert (Both.end (), Ex.begin (), Ex.end ());
	chk ("DOCK con RAM y EXROM del cartucho", S->InsertDock (Both.data (), Both.size ()) == 0);
	S->outPort (0x00FF, 0x00);
	S->outPort (0x00F4, 0xC0);
	chk ("RAM con datos (0x26) y RAM vacía (00)", S->peek8 (0xC000) == 0x26 && S->peek8 (0xE000) == 0x00);
	S->poke8 (0xC123, 0xAB);
	S->poke8 (0xE123, 0xCD);
	chk ("se escribe", S->peek8 (0xC123) == 0xAB && S->peek8 (0xE123) == 0xCD);
	S->Reset ();
	S->outPort (0x00FF, 0x00);
	S->outPort (0x00F4, 0xC0);
	chk ("reset: vuelve a lo del fichero", S->peek8 (0xC123) == 0x26 && S->peek8 (0xE123) == 0x00);
	S->outPort (0x00FF, 0x80);
	S->outPort (0x00F4, 0x01);
	chk ("EXROM del cartucho en el trozo 0 (0x60)", S->peek8 (0x0000) == 0x60);
	S->outPort (0x00F4, 0x02);
	chk ("y la de la máquina donde no trae (trozo 1)", S->peek8 (0x2000) == ROM[0x4000]);
	S->outPort (0x00F4, 0x00);

	// HOME con RAM en 0x4000: a la RAM de la pantalla
	const u8 HomeRAM[8] = {0, 0, 3, 0, 0, 0, 0, 0};
	std::vector<u8> HR = Block (255, HomeRAM, 0x70);
	chk ("HOME con RAM en 0x4000", S->InsertDock (HR.data (), HR.size ()) == 0);
	chk ("se copia a la RAM (banco 5, la pantalla)", S->m_Mem.Bank (5)[0x0000] == 0x72 && S->peek8 (0x5FFF) == 0x72
							&& S->m_ULA.GetScreenPage ()[0x100] == 0x72);

	// ficheros que no valen
	std::vector<u8> Bad = Dock;
	Bad.resize (Bad.size () - 1);
	chk ("incompleto: error", S->InsertDock (Bad.data (), Bad.size ()) != 0);
	Bad = Dock; Bad[0] = 7;
	chk ("banco 7: error", S->InsertDock (Bad.data (), Bad.size ()) != 0);
	Bad = Dock; Bad[3] = 9;
	chk ("tipo de trozo 9: error", S->InsertDock (Bad.data (), Bad.size ()) != 0);
	Bad = Dock; Bad.insert (Bad.end (), Dock.begin (), Dock.end ());
	chk ("el mismo banco dos veces: error", S->InsertDock (Bad.data (), Bad.size ()) != 0);
	chk ("y sigue el que había", S->IsDockInserted () && S->m_Mem.Bank (5)[0x0000] == 0x72);

	// otro modelo
	S->SetModel (Model48K);
	chk ("al pasar al 48K se quita", !S->IsDockInserted ());

	printf (fails == 0 ? "todo OK\n" : "%d FALLOS\n", fails);
	return fails != 0;
}
