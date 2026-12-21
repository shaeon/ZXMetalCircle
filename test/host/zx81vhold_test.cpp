// La retención vertical del televisor del ZX81 (SetVHoldAuto). Un programa
// que hace la imagen a su aire, como QS Defenda: el generador de NMI
// apagado y una sincronía vertical larga (~70 líneas) en cada cuadro, de 354
// líneas (44 Hz) en vez de 310. Con la retención fija el televisor no
// engancha (la imagen rueda, como en una tele de verdad con el mando sin
// tocar); con la automática, sí; y al volver a 310 líneas, vuelve a su sitio.
// Y lo mismo en el ZX80 (ROM de 4K), como QS Defender: sus líneas, con las
// interrupciones (el ZX80 no tiene generador de HSYNC), y una sincronía
// vertical larga, cuyas líneas no cuenta el televisor (no tienen HSYNC).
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

// el del ZX80: una sincronía de n1 vueltas (26 t-states cada una) y nLines
// líneas hechas como las de la ROM (32 caracteres y HALT desde F200h, R para
// la interrupción) con IM 2 (el vector en 70FFh: 701Eh)
static void Program80 (unsigned n1, unsigned nLines)
{
	const u8 Code[] =
	{
		0xF3, 0xED, 0x5E,		// 7000 DI: IM 2
		0x3E, 0x70, 0xED, 0x47,		// 7003 LD A,70h: LD I,A
		0xDB, 0xFE,			// 7007 IN A,(FE)	empieza la sincronía vertical
		0x01, (u8) n1, (u8) (n1 >> 8),	// 7009 LD BC,n1
		0x0B, 0x78, 0xB1, 0x20, 0xFB,	// 700C DEC BC: LD A,B: OR C: JR NZ,700C
		0xD3, 0xFF,			// 7011 OUT (FF),A	acaba
		0x06, (u8) nLines,		// 7013 LD B,nLines
		0x21, 0x00, 0xF2,		// 7015 LD HL,F200h	(la línea, en 7200h)
		0x3E, 0x5D, 0xED, 0x4F,		// 7018 LD A,5Dh: LD R,A
		0xFB, 0xE9,			// 701C EI: JP (HL)
		0xE1, 0x10, 0xF4,		// 701E POP HL: DJNZ 7015	(la interrupción)
		0xC3, 0x07, 0x70		// 7021 JP 7007
	};
	for (unsigned i = 0; i < sizeof Code; i++)
	{
		Z->WriteMemory (0x7000 + i, Code[i]);
	}
	Z->WriteMemory (0x70FF, 0x1E);
	Z->WriteMemory (0x7100, 0x70);
	for (unsigned i = 0; i < 32; i++)
	{
		Z->WriteMemory (0x7200 + i, 0x00);
	}
	Z->WriteMemory (0x7220, 0x76);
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

	// el ZX80 (ROM de 4K): 354 líneas con unas 100 de sincronía
	std::vector<u8> ROM80 = ReadFile (ROMDIR "zx80.rom");
	if (ROM80.size () != 0x1000) { chk ("zx80.rom", false); return 1; }
	Z->SetBoard (BoardZX80);
	Z->SetROM (ROM80.data ());
	Z->SetVHoldAuto (FALSE);
	zrun (100);
	Program80 (800, 248);
	Z->m_CPU.setRegPC (0x7000);
	zrun (20);
	n = Synced (50);
	chk ("ZX80, fija: a 44 Hz no engancha", n < 5);
	printf ("      (enganchados %d de 50)\n", n);
	Z->SetVHoldAuto (TRUE);
	zrun (20);
	n = Synced (50);
	chk ("ZX80, automática: engancha, con el margen en 354 ±2 (por el tiempo, no por las líneas con HSYNC)",
	     n == 50 && Z->GetVHoldLines () >= 352 && Z->GetVHoldLines () <= 356);
	printf ("      (centro %d, enganchados %d de 50)\n", Z->GetVHoldLines (), n);
	Program80 (800, 205);		// 310 líneas
	zrun (20);
	n = Synced (50);
	chk ("ZX80, a 310 líneas: vuelve al de siempre y engancha", Z->GetVHoldLines () == 310 && n == 50);

	printf (fails ? "%d fallos\n" : "todo OK\n", fails);
	return fails ? 1 : 0;
}
