// «Cartucho Spectrum» del TC2068 (paso T2e, ver guia-timex.md): el de TMX
// Portugal, que es la ROM del TC2048 como cartucho HOME (trozos 0 y 1).
//
//  - spectrumcart=1: con la ranura vacía, está puesto (arranca con la ROM
//    del TC2048), no cuenta como cartucho para F11 y vuelve al quitar otro.
//  - Con él (o con un .DCK con la ROM del Spectrum, como el de TMX volcado
//    por José Luis) vuelven los periféricos y las trampas de cinta son las
//    de la ROM del 48K (0x0556...), en el cartucho.
//  - Otro cartucho lo sustituye; al cambiar de modelo se quita y vuelve.
//  - Snapshots: el .SZX lo lleva en el bloque ROM; con la opción puesta se
//    reconoce, y sin ella queda como un cartucho del snapshot.
//
//   (con las mismas FLAGS y CORE que las demás pruebas de la Action)
//   g++ $FLAGS -o timex_spectrumcart_test timex_spectrumcart_test.cpp $CORE roms_host.S
#include "testutil.h"
#include "snapshot.h"

static u8 Buffer[SNAPSHOT_MAX_SIZE];
static u8 DivROM[0x2000];

static std::vector<u8> HomeDock (const u8 *pROM)
{
	std::vector<u8> v = {255, 2, 2, 0, 0, 0, 0, 0, 0};
	v.insert (v.end (), pROM, pROM + 0x4000);
	return v;
}

static bool Traps48 (CSpectrum *p)
{
	return p->m_nTrapLoad == 0x0562 && p->m_nTrapSave == 0x04D0 && p->m_Mem.IsTapeROM ();
}

int main (void)
{
	std::vector<u8> ROM = ReadFile (ROMDIR "ts2068.rom");
	std::vector<u8> TC = ReadFile (ROMDIR "tc2048.rom");
	if (ROM.size () != 0x6000 || TC.size () != 0x4000) { chk ("ts2068.rom y tc2048.rom", false); return 1; }
	auto New = [&] (void) -> CSpectrum *
	{
		CSpectrum *p = new CSpectrum (&kb, &tape);
		p->SetModelROM (ModelTC2068, ROM.data ());
		p->SetModelROM (ModelTC2048, TC.data ());
		p->SetDivMMCROM (DivROM);
		return p;
	};
	S = New ();
	S->SetModel (ModelTC2068);
	S->SetDivMMCEnabled (TRUE);
	chk ("sin la opción: la ROM del 2068, sin periféricos ni cartucho",
	     !S->HasDockContents () && S->peek8 (0x0000) == ROM[0] && !S->ArePeripheralsAllowed () && !S->HasDivMMCPorts ());

	// esxDOS 0.9.0 para el TC2068 (roms/esxmmc2068.bin): con la ROM del 2068,
	// la divMMC va con ella; con el cartucho Spectrum, con la normal
	static u8 TimexDivROM[0x2000];
	TimexDivROM[0] = 0xA5;
	S->SetDivMMCTimexROM (TimexDivROM);
	S->outPort (0x00E3, 0x80);			// CONMEM: se ve su ROM
	chk ("con la esxDOS del TC2068: la divMMC con su ROM (los demás periféricos, no)",
	     S->HasDivMMCPorts () && S->IsDivMMCTimex () && !S->ArePeripheralsAllowed () && S->peek8 (0x0000) == 0xA5);
	S->outPort (0x00E3, 0x00);
	chk ("y sin CONMEM, la del 2068", S->peek8 (0x0000) == ROM[0]);

	// la opción
	S->SetSpectrumCartridge (TRUE);
	chk ("con la opción: puesto, reset y la ROM del TC2048",
	     S->IsSpectrumCartridgeIn () && S->m_CPU.getRegPC () == 0 && S->peek8 (0x0000) == TC[0]
	     && S->peek8 (0x386E) == TC[0x386E] && S->peek8 (0x1539) == TC[0x1539]);
	chk ("no cuenta como cartucho (F11), pero sí para F8 (SZX)",
	     !S->IsCartridgeInserted () && !S->IsDockInserted () && S->HasDockContents ());
	chk ("vuelven los periféricos (divMMC, con la esxDOS normal)", S->ArePeripheralsAllowed () && S->HasDivMMCPorts ()
	     && !S->IsDivMMCTimex ());
	chk ("trampas de cinta de la ROM del 48K, en el cartucho", Traps48 (S));
	S->poke8 (0x1000, 0x00);
	chk ("su ROM no se escribe", S->peek8 (0x1000) == TC[0x1000]);
	S->SetDivMMCEnabled (FALSE);		// (su ROM de la prueba está vacía)
	S->Reset ();
	run (150);
	int nPixels = 0;
	for (unsigned a = 0x50E0; a < 0x5800; a += (a & 0x1F) == 0x1F ? 0xE1 : 1)
	{
		nPixels += S->peek8 (a) != 0;		// la última línea de texto
	}
	chk ("arranca con el «© 1982 Sinclair Research Ltd» abajo", S->m_CPU.getRegPC () < 0x4000 && nPixels > 10);
	S->SetDivMMCEnabled (TRUE);
	S->EjectDock ();
	chk ("F11 no lo quita", S->IsSpectrumCartridgeIn ());

	// otro cartucho
	const u8 DockTypes[9] = {0, 0, 0, 0, 0, 2, 0, 0, 0};
	std::vector<u8> Dock (DockTypes, DockTypes + 9);
	Dock.resize (9 + 0x2000, 0x33);
	chk ("un .DCK en el DOCK lo sustituye",
	     S->InsertDock (Dock.data (), Dock.size ()) == 0 && S->IsDockInserted () && !S->IsSpectrumCartridgeIn ()
	     && S->peek8 (0x0000) == ROM[0]);
	chk ("sin periféricos, trampas de la EXROM", !S->ArePeripheralsAllowed () && S->m_nTrapLoad == 0x0108);
	S->EjectDock ();
	chk ("al quitarlo, vuelve el Cartucho Spectrum", S->IsSpectrumCartridgeIn () && S->peek8 (0x0000) == TC[0]
							 && S->ArePeripheralsAllowed ());

	// el .SZX
	unsigned nSize = S->SaveState (2, Buffer, sizeof Buffer);
	CSpectrum *T = New ();
	T->SetSpectrumCartridge (TRUE);
	T->SetModel (Model48K);
	chk (".SZX con la opción puesta: se reconoce como el Cartucho Spectrum",
	     T->LoadState (Buffer, nSize, "t.szx") == 0 && T->GetModel () == ModelTC2068
	     && T->IsSpectrumCartridgeIn () && !T->IsDockInserted () && T->peek8 (0x0000) == TC[0]);
	CSpectrum *U = New ();
	U->SetModel (Model48K);
	chk (".SZX sin la opción: un cartucho del snapshot, con periféricos",
	     U->LoadState (Buffer, nSize, "t.szx") == 0 && U->IsDockInserted () && !U->IsSpectrumCartridgeIn ()
	     && U->peek8 (0x0000) == TC[0] && U->ArePeripheralsAllowed () && Traps48 (U));
	S->InsertDock (Dock.data (), Dock.size ());
	nSize = S->SaveState (2, Buffer, sizeof Buffer);
	chk (".SZX con otro cartucho y la opción: el suyo, sin el Cartucho Spectrum",
	     T->LoadState (Buffer, nSize, "t.szx") == 0 && T->IsDockInserted () && !T->IsSpectrumCartridgeIn ()
	     && T->peek8 (0x0000) == ROM[0] && T->m_Dock.GetChunk (DockBankHome, 0) == 0);
	S->EjectDock ();

	// el .DCK de TMX (José Luis, trastero de speccy.org) sin la opción
	std::vector<u8> TMX = HomeDock (TC.data ());
	CSpectrum *V = New ();
	V->SetModel (ModelTC2068);
	chk ("el .DCK de TMX sin la opción: periféricos y trampas del 48K",
	     V->InsertDock (TMX.data (), TMX.size ()) == 0 && V->IsDockInserted () && V->ArePeripheralsAllowed () && Traps48 (V));
	V->EjectDock ();
	chk ("al quitarlo, nada", !V->HasDockContents () && !V->ArePeripheralsAllowed ());

	// quitar la opción, otro modelo
	S->SetSpectrumCartridge (FALSE);
	chk ("sin la opción: se quita (reset, la ROM del 2068)", !S->HasDockContents () && S->peek8 (0x0000) == ROM[0]
							     && !S->ArePeripheralsAllowed ());
	S->SetSpectrumCartridge (TRUE);
	S->SetModel (Model48K);
	chk ("en el 48K no está", !S->HasDockContents () && S->ArePeripheralsAllowed ());
	S->SetModel (ModelTC2068);
	chk ("de vuelta al TC2068, vuelve", S->IsSpectrumCartridgeIn () && S->peek8 (0x0000) == TC[0]);
	S->SetModelROM (ModelTC2048, 0);
	chk ("sin la ROM del TC2048 no hay Cartucho Spectrum", !S->HasDockContents () && S->peek8 (0x0000) == ROM[0]);

	printf (fails == 0 ? "todo OK\n" : "%d FALLOS\n", fails);
	return fails != 0;
}
