// Los modos de vídeo del SCLD de los Timex (paso T1b, ver guia-timex.md), en
// el TC2048, como los dibuja Fuse (display.c):
//
//  - 1: la segunda pantalla (píxeles y atributos de 0x6000).
//  - 2: color extendido (el atributo de cada línea de 8 píxeles en 0x6000 +
//    la dirección del píxel); 3: todo de 0x6000.
//  - 6: 512 x 192 en las líneas de 512 (columnas pares de 0x4000, impares de
//    0x6000), tinta de los bits 3-5 y papel el contrario, con brillo; el
//    borde, del color del papel; en la imagen normal, cada par de píxeles en
//    uno (tinta si alguno la tiene). 4, 5 y 7, los raros.
//  - Volver al modo 0 quita las marcas de 512 en el cuadro siguiente.
//  - Cambio de modo a mitad de línea: la parte de 512 y la normal (a doble
//    anchura) en la misma línea de 512.
//  - Las escrituras en 0x6000-0x7AFF repintan antes (IsScreenWrite).
//  - Solo los Timex dan líneas de 512 (GetWideLines).
//
//   (con las mismas FLAGS y CORE que las demás pruebas de la Action)
//   g++ $FLAGS -o timex_video_test timex_video_test.cpp $CORE roms_host.S
#include "testutil.h"

static TPixel *Scr;
static TPixel Pix (int nLine, int x)	{ return Scr[(BORDER_TOP + nLine) * SCREEN_WIDTH + BORDER_LEFT + x]; }
static TPixel Std (unsigned n)		{ return S->m_ULA.GetStdColor (n); }
static TWideLines *W (void)		{ return S->GetWideLines (); }

// Un cuadro con el modo nMode desde el principio
static void Frame (u8 nMode)
{
	S->outPort (0x00FF, nMode);
	run (1);
}

int main (void)
{
	S = new CSpectrum (&kb, &tape);
	std::vector<u8> ROM = ReadFile (ROMDIR "tc2048.rom");
	if (ROM.size () != 0x4000) { chk ("tc2048.rom", false); return 1; }
	S->SetModelROM (ModelTC2048, ROM.data ());
	S->SetModel (Model48K);
	chk ("el 48K no tiene líneas de 512", S->GetWideLines () == 0);
	S->SetModel (ModelTC2048);
	chk ("el TC2048, sí", S->GetWideLines () != 0);
	Scr = S->m_ULA.GetScreen ();

	// la CPU, quieta y sin interrupciones
	S->m_CPU.setRegPC (0x8000);
	S->poke8 (0x8000, 0x18); S->poke8 (0x8001, 0xFE);	// JR $
	S->m_CPU.setIFF1 (false);
	S->m_CPU.setIFF2 (false);

	for (u16 a = 0x4000; a < 0x5800; a++) S->poke8 (a, 0x00);
	for (u16 a = 0x5800; a < 0x5B00; a++) S->poke8 (a, 0x38);	// papel blanco
	for (u16 a = 0x6000; a < 0x7800; a++) S->poke8 (a, 0x00);
	for (u16 a = 0x7800; a < 0x7B00; a++) S->poke8 (a, 0x38);
	S->outPort (0x00FE, 0x01);					// borde azul

	// modo 1: la segunda pantalla
	S->poke8 (0x6000, 0xF0);
	S->poke8 (0x7800, 0x10);		// tinta negra, papel rojo
	Frame (0x01);
	chk ("modo 1: píxeles y atributo de 0x6000", Pix (0, 0) == Std (0) && Pix (0, 4) == Std (2));
	chk ("modo 1: el borde, el del FE", Scr[2 * SCREEN_WIDTH + 10] == Std (1));
	S->poke8 (0x6000, 0x00);
	S->poke8 (0x7800, 0x38);

	// modo 2: color extendido
	S->poke8 (0x4000, 0xFF);		// línea 0
	S->poke8 (0x4100, 0xFF);		// línea 1
	S->poke8 (0x6000, 0x02);		// tinta roja en la línea 0
	S->poke8 (0x6100, 0x04);		// tinta verde en la línea 1
	Frame (0x02);
	chk ("modo 2: un atributo por línea", Pix (0, 0) == Std (2) && Pix (1, 0) == Std (4));
	chk ("modo 2: sin líneas de 512", !W ()->Wide[BORDER_TOP]);
	Frame (0x03);
	chk ("modo 3: píxeles y atributo, los dos de 0x6000 (Fuse)",
	     Pix (0, 0) == Std (0) && Pix (0, 6) == Std (2) && Pix (0, 7) == Std (0));
	S->poke8 (0x4000, 0x00); S->poke8 (0x4100, 0x00);
	S->poke8 (0x6000, 0x00); S->poke8 (0x6100, 0x00);

	// modo 6: 512 con tinta azul (1) y papel amarillo (6), con brillo
	S->poke8 (0x4000, 0xAA);
	S->poke8 (0x6000, 0x0F);
	Frame (0x06 | (1 << 3));
	TPixel *p = W ()->Pixels[0];
	chk ("modo 6: las 192 líneas, de 512", W ()->Wide[BORDER_TOP] && W ()->Wide[BORDER_TOP + 191]);
	chk ("modo 6: 0x4000 a la izquierda (AA: tinta, papel...)",
	     p[0] == Std (9) && p[1] == Std (14) && p[6] == Std (9) && p[7] == Std (14));
	chk ("modo 6: 0x6000 a la derecha (0F)", p[8] == Std (14) && p[11] == Std (14) && p[12] == Std (9) && p[15] == Std (9));
	chk ("modo 6: en la imagen normal, cada par en uno (tinta si alguno)",
	     Pix (0, 0) == Std (9) && Pix (0, 3) == Std (9) && Pix (0, 4) == Std (14) && Pix (0, 6) == Std (9));
	chk ("modo 6: el borde, del color del papel", Scr[2 * SCREEN_WIDTH + 10] == Std (14)
						     && Scr[(SCREEN_HEIGHT - 3) * SCREEN_WIDTH + 10] == Std (14));
	Frame (0x06 | (7 << 3));
	chk ("modo 6 con tinta 7: blanco sobre negro", W ()->Pixels[0][0] == Std (15) && W ()->Pixels[0][1] == Std (8));

	// los raros
	S->poke8 (0x5800, 0x81);
	Frame (0x04);
	chk ("modo 4: la derecha, del atributo (81)", W ()->Pixels[0][8] == Std (8) && W ()->Pixels[0][9] == Std (15)
						      && W ()->Pixels[0][15] == Std (8));
	S->poke8 (0x5800, 0x38);
	S->poke8 (0x6000, 0xC3);
	Frame (0x07);
	chk ("modo 7: 0x6000 en las dos mitades", W ()->Pixels[0][0] == Std (8) && W ()->Pixels[0][2] == Std (15)
						 && W ()->Pixels[0][8] == Std (8) && W ()->Pixels[0][10] == Std (15));
	S->poke8 (0x6000, 0x0F);

	// vuelta al modo 0
	Frame (0x00);
	chk ("modo 0: sin líneas de 512 en el cuadro siguiente", !W ()->Wide[BORDER_TOP] && !W ()->Wide[BORDER_TOP + 191]);
	chk ("modo 0: la imagen normal (AA en 0x4000)", Pix (0, 0) == Std (0) && Pix (0, 1) == Std (7));
	chk ("modo 0: el borde, otra vez el del FE", Scr[2 * SCREEN_WIDTH + 10] == Std (1));

	// cambio a mitad de la línea 10: hasta la columna 16, 512; luego, normal
	for (u16 a = 0x6000; a < 0x7800; a++) S->poke8 (a, 0x55);
	CULA *U = &S->m_ULA;
	int nMid = MachineTiming[ModelTC2048].nFirstScrByte + 10 * 224 + 16 * 4 - 1;
	U->StartFrame ();
	U->SetTimexMode (0x06);
	U->UpdateScreen (nMid);
	U->SetTimexMode (0x00);
	U->EndFrame (1);
	TPixel *q = W ()->Pixels[10];
	chk ("a mitad de línea: las de antes, de 512; las de después, no",
	     W ()->Wide[BORDER_TOP + 9] && W ()->Wide[BORDER_TOP + 10] && !W ()->Wide[BORDER_TOP + 11]);
	chk ("la línea 10: 512 en la columna 15 (55) y normal, a doble anchura, en la 16",
	     q[15 * 16 + 14] != q[15 * 16 + 15] && q[16 * 16] == q[16 * 16 + 1] && q[16 * 16] == Pix (10, 128));

	// escribir en la segunda pantalla repinta antes
	chk ("0x6000-0x7AFF es pantalla en el TC2048", S->m_nScreenEnd == 0x3B00);
	S->SetModel (Model48K);
	chk ("y en el 48K, hasta 0x5AFF", S->m_nScreenEnd == 0x1B00);

	printf (fails == 0 ? "todo OK\n" : "%d FALLOS\n", fails);
	return fails != 0;
}
