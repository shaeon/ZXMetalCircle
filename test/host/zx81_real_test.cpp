// El ZX81 de verdad (fase Z1, ver guia-zx81.md): CZX81Machine con la ROM
// de la 3.ª edición (roms/zx81-ed3.rom).
//
//  - Arranca hasta el cursor K, abajo a la izquierda, en modo SLOW (la
//    imagen la hace la CPU con la NMI de cada línea).
//  - Su teclado es la misma matriz de 8x5 (el teclado GPIO vale tal cual).
//  - PRINT 2+2 da 4 arriba y el informe 0/0 abajo.
//  - FAST: la NMI apagada; esperando una tecla, la imagen sigue.
//  - A 50 Hz justos (64170 t-states en 20 ms) y la memoria de 1K a 48K,
//    con 0x8000-0xFFFF como 0x0000-0x7FFF con 16K.
//
//   (con las mismas FLAGS y CORE que las demás pruebas de la Action, y
//   zx81machine.cpp)
//   g++ $FLAGS -o zx81_real_test zx81_real_test.cpp $CORE $S/zx81machine.cpp roms_host.S
#include "testutil.h"
#include "zx81machine.h"

static CZX81Machine *Z;

static void zrun (int n)
{
	for (int i = 0; i < n; i++)
	{
		Z->RunFrame ();
		Z->GetAudio ()->ClearBuffer ();
	}
}

static void zpress (std::initializer_list<int> Keys, int nHold = 4, int nGap = 6)
{
	u8 m[8] = {0};
	for (int k : Keys) m[k >> 3] |= 1 << (k & 7);
	kb.SetGPIOMatrix (m);
	zrun (nHold);
	u8 z[8] = {0};
	kb.SetGPIOMatrix (z);
	zrun (nGap);
}

// Los píxeles negros de la celda (columna, fila) de los 32x24 de siempre
static int Cell (unsigned nCol, unsigned nRow)
{
	TPixel *p = Z->GetScreenBuffer ();
	TPixel nWhite = RGB565 (0xFFFFFF);
	int n = 0;
	for (unsigned y = 0; y < 8; y++)
	{
		for (unsigned x = 0; x < 8; x++)
		{
			n += p[(BORDER_TOP + nRow * 8 + y) * SCREEN_WIDTH + BORDER_LEFT + nCol * 8 + x] != nWhite;
		}
	}
	return n;
}

static int Black (void)
{
	TPixel *p = Z->GetScreenBuffer ();
	int n = 0;
	for (int i = 0; i < SCREEN_WIDTH * SCREEN_HEIGHT; i++) n += p[i] != RGB565 (0xFFFFFF);
	return n;
}

int main (void)
{
	std::vector<u8> ROM = ReadFile (ROMDIR "zx81-ed3.rom");
	if (ROM.size () != 0x2000) { chk ("zx81-ed3.rom", false); return 1; }
	Z = new CZX81Machine (&kb);
	chk ("sin ROM no está", !Z->HasROM ());
	Z->SetROM (ROM.data ());
	chk ("es el ZX81, a 50 Hz justos (64170 t-states en 20 ms)",
	     strcmp (Z->GetName (), "Sinclair ZX81") == 0 && Z->GetFrameTstates () == 64170 && Z->GetFrameNs () == 20000000);

	// arranque
	zrun (150);
	chk ("arranca con el cursor K abajo a la izquierda (vídeo inverso)",
	     Cell (0, 23) > 20 && Black () == Cell (0, 23));
	chk ("16K: RAMTOP en 0x8000", (Z->ReadMemory (0x4004) | (Z->ReadMemory (0x4005) << 8)) == 0x8000);
	chk ("la ROM no se escribe y 0xC000 es 0x4000",
	     (Z->WriteMemory (0x0100, 0x55), Z->ReadMemory (0x0100) == ROM[0x100])
	     && Z->ReadMemory (0xC000 + 0x10) == Z->ReadMemory (0x4010) && Z->ReadMemory (0xA000) == ROM[0]);

	// teclado: PRINT 2+2
	zpress ({key ('p')});
	zpress ({key ('2')});
	zpress ({CS, key ('k')});		// +
	zpress ({key ('2')});
	chk ("se escribe en la línea de abajo (PRINT 2+2)", Cell (0, 23) > 10 && Cell (6, 23) > 10 && Cell (8, 23) > 10);
	zpress ({ENTER}, 4, 80);
	chk ("PRINT 2+2: 4 arriba y 0/0 abajo",
	     Cell (0, 0) > 5 && Cell (1, 0) == 0 && Cell (0, 23) > 5 && Cell (1, 23) >= 4 && Cell (2, 23) > 5);

	// FAST: sin NMI; esperando una tecla, la imagen sigue
	zpress ({CS, key ('f')});		// FAST
	zpress ({ENTER}, 4, 60);
	boolean bNMI = FALSE;
	for (int i = 0; i < 20; i++)
	{
		zrun (1);
		bNMI = bNMI || Z->IsNMIGenerator ();
	}
	chk ("FAST: sin NMI, y la imagen sigue (0/0)", !bNMI && Cell (0, 23) > 5 && Cell (2, 23) > 5);
	zpress ({CS, key ('d')});		// SLOW
	zpress ({ENTER}, 4, 60);
	bNMI = FALSE;
	for (int i = 0; i < 20 && !bNMI; i++)
	{
		Z->GetCPU ()->execute ();
		bNMI = Z->IsNMIGenerator ();
		for (int j = 0; j < 2000 && !bNMI; j++)
		{
			Z->GetCPU ()->execute ();
			bNMI = Z->IsNMIGenerator ();
		}
		zrun (1);
	}
	chk ("SLOW: vuelve la NMI", bNMI && Cell (0, 23) > 5);

	// memoria
	Z->SetRAMSize (1);
	zrun (150);
	chk ("1K: RAMTOP en 0x4400 y la RAM repetida", (Z->ReadMemory (0x4004) | (Z->ReadMemory (0x4005) << 8)) == 0x4400
						&& Z->ReadMemory (0x4000 + 0x123) == Z->ReadMemory (0x4400 + 0x123));
	chk ("1K: arranca (el cursor K)", Black () > 20);
	Z->SetRAMSize (48);
	Z->WriteMemory (0xE000, 0x77);
	chk ("48K: RAM hasta 0xFFFF", Z->ReadMemory (0xE000) == 0x77 && Z->ReadMemory (0x6000) != 0x77);
	unsigned nResets = Z->GetResetCount ();
	Z->Reset ();
	chk ("reset", Z->GetResetCount () == nResets + 1 && Z->GetCPU ()->getRegPC () == 0);

	printf (fails == 0 ? "todo OK\n" : "%d FALLOS\n", fails);
	return fails != 0;
}
