// jupiterace_test.cpp - El Jupiter Ace (jupiterace.cpp)
//
//  Sin la ROM (en CI; la ROM no va en el repositorio), con programas de
//  prueba en una ROM nuestra:
//  - el mapa de memoria: la pantalla y los caracteres en 2000-2FFF (con sus
//    ecos; los caracteres no se leen), la RAM de 1K y sus ecos, la ampliación
//  - el cuadro de 64896 t-states y la INT en la línea 248 (píxel 308)
//  - el WAIT al tocar 2400-27FF mientras se dibuja, y no en 2000-23FF
//  - la imagen: 32x24, blanco sobre negro, el inverso con el bit 7
//  - el teclado: la matriz del Spectrum recolocada (SYMBOL SHIFT y V)
//  - el altavoz: IN a 0, OUT a 1; MIC con el bit 3
//  - el .ace: grabar y volver a cargar
//  Con la ROM (JUPITERACE_ROM=fichero): arranca (FRAMES cuenta uno por
//  cuadro) y 2 2 + . da 4 OK.
//
//   g++ $FLAGS -o jupiterace_test jupiterace_test.cpp $CORE $S/jupiterace.cpp roms_host.S
#include "testutil.h"
#include "jupiterace.h"
#include "palette.h"
#include <stdlib.h>
#include <string>

static CJupiterAce *A;
static u8 ROM[ACE_ROM_SIZE];

static void arun (int n)
{
	for (int i = 0; i < n; i++)
	{
		A->RunFrame ();
		A->GetAudio ()->ClearBuffer ();
	}
}

// Un programa en la ROM desde 0 (y lo que haga falta en 0x38)
static void Program (std::initializer_list<u8> Code, std::initializer_list<u8> Int = {0xFB, 0xC9})
{
	memset (ROM, 0, sizeof ROM);
	unsigned i = 0;
	for (u8 b : Code) ROM[i++] = b;
	i = 0x38;
	for (u8 b : Int) ROM[i++] = b;
	A->SetROM (ROM);
}

static void Step (void)
{
	A->GetCPU ()->execute ();
}

// El texto de una fila de la pantalla (los códigos son ASCII; el bit 7, inverso)
static std::string Row (unsigned nRow)
{
	std::string s;
	for (unsigned c = 0; c < 32; c++)
	{
		u8 b = A->ReadMemory (0x2400 + nRow * 32 + c) & 0x7F;
		s += b >= 32 && b < 127 ? (char) b : '.';
	}
	return s;
}

static std::string Screen (void)
{
	std::string s;
	for (unsigned r = 0; r < 24; r++) s += Row (r) + "\n";
	return s;
}

// Los ficheros de LOAD y SAVE, en memoria
static struct CTestFiles : public CZX8xFiles
{
	std::string Name;
	std::vector<u8> Data;
	int nLoads = 0, nSaves = 0;
	int Load (const char *pName, u8 *pBuffer, unsigned nMax) override
	{
		nLoads++;
		if (Name != pName) return -1;
		memcpy (pBuffer, Data.data (), Data.size ());
		return (int) Data.size ();
	}
	int LoadTape (u8 *pBuffer, unsigned nMax, boolean *pP81) override	{ return -1; }
	boolean Save (const char *pName, const u8 *pData, unsigned nSize) override
	{
		nSaves++;
		Name = pName;
		Data.assign (pData, pData + nSize);
		return TRUE;
	}
} Files;

// Escribir en el Ace (las teclas, donde están en el Spectrum; las letras,
// en minúsculas, como salen en el Ace)
static void TypeKey (std::initializer_list<int> K)
{
	u8 m[8] = {0};
	for (int k : K) m[k >> 3] |= 1 << (k & 7);
	kb.SetGPIOMatrix (m);
	arun (4);
	u8 z[8] = {0};
	kb.SetGPIOMatrix (z);
	arun (4);
}

static void Type (const char *p)
{
	static const char *Rows[8] = {"\x01ZXCV", "ASDFG", "QWERT", "12345", "09876", "POIUY", "\nLKJH", " \x02MNB"};
	static const char *Sym[8] = {"\x01:\x00?/", "~|\\{}", "\x00\x00\x00<>", "!@#$%", "_)('&", "\";\x00][", "\n=+-^", " \x02.,*"};
	for (; *p != '\0'; p++)
	{
		char c = *p;
		bool bDone = false;
		for (int r = 0; r < 8 && !bDone; r++)
		{
			for (int b = 0; b < 5 && !bDone; b++)
			{
				if (Rows[r][b] == c)
				{
					TypeKey ({K(r, b)});
					bDone = true;
				}
				else if (c >= 'a' && c <= 'z' && Rows[r][b] == c - 32)
				{
					TypeKey ({K(r, b)});
					bDone = true;
				}
				else if (Sym[r][b] == c && c != 0)
				{
					TypeKey ({K(7, 1), K(r, b)});
					bDone = true;
				}
			}
		}
	}
}

// Un .tap del Ace con el formato del Spectrum, como tools/jtap2sptap.py (el
// byte de tipo delante de cada bloque: 00, FF, 00...); con bSpecSum, la suma
// de los de datos con él, como la haría el Spectrum
static std::vector<u8> SpecFormat (const std::vector<u8> &Tap, bool bSpecSum = false)
{
	std::vector<u8> Out;
	bool bOdd = false;
	for (size_t n = 0; n + 2 <= Tap.size (); )
	{
		unsigned nLen = Tap[n] | (Tap[n + 1] << 8);
		u8 nFlag = bOdd ? 0xFF : 0x00;
		Out.push_back ((u8) ((nLen + 1) & 0xFF));
		Out.push_back ((u8) ((nLen + 1) >> 8));
		Out.push_back (nFlag);
		Out.insert (Out.end (), Tap.begin () + n + 2, Tap.begin () + n + 2 + nLen);
		if (bSpecSum) Out.back () ^= nFlag;
		bOdd = !bOdd;
		n += 2 + nLen;
	}
	return Out;
}

// Los semiperiodos de lo que sale por el MIC durante nTstates (instrucción a
// instrucción, sin acabar el cuadro: el SAVE va sin interrupciones)
static std::vector<int> MicEdges (int nTstates)
{
	std::vector<int> v;
	int nEnd = A->GetTstates () + nTstates, nLast = -1;
	bool bMic = A->GetMic ();
	while (A->GetTstates () < nEnd)
	{
		A->GetCPU ()->execute ();
		if (A->GetMic () != bMic)
		{
			bMic = A->GetMic ();
			if (nLast >= 0) v.push_back (A->GetTstates () - nLast);
			nLast = A->GetTstates ();
		}
	}
	return v;
}

int main (void)
{
	A = new CJupiterAce (&kb);

	// el mapa de memoria
	Program ({0x76});
	A->WriteMemory (0x2000, 0x41);
	chk ("2000 es la pantalla (2400)", A->ReadMemory (0x2400) == 0x41);
	A->WriteMemory (0x2C08, 0x5A);
	A->WriteMemory (0x2C11, 0x80);
	A->WriteMemory (0x2FFF, 0x00);
	// (2C08: A3-A9 = 01; 2C11: 02; 2FFF: 7F)
	chk ("los caracteres se leen con OR los bits A3-A9 de la dirección; el 7, bien",
	     A->ReadMemory (0x2C08) == 0x5B && A->ReadMemory (0x2808) == 0x5B && A->ReadMemory (0x2C11) == 0x82 && A->ReadMemory (0x2FFF) == 0x7F);
	chk ("pero se escriben (y 2800 es 2C00)", A->GetCharRAM (8) == 0x5A);
	A->WriteMemory (0x3C10, 0x77);
	chk ("la RAM de 1K se repite en 3000, 3400 y 3800",
	     A->ReadMemory (0x3010) == 0x77 && A->ReadMemory (0x3410) == 0x77 && A->ReadMemory (0x3810) == 0x77);
	A->WriteMemory (0x4000, 0x12);
	chk ("sin ampliación, 4000 no hay nada (FF)", A->ReadMemory (0x4000) == 0xFF);
	A->SetRAMExpansion (16);
	A->WriteMemory (0x7FFF, 0x34);
	A->WriteMemory (0x8000, 0x56);
	chk ("con 16K, 4000-7FFF y nada más", A->ReadMemory (0x7FFF) == 0x34 && A->ReadMemory (0x8000) == 0xFF);
	A->SetRAMExpansion (48);
	A->WriteMemory (0xFFFF, 0x9A);
	chk ("con 48K, hasta FFFF", A->ReadMemory (0xFFFF) == 0x9A);
	A->WriteMemory (0x0000, 0x00);
	chk ("la ROM no se escribe", A->ReadMemory (0x0000) == 0x76);
	A->SetRAMExpansion (0);

	// el cuadro y la INT: IM 1, EI, HALT; en 0x38, cuenta en 3C00, espera
	// unos 3000 t-states (la INT dura 8 líneas: 1664) y vuelve
	Program ({0x31, 0x00, 0x40,		// LD SP,4000
		  0xED, 0x56,			// IM 1
		  0xFB, 0x76,			// EI; HALT
		  0x18, 0xFC},			// JR -4
		 {0xF5, 0xC5,			// PUSH AF; PUSH BC
		  0x3A, 0x00, 0x3C, 0x3C, 0x32, 0x00, 0x3C,	// LD A,(3C00); INC A; LD (3C00),A
		  0x06, 0xE6, 0x10, 0xFE,	// LD B,230; DJNZ $ (230 x 13)
		  0xC1, 0xF1, 0xC9});		// POP BC; POP AF; RET
	A->WriteMemory (0x3C00, 0);
	arun (1);
	chk ("un cuadro: 64896 t-states", A->GetFrameCount () == 1 && A->GetTstates () < 100);
	arun (10);
	chk ("una INT por cuadro", A->ReadMemory (0x3C00) == 11);
	// cuándo: parado en HALT, al acabar el cuadro, se cuenta hasta la INT
	{
		Program ({0x31, 0x00, 0x40, 0xED, 0x56, 0xFB, 0x76, 0x18, 0xFC}, {0x76});	// la INT se queda en un HALT
		int nAt = -1;
		for (int i = 0; i < 70000 && nAt < 0; i++)
		{
			Step ();
			if (A->GetCPU ()->getRegPC () == 0x39 || (A->GetCPU ()->getRegPC () == 0x38 && !A->GetCPU ()->isIFF1 ()))
			{
				nAt = A->GetTstates ();
			}
		}
		chk ("la INT llega al principio de la línea 248 (FIELD: solo el contador de líneas)",
		     ACE_INT_START == 248 * ACE_LINE_TSTATES && nAt >= ACE_INT_START && nAt < ACE_INT_START + 30);
	}

	// el modo 2 (Valkyr): el byte del bus es el código de la fila 31 que lee
	// el vídeo (la columna, por el t-state) con OR la línea de su dibujo. En
	// un HALT, la INT se atiende al empezar la línea 248 y el byte se lee 4
	// t-states después: la columna 1. La tabla (I=3D): en los pares, el
	// propio número y en los impares 01, así que se salta a 0100 + el byte
	{
		auto Vector = [] (u8 nCol1, u8 nGlyph) -> int
		{
			Program ({0x31, 0x00, 0x40, 0x3E, 0x3D, 0xED, 0x47, 0xED, 0x5E, 0xFB, 0x76, 0x18, 0xFD});
			for (unsigned i = 0; i <= 256; i++) A->WriteMemory (0x3D00 + i, (i & 1) ? 0x01 : (u8) i);
			for (unsigned i = 0; i < 1024; i++) A->WriteMemory (0x2C00 + i, 0);
			for (unsigned c = 0; c < 32; c++) A->WriteMemory (0x27E0 + c, 0x20);
			A->WriteMemory (0x27E1, nCol1);
			A->WriteMemory (0x2C00 + ((nCol1 & 0x7F) << 3), nGlyph);	// (la línea 248: la 0 del dibujo)
			for (int i = 0; i < 70000; i++)
			{
				Step ();
				u16 nPC = A->GetCPU ()->getRegPC ();
				if (nPC >= 0x0100 && nPC < 0x0200) return nPC - 0x100;
			}
			return -1;
		};
		chk ("modo 2: la fila 31 con espacios (como la deja la ROM tras un LOAD), 20h", Vector (0x20, 0) == 0x20);
		chk ("modo 2: el código de la columna 1", Vector (0x0A, 0) == 0x0A);
		chk ("modo 2: el código con OR la línea de su dibujo", Vector (0x02, 0x40) == 0x42);
		chk ("modo 2: el inverso (bit 7) también llega", Vector (0x84, 0x00) == 0x84);
	}

	// el WAIT: LD A,(2400) en mitad de la línea 10 espera a su t-state 128;
	// LD A,(2000), no
	{
		Program ({0x3A, 0x00, 0x24, 0x3A, 0x00, 0x20, 0x76});
		while (A->GetTstates () < 10 * ACE_LINE_TSTATES + 20) Step ();
		// (vuelta a empezar justo ahí)
		A->GetCPU ()->setHalted (false);
		A->GetCPU ()->setRegPC (0);
		int t0 = A->GetTstates ();
		Step ();
		int t1 = A->GetTstates ();
		chk ("LD A,(2400) en la imagen espera al final de su parte de la línea",
		     t1 >= 10 * ACE_LINE_TSTATES + ACE_VISIBLE_TSTATES && t1 - t0 > 13);
		while (A->GetTstates () < 11 * ACE_LINE_TSTATES + 20) Step ();
		A->GetCPU ()->setHalted (false);
		A->GetCPU ()->setRegPC (3);
		t0 = A->GetTstates ();
		Step ();
		chk ("LD A,(2000) no espera", A->GetTstates () - t0 == 13);
		// fuera de la imagen (línea 200) tampoco
		while (A->GetTstates () < 200 * ACE_LINE_TSTATES + 20) Step ();
		A->GetCPU ()->setHalted (false);
		A->GetCPU ()->setRegPC (0);
		t0 = A->GetTstates ();
		Step ();
		chk ("LD A,(2400) en el borde no espera", A->GetTstates () - t0 == 13);
	}

	// la imagen: el carácter 1 con un dibujo, en la celda (2, 3), y el 0x81 (inverso)
	{
		Program ({0x76});
		for (unsigned i = 0; i < 8; i++) A->WriteMemory (0x2C08 + i, i == 0 ? 0xF0 : 0x00);
		for (unsigned i = 0; i < 768; i++) A->WriteMemory (0x2400 + i, 0);
		A->WriteMemory (0x2400 + 3 * 32 + 2, 0x01);
		A->WriteMemory (0x2400 + 3 * 32 + 3, 0x81);
		arun (2);
		TPixel *p = A->GetScreenBuffer ();
		TPixel W = RGB565 (0xFFFFFF), B = RGB565 (0);
		auto Px = [&] (int x, int y) { return p[(BORDER_TOP + y) * SCREEN_WIDTH + BORDER_LEFT + x]; };
		chk ("el dibujo del carácter, blanco sobre negro",
		     Px (16, 24) == W && Px (19, 24) == W && Px (20, 24) == B && Px (16, 25) == B);
		chk ("el inverso", Px (24, 24) == B && Px (28, 24) == W && Px (24, 25) == W);
		chk ("el borde, negro", p[10 * SCREEN_WIDTH + 10] == B && Px (-1, 0) == B);
	}

	// el teclado: V del Spectrum (fila 0, bit 4) es la fila 7, bit 4 del Ace;
	// SYMBOL SHIFT (7, 1), la 0, bit 1; Z (0, 1), la 0, bit 2; M (7, 2), la 7, bit 1
	{
		auto Keys = [&] (std::initializer_list<int> K, u8 nHigh)
		{
			u8 m[8] = {0};
			for (int k : K) m[k >> 3] |= 1 << (k & 7);
			kb.SetGPIOMatrix (m);
			u8 v = CJupiterAce::AceKeys (&kb, nHigh);
			u8 z[8] = {0};
			kb.SetGPIOMatrix (z);
			return v;
		};
		chk ("V: fila 7, bit 4", Keys ({K(0,4)}, 0x7F) == 0x0F && Keys ({K(0,4)}, 0xFE) == 0x1F);
		chk ("SYMBOL SHIFT: fila 0, bit 1", Keys ({K(7,1)}, 0xFE) == 0x1D);
		chk ("Z: fila 0, bit 2; X, bit 3; C, bit 4",
		     Keys ({K(0,1)}, 0xFE) == 0x1B && Keys ({K(0,2)}, 0xFE) == 0x17 && Keys ({K(0,3)}, 0xFE) == 0x0F);
		chk ("SHIFT: fila 0, bit 0; SPACE, fila 7, bit 0", Keys ({K(0,0)}, 0xFE) == 0x1E && Keys ({K(7,0)}, 0x7F) == 0x1E);
		chk ("M, N, B: fila 7, bits 1-3",
		     Keys ({K(7,2)}, 0x7F) == 0x1D && Keys ({K(7,3)}, 0x7F) == 0x1B && Keys ({K(7,4)}, 0x7F) == 0x17);
		chk ("las demás filas, igual (A: fila 1, bit 0; ENTER: 6, 0)",
		     Keys ({K(1,0)}, 0xFD) == 0x1E && Keys ({K(6,0)}, 0xBF) == 0x1E);
		// por el puerto: bits 5-7 a 1 sin cinta
		Program ({0x3E, 0xFE, 0xDB, 0xFE, 0x32, 0x00, 0x3C, 0x76});	// LD A,FE; IN A,(FE); LD (3C00),A
		u8 m[8] = {0}; m[0] = 0x10; kb.SetGPIOMatrix (m);	// V del Spectrum: no está en la fila 0 del Ace
		for (int i = 0; i < 3; i++) Step ();
		u8 z[8] = {0}; kb.SetGPIOMatrix (z);
		chk ("IN A,(FE): teclado y los bits 5-7", A->ReadMemory (0x3C00) == 0xFF);
	}

	// el MIC: el bit 3 del OUT
	Program ({0x3E, 0x08, 0xD3, 0xFE, 0x76});
	Step (); Step ();
	chk ("OUT (FE) con el bit 3: MIC alto", A->GetMic ());

	// lo que se oye (acesound=): el altavoz, el MIC o los dos. LD A,8;
	// OUT (FE),A; XOR A; OUT (FE),A; IN A,(FE)
	{
		auto Levels = [] (CJupiterAce::TSoundSource Source)
		{
			Program ({0x3E, 0x08, 0xD3, 0xFE, 0xAF, 0xD3, 0xFE, 0xDB, 0xFE, 0x76});
			A->SetSoundSource (Source);
			std::vector<int> v;
			for (int i = 0; i < 5; i++)
			{
				Step ();
				if (i != 0 && i != 2) v.push_back (A->GetAudio ()->GetBeeper ());
			}
			return v;
		};
		std::vector<int> s = Levels (CJupiterAce::SoundSpeaker), m = Levels (CJupiterAce::SoundMic),
				 b = Levels (CJupiterAce::SoundBoth);
		chk ("sonido: el altavoz, alto con OUT y bajo con IN, sin el MIC", s[0] > 0 && s[1] == s[0] && s[2] == 0);
		chk ("sonido: el MIC, el bit 3 (el IN no cuenta)", m[0] > 0 && m[1] == 0 && m[2] == 0);
		chk ("sonido: los dos, sumados", b[0] == s[0] + m[0] && b[1] == s[0] && b[2] == 0);
		A->SetSoundSource (CJupiterAce::SoundSpeaker);
	}

	// el .ace: grabar, borrar y cargar
	{
		Program ({0x76});
		A->SetRAMExpansion (16);
		for (unsigned i = 0; i < 768; i++) A->WriteMemory (0x2400 + i, (u8) (i * 7));
		for (unsigned i = 0; i < 1024; i++) A->WriteMemory (0x2C00 + i, (u8) (i ^ 0x5A));
		A->WriteMemory (0x3C40, 0xED);
		A->WriteMemory (0x5000, 0x11);
		A->GetCPU ()->setRegPC (0x1234);
		A->GetCPU ()->setRegSP (0x7F00);
		A->GetCPU ()->setRegBC (0xBEEF);
		A->GetCPU ()->setRegI (0x2A);
		static u8 Buf[0x20000];
		unsigned n = A->SaveState (0, Buf, sizeof Buf);
		chk (".ace: se graba (comprimido)", n > 0 && n < 0x6000 && Buf[n - 2] == 0xED && Buf[n - 1] == 0);
		A->SetRAMExpansion (0);
		const char *pErr = A->LoadState (Buf, n, "x.ace");
		chk (".ace: se carga y sube la ampliación a 16K", pErr == 0 && A->GetRAMExpansion () == 16);
		bool bSame = A->ReadMemory (0x5000) == 0x11 && A->ReadMemory (0x3C40) == 0xED && A->GetCharRAM (5) == (5 ^ 0x5A);
		for (unsigned i = 0; i < 768; i++) bSame = bSame && A->ReadMemory (0x2400 + i) == (u8) (i * 7);
		chk (".ace: la memoria, igual", bSame);
		chk (".ace: los registros", A->GetCPU ()->getRegPC () == 0x1234 && A->GetCPU ()->getRegSP () == 0x7F00
					      && A->GetCPU ()->getRegBC () == 0xBEEF && A->GetCPU ()->getRegI () == 0x2A);
		u8 Bad[4] = {1, 2, 3, 4};
		chk (".ace: uno sin final da error", A->LoadState (Bad, 4, "x.ace") != 0);
		A->SetRAMExpansion (0);
	}

	// la cinta sin la ROM: un .tap hecho aquí y la trampa en 18A7 (con los
	// primeros bytes de las dos rutinas, como en la ROM)
	{
		std::vector<u8> Tap = {26, 0, 0x20, 'd', 'a', 't', 'o', 's', ' ', ' ', ' ', ' ', ' ', 4, 0, 0x00, 0x3C,
				       0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
		u8 nSum = 0;
		for (unsigned i = 2; i < 27; i++) nSum ^= Tap[i];
		Tap[27] = nSum;
		u8 Data[4] = {0x11, 0x22, 0x33, 0x44};
		Tap.insert (Tap.end (), {5, 0, Data[0], Data[1], Data[2], Data[3], (u8) (Data[0] ^ Data[1] ^ Data[2] ^ Data[3])});
		chk (".tap del Ace: se reconoce", CJupiterAce::IsAceTap (Tap.data (), (unsigned) Tap.size ()));
		std::vector<u8> Spec = {19, 0, 0, 3, 'x', 'x', 'x', 'x', 'x', 'x', 'x', 'x', 'x', 'x', 4, 0, 0, 0x80, 0, 0, 0};
		chk (".tap del Spectrum: no", !CJupiterAce::IsAceTap (Spec.data (), (unsigned) Spec.size ()));
		Tap[27] ^= 1;
		chk (".tap con la suma de la cabecera mal: no", !CJupiterAce::IsAceTap (Tap.data (), (unsigned) Tap.size ()));
		Tap[27] ^= 1;

		// el mismo, en un .tzx (bloques 0x10 con el byte de tipo delante, y
		// una pausa en medio)
		std::vector<u8> TZX = {'Z', 'X', 'T', 'a', 'p', 'e', '!', 0x1A, 1, 20};
		TZX.insert (TZX.end (), {0x10, 0xE8, 0x03, 27, 0, 0x00});
		TZX.insert (TZX.end (), Tap.begin () + 2, Tap.begin () + 28);
		TZX.insert (TZX.end (), {0x20, 0x10, 0x00});
		TZX.insert (TZX.end (), {0x10, 0xE8, 0x03, 6, 0, 0xFF});
		TZX.insert (TZX.end (), Tap.begin () + 30, Tap.end ());
		static u8 Out[0x1000];
		unsigned nOut = CJupiterAce::TZXToTap (TZX.data (), (unsigned) TZX.size (), Out, sizeof Out);
		chk (".tzx del Ace: sus bloques, como el .tap", nOut == Tap.size () && memcmp (Out, Tap.data (), nOut) == 0);
		chk (".tzx del Ace: se reconoce", CJupiterAce::IsAceTape (TZX.data (), (unsigned) TZX.size ()));
		std::vector<u8> SpecTZX = {'Z', 'X', 'T', 'a', 'p', 'e', '!', 0x1A, 1, 20, 0x10, 0xE8, 0x03, 19, 0};
		SpecTZX.insert (SpecTZX.end (), Spec.begin () + 2, Spec.end ());
		chk (".tzx del Spectrum: no", !CJupiterAce::IsAceTape (SpecTZX.data (), (unsigned) SpecTZX.size ()));
		chk (".tzx: se pone como cinta", A->InsertTape (TZX.data (), (unsigned) TZX.size ()) && A->GetTapeBlocks () == 2);

		// el mismo, en un .tap con el formato del Spectrum (jtap2sptap.py;
		// o de un programa del Spectrum que lea el audio)
		std::vector<u8> SpecTap = SpecFormat (Tap), SpecTap2 = SpecFormat (Tap, true);
		nOut = CJupiterAce::SpectrumTapToAce (SpecTap.data (), (unsigned) SpecTap.size (), Out, sizeof Out);
		chk (".tap del Ace con el formato del Spectrum: sus bloques, como el del Ace", nOut == Tap.size () && memcmp (Out, Tap.data (), nOut) == 0);
		nOut = CJupiterAce::SpectrumTapToAce (SpecTap2.data (), (unsigned) SpecTap2.size (), Out, sizeof Out);
		chk ("... también con la suma del Spectrum (con el byte de tipo)", nOut == Tap.size () && memcmp (Out, Tap.data (), nOut) == 0);
		chk ("... se reconoce y se pone como cinta", CJupiterAce::IsAceTape (SpecTap.data (), (unsigned) SpecTap.size ())
		     && A->InsertTape (SpecTap.data (), (unsigned) SpecTap.size ()) && A->GetTapeBlocks () == 2);
		chk ("un .tap del Spectrum de verdad: no", CJupiterAce::SpectrumTapToAce (Spec.data (), (unsigned) Spec.size (), Out, sizeof Out) == 0
		     && !CJupiterAce::IsAceTape (Spec.data (), (unsigned) Spec.size ()));
		chk ("un .tap del Ace: no se toca", CJupiterAce::SpectrumTapToAce (Tap.data (), (unsigned) Tap.size (), Out, sizeof Out) == 0);
		A->TapeRewind ();
		chk ("F3: rebobinar", A->GetTapeBlock () == 0 && !A->IsTapePlaying ());
		A->TapePlayStop ();
		chk ("F2: en marcha", A->IsTapePlaying ());
		A->TapePlayStop ();
		chk ("F2: parada", !A->IsTapePlaying ());
		A->EjectTape ();

		static const u8 Save[] = {0xFD, 0xE5, 0xE5, 0xFD, 0xE1, 0x21, 0x92, 0x18};
		static const u8 Load[] = {0xF3, 0xFD, 0xE5, 0xE5, 0xFD, 0xE1, 0x21, 0x92, 0x18};
		// LD SP,4000; LD HL,3C10; LD DE,25; LD C,0; SCF; CALL 18A7; LD (3C00),A... (el acarreo: RLA en 3C02)
		Program ({0x31, 0x00, 0x40,
			  0x21, 0x10, 0x3C, 0x11, 0x19, 0x00, 0x0E, 0x00, 0x37, 0xCD, 0xA7, 0x18,	// la cabecera
			  0x3E, 0x00, 0x17, 0x32, 0x02, 0x3C,					// el acarreo, a 3C02
			  0x21, 0x40, 0x3C, 0x11, 0x04, 0x00, 0x0E, 0xFF, 0x37, 0xCD, 0xA7, 0x18,	// los datos
			  0x3E, 0x00, 0x17, 0x32, 0x03, 0x3C,
			  0x76});
		memcpy (ROM + 0x1820, Save, sizeof Save);
		memcpy (ROM + 0x18A7, Load, sizeof Load);
		ROM[0x18A7 + sizeof Load] = 0x76;	// (sin la trampa, se pararía aquí)
		A->SetROM (ROM);
		chk ("la cinta se pone: dos bloques", A->InsertTape (Tap.data (), (unsigned) Tap.size ()) && A->GetTapeBlocks () == 2);
		for (int i = 0; i < 40 && !A->GetCPU ()->isHalted (); i++) Step ();
		chk ("LOAD al instante: la cabecera y los datos, bien",
		     A->ReadMemory (0x3C02) == 1 && A->ReadMemory (0x3C03) == 1 && A->ReadMemory (0x3C11) == 'd'
		     && A->ReadMemory (0x3C40) == 0x11 && A->ReadMemory (0x3C43) == 0x44 && A->GetTapeBlock () == 2
		     && A->GetCPU ()->getRegPC () == 0x28);	// (tras el HALT)
		// otra vez, con la cinta al final: sin trampa (la ROM espera)
		A->SetROM (ROM);
		for (int i = 0; i < 40 && !A->GetCPU ()->isHalted (); i++) Step ();
		chk ("sin bloques que leer, sigue la ROM", A->GetCPU ()->getRegPC () == 0x18A7 + sizeof Load + 1);
		A->EjectTape ();
	}

	// con la ROM de verdad
	const char *pROM = getenv ("JUPITERACE_ROM");
	FILE *f = pROM != 0 ? fopen (pROM, "rb") : 0;
	if (f == 0)
	{
		printf ("(sin la ROM del Jupiter Ace: JUPITERACE_ROM=fichero para probar el arranque)\n");
	}
	else
	{
		size_t n = fread (ROM, 1, sizeof ROM, f);
		fclose (f);
		A->SetROM (ROM);
		arun (100);
		chk ("arranca: la pila en 3FFE (3K), IM 1 y las interrupciones puestas",
		     n == ACE_ROM_SIZE && A->GetCPU ()->getRegSP () == 0x3FFE && A->GetCPU ()->getIM () == Z80::IntMode::IM1
		     && A->GetCPU ()->isIFF1 ());
		unsigned nFrames0 = A->ReadMemory (0x3C2B) | (A->ReadMemory (0x3C2C) << 8);
		arun (50);
		unsigned nFrames1 = A->ReadMemory (0x3C2B) | (A->ReadMemory (0x3C2C) << 8);
		chk ("FRAMES (3C2B) cuenta uno por cuadro", nFrames1 - nFrames0 == 50);
		// 2 2 + . y ENTER (las teclas, donde están en el Spectrum: + es
		// SYMBOL SHIFT + K y . es SYMBOL SHIFT + M)
		auto Key = [&] (std::initializer_list<int> K)
		{
			u8 m[8] = {0};
			for (int k : K) m[k >> 3] |= 1 << (k & 7);
			kb.SetGPIOMatrix (m);
			arun (5);
			u8 z[8] = {0};
			kb.SetGPIOMatrix (z);
			arun (5);
		};
		Key ({K(3,1)}); Key ({K(7,0)}); Key ({K(3,1)}); Key ({K(7,0)});
		Key ({K(7,1), K(6,2)}); Key ({K(7,0)}); Key ({K(7,1), K(7,2)}); Key ({ENTER});
		arun (10);
		printf ("%s", Screen ().c_str ());
		chk ("2 2 + . da 4 y OK", Row (0).find ("2 2 + . 4  OK") == 0);
		// la cuenta: a 50 Hz justos se piden 3244800 Hz
		chk ("el reloj: 50 Hz justos (o 3,25 MHz con SetExactSpeed)", A->GetClockFreq () == 3244800);
		A->SetExactSpeed (TRUE);
		chk ("... 3,25 MHz", A->GetClockFreq () == 3250000);
		A->SetExactSpeed (FALSE);
		// la ROM mira cuánta RAM hay: con 16K, la pila en 7FFE; con 48K, en FFFE
		A->SetRAMExpansion (16);
		arun (100);
		u16 nSP16 = A->GetCPU ()->getRegSP ();
		A->SetRAMExpansion (48);
		arun (100);
		u16 nSP48 = A->GetCPU ()->getRegSP ();
		A->SetRAMExpansion (0);
		printf ("(pila con 16K: %04X; con 48K: %04X)\n", nSP16, nSP48);
		chk ("la ROM ve la ampliación de 16K y la de 48K", nSP16 == 0x7FFE && nSP48 == 0xFFFE);

		// los nombres del depurador: las palabras del diccionario (la ROM y
		// las nuevas), con su versión, que cambia al definir una
		{
			A->SetROM (ROM);
			arun (60);
			static char Lab[16384];
			char JSON[128];
			A->DebugJSON (JSON, sizeof JSON);
			std::string J0 = JSON;
			A->DebugLabels (Lab, sizeof Lab);
			std::string L0 = Lab;
			chk ("depurador: las palabras de la ROM (LOAD en 198A, QUIT y su código en 009B)",
			     L0.find ("\"6538\":\"LOAD\"") != std::string::npos && L0.find ("\"155\":\"QUIT\"") != std::string::npos
			     && L0.find ("\".\\\"\"") != std::string::npos);
			Type (": hola 1 . ;\n");
			arun (10);
			A->DebugJSON (JSON, sizeof JSON);
			A->DebugLabels (Lab, sizeof Lab);
			chk ("depurador: una palabra nueva sale (en mayúsculas, como la guarda), y la versión cambia",
			     std::string (Lab).find ("\"HOLA\"") != std::string::npos && J0 != JSON);
		}

		// la cinta: SAVE a la SD al momento (la trampa en 1820)
		A->SetFiles (&Files);
		A->SetROM (ROM);
		arun (60);
		Type (": hi 4242 . ;\n");
		Type ("save prueba\n");
		arun (20);
		chk ("SAVE: a prueba.tap, un .tap del Ace", Files.nSaves == 1 && Files.Name == "prueba.tap"
		     && CJupiterAce::IsAceTap (Files.Data.data (), (unsigned) Files.Data.size ()));
		chk ("SAVE: la cabecera de diccionario y sus datos",
		     Files.Data.size () > 30 && Files.Data[2] == 0x00 && memcmp (&Files.Data[3], "prueba    ", 10) == 0);
		std::vector<u8> Tap = Files.Data;

		// LOAD sin cinta: la busca en la SD (prueba.tap)
		A->SetROM (ROM);
		arun (60);
		Type ("load prueba\n");
		arun (20);
		Type ("hi\n");
		arun (10);
		printf ("%s", Screen ().c_str ());
		chk ("LOAD sin cinta: la busca en la SD y hi da 4242", Screen ().find ("hi 4242") != std::string::npos);

		// LOAD con la cinta puesta, al instante
		A->SetROM (ROM);
		arun (60);
		Files.Name = "";
		chk ("la cinta: se pone (dos bloques)", A->InsertTape (Tap.data (), (unsigned) Tap.size ()) && A->GetTapeBlocks () == 2);
		Type ("load prueba\n");
		arun (20);
		Type ("hi\n");
		arun (10);
		chk ("LOAD de la cinta, al instante", Screen ().find ("hi 4242") != std::string::npos && A->GetTapeBlock () == 2);

		// lo mismo, con la cinta en el formato del Spectrum (con la ROM)
		{
			std::vector<u8> SpecTap = SpecFormat (Tap);
			A->SetROM (ROM);
			arun (60);
			chk ("la cinta con el formato del Spectrum: se pone", A->InsertTape (SpecTap.data (), (unsigned) SpecTap.size ()) && A->GetTapeBlocks () == 2);
			Type ("load prueba\n");
			arun (20);
			Type ("hi\n");
			arun (10);
			chk ("LOAD de la cinta con el formato del Spectrum", Screen ().find ("hi 4242") != std::string::npos && A->GetTapeBlock () == 2);
		}

		// los tiempos de la cinta: los de la ROM al grabar (SAVE de verdad)
		A->SetROM (ROM);
		A->SetSaveTrap (FALSE);
		arun (60);
		Type (": hi 4242 . ;\n");
		Type ("save prueba");
		{
			u8 m[8] = {0}; m[6] = 1; kb.SetGPIOMatrix (m);	// ENTER
			arun (4);
			u8 z[8] = {0}; kb.SetGPIOMatrix (z);
			std::vector<int> v = MicEdges (ACE_CLOCK * 8);		// (la cabecera: unos 5 s)
			// el tono de la cabecera, su sincronía y su primer bit (tipo 00: 0)
			// (cada 256, uno de 2010: el contador del tono pasa de byte)
			size_t i = 0;
			while (i < v.size () && v[i] != 2011) i++;
			int nPilot = 0;
			while (i < v.size () && (v[i] == 2011 || v[i] == 2010)) { i++; nPilot++; }
			printf ("(SAVE de verdad: %zu flancos; guía %d; luego %d %d %d %d)\n", v.size (), nPilot,
				i < v.size () ? v[i] : 0, i + 1 < v.size () ? v[i + 1] : 0, i + 2 < v.size () ? v[i + 2] : 0, i + 3 < v.size () ? v[i + 3] : 0);
			chk ("SAVE de verdad: tono de 2011 T, sincronía 601 y 791, el 0 de 801",
			     nPilot > 8000 && i + 3 < v.size () && v[i] == 601 && v[i + 1] == 791 && abs (v[i + 2] - 801) <= 2);
		}
		A->SetSaveTrap (TRUE);

		// el SAVE de verdad, escuchado y guardado (zx81save=real): lo mismo
		// que con la trampa
		A->SetROM (ROM);
		A->SetSaveTrap (FALSE, TRUE);
		Files.Name = "";
		Files.nSaves = 0;
		arun (60);
		Type (": hi 4242 . ;\n");
		Type ("save prueba\n");
		arun (50 * 12);
		chk ("SAVE de verdad, guardado: el mismo prueba.tap", Files.nSaves == 1 && Files.Name == "prueba.tap" && Files.Data == Tap);
		A->SetSaveTrap (TRUE);

		// carga real: por la entrada de la cinta, con esos tiempos
		A->SetROM (ROM);
		A->SetRealLoad (TRUE);
		arun (60);
		A->InsertTape (Tap.data (), (unsigned) Tap.size ());
		Type ("load prueba\n");
		int nFrames = 0;
		while (A->GetTapeBlock () < 2 && nFrames < 50 * 30) { arun (10); nFrames += 10; }
		arun (20);
		Type ("hi\n");
		arun (10);
		printf ("%s", Screen ().c_str ());
		printf ("(carga real: %d cuadros)\n", nFrames);
		chk ("carga real: LOAD lee la cinta y hi da 4242", Screen ().find ("hi 4242") != std::string::npos && nFrames < 50 * 20);
		A->SetRealLoad (FALSE);
		A->SetFiles (0);
	}

	printf (fails ? "\n%d FALLOS\n" : "\nTodo bien\n", fails);
	return fails ? 1 : 0;
}
