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
//   g++ $FLAGS -o zx81_real_test zx81_real_test.cpp $CORE $S/zx81machine.cpp $S/zx8xtapeout.cpp $S/zxprinter.cpp roms_host.S
#include "testutil.h"
#include "zx81machine.h"
#include "palette.h"
#include <string>
#include <algorithm>

static CZX81Machine *Z;

// Los ficheros de LOAD y SAVE, en memoria
static struct CTestFiles : public CZX8xFiles
{
	std::string Name;		// el último grabado
	std::vector<u8> Data;
	std::vector<u8> Tape;		// la cinta puesta
	int nLoads = 0, nSaves = 0;
	std::string LoadName;
	int Load (const char *pName, u8 *pBuffer, unsigned nMax) override
	{
		nLoads++;
		LoadName = pName;
		if (Name != pName) return -1;
		memcpy (pBuffer, Data.data (), Data.size ());
		return (int) Data.size ();
	}
	int LoadTape (u8 *pBuffer, unsigned nMax, boolean *pP81) override
	{
		nLoads++;
		if (Tape.empty ()) return -1;
		memcpy (pBuffer, Tape.data (), Tape.size ());
		*pP81 = FALSE;
		return (int) Tape.size ();
	}
	boolean Save (const char *pName, const u8 *pData, unsigned nSize) override
	{
		nSaves++;
		Name = pName;
		Data.assign (pData, pData + nSize);
		return TRUE;
	}
} Files;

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

// Los cuadros de sonido (muestras fuertes) en n cuadros
static int Sound (int n)
{
	int nSound = 0;
	for (int i = 0; i < n; i++)
	{
		Z->RunFrame ();
		const s16 *pBuf = Z->GetAudio ()->GetBuffer ();
		for (unsigned j = 0; j < Z->GetAudio ()->GetFrameCount () * 2; j++) nSound += pBuf[j] > 1000 || pBuf[j] < -1000;
		Z->GetAudio ()->ClearBuffer ();
	}
	return nSound;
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

// Los píxeles negros de la fila de texto nRow, en todo el ancho del televisor
static int RowBlack (unsigned nRow)
{
	TPixel *p = Z->GetScreenBuffer ();
	int n = 0;
	for (unsigned y = 0; y < 8; y++)
	{
		for (unsigned x = 32; x < 32 + 320; x++)
		{
			n += p[(BORDER_TOP + nRow * 8 + y) * SCREEN_WIDTH + x] != RGB565 (0xFFFFFF);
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

	// SAVE y LOAD al instante (fase Z3): un programa, SAVE "AB", NEW y LOAD "AB"
	Z->SetFiles (&Files);
	zpress ({key ('1')});
	zpress ({key ('0')});
	zpress ({key ('e')});			// REM
	zpress ({key ('x')});
	zpress ({ENTER}, 4, 120);
	chk ("10 REM X, en el listado", Cell (2, 0) > 5 && Cell (3, 0) > 5 && Cell (6, 0) > 5);
	zpress ({key ('s')});			// SAVE
	zpress ({CS, key ('p')});		// "
	zpress ({key ('a')});
	zpress ({key ('b')});
	zpress ({CS, key ('p')});
	zpress ({ENTER}, 4, 120);
	chk ("SAVE \"AB\": ab.p, el programa desde las variables del sistema (hasta E_LINE)",
	     Files.nSaves == 1 && Files.Name == "ab.p" && Files.Data.size () > 0x407D - 0x4009 + 800
	     && Files.Data.size () < 0x407D - 0x4009 + 900 && Files.Data[0x407E - 0x4009] == 10 && Files.Data[0x4081 - 0x4009] == 0xEA);
	zpress ({key ('a')});			// NEW (vuelve a empezar: tarda)
	zpress ({ENTER}, 4, 250);
	chk ("NEW: sin el programa", Z->ReadMemory (0x4081) != 0xEA && Cell (3, 0) == 0);
	zpress ({key ('j')});			// LOAD
	zpress ({CS, key ('p')});
	zpress ({key ('a')});
	zpress ({key ('b')});
	zpress ({CS, key ('p')});
	zpress ({ENTER}, 4, 120);
	chk ("LOAD \"AB\": vuelve el programa (10 REM X)", Files.LoadName == "ab.p"
	     && Z->ReadMemory (0x407D) == 0x00 && Z->ReadMemory (0x407E) == 0x0A && Z->ReadMemory (0x4081) == 0xEA);
	zpress ({key ('j')});			// LOAD "NO"
	zpress ({CS, key ('p')});
	zpress ({key ('n')});
	zpress ({key ('o')});
	zpress ({CS, key ('p')});
	zpress ({ENTER}, 4, 120);
	chk ("LOAD \"NO\" (no está): el error D, sin tocar el programa",
	     Files.LoadName == "no.p" && Z->ReadMemory (0x4081) == 0xEA && Cell (0, 23) > 5);
	std::vector<u8> Saved = Files.Data;
	CZX81Machine *Z2 = new CZX81Machine (&kb);
	Z2->SetROM (ROM.data ());
	chk ("desde el navegador: el programa, como recién cargado", Z2->LoadProgram (Saved.data (), Saved.size (), FALSE)
	     && Z2->ReadMemory (0x4081) == 0xEA && Z2->GetCPU ()->getRegPC () == 0x0207);
	for (int i = 0; i < 60; i++) { Z2->RunFrame (); Z2->GetAudio ()->ClearBuffer (); }
	chk ("y sigue: sin errores (ERR_NR 0xFF) y con su programa", Z2->ReadMemory (0x4000) == 0xFF && Z2->ReadMemory (0x4081) == 0xEA);
	std::vector<u8> P81 = {0x26, 0x27 | 0x80};	// «AB»
	P81.insert (P81.end (), Saved.begin (), Saved.end ());
	Z2->SetROM (ROM.data ());
	chk (".P81: con su nombre delante", Z2->LoadProgram (P81.data (), P81.size (), TRUE) && Z2->ReadMemory (0x4081) == 0xEA);
	delete Z2;

	// pseudo-alta resolución (la de Manic Miner, hires.p y z88dk): una
	// rutina que pone el vector de vídeo (IX) y, en cada línea, IN A,(C) y
	// OUT (FF),A para poner a 0 el contador de línea, y ejecuta 32 bytes de
	// la pantalla (con I=8, los dibujos de 0x0800 de la ROM). Con el mismo
	// tiempo que Manic Miner, la HSYNC cae justo dentro del IN A,(C): la
	// VSYNC tiene que llegarle (el prefijo ED no se cuenta aparte), o el
	// contador va de 0 a 7 y la imagen sale revuelta. Con un DI delante
	// (hires.p), la HSYNC llega justo antes del IN A,(C) y sube el contador:
	// la VSYNC lo tiene en reset, así que vuelve a 0 sin esperar a otra
	// 0: como Manic Miner; 1: con DI delante (hires.p); 2 y 3: con I=70h, en
	// la RAM (WRX «automática», que la pone, y sin WRX: negro)
	for (int nCase = 0; nCase < 4; nCase++)
	{
		const int nDI = nCase == 1;
		const u8 nI = nCase >= 2 ? 0x70 : 0x08;
		const unsigned R = 0x4087, L = R + 18 + nDI, T = L + 12, U = T + 13, V = U + 1, DF = V + 7, LINES = 128;
		std::vector<u8> Code = {0xDD, 0x21, R & 0xFF, R >> 8, 0xC9};			// 4082: LD IX,R; RET
		if (nDI) Code.push_back (0xF3);						// R: (DI)
		Code.insert (Code.end (), {
			0x21, (u8) ((DF + 0x8000 - 33) & 0xFF), (u8) ((DF + 0x8000 - 33) >> 8),	// R: LD HL,DF-33 (con el bit 15)
			0x11, 0x21, 0x00, 0x0E, 0xFE, 0x3E, nI, 0xED, 0x47,			// LD DE,33; LD C,FE; LD A,nI; LD I,A
			0x06, 0x05, 0x10, 0xFE, 0x06, LINES,					// LD B,5; DJNZ $; LD B,128
			0xED, 0x78, 0xD3, 0xFF, 0x19, 0xCD, (u8) (U & 0xFF), (u8) (U >> 8), 0x05, 0xC2, (u8) (L & 0xFF), (u8) (L >> 8),	// L: IN A,(C)...
			0xCD, 0x92, 0x02, 0xCD, (u8) (V & 0xFF), (u8) (V >> 8), 0xDD, 0x21, R & 0xFF, R >> 8, 0xC3, 0xA4, 0x02,
			0xE9,									// U: JP (HL)
			0xF5, 0xC5, 0xD5, 0xE5, 0xC3, 0x29, 0x02});				// V: (lo de la ROM)
		auto Code8 = [] (unsigned r, unsigned x) { return (u8) ((x * 5 + r * 3) & 0x3F); };
		for (unsigned r = 0; r < LINES; r++)
		{
			for (unsigned x = 0; x < 32; x++) Code.push_back (Code8 (r, x));
			Code.push_back (0xC9);
		}
		Code.push_back (0x76);
		std::vector<u8> Line10 = {0x00, 0x0A, (u8) ((Code.size () + 1) & 0xFF), (u8) ((Code.size () + 1) >> 8), 0xEA};
		Line10.insert (Line10.end (), Code.begin (), Code.end ());
		// 20 RAND USR 16514
		std::vector<u8> Line20 = {0x00, 0x14, 0x0E, 0x00, 0xF9, 0xD4, 0x1D, 0x22, 0x21, 0x1D, 0x20, 0x7E, 0x8F, 0x01, 0x04, 0x00, 0x00, 0x76};
		std::vector<u8> P (Saved.begin (), Saved.begin () + (0x407D - 0x4009));
		P.insert (P.end (), Line10.begin (), Line10.end ());
		P.insert (P.end (), Line20.begin (), Line20.end ());
		P.insert (P.end (), Saved.begin () + (0x4084 - 0x4009), Saved.end ());
		int nDelta = (int) (Line10.size () + Line20.size ()) - 7;
		for (unsigned v : {0x400C, 0x400E, 0x4010, 0x4012, 0x4014, 0x4016, 0x4018, 0x401A, 0x401C})
		{
			unsigned o = v - 0x4009, a = P[o] | (P[o + 1] << 8);
			if (a >= 0x4084) { a += nDelta; P[o] = a & 0xFF; P[o + 1] = a >> 8; }
		}
		unsigned n20 = 0x407D + (unsigned) Line10.size ();
		P[0x4029 - 0x4009] = n20 & 0xFF; P[0x402A - 0x4009] = n20 >> 8;		// NXTLIN: la línea 20 (se ejecuta sola)
		CZX81Machine *Z4 = new CZX81Machine (&kb);
		Z4->SetROM (ROM.data ());
		if (nCase == 3) Z4->SetHiRes (CZX81Machine::WRXOff, FALSE, FALSE, CZX81Machine::CharNone);
		chk ("pseudo-alta resolución: el programa se carga", Z4->LoadProgram (P.data (), P.size (), FALSE));
		for (unsigned a = 0x7000; a < 0x7100; a++) Z4->WriteMemory (a, 0x55);	// (lo que leería el WRX: I:R)
		for (int i = 0; i < 100; i++) { Z4->RunFrame (); Z4->GetAudio ()->ClearBuffer (); }
		const TPixel *pScr = Z4->GetScreenBuffer ();
		if (nCase >= 2)		// I en la RAM: con WRX, 55h (la mitad de tinta); sin él, todo tinta
		{
			unsigned nInk = 0;
			for (unsigned i = 0; i < SCREEN_WIDTH * SCREEN_HEIGHT; i++) nInk += pScr[i] != pScr[0];
			chk (nCase == 2 ? "WRX «automática» con 16K: se pone al apuntar I a la RAM" : "sin WRX, I en la RAM: tinta",
			     nCase == 2 ? nInk > 14000 && nInk < 19000 : nInk >= 32000);
			if (nCase == 2 ? !(nInk > 14000 && nInk < 19000) : nInk < 32000) printf ("      (%u píxeles de tinta)\n", nInk);
			delete Z4;
			continue;
		}
		TPixel nPaper = pScr[0];
		auto Byte = [&] (int x, int y) { u8 b = 0; for (int i = 0; i < 8; i++) b = (b << 1) | (pScr[y * SCREEN_WIDTH + x + i] != nPaper); return b; };
		auto Want = [&] (unsigned r, unsigned x) { return ROM[0x0800 + Code8 (r, x) * 8]; };
		int x0 = -1, y0 = -1;
		for (int y = 0; y < SCREEN_HEIGHT && x0 < 0; y++)
			for (int x = 0; x + 256 <= SCREEN_WIDTH && x0 < 0; x++)
			{
				bool ok = true;
				for (unsigned c = 0; c < 32 && ok; c++) ok = Byte (x + 8 * c, y) == Want (0, c);
				if (ok) { x0 = x; y0 = y; }
			}
		unsigned nGood = 0;
		for (unsigned r = 0; x0 >= 0 && r < LINES && y0 + (int) r < SCREEN_HEIGHT; r++)
		{
			bool ok = true;
			for (unsigned c = 0; c < 32 && ok; c++) ok = Byte (x0 + 8 * c, y0 + r) == Want (r, c);
			nGood += ok;
		}
		chk (nDI ? "pseudo-alta resolución (como hires.p, con DI: la HSYNC justo antes de la VSYNC): las 128 líneas con el contador de línea a 0"
			 : "pseudo-alta resolución (como Manic Miner): las 128 líneas con el contador de línea a 0", x0 >= 0 && nGood == LINES);
		if (nGood != LINES) printf ("      (encontrada en %d,%d; %u de %u líneas bien)\n", x0, y0, nGood, LINES);
		delete Z4;
	}

	// snapshots .z81 (fase Z3c): el texto de EightyOne, de ida y vuelta
	{
		static u8 Snap[256 * 1024];
		chk ("snapshot: se puede, en .z81", Z->CanSaveState () == 0 && Z->GetStateFormats () == 1
		     && strcmp (Z->GetStateExt (0), "z81") == 0);
		unsigned nSnap = Z->SaveState (0, Snap, sizeof Snap);
		std::string Text ((const char *) Snap, nSnap);
		chk ("snapshot: MODEL ZX81, RAM_PACK 16K, MEMRANGE 4000 7FFF y lo repetido con «*nnnn xx»",
		     nSnap > 1000 && nSnap < 20000 && Text.find ("MODEL ZX81") != std::string::npos
		     && Text.find ("RAM_PACK 16K") != std::string::npos && Text.find ("MEMRANGE 4000 7FFF") != std::string::npos
		     && Text.find (" *") != std::string::npos);
		chk ("snapshot: sin sitio, 0", Z->SaveState (0, Snap, 200) == 0 && (nSnap = Z->SaveState (0, Snap, sizeof Snap)) > 0);
		chk ("snapshot: del ZX81", CZX81Machine::Z81Board (Snap, nSnap) == BoardZX81);
		CZX81Machine *Z3 = new CZX81Machine (&kb);
		Z3->SetROM (ROM.data ());
		Z3->SetRAMSize (1);
		chk ("snapshot: solo los .z81", Z3->LoadState (Snap, nSnap, "x.z80") != 0);
		chk ("snapshot: se carga (y pone los 16K)", Z3->LoadState (Snap, nSnap, "AB.Z81") == 0 && Z3->GetRAMSize () == 16);
		boolean bSame = TRUE;
		for (unsigned a = 0x4000; a < 0x8000; a++)
		{
			bSame = bSame && Z3->ReadMemory ((u16) a) == Z->ReadMemory ((u16) a);
		}
		auto *C = Z->GetCPU (), *C3 = Z3->GetCPU ();
		chk ("snapshot: la misma memoria y los mismos registros", bSame
		     && C3->getRegPC () == C->getRegPC () && C3->getRegSP () == C->getRegSP () && C3->getRegAF () == C->getRegAF ()
		     && C3->getRegHLx () == C->getRegHLx () && C3->getRegIY () == C->getRegIY () && C3->getRegI () == C->getRegI ()
		     && C3->getRegR () == C->getRegR () && C3->getIM () == C->getIM () && C3->isIFF1 () == C->isIFF1 ()
		     && Z3->IsNMIGenerator () == Z->IsNMIGenerator ());
		boolean bNMI3 = FALSE;
		for (int i = 0; i < 100; i++) { Z3->RunFrame (); Z3->GetAudio ()->ClearBuffer (); }
		for (int i = 0; i < 60000 && !bNMI3; i++)	// (instrucción a instrucción, como abajo)
		{
			Z3->GetCPU ()->execute ();
			bNMI3 = Z3->IsNMIGenerator ();
		}
		chk ("snapshot: y sigue (su programa, el informe que tenía, en SLOW)", Z3->ReadMemory (0x4081) == 0xEA
		     && Z3->ReadMemory (0x4000) == Z->ReadMemory (0x4000) && bNMI3);
		const char *pZX80 = "[MACHINE]\nMODEL ZX80\n[MEMORY]\nRAM_PACK None\n[ADVANCED]\nROM zx80.rom\n";
		const char *pZX80_8K = "[MACHINE] MODEL ZX80 [ADVANCED] ROM zx81.edition3.rom FRAME_RATE_60HZ 01";
		chk ("snapshot: el ZX80 y el ZX80 con la ROM de 8K", CZX81Machine::Z81Board ((const u8 *) pZX80, strlen (pZX80)) == BoardZX80
		     && CZX81Machine::Z81Board ((const u8 *) pZX80_8K, strlen (pZX80_8K)) == BoardZX80ROM8K);
		chk ("snapshot: RAM_PACK None es 1K", Z3->LoadState ((const u8 *) pZX80, strlen (pZX80), "a.z81") == 0 && Z3->GetRAMSize () == 1);
		chk ("snapshot: sin [MACHINE], no vale", Z3->LoadState ((const u8 *) "hola", 4, "a.z81") != 0);
		delete Z3;
	}

	// carga real (fase Z3b): LOAD "AB" con la señal de la cinta
	zpress ({key ('a')});			// NEW
	zpress ({ENTER}, 4, 250);
	Z->SetRealLoad (TRUE);
	Z->GetAudio ()->SetTapeSound (TRUE);
	zpress ({key ('j')});			// LOAD "AB"
	zpress ({CS, key ('p')});
	zpress ({key ('a')});
	zpress ({key ('b')});
	zpress ({CS, key ('p')});
	zpress ({ENTER}, 4, 10);
	for (int i = 0; i < 300 && !Z->IsTapePlaying (); i++) zrun (1);
	chk ("carga real: la cinta en marcha y sin el programa todavía", Z->IsTapePlaying () && Z->ReadMemory (0x4081) != 0xEA);
	int nSound = 0;
	for (int i = 0; i < 200; i++)
	{
		Z->RunFrame ();
		const s16 *pBuf = Z->GetAudio ()->GetBuffer ();
		for (unsigned j = 0; j < Z->GetAudio ()->GetFrameCount () * 2; j++) nSound += pBuf[j] > 1000 || pBuf[j] < -1000;
		Z->GetAudio ()->ClearBuffer ();
	}
	chk ("carga real: se oye (el sonido del televisor)", nSound > 100);
	int nFrames = 200;
	while (Z->IsTapePlaying () && nFrames < 3000)
	{
		zrun (50);
		nFrames += 50;
	}
	zrun (100);
	chk ("carga real: el programa, de la señal (10 REM X), en su tiempo (unos 25 s)",
	     !Z->IsTapePlaying () && Z->ReadMemory (0x4081) == 0xEA && Z->ReadMemory (0x4000) == 0xFF
	     && nFrames > 1000 && nFrames < 2000);

	// LOAD "" sin la cinta puesta: la ROM la espera; al elegir un programa,
	// se pone en marcha
	{
		std::vector<u8> Prog = Files.Data;	// (el de LOAD "AB")
		zpress ({key ('a')});		// NEW
		zpress ({ENTER}, 4, 250);
		chk ("carga real: tras NEW, sin el programa", Z->ReadMemory (0x4081) != 0xEA);
		std::vector<u8> Saved = Files.Tape;
		Files.Tape.clear ();
		zpress ({key ('j')});		// LOAD ""
		zpress ({CS, key ('p')});
		zpress ({CS, key ('p')});
		zpress ({ENTER}, 4, 100);
		chk ("carga real: LOAD \"\" sin cinta, esperando (sin error)", Z->IsTapeWaiting () && !Z->IsTapePlaying ()
		     && Z->GetCPU ()->getRegPC () < 0x2000);
		Z->InsertTape (Prog.data (), (unsigned) Prog.size (), FALSE);
		chk ("carga real: al elegir el programa, la cinta en marcha", Z->IsTapePlaying () && !Z->IsTapeWaiting ()
		     && Z->GetTapeProgress () < 5);
		int nHalf = 0;
		nFrames = 0;
		while (Z->IsTapePlaying () && nFrames < 3000)
		{
			zrun (10);
			nFrames += 10;
			if (nHalf == 0 && Z->GetTapeProgress () >= 50) nHalf = nFrames;
		}
		zrun (100);
		chk ("carga real: lo carga, y el progreso va de 0 a 100", !Z->IsTapePlaying () && Z->ReadMemory (0x4081) == 0xEA
		     && Z->GetTapeProgress () == 100 && nHalf > nFrames / 3 && nHalf < nFrames * 2 / 3);
		Files.Tape = Saved;
	}
	Z->SetRealLoad (FALSE);

	// TZX (bloque 0x19, como los hace EightyOne): el nombre y el programa
	std::vector<u8> TZX = {'Z', 'X', 'T', 'a', 'p', 'e', '!', 0x1A, 1, 20};
	std::vector<u8> Bytes = {0x26, 0x27 | 0x80};	// «AB»
	Bytes.insert (Bytes.end (), Saved.begin (), Saved.end ());
	std::vector<u8> Blk;
	auto W = [&] (unsigned v) { Blk.push_back (v & 0xFF); Blk.push_back (v >> 8); };
	auto D = [&] (unsigned v) { W (v & 0xFFFF); W (v >> 16); };
	W (1000); D (0); Blk.push_back (0); Blk.push_back (0);		// pausa, sin piloto
	D (Bytes.size () * 8); Blk.push_back (18); Blk.push_back (2);	// TOTD, NPD, ASD
	for (int nSym = 0; nSym < 2; nSym++)
	{
		Blk.push_back (0);
		for (int k = 0; k < 18; k++) W (k < (nSym ? 18 : 8) ? 530 : 0);
	}
	Blk.insert (Blk.end (), Bytes.begin (), Bytes.end ());
	TZX.push_back (0x30); TZX.push_back (2); TZX.push_back ('h'); TZX.push_back ('i');	// (un texto)
	TZX.push_back (0x19);
	unsigned nBlk = Blk.size ();
	TZX.push_back (nBlk & 0xFF); TZX.push_back (nBlk >> 8); TZX.push_back (0); TZX.push_back (0);
	TZX.insert (TZX.end (), Blk.begin (), Blk.end ());
	static u8 Out[0x10000];
	unsigned nOut = CZX81Machine::TZXToBytes (TZX.data (), TZX.size (), Out, sizeof Out);
	chk ("TZX: del bloque 0x19, el nombre y el programa", nOut == Bytes.size () && memcmp (Out, Bytes.data (), nOut) == 0);
	chk ("TZX: lo que no es un TZX, nada", CZX81Machine::TZXToBytes (Saved.data (), Saved.size (), Out, sizeof Out) == 0);
	Z->SetFiles (0);
	zpress ({key ('a')});			// NEW (vuelve a empezar: tarda)
	zpress ({ENTER}, 4, 250);

	// FAST: sin NMI; esperando una tecla, la imagen sigue
	zpress ({CS, key ('f')});		// FAST
	zpress ({ENTER}, 4, 150);
	boolean bNMI = FALSE;
	for (int i = 0; i < 20; i++)
	{
		zrun (1);
		bNMI = bNMI || Z->IsNMIGenerator ();
	}
	chk ("FAST: sin NMI, y la imagen sigue (0/0)", !bNMI && Cell (0, 23) > 5 && Cell (2, 23) > 5);
	{
		// calculando en FAST: la ROM mira BREAK leyendo el puerto FE, que
		// empieza la VSYNC, y no la acaba hasta un OUT; aquí, IN A,(FE) y
		// JR sin interrupciones: sin sincronía, el televisor se queda gris
		auto *C = Z->GetCPU ();
		u16 nPC = C->getRegPC ();
		boolean bIFF1 = C->isIFF1 (), bIFF2 = C->isIFF2 ();
		u8 Saved[4];
		const u8 Loop[4] = {0xDB, 0xFE, 0x18, 0xFC};	// IN A,(FE): JR -4
		for (unsigned i = 0; i < 4; i++)
		{
			Saved[i] = Z->ReadMemory ((u16) (0x7F00 + i));
			Z->WriteMemory ((u16) (0x7F00 + i), Loop[i]);
		}
		C->setRegPC (0x7F00);
		C->setIFF1 (false);
		C->setIFF2 (false);
		zrun (10);
		const TPixel *pScreen = Z->GetScreenBuffer ();
		chk ("FAST calculando: la pantalla, gris (sin sincronía)", pScreen[0] == RGB565 (ZX81_NOSYNC_RGB)
		     && pScreen[SCREEN_WIDTH * SCREEN_HEIGHT / 2 + SCREEN_WIDTH / 2] == RGB565 (ZX81_NOSYNC_RGB));
		for (unsigned i = 0; i < 4; i++)
		{
			Z->WriteMemory ((u16) (0x7F00 + i), Saved[i]);
		}
		C->setRegPC (nPC);
		C->setIFF1 (bIFF1);
		C->setIFF2 (bIFF2);
		zrun (3);
	}
	zpress ({CS, key ('d')}, 10, 10);	// SLOW (en FAST, más rato)
	zpress ({ENTER}, 4, 150);
	bNMI = FALSE;
	for (int i = 0; i < 60000 && !bNMI; i++)	// (unos cuantos cuadros, instrucción a instrucción)
	{
		Z->GetCPU ()->execute ();
		bNMI = Z->IsNMIGenerator ();
	}
	zrun (1);
	chk ("SLOW: vuelve la NMI", bNMI && Cell (0, 23) > 5);

	// 60 Hz: el puente de la placa; la ROM hace 262 líneas
	Z->SetNTSC (TRUE);
	chk ("60 Hz: cuadro de 207 x 262 a 60 justos", Z->GetFrameTstates () == 54234 && Z->GetClockFreq () == 54234 * 60);
	zrun (350);			// (en SLOW, a 60 Hz le queda menos tiempo a la CPU)
	chk ("60 Hz: arranca, con el cursor K en su sitio (la VSYNC, fuera de lo que se ve)",
	     Cell (0, 23) > 20 && Black () == Cell (0, 23));
	chk ("60 Hz: MARGIN de 31 líneas (la ROM lo ha visto)", Z->ReadMemory (0x4028) == 31);
	Z->SetExactSpeed (TRUE);
	chk ("a la velocidad de verdad: 3,25 MHz (59,93 cuadros)", Z->GetClockFreq () == 3250000);
	Z->SetNTSC (FALSE);
	chk ("50,65 cuadros", Z->GetFrameNs () == 64170ULL * 1000000000ULL / 3250000);
	Z->SetExactSpeed (FALSE);
	zrun (150);
	chk ("50 Hz: MARGIN de 55 líneas", Z->ReadMemory (0x4028) == 55);

	// las otras ediciones de la ROM
	for (int nEd = 1; nEd <= 2; nEd++)
	{
		char Name[64];
		snprintf (Name, sizeof Name, ROMDIR "zx81-ed%d.rom", nEd);
		std::vector<u8> Ed = ReadFile (Name);
		Z->SetROM (Ed.data ());
		zrun (150);
		snprintf (Name, sizeof Name, "%d.ª edición: de 8K, otra que la 3.ª, arranca", nEd);
		chk (Name, Ed.size () == 0x2000 && memcmp (Ed.data (), ROM.data (), 0x2000) != 0 && Cell (0, 23) > 20);
	}
	Z->SetROM (ROM.data ());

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

	// alta resolución y gráficos (fase Z4a), como picozx81
	{
		typedef CZX81Machine M;
		Z->SetRAMSize (16);
		Z->SetROM (ROM.data ());
		Z->SetHiRes (M::WRXAuto, TRUE, FALSE, M::CharNone);
		Z->WriteMemory (0x2000, 0x5A);
		chk ("RAM baja: en 0x2000 se escribe; 0xA000 sigue siendo la ROM", Z->IsLowRAM ()
		     && Z->ReadMemory (0x2000) == 0x5A && Z->ReadMemory (0xA000) == ROM[0]);
		{
			static u8 Snap[256 * 1024];
			unsigned nSnap = Z->SaveState (0, Snap, sizeof Snap);
			std::string Text ((const char *) Snap, nSnap);
			CZX81Machine *Z4 = new CZX81Machine (&kb);
			Z4->SetROM (ROM.data ());
			Z4->SetHiRes (M::WRXAuto, TRUE, FALSE, M::CharNone);
			chk ("RAM baja en el .z81: 8K_RAM_ENABLED 01 y MEMRANGE desde 0x2000",
			     Text.find ("8K_RAM_ENABLED 01") != std::string::npos && Text.find ("MEMRANGE 2000 7FFF") != std::string::npos
			     && Z4->LoadState (Snap, nSnap, "a.z81") == 0 && Z4->ReadMemory (0x2000) == 0x5A);
			delete Z4;
		}
		Z->SetHiRes (M::WRXAuto, FALSE, FALSE, M::CharNone);
		Z->WriteMemory (0x2000, 0x5A);
		chk ("sin RAM baja, 0x2000 es la ROM", Z->ReadMemory (0x2000) == ROM[0] && !Z->IsWRX ());
		Z->SetRAMSize (1);
		chk ("WRX automática: solo con 2K o menos", Z->IsWRX ());
		Z->SetRAMSize (16);

		// QS UDG: al escribir en 0x8400, sus caracteres en vez de los de la ROM
		Z->SetHiRes (M::WRXAuto, FALSE, FALSE, M::CharQSUDG);
		zrun (150);
		chk ("QS UDG: apagado hasta que se escribe en su RAM (un espacio, en blanco)",
		     !Z->IsQSUDGEnabled () && Cell (10, 5) == 0 && Cell (0, 23) > 20);
		for (unsigned a = 0x8400; a < 0x8600; a++) Z->WriteMemory ((u16) a, 0x81);
		zrun (2);
		chk ("QS UDG: con su RAM escrita, el espacio sale con su dibujo (0x81)", Z->IsQSUDGEnabled ()
		     && Z->ReadMemory (0x8400) == 0x81 && Cell (10, 5) == 16);
		{
			static u8 Snap[256 * 1024];
			unsigned nSnap = Z->SaveState (0, Snap, sizeof Snap);
			std::string Text ((const char *) Snap, nSnap);
			CZX81Machine *Z4 = new CZX81Machine (&kb);
			Z4->SetROM (ROM.data ());
			Z4->SetHiRes (M::WRXAuto, FALSE, FALSE, M::CharQSUDG);
			chk ("QS UDG en el .z81: [CHR$_GENERATOR] con su RAM, y vuelve encendido",
			     Text.find ("[CHR$_GENERATOR]\nTYPE Quicksilva\nENABLED 01\n*0200 81 ") != std::string::npos
			     && Z4->LoadState (Snap, nSnap, "a.z81") == 0 && Z4->IsQSUDGEnabled () && Z4->ReadMemory (0x85FF) == 0x81);
			delete Z4;
		}

		// CHR$128: 128 caracteres en la RAM baja con I impar
		Z->SetHiRes (M::WRXAuto, FALSE, FALSE, M::CharCHR128);
		zrun (150);
		for (unsigned a = 0x2000; a < 0x2200; a++) Z->WriteMemory ((u16) a, 0x0F);
		for (unsigned a = 0x2200; a < 0x2400; a++) Z->WriteMemory ((u16) a, 0xF0);
		int nCursor = Cell (0, 23);
		Z->GetCPU ()->setRegI (0x21);
		zrun (2);
		chk ("CHR$128: con la RAM baja, y con I = 0x21 los caracteres salen de 0x2000 (normales) y 0x2200 (los de bit 7)",
		     Z->IsLowRAM () && !Z->IsWRX () && nCursor > 20 && Cell (10, 5) == 32 && Cell (0, 23) == 32);

		// WRX: con I fuera de la ROM, el dibujo es el byte de I:R
		Z->SetHiRes (M::WRXOn, FALSE, FALSE, M::CharNone);
		zrun (150);
		for (unsigned a = 0x7000; a < 0x7100; a++) Z->WriteMemory ((u16) a, 0x55);
		Z->GetCPU ()->setRegI (0x70);
		zrun (2);
		chk ("WRX: con I = 0x70, el dibujo sale de 0x70xx (0x55)", Z->IsWRX () && Cell (10, 5) == 32 && Cell (20, 10) == 32);
		Z->SetHiRes (M::WRXOff, FALSE, FALSE, M::CharNone);
		zrun (150);
		Z->GetCPU ()->setRegI (0x70);
		zrun (2);
		chk ("sin WRX, con I fuera de la ROM: todo negro, como el de verdad", !Z->IsWRX () && Cell (10, 5) == 64);

		// M1NOT: con 32K, código en 0x8000-0xBFFF
		Z->SetRAMSize (32);
		Z->SetHiRes (M::WRXAuto, FALSE, TRUE, M::CharNone);
		Z->WriteMemory (0x8100, 0x3E);		// LD A,0x42
		Z->WriteMemory (0x8101, 0x42);
		auto *C = Z->GetCPU ();
		C->setRegPC (0x8100);
		C->setRegA (0);
		C->execute ();
		chk ("M1NOT: LD A,0x42 en 0x8100 se ejecuta", Z->IsM1NOT () && C->getRegA () == 0x42 && C->getRegPC () == 0x8102);
		Z->SetHiRes (M::WRXAuto, FALSE, FALSE, M::CharNone);
		C->setRegPC (0x8100);
		C->setRegA (0);
		C->execute ();
		chk ("sin M1NOT, en 0x8100 la CPU ve un NOP (es pantalla)", C->getRegA () == 0 && C->getRegPC () == 0x8101);
		Z->SetHiRes (M::WRXAuto, FALSE, TRUE, M::CharQSUDG);
		chk ("M1NOT: no con el QS UDG (su RAM está en 0x8400), ni con 16K",
		     !Z->IsM1NOT () && (Z->SetRAMSize (16), Z->SetHiRes (M::WRXAuto, FALSE, TRUE, M::CharNone), !Z->IsM1NOT ()));
		Z->SetHiRes (M::WRXAuto, FALSE, FALSE, M::CharNone);
	}

	// sonido (fase Z4b): ZON X-81, Quicksilva y el del televisor
	{
		typedef CZX81Machine M;
		// lo que se oye en unos cuadros: la diferencia entre la muestra más alta y la más baja
		auto Loudness = [] (int nFrames) -> int
		{
			int nMin = 0, nMax = 0;
			for (int f = 0; f < nFrames; f++)
			{
				Z->RunFrame ();
				const s16 *p = Z->GetAudio ()->GetBuffer ();
				for (unsigned i = 0; i < Z->GetAudio ()->GetFrameCount () * 2; i++)
				{
					nMin = p[i] < nMin ? p[i] : nMin;
					nMax = p[i] > nMax ? p[i] : nMax;
				}
				Z->GetAudio ()->ClearBuffer ();
			}
			return nMax - nMin;
		};
		Z->SetRAMSize (16);
		Z->SetROM (ROM.data ());
		zrun (100);
		chk ("sin tarjeta ni televisor: en silencio", Loudness (20) < 50);
		Z->SetSound (M::SoundZONX, FALSE);
		const u8 Tone[][2] = {{0, 0x40}, {1, 0}, {7, 0x3E}, {8, 15}};
		for (auto &r : Tone)
		{
			Z->outPort (0x00DF, r[0]);	// (0xBF, 0xCF o 0xDF: el registro)
			Z->outPort (0x000F, r[1]);	// (0x0F o 0x1F: su valor)
		}
		chk ("ZON X-81: OUT (0xDF) elige y OUT (0x0F) escribe", Z->GetAY ()->GetRegister (8) == 15 && Z->GetAY ()->GetRegister (7) == 0x3E);
		int nZONX = Loudness (20);
		chk ("ZON X-81: el tono A suena", nZONX > 1000);
		Z->SetSound (M::SoundQuicksilva, FALSE);
		for (auto &r : Tone)
		{
			Z->poke8 (0x7FFF, r[0]);	// (en la memoria: 0x7FFF el registro, 0x7FFE su valor)
			Z->poke8 (0x7FFE, r[1]);
		}
		chk ("Quicksilva: 0x7FFF elige y 0x7FFE escribe; los OUT de la ZON X no", Z->GetAY ()->GetRegister (8) == 15
		     && (Z->outPort (0x00DF, 9), Z->outPort (0x000F, 7), Z->GetAY ()->GetRegister (9) == 0));
		chk ("Quicksilva: suena", Loudness (20) > 1000);
		Z->SetSound (M::SoundNone, FALSE);
		Z->outPort (0x00DF, 8);
		Z->outPort (0x000F, 15);
		chk ("sin tarjeta, los OUT no llegan al AY", Z->GetAY ()->GetRegister (8) == 0 && Loudness (20) < 50);
		Z->SetSound (M::SoundNone, TRUE);
		chk ("el sonido del televisor: la VSYNC se oye", Loudness (20) > 1000);
		Z->SetSound (M::SoundNone, FALSE);
		chk ("y sin él, otra vez en silencio", Loudness (20) < 50);
	}

	// el teclado del PC (fase Z4c): sus signos con el SHIFT del ZX81 o del ZX80
	{
		// ¿está pulsada la tecla de la fila (bit del byte alto a 0) y el bit?
		auto Down = [] (u8 nRow, u8 nBit) -> boolean { return !(kb.ReadPort ((u8) ~(1 << nRow)) & (1 << nBit)); };
		auto PC = [] (u8 nMods, u8 nKey) { u8 Keys[6] = {nKey, 0, 0, 0, 0, 0}; kb.SetPCKeys (nMods, Keys); };
		kb.SetKeyLayout (CZXKeyboard::KeyLayoutSpectrum);
		PC (0, 0x30);			// +
		chk ("Spectrum: + es SYMBOL SHIFT + K", Down (7, 1) && Down (6, 2) && !Down (0, 0));
		kb.SetKeyLayout (CZXKeyboard::KeyLayoutZX81);
		PC (0, 0x30);
		chk ("ZX81: + es SHIFT + K", Down (0, 0) && Down (6, 2) && !Down (7, 1));
		PC (0, 0x36);			// ,
		chk ("ZX81: , es SHIFT + .", Down (0, 0) && Down (7, 1));
		PC (0, 0x37);			// .
		chk ("ZX81: . es la tecla . (sin SHIFT)", Down (7, 1) && !Down (0, 0));
		PC (0x02, 0x37);		// Mayúsculas + . = :
		chk ("ZX81: : (Mayúsculas + .) es SHIFT + Z", Down (0, 0) && Down (0, 1) && !Down (7, 1));
		PC (0x02, 0x30);		// *
		chk ("ZX81: * es SHIFT + B", Down (0, 0) && Down (7, 4));
		PC (0, 0x2D);			// '
		chk ("ZX81: ' da \" (SHIFT + P)", Down (0, 0) && Down (5, 0));
		kb.SetKeyLayout (CZXKeyboard::KeyLayoutZX80);
		PC (0x02, 0x30);
		chk ("ZX80: * es SHIFT + P", Down (0, 0) && Down (5, 0) && !Down (7, 4));
		PC (0, 0x2D);
		chk ("ZX80: \" es SHIFT + Y", Down (0, 0) && Down (5, 4));
		PC (0, HID_KEY_TAB);
		chk ("ZX80/ZX81: TAB no hace nada (no hay modo extendido)", !Down (0, 0) && !Down (7, 1));

		// el joystick Kempston, a las teclas de cursor (5-8 y 0)
		kb.SetJoystickMode (JoystickKempston);
		kb.SetCursorMode (CursorJoystickOnly);
		PC (0, HID_KEY_RIGHT);
		chk ("ZX81: el Kempston va a las teclas (derecha = 8)", Down (4, 2) && !Down (0, 0));
		kb.SetKeyLayout (CZXKeyboard::KeyLayoutSpectrum);
		chk ("Spectrum: el Kempston, por su puerto (no a las teclas)", !Down (4, 2) && kb.ReadKempston () != 0);
		PC (0, 0);
		kb.SetCursorMode (CursorBoth);
		kb.SetJoystickMode (JoystickNone);
	}

	// la impresora ZX Printer (fase Z5a): LPRINT y COPY, el papel, el texto y el PNG
	{
		Z->SetRAMSize (16);
		Z->SetROM (ROM.data ());
		Z->SetPrinter (TRUE);
		Z->GetPrinter ()->Tear ();
		zrun (150);
		chk ("ZX Printer: está (bit 6 a 0) y parada", Z->inPort (0x00FB) == 0x3E);
		zpress ({CS, key ('s')});		// LPRINT
		zpress ({CS, key ('p')});		// "
		for (char c : std::string ("hola")) zpress ({key (c)});
		zpress ({CS, key ('p')});
		zpress ({ENTER}, 4, 150);
		CZXPrinter *P = Z->GetPrinter ();
		chk ("LPRINT \"HOLA\": 8 líneas de puntos y el texto", P->GetRows () == 8
		     && strcmp (P->GetText (), "HOLA\n") == 0 && P->HasText ());
		chk ("la H, en el papel como en la ROM", P->GetRow (1)[0] == ROM[0x1E00 + 0x2D * 8 + 1] && P->GetRow (1)[5] == 0);
		zpress ({key ('p')});			// PRINT "AB" (en la pantalla)
		zpress ({CS, key ('p')});
		zpress ({key ('a')});
		zpress ({key ('b')});
		zpress ({CS, key ('p')});
		zpress ({ENTER}, 4, 100);
		zpress ({key ('z')});			// COPY (la Z en el cursor K)
		zpress ({ENTER}, 4, 600);
		chk ("COPY: las 22 líneas de arriba de la pantalla, 176 de puntos más", P->GetRows () == 8 + 176);
		const char *pText = P->GetText ();
		chk ("y su texto: HOLA, AB y 21 vacías", strncmp (pText, "HOLA\nAB\n\n", 9) == 0
		     && std::count (pText, pText + strlen (pText), '\n') == 1 + 22);
		static u8 PNG[200000];
		unsigned nPNG = P->MakePNG (PNG, sizeof PNG);
		chk ("el PNG: su firma, 256 x 184", nPNG > 184 * 33 && memcmp (PNG + 1, "PNG", 3) == 0
		     && PNG[16 + 2] == 1 && PNG[16 + 3] == 0 && PNG[20 + 2] == 0 && PNG[20 + 3] == 184);
		FILE *f = fopen ("/tmp/zxprinter_test.png", "wb");
		if (f != 0) { fwrite (PNG, 1, nPNG, f); fclose (f); }
		Z->Reset ();
		chk ("el papel se queda tras el reset", P->GetRows () == 184);
		P->Tear ();
		chk ("arrancado: vacío, y sin PNG", P->GetRows () == 0 && !P->HasText () && P->MakePNG (PNG, sizeof PNG) == 0);
		Z->SetPrinter (FALSE);
		chk ("sin impresora, el puerto FB da 0xFF", Z->inPort (0x00FB) == 0xFF);
	}

	// el Chroma (fase Z5b): color por el puerto 7FEF
	{
		typedef CZX81Machine M;
		auto Pixel = [] (unsigned x, unsigned y) -> TPixel { return Z->GetScreenBuffer ()[y * SCREEN_WIDTH + x]; };
		auto Color = [] (unsigned n) -> TPixel { return RGB565 (SpectrumPaletteRGB[n]); };
		Z->SetROM (ROM.data ());
		Z->SetChroma (FALSE);
		Z->SetRAMSize (48);
		Z->SetHiRes (M::WRXAuto, TRUE, FALSE, M::CharNone);
		zrun (150);
		chk ("sin el Chroma, el puerto 7FEF no está (0xFF)", Z->inPort (0x7FEF) == 0xFF);
		Z->SetChroma (TRUE);
		chk ("con él, está (0x02)", Z->inPort (0x7FEF) == 0x02);
		Z->outPort (0x7FEF, 0x10 | 2);		// (sin el bit 5: apagado)
		chk ("sin el bit 5, sigue apagado", Z->GetChromaMode () == 0);
		// modo 1: el fichero de atributos, en D_FILE + 0x8000
		for (unsigned a = 0xC000; a < 0x10000; a++) Z->WriteMemory ((u16) a, 0x16);	// papel azul, tinta amarilla
		Z->outPort (0x7FEF, 0x30 | 2);		// encendido, modo 1, borde rojo
		zrun (3);
		chk ("modo 1: el papel de un espacio, azul; el borde, rojo",
		     Pixel (BORDER_LEFT + 80, BORDER_TOP + 40) == Color (1) && Pixel (40, 40) == Color (2));
		chk ("y la tinta del cursor (inverso: la tinta es el fondo), amarilla",
		     Pixel (BORDER_LEFT, BORDER_TOP + 23 * 8) == Color (6));
		// modo 0: por carácter, la tabla de 0xC000
		for (unsigned a = 0xC000; a < 0xC400; a++) Z->WriteMemory ((u16) a, 0x4F);	// papel verde, tinta blanca
		Z->outPort (0x7FEF, 0x20 | 0);		// modo 0, borde negro
		zrun (3);
		chk ("modo 0: por carácter (verde), y el borde negro",
		     Pixel (BORDER_LEFT + 80, BORDER_TOP + 40) == Color (4) && Pixel (40, 40) == Color (0));
		{
			static u8 Snap[256 * 1024];
			unsigned nSnap = Z->SaveState (0, Snap, sizeof Snap);
			std::string Text ((const char *) Snap, nSnap);
			chk ("el .z81: [COLOUR] con el modo del Chroma", Text.find ("[COLOUR]\nTYPE Chroma\nCHROMA_MODE 20\n") != std::string::npos);
		}
		Z->Reset ();
		chk ("reset: el Chroma vuelve apagado", Z->GetChromaMode () == 0);
		Z->SetChroma (FALSE);
		Z->SetHiRes (M::WRXAuto, FALSE, FALSE, M::CharNone);
		Z->SetRAMSize (16);
	}

	// el ZX80 (fase Z2): sin generador de NMI, su imagen con los biestables
	std::vector<u8> ROM80 = ReadFile (ROMDIR "zx80.rom");
	chk ("zx80.rom: 4K", ROM80.size () == 0x1000);
	Z->SetBoard (BoardZX80);
	Z->SetROM (ROM80.data ());
	Z->SetRAMSize (16);
	chk ("ZX80: su nombre y su ROM, dos veces en los 8K", strcmp (Z->GetName (), "Sinclair ZX80") == 0
	     && Z->ReadMemory (0x1000) == ROM80[0] && Z->ReadMemory (0x0FFF) == ROM80[0xFFF]);
	zrun (200);
	chk ("ZX80: arranca con el cursor K abajo, sin NMI", RowBlack (23) > 20 && RowBlack (22) == 0 && RowBlack (0) == 0
							  && !Z->IsNMIGenerator ());
	zpress ({key ('q')}, 3, 20);		// NEW, su palabra en la Q
	chk ("ZX80: Q escribe NEW", RowBlack (23) > 60);
	zpress ({ENTER}, 4, 60);
	Z->SetFiles (&Files);
	Files.nSaves = 0;
	zpress ({key ('e')}, 3, 20);		// SAVE
	zpress ({ENTER}, 4, 60);
	chk ("ZX80: SAVE, sin nombre: zx80prog.o, desde 0x4000", Files.nSaves == 1 && Files.Name == "zx80prog.o"
	     && Files.Data.size () > 0x28 && Files.Data.size () < 0x100);
	Files.Tape = Files.Data;
	int nLoads = Files.nLoads;
	zpress ({key ('w')}, 3, 20);		// LOAD
	zpress ({ENTER}, 4, 60);
	chk ("ZX80: LOAD, la cinta puesta", Files.nLoads == nLoads + 1 && RowBlack (23) > 5);

	// la carga real en el ZX80: LOAD sin cinta espera; la cinta se oye con
	// «Oír la carga» (su ROM no hace OUT: la tele no suena) y no sin él
	{
		zpress ({key ('q')}, 3, 20);	// NEW
		zpress ({ENTER}, 4, 60);
		std::vector<u8> Prog = Files.Data;
		Files.Tape.clear ();
		Z->SetRealLoad (TRUE);
		Z->GetAudio ()->SetTapeSound (TRUE);
		zpress ({key ('w')}, 3, 20);	// LOAD
		zpress ({ENTER}, 4, 100);
		chk ("ZX80, carga real: LOAD sin cinta, esperando", Z->IsTapeWaiting () && !Z->IsTapePlaying ());
		Z->InsertTape (Prog.data (), (unsigned) Prog.size (), FALSE);
		chk ("ZX80, carga real: al elegirlo, en marcha", Z->IsTapePlaying ());
		int nSound = Sound (200);	// (toda la carga: unos 3 s)
		chk ("ZX80, carga real: con «Oír la carga», se oye la cinta", nSound > 1000);
		printf ("      (%d muestras)\n", nSound);
		int n = 0;
		while (Z->IsTapePlaying () && n < 3000) { zrun (10); n += 10; }
		zrun (100);
		boolean bSame = TRUE;
		for (unsigned i = 0x28; i < Prog.size (); i++) bSame = bSame && Z->ReadMemory ((u16) (0x4000 + i)) == Prog[i];
		chk ("ZX80, carga real: lo carga", !Z->IsTapePlaying () && bSame && RowBlack (23) > 5);
		Z->GetAudio ()->SetTapeSound (FALSE);
		Files.Tape = Prog;
		zpress ({key ('w')}, 3, 20);	// LOAD, con la cinta puesta
		zpress ({ENTER}, 4, 10);
		boolean bPlaying = Z->IsTapePlaying ();
		nSound = 0;
		for (n = 0; Z->IsTapePlaying () && n < 3000; n += 10) nSound += Sound (10);
		chk ("ZX80, carga real: sin «Oír la carga», en silencio (toda la carga)", bPlaying && nSound == 0 && n > 50);
		Z->GetAudio ()->SetTapeSound (TRUE);
		Z->SetRealLoad (FALSE);
	}
	Z->SetFiles (0);
	Z->SetBoard (BoardZX80ROM8K);
	Z->SetROM (ROM.data ());
	chk ("ZX80 con la ROM de 8K", strcmp (Z->GetName (), "Sinclair ZX80 (ROM 8K)") == 0 && Z->IsZX80 ());
	zrun (200);
	boolean bNMI8K = FALSE;
	for (int i = 0; i < 50; i++)
	{
		zrun (1);
		bNMI8K = bNMI8K || Z->IsNMIGenerator ();
	}
	chk ("ZX80/8K: arranca con la ROM del ZX81 (solo FAST: sin NMI)", RowBlack (23) > 20 && RowBlack (0) == 0 && !bNMI8K);

	printf (fails == 0 ? "todo OK\n" : "%d FALLOS\n", fails);
	return fails != 0;
}
