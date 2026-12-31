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
//  - los disquetes: .MGT, .SAD y .DSK de ida y vuelta; el controlador, orden
//    a orden y con sus tiempos; formatear; y arrancar uno con la ROM de verdad
//  - el SID (reSID), el Blue Alpha Sampler y el botón BREAK
//  - el Atom Lite: el disco, su reloj, el snapshot y su ROM (roms/samatom.rom)
//  - el SAA1099: tonos, ruido, envolventes, el registro 28 y por los puertos
//    (se comparó aparte con SAASound a 64x-4096x y con sus discos de prueba)
//  Con la de verdad (roms/samcoupe.rom): el arranque, con los instantes que se
//  compararon con el modelo de SimCoupe (1500 cuadros, 1277244 accesos a los
//  puertos, idénticos), y PRINT 2+2.
//
//   g++ $FLAGS -o samcoupe_test samcoupe_test.cpp $CORE $S/samcoupe.cpp $S/atomlite.cpp $S/samsid.cpp ../../third_party/resid/*.cc $S/wd1772.cpp $S/rawfloppy.cpp roms_host.S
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

// ---------------------------------------------------------------------------
// Los disquetes. El programa que mira el controlador es este: cada mirada, 40
// t-states

static u64 s_nTime = 6000000;
static CWD1772 *W;
static u8 Cmd (u8 nCommand, u8 *pRead = 0, const u8 *pWrite = 0, unsigned nMax = 0, unsigned *pDone = 0)
{
	W->Write (0, nCommand, s_nTime);
	unsigned n = 0;
	u8 s;
	u64 nEnd = s_nTime + 30000000ULL;
	while (((s = W->Read (0, s_nTime)) & 1) && s_nTime < nEnd)
	{
		if ((nCommand & 0x80) && (s & 2))
		{
			if (pWrite != 0)
			{
				W->Write (3, n < nMax ? pWrite[n] : 0x4E, s_nTime);
				n++;
			}
			else if (pRead != 0)
			{
				u8 b = W->Read (3, s_nTime);
				if (n < nMax) pRead[n] = b;
				n++;
			}
		}
		s_nTime += 40;
	}
	if (pRead != 0 && (nCommand & 0x80) && (s & 2))	// (el último, con la orden ya acabada)
	{
		u8 b = W->Read (3, s_nTime);
		if (n < nMax) pRead[n] = b;
		n++;
	}
	if (pDone != 0) *pDone = n;
	return s;
}
static double Ms (u64 nFrom)		{ return (s_nTime - nFrom) / 6000.0; }

static u8 Image[819200], Saved[2000000], SAD[819222];

static void TestDisks (void)
{
	for (unsigned i = 0; i < sizeof Image; i++) Image[i] = i * 7 + i / 512 * 13;
	CRawFloppy Disk;
	const char *pExt;
	chk ("un .MGT, de ida y vuelta", Disk.Load (Image, sizeof Image) == 0 && !Disk.IsModified ()
	     && Disk.Save (Saved, sizeof Saved, &pExt) == sizeof Image && *pExt == 0 && memcmp (Saved, Image, sizeof Image) == 0);
	memcpy (SAD, "Aley's disk backup\x02\x50\x0A\x08", 22);
	for (unsigned t = 0; t < 160; t++) memcpy (SAD + 22 + (t % 2 * 80 + t / 2) * 5120, Image + t * 5120, 5120);
	chk ("un .SAD, de ida y vuelta", Disk.Load (SAD, sizeof SAD) == 0 && Disk.Save (Saved, sizeof Saved, &pExt) == sizeof SAD
	     && memcmp (Saved, SAD, sizeof SAD) == 0);
	chk ("ni un fichero cualquiera ni uno cortado", Disk.Load (Image, 1000) != 0 && Disk.Load (SAD, 5000) != 0 && Disk.Load (Image, 0) != 0);

	Disk.Load (Image, sizeof Image);
	CWD1772 FDC (6000000);
	W = &FDC;
	W->SetDisk (&Disk, s_nTime);
	u64 t = s_nTime;
	u8 s = Cmd (0x00);			// RESTORE con arranque del motor
	chk ("RESTORE: seis vueltas de motor, y en la pista 0", (s & 0xFD) == 0xA4 && Ms (t) > 1000 && Ms (t) < 1210);
	W->Write (3, 20, s_nTime);
	t = s_nTime;
	s = Cmd (0x1B);				// SEEK 20 a 3 ms
	chk ("SEEK: 20 pasos de 3 ms", (s & 0xFD) == 0xA0 && Ms (t) > 59.9 && Ms (t) < 60.2 && W->Read (1, s_nTime) == 20 && W->GetHeadCylinder () == 20);
	chk ("y la comprueba, bien o mal", (Cmd (0x1F) & 0x18) == 0 && (W->Write (1, 33, s_nTime), W->Write (3, 33, s_nTime), Cmd (0x1F) & 0x18) == 0x10);
	W->Write (1, 20, s_nTime);

	u8 B[8192];
	unsigned n;
	W->Write (2, 7, s_nTime);
	W->SetSide (1, s_nTime);
	s = Cmd (0x80, B, 0, sizeof B, &n);
	chk ("leer un sector", (s & 0x7D) == 0 && n == 512 && memcmp (B, Image + (20 * 2 + 1) * 5120 + 6 * 512, 512) == 0);
	W->Write (2, 8, s_nTime);
	t = s_nTime;
	s = Cmd (0x90, B, 0, sizeof B, &n);
	chk ("varios seguidos: del 8 al 10, y «no está»", (s & 0x7D) == 0x10 && n == 1536
	     && memcmp (B, Image + (20 * 2 + 1) * 5120 + 7 * 512, 1536) == 0 && W->Read (2, s_nTime) == 11 && Ms (t) > 800 && Ms (t) < 1300);
	W->Write (2, 5, s_nTime);
	s = Cmd (0x80);				// nadie recoge los datos
	chk ("sin recoger los datos: dato perdido", (s & 0x04) != 0);
	s = Cmd (0xC0, B, 0, sizeof B, &n);
	chk ("leer una cabecera: 6 bytes, y la pista al registro del sector", (s & 0x7D) == 0 && n == 6 && B[0] == 20 && B[1] == 1 && B[3] == 2
	     && W->Read (2, s_nTime) == 20);
	s = Cmd (0xE0, B, 0, sizeof B, &n);
	chk ("leer la pista entera: 6250 bytes", (s & 0x7D) == 0 && n == 6250);

	u8 Data[512];
	for (unsigned i = 0; i < 512; i++) Data[i] = 255 - i;
	W->Write (2, 3, s_nTime);
	s = Cmd (0xA0, 0, Data, 512, &n);
	W->Write (2, 3, s_nTime);
	bool bWrite = (s & 0x7D) == 0 && n == 512 && Disk.IsModified ();
	s = Cmd (0x80, B, 0, sizeof B, &n);
	bWrite = bWrite && (s & 0x7D) == 0 && memcmp (B, Data, 512) == 0;
	memcpy (Image + (20 * 2 + 1) * 5120 + 2 * 512, Data, 512);
	chk ("grabar un sector: solo cambia ese", bWrite && Disk.Save (Saved, sizeof Saved, &pExt) == sizeof Image && memcmp (Saved, Image, sizeof Image) == 0);
	W->Write (2, 3, s_nTime);
	s = Cmd (0xA1, 0, Data, 512, &n);	// con la marca de borrado
	s = Cmd (0x80, B, 0, sizeof B, &n);
	chk ("con marca de borrado: el bit 5; y ya no cabe en un .MGT", (s & 0x7D) == 0x20
	     && Disk.Save (Saved, sizeof Saved, &pExt) != 0 && strcmp (pExt, ".dsk") == 0);
	unsigned nDSK = Disk.Save (Saved, sizeof Saved, &pExt);
	CRawFloppy Copy;
	static u8 Again[2000000];
	chk ("el .DSK, de ida y vuelta", Copy.Load (Saved, nDSK) == 0 && Copy.Save (Again, sizeof Again, &pExt) == nDSK && *pExt == 0
	     && memcmp (Saved, Again, nDSK) == 0);

	// formatear la pista: 5 sectores de 1024, en el orden 1 3 5 2 4
	static u8 F[6400];
	unsigned f = 0;
	auto Put = [&] (u8 b, unsigned nCount) { while (nCount-- > 0) F[f++] = b; };
	Put (0x4E, 60);
	for (u8 nSector : {1, 3, 5, 2, 4})
	{
		Put (0x00, 12); Put (0xF5, 3); Put (0xFE, 1); Put (20, 1); Put (1, 1); Put (nSector, 1); Put (3, 1); Put (0xF7, 1);
		Put (0x4E, 22); Put (0x00, 12); Put (0xF5, 3); Put (0xFB, 1); Put (nSector * 16, 1024); Put (0xF7, 1); Put (0x4E, 40);
	}
	t = s_nTime;
	s = Cmd (0xF8, 0, F, f, &n);
	double nFormat = Ms (t);
	W->Write (2, 4, s_nTime);
	u8 s2 = Cmd (0x80, B, 0, sizeof B, &n);
	chk ("formatear una pista a otra medida, y leerla", (s & 0x7D) == 0 && nFormat >= 200 && nFormat < 401 && (s2 & 0x7D) == 0 && n == 1024 && B[0] == 64 && B[1023] == 64);
	s = Cmd (0xF8);
	chk ("formatear sin mandar nada: dato perdido, sin tocar la pista", (s & 0x05) == 0x04 && (W->Write (2, 4, s_nTime), Cmd (0x80, B, 0, sizeof B, &n) & 0x7D) == 0);

	bool bOn = W->IsMotorOn ();
	s_nTime += 6000000 * 3 / 2;
	W->Sync (s_nTime);
	bOn = bOn && W->IsMotorOn ();
	s_nTime += 6000000 * 7 / 10;
	W->Sync (s_nTime);
	chk ("el motor se para a las diez vueltas", bOn && !W->IsMotorOn ());
	Cmd (0xD0);
	chk ("D0 lo enciende (así mira SAMDOS si hay disco)", W->IsMotorOn ());
	W->SetDisk (0, s_nTime);
	W->Write (2, 1, s_nTime);
	chk ("sin disquete, la lectura no acaba; D0 la deja", (Cmd (0x80) & 1) && !(Cmd (0xD0) & 1));

	// un disco nuestro que arranca: el borde en rojo y un texto en la RAM
	static u8 Boot[819200];
	memset (Boot, 0, sizeof Boot);
	static const u8 Code[] = {0xF3, 0x3E, 0x02, 0xD3, 0xFE, 0x21, 0x34, 0x12, 0x22, 0x00, 0x82, 0x18, 0xFE};	// DI; LD A,2; OUT (FE),A; ...
	u8 *pSector = Boot + 4 * 2 * 5120;
	memcpy (pSector + 9, Code, sizeof Code);
	memcpy (pSector + 0x100, "BOOT", 4);
	S->SetROM (ROM);
	bool bBoot = S->InsertDisk (0, Boot, sizeof Boot) == 0;
	S->BootDisk ();
	for (unsigned i = 0; i < 600 && S->ReadMemory (0x8200) != 0x34; i++) run (1);
	chk ("BootDisk: la ROM lo carga y salta a él", bBoot && S->ReadMemory (0x8200) == 0x34 && S->ReadMemory (0x8201) == 0x12);
	// un disco sin DOS: «No DOS», o con MasterDOS si se le da
	static u8 DOS[0x8000];
	FILE *f2 = fopen ("../../roms/masterdos.bin", "rb");
	unsigned nDOS = f2 != 0 ? fread (DOS, 1, sizeof DOS, f2) : 0;
	if (f2 != 0) fclose (f2);
	auto BootBlank = [&] (void)
	{
		S->InsertBlankDisk (0);
		S->BootDisk ();
		run (600);
		return S->GetPage (0)[0x5BC2 - 0x4000];		// DOSFLG: la página del DOS, o 0
	};
	S->SetROM (ROM);
	u8 nWithout = BootBlank ();
	S->SetBootDOS (DOS, nDOS, "masterdos");
	S->SetROM (ROM);
	u8 nWith = BootBlank ();
	u32 nUsed = 0;
	unsigned nSaved = S->GetDisk (0)->Save (Saved, sizeof Saved, &pExt);
	for (unsigned i = 0; i < nSaved; i++) nUsed += Saved[i] != 0;
	chk ("un disco sin DOS: MasterDOS, sin tocar el disco", nDOS == 15750 && nWithout == 0 && nWith != 0 && nSaved == 819200 && nUsed == 0);
	S->SetBootDOS (0, 0, "");

	// los .sbt, programas sueltos: el que arranca solo (BOOT en su sitio, tras
	// los 9 bytes de la cabecera) y uno grande, que da la vuelta al disco
	static u8 Program[1560 * 510];
	memset (Program, 0, sizeof Program);
	memcpy (Program, Code, sizeof Code);
	memcpy (Program + 0x100 - 9, "BOOT", 4);
	bBoot = S->InsertDisk (0, Program, 3000, TRUE) == 0;
	S->WriteMemory (0x8200, 0);
	S->BootDisk ();
	for (unsigned i = 0; i < 600 && S->ReadMemory (0x8200) != 0x34; i++) run (1);
	chk (".sbt: la ROM lo arranca, sin DOS", bBoot && S->ReadMemory (0x8200) == 0x34);
	W = new CWD1772 (6000000);
	W->SetDisk (S->GetDisk (0), s_nTime);
	Cmd (0x08);
	W->Write (2, 1, s_nTime);
	s = Cmd (0xA0, 0, Program, 512);
	chk (".sbt: protegido contra escritura", (s & 0x40) && !S->GetDisk (0)->IsModified ());
	delete W;
	for (unsigned i = 0; i < sizeof Program; i++) Program[i] = i * 7 + (i >> 9);
	const unsigned nBig = sizeof Program - 9;
	bool bBig = S->InsertDisk (0, Program, nBig, TRUE) == 0
		    && S->GetDisk (0)->Save (Saved, sizeof Saved, &pExt) == 819200;
	unsigned nTrack = Saved[13], nSector = Saved[14], nRead = 0, nBad = 0;
	while (bBig && nTrack != 0 && nRead <= sizeof Program)
	{
		const u8 *q = Saved + (((nTrack & 0x7F) * 2 + (nTrack >> 7)) * 10 + nSector - 1) * 512;
		for (unsigned i = 0; i < 510; i++, nRead++)
		{
			nBad += nRead >= 9 && nRead < sizeof Program && q[i] != Program[nRead - 9];
		}
		nTrack = q[510];
		nSector = q[511];
	}
	chk (".sbt: uno de 777K, entero por las dos caras", bBig && nRead == sizeof Program && nBad == 0);
	chk (".sbt: uno que no cabe, no", S->InsertDisk (1, Program, sizeof Program, TRUE) != 0 && S->InsertDisk (1, Program, 0, TRUE) != 0);
	// sin BOOT no arranca de la ROM: lo carga y lo ejecuta MasterDOS (AUTO...)
	memset (Program, 0, 3000);
	memcpy (Program, Code, sizeof Code);
	S->SetBootDOS (DOS, nDOS, "masterdos");
	S->SetROM (ROM);
	S->InsertDisk (0, Program, 3000, TRUE);
	S->BootDisk ();
	run (900);
	chk (".sbt sin BOOT: con MasterDOS", S->GetPage (1)[0x200] == 0x34 && S->GetPage (1)[0x201] == 0x12);
	S->SetBootDOS (0, 0, "");

	chk ("InsertBlankDisk: vacío y por grabar", S->InsertBlankDisk (1) && S->HasDisk (1) && S->GetDisk (1)->IsModified ());
	S->EjectDisk (0);
	S->EjectDisk (1);
	chk ("EjectDisk", !S->HasDisk (0) && !S->HasDisk (1) && !S->IsDiskSpinning ());
}

// ---------------------------------------------------------------------------
// El SAA1099

static void SAA (CSAA1099 &rChip, u8 nReg, u8 nValue, int t = 0)
{
	rChip.WriteAddress (nReg, t);
	rChip.WriteData (nValue, t);
}

static void TestSAA (void)
{
	static CSAA1099 C;
	int l, r;
	// 440 Hz: octava 3, tono 227 -> medio periodo de 284 x 32 = 9088 ciclos
	SAA (C, 28, 2); SAA (C, 8, 227); SAA (C, 16, 3); SAA (C, 0, 0x8F); SAA (C, 20, 1); SAA (C, 28, 1);
	int nEdges = 0, nFirst = -1, nLast = 0, nMaxL = 0, nMaxR = 0, nPrev = 1;
	for (int t = 3; t <= 119808; t += 3)		// (de 4 en 4 ciclos)
	{
		C.Sample (t, &l, &r);
		nMaxL = l > nMaxL ? l : nMaxL;
		nMaxR = r > nMaxR ? r : nMaxR;
		int nLevel = l > 0;
		if (nLevel != nPrev)
		{
			nEdges++;
			nFirst = nFirst < 0 ? t : nFirst;
			nLast = t;
			nPrev = nLevel;
		}
	}
	chk ("SAA: un tono de 440 Hz, exacto; el volumen de cada lado", nEdges == 17 && (nLast - nFirst) * 4 / 3 == 16 * 9088 && nMaxL == 480 * 11 && nMaxR == 256 * 11);

	C.Reset ();
	SAA (C, 28, 2); SAA (C, 8, 0); SAA (C, 16, 0); SAA (C, 0, 0xFF); SAA (C, 20, 1); SAA (C, 28, 1);
	int nHalf0 = 511 * 256 * 3 / 4, nHalf5 = (511 - 100) * 8 * 3 / 4;
	SAA (C, 16, 5, 100);			// octava y luego tono: el tono, un cambio después
	SAA (C, 8, 100, 110);
	C.Sample (nHalf0 - 1, &l, &r);
	bool bLate = l == 480 * 11;		// (sigue el primer medio periodo)
	C.Sample (nHalf0 + 2, &l, &r);
	C.Sample (nHalf0 + 10, &l, &r);
	bLate = bLate && l == 0;
	C.Sample (nHalf0 + nHalf5 + 10, &l, &r);
	C.Sample (nHalf0 + nHalf5 + 20, &l, &r);
	chk ("SAA: lo escrito espera al siguiente cambio del tono", bLate && l == 480 * 11);

	C.Reset ();
	SAA (C, 0, 0xFF); SAA (C, 21, 1); SAA (C, 28, 1);
	int nOn = 0, nCount = 0;
	for (int t = 192; t <= 119808; t += 192, nCount++)	// (un paso del ruido: 256 ciclos)
	{
		C.Sample (t, &l, &r);
		nOn += l > 0;
	}
	chk ("SAA: ruido, la mitad del tiempo más o menos", nOn > nCount * 4 / 10 && nOn < nCount * 6 / 10);

	// envolvente con reloj externo (elegir el registro 24): 16 escalones
	C.Reset ();
	SAA (C, 2, 0xFF); SAA (C, 28, 1); SAA (C, 24, 0x80 | 0x20 | 3 << 1);
	int Levels[17];
	for (int i = 0; i < 17; i++)
	{
		C.Sample (100 + i * 100, &l, &r);
		C.Sample (110 + i * 100, &l, &r);
		Levels[i] = l;
		C.WriteAddress (24, 110 + i * 100);
	}
	bool bDown = Levels[0] == 53 * 8 * 11 && Levels[15] == 0 && Levels[16] == Levels[0];
	for (int i = 1; i < 16; i++) bDown = bDown && Levels[i] < Levels[i - 1];
	chk ("SAA: la envolvente que baja, 16 escalones y vuelta a empezar", bDown);
	SAA (C, 28, 3, 3000);
	C.Sample (3010, &l, &r);
	C.Sample (3020, &l, &r);
	chk ("SAA: el registro 28 lo para", l == 0 && r == 0);

	// por los puertos del SAM, con la máquina parada en una HALT
	S->SetROM (ROM);
	run (150);
	S->GetAudio ()->ClearBuffer ();
	auto Reg = [] (u8 nReg, u8 nValue) { Out (0x1FF, nReg); Out (0xFF, nValue); };
	Reg (8, 227); Reg (16, 3); Reg (0, 0x0F); Reg (20, 1); Reg (28, 1);
	run (5);
	S->RunFrame ();
	const s16 *pBuffer = S->GetAudio ()->GetBuffer ();
	int nPeakL = 0, nPeakR = 0;
	for (unsigned i = 0; i < S->GetAudio ()->GetFrameCount (); i++)
	{
		nPeakL = pBuffer[2 * i] > nPeakL ? pBuffer[2 * i] : nPeakL;
		nPeakR = pBuffer[2 * i + 1] > nPeakR ? pBuffer[2 * i + 1] : nPeakR;
	}
	S->GetAudio ()->ClearBuffer ();
	S->Reset ();
	S->RunFrame ();
	bool bQuiet = true;
	for (unsigned i = 0; i < 2 * S->GetAudio ()->GetFrameCount (); i++) bQuiet = bQuiet && pBuffer[i] == 0;
	S->GetAudio ()->ClearBuffer ();
	chk ("SAA: por los puertos 1FF y FF, a la izquierda; el reset lo calla", nPeakL > 1500 && nPeakL < 6000 && nPeakR < 50 && bQuiet);
}

// ---------------------------------------------------------------------------
// El ratón, los dos joysticks y el MIDI

static u8 Mouse[9];
static void ReadMouse (int nCount = 9, bool bFromStart = true)
{
	if (bFromStart) S->SetTstates (S->GetTstates () + 400);	// (más de 38 us sin leer)
	for (int i = 0; i < nCount; i++) Mouse[i] = S->inPort (0xFFFE) & 0x1F;
}
static int MouseXY (int i)		// 12 bits con signo
{
	int n = (Mouse[i] & 15) << 8 | (Mouse[i + 1] & 15) << 4 | (Mouse[i + 2] & 15);
	return n >= 0x800 ? n - 0x1000 : n;
}

static bool Joy (u8 nPad, TJoystickMode Mode1, TJoystickMode Mode2, const char *pWant)
{
	Kbd.SetJoystickMode (Mode1);
	Kbd.SetJoystickMode2 (Mode2);
	Kbd.SetPadPlayer (0, 0);
	Kbd.SetPadPlayer (1, 1);
	Kbd.SetGamePadState (nPad, JOY_LEFT | JOY_UP | JOY_FIRE);
	bool bOK = Keys (0, 0, pWant);
	Kbd.SetGamePadState (nPad, 0);
	Kbd.SetJoystickMode (JoystickNone);
	Kbd.SetJoystickMode2 (JoystickNone);
	return bOK;
}

static void TestInput (void)
{
	run (20);			// (que despierte el ASIC)
	S->SetTstates (20000);
	Kbd.MouseUpdate (1, 10, 5, 0);
	ReadMouse ();
	chk ("ratón: sin él, nada", Mouse[2] == 0x1F && Mouse[5] == 0x1F && Mouse[8] == 0x1F);
	Kbd.SetMousePresent (TRUE);
	Kbd.MouseUpdate (0, 0, 0, 0);
	ReadMouse ();			// (lo que se movió antes)
	Kbd.MouseUpdate (1, 10, 5, 0);
	ReadMouse ();
	chk ("ratón: dos de cortesía; el izquierdo, X 10 a la derecha, Y 5 hacia abajo", Mouse[0] == 0x1F && Mouse[1] == 0x1F
	     && (Mouse[2] & 15) == 14 && MouseXY (3) == -5 && MouseXY (6) == 10);
	ReadMouse ();
	chk ("ratón: leído, ya no se mueve; el botón sigue", MouseXY (3) == 0 && MouseXY (6) == 0 && (Mouse[2] & 15) == 14);
	Kbd.MouseUpdate (2, 0, 0, 0);
	ReadMouse ();
	bool bRight = (Mouse[2] & 15) == 11;
	Kbd.MouseUpdate (4, 0, 0, 0);
	ReadMouse ();
	chk ("ratón: el derecho es el 3 y el central, el 2", bRight && (Mouse[2] & 15) == 13);
	Kbd.MouseUpdate (0, -300, 0, 0);
	ReadMouse (5);
	Kbd.MouseUpdate (0, -7, 0, 0);
	ReadMouse ();
	chk ("ratón: a medias no cuenta; como mucho, 127", MouseXY (6) == -127);
	ReadMouse ();
	chk ("ratón: lo de más no se arrastra", MouseXY (6) == 0);
	Kbd.MouseUpdate (0, 3, 0, 0);
	ReadMouse (9);
	Kbd.MouseUpdate (0, 4, 0, 0);
	ReadMouse (8, false);		// seguidas: desde el segundo
	chk ("ratón: otra vuelta seguida empieza en el segundo", Mouse[0] == 0x1F && (Mouse[7] & 15) == 4);
	Kbd.SetMousePresent (FALSE);

	// los mandos: izquierda, arriba y disparo
	chk ("Kempston: el joystick 1 (6, 9 y 0)", Joy (0, JoystickKempston, JoystickNone, "000000001300000000"));
	chk ("dos Kempston: el 1 y el 2", Joy (0, JoystickKempston, JoystickFuller, "000000001300000000")
	     && Joy (1, JoystickKempston, JoystickFuller, "000000190000000000"));
	chk ("el 1 con Sinclair 2 y el otro con Kempston: el 2 y el 1", Joy (0, JoystickSinclair2, JoystickKempston, "000000190000000000")
	     && Joy (1, JoystickSinclair2, JoystickKempston, "000000001300000000"));
	chk ("Kempston y Sinclair 1: el 2 y el 1", Joy (0, JoystickKempston, JoystickSinclair1, "000000190000000000")
	     && Joy (1, JoystickKempston, JoystickSinclair1, "000000001300000000"));

	Kbd.SetJoystickMode (JoystickKempston);
	bool bKeys = Keys (0, HID_KEY_UP, "000000000000000002");
	Kbd.SetCursorMode (CursorJoystickOnly);
	chk ("cursores: teclas; con Alt+F4, el joystick", bKeys && Keys (0, HID_KEY_UP, "000000000200000000"));
	chk ("y entonces AltGr dispara; TAB, el suyo", Keys (HID_MOD_RALT, HID_KEY_UP, "000000000300000000") && !Keys (0, HID_KEY_TAB, "000000000100000000"));
	Kbd.SetJoystickMode (JoystickNone);
	chk ("cursores en joystick, pero sin él: teclas", Keys (0, HID_KEY_UP, "000000000000000002"));
	Kbd.SetCursorMode (CursorBoth);

	// MIDI Out
	S->SetMIDIOut (TRUE);
	S->SetTstates (20000);
	Out (0xFD, 0x90);
	int t0 = S->GetTstates (), tInt = 0, tIntEnd = 0, tFree = 0;
	bool bBusy = S->inPort (0x00F8) & 2;
	Out (0xFD, 0x55);		// (aún sale el otro: se pierde)
	for (int t = t0; t < t0 + 4000; t++)
	{
		S->SetTstates (t);
		bool bInt = S->isActiveINT ();
		if (bInt && tInt == 0) tInt = t;
		if (!bInt && tInt != 0 && tIntEnd == 0) tIntEnd = t;
		if (t % 8 == 0)
		{
			if (!(S->inPort (0x00F8) & 2) && tFree == 0) tFree = t;
		}
	}
	printf ("  MIDI: INT a los %d, de %d; libre a los %d\n", tInt - t0, tIntEnd - tInt, tFree - t0);
	chk ("MIDI: ocupado 320 us, y la INT de 16", bBusy && tInt - t0 > 1750 && tInt - t0 < 1850 && tIntEnd - tInt == 96
	     && tFree - tInt > 180 && tFree - tInt <= 200);
	S->SetTstates (tInt + 10);
	chk ("MIDI: su bit de F9, el 4", (S->inPort (0xFFF9) & 0x1F) == 0x0F);
	S->SetTstates (tInt + 1000);
	Out (0xFD, 0x3C);
	S->SetTstates (SAM_FRAME_TSTATES - 100);	// uno que acaba en el cuadro siguiente
	Out (0xFD, 0x40);
	S->SetTstates (SAM_FRAME_TSTATES);
	run (1);
	u8 Got[8];
	unsigned n = S->ReadMIDI (Got, sizeof Got);
	chk ("MIDI: los bytes, en orden y sin el perdido", n == 3 && Got[0] == 0x90 && Got[1] == 0x3C && Got[2] == 0x40 && S->ReadMIDI (Got, 8) == 0);
	bBusy = S->inPort (0x00F8) & 2;
	run (1);
	chk ("MIDI: el que cruza el cuadro sigue saliendo en el otro, y acaba", bBusy && (S->inPort (0x00F8) & 2) == 0);
	S->SetMIDIOut (FALSE);
	Out (0xFD, 0x90);
	chk ("MIDI: sin salida elegida, ocupado igual, y no guarda nada", (S->inPort (0x00F8) & 2) && S->ReadMIDI (Got, 8) == 0);
	run (2);
}

// ---------------------------------------------------------------------------
// Los snapshots (.ssn)

static u8 Snap[1200000], Snap2[1200000];

static u32 StateHash (CSAMCoupe *p)
{
	u32 h = Hash (p->GetPage (0), p->GetRAMSize () * 1024) ^ Hash (p->GetScreenBuffer (), SCREEN_WIDTH * SCREEN_HEIGHT * sizeof (TPixel));
	Z80Regs *c = p->GetCPU ();
	u16 Regs[] = {c->getRegAF (), c->getRegBC (), c->getRegDE (), c->getRegHL (), c->getRegIX (), c->getRegIY (),
		      c->getRegSP (), c->getRegPC (), c->getRegR (), (u16) p->GetTstates ()};
	return h ^ Hash (Regs, sizeof Regs) * 31;
}

static void PutCRC (u8 *p, unsigned n)		// el del final, como lo dice el formato
{
	u32 c = ~0U;
	for (unsigned i = 0; i < n - 12; i++)
	{
		c ^= p[i];
		for (int b = 0; b < 8; b++) c = c & 1 ? c >> 1 ^ 0xEDB88320 : c >> 1;
	}
	c = ~c;
	for (int i = 0; i < 4; i++) p[n - 4 + i] = c >> 8 * i;
}

// El Atom Lite, con un disco nuestro en memoria
class CTestDisk : public CBlockDevice
{
public:
	CTestDisk (void) : m_nReads (0) { memset (m_Data, 0, sizeof m_Data); }
	u32 GetSectors (void) const override	{ return sizeof m_Data / 512; }
	boolean ReadSector (u32 n, u8 *p) override		{ m_nReads++; m_nLast = n; memcpy (p, m_Data + n * 512, 512); return TRUE; }
	boolean WriteSector (u32 n, const u8 *p) override	{ memcpy (m_Data + n * 512, p, 512); return TRUE; }
	u8 m_Data[4096 * 512];
	unsigned m_nReads, m_nLast;
};

static void TestAtomLite (void)
{
	static CTestDisk Disk;
	for (unsigned i = 0; i < sizeof Disk.m_Data; i++) Disk.m_Data[i] = i * 3 + (i >> 9);
	auto Set = [] (u8 r, u8 v) { Out (0xF5, r); Out (0xF7, v); };
	auto Get = [] (u8 r) { Out (0xF5, r); return S->inPort (0xF6); };

	chk ("Atom Lite: sin tarjeta, en F0-F7 está la segunda disquetera", !S->HasAtomLite () && S->inPort (0xF6) != 0xFF);
	S->GetAtomLite ()->SetDisk (&Disk);
	S->GetAtomLite ()->SetHostTime (1798396080);		// domingo 27/12/2026, 18:28:00
	chk ("y con ella, él", S->HasAtomLite () && S->inPort (0xF0) == 0xFF && Get (0x17) == 0x50 && Get (0x0E) == 0x50);

	Set (0x11, 1); Set (0x17, 0xEF);			// 8 bits
	Set (0x17, 0xEC);
	Out (0xF5, 0x10);
	u8 ID[512];
	for (u8 &b : ID) b = S->inPort (0xF6);
	chk ("Atom Lite: IDENTIFY, con la geometría de SimCoupe (64/2/32)", ID[2] == 64 && ID[6] == 2 && ID[12] == 32
	     && (ID[120] | ID[121] << 8) == 4096 && Get (0x17) == 0x50);

	// el cilindro 5, cabeza 1, sector 7: el 358; y el siguiente, seguido
	Set (0x12, 2); Set (0x13, 7); Set (0x14, 5); Set (0x15, 0); Set (0x16, 0xA1); Set (0x17, 0x20);
	Out (0xF5, 0x10);
	bool bOK = true;
	for (unsigned i = 0; i < 1024; i++) bOK = bOK && S->inPort (i & 1 ? 0xF6 : 0xF7) == Disk.m_Data[358 * 512 + i];
	chk ("Atom Lite: leer dos sectores por CHS", bOK && Get (0x17) == 0x50);
	Set (0x12, 1); Set (0x13, 0x34); Set (0x14, 2); Set (0x15, 0); Set (0x16, 0xE0); Set (0x17, 0x30);
	Out (0xF5, 0x10);
	bool bBusy = S->CanSaveState () != 0;
	for (unsigned i = 0; i < 512; i++) Out (0xF7, i ^ 0x5A);
	bOK = true;
	for (unsigned i = 0; i < 512; i++) bOK = bOK && Disk.m_Data[0x234 * 512 + i] == (u8) (i ^ 0x5A);
	chk ("Atom Lite: escribir uno por LBA; a medias no se graba un snapshot", bOK && bBusy && S->CanSaveState () == 0);
	Set (0x16, 0xB0);
	bOK = Get (0x17) == 0;
	Set (0x0E, 4); Set (0x0E, 0);
	chk ("Atom Lite: el esclavo no está; el reset del puerto de control", bOK && Get (0x17) == 0x50 && Get (0x11) == 1);

	auto Clock = [] (u8 r) { Out (0xF5, 0x1D); Out (0xF6, r); return S->inPort (0xF7); };
	chk ("Atom Lite: el reloj, en BCD (y el domingo es el 1)", Clock (0) == 0x00 && Clock (2) == 0x28 && Clock (4) == 0x18 && Clock (6) == 1
	     && Clock (7) == 0x27 && Clock (8) == 0x12 && Clock (9) == 0x26 && Clock (0x0D) == 0x80);
	Clock (0x40); Out (0xF7, 0x99);
	bOK = Clock (0x40) == 0x99;
	Clock (0x0A); Out (0xF7, 0x30);
	chk ("Atom Lite: su memoria, y en el otro banco, el modelo y el siglo", bOK && Clock (0x40) == 0x78 && Clock (0x48) == 0x20);

	unsigned c, h, s;
	CAtomLite::Geometry (131072, &c, &h, &s);
	bOK = c == 512 && h == 8 && s == 32;
	CAtomLite::Geometry (16 * 63 * 1000, &c, &h, &s);
	chk ("Atom Lite: la geometría, como SimCoupe", bOK && c == 1000 && h == 16 && s == 63);
	bOK = CAtomLite::GetKind (&Disk) == CAtomLite::KindNone;
	memcpy (Disk.m_Data + 0x100, "BOOT", 4);
	bOK = bOK && CAtomLite::GetKind (&Disk) == CAtomLite::KindAtomLite;
	memcpy (Disk.m_Data, "OBTO", 4);
	chk ("Atom Lite: se reconocen sus discos y los del Atom", bOK && CAtomLite::GetKind (&Disk) == CAtomLite::KindAtom);

	// el snapshot: su nombre y el registro
	S->SetAtomName ("hdd/sam.hdf");
	Out (0xF5, 0x1D);
	unsigned n = S->SaveState (0, Snap, sizeof Snap);
	CSAMCoupe *B = new CSAMCoupe (&Kbd);
	bOK = B->LoadState (Snap, n, "a.ssn") == 0 && strcmp (B->GetAtomName (), "hdd/sam.hdf") == 0
	      && B->GetAtomLite ()->GetRegister () == 0x1D;
	S->GetAtomLite ()->SetDisk (0);
	n = S->SaveState (0, Snap, sizeof Snap);
	bOK = bOK && B->LoadState (Snap, n, "a.ssn") == 0 && B->GetAtomName ()[0] == '\0';
	chk ("Atom Lite: el snapshot lleva el nombre de su imagen; sin él, ninguno", bOK);
	delete B;

	// su ROM: busca en él al encender, y con un disquete (BootDisk), en el disquete
	static u8 Atom[SAM_ROM_SIZE], Floppy[819200];
	FILE *f = fopen ("../../roms/samatom.rom", "rb");
	bOK = f != 0 && fread (Atom, 1, sizeof Atom, f) == sizeof Atom;
	if (f != 0) fclose (f);
	memcpy (Disk.m_Data, "\0\0\0\0", 4);
	S->GetAtomLite ()->SetDisk (&Disk);
	Disk.m_nReads = 0;
	S->SetROM (Atom);
	for (unsigned i = 0; i < 400 && Disk.m_nReads == 0; i++) run (1);
	chk ("samatom.rom: al encender lee el sector de arranque del disco duro", bOK && Disk.m_nReads != 0 && Disk.m_nLast == 0);
	static const u8 Code[] = {0xF3, 0x21, 0x34, 0x12, 0x22, 0x00, 0x82, 0x18, 0xFE};
	memset (Floppy, 0, sizeof Floppy);
	memcpy (Floppy + 4 * 2 * 5120 + 9, Code, sizeof Code);
	memcpy (Floppy + 4 * 2 * 5120 + 0x100, "BOOT", 4);
	S->InsertDisk (0, Floppy, sizeof Floppy);
	S->PowerOn ();
	Disk.m_nReads = 0;
	S->BootDisk ();
	for (unsigned i = 0; i < 900 && S->ReadMemory (0x8200) != 0x34; i++) run (1);
	chk ("samatom.rom: y BootDisk arranca del disquete", S->ReadMemory (0x8200) == 0x34 && S->ReadMemory (0x8201) == 0x12);
	S->EjectDisk (0);
	S->GetAtomLite ()->SetDisk (0);
	S->SetROM (ROM);
}

// Lo que suena en n cuadros: cruces por cero (de abajo arriba) y el máximo
static void Listen (int n, unsigned *pCrossings, int *pMax)
{
	*pCrossings = 0;
	*pMax = 0;
	int nLast = 0;
	while (n-- > 0)
	{
		S->RunFrame ();
		const s16 *p = S->GetAudio ()->GetBuffer ();
		for (unsigned i = 0; i < S->GetAudio ()->GetFrameCount (); i++, p += 2)
		{
			*pCrossings += nLast < 0 && p[0] >= 0;
			nLast = p[0];
			*pMax = p[0] > *pMax ? p[0] : *pMax;
		}
		S->GetAudio ()->ClearBuffer ();
	}
}

static void TestSoundAddOns (void)
{
	// un bucle que no hace nada: DI; JR $
	static u8 Idle[SAM_ROM_SIZE] = {0xF3, 0x18, 0xFE};
	S->SetROM (Idle);
	auto SID = [] (u8 r, u8 v) { Out (r << 8 | 0xD4, v); };
	auto Tone = [&] (void)				// 440 Hz (7382 a 1 MHz), un diente de sierra
	{
		SID (0, 0xD6); SID (1, 0x1C); SID (5, 0x00); SID (6, 0xF0); SID (24, 15); SID (4, 0x21);
	};
	unsigned n;
	int nMax;
	Tone ();
	Listen (50, &n, &nMax);
	chk ("SID: en el modo 1 no contesta", nMax == 0);
	Out (0xFC, 0x60);
	Tone ();
	Listen (20, &n, &nMax);
	Listen (100, &n, &nMax);
	printf ("  SID: %u ciclos en 2 s, máximo %d\n", n, nMax);
	chk ("SID: 440 Hz", n >= 878 && n <= 882 && nMax > 3000 && nMax < 8000);
	unsigned nSize = S->SaveState (0, Snap, sizeof Snap);
	CSAMCoupe *B = new CSAMCoupe (&Kbd);
	B->SetROM (Idle);
	bool bOK = B->LoadState (Snap, nSize, "a.ssn") == 0;
	unsigned nAgain = B->SaveState (0, Snap2, sizeof Snap2);
	chk ("SID: va en el snapshot, con sus contadores", bOK && nAgain == nSize && memcmp (Snap, Snap2, nSize) == 0);
	S->SetSID (FALSE, FALSE);
	Listen (50, &n, &nMax);
	Tone ();
	Listen (50, &n, &nMax);
	chk ("SID: sin él, nada", nMax == 0);
	S->SetSID (TRUE, TRUE);
	Tone ();
	Listen (20, &n, &nMax);
	Listen (100, &n, &nMax);
	chk ("SID: el 8580", n >= 878 && n <= 882);
	S->Reset ();
	Listen (50, &n, &nMax);
	chk ("SID: el reset lo calla", nMax == 0);

	// Blue Alpha: el dato, sus señales y el reloj de 18 kHz
	chk ("Blue Alpha: parado", S->inPort (0x7E7F) == 0x00 && S->inPort (0x7D7F) == 0x00);
	Out (0x7F7F, 0xC1);
	Out (0x7D7F, 0xFE);
	unsigned nEdges = 0;
	S->SetTstates (0);
	for (u8 nLast = 0; S->GetTstates () < 60000; )
	{
		u8 nNow = S->inPort (0x7E7F);
		nEdges += (nNow ^ nLast) & 1;
		nLast = nNow;
	}
	chk ("Blue Alpha: el reloj, 180 ciclos en 10 ms, y listo", nEdges >= 358 && nEdges <= 361 && (S->inPort (0x7E7F) & 0xFE) == 0xA0);
	run (1);
	for (unsigned i = 0; i < 100; i++)
	{
		Out (0x7C7F, i & 1 ? 0xFF : 0x00);
		run (1);
	}
	Out (0xFF7F, 0x00);				// (el VoiceBox no es él)
	chk ("Blue Alpha: el dato se lee", S->inPort (0x7C7F) == 0xFF);
	Out (0x7C7F, 0x00);
	Listen (1, &n, &nMax);
	Out (0x7C7F, 0xFF);
	Listen (1, &n, &nMax);
	chk ("Blue Alpha: suena", nMax > 10000);
	nSize = S->SaveState (0, Snap, sizeof Snap);
	bOK = B->LoadState (Snap, nSize, "a.ssn") == 0 && B->inPort (0x7C7F) == 0xFF;
	S->SetBlueAlpha (FALSE);
	chk ("Blue Alpha: va en el snapshot; sin él, el puerto está libre", bOK && S->inPort (0x7C7F) == 0xFF && S->inPort (0x7E7F) == 0xFF);
	S->SetBlueAlpha (TRUE);
	S->SetSID (TRUE, FALSE);
	delete B;

	// el botón BREAK: la NMI, también con las interrupciones quitadas
	run (1);
	Idle[0x66] = 0x18;				// 66: JR $
	Idle[0x67] = 0xFE;
	S->SetROM (Idle);
	run (3);
	bOK = S->GetCPU ()->getRegPC () < 0x10;
	S->PressBreak ();
	run (1);
	chk ("BREAK: la NMI", bOK && S->GetCPU ()->getRegPC () == 0x66);
	S->SetROM (ROM);
}

static void TestState (void)
{
	// un programa que lo usa todo: pinta, cambia colores a media imagen (HALT y
	// la INT de línea), toca el SAA con envolventes y ruido, y lleva prefijos
	static const u8 Code[] =
	{
		0xF3, 0x3E, 0x01, 0xD3, 0xFB,				// DI; HMPR 1
		0x31, 0x00, 0xC0, 0xED, 0x56, 0xFB,			// LD SP,C000; IM 1; EI
		0x21, 0x00, 0x90,					// LD HL,9000
		0xED, 0x5F, 0x77, 0x23, 0xCB, 0xBC, 0xCB, 0xFC,		// l: LD A,R; LD (HL),A; INC HL; RES 7,H; SET 7,H
		0x7D, 0xE6, 0x1F, 0x01, 0xFF, 0x01, 0xED, 0x79,		// LD A,L; AND 1F; LD BC,1FF; OUT (C),A
		0x06, 0x00, 0xED, 0x69,					// LD B,0; OUT (C),L
		0xDD, 0x23, 0xFD, 0x2B, 0xDD, 0xFD, 0xDD, 0x23,		// INC IX; DEC IY; prefijos seguidos; INC IX
		0x7D, 0xD3, 0xF8, 0xD3, 0xFE,				// LD A,L; OUT (F8),A; OUT (FE),A
		0x18, 0xDC						// JR l
	};
	S->SetRAMSize (256);
	run (20);
	memcpy (S->GetPage (1), Code, sizeof Code);
	Out (0xFB, 1);
	S->GetCPU ()->setRegPC (0x8000);
	S->GetCPU ()->setRegSP (0xBFFE);
	bool bAll = true;
	unsigned n = 0;
	CSAMCoupe *B = new CSAMCoupe (&Kbd);
	B->SetROM (ROM);
	S->SetDiskName (0, "juegos/uno.mgt");
	for (int i = 0; i < 200 && bAll; i++)		// en 200 sitios distintos
	{
		run (1);
		n = S->SaveState (0, Snap, sizeof Snap);
		const char *pError = B->LoadState (Snap, n, "a.ssn");
		if (n == 0 || pError != 0) { printf ("  %u %s\n", n, pError ? pError : ""); bAll = false; break; }
		unsigned m = B->SaveState (0, Snap2, sizeof Snap2);
		bAll = m == n && memcmp (Snap, Snap2, n) == 0;	// grabarlo otra vez da lo mismo
		if (!bAll) for (unsigned k = 0; k < n; k++) if (Snap[k] != Snap2[k]) { printf ("  cuadro %d, byte %u: %02X %02X\n", i, k, Snap[k], Snap2[k]); break; }
		if (i % 20 == 0)
		{
			for (int f = 0; f < 4; f++) { S->RunFrame (); B->RunFrame (); S->GetAudio ()->ClearBuffer (); B->GetAudio ()->ClearBuffer (); }
			u32 a = StateHash (S), b = StateHash (B);
			if (a != b) { printf ("  cuadro %d: %08X %08X\n", i, a, b); bAll = false; }
		}
	}
	printf ("  256K: %u bytes\n", n);
	chk ("snapshot: vuelto a grabar es igual, y sigue igual que el original (200 momentos)", bAll);
	chk ("snapshot: la memoria cambia a la suya", B->GetRAMSize () == 256 && !B->IsDiskWanted (0));

	// lo que no vale, no toca nada
	u32 h = StateHash (B);
	unsigned nBad = 0;
	nBad += B->LoadState (Snap, 10, "a.ssn") != 0;
	nBad += B->LoadState (Snap, n - 1, "a.ssn") != 0;
	nBad += B->LoadState (Snap, n / 2, "a.ssn") != 0;
	Snap[n / 2] ^= 1;
	nBad += B->LoadState (Snap, n, "a.ssn") != 0;
	Snap[n / 2] ^= 1;
	Snap[8] = 2;
	PutCRC (Snap, n);
	const char *pNewer = B->LoadState (Snap, n, "a.ssn");
	Snap[8] = 1;
	PutCRC (Snap, n);
	chk ("snapshot: cortado, estropeado o de otra versión, avisa y no toca nada", nBad == 4 && pNewer != 0 && strstr (pNewer, "nueva") != 0 && StateHash (B) == h);

	// una versión 1.x de más adelante: con un bloque nuevo, y el del ASIC más largo
	unsigned nPos = 16;
	memcpy (Snap2, Snap, 16);
	Snap2[9] = 7;
	unsigned nOut = 16;
	while (nPos < n)
	{
		unsigned nLen = Snap[nPos + 4] | Snap[nPos + 5] << 8;
		memcpy (Snap2 + nOut, Snap + nPos, 8 + nLen);
		if (memcmp (Snap + nPos, "ASIC", 4) == 0)
		{
			Snap2[nOut + 4] += 2;
			nOut += 2;
			Snap2[nOut + 8 + nLen - 1] = Snap2[nOut + 8 + nLen - 2] = 0x55;
		}
		nPos += 8 + nLen;
		nOut += 8 + nLen;
		if (memcmp (Snap + nPos, "CRC ", 4) == 0)
		{
			memcpy (Snap2 + nOut, "NEWB\3\0\0\0abc", 11);
			nOut += 11;
		}
	}
	PutCRC (Snap2, nOut);
	bool bNew = B->LoadState (Snap2, nOut, "a.ssn") == 0;
	unsigned m = B->SaveState (0, Snap2, sizeof Snap2);
	chk ("snapshot: uno 1.x con bloques nuevos o más largos se carga igual", bNew && m == n && memcmp (Snap, Snap2, n) == 0);

	// el disquete, por su nombre; y con el motor en marcha, a esperar
	S->SetRAMSize (512);
	run (20);
	S->InsertBlankDisk (0);
	S->InsertBlankDisk (1);
	S->SetDiskName (0, "juegos/uno.mgt");
	S->SetDiskName (1, "");
	Out (0xE1, 0x55);				// la pista
	Out (0xE0, 0x14);				// SEEK (al dato que haya)
	run (2);
	bool bWait = S->CanSaveState () != 0;
	run (400);
	bWait = bWait && S->CanSaveState () == 0;
	n = S->SaveState (0, Snap, sizeof Snap);
	bool bDisk = B->LoadState (Snap, n, "a.ssn") == 0 && B->IsDiskWanted (0) && B->IsDiskWanted (1)
		     && strcmp (B->GetDiskName (0), "juegos/uno.mgt") == 0 && B->GetDiskName (1)[0] == '\0' && B->GetRAMSize () == 512;
	chk ("snapshot: los disquetes por su nombre; con la disquetera en marcha, no", bWait && bDisk);
	chk ("snapshot: los registros de la disquetera", S->inPort (0x00E1) == B->inPort (0x00E1) && S->inPort (0x00E0) == B->inPort (0x00E0));
	S->EjectDisk (0);
	S->EjectDisk (1);
	n = S->SaveState (0, Snap, 3000);
	chk ("snapshot: si no cabe en el búfer, 0", n == 0);
	delete B;
}

// ---------------------------------------------------------------------------
// Las cintas, con la ROM: SAVE a una cinta nueva y volver a cargarlo

static CTape Tape;
static class CSaver : public CTapeSaveHandler
{
public:
	boolean SaveTapeBlock (const u8 *pBlock, unsigned nLength) override
		{ return Tape.AppendTZXBlock (pBlock, nLength, "prueba.tzx"); }
} Saver;

static void TypeText (const char *p)
{
	for (; *p != '\0'; p++)
	{
		u8 Raw[6] = {(u8) (  *p >= 'a' && *p <= 'z' ? 4 + *p - 'a' : *p >= '1' && *p <= '9' ? 0x1E + *p - '1' : *p == '0' ? 0x27
				   : *p == '"' ? 0x34 : *p == ',' ? 0x36 : *p == '\n' ? HID_KEY_ENTER : HID_KEY_SPACE)};
		In.UpdateFromReport (0, Raw);
		run (4);
		Raw[0] = 0;
		In.UpdateFromReport (0, Raw);
		run (4);
	}
}

static void TestTape (void)
{
	const unsigned nLength = 70000, nFrom = 9 * SAM_PAGE_SIZE + 5;	// (163845 en el BASIC)
	S->SetRAMSize (512);
	S->SetTape (&Tape);
	S->UseTape ();
	S->SetSaveHandler (&Saver);
	run (400);
	TypeText ("\n");
	u8 *pData = S->GetPage (0) + nFrom;
	for (unsigned i = 0; i < nLength; i++) pData[i] = i * 13 + (i >> 8);
	TypeText ("save \"largo\" code 163845,70000\n");
	run (50);
	if (Tape.GetBlockCount () == 0) TypeText (" ");		// (pide una tecla)
	run (50);
	CTape::TBlockInfo H, D;
	memset (&H, 0, sizeof H);
	memset (&D, 0, sizeof D);
	Tape.GetBlockInfo (0, &H);
	Tape.GetBlockInfo (1, &D);
	printf ("  %u bloques: %u '%s' %u,%u; %u %u\n", Tape.GetBlockCount (), H.Kind, H.Text, H.nStart, H.nLength, D.Kind, D.nLength);
	chk ("SAVE: la cabecera y 70000 bytes, en un TZX; y en la lista, su nombre", Tape.GetBlockCount () == 2
	     && H.Kind == CTape::BlockBytes && strncmp (H.Text, "largo", 5) == 0 && H.nStart == 163845 && H.nLength == nLength
	     && D.Kind == CTape::BlockTurbo && D.nLength == nLength + 2 && Tape.GetOwner () == CTape::OwnerSAM);

	auto Load = [&] (TTapeMode Mode, const char *pText, unsigned nMax, unsigned *pFrames, bool *pSound) -> bool
	{
		memset (pData - 4, 0xAA, nLength + 8);
		S->SetTapeMode (Mode);
		Tape.Rewind ();
		S->TapeInserted ();
		TypeText (pText);
		*pFrames = 0;
		*pSound = false;
		while (*pFrames < nMax && (!Tape.IsAtEnd () || Tape.IsPlaying ()))
		{
			S->RunFrame ();
			const s16 *q = S->GetAudio ()->GetBuffer ();
			for (unsigned i = 2; i < S->GetAudio ()->GetFrameCount () * 2; i++) *pSound = *pSound || q[i] - q[i - 2] > 500;
			S->GetAudio ()->ClearBuffer ();
			++*pFrames;
		}
		run (120);
		unsigned nBad = 0;
		for (unsigned i = 0; i < nLength; i++) nBad += pData[i] != (u8) (i * 13 + (i >> 8));
		if (nBad != 0) printf ("  %u mal\n", nBad);
		return nBad == 0 && pData[-1] == 0xAA && pData[nLength] == 0xAA;
	};
	unsigned nFrames;
	bool bSound;
	bool bOK = Load (TapeModeFlash, "load \"\" code\n", 200, &nFrames, &bSound);
	chk ("LOAD al instante", bOK && nFrames < 100 && !bSound);
	S->GetAudio ()->SetTapeSound (TRUE);
	bOK = Load (TapeModeNormal, "load \"\" code\n", 40000, &nFrames, &bSound);
	printf ("  de verdad: %u cuadros\n", nFrames);
	chk ("LOAD de verdad: igual, con su tiempo, su sonido, y la cinta para sola", bOK && bSound && nFrames > 20000 && nFrames < 28000 && !Tape.IsPlaying ());

	// VERIFY, bien y mal; y un bloque estropeado
	S->SetTapeMode (TapeModeFlash);
	auto Verify = [&] (void) { Tape.Rewind (); S->TapeInserted (); TypeText ("cls\nverify \"\" code\n"); run (60); return S->GetPage (0)[0x5C3A - 0x4000]; };	// ERRNR
	u8 nGood = Verify ();
	pData[69000] ^= 1;
	u8 nBad = Verify ();
	printf ("  VERIFY: %u, %u\n", nGood, nBad);
	chk ("VERIFY al instante: bien, y con un byte cambiado, error 19", nGood == 0 && nBad == 19);

	// F2 la para: hasta el siguiente LOAD
	S->SetTapeMode (TapeModeNormal);
	Tape.Rewind ();
	S->TapeInserted ();
	TypeText ("cls\nload \"\" code\n");
	run (50);
	bool bStarted = Tape.IsPlaying ();
	S->TapeStop ();
	run (100);
	bool bHeld = !Tape.IsPlaying ();
	S->TapePlay ();
	run (10);
	chk ("arranca con LOAD; parada a mano, no arranca hasta mandarlo", bStarted && bHeld && Tape.IsPlaying ());
	S->TapeStop ();

	// una cinta del Spectrum: su cabecera de 17 bytes y su bloque
	S->SetRAMSize (512);
	run (400);
	TypeText ("\n");
	Tape.Eject ();
	static u8 ZX[302] = {0x00, 3, 'z', 'x', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', 44, 1, 0, 128, 0, 0};
	u8 nParity = 0;
	for (int i = 0; i < 18; i++) nParity ^= ZX[i];
	ZX[18] = nParity;
	Tape.AppendTAPBlock (ZX, 19, "zx.tap");
	ZX[0] = nParity = 0xFF;
	for (int i = 0; i < 300; i++) { ZX[1 + i] = i * 3; nParity ^= ZX[1 + i]; }
	ZX[301] = nParity;
	Tape.AppendTAPBlock (ZX, 302, "zx.tap");
	Tape.Rewind ();
	S->TapeInserted ();
	S->SetTapeMode (TapeModeFlash);
	TypeText ("load \"\" code 163845\n");
	run (50);
	chk ("una cinta del Spectrum (LOAD \"\" CODE)", Tape.GetOwner () == CTape::OwnerSpectrum && memcmp (S->GetPage (0) + nFrom, ZX + 1, 300) == 0);
	S->SetSaveHandler (0);
	Tape.Eject ();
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
	chk ("PC: Windows + F1, F9 y F10, sus F1, F9 y F0; sin Windows, nada",
	        Keys (HID_MOD_LGUI, HID_KEY_F1, "200000000000000000") && Keys (HID_MOD_RGUI, HID_KEY_F1 + 8, "000080000000000000")
	     && Keys (HID_MOD_LGUI, HID_KEY_F1 + 9, "000000000080000000") && Keys (0, HID_KEY_F1, "000000000000000000")
	     && Keys (HID_MOD_LGUI, HID_KEY_F1 + 10, "000000000000000000"));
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

	// la externa: 2 MB, con LEPR y HEPR en las dos zonas de arriba
	S->SetExternalRAM (2);
	run (3);
	auto Page = [&] (u8 nLow, u8 nHigh) { Out (0x80, nLow); Out (0x81, nHigh); Out (0xFB, 0x80); };
	for (unsigned i = 0; i < 128; i++)
	{
		Page (i, 127 - i);
		S->WriteMemory (0x8000 + i, i ^ 0x5A);
	}
	bool bExt = true;
	for (unsigned i = 0; i < 128; i++)
	{
		Page (0, i);
		bExt = bExt && S->ReadMemory (0xC000 + i) == (i ^ 0x5A);
	}
	Page (128, 255);
	S->WriteMemory (0x8000, 0x12);
	bExt = bExt && S->ReadMemory (0x8000) == 0xFF && S->ReadMemory (0xFFFF) == 0xFF;
	Page (5, 6);
	S->SetTstates (68 * 384 + 200);
	S->peek8 (0x9000);
	int nWait = S->GetTstates () - (68 * 384 + 200);
	chk ("la externa: 128 páginas, sin esperas, y nada detrás", bExt && nWait == 3 && S->GetExternalRAM () == 2);
	{
		static u8 State[2 * 1024 * 1024];
		unsigned n = S->SaveState (0, State, sizeof State);
		CSAMCoupe *B = new CSAMCoupe (&Kbd);
		bool bOK = B->LoadState (State, n, "x.ssn") == 0 && B->GetExternalRAM () == 2;
		for (unsigned i = 0; i < B->DebugBankCount (); i++)
			for (unsigned j = 0; j < SAM_PAGE_SIZE; j++) bOK = bOK && B->DebugBankPeek (i, j) == S->DebugBankPeek (i, j);
		printf ("  snapshot con 2 MB: %u bytes\n", n);
		chk ("y en el snapshot", bOK && B->DebugBankCount () == 160);
		delete B;
	}
	S->SetExternalRAM (0);
	run (3);
	Out (0xFB, 0x80);
	chk ("sin ella, nada", S->ReadMemory (0x8000) == 0xFF && S->ReadMemory (0xC000) == 0xFF);
	Out (0xFB, 1);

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
		// 10 GO TO 10, RUN y el botón BREAK: deja escribir otra vez
		static const u8 Loop[] = {0x1E, 0x27, HID_KEY_SPACE, 0x0A, 0x12, 0x17, 0x12, HID_KEY_SPACE, 0x1E, 0x27, HID_KEY_ENTER,
					  0x15, 0x18, 0x11, HID_KEY_ENTER};
		for (u8 k : Loop)
		{
			Type (0, k);
		}
		run (20);
		h = Hash (S->GetScreenBuffer (), SCREEN_WIDTH * SCREEN_HEIGHT * sizeof (TPixel));
		S->PressBreak ();
		run (10);
		u32 h2 = Hash (S->GetScreenBuffer (), SCREEN_WIDTH * SCREEN_HEIGHT * sizeof (TPixel));
		printf ("  imagen %08X\n", h2);
		chk ("BREAK con la ROM: 15 BREAK into program, 10:1", h2 != h && h2 == 0xFD10E3A1);

		// la ROM lee el ratón en cada INT y lo deja en MSEDP (5B8E)
		Kbd.SetMousePresent (TRUE);
		Kbd.MouseUpdate (0, 0, 0, 0);
		run (2);
		const u8 *p = S->GetPage (0) + 0x1B8E;
		Kbd.MouseUpdate (1, 0x25, -0x13, 0);
		run (1);
		chk ("la ROM lee el ratón: el izquierdo, X 25h, Y 13h", (p[1] & 15) == 14 && (p[2] & 15) == 0 && (p[3] & 15) == 1
		     && (p[4] & 15) == 3 && (p[5] & 15) == 0 && (p[6] & 15) == 2 && (p[7] & 15) == 5);
		run (1);
		chk ("y al cuadro siguiente, quieto", (p[4] & 15) == 0 && (p[7] & 15) == 0);
		Kbd.SetMousePresent (FALSE);
		TestTape ();
	}
	TestDisks ();
	TestSAA ();
	TestInput ();
	TestState ();
	TestAtomLite ();
	TestSoundAddOns ();
	printf (s_nFails ? "HAY FALLOS\n" : "todo OK\n");
	return s_nFails != 0;
}
