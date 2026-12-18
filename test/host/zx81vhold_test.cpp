// La retención vertical del televisor del ZX81 (SetVHoldAuto). Un programa
// que hace la imagen a su aire, como QS Defenda: el generador de NMI
// apagado y una sincronía vertical larga (~70 líneas) en cada cuadro, de 354
// líneas (44 Hz) en vez de 310. Con la retención fija el televisor no
// engancha (la imagen rueda, como en una tele de verdad con el mando sin
// tocar); con la automática, sí; y al volver a 310 líneas, vuelve a su sitio.
//
//   (con las mismas FLAGS y CORE que las demás pruebas de la Action, y
//   zx81machine.cpp)
//   g++ $FLAGS -o zx81vhold_test zx81vhold_test.cpp $CORE $S/zx81machine.cpp $S/zx8xtapeout.cpp $S/zxprinter.cpp roms_host.S
#define private public			// (para mirar si el televisor engancha)
#include "zx81machine.h"
#undef private
#include "testutil.h"

static CZX81Machine *Z;

static void zrun (int n)
{
	for (int i = 0; i < n; i++)
	{
		Z->RunFrame ();
		Z->GetAudio ()->ClearBuffer ();
	}
}

// el programa: n1 vueltas con la sincronía puesta y n2 sin ella (26 t-states cada una)
static void Program (unsigned n1, unsigned n2)
{
	const u8 Code[] =
	{
		0xF3,				// 7000 DI
		0xD3, 0xFD,			// 7001 OUT (FD),A	el generador de NMI, apagado
		0xDB, 0xFE,			// 7003 IN A,(FE)	empieza la sincronía vertical
		0x01, (u8) n1, (u8) (n1 >> 8),	// 7005 LD BC,n1
		0x0B, 0x78, 0xB1, 0x20, 0xFB,	// 7008 DEC BC: LD A,B: OR C: JR NZ,7008
		0xD3, 0xFF,			// 700D OUT (FF),A	acaba
		0x01, (u8) n2, (u8) (n2 >> 8),	// 700F LD BC,n2
		0x0B, 0x78, 0xB1, 0x20, 0xFB,	// 7012
		0xC3, 0x03, 0x70		// 7017 JP 7003
	};
	for (unsigned i = 0; i < sizeof Code; i++)
	{
		Z->WriteMemory (0x7000 + i, Code[i]);
	}
}

// de los últimos n cuadros, en cuántos ha enganchado el televisor
static int Synced (int n)
{
	int nSync = 0;
	for (int i = 0; i < n; i++)
	{
		zrun (1);
		nSync += !Z->m_bFrameNotSync;
	}
	return nSync;
}

int main (void)
{
	std::vector<u8> ROM = ReadFile (ROMDIR "zx81-ed3.rom");
	if (ROM.size () != 0x2000) { chk ("zx81-ed3.rom", false); return 1; }
	Z = new CZX81Machine (&kb);
	Z->SetROM (ROM.data ());
	zrun (100);

	// 354 líneas (73278 t-states): 14500 con la sincronía y el resto sin ella
	Program (557, 2259);
	Z->m_CPU.setRegPC (0x7000);
	zrun (20);
	int n = Synced (50);
	chk ("fija (la de siempre): a 44 Hz no engancha, la imagen rueda", n < 5);
	printf ("      (enganchados %d de 50)\n", n);

	Z->SetVHoldAuto (TRUE);
	zrun (20);
	n = Synced (50);
	chk ("automática: engancha (todos los cuadros)", n == 50);
	chk ("con el margen en el periodo del programa (354 ±2)", Z->GetVHoldLines () >= 352 && Z->GetVHoldLines () <= 356);
	printf ("      (centro %d, enganchados %d de 50)\n", Z->GetVHoldLines (), n);

	// el programa vuelve a 50 Hz (310 líneas): el mando vuelve a su sitio
	Program (557, 1909);
	zrun (20);
	n = Synced (50);
	chk ("a 310 líneas: vuelve al margen de siempre y engancha", Z->GetVHoldLines () == 310 && n == 50);

	// otra vez fija: el margen, el de siempre
	Program (557, 2259);
	zrun (20);
	Z->SetVHoldAuto (FALSE);
	chk ("al ponerla fija, el de siempre", Z->GetVHoldLines () == 310);

	// la ROM (BASIC, 310 líneas) engancha igual con las dos
	Z->Reset ();
	Z->SetVHoldAuto (TRUE);
	zrun (100);
	n = Synced (50);
	chk ("el BASIC con la automática: engancha, en 310", n == 50 && Z->GetVHoldLines () == 310);

	printf (fails ? "%d fallos\n" : "todo OK\n", fails);
	return fails ? 1 : 0;
}
