// Timex Computer 2068 (paso T2a, ver guia-timex.md), con roms/ts2068.rom
// (HOME de 16 KB + EXROM de 8 KB, de Fuse):
//
//  - Arranca con su ROM.
//  - Puerto F4 (HSR): cada bit cambia un trozo de 8 KB por DOCK (bit 7 del
//    FF a 0) o EXROM (a 1); se lee lo escrito. Sin cartucho, DOCK da FF.
//    La EXROM se repite en los ocho trozos. Las escrituras en ROM o DOCK
//    vacío se pierden. La contención y la pantalla siguen siendo de HOME.
//  - El TC2048 no tiene esa paginación (el F4 solo se guarda).
//  - Las trampas de cinta de la EXROM: LOAD "" con carga instantánea (en
//    0x0108) y con carga rápida (0x00FC arranca la cinta), y SAVE (0x0076).
//  - Sin el Kempston de serie del TC2048.
//
//   (con las mismas FLAGS y CORE que las demás pruebas de la Action)
//   g++ $FLAGS -o tc2068_test tc2068_test.cpp $CORE roms_host.S
#include "testutil.h"

static std::vector<u8> TAP, Expected;

static void AddBlock (std::vector<u8> &T, const std::vector<u8> &B)
{
	u8 nParity = 0;
	for (u8 b : B) nParity ^= b;
	T.push_back ((B.size () + 1) & 0xFF);
	T.push_back ((B.size () + 1) >> 8);
	T.insert (T.end (), B.begin (), B.end ());
	T.push_back (nParity);
}

// 10 REM AAAA...AAAA y 20 REM BBBB...BBBB, sin autoarranque
static void MakeTAP (void)
{
	for (int i = 1; i <= 2; i++)
	{
		unsigned nLength = 1 + 100 + 1;
		Expected.push_back (0); Expected.push_back (i * 10);
		Expected.push_back (nLength & 0xFF); Expected.push_back (nLength >> 8);
		Expected.push_back (0xEA);		// REM
		for (int j = 0; j < 100; j++) Expected.push_back ('A' + i - 1);
		Expected.push_back (0x0D);
	}
	unsigned n = Expected.size ();
	std::vector<u8> H = {0x00, 0x00, 'p', 'r', 'u', 'e', 'b', 'a', ' ', ' ', ' ', ' ',
			     (u8) n, (u8) (n >> 8), 0x00, 0x80, (u8) n, (u8) (n >> 8)};
	AddBlock (TAP, H);
	std::vector<u8> D = {0xFF};
	D.insert (D.end (), Expected.begin (), Expected.end ());
	AddBlock (TAP, D);
}

static std::vector<u8> Program (void)
{
	u16 nProg = S->peek8 (0x5C53) | (S->peek8 (0x5C54) << 8);
	u16 nVars = S->peek8 (0x5C4B) | (S->peek8 (0x5C4C) << 8);
	std::vector<u8> v;
	for (u16 a = nProg; a < nVars && v.size () < 1000; a++) v.push_back (S->peek8 (a));
	return v;
}

static void TypeLoad (void)
{
	press ({K (6, 3)});		// J: LOAD
	press ({SS, K (5, 0)});		// "
	press ({SS, K (5, 0)});
	press ({ENTER});
}

class CTestSave : public CTapeSaveHandler
{
public:
	boolean SaveTapeBlock (const u8 *pBlock, unsigned nLength)
	{
		Blocks.push_back (std::vector<u8> (pBlock, pBlock + nLength));
		return TRUE;
	}
	std::vector<std::vector<u8>> Blocks;
};

static bool Booted (void)
{
	bool bText = false;
	for (u16 a = 0x4000; a < 0x5800 && !bText; a++) bText = S->peek8 (a) != 0;
	return bText;
}

int main (void)
{
	S = new CSpectrum (&kb, &tape);
	std::vector<u8> ROM = ReadFile (ROMDIR "ts2068.rom");
	chk ("ts2068.rom de 24 KB", ROM.size () == 0x6000);
	if (ROM.size () != 0x6000) return 1;
	const u8 *pHome = ROM.data (), *pEXROM = ROM.data () + 0x4000;
	S->SetModelROM (ModelTC2068, ROM.data ());
	S->SetModel (ModelTC2068);
	chk ("el modelo es el TC2068", S->GetModel () == ModelTC2068);
	S->Reset ();
	run (200);
	chk ("arranca (algo escrito en la pantalla)", Booted ());
	chk ("ROM HOME abajo", S->peek8 (0x0000) == pHome[0] && S->peek8 (0x3FFF) == pHome[0x3FFF]);

	// paginación: en un bucle quieto, sin interrupciones
	S->m_CPU.setRegPC (0x8000);
	S->poke8 (0x8000, 0x18); S->poke8 (0x8001, 0xFE);	// JR $
	S->m_CPU.setIFF1 (false);
	S->m_CPU.setIFF2 (false);
	S->outPort (0x00FF, 0x80);		// EXROM
	S->outPort (0x00F4, 0x01);
	chk ("F4 = 01 con EXROM: la EXROM en 0x0000-0x1FFF",
	     S->peek8 (0x0000) == pEXROM[0] && S->peek8 (0x1FFF) == pEXROM[0x1FFF] && S->peek8 (0x2000) == pHome[0x2000]);
	chk ("el F4 se lee", S->inPort (0x00F4) == 0x01);
	S->poke8 (0x0010, pEXROM[0x10] ^ 0xFF);
	chk ("escribir en la EXROM: se pierde", S->peek8 (0x0010) == pEXROM[0x10]);
	S->outPort (0x00F4, 0x80);
	chk ("la EXROM, repetida en los ocho trozos (0xE000)", S->peek8 (0xE000) == pEXROM[0] && S->peek8 (0xFFFF) == pEXROM[0x1FFF]);
	S->outPort (0x00FF, 0x00);		// DOCK (vacío)
	chk ("DOCK vacío: FF", S->peek8 (0xE000) == 0xFF && S->peek8 (0xF234) == 0xFF);
	S->outPort (0x00F4, 0x04);		// 0x4000-0x5FFF: DOCK
	u8 nScreen = S->m_Mem.Bank (5)[0x0100];
	S->poke8 (0x4100, nScreen ^ 0xFF);
	chk ("DOCK sobre la pantalla: se lee FF y la escritura se pierde",
	     S->peek8 (0x4100) == 0xFF && S->m_Mem.Bank (5)[0x0100] == nScreen);
	chk ("y sigue habiendo contención en 0x4000", S->m_Mem.IsContendedAddr (0x4000) && S->m_Mem.IsContendedAddr (0x5FFF)
							&& !S->m_Mem.IsContendedAddr (0x8000));
	S->outPort (0x00F4, 0x00);
	chk ("F4 = 00: todo HOME otra vez", S->peek8 (0x0000) == pHome[0] && S->peek8 (0x4100) == nScreen);
	S->outPort (0x00FF, 0x80);
	S->outPort (0x00F4, 0x01);
	S->Reset ();
	chk ("Reset: F4 y FF a 0, HOME abajo", S->inPort (0x00F4) == 0x00 && S->peek8 (0x0000) == pHome[0]);

	// sin el Kempston de serie del TC2048
	kb.SetJoystickMode (JoystickCursor);
	chk ("sin Kempston de serie (0x1F: FF)", S->inPort (0x001F) == 0xFF);

	// el TC2048 no pagina
	std::vector<u8> ROM48 = ReadFile (ROMDIR "tc2048.rom");
	CSpectrum *T = new CSpectrum (&kb, &tape);
	T->SetModelROM (ModelTC2048, ROM48.data ());
	T->SetModel (ModelTC2048);
	T->outPort (0x00FF, 0x80);
	T->outPort (0x00F4, 0xFF);
	T->poke8 (0xE000, 0x12);
	chk ("el TC2048 no pagina con el F4", T->peek8 (0x0000) == ROM48[0] && T->peek8 (0xE000) == 0x12);

	// cinta: LOAD "" con carga instantánea (trampa en la EXROM)
	MakeTAP ();
	S->SetTapeMode (TapeModeFlash);
	S->Reset ();
	run (200);
	tape.InsertTAP (TAP.data (), TAP.size (), "t");
	S->TapeInserted ();
	TypeLoad ();
	run (150);
	chk ("LOAD \"\" con carga instantánea: el programa, sin reproducir la cinta",
	     Program () == Expected && !tape.IsPlaying ());
	chk ("y vuelve a HOME (F4 a 0)", S->inPort (0x00F4) == 0x00);

	// carga rápida: LD-BYTES de la EXROM arranca la cinta
	S->SetTapeMode (TapeModeFast);
	S->Reset ();
	run (200);
	tape.InsertTAP (TAP.data (), TAP.size (), "t");
	S->TapeInserted ();
	TypeLoad ();
	chk ("LOAD \"\" con carga rápida: arranca la cinta", tape.IsPlaying ());
	for (unsigned n = 0; n < 3000 && tape.IsPlaying (); n++) run (1);
	chk ("y carga el programa", Program () == Expected);

	// SAVE instantáneo (trampa en la EXROM)
	CTestSave Save;
	S->SetSaveHandler (&Save);
	S->SetTapeMode (TapeModeFlash);
	S->Reset ();
	run (200);
	press ({key ('1')}); press ({key ('0')});
	press ({key ('p')}); press ({key ('9')}); press ({ENTER});
	run (10);
	press ({key ('s')});		// SAVE
	press ({SS, K (5, 0)}); press ({key ('x')}); press ({SS, K (5, 0)});
	press ({ENTER});
	run (100);
	press ({ENTER});		// "Start tape, then press any key"
	run (100);
	chk ("SAVE: dos bloques", Save.Blocks.size () == 2);
	if (Save.Blocks.size () == 2)
	{
		chk ("SAVE: cabecera de programa \"x\" y datos con flag FF",
		     Save.Blocks[0].size () == 19 && Save.Blocks[0][0] == 0x00 && Save.Blocks[0][2] == 'x'
		     && Save.Blocks[1][0] == 0xFF);
	}

	printf (fails == 0 ? "todo OK\n" : "%d FALLOS\n", fails);
	return fails != 0;
}
