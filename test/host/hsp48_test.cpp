// ZX48k_HSP (roms/zx48k_hsp.rom; ruijtunes, «ZX_ROM-New-routines-
// Fast-Accurate» v0.1, CC BY-NC 4.0 en sus rutinas) como ROM del 48K: la
// 48K de Sinclair con rutinas nuevas más rápidas y exactas y un editor que
// se escribe letra a letra (al pulsar ENTER pasa las palabras a órdenes).
//
//  - Arranca y el BASIC funciona escrito letra a letra: PRINT SQR 2, un
//    programa con FOR ... NEXT y CIRCLE.
//  - Las trampas de cinta (0x04D0, 0x0556 y 0x0562 están donde en la de
//    Sinclair; SA-BYTES y LD-BYTES iguales salvo la espera del tono guía):
//    carga instantánea, rápida con y sin aceleración y real; LOAD ""
//    arranca la cinta, también tras pararla a mano; parada y arranque
//    automáticos; SAVE con la trampa y grabación por pulsos (como
//    tapedeck_test y opense_test).
//
//   (con las mismas FLAGS y CORE que las demás pruebas de la Action)
//   g++ $FLAGS -o hsp48_test hsp48_test.cpp $CORE roms_host.S
#include "testutil.h"
#include <string>

static std::vector<u8> TAP, Expected, HSP;

static void AddBlock (std::vector<u8> &T, const std::vector<u8> &B)
{
	u8 nParity = 0;
	for (u8 b : B) nParity ^= b;
	T.push_back ((B.size () + 1) & 0xFF);
	T.push_back ((B.size () + 1) >> 8);
	T.insert (T.end (), B.begin (), B.end ());
	T.push_back (nParity);
}

// 10 REM AAA... hasta 100 REM JJJ..., sin autoarranque
static void MakeTAP (void)
{
	for (int i = 1; i <= 10; i++)
	{
		unsigned nLength = 1 + 290 + 1;		// REM, texto, ENTER
		Expected.push_back (0); Expected.push_back (i * 10);
		Expected.push_back (nLength & 0xFF); Expected.push_back (nLength >> 8);
		Expected.push_back (0xEA);		// REM
		for (int j = 0; j < 290; j++) Expected.push_back ('A' + i - 1);
		Expected.push_back (0x0D);
	}
	unsigned n = Expected.size ();
	std::vector<u8> H = {0x00, 0x00, 'p', 'r', 'u', 'e', 'b', 'a', ' ', ' ', ' ', ' ',
			     (u8) n, (u8) (n >> 8), 0x00, 0x80, (u8) n, (u8) (n >> 8)};
	AddBlock (TAP, H);
	std::vector<u8> D = {0xFF};
	D.insert (D.end (), Expected.begin (), Expected.end ());
	AddBlock (TAP, D);
	std::vector<u8> Rest (2000, 0x55);	// un bloque de datos que nadie lee
	Rest[0] = 0xFF;
	AddBlock (TAP, Rest);
}

// El programa BASIC (de PROG a VARS)
static std::vector<u8> Program (void)
{
	u16 nProg = S->peek8 (0x5C53) | (S->peek8 (0x5C54) << 8);
	u16 nVars = S->peek8 (0x5C4B) | (S->peek8 (0x5C4C) << 8);
	std::vector<u8> v;
	for (u16 a = nProg; a < nVars; a++) v.push_back (S->peek8 (a));
	return v;
}

static void Start (TTapeMode Mode, boolean bAccel)
{
	S->SetModelROM (Model48K, HSP.data ());
	S->SetModel (Model48K);
	S->SetTapeMode (Mode);
	S->SetLoaderAcceleration (bAccel);
	S->Reset ();
	run (150);
	tape.InsertTAP (TAP.data (), TAP.size (), "t");
	S->TapeInserted ();
}

// Una fila de la pantalla como texto, con las letras de la fuente de la ROM
static std::string Row (unsigned r)
{
	std::string Line;
	for (unsigned c = 0; c < 32; c++)
	{
		char ch = '?';
		for (unsigned i = 0; i < 96 && ch == '?'; i++)
		{
			bool bSame = true;
			for (unsigned y = 0; y < 8 && bSame; y++)
			{
				bSame = ScreenByte (((r & 0x18) << 8) | (y << 8) | ((r & 7) << 5) | c)
					== S->peek8 (0x3D00 + i * 8 + y);
			}
			if (bSame) ch = (char) (32 + i);
		}
		Line += ch;
	}
	return Line;
}

static void TypeLoad (void)
{
	type ("load");			// las palabras, letra a letra
	press ({SS, K (5, 0)});		// "
	press ({SS, K (5, 0)});
	press ({ENTER});
}

// Carga con LOAD "" hasta que la cinta se para (o 300 cuadros con la carga
// instantánea): el programa, los cuadros que ha tardado y cómo ha quedado
struct TLoad { std::vector<u8> Prog; unsigned nFrames; bool bPlayed, bAutoStopped; };
static TLoad Load (TTapeMode Mode, boolean bAccel, bool bManualStop = false)
{
	TLoad L;
	Start (Mode, bAccel);
	if (bManualStop) S->TapeStop ();
	TypeLoad ();
	L.bPlayed = tape.IsPlaying ();
	unsigned n;
	for (n = 0; n < (Mode == TapeModeFlash ? 300 : 5000) && (Mode == TapeModeFlash || tape.IsPlaying ()); n++)
	{
		run (1);
	}
	L.nFrames = n;
	L.Prog = Program ();
	L.bAutoStopped = !tape.IsPlaying () && !tape.IsAtEnd ();	// a mitad del último bloque
	return L;
}

// Un cargador que entra directamente en 0x0562 (sin la trampa de 0x0556):
// 100 bytes en 0x8000, con DI y el flag 0xFF en A'
static void JumpToLoader (void)
{
	u16 nSP = S->m_CPU.getRegSP () - 2;
	S->poke8 (nSP, 0x00); S->poke8 (nSP + 1, 0x00);		// vuelta (no se llega)
	S->m_CPU.setRegSP (nSP);
	S->m_CPU.setRegIX (0x8000);
	S->m_CPU.setRegDE (100);
	S->m_CPU.setRegAFx (0xFF01);				// flag y LOAD
	S->m_CPU.setIFF1 (false);
	S->m_CPU.setIFF2 (false);
	S->m_CPU.setRegPC (0x0562);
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

static bool ParityOK (const std::vector<u8> &B)
{
	u8 n = 0;
	for (u8 b : B) n ^= b;
	return n == 0;
}

// 10 PRINT 9 y SAVE "x"
static void SaveProgram (void)
{
	press ({key ('1')}); press ({key ('0')});
	type ("print 9"); press ({ENTER});
	run (10);
	type ("save");
	press ({SS, K (5, 0)}); press ({key ('x')}); press ({SS, K (5, 0)});
	press ({ENTER});
}

int main (void)
{
	S = new CSpectrum (&kb, &tape);
	HSP = ReadFile (ROMDIR "zx48k_hsp.rom");
	chk ("zx48k_hsp.rom de 16 KB", HSP.size () == 0x4000);
	if (HSP.size () != 0x4000) return 1;
	MakeTAP ();

	// el BASIC, letra a letra
	S->SetModelROM (Model48K, HSP.data ());
	S->SetModel (Model48K);
	S->Reset ();
	run (150);
	chk ("arranca: el copyright abajo", Row (23).find ("1982 Sinclair Research Ltd") != std::string::npos);
	type ("print sqr 2");
	press ({ENTER});
	run (40);
	chk ("PRINT SQR 2: 1.4142136", Row (0).compare (0, 9, "1.4142136") == 0 && Row (23).compare (0, 4, "0 OK") == 0);
	press ({ENTER});
	run (10);
	type ("10 for i");
	press ({SS, key ('l')});		// =
	type ("1 to 3");
	press ({SS, key ('z')});		// :
	type (" print i");
	press ({SS, key ('z')});
	type (" next i\n");
	run (20);
	type ("run\n");
	run (60);
	chk ("un programa con FOR ... NEXT: 1, 2 y 3", Row (0)[0] == '1' && Row (1)[0] == '2' && Row (2)[0] == '3'
						       && Row (23).compare (0, 4, "0 OK") == 0);
	press ({ENTER});
	run (10);
	type ("circle 128");
	press ({SS, key ('n')});		// ,
	type ("88");
	press ({SS, key ('n')});
	type ("60\n");
	run (30);
	chk ("CIRCLE: dibuja el círculo", InkPixels (0, 21) > 300 && Row (23).compare (0, 4, "0 OK") == 0);

	// carga en los cuatro modos
	TLoad Flash = Load (TapeModeFlash, TRUE);
	chk ("instantánea: carga el programa sin reproducir la cinta", Flash.Prog == Expected && !Flash.bPlayed
									&& !tape.IsPlaying ());

	TLoad Fast = Load (TapeModeFast, TRUE);
	chk ("rápida: LOAD \"\" arranca la cinta", Fast.bPlayed);
	chk ("rápida con aceleración: el programa", Fast.Prog == Expected);
	chk ("rápida: se para sola cuando el programa deja de leer", Fast.bAutoStopped);
	chk ("rápida: IsTapeAccelerating", (Start (TapeModeFast, TRUE), TypeLoad (), S->IsTapeAccelerating ()));

	TLoad Slow = Load (TapeModeFast, FALSE);
	chk ("rápida sin aceleración: el programa", Slow.Prog == Expected && Slow.bAutoStopped);

	TLoad Normal = Load (TapeModeNormal, TRUE);
	chk ("normal: el programa", Normal.Prog == Expected && Normal.bPlayed && Normal.bAutoStopped);
	chk ("normal: no es IsTapeAccelerating", (Start (TapeModeNormal, TRUE), TypeLoad (),
	     tape.IsPlaying () && !S->IsTapeAccelerating ()));

	// la aceleración adelanta los flancos de los datos: la cinta acaba antes
	printf ("cuadros: rápida %u, sin aceleración %u, normal %u\n", Fast.nFrames, Slow.nFrames, Normal.nFrames);
	chk ("aceleración: la cinta acaba en menos cuadros", Fast.nFrames * 10 < Slow.nFrames * 9);
	chk ("sin aceleración, como a velocidad real", Slow.nFrames == Normal.nFrames);

	// parada manual: LOAD "" la vuelve a arrancar (trampa de 0x0556)
	TLoad Manual = Load (TapeModeFast, TRUE, true);
	chk ("tras parar a mano, LOAD \"\" arranca la cinta", Manual.bPlayed && Manual.Prog == Expected);

	// arranque automático, con un cargador que no pasa por 0x0556; la cinta
	// está parada a mitad del bloque que nadie lee
	JumpToLoader ();
	run (30);
	chk ("un cargador propio arranca la cinta", tape.IsPlaying ());
	run (150);
	chk ("y no se para mientras el cargador lee (más de 2 s)", tape.IsPlaying ());

	Load (TapeModeFast, TRUE);
	S->TapeStop ();
	JumpToLoader ();
	run (30);
	chk ("tras parar a mano, un cargador propio no la arranca", !tape.IsPlaying ());

	// SAVE instantáneo
	CTestSave Save;
	S->SetSaveHandler (&Save);
	S->SetTapeMode (TapeModeFlash);
	S->Reset ();
	run (150);
	SaveProgram ();
	run (100);
	press ({ENTER});		// "Start tape, then press any key"
	run (100);
	chk ("SAVE: dos bloques", Save.Blocks.size () == 2);
	if (Save.Blocks.size () == 2)
	{
		const std::vector<u8> &H = Save.Blocks[0], &D = Save.Blocks[1];
		chk ("SAVE: cabecera de programa \"x\"", H.size () == 19 && H[0] == 0x00 && H[1] == 0 && H[2] == 'x');
		chk ("SAVE: datos con flag FF", D.size () > 2 && D[0] == 0xFF);
		chk ("SAVE: paridad", ParityOK (H) && ParityOK (D));
	}

	// grabación por pulsos (sin trampa: la ROM graba "al aire", aunque haya
	// un CTapeSaveHandler)
	Save.Blocks.clear ();
	S->Reset ();
	run (150);
	chk ("grabación: empieza", S->StartRecording () && S->IsRecording () && !S->IsRecordingEarInput ());
	SaveProgram ();
	run (100);
	press ({ENTER});
	run (500);
	S->StopRecording ();
	chk ("grabación: SAVE no usa la trampa", Save.Blocks.empty ());
	S->SetSaveHandler (0);
	unsigned nLength, nPulses, nRate;
	const u8 *pRec = S->GetRecording (&nLength, &nPulses, &nRate);
	// cabecera: 8063 pulsos de guía + 2 + 19 bytes; datos: 3223 + 2 + bytes
	chk ("grabación: frecuencia de muestreo (3,5 MHz / 16)", nRate == 3500000 / 16);
	chk ("grabación: los pulsos de los dos bloques", pRec != 0 && nPulses > 8063 + 2 + 19 * 16 + 3223 + 2
						   && nPulses < 8063 + 3223 + 400 * 16);
	chk ("grabación: un pulso del tono guía (2168 t-states = 135 muestras)",
	     pRec != 0 && nLength > 1000 && (pRec[500] == 135 || pRec[500] == 136));
	chk ("grabación: parada", !S->IsRecording ());
	S->FreeRecording ();
	S->GetRecording (&nLength, &nPulses, &nRate);
	chk ("grabación: liberada", nLength == 0 && nPulses == 0);

	printf (fails == 0 ? "todo OK\n" : "%d FALLOS\n", fails);
	return fails != 0;
}
