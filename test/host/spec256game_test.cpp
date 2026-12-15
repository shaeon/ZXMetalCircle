// Spec256: los juegos (src/spec256file.cpp), su imagen (src/spec256video.cpp)
// y el modelo Spec256 con un juego cargado (CSpectrum::LoadSpec256). Con
// juegos de mentira hechos aquí (los de verdad no se reparten):
//
//  - El paquete clásico: .SNA de 48K (PC en el RETN de la ROM), .GFX (cada
//    byte, el color de un píxel; traspuesto a planos; sin color, el byte en
//    los 8), .CFG (nombre=valor; sin él, los de DOS: renderizado DOS y
//    aritmética mono), .B00 (el centro de los 320 x 200), .PAL.
//  - El .256 de Alberto Conde: planos y bytes del Z80 por dirección, los
//    registros, la mezcla, el fondo, GRX1, RUL1, AYS1, CRD1 y OPT1; los de
//    128K, todavía no.
//  - La imagen: las reglas de EmuZWin y de DOS, BkOverFF, AttrHide, la mezcla
//    con la tinta o el papel, y lo que se recuerda de cada celda.
//  - El modelo: el juego arranca con sus colores, el motor mueve los colores
//    por la memoria, «Colores originales», y un reset lo quita.
//
//   (con las mismas FLAGS y CORE que las demás pruebas de la Action)
//   g++ $FLAGS -o spec256game_test spec256game_test.cpp $CORE roms_host.S
#include "testutil.h"
#include "spec256file.h"
#include "spec256video.h"

static TSpec256Game G;

static uint64_t Rep (uint8_t b)
{
	return b * 0x0101010101010101ULL;
}

// Los planos de 8 píxeles de colores dados (el 0, el de la izquierda)
static uint64_t PlanesOf (const uint8_t *pColor)
{
	uint64_t n = 0;
	for (unsigned p = 0; p < 8; p++)
	{
		for (unsigned k = 0; k < 8; k++)
		{
			if ((pColor[k] >> p) & 1)
			{
				n |= 1ULL << (p * 8 + 7 - k);
			}
		}
	}
	return n;
}

static TPixel Pal (unsigned i)
{
	return RGB565 ((Spec256Palette[i][0] << 16) | (Spec256Palette[i][1] << 8) | Spec256Palette[i][2]);
}

static TPixel Avg (unsigned i, unsigned nColor, unsigned nLevel)
{
	unsigned r = (Spec256Palette[i][0] + ((nColor & 2) ? nLevel : 0)) / 2;
	unsigned g = (Spec256Palette[i][1] + ((nColor & 4) ? nLevel : 0)) / 2;
	unsigned b = (Spec256Palette[i][2] + ((nColor & 1) ? nLevel : 0)) / 2;
	return RGB565 ((r << 16) | (g << 8) | b);
}

static void TestClassic (void)
{
	// el .SNA: registros conocidos, la pila en 0xFF00
	std::vector<u8> SNA (27 + 0xC000, 0);
	SNA[0] = 0x3F;					// I
	SNA[1] = 0x11; SNA[2] = 0x22;			// HL'
	SNA[9] = 0x33; SNA[10] = 0x44;			// HL
	SNA[15] = 0x3A; SNA[16] = 0x5C;			// IY
	SNA[19] = 0x04;					// IFF2
	SNA[20] = 0x55;					// R
	SNA[21] = 0x66; SNA[22] = 0x77;			// AF
	SNA[23] = 0x00; SNA[24] = 0xFF;			// SP
	SNA[25] = 1;					// IM 1
	SNA[26] = 2;					// borde
	SNA[27 + 0x0000] = 0xAA;			// 0x4000
	SNA[27 + 0x1800] = 0x47;			// su atributo
	SNA[27 + 0x4000] = 0x0F;			// 0x8000

	// el .GFX: 0x4000 con colores; 0x8000 sin color (los 8 planos iguales). Cada
	// byte, el color del píxel de ese bit: el 0, el de la derecha
	std::vector<u8> GFX (0xC000 * 8, 0);
	static const u8 Colors[8] = {1, 2, 3, 0x80, 0xFF, 0x40, 0, 7};
	for (unsigned k = 0; k < 8; k++) GFX[7 - k] = Colors[k];	// (el byte k, el píxel del bit k)
	for (unsigned k = 0; k < 8; k++) GFX[0x4000 * 8 + k] = (k & 1) ? 0xFF : 0x00;	// (0 o FF: los 8 planos iguales)

	// el .B00: 320 x 200 con el número de la columna en el centro
	std::vector<u8> B00 (64000, 0);
	for (unsigned y = 0; y < 200; y++)
		for (unsigned x = 0; x < 320; x++)
			B00[y * 320 + x] = (u8) (x == 32 && y == 4 ? 0x99 : x == 287 && y == 195 ? 0x77 : 0x01);

	const char *pCFG = "UpColorsMixed=32\r\nDownColorsMixed = 8\nUseBrightInMix=1\nUpMixPaper=1\n"
			   "01: 4000=12h\nBkOverFF=1\nGFXReader=Normal\n";
	const char *pError = Spec256LoadClassic (SNA.data (), SNA.size (), GFX.data (), GFX.size (),
						 (const u8 *) pCFG, strlen (pCFG), B00.data (), B00.size (), 0, 0, &G);
	chk ("clásico: se carga", pError == 0);
	chk ("clásico: los registros del .SNA, el PC en el RETN de la ROM",
	     G.I == 0x3F && G.HL2 == 0x2211 && G.HL == 0x4433 && G.IY == 0x5C3A && G.R == 0x55
	     && G.AF == 0x7766 && G.SP == 0xFF00 && G.IM == 1 && G.nBorder == 2 && G.PC == 0x0072
	     && G.bIFF1 && G.bIFF2);
	chk ("clásico: la memoria del Z80", G.Mem[0] == 0xAA && G.Mem[0x1800] == 0x47 && G.Mem[0x4000] == 0x0F);
	chk ("clásico: el .GFX traspuesto a planos", G.Planes[0] == PlanesOf (Colors));
	chk ("clásico: sin color (los 8 iguales), el byte del Z80 en los 8 planos",
	     G.Planes[0x4000] == Rep (0x0F) && G.Planes[1] == Rep (0) && G.Planes[0x1800] == Rep (0x47));
	chk ("clásico: el .CFG (y la línea de fondos «01: ...» no cuenta)",
	     G.nUp == 32 && G.nDown == 8 && G.bBrightInMix && G.bUpMixPaper && !G.bDownMixPaper && G.bBkOverFF
	     && !G.bDOS && !G.bMono);
	chk ("clásico: el fondo, el centro de los 320 x 200",
	     G.bBackground && G.Background[0] == 0x99 && G.Background[191 * 256 + 255] == 0x77 && G.Background[5] == 0x01);
	chk ("clásico: sin .PAL, la paleta de Spec256", !G.bPalette);

	// sin .CFG: los de Spec256 de DOS
	pError = Spec256LoadClassic (SNA.data (), SNA.size (), GFX.data (), GFX.size (), 0, 0, 0, 0, 0, 0, &G);
	chk ("clásico sin .CFG: renderizado DOS y aritmética mono, la mezcla de EmuZWin, sin fondo",
	     pError == 0 && G.bDOS && G.bMono && G.nUp == 64 && G.nDown == 0 && !G.bBackground);

	// .PAL: 6 bits por componente
	std::vector<u8> PAL (768, 0);
	PAL[3 * 5 + 0] = 63; PAL[3 * 5 + 1] = 32; PAL[3 * 5 + 2] = 1;
	pError = Spec256LoadClassic (SNA.data (), SNA.size (), GFX.data (), GFX.size (), 0, 0, 0, 0, PAL.data (), PAL.size (), &G);
	chk ("clásico: el .PAL (6 bits a 8)", pError == 0 && G.bPalette && G.Palette[5][0] == 255
					      && G.Palette[5][1] == 130 && G.Palette[5][2] == 4);

	// errores
	std::vector<u8> SNA128 (131103, 0);
	chk ("clásico: el .SNA de 128K, todavía no",
	     Spec256LoadClassic (SNA128.data (), SNA128.size (), GFX.data (), GFX.size (), 0, 0, 0, 0, 0, 0, &G) != 0);
	chk ("clásico: un .GFX de otro tamaño, no",
	     Spec256LoadClassic (SNA.data (), SNA.size (), GFX.data (), 1000, 0, 0, 0, 0, 0, 0, &G) != 0);
	SNA[24] = 0x00;					// SP = 0x0000
	chk ("clásico: con la pila en la ROM, no",
	     Spec256LoadClassic (SNA.data (), SNA.size (), GFX.data (), GFX.size (), 0, 0, 0, 0, 0, 0, &G) != 0);
}

// El .256: 1383373 bytes con todos los bloques
#define MEM_BYTES	(131072 * 9)
#define BG_AT		(MEM_BYTES + 32)
#define BGX_END		(BG_AT + 49152 + 8 + 3 * 49152 + 512)
#define GRX_AT		BGX_END
#define RUL_AT		(GRX_AT + 4 + 768 * 8)
#define AYS_AT		(RUL_AT + 72)
#define CRD_AT		(AYS_AT + 21)
#define OPT_AT		(CRD_AT + 68)
#define FULL_SIZE	(OPT_AT + 256)

static std::vector<u8> Make256 (void)
{
	std::vector<u8> F (FULL_SIZE, 0);
	// banco 5 (0x4000), dirección 0: planos 1..8 y el byte del Z80 0xA5;
	// banco 2 (0x8000), 0x10: el byte 0x3C en los 8; banco 0 (0xC000), 0x20
	u8 *p = &F[(5 * 0x4000 + 0) * 9];
	for (unsigned i = 0; i < 8; i++) p[i] = (u8) (i + 1);
	p[8] = 0xA5;
	p = &F[(2 * 0x4000 + 0x10) * 9];
	for (unsigned i = 0; i < 9; i++) p[i] = 0x3C;
	p = &F[(0 * 0x4000 + 0x20) * 9];
	for (unsigned i = 0; i < 9; i++) p[i] = 0xC3;
	// los registros, en el orden del core
	static const u8 Regs[28] = {0x11, 0x22, 0x33, 0x44, 0x3F, 0x7E, 0x00, 0xFE, 0x00, 0x80,
				    0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A,
				    0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x10, 0x0C | 2, 5};
	memcpy (&F[MEM_BYTES], Regs, 28);
	F[MEM_BYTES + 28] = 0x20;			// 48K
	F[MEM_BYTES + 29] = 16; F[MEM_BYTES + 30] = 4; F[MEM_BYTES + 31] = 0x80 | 0x08 | 0x04;
	F[BG_AT + 100] = 0x42;
	memcpy (&F[GRX_AT], "GRX1", 4);
	for (unsigned i = 0; i < 8; i++) F[GRX_AT + 4 + 8 * 5 + i] = (u8) (0x10 + i);	// 0x3D05
	memcpy (&F[RUL_AT], "RUL1", 4);
	F[RUL_AT + 4] = 1;
	F[RUL_AT + 5] = 0x01 | 0x02 | 0x20;
	memcpy (&F[AYS_AT], "AYS1", 4);
	F[AYS_AT + 4] = 7;
	for (unsigned i = 0; i < 16; i++) F[AYS_AT + 5 + i] = (u8) (0xA0 + i);
	memcpy (&F[CRD_AT], "CRD1", 4);
	memcpy (&F[CRD_AT + 4], "         Juego de prueba        ", 32);
	memcpy (&F[CRD_AT + 36], "      Coloreado: alguien        ", 32);
	memcpy (&F[OPT_AT], "OPT1", 4);
	F[OPT_AT + 4] = 1;
	return F;
}

static void Test256 (void)
{
	std::vector<u8> F = Make256 ();
	chk ("Spec256Is256: los tamaños de los .256",
	     Spec256Is256 (1179680) && Spec256Is256 (1228832) && Spec256Is256 (1383117) && Spec256Is256 (1383373)
	     && !Spec256Is256 (1179679) && !Spec256Is256 (442396 + 5) && !Spec256Is256 (1383374));
	const char *pError = Spec256Load256 (F.data (), F.size (), &G);
	chk (".256: se carga", pError == 0);
	uint64_t n0 = 0;
	for (unsigned i = 0; i < 8; i++) n0 |= (uint64_t) (i + 1) << (i * 8);
	chk (".256: los bancos 5, 2 y 0 en 0x4000, 0x8000 y 0xC000 (planos y Z80)",
	     G.Planes[0] == n0 && G.Mem[0] == 0xA5 && G.Planes[0x4010] == Rep (0x3C) && G.Mem[0x4010] == 0x3C
	     && G.Planes[0x8020] == Rep (0xC3) && G.Mem[0x8020] == 0xC3);
	chk (".256: los registros",
	     G.AF == 0x2211 && G.AF2 == 0x4433 && G.I == 0x3F && G.R == 0x7E && G.SP == 0xFE00 && G.PC == 0x8000
	     && G.BC == 0x0201 && G.DE == 0x0403 && G.HL == 0x0605 && G.IX == 0x0807 && G.BC2 == 0x0A09
	     && G.DE2 == 0x0C0B && G.HL2 == 0x0E0D && G.IY == 0x100F && G.bIFF1 && G.bIFF2 && G.IM == 2
	     && G.nBorder == 5);
	chk (".256: la mezcla (con el bit 7)", G.nUp == 16 && G.nDown == 4 && G.bBkOverFF && G.bDownMixPaper
						  && !G.bUpMixPaper && !G.bBrightInMix);
	chk (".256: el fondo", G.bBackground && G.Background[100] == 0x42);
	chk (".256: GRX1, el juego de caracteres en color",
	     G.bROMFont && G.ROMFont[5] == 0x1716151413121110ULL && G.ROMFont[4] == 0);
	chk (".256: RUL1 (DOS, mono, AttrHide)", G.bDOS && G.bMono && G.bAttrHide);
	chk (".256: AYS1", G.bAY && G.nAYSelected == 7 && G.AYRegs[0] == 0xA0 && G.AYRegs[15] == 0xAF);
	chk (".256: CRD1, sin los espacios", strcmp (G.Credit[0], "Juego de prueba") == 0
					      && strcmp (G.Credit[1], "Coloreado: alguien") == 0);
	chk (".256: OPT1 del nivel 1, no pide otro core", !G.bNewer);
	F[OPT_AT + 4] = 2;
	chk (".256: OPT1 de un nivel mayor: se avisa", Spec256Load256 (F.data (), F.size (), &G) == 0 && G.bNewer);

	// los antiguos: sin los bloques
	std::vector<u8> Old (F.begin (), F.begin () + 1179680);
	Old[MEM_BYTES + 31] = 0;				// sin el bit 7: los de EmuZWin
	chk (".256 antiguo (sin fondo ni bloques): se carga, con la mezcla de EmuZWin",
	     Spec256Load256 (Old.data (), Old.size (), &G) == 0 && !G.bBackground && !G.bROMFont && !G.bDOS
	     && !G.bAY && G.Credit[0][0] == 0 && G.nUp == 64 && G.nDown == 0 && !G.bBkOverFF);
	Old[MEM_BYTES + 28] = 0x00;				// sin bloquear: 128K
	chk (".256 de 128K: todavía no", Spec256Load256 (Old.data (), Old.size (), &G) != 0);
	chk ("un fichero de otro tamaño, no", Spec256Load256 (Old.data (), 1000, &G) != 0);
}

// La imagen de una celda: x0 = 0, y0 = 0, una imagen de 256 x 192
static TPixel Screen[256 * 192];
static u8 RAM[6912];
static uint64_t Planes[6144];

static void RenderCell (CSpec256Video &V, const uint8_t *pColor, u8 nAttr, u8 nZX, TPixel nULA)
{
	for (unsigned i = 0; i < 256 * 192; i++) Screen[i] = nULA;
	memset (RAM, 0, sizeof RAM);
	memset (Planes, 0, sizeof Planes);
	Planes[0] = PlanesOf (pColor);
	RAM[0] = nZX;
	RAM[0x1800] = nAttr;
	V.Render (Screen, 256, 0, 0, Planes, RAM, false);
}

static void TestVideo (void)
{
	CSpec256Video *pV = new CSpec256Video;
	CSpec256Video &V = *pV;
	const TPixel ULA = 0x1234;

	// los índices de los 8 píxeles
	uint8_t Index[8];
	static const uint8_t Some[8] = {0, 1, 0x80, 0xFF, 0x55, 0xAA, 7, 0xC3};
	CSpec256Video::Indices (PlanesOf (Some), Index);
	chk ("imagen: los índices de los 8 píxeles", memcmp (Index, Some, 8) == 0);

	// EmuZWin, con fondo: el 0 deja ver el fondo (donde no es 0); el FF, el
	// Spectrum; los 64 de arriba, mezclados con la tinta
	memset (&G, 0, sizeof G);
	G.nUp = 64;
	G.bBackground = true;
	G.Background[0] = 0x21;				// el píxel 0; el 1, 0
	V.SetGame (&G);
	static const uint8_t C1[8] = {0, 0, 0xFF, 0x10, 0xC0, 0xBF, 0x3F, 0x40};
	RenderCell (V, C1, 0x0D, 0, ULA);		// tinta 5, papel 1
	chk ("EmuZWin: el 0 con fondo, el fondo", Screen[0] == Pal (0x21));
	chk ("EmuZWin: el 0 sin fondo (el fondo es 0 ahí), el color 0", Screen[1] == Pal (0));
	chk ("EmuZWin: el FF, el píxel del Spectrum (el de la ULA)", Screen[2] == ULA);
	chk ("EmuZWin: los de en medio, la paleta", Screen[3] == Pal (0x10) && Screen[5] == Pal (0xBF)
						      && Screen[6] == Pal (0x3F) && Screen[7] == Pal (0x40));
	chk ("EmuZWin: los 64 de arriba, a medias con la tinta (0xBF)", Screen[4] == Avg (0xC0, 5, 0xBF));

	// BkOverFF: el FF también deja ver el fondo, salvo con tinta 7
	G.bBkOverFF = true;
	G.Background[2] = 0x22;
	V.SetGame (&G);
	RenderCell (V, C1, 0x0D, 0, ULA);
	chk ("BkOverFF: el FF, el fondo", Screen[2] == Pal (0x22));
	RenderCell (V, C1, 0x0F, 0, ULA);
	chk ("BkOverFF: con tinta 7, el Spectrum", Screen[2] == ULA);

	// la mezcla: abajo, con el papel, con brillo
	G.bBkOverFF = false;
	G.bBackground = false;
	G.nUp = 0;
	G.nDown = 0x20;
	G.bUpMixPaper = true;
	G.bBrightInMix = true;
	V.SetGame (&G);
	static const uint8_t C2[8] = {0x1F, 0x20, 0xC0, 0, 0, 0, 0, 0};
	RenderCell (V, C2, 0x4D, 0, ULA);		// brillo, tinta 5, papel 1
	chk ("mezcla: los de abajo, con el papel y el brillo (0xFF)", Screen[0] == Avg (0x1F, 1, 0xFF));
	chk ("mezcla: fuera de los mezclados, la paleta", Screen[1] == Pal (0x20) && Screen[2] == Pal (0xC0));
	V.SetMix (false);
	RenderCell (V, C2, 0x4D, 0, ULA);
	chk ("«Mezcla de atributos: ninguna»: la paleta", Screen[0] == Pal (0x1F));
	V.SetMix (true);

	// DOS: C0-FF con la tinta; el 0, el fondo; el FF no pasa al Spectrum
	memset (&G, 0, sizeof G);
	G.bDOS = true;
	G.nUp = 64;
	G.bBackground = true;
	V.SetGame (&G);
	static const uint8_t C3[8] = {0, 0xFF, 0xC1, 0xBF, 0x01, 0, 0, 0};
	RenderCell (V, C3, 0x0D, 0xFF, ULA);
	chk ("DOS: el 0, el fondo (aunque sea el color 0)", Screen[0] == Pal (0));
	chk ("DOS: C0-FF, con la tinta (C0 | tinta << 3 | índice & 7)", Screen[1] == Pal (0xC0 | (5 << 3) | 7)
								       && Screen[2] == Pal (0xC0 | (5 << 3) | 1));
	chk ("DOS: los demás, la paleta, sin mezcla", Screen[3] == Pal (0xBF) && Screen[4] == Pal (1));

	// AttrHide: tinta = papel, el Spectrum
	G.bAttrHide = true;
	V.SetGame (&G);
	RenderCell (V, C3, 0x2D, 0, ULA);		// tinta 5, papel 5
	chk ("AttrHide: tinta = papel, como en el Spectrum", Screen[1] == ULA && Screen[4] == ULA);

	// lo que se recuerda: la misma celda, la misma imagen; otro color, otra
	G.bAttrHide = false;
	G.bDOS = false;
	G.bBackground = false;
	V.SetGame (&G);
	static const uint8_t C4[8] = {1, 2, 3, 4, 5, 6, 7, 8};
	RenderCell (V, C4, 0x07, 0, ULA);
	Screen[0] = 0;
	V.Render (Screen, 256, 0, 0, Planes, RAM, false);
	chk ("caché: sin cambios, la celda de antes", Screen[0] == Pal (1) && Screen[7] == Pal (8));
	Planes[0] = PlanesOf (C1);
	V.Render (Screen, 256, 0, 0, Planes, RAM, false);
	chk ("caché: otros planos, se dibuja otra vez", Screen[3] == Pal (0x10));

	// en una imagen con borde: x0, y0
	TPixel *pBig = new TPixel[SCREEN_WIDTH * SCREEN_HEIGHT];
	for (unsigned i = 0; i < SCREEN_WIDTH * SCREEN_HEIGHT; i++) pBig[i] = ULA;
	V.Invalidate ();
	V.Render (pBig, SCREEN_WIDTH, BORDER_LEFT, BORDER_TOP, Planes, RAM, false);
	chk ("con el borde: el papel donde empieza, el borde sin tocar",
	     pBig[BORDER_TOP * SCREEN_WIDTH + BORDER_LEFT + 3] == Pal (0x10)
	     && pBig[BORDER_TOP * SCREEN_WIDTH + BORDER_LEFT - 1] == ULA && pBig[0] == ULA);
	delete [] pBig;
	delete pV;
}

// El modelo Spec256 con un juego: un programa en 0x8000 que copia el byte de
// 0x9000 a la pantalla (0x4001) y se queda en un bucle con HALT
static void TestMachine (void)
{
	memset (&G, 0, sizeof G);
	G.nUp = 64;
	static const u8 Prog[] = {0x3A, 0x00, 0x90,		// LD A,(9000h)
				  0x32, 0x01, 0x40,		// LD (4001h),A
				  0xFB, 0x76, 0x18, 0xFC};	// EI / HALT / JR -4
	for (unsigned i = 0; i < sizeof Prog; i++)
	{
		G.Mem[0x4000 + i] = Prog[i];
		G.Planes[0x4000 + i] = Rep (Prog[i]);
	}
	static const uint8_t C[8] = {0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17};
	G.Mem[0x5000] = 0xFF;					// 0x9000, en el Z80
	G.Planes[0x5000] = PlanesOf (C);			// y sus colores
	G.Mem[0x1800] = 0x07;					// atributos
	G.Mem[0x1801] = 0x07;
	G.Planes[0x1800] = Rep (0x07);
	G.Planes[0x1801] = Rep (0x07);
	G.Planes[0] = PlanesOf (C);				// 0x4000, ya en color
	G.Mem[0] = 0xFF;
	G.PC = 0x8000;
	G.SP = 0xFF00;
	G.IM = 1;
	G.nBorder = 1;
	G.bAY = true;
	G.AYRegs[7] = 0x3E;
	G.nAYSelected = 7;

	S->SetModel (Model48K);
	const char *pError = S->LoadSpec256 (&G);
	chk ("modelo: el juego se carga y pasa al Spec256", pError == 0 && S->GetModel () == ModelSpec256
							     && S->IsSpec256Game () && S->IsSpec256Attached ());
	chk ("modelo: el Z80 con los registros del juego", S->m_CPU.getRegPC () == 0x8000 && S->m_CPU.getRegSP () == 0xFF00);
	run (3);
	TPixel *pScreen = S->GetScreenBuffer ();
	const TPixel *pPaper = pScreen + BORDER_TOP * SCREEN_WIDTH + BORDER_LEFT;
	chk ("modelo: la pantalla, con los colores del juego", pPaper[0] == Pal (0x10) && pPaper[7] == Pal (0x17));
	chk ("modelo: el programa copió el byte, y el motor sus colores", S->peek8 (0x4001) == 0xFF
	     && pPaper[8] == Pal (0x10) && pPaper[15] == Pal (0x17));
	chk ("modelo: el AY, como lo dejó el juego (AYS1)", S->HasAY ());

	S->SetSpec256Original (TRUE);
	run (1);
	chk ("«Colores: originales»: el Spectrum (tinta blanca)", pPaper[0] == pPaper[1] && pPaper[0] != Pal (0x10));
	S->SetSpec256Original (FALSE);
	run (1);
	chk ("y otra vez los del juego", pPaper[0] == Pal (0x10));

	S->Reset ();
	chk ("modelo: un reset quita el juego (queda el 48K con AY)",
	     S->GetModel () == ModelSpec256 && !S->IsSpec256Game () && !S->IsSpec256Attached () && S->HasAY ());
	S->LoadSpec256 (&G);
	S->SetModel (Model48K);
	chk ("modelo: otro modelo lo quita", !S->IsSpec256Game () && !S->IsSpec256Attached ());
}

int main (void)
{
	TestClassic ();
	Test256 ();
	TestVideo ();
	S = new CSpectrum (&kb, &tape);
	TestMachine ();
	printf (fails == 0 ? "todo OK\n" : "%d FALLOS\n", fails);
	return fails != 0;
}
