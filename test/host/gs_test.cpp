// General Sound (gs=), con roms/gs.rom (la 1.05a de ZEsarUX):
//
//  - Los puertos del Spectrum: 0xBB (estado y órdenes), 0xB3 (datos y su
//    salida) y 0x33 (reinicio), en cualquier modelo; sin gs=, no están.
//  - Su firmware arranca, contesta a las órdenes y cuenta su memoria (#20,
//    «tamaño de la memoria», crece con 128 KB, 512 KB, 1 MB y 2 MB).
//  - Un módulo MOD hecho aquí, cargado y tocado por un programa del
//    Spectrum (#30, sus bytes por 0xB3, #D2 y #31): suena.
//  - El sonido: con #02 (volúmenes a tope), #04 (canal) y #06 (un byte al
//    canal), la salida izquierda (canales 1 y 2) o la derecha (3 y 4) se
//    mueve y llega a las muestras del cuadro.
//  - Su Z80 va a 12 MHz: unos 240000 ciclos por cuadro.
//
//   (con las mismas FLAGS y CORE que las demás pruebas de la Action)
//   g++ $FLAGS -o gs_test gs_test.cpp $CORE roms_host.S
#include "testutil.h"
#include <string.h>

static CGeneralSound *G;

// Una orden (con su dato, si lo lleva) y espera a que la tome (bit 0 del
// estado a 0); TRUE si la ha tomado
static bool Command (u8 nCommand, int nData = -1, int nWait = 50)
{
	if (nData >= 0)
	{
		S->outPort (0x00B3, (u8) nData);
	}
	S->outPort (0x00BB, nCommand);
	for (int i = 0; i < nWait; i++)
	{
		run (1);
		if (!(S->inPort (0x00BB) & 0x01))
		{
			return true;
		}
	}
	return false;
}

// Espera a que haya un dato en su salida (bit 7) y lo lee
static int Result (void)
{
	for (int i = 0; i < 50; i++)
	{
		if (S->inPort (0x00BB) & 0x80)
		{
			return S->inPort (0x00B3);
		}
		run (1);
	}
	return -1;
}

static long MemorySize (void)
{
	// (al arrancar, su firmware prueba toda la RAM: con 2 MB, unos 8 s)
	if (!Command (0x20, -1, 600))
	{
		return -1;
	}
	long n = 0;
	for (int i = 0; i < 3; i++)
	{
		int b = Result ();
		if (b < 0) return -1;
		n |= (long) b << (i * 8);
	}
	return n;
}

int main (void)
{
	std::vector<u8> ROM = ReadFile (ROMDIR "gs.rom");
	chk ("gs.rom de 32 KB", ROM.size () == 0x8000);
	if (ROM.size () != 0x8000) return 1;

	S = new CSpectrum (&kb, &tape);
	S->SetModel (Model48K);
	S->Reset ();
	G = S->GetGeneralSound ();
	chk ("sin gs=, 0xBB no es suyo", !S->IsGeneralSoundActive () && S->inPort (0x00BB) == 0xFF);
	S->SetGeneralSoundROM (ROM.data ());
	S->SetGeneralSound (512);
	chk ("con gs=512, está (en el 48K)", S->IsGeneralSoundActive () && G->GetRAMKB () == 512);

	S->Reset ();
	u64 nCycles = G->GetCycles ();
	run (100);
	u64 nPerFrame = (G->GetCycles () - nCycles) / 100;
	chk ("12 MHz: unos 240000 ciclos por cuadro", nPerFrame > 239000 && nPerFrame < 241000);
	chk ("el estado: los bits 1-6 a 1", (S->inPort (0x00BB) & 0x7E) == 0x7E);

	long nSize512 = MemorySize ();
	printf ("   memoria con 512 KB: %ld\n", nSize512);
	chk ("#20 (tamaño de la memoria): la contesta", nSize512 > 0);

	unsigned Sizes[] = {128, 1024, 2048};
	long nPrev = 0;
	bool bGrows = true;
	for (unsigned k : Sizes)
	{
		S->SetGeneralSound (k);
		S->Reset ();
		run (100);
		long n = MemorySize ();
		printf ("   memoria con %u KB: %ld\n", k, n);
		if (k == 128) { bGrows = bGrows && n > 0 && n < nSize512; nPrev = nSize512; }
		else { bGrows = bGrows && n > nPrev; nPrev = n; }
	}
	chk ("y crece con 128 KB, 512 KB, 1 MB y 2 MB", bGrows);

	// el sonido
	S->SetGeneralSound (512);
	S->Reset ();
	run (100);
	bool bOK = Command (0x01) && Command (0x02) && Command (0x04, 0) && Command (0x06, 0xF0);
	run (2);
	int nL, nR;
	G->GetLevel (GS_SLOTS - 1, &nL, &nR);
	chk ("#06 al canal 1 a tope: la salida izquierda sube, la derecha no", bOK && nL > 3000 && nR == 0);
	bOK = Command (0x04, 2) && Command (0x06, 0x10);
	run (2);
	G->GetLevel (GS_SLOTS - 1, &nL, &nR);
	chk ("y al canal 3: la derecha baja", bOK && nR < -3000);

	S->m_Audio.ClearBuffer ();
	S->RunFrame ();
	const s16 *pBuf = S->m_Audio.GetBuffer ();
	unsigned nFrames = S->m_Audio.GetFrameCount ();
	long nSumL = 0, nSumR = 0;
	for (unsigned i = 0; i < nFrames; i++) { nSumL += pBuf[i * 2]; nSumR += pBuf[i * 2 + 1]; }
	chk ("llega a las muestras del cuadro (izquierda arriba, derecha abajo)",
	     nFrames > 900 && nSumL / (long) nFrames > 1000 && nSumR / (long) nFrames < -1000);

	// un módulo: un MOD de 4 canales hecho aquí (una muestra cuadrada de 64
	// bytes en bucle y la nota C-3 en el canal 1), cargado con #30, sus bytes
	// por 0xB3 y #D2, y tocado con #31: un programa del Spectrum lo manda
	std::vector<u8> MOD (1084, 0);
	memcpy (&MOD[0], "PRUEBA GS", 9);
	MOD[20 + 22] = 0; MOD[20 + 23] = 32;		// muestra 1: 32 palabras
	MOD[20 + 25] = 64;				// volumen
	MOD[20 + 26] = 0; MOD[20 + 27] = 0;		// bucle desde 0
	MOD[20 + 28] = 0; MOD[20 + 29] = 32;		// de 32 palabras
	MOD[950] = 1; MOD[951] = 127;			// una posición: el patrón 0
	memcpy (&MOD[1080], "M.K.", 4);
	std::vector<u8> Pattern (1024, 0);
	for (unsigned nRow = 0; nRow < 64; nRow += 16)
	{
		u8 *c = &Pattern[nRow * 16];		// canal 1
		c[0] = 428 >> 8; c[1] = 428 & 0xFF;	// C-3...
		c[2] = 0x10; c[3] = 0x00;		// ... con la muestra 1
	}
	MOD.insert (MOD.end (), Pattern.begin (), Pattern.end ());
	for (unsigned i = 0; i < 64; i++)
	{
		MOD.push_back (i < 32 ? 0x60 : 0xA0);	// (con signo: +96 y -96)
	}
	S->SetModel (Model48K);
	S->SetGeneralSound (512);
	S->Reset ();
	run (150);
	for (unsigned i = 0; i < MOD.size (); i++)
	{
		S->m_Mem.Write (0x9000 + i, MOD[i]);
	}
	static const u8 Loader[] =
	{
		0xF3,			// DI
		0x21, 0x00, 0x90,	// LD HL,9000
		0x11, 0, 0,		// LD DE,longitud
		0x3E, 0x30, 0xD3, 0xBB,	// LD A,30: OUT (BB),A
		0xCD, 0x40, 0x80,	// CALL espera
		0x7E, 0xD3, 0xB3,	// bucle: LD A,(HL): OUT (B3),A
		0xDB, 0xBB, 0x17, 0x38, 0xFB,	// IN A,(BB): RLA: JR C,-5
		0x23, 0x1B, 0x7A, 0xB3, 0x20, 0xF2,	// INC HL: DEC DE: LD A,D: OR E: JR NZ,bucle
		0x3E, 0xD2, 0xD3, 0xBB,	// LD A,D2: OUT (BB),A
		0xCD, 0x40, 0x80,
		0x3E, 0x01, 0xD3, 0xB3,	// LD A,1: OUT (B3),A
		0x3E, 0x31, 0xD3, 0xBB,	// LD A,31: OUT (BB),A
		0xCD, 0x40, 0x80,
		0x18, 0xFE		// JR $
	};
	for (unsigned i = 0; i < sizeof Loader; i++)
	{
		S->m_Mem.Write (0x8000 + i, Loader[i]);
	}
	S->m_Mem.Write (0x8005, MOD.size () & 0xFF);
	S->m_Mem.Write (0x8006, MOD.size () >> 8);
	static const u8 Wait[] = {0xDB, 0xBB, 0x1F, 0x38, 0xFB, 0xC9};	// IN A,(BB): RRA: JR C,-5: RET
	for (unsigned i = 0; i < sizeof Wait; i++)
	{
		S->m_Mem.Write (0x8040 + i, Wait[i]);
	}
	S->m_CPU.setRegPC (0x8000);
	run (300);
	chk ("el programa ha mandado el módulo y la orden de tocarlo", S->m_CPU.getRegPC () == 0x802E);
	unsigned nChanges = 0;
	int nMin = 0, nMax = 0;
	for (int f = 0; f < 25; f++)
	{
		S->m_Audio.ClearBuffer ();
		S->RunFrame ();
		const s16 *p = S->m_Audio.GetBuffer ();
		for (unsigned i = 1; i < S->m_Audio.GetFrameCount (); i++)
		{
			nChanges += p[i * 2] != p[i * 2 - 2];
			if (p[i * 2] < nMin) nMin = p[i * 2];
			if (p[i * 2] > nMax) nMax = p[i * 2];
		}
	}
	printf ("   módulo: %u cambios, de %d a %d\n", nChanges, nMin, nMax);
	chk ("suena: la salida izquierda (canal 1) sube y baja", nChanges > 200 && nMax - nMin > 4000);

	// reinicio por 0x33
	S->outPort (0x0033, 0x80);
	run (1);
	G->GetLevel (GS_SLOTS - 1, &nL, &nR);
	chk ("0x33 con el bit 7: reinicia la tarjeta (sin sonido)", nL == 0 && nR == 0);

	// en el Pentagon y el 128K también
	S->SetModel (ModelPentagon);
	chk ("en otros modelos también", S->IsGeneralSoundActive ());
	S->SetGeneralSound (0);
	chk ("gs=0: fuera", !S->IsGeneralSoundActive ());

	printf ("%s\n", fails ? "FALLOS" : "todo bien");
	return fails != 0;
}
