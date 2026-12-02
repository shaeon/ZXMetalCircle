// Bus flotante del +2A/+3 (el «+2A/+3 Floating Bus Test» de Hikaru; como
// ESPectrum y CLK): fuera de las lecturas de la Gate Array, los puertos
// libres de la familia del 0x0FFD dan el último valor que pasó por el bus de
// la memoria lenta, con el bit 0 a 1:
//
//  - Lo deja la CPU al leer, escribir o leer código en los bancos 4-7, estén
//    donde estén (también el 4, 6 o 7 en 0xC000), no solo en 0x4000-0x5FFF.
//  - Los bancos 0-3 no lo tocan.
//  - Otros puertos libres y la paginación bloqueada: FF.
//
//   (con las mismas FLAGS y CORE que las demás pruebas de la Action)
//   g++ $FLAGS -o plus3bus_test plus3bus_test.cpp $CORE roms_host.S
#include "testutil.h"

static u8 Rom[65536];

// En el borde de arriba: la última lectura de la Gate Array fue del cuadro
// anterior, así que manda lo último de la CPU
static u8 Bus (void)
{
	S->m_nTstates = 2000;
	return S->inPort (0x0FFD);
}

int main (void)
{
	S = new CSpectrum (&kb, &tape);
	S->SetModelROM (ModelPlus3, Rom);
	S->SetModel (ModelPlus3);
	run (1);

	S->m_nTstates = 1000;
	S->poke8 (0x4000, 0x40);
	chk ("escribir en 0x4000 (banco 5): 0x41", Bus () == 0x41);
	S->m_nTstates = 1000;
	S->poke8 (0x7000, 0x70);
	chk ("escribir en 0x7000 (banco 5, fuera de la pantalla): 0x71", Bus () == 0x71);

	S->outPort (0x7FFD, 0x04);		// banco 4 en 0xC000
	S->m_nTstates = 1000;
	S->poke8 (0xC123, 0xC4);
	chk ("escribir en 0xC123 con el banco 4: 0xC5", Bus () == 0xC5);
	S->m_nTstates = 1000;
	S->peek8 (0x4000);
	chk ("leer 0x4000 (0x40): 0x41", Bus () == 0x41);
	S->m_nTstates = 1000;
	S->peek8 (0xC123);
	chk ("leer 0xC123 con el banco 4: 0xC5", Bus () == 0xC5);

	S->outPort (0x7FFD, 0x00);		// banco 0: rápido
	S->m_nTstates = 1000;
	S->poke8 (0xC000, 0x10);
	S->poke8 (0x8000, 0x22);		// banco 2: rápido
	chk ("los bancos 0 y 2 no lo tocan: sigue 0xC5", Bus () == 0xC5);

	S->poke8 (0x6000, 0x3C);
	S->m_nTstates = 1000;
	S->fetchOpcode (0x6000);
	chk ("leer código en 0x6000 (0x3C): 0x3D", Bus () == 0x3D);

	chk ("otro puerto libre (0x1FFF, A12 = 1): FF", S->inPort (0x1FFF) == 0xFF);
	S->outPort (0x7FFD, 0x20);		// bloqueo de paginación
	chk ("con la paginación bloqueada: FF", Bus () == 0xFF);

	printf (fails == 0 ? "todo OK\n" : "%d FALLOS\n", fails);
	return fails != 0;
}
