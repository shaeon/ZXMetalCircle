// Timex Sinclair 2068 (paso T3, ver guia-timex.md): el TC2068 a 60 Hz, con
// los tiempos de Fuse/libspectrum y la misma ROM (ts2068.rom):
//
//  - Reloj de 3,528 MHz, 224 x 262 t-states por cuadro (60,1 por segundo),
//    papel en 9169 y contención desde 9168.
//  - Arranca con su ROM (la del TC2068 le llega al cargar esa).
//  - Lo del TC2068: AY en F5/F6, paginación F4, .DCK y Cartucho Spectrum.
//  - .Z80 con el hardware 128 (F4 y FF en los bytes 35 y 36) y .SZX con la
//    máquina 12, como Fuse.
//
//   (con las mismas FLAGS y CORE que las demás pruebas de la Action)
//   g++ $FLAGS -o ts2068_test ts2068_test.cpp $CORE roms_host.S
#include "testutil.h"
#include "snapshot.h"

static u8 Buffer[SNAPSHOT_MAX_SIZE];

static int TextPixels (CSpectrum *p, unsigned nRow)
{
	int n = 0;
	unsigned nBase = 0x4000 + (nRow & 0x18) * 256 + (nRow & 7) * 32;
	for (unsigned nLine = 0; nLine < 8; nLine++)
	{
		for (unsigned x = 0; x < 32; x++)
		{
			n += p->peek8 (nBase + nLine * 256 + x) != 0;
		}
	}
	return n;
}

int main (void)
{
	std::vector<u8> ROM = ReadFile (ROMDIR "ts2068.rom");
	std::vector<u8> TC = ReadFile (ROMDIR "tc2048.rom");
	if (ROM.size () != 0x6000 || TC.size () != 0x4000) { chk ("ts2068.rom y tc2048.rom", false); return 1; }
	S = new CSpectrum (&kb, &tape);
	chk ("sin ROM no está", !S->IsModelAvailable (ModelTS2068));
	S->SetModelROM (ModelTC2068, ROM.data ());
	S->SetModelROM (ModelTC2048, TC.data ());
	chk ("con la del TC2068, sí", S->IsModelAvailable (ModelTS2068));
	S->SetModel (ModelTS2068);
	chk ("es el TS2068", S->GetModel () == ModelTS2068 && S->GetClockFreq () == 3528000);

	// cuadro de 224 x 262
	run (1);
	u64 nStart = S->GetAbsoluteTstates () - S->m_nTstates;
	run (1);
	u64 nNext = S->GetAbsoluteTstates () - S->m_nTstates;
	chk ("cuadro de 58688 t-states (224 x 262)", nNext - nStart == 58688);
	chk ("60,1 cuadros por segundo", S->GetFrameNs () > 16630000 && S->GetFrameNs () < 16640000);
	chk ("contención desde 9168", S->m_ULA.Delay (9168) == 6 && S->m_ULA.Delay (9167) == 0
				     && S->m_ULA.Delay (9168 + 191 * 224 + 120) == 6 && S->m_ULA.Delay (9168 + 192 * 224) == 0);

	// arranque
	S->Reset ();
	run (180);
	chk ("arranca con su ROM («© 1982 Sinclair» y «© 1983 Timex», abajo)",
	     S->m_CPU.getRegPC () < 0x4000 && TextPixels (S, 23) > 20 && TextPixels (S, 21) > 20);

	// la imagen: el borde de 262 líneas, cuadrado con el papel (antes, la
	// fase del borde lo descuadraba 6 píxeles, y su último paso se salía de
	// la imagen y pisaba la paleta)
	S->outPort (0x00FE, 2);
	run (2);
	TPixel *pScreen = S->GetScreenBuffer ();
	TPixel nRed = S->m_ULA.GetStdColor (2), nWhite = S->m_ULA.GetStdColor (7);
	auto Px = [&] (int x, int y) { return pScreen[y * SCREEN_WIDTH + x]; };
	chk ("la paleta, intacta", S->m_ULA.GetStdColor (0) != nWhite && S->m_ULA.GetStdColor (1) != nWhite);
	chk ("borde rojo alrededor del papel blanco, sin descuadre",
	     Px (63, 100) == nRed && Px (64, 100) == nWhite && Px (319, 100) == nWhite && Px (320, 100) == nRed
	     && Px (100, BORDER_TOP - 1) == nRed && Px (100, BORDER_TOP) == nWhite
	     && Px (100, BORDER_TOP + 191) == nWhite && Px (100, BORDER_TOP + 192) == nRed);
	chk ("y en las esquinas (también las líneas que no tiene)",
	     Px (0, 0) == nRed && Px (0, BORDER_TOP - 41) == nRed && Px (SCREEN_WIDTH - 1, SCREEN_HEIGHT - 1) == nRed);
	S->outPort (0x00FE, 7);

	// lo del TC2068
	S->outPort (0x00F5, 0);
	S->outPort (0x00F6, 0x5A);
	chk ("AY en F5/F6", S->inPort (0x00F6) == 0x5A);
	S->outPort (0x00FF, 0x80);
	S->outPort (0x00F4, 0x01);
	chk ("paginación: la EXROM en el trozo 0", S->peek8 (0x0000) == ROM[0x4000]);
	S->outPort (0x00F4, 0x00);
	S->outPort (0x00FF, 0x00);
	const u8 DockHeader[9] = {0, 0, 0, 0, 2, 0, 0, 0, 0};
	std::vector<u8> Dock (DockHeader, DockHeader + 9);
	Dock.resize (9 + 0x2000, 0x44);
	chk ("cartuchos .DCK", S->InsertDock (Dock.data (), Dock.size ()) == 0 && S->IsDockInserted ());
	S->EjectDock ();
	S->SetSpectrumCartridge (TRUE);
	run (180);
	chk ("Cartucho Spectrum: arranca como un 48K (una línea abajo)", S->IsSpectrumCartridgeIn () && S->ArePeripheralsAllowed ()
		&& S->peek8 (0x0000) == TC[0] && TextPixels (S, 23) > 20 && TextPixels (S, 22) == 0);
	S->SetSpectrumCartridge (FALSE);

	// la carga no se oye (el SCLD no mezcla la cinta con el altavoz)
	chk ("los Timex cargan en silencio; el 48K, no",
	     !S->GetAudio ()->IsTapeSoundModel () && S->GetAudio ()->GetTapeSound ()
	     && (S->SetModel (ModelTC2048), !S->GetAudio ()->IsTapeSoundModel ())
	     && (S->SetModel (Model48K), S->GetAudio ()->IsTapeSoundModel ()));
	S->SetModel (ModelTS2068);

	// snapshots
	S->outPort (0x00FF, 0x06 | (3 << 3));
	S->outPort (0x00F4, 0x80);
	S->poke8 (0x6000, 0xA5);
	unsigned nSize = S->SaveState (0, Buffer, sizeof Buffer);
	chk (".Z80: hardware 128, F4 y FF", nSize > 0 && Buffer[34] == 128 && Buffer[35] == 0x80 && Buffer[36] == 0x1E);
	CSpectrum *T = new CSpectrum (&kb, &tape);
	T->SetModelROM (ModelTC2068, ROM.data ());
	T->SetModel (Model48K);
	chk (".Z80 cargado desde el 48K: TS2068, con el F4 y el FF",
	     T->LoadState (Buffer, nSize, "t.z80") == 0 && T->GetModel () == ModelTS2068
	     && T->GetSCLDPortF4 () == 0x80 && T->GetSCLDPortFF () == 0x1E && T->peek8 (0x6000) == 0xA5);
	nSize = S->SaveState (2, Buffer, sizeof Buffer);
	chk (".SZX: máquina 12", nSize > 0 && Buffer[6] == 12);
	T->SetModel (ModelTC2068);
	chk (".SZX cargado desde el TC2068: TS2068",
	     T->LoadState (Buffer, nSize, "t.szx") == 0 && T->GetModel () == ModelTS2068 && T->GetSCLDPortFF () == 0x1E);

	printf (fails == 0 ? "todo OK\n" : "%d FALLOS\n", fails);
	return fails != 0;
}
