// Soundrive 1.05 (soundrive=), en los modelos rusos: cuatro DAC de 8 bits,
// A y B a la izquierda, C y D a la derecha (Velesoft, «D/A for ZX»):
//
//  - Sin la opción, sus puertos no hacen nada.
//  - Modo 1: 0F, 1F, 4F y 5F (A0 = 1, A5 = 0; A4 el canal, A6 el lado; el
//    resto no se mira: 8F es el 0F); 2F (A5 = 1) y 0E (A0 = 0), no.
//  - Modo 2: F1, F3, F9 y FB (A0 = 1, A2 = 0; A1 el canal, A3 el lado; la
//    parte alta no se mira: 31 es el F1); F5, no.
//  - Suena: A y B solo a la izquierda, C y D solo a la derecha.
//  - El reset no borra los DAC; quitar la opción los deja en silencio (128).
//  - .SZX: bloque SDRV (el modo y los cuatro valores).
//
// En los demás modelos (el 48K), aunque esté puesto, no hace nada.
//
// Y el SpecDrum de Cheetah (specdrum=), en los de Sinclair y el TC2048 (no
// en el Pentagon): un DAC en el puerto DF (la parte
// alta no se mira), a los dos lados; sin la opción, nada; .SZX con el bloque
// DRUM de Fuse (el valor del DAC).
//
//   (con las mismas FLAGS y CORE que las demás pruebas de la Action)
//   g++ $FLAGS -o soundrive_test soundrive_test.cpp $CORE roms_host.S
#include "testutil.h"
#include <algorithm>

static void Out (u16 nPort, u8 nValue)
{
	S->m_nTstates = 100;
	S->outPort (nPort, nValue);
}

static bool Is (u8 a, u8 b, u8 c, u8 d)
{
	const u8 *v = S->m_SoundriveValue;
	return v[0] == a && v[1] == b && v[2] == c && v[3] == d;
}

// El pico de cada lado en un cuadro tras escribir nValue en nPort
static void Peak (u16 nPort, u8 nValue, int *pLeft, int *pRight)
{
	S->m_Audio.ClearBuffer ();
	S->m_nTstates = 100;
	S->outPort (nPort, nValue);
	S->m_Audio.AdvanceTo (S->m_pTiming->nTstatesFrame);
	S->m_Audio.EndFrame (S->m_pTiming->nTstatesFrame);
	*pLeft = *pRight = 0;
	for (unsigned k = 0; k < S->m_Audio.GetFrameCount (); k++)
	{
		*pLeft = std::max (*pLeft, abs ((int) S->m_Audio.GetBuffer ()[2 * k]));
		*pRight = std::max (*pRight, abs ((int) S->m_Audio.GetBuffer ()[2 * k + 1]));
	}
}

int main (void)
{
	S = new CSpectrum (&kb, &tape);
	static std::vector<u8> RP = ReadFile (ROMDIR "pentagon.rom");
	S->SetModelROM (ModelPentagon, RP.data ());
	S->SetModel (Model48K);
	S->Reset ();
	run (5);
	S->SetSoundriveModels (~0U); S->SetSoundriveMode (1);
	Out (0x0F, 0x11);
	chk ("Soundrive en el 48K: no hace nada", Is (128, 128, 128, 128));
	S->SetSoundriveModels (0);
	S->SetModel (ModelPentagon);
	S->Reset ();
	run (5);

	Out (0x0F, 0x11);
	chk ("sin la opción, nada", !S->IsSoundriveOn () && Is (128, 128, 128, 128));

	S->SetSoundriveModels (~0U); S->SetSoundriveMode (1);
	Out (0x0F, 0x10); Out (0x1F, 0x20); Out (0x4F, 0x30); Out (0x5F, 0x40);
	chk ("modo 1: 0F 1F 4F 5F, los DAC A B C D", Is (0x10, 0x20, 0x30, 0x40));
	Out (0x8F, 0x11); Out (0xFF5F, 0x44);
	chk ("modo 1: A7 y la parte alta no se miran (8F, FF5F)", Is (0x11, 0x20, 0x30, 0x44));
	Out (0x2F, 0x99); Out (0x0E, 0x99); Out (0xF1, 0x99);
	chk ("modo 1: 2F (A5 = 1), 0E (A0 = 0) y F1, no", Is (0x11, 0x20, 0x30, 0x44));

	S->SetSoundriveModels (~0U); S->SetSoundriveMode (2);
	Out (0xF1, 0x50); Out (0xF3, 0x60); Out (0xF9, 0x70); Out (0xFB, 0x80);
	chk ("modo 2: F1 F3 F9 FB, los DAC A B C D", Is (0x50, 0x60, 0x70, 0x80));
	Out (0x31, 0x51); Out (0x0F, 0x99); Out (0xF5, 0x99);
	chk ("modo 2: 31 es el F1; 0F y F5, no", Is (0x51, 0x60, 0x70, 0x80));

	S->Reset ();
	chk ("el reset no borra los DAC", Is (0x51, 0x60, 0x70, 0x80));

	S->SetSoundriveModels (0);
	chk ("quitarlo los deja en silencio", Is (128, 128, 128, 128));

	S->SetSoundriveModels (~0U); S->SetSoundriveMode (1);
	run (5);
	int nL, nR, nQL, nQR;
	Peak (0x0F, 0x80, &nQL, &nQR);
	Peak (0x0F, 0x80, &nQL, &nQR);
	Peak (0x0F, 0xFF, &nL, &nR);
	printf ("A: izquierda %d, derecha %d (callado %d %d)\n", nL, nR, nQL, nQR);
	chk ("suena: el A solo a la izquierda", nL > nQL + 1000 && nR <= nQR + 50);
	Peak (0x0F, 0x80, &nQL, &nQR);
	Peak (0x0F, 0x80, &nQL, &nQR);
	Peak (0x5F, 0xFF, &nL, &nR);
	printf ("D: izquierda %d, derecha %d (callado %d %d)\n", nL, nR, nQL, nQR);
	chk ("y el D solo a la derecha", nR > nQR + 1000 && nL <= nQL + 50);

	// .SZX
	Out (0x0F, 0x12); Out (0x1F, 0x34); Out (0x4F, 0x56); Out (0x5F, 0x78);
	static u8 Buffer[0x40000];
	unsigned nSize = S->SaveState (2, Buffer, sizeof Buffer);
	S->SetSoundriveModels (0);
	chk (".SZX con SDRV: vuelve el Soundrive con su modo y sus DAC",
	     nSize > 0 && S->LoadState (Buffer, nSize, "s.szx") == 0 && S->IsSoundriveOn () && S->GetSoundriveMode () == 1
	     && Is (0x12, 0x34, 0x56, 0x78));

	// SpecDrum
	S->SetSoundriveModels (0);
	S->SetSpecDrumModels (~0U);
	Out (0xDF, 0x66);
	chk ("SpecDrum en el Pentagon: no hace nada", S->m_nSpecDrumValue == 128);
	S->SetSpecDrumModels (0);
	S->SetModel (Model48K);
	S->Reset ();
	run (5);
	S->SetSpecDrumModels (0);
	Out (0xDF, 0x55);
	chk ("SpecDrum: sin la opción, nada", !S->IsSpecDrumOn () && S->m_nSpecDrumValue == 128);
	S->SetSpecDrumModels (~0U);
	Out (0x12DF, 0x55);
	Out (0xDE, 0x99); Out (0x5F, 0x99);
	chk ("SpecDrum: el DF (la parte alta no se mira); DE y 5F no", S->m_nSpecDrumValue == 0x55);
	Peak (0xDF, 0x80, &nQL, &nQR);
	Peak (0xDF, 0x80, &nQL, &nQR);
	Peak (0xDF, 0xFF, &nL, &nR);
	printf ("SpecDrum: izquierda %d, derecha %d (callado %d %d)\n", nL, nR, nQL, nQR);
	chk ("SpecDrum: suena a los dos lados", nL > nQL + 1000 && nR > nQR + 1000);
	S->Reset ();
	chk ("SpecDrum: el reset no lo borra", S->m_nSpecDrumValue == 0xFF);
	Out (0xDF, 0x42);
	nSize = S->SaveState (2, Buffer, sizeof Buffer);
	S->SetSpecDrumModels (0);
	chk (".SZX con DRUM (Fuse): vuelve el SpecDrum con su valor",
	     nSize > 0 && S->LoadState (Buffer, nSize, "d.szx") == 0 && S->IsSpecDrumOn () && S->m_nSpecDrumValue == 0x42);
	bool bDrum = false;
	for (unsigned i = 0; i + 9 <= nSize; i++)
	{
		if (memcmp (Buffer + i, "DRUM\x01\0\0\0\x42", 9) == 0) bDrum = true;
	}
	chk ("el bloque DRUM: longitud 1 y el valor, como Fuse", bDrum);

	printf (fails ? "%d FALLOS\n" : "todo bien\n", fails);
	return fails ? 1 : 0;
}
