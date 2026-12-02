// Snapshots y periféricos del TC2068 (paso T2d, ver guia-timex.md), como
// Fuse (libspectrum z80.c y szx.c):
//
//  - .Z80: hardware 15, el F4 (HSR) en el byte 35 y el FF en el 36.
//  - .SZX: máquina 9, el bloque SCLD, un bloque DOCK por cada trozo del
//    cartucho en el DOCK o la EXROM (la RAM con lo que tenga) y, con un
//    cartucho en HOME, el bloque ROM con su ROM.
//  - Al cargar uno sin cartucho, se quita el que hubiera.
//  - Con la ROM del 2068 no hay divMMC, Interface 1, Multiface, LEC ni
//    Spectranet: siguen elegidos y vuelven al pasar a otro modelo.
//
//   (con las mismas FLAGS y CORE que las demás pruebas de la Action)
//   g++ $FLAGS -o timex2068_state_test timex2068_state_test.cpp $CORE roms_host.S
#include "testutil.h"
#include "snapshot.h"

static u8 Buffer[SNAPSHOT_MAX_SIZE];
static u8 DivROM[0x2000];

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

static unsigned CountChunk (const char *pID, unsigned nSize)
{
	unsigned n = 0;
	for (unsigned i = 8; i + 8 <= nSize; i++)
	{
		n += memcmp (Buffer + i, pID, 4) == 0;
	}
	return n;
}

int main (void)
{
	S = new CSpectrum (&kb, &tape);
	std::vector<u8> ROM = ReadFile (ROMDIR "ts2068.rom");
	if (ROM.size () != 0x6000) { chk ("ts2068.rom", false); return 1; }
	S->SetModelROM (ModelTC2068, ROM.data ());
	S->SetModel (ModelTC2068);
	S->Reset ();
	run (100);
	S->outPort (0x00FF, 0x06 | (2 << 3));
	S->outPort (0x00F4, 0x00);
	S->poke8 (0x6000, 0x5A);

	CSpectrum *T = new CSpectrum (&kb, &tape);
	T->SetModelROM (ModelTC2068, ROM.data ());

	// .Z80
	S->outPort (0x00F4, 0x80);		// trozo 7 en la EXROM (no la trae: FF)
	unsigned nSize = S->SaveState (0, Buffer, sizeof Buffer);
	chk (".Z80: hardware 15, F4 en el byte 35 y FF en el 36",
	     nSize > 0 && Buffer[34] == 15 && Buffer[35] == 0x80 && Buffer[36] == 0x16);
	T->SetModel (Model128K);
	chk (".Z80 cargado desde el 128K: TC2068, con el F4 y el FF",
	     T->LoadState (Buffer, nSize, "t.z80") == 0 && T->GetModel () == ModelTC2068
	     && T->GetSCLDPortFF () == 0x16 && T->GetSCLDPortF4 () == 0x80 && T->peek8 (0x6000) == 0x5A);
	S->outPort (0x00F4, 0x00);

	// .SZX con un cartucho en el DOCK (ROM en el trozo 4, RAM en el 6)
	const u8 DockTypes[8] = {0, 0, 0, 0, 2, 0, 3, 0};
	const u8 ExTypes[8] = {2, 0, 0, 0, 0, 0, 0, 0};
	std::vector<u8> Dock = Block (0, DockTypes, 0x10);
	std::vector<u8> Ex = Block (254, ExTypes, 0x60);
	Dock.insert (Dock.end (), Ex.begin (), Ex.end ());
	chk ("cartucho puesto", S->InsertDock (Dock.data (), Dock.size ()) == 0);
	S->outPort (0x00FF, 0x06 | (2 << 3));
	S->outPort (0x00F4, 0x70);		// trozos 4, 5 y 6: DOCK (el 5 no lo trae)
	S->poke8 (0xC010, 0xAB);		// en su RAM
	chk ("se escribe en su RAM", S->peek8 (0xC010) == 0xAB && S->peek8 (0x8000) == 0x14);
	nSize = S->SaveState (2, Buffer, sizeof Buffer);
	chk (".SZX: máquina 9, SCLD y tres bloques DOCK, sin ROM",
	     nSize > 0 && Buffer[6] == 9 && CountChunk ("SCLD", nSize) == 1
	     && CountChunk ("DOCK", nSize) == 3 && CountChunk ("ROM\0", nSize) == 0);
	T->SetModel (Model48K);
	chk (".SZX cargado desde el 48K: TC2068 con el cartucho",
	     T->LoadState (Buffer, nSize, "t.szx") == 0 && T->GetModel () == ModelTC2068
	     && T->IsDockInserted () && T->GetSCLDPortF4 () == 0x70);
	chk ("su ROM, su RAM con lo escrito y donde no trae FF",
	     T->peek8 (0x8000) == 0x14 && T->peek8 (0xC010) == 0xAB && T->peek8 (0xC011) == 0x16 && T->peek8 (0xA000) == 0xFF);
	T->poke8 (0x8000, 0x00);
	chk ("su ROM sigue sin escribirse", T->peek8 (0x8000) == 0x14);
	T->outPort (0x00FF, 0x80);
	T->outPort (0x00F4, 0x01);
	chk ("y la EXROM del cartucho", T->peek8 (0x0000) == 0x60);

	// sin cartucho: se quita el que hubiera
	S->EjectDock ();
	S->outPort (0x00F4, 0x00);
	nSize = S->SaveState (2, Buffer, sizeof Buffer);
	chk (".SZX sin cartucho: ningún bloque DOCK", CountChunk ("DOCK", nSize) == 0);
	chk ("al cargarlo se quita el cartucho", T->LoadState (Buffer, nSize, "t.szx") == 0 && !T->IsDockInserted ());

	// HOME con ROM (Time Word): bloque ROM
	const u8 HomeTypes[8] = {2, 2, 0, 0, 0, 0, 0, 0};
	std::vector<u8> Home = Block (255, HomeTypes, 0x40);
	Home[9 + 0] = 0x18; Home[9 + 1] = 0xFE;
	chk ("HOME con su ROM", S->InsertDock (Home.data (), Home.size ()) == 0);
	run (2);
	nSize = S->SaveState (2, Buffer, sizeof Buffer);
	chk (".SZX: el bloque ROM y ningún DOCK", CountChunk ("ROM\0", nSize) == 1 && CountChunk ("DOCK", nSize) == 0);
	chk ("al cargarlo, la ROM del cartucho", T->LoadState (Buffer, nSize, "t.szx") == 0 && T->IsDockInserted ()
					       && T->peek8 (0x0000) == 0x18 && T->peek8 (0x2000) == 0x41);
	T->outPort (0x00FF, 0x80);
	T->outPort (0x00F4, 0x01);
	chk ("y la EXROM de la máquina", T->peek8 (0x0000) == ROM[0x4000]);
	S->EjectDock ();

	// periféricos
	S->SetDivMMCROM (DivROM);
	S->SetDivMMCEnabled (TRUE);
	S->SetSpectranetEnabled (TRUE);
	chk ("TC2068: sin periféricos del Spectrum", !S->ArePeripheralsAllowed () && !S->HasDivMMCPorts ()
						    && !S->IsMultifaceAvailable () && !S->IF1Active ());
	chk ("la Spectranet sigue elegida", S->IsSpectranetEnabled ());
	S->SetModel (Model48K);
	chk ("en el 48K vuelven (divMMC)", S->ArePeripheralsAllowed () && S->HasDivMMCPorts ());
	S->SetDivMMCEnabled (FALSE);
	chk ("y la Spectranet", S->IsSpectranetEnabled ());

	printf (fails == 0 ? "todo OK\n" : "%d FALLOS\n", fails);
	return fails != 0;
}
