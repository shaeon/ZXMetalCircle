// samcoupe_test.cpp - El SAM Coupé (samcoupe.cpp)
//
//  Con programas de prueba en una ROM nuestra:
//  - la paginación (LMPR, HMPR), la ROM en A y D, la zona A protegida y el de
//    256K
//  - la espera de la RAM: 1 de cada 8 dibujando, 1 de cada 4 en el borde; la
//    ROM, sin espera; los puertos del ASIC
//  - las INT del cuadro y de línea, y el puerto F9
//  - los cuatro modos, la CLUT, el FLASH y un cambio de color a mitad de línea
//  - el teclado: el del PC y las combinaciones del Spectrum
//  Con la de verdad (roms/samcoupe.rom): el arranque, con los instantes que se
//  compararon con el modelo de SimCoupe (1500 cuadros, 1277244 accesos a los
//  puertos, idénticos), y PRINT 2+2.
//
//   g++ $FLAGS -o samcoupe_test samcoupe_test.cpp $CORE $S/samcoupe.cpp roms_host.S
#include "samcoupe.h"
#include "zxkeyboard.h"
#include "palette.h"
#include <stdio.h>
#include <string.h>

static int s_nFails = 0;
static void chk (const char *pName, bool bOK)
{
	printf ("%s %s\n", bOK ? "ok   " : "FALLO", pName);
	s_nFails += !bOK;
}

static CZXKeyboard Kbd;
static CHostInput In;
static CSAMCoupe *S;
static u8 ROM[SAM_ROM_SIZE];

static void run (int n)
{
	for (int i = 0; i < n; i++)
	{
		S->RunFrame ();
		S->GetAudio ()->ClearBuffer ();
	}
}

static u32 Hash (const void *p, size_t n)
{
	u32 h = 2166136261U;
	for (size_t i = 0; i < n; i++)
	{
		h = (h ^ ((const u8 *) p)[i]) * 16777619U;
	}
	return h;
}

// Un acceso en el t-state t: lo que tarda, con la espera
static int Peek (int t, u16 nAddress)	{ S->SetTstates (t); S->peek8 (nAddress); return S->GetTstates () - t; }
static void Out (u16 nPort, u8 nValue)	{ S->outPort (nPort, nValue); }
static TPixel Pixel (int x, int y)	{ return S->GetScreenBuffer ()[(BORDER_TOP + y) * SCREEN_WIDTH + BORDER_LEFT + x]; }
static TPixel Wide (int x, int y)	{ return S->GetWideLines ()->Pixels[y][x]; }
static TPixel C (u8 n)			{ return RGB565 (CSAMCoupe::ColorRGB (n)); }

static bool Keys (u8 nMod, u8 nHID, const char *pWant)	// las 9 filas, en hexadecimal
{
	u8 Raw[6] = {nHID}, M[9];
	In.UpdateFromReport (nMod, Raw);
	S->GetSAMKeyboard ()->Read (M);
	Raw[0] = 0;
	In.UpdateFromReport (0, Raw);
	char Got[20];
	for (int i = 0; i < 9; i++)
	{
		sprintf (Got + 2 * i, "%02X", M[i]);
	}
	if (strcmp (Got, pWant) != 0) printf ("  %02X+%02X: %s\n", nMod, nHID, Got);
	return strcmp (Got, pWant) == 0;
}

static bool Spec (int r1, int b1, int r2, int b2, int r3, int b3, const char *pWant)
{
	u8 Sp[8] = {0}, M[9];
	Sp[r1] |= 1 << b1;
	if (r2 >= 0) Sp[r2] |= 1 << b2;
	if (r3 >= 0) Sp[r3] |= 1 << b3;
	CSAMKeyboard::FromSpectrum (Sp, M);
	char Got[20];
	for (int i = 0; i < 9; i++)
	{
		sprintf (Got + 2 * i, "%02X", M[i]);
	}
	if (strcmp (Got, pWant) != 0) printf ("  %s\n", Got);
	return strcmp (Got, pWant) == 0;
}

int main (void)
{
	S = new CSAMCoupe (&Kbd);
	In.SetMachineInput (S->GetInput ());

	// DI; HALT: el Z80 se queda quieto
	memset (ROM, 0, sizeof ROM);
	ROM[0] = 0xF3;
	ROM[1] = 0x76;
	ROM[0x4000] = 0xA1;
	S->SetROM (ROM);
	chk ("al encender: ROM 0 en A, páginas 1, 0 y 1", S->ReadMemory (0) == 0xF3 && S->DebugBank (0x4000) == 1
	     && S->DebugBank (0x8000) == 0 && S->DebugBank (0xC000) == 1);
	chk ("la RAM al encender: 00 y FF, de 128 en 128", S->ReadMemory (0x4000) == 0 && S->ReadMemory (0x4080) == 0xFF);
	Out (0xFE, 5);
	chk ("el ASIC, dormido los primeros 49 ms: no hace caso", S->inPort (0xFEFE) == 0);
	run (3);

	Out (0xFA, 0x1F);
	Out (0xFB, 4);
	chk ("LMPR 1F: B, la página 0 (da la vuelta); HMPR 4: C y D, 4 y 5",
	     S->DebugBank (0x4000) == 0 && S->DebugBank (0x8000) == 4 && S->DebugBank (0xC000) == 5);
	Out (0xFA, 0x5F);
	chk ("LMPR con el bit 6: la ROM 1 en D", S->ReadMemory (0xC000) == 0xA1);
	S->WriteMemory (0xC000, 0x55);
	chk ("la ROM no se escribe", S->ReadMemory (0xC000) == 0xA1);
	Out (0xFA, 0x23);
	S->WriteMemory (0x0100, 0x77);
	Out (0xFA, 0xA3);
	S->WriteMemory (0x0100, 0x11);
	chk ("LMPR con el bit 5: RAM en A; con el 7, protegida", S->ReadMemory (0x0100) == 0x77 && S->GetPage (3)[0x100] == 0x77);
	Out (0xFB, 0x80);
	chk ("la memoria externa, no la hay: FF", S->ReadMemory (0x8000) == 0xFF && S->ReadMemory (0xC000) == 0xFF);
	Out (0xFB, 0);
	Out (0xFA, 0);
	chk ("los registros se leen", S->inPort (0xFA) == 0 && S->inPort (0xFB) == 0 && (S->inPort (0xFC) & 0x80));

	// la espera (modo 4): el acceso cae en t+2
	Out (0xFC, 0x60);
	const int nLine = (SAM_TOP_LINES + 10) * SAM_LINE_TSTATES;
	bool b8 = true, b4 = true, bROM = true;
	for (int i = 0; i < 8; i++)
	{
		b8 = b8 && Peek (nLine + 200 + i, 0x8000) == 3 + (7 - ((i + 4) & 7));
		b4 = b4 && Peek (nLine + 40 + i, 0x8000) == 3 + (3 - ((i + 4) & 3)) && Peek (40 + i, 0x8000) == 3 + (3 - ((i + 4) & 3));
		bROM = bROM && Peek (nLine + 200 + i, 0x0000) == 3;
	}
	chk ("la espera: 1 de cada 8 en la imagen", b8);
	chk ("1 de cada 4 en el borde", b4);
	chk ("la ROM, sin espera", bROM);
	Out (0xFE, 0x80);
	chk ("con la pantalla apagada, 1 de cada 4", Peek (nLine + 204, 0x8000) == 3 + (3 - (8 & 3)));
	Out (0xFE, 0);
	Out (0xFC, 0);
	chk ("modo 1: también en franjas del borde", Peek (40 + 4, 0x8000) == 3 + 7 && Peek (40 + 24 + 4, 0x8000) == 3 + 3);
	S->SetTstates (1000);
	Out (0xF8, 0);
	chk ("los puertos del ASIC, 1 de cada 8", S->GetTstates () == 1000 + 3 + (7 - ((1003 + 2) & 7)) + 1);

	// las INT
	Out (0xF9, 20);
	S->SetTstates (100);
	bool bInt = S->isActiveINT () && (S->inPort (0xFFF9) & 0x1F) == 0x17;
	S->SetTstates (128);
	bInt = bInt && !S->isActiveINT ();
	chk ("la INT del cuadro: 128 t-states, bit 3 de F9", bInt);
	S->SetTstates ((SAM_TOP_LINES + 20) * SAM_LINE_TSTATES - 1);
	bInt = !S->isActiveINT ();
	S->SetTstates ((SAM_TOP_LINES + 20) * SAM_LINE_TSTATES + 50);
	chk ("la de línea: al empezar la línea pedida, bit 0", bInt && S->isActiveINT () && (S->inPort (0xFFF9) & 0x1F) == 0x1E);
	Out (0xF9, 0xFF);

	// la imagen, en la página 8
	S->Reset ();
	run (3);
	for (unsigned i = 0; i < 16; i++)
	{
		Out (0xF8 | i << 8, i * 8 + 1);
	}
	Out (0xFE, 2);
	Out (0xFB, 8);
	u8 *p = S->GetPage (8);
	memset (p, 0, 2 * SAM_PAGE_SIZE);
	Out (0xFC, 0x68);
	p[128 * 5] = 0x3C;			// modo 4: colores 3 y 12
	run (2);
	chk ("modo 4: 16 colores, dos por byte", Pixel (0, 5) == C (3 * 8 + 1) && Pixel (1, 5) == C (12 * 8 + 1) && Pixel (2, 5) == C (1));
	chk ("el borde, de la CLUT", Pixel (-1, 5) == C (17) && Pixel (0, -56) == C (17) && Pixel (0, 247) == C (17));
	chk ("sin líneas de 512", !S->GetWideLines ()->Wide[BORDER_TOP + 5]);

	Out (0xFC, 0x48);
	p[128 * 6] = 0x1B;			// modo 3: 0 1 2 3
	run (2);
	chk ("modo 3: 512 píxeles, 4 colores (el 1 y el 2, cambiados)", S->GetWideLines ()->Wide[BORDER_TOP + 6]
	     && Wide (0, 6) == C (1) && Wide (1, 6) == C (17) && Wide (2, 6) == C (9) && Wide (3, 6) == C (25));
	Out (0xFB, 0x28);			// (HMPR: los colores 4-7)
	run (2);
	chk ("modo 3: los cuatro, elegidos por HMPR", Wide (3, 6) == C (7 * 8 + 1));
	Out (0xFB, 8);

	Out (0xFC, 0x28);			// modo 2: el atributo de cada línea
	p[32 * 7] = 0x80;
	p[0x2000 + 32 * 7] = 0x46;		// BRIGHT, tinta 6, papel 8
	run (2);
	chk ("modo 2: atributo por línea; el bit 6 vale 8", Pixel (0, 7) == C (14 * 8 + 1) && Pixel (1, 7) == C (8 * 8 + 1) && Pixel (0, 8) == C (1));

	Out (0xFC, 0x08);			// modo 1: el del Spectrum
	memset (p, 0, 0x1B00);
	p[0x0100] = 0x80;			// línea 1
	p[0x1800] = 0x82;			// FLASH, tinta 2, papel 0
	run (2);
	TPixel n0 = Pixel (0, 1), n1 = Pixel (1, 1);
	run (16);
	chk ("modo 1, y el FLASH cada 16 cuadros", ((n0 == C (17) && n1 == C (1)) || (n0 == C (1) && n1 == C (17)))
	     && Pixel (0, 1) == n1 && Pixel (1, 1) == n0);

	// un color cambiado a mitad de la línea 100: el haz va 64 t-states detrás
	Out (0xFC, 0x68);
	memset (p, 0, 2 * SAM_PAGE_SIZE);
	run (2);
	S->SetTstates ((SAM_TOP_LINES + 100) * SAM_LINE_TSTATES + 64 + 64 + 128 - 4);	// (el OUT, en el píxel 128)
	Out (0xF8, 0x7F);
	S->RunFrame ();
	S->GetAudio ()->ClearBuffer ();
	int nChange = -1;
	for (int x = 0; x < 256 && nChange < 0; x++)
	{
		if (Pixel (x, 100) == C (0x7F)) nChange = x;
	}
	chk ("la CLUT a mitad de línea: desde donde va el haz", nChange == 128 && Pixel (0, 99) == C (1) && Pixel (0, 101) == C (0x7F));

	// escribir en la pantalla detrás y delante del haz
	S->SetTstates ((SAM_TOP_LINES + 100) * SAM_LINE_TSTATES);
	S->WriteMemory (0x8000 + 128 * 50, 0x55);
	S->WriteMemory (0xC000 + 128 * 150 - 0x4000, 0x55);
	S->RunFrame ();
	S->GetAudio ()->ClearBuffer ();
	bool bBehind = Pixel (0, 50) == C (0x7F) && Pixel (0, 150) == C (41);
	run (1);
	chk ("lo que se escribe detrás del haz sale en el cuadro siguiente", bBehind && Pixel (0, 50) == C (41));

	chk ("la paleta: 0 negro, 7F blanco, 8 gris oscuro", CSAMCoupe::ColorRGB (0) == 0 && CSAMCoupe::ColorRGB (0x7F) == 0xFFFFFF
	     && CSAMCoupe::ColorRGB (8) == 0x242424 && CSAMCoupe::ColorRGB (0x20) == 0x920000);

	// el teclado
	chk ("PC: A; Mayúsculas + A", Keys (0, 0x04, "000100000000000000") && Keys (HID_MOD_LSHIFT, 0x04, "010100000000000000"));
	chk ("PC: los cursores y F1 (numérico 1), teclas suyas", Keys (0, HID_KEY_UP, "000000000000000002") && Keys (0, 0x59, "200000000000000000"));
	chk ("PC: Ctrl, SYMBOL; el derecho, CONTROL", Keys (HID_MOD_LCTRL, 0, "000000000000000200") && Keys (HID_MOD_RCTRL, 0, "000000000000000001"));
	chk ("PC: ; es una tecla suya, sin SHIFT", Keys (HID_MOD_LSHIFT, 0x36, "000000000000200000"));
	chk ("Spectrum: CAPS SHIFT + 7, el cursor arriba", Spec (0, 0, 4, 3, -1, 0, "000000000000000002"));
	chk ("Spectrum: SYMBOL SHIFT + P, las comillas", Spec (7, 1, 5, 0, -1, 0, "000000000040000000"));
	chk ("Spectrum: SYMBOL SHIFT + 1, SHIFT + 1 (!)", Spec (7, 1, 3, 0, -1, 0, "010000010000000000"));
	chk ("Spectrum: los dos + 1, F1; + C, CONTROL + C", Spec (7, 1, 0, 0, 3, 0, "200000000000000000") && Spec (7, 1, 0, 0, 0, 3, "080000000000000001"));
	chk ("Spectrum: CAPS SHIFT + A, SHIFT + A", Spec (0, 0, 1, 0, -1, 0, "010100000000000000"));

	// el de 256K
	S->SetRAMSize (256);
	run (3);
	Out (0xFB, 20);
	S->WriteMemory (0x8000, 0x12);
	chk ("256K: de la página 16 en adelante no hay nada", S->ReadMemory (0x8000) == 0xFF && S->GetRAMSize () == 256);
	S->SetRAMSize (512);

	// la ROM de verdad
	FILE *f = fopen ("../../roms/samcoupe.rom", "rb");
	bool bRead = f != 0 && fread (ROM, 1, sizeof ROM, f) == sizeof ROM;
	if (f != 0) fclose (f);
	chk ("roms/samcoupe.rom", bRead);
	if (bRead)
	{
		S->SetROM (ROM);
		run (400);
		u32 h = Hash (S->GetScreenBuffer (), SCREEN_WIDTH * SCREEN_HEIGHT * sizeof (TPixel));
		printf ("  t %d, PC %04X, imagen %08X\n", S->GetTstates (), S->GetCPU ()->getRegPC (), h);
		chk ("arranca, con sus franjas y su mensaje", S->GetTstates () == 18 && h == 0xAAFF1B53);

		auto Type = [] (u8 nMod, u8 nKey)
		{
			u8 Raw[6] = {nKey};
			In.UpdateFromReport (nMod, Raw);
			run (5);
			Raw[0] = 0;
			In.UpdateFromReport (0, Raw);
			run (5);
		};
		Type (0, HID_KEY_ENTER);
		run (20);
		static const u8 Print[] = {0x13, 0x15, 0x0C, 0x11, 0x17, HID_KEY_SPACE, 0x1F, 0x30, 0x1F};	// print 2+2
		for (u8 k : Print)
		{
			Type (0, k);
		}
		Type (0, HID_KEY_ENTER);
		run (30);
		h = Hash (S->GetScreenBuffer (), SCREEN_WIDTH * SCREEN_HEIGHT * sizeof (TPixel));
		printf ("  imagen %08X\n", h);
		chk ("PRINT 2+2: 4 y 0 OK", h == 0x26E93E29);
	}
	printf (s_nFails ? "HAY FALLOS\n" : "todo OK\n");
	return s_nFails != 0;
}
