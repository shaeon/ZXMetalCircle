// Inves Spectrum+ (Investrónica, 1986), con roms/inves.rom: lo que hace su
// TAHC10 de Texas Instruments en lugar de la ULA (imd.guru, ZEsarUX,
// pico-spec-inves):
//
//  - Arranca (su ROM: «Sistema preparado» en vez del © de Sinclair).
//  - RAM al encender: FF en las direcciones pares y 00 en las impares,
//    también la de debajo de la ROM.
//  - Escribir en 0000-3FFF va a esa RAM; al leer se ve la ROM.
//  - OUT al puerto FE: el valor con AND de la RAM de la dirección del puerto
//    (por debajo de 0x4000, la de debajo de la ROM).
//  - Altavoz: XOR de MIC y altavoz (los dos a la vez, silencio).
//  - Sin bus flotante: los puertos libres dan FF. Kempston con A5 = 0.
//  - Al aceptar cada INT escribe FF en I:R (con R ya sumado), en IM 1 y 2.
//  - Sin contención, ni de memoria ni de puertos.
//  - Las 59 líneas de borde de arriba son las del final del cuadro: la parte
//    de arriba de la imagen es del color del borde (no negra).
//  - Snapshots de 48K: se cargan en el Inves si es el modelo puesto.
//  - «Error de brillo» (aproximado): primer píxel azul en una celda negra con
//    brillo a la derecha de una sin brillo; apagado, nada.
//
//   (con las mismas FLAGS y CORE que las demás pruebas de la Action)
//   g++ $FLAGS -o inves_test inves_test.cpp $CORE roms_host.S
#include "testutil.h"
#include "snapshot.h"

static u8 Low (u16 a)	{ return S->m_Mem.GetLowRAM ()[a]; }

int main (void)
{
	S = new CSpectrum (&kb, &tape);
	std::vector<u8> ROM = ReadFile (ROMDIR "inves.rom");
	chk ("inves.rom de 16 KB", ROM.size () == 0x4000);
	if (ROM.size () != 0x4000) return 1;
	S->SetModelROM (ModelInves, ROM.data ());
	S->SetModel (ModelInves);
	chk ("el modelo es el Inves", S->GetModel () == ModelInves);

	// RAM al encender
	chk ("RAM baja: FF en las pares y 00 en las impares", Low (0x00FE) == 0xFF && Low (0x00FF) == 0x00
							    && Low (0x3FFE) == 0xFF && Low (0x3FFF) == 0x00);
	chk ("RAM normal: igual", S->peek8 (0x8000) == 0xFF && S->peek8 (0x8001) == 0x00);

	// escribir en la ROM: va a la RAM de debajo; se sigue leyendo la ROM
	u8 nROM = S->peek8 (0x1234);
	S->poke8 (0x1234, nROM ^ 0x5A);
	chk ("escribir en 0000-3FFF: a la RAM de debajo", Low (0x1234) == (u8) (nROM ^ 0x5A));
	chk ("y al leer, la ROM", S->peek8 (0x1234) == nROM && nROM == ROM[0x1234]);

	// OUT al FE con AND de la RAM
	S->poke8 (0x00FE, 0xF8);		// RAM bajo la ROM en 0x00FE: sin los bits del borde
	S->outPort (0x00FE, 0x07);
	chk ("OUT (0x00FE),7 con F8 debajo: borde 0", (S->m_nPortFE & 0x07) == 0);
	S->outPort (0x01FE, 0x07);		// 0x01FE: FF (par)
	chk ("OUT (0x01FE),7 con FF: borde 7", (S->m_nPortFE & 0x07) == 7);
	S->poke8 (0x80FE, 0x02);
	S->outPort (0x80FE, 0x07);
	chk ("OUT (0x80FE),7 con 02 en la RAM normal: borde 2", (S->m_nPortFE & 0x07) == 2);

	// altavoz: XOR de MIC (bit 3) y altavoz (bit 4)
	S->outPort (0x01FE, 0x10);
	int nSpk = S->m_Audio.m_nBeeper;
	S->outPort (0x01FE, 0x18);
	int nBoth = S->m_Audio.m_nBeeper;
	S->outPort (0x01FE, 0x08);
	int nMic = S->m_Audio.m_nBeeper;
	S->outPort (0x01FE, 0x00);
	int nNone = S->m_Audio.m_nBeeper;
	chk ("altavoz: MIC XOR SPK (los dos, como ninguno)", nSpk == nMic && nSpk != nNone && nBoth == nNone);

	// puertos libres y Kempston
	chk ("puerto 0xFF: FF (sin bus flotante)", S->inPort (0x40FF) == 0xFF && S->inPort (0x00FF) == 0xFF);
	kb.SetJoystickMode (JoystickKempston);
	chk ("Kempston en cualquier puerto con A5 = 0 (0xDF)", S->inPort (0x00DF) == kb.ReadKempston ());
	chk ("puerto impar con A5 = 1: FF", S->inPort (0x00FD) == 0xFF);

	// sin contención
	bool bNone = true;
	for (int t = 0; t < 70908; t++) bNone = bNone && S->m_ULA.Delay (t) == 0;
	chk ("sin contención en todo el cuadro", bNone);

	// la escritura de FF en I:R al aceptar la INT
	S->m_CPU.setRegI (0x80);
	S->m_CPU.setRegR (0x10);
	S->poke8 (0x8011, 0x12);
	S->interruptHandlingTime (7);
	chk ("INT: FF en I:R con R + 1 (0x8011)", S->peek8 (0x8011) == 0xFF);
	S->m_CPU.setRegI (0x80);
	S->m_CPU.setRegR (0xFF);		// bit 7 a 1: se conserva, el resto da la vuelta
	S->poke8 (0x8080, 0x12);
	S->interruptHandlingTime (7);
	chk ("INT: el bit 7 de R se conserva (0x8080)", S->peek8 (0x8080) == 0xFF);
	S->m_CPU.setRegI (0x3F);		// la de la ROM: cae en la RAM de debajo
	S->m_CPU.setRegR (0x00);
	S->poke8 (0x3F01, 0x12);
	S->interruptHandlingTime (7);
	chk ("INT con I = 3F: en la RAM de debajo de la ROM", Low (0x3F01) == 0xFF);
	S->m_CPU.setRegI (0x80);
	S->m_CPU.setRegR (0x20);
	S->poke8 (0x8021, 0x12);
	S->interruptHandlingTime (1);		// la NMI
	chk ("la NMI no escribe", S->peek8 (0x8021) == 0x12);

	// arranque, y el borde de arriba: el del final del cuadro
	S->Reset ();
	run (200);
	bool bText = false;
	for (u16 a = 0x5000; a < 0x5800 && !bText; a++) bText = S->peek8 (a) != 0 && S->peek8 (a) != 0xFF;
	chk ("arranca (algo escrito abajo en la pantalla)", bText);
	TPixel *pScreen = S->m_ULA.GetScreen ();
	TPixel nTop = pScreen[2 * SCREEN_WIDTH + SCREEN_WIDTH / 2];
	TPixel nBottom = pScreen[(SCREEN_HEIGHT - 3) * SCREEN_WIDTH + SCREEN_WIDTH / 2];
	chk ("el borde de arriba se pinta (como el de abajo, no negro)", nTop == nBottom && nTop != S->m_ULA.GetStdColor (0));

	// snapshot de 48K en el Inves
	static u8 Buffer[SNAPSHOT_MAX_SIZE];
	unsigned nSize = S->SaveState (0, Buffer, sizeof Buffer);
	CSpectrum *T = new CSpectrum (&kb, &tape);
	T->SetModelROM (ModelInves, ROM.data ());
	T->SetModel (ModelInves);
	chk ("snapshot .z80 del Inves, de vuelta en el Inves",
	     nSize > 0 && T->LoadState (Buffer, nSize, "f.z80") == 0 && T->GetModel () == ModelInves);
	T->SetModel (Model128K);
	T->LoadState (Buffer, nSize, "f.z80");
	chk ("y en otro modelo, en el 48K", T->GetModel () == Model48K);

	// «Error de brillo»: celda (0,1) negra con brillo, su izquierda sin brillo
	S->m_CPU.setRegPC (0x8000);		// un bucle quieto, sin interrupciones
	S->poke8 (0x8000, 0x18); S->poke8 (0x8001, 0xFE);	// JR $
	S->m_CPU.setIFF1 (false);
	S->m_CPU.setIFF2 (false);
	S->poke8 (0x5800, 0x38);		// papel blanco, sin brillo
	S->poke8 (0x5801, 0x40);		// tinta y papel negros con brillo
	S->poke8 (0x4000, 0x00);
	S->poke8 (0x4001, 0x00);		// la primera línea, todo papel
	unsigned nPix = 56 * SCREEN_WIDTH + 64 + 8;	// el primer píxel de la celda 1
	S->SetInvesBrightError (FALSE);
	run (1);
	chk ("sin «Error de brillo»: el primer píxel, negro", pScreen[nPix] == S->m_ULA.GetStdColor (8));
	S->SetInvesBrightError (TRUE);
	run (1);
	chk ("con él: azul", pScreen[nPix] == S->m_ULA.GetStdColor (1) && pScreen[nPix + 1] == S->m_ULA.GetStdColor (8));
	S->poke8 (0x5800, 0x78);		// la de la izquierda con brillo
	run (1);
	chk ("con la de la izquierda con brillo: negro", pScreen[nPix] == S->m_ULA.GetStdColor (8));
	S->SetModel (Model48K);
	chk ("el «Error de brillo» solo en el Inves", !S->m_ULA.IsBrightError ());

	printf (fails == 0 ? "todo OK\n" : "%d FALLOS\n", fails);
	return fails != 0;
}
