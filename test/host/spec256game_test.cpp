// Spec256: los juegos (src/spec256file.cpp), su imagen (src/spec256video.cpp)
// y el modelo Spec256 con un juego cargado (CSpectrum::LoadSpec256). Con
// juegos de mentira hechos aquí (los de verdad no se reparten):
//
//  - El paquete clásico: .SNA de 48K (PC en el RETN de la ROM) y de 128K
//    (con los .GF0-.GF7 y el .GFA), .GFX (cada byte, el color de un píxel;
//    traspuesto a planos; sin color, el byte en los 8), .CFG (nombre=valor;
//    sin él, los de DOS: renderizado DOS y aritmética mono), .B00 (el centro
//    de los 320 x 200), .PAL.
//  - El .256 de Alberto Conde: planos y bytes del Z80 por dirección, los
//    registros, la mezcla, el fondo, GRX1, RUL1, AYS1, CRD1 y OPT1, de 48K y
//    de 128K; y el que graba F8 (Spec256Save256), que vuelve a dar lo mismo.
//  - El .ezx de EmuZWin, sin comprimir y comprimido (NRV2E).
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
// el byte y los planos de una dirección de las 48K (0 = 0x4000)
#define M48(a)	Spec256Mem (&G, (uint16_t) (0x4000 + (a)))
#define P48(a)	Spec256Planes (&G, (uint16_t) (0x4000 + (a)))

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

// Las partes del paquete clásico, de mentira: extensión -> bytes
#include <map>
#include <string>
static std::map<std::string, std::vector<u8>> Parts;
static int ReadPart (const char *pExt, uint8_t *pBuffer, unsigned nMax, void *)
{
	auto it = Parts.find (pExt);
	if (it == Parts.end ())
	{
		return -1;
	}
	if (it->second.size () > nMax)
	{
		return (int) nMax + 1;
	}
	memcpy (pBuffer, it->second.data (), it->second.size ());
	return (int) it->second.size ();
}

static const char *LoadClassic (const std::vector<u8> &GFX, const char *pName = "JUEGO.GFX")
{
	return Spec256LoadClassic (GFX.data (), GFX.size (), pName, ReadPart, 0, &G);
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
			   "01: 4000h=12h\nBkOverFF=1\nGFXReader=Normal\n";
	Parts.clear ();
	Parts[".SNA"] = SNA;
	Parts[".CFG"] = std::vector<u8> (pCFG, pCFG + strlen (pCFG));
	Parts[".B00"] = B00;
	const char *pError = LoadClassic (GFX);
	chk ("clásico: se carga", pError == 0);
	chk ("clásico: los registros del .SNA, el PC en el RETN de la ROM",
	     G.I == 0x3F && G.HL2 == 0x2211 && G.HL == 0x4433 && G.IY == 0x5C3A && G.R == 0x55
	     && G.AF == 0x7766 && G.SP == 0xFF00 && G.IM == 1 && G.nBorder == 2 && G.PC == 0x0072
	     && G.bIFF1 && G.bIFF2);
	chk ("clásico: la memoria del Z80", M48 (0) == 0xAA && M48 (0x1800) == 0x47 && M48 (0x4000) == 0x0F);
	chk ("clásico: el .GFX traspuesto a planos", P48 (0) == PlanesOf (Colors));
	chk ("clásico: sin color (los 8 iguales), el byte del Z80 en los 8 planos",
	     P48 (0x4000) == Rep (0x0F) && P48 (1) == Rep (0) && P48 (0x1800) == Rep (0x47));
	chk ("clásico: el .CFG", G.nUp == 32 && G.nDown == 8 && G.bBrightInMix && G.bUpMixPaper && !G.bDownMixPaper
				  && G.bBkOverFF && !G.bDOS && !G.bMono);
	chk ("clásico: «01: 4000=12h»: los fondos B01... (el 01 no está: sin fondo; ni reglas)",
	     !G.bBackground && G.nBGRules == 0);
	Parts[".B01"] = B00;
	pError = LoadClassic (GFX);
	chk ("clásico: con el .B01, una regla (4000 = 12h: el fondo 0, que es el B01), y el de antes si no",
	     pError == 0 && G.bBackground && G.nBackgrounds == 1 && G.nBGRules == 1 && G.nBGDefault == SPEC256_BG_HOLD
	     && G.BGRules[0].nAction == 0 && G.BGRules[0].Test[0].nAddr == 0x4000 && G.BGRules[0].Test[0].nWidth == 1
	     && G.BGRules[0].Test[0].nExpected == 0x12 && G.BGRules[0].Test[0].nMode == 1);
	chk ("clásico: el fondo, el centro de los 320 x 200",
	     G.Background[0][0] == 0x99 && G.Background[0][191 * 256 + 255] == 0x77 && G.Background[0][5] == 0x01);
	Parts.erase (".B01");
	chk ("clásico: sin .PAL, la paleta de Spec256", !G.bPalette);

	// sin .CFG: los de Spec256 de DOS (con su B00, sin reglas: un juego que
	// no está en la tabla)
	Parts.erase (".CFG");
	pError = LoadClassic (GFX);
	chk ("clásico sin .CFG: renderizado DOS y aritmética mono, la mezcla de EmuZWin, el B00",
	     pError == 0 && G.bDOS && G.bMono && G.nUp == 64 && G.nDown == 0 && G.bBackground && G.nBGRules == 0
	     && G.nBGDefault == 0 && G.Credit[0][0] == 0);
	chk ("clásico de DOS: sin color solo si los planos son el byte del Z80 (si no, ese color)",
	     P48 (0x4000) == Rep (0xAA) && P48 (0) == PlanesOf (Colors));
	Parts.erase (".B00");

	// .PAL: 6 bits por componente
	std::vector<u8> PAL (768, 0);
	PAL[3 * 5 + 0] = 63; PAL[3 * 5 + 1] = 32; PAL[3 * 5 + 2] = 1;
	Parts[".PAL"] = PAL;
	pError = LoadClassic (GFX);
	Parts.erase (".PAL");
	chk ("clásico: el .PAL (6 bits a 8)", pError == 0 && G.bPalette && G.Palette[5][0] == 255
					      && G.Palette[5][1] == 130 && G.Palette[5][2] == 4);

	// errores
	Parts[".SNA"] = std::vector<u8> (131103, 0);
	chk ("clásico: un .SNA de 128K vacío (el PC a 0) se carga", LoadClassic (GFX) == 0 && G.b128K);
	Parts.erase (".SNA");
	chk ("clásico: sin el .SNA, no", LoadClassic (GFX) != 0);
	Parts[".SNA"] = SNA;
	chk ("clásico: un .GFX de otro tamaño, no",
	     Spec256LoadClassic (GFX.data (), 1000, "X.GFX", ReadPart, 0, &G) != 0);
	SNA[24] = 0x00;					// SP = 0x0000
	Parts[".SNA"] = SNA;
	chk ("clásico: con la pila en la ROM, no", LoadClassic (GFX) != 0);
	SNA[24] = 0xFF;
	Parts[".SNA"] = SNA;

	// EmuZWin: las tablas que solo reordenan bits (sin color) y los perfiles
	const char *pCFGx = "X=1\n";
	Parts[".CFG"] = std::vector<u8> (pCFGx, pCFGx + strlen (pCFGx));
	std::vector<u8> SNA2 = SNA, GFX2 = GFX;
	for (unsigned i = 0; i < 256; i++)
	{
		SNA2[27 + 0xB000 + i] = (u8) ~i;			// 0xF000: la invertida
		SNA2[27 + 0xB100 + i] = (u8) (((i & 1) << 7) | (i >> 1));	// 0xF100: la girada
		SNA2[27 + 0xB300 + i] = (u8) i;				// 0xF300 (hueco de una)
		SNA2[27 + 0xA000 + i] = (u8) (i * 7);			// 0xE000: no reordena
		SNA2[27 + 0x9000 + i] = (u8) i;				// 0xD000, con color
	}
	GFX2[0x9000 * 8 + 3] = 0x55;
	Parts[".SNA"] = SNA2;
	pError = LoadClassic (GFX2, "atomant.gfx");
	chk ("EmuZWin: las tablas sin color (F0-F3, con un hueco), una ventana de cualquier código",
	     pError == 0 && G.nRules == 1 && G.Rules[0].nLo == 0xF0 && G.Rules[0].nHi == 0xF3 && G.Rules[0].nMask == 0);
	pError = LoadClassic (GFX2, "UNDERW.GFX");
	chk ("EmuZWin: el perfil por el nombre (UNDERW: F0-FF con LD A,(BC))",
	     pError == 0 && G.nRules == 2 && G.Rules[1].nLo == 0xF0 && G.Rules[1].nHi == 0xFF && G.Rules[1].nOp == 0x0A);
	const char *pCFGk = "GFXReader=KnightLore\nGFXPrivateBCDE=1\n";
	Parts[".CFG"] = std::vector<u8> (pCFGk, pCFGk + strlen (pCFGk));
	pError = LoadClassic (GFX2, "atomant.gfx");
	chk ("EmuZWin: GFXReader=KnightLore (F1 con 0A: ya cubierta por la tabla; F2-FF con AE) y GFXPrivateBCDE (40-FF, 0A/EF)",
	     pError == 0 && G.nRules == 3 && G.Rules[1].nLo == 0xF2 && G.Rules[1].nOp == 0xAE
	     && G.Rules[2].nLo == 0x40 && G.Rules[2].nOp == 0x0A && G.Rules[2].nMask == 0xEF);
	Parts[".SNA"] = SNA;

	// los fondos del .CFG: varias condiciones, máscaras, hexadecimal y
	// decimal; los fondos en el orden en que salen (SinkFeel: 00 06 01 02...)
	const char *pCFG2 = "00: 32027=19h\n06: 32027=0\n01: 4000h & 0Fh, F0h = 1, 20h ; 5800h=7\n00: 32027=17h\n";
	Parts[".CFG"] = std::vector<u8> (pCFG2, pCFG2 + strlen (pCFG2));
	Parts[".B00"] = B00;
	Parts[".B06"] = B00;
	Parts[".B01"] = B00;
	pError = LoadClassic (GFX);
	chk ("fondos del .CFG: los sitios 00, 06, 01 y cuatro reglas",
	     pError == 0 && G.nBackgrounds == 3 && G.nBGRules == 4 && G.BGRules[1].nAction == 1 && G.BGRules[2].nAction == 2
	     && G.BGRules[3].nAction == 0);
	chk ("fondos del .CFG: decimal (32027 = 7D1B) y hexadecimal (19h)",
	     G.BGRules[0].Test[0].nAddr == 32027 && G.BGRules[0].Test[0].nExpected == 0x19);
	chk ("fondos del .CFG: dos bytes con máscaras y una segunda condición",
	     G.BGRules[2].Test[0].nWidth == 2 && G.BGRules[2].Test[0].nMask == 0xF00F
	     && G.BGRules[2].Test[0].nExpected == 0x2001 && G.BGRules[2].Test[1].nAddr == 0x5800
	     && G.BGRules[2].Test[1].nExpected == 7);

	// el juego de caracteres de la ROM en color (.GFB)
	std::vector<u8> GFB (0x4000 * 8, 0);
	for (unsigned k = 0; k < 8; k++) GFB[0x3D08 * 8 + k] = (u8) (0x20 + k);	// 0x3D08, la «!»
	Parts[".GFB"] = GFB;
	pError = LoadClassic (GFX);
	uint8_t Font[8];
	for (unsigned k = 0; k < 8; k++) Font[k] = (u8) (0x20 + 7 - k);
	chk ("el .GFB: la ROM en color (la «!» de 3D08; sin color, a 0)", pError == 0 && G.bROM[0]
	     && G.ROM[0][0x3D08] == PlanesOf (Font) && G.ROM[0][0x3D09] == 0 && !G.bROM[1]);
	Parts.clear ();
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
	F[RUL_AT + 5] = 0x01 | 0x02 | 0x08 | 0x10 | 0x20;
	F[RUL_AT + 6] = 3;
	static const u8 R1[8] = {0xF2, 0xFF, 0xA6, 0xFF, 1 | 2, 0xFF, 0, 0};		// ventana negada
	static const u8 R2[8] = {0xD7, 0xD7, 0x00, 0xFF, 1 | 4, 0x2F, 0xB3, 0xFC};	// del maestro
	static const u8 R3[8] = {0x80, 0x90, 0, 0, 0, 0, 0, 0};			// apagada
	memcpy (&F[RUL_AT + 8], R1, 8);
	memcpy (&F[RUL_AT + 16], R2, 8);
	memcpy (&F[RUL_AT + 24], R3, 8);
	// BGX1: cuatro fondos, dos reglas, «el de antes» por defecto
	memcpy (&F[BG_AT + 49152], "BGX1", 4);
	F[BG_AT + 49152 + 4] = 4;
	F[BG_AT + 49152 + 5] = 2;
	F[BG_AT + 49152 + 6] = 255;
	F[BG_AT + 49152 + 8 + 49152 + 7] = 0x55;			// el B02, píxel 7
	u8 *pRule = &F[BG_AT + 49152 + 8 + 3 * 49152];
	pRule[0] = 2;
	static const u8 T1[16] = {0x10, 0x80, 0x00, 0x22, 0xFF, 0xFF, 0, 0, 0x34, 0x12, 0, 0, 0, 0, 0, 0};	// 2 * 16384 + 0x10
	memcpy (pRule + 2, T1, 16);
	pRule[64] = 4;							// la segunda: transparente
	static const u8 T2[16] = {0x00, 0x00, 0x00, 0x11, 0xFF, 0, 0, 0, 0x99, 0, 0, 0, 0, 0, 0, 0};	// banco 0 (0xC000) = 99
	memcpy (pRule + 66, T2, 16);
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
	     P48 (0) == n0 && M48 (0) == 0xA5 && P48 (0x4010) == Rep (0x3C) && M48 (0x4010) == 0x3C
	     && P48 (0x8020) == Rep (0xC3) && M48 (0x8020) == 0xC3);
	chk (".256: los registros",
	     G.AF == 0x2211 && G.AF2 == 0x4433 && G.I == 0x3F && G.R == 0x7E && G.SP == 0xFE00 && G.PC == 0x8000
	     && G.BC == 0x0201 && G.DE == 0x0403 && G.HL == 0x0605 && G.IX == 0x0807 && G.BC2 == 0x0A09
	     && G.DE2 == 0x0C0B && G.HL2 == 0x0E0D && G.IY == 0x100F && G.bIFF1 && G.bIFF2 && G.IM == 2
	     && G.nBorder == 5);
	chk (".256: la mezcla (con el bit 7)", G.nUp == 16 && G.nDown == 4 && G.bBkOverFF && G.bDownMixPaper
						  && !G.bUpMixPaper && !G.bBrightInMix);
	chk (".256: el fondo y BGX1 (cuatro, el de por defecto, dos reglas)",
	     G.bBackground && G.Background[0][100] == 0x42 && G.nBackgrounds == 4 && G.Background[2][7] == 0x55
	     && G.nBGDefault == SPEC256_BG_HOLD && G.nBGRules == 2);
	chk (".256: BGX1, la regla: la dirección física del banco 2 en 0x8000, ≠, dos bytes, máscara",
	     G.BGRules[0].nAction == 2 && G.BGRules[0].Test[0].bMapped && G.BGRules[0].Test[0].nAddr == 0x8010
	     && G.BGRules[0].Test[0].nMode == 2 && G.BGRules[0].Test[0].nWidth == 2 && G.BGRules[0].Test[0].nMask == 0xFFFF
	     && G.BGRules[0].Test[0].nExpected == 0x1234 && G.BGRules[0].Test[1].nMode == 0
	     && G.BGRules[1].nAction == SPEC256_MAX_BG);
	chk (".256: RUL1, las ventanas y los códigos del maestro",
	     G.nRules == 1 && G.Rules[0].nLo == 0xF2 && G.Rules[0].nHi == 0xFF && G.Rules[0].nOp == 0xA6
	     && G.Rules[0].bNegate && G.Rules[0].nXor == 0xFF && G.nMaster == 1 && G.Master[0].nFrom == 0xD7B3
	     && G.Master[0].nTo == 0xD7FC && G.Master[0].nOp == 0 && G.Master[0].nValue == 0x2F);
	chk (".256: RUL1, Issue 2 y el F de cada plano", G.bIssue2 && G.bKeepF && !G.bHoldData);
	chk (".256: GRX1, el juego de caracteres en color",
	     G.bROM[0] && G.ROM[0][0x3D05] == 0x1716151413121110ULL && G.ROM[0][0x3D04] == 0);
	chk (".256: de 48K (bloqueado)", !G.b128K);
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
	     Spec256Load256 (Old.data (), Old.size (), &G) == 0 && !G.bBackground && !G.bROM[0] && !G.bDOS
	     && !G.bAY && G.Credit[0][0] == 0 && G.nUp == 64 && G.nDown == 0 && !G.bBkOverFF);
	Old[MEM_BYTES + 28] = 0x40 | 0x10 | 0x08 | 3;		// sin bloquear: 128K (el bit 6, una opción)
	Old[(3 * 0x4000 + 0x123) * 9 + 8] = 0x77;		// el banco 3, en C000
	Old[(7 * 0x4000 + 0x5) * 9 + 2] = 0x04;			// el 7, con color
	chk (".256 de 128K: el 7FFD (sin los bits de opciones) y los 8 bancos",
	     Spec256Load256 (Old.data (), Old.size (), &G) == 0 && G.b128K && G.nPort7FFD == 0x1B
	     && G.Mem[3][0x123] == 0x77 && M48 (0x8123) == 0x77 && G.Planes[7][5] == 0x040000);
	chk ("un fichero de otro tamaño, no", Spec256Load256 (Old.data (), 1000, &G) != 0);
}

// Un .SNA de 128K del paquete clásico: el banco 3 en C000, la ROM 1; .GF1 y
// .GFA; los bancos sin .GFn, sin color
static void Test128Classic (void)
{
	std::vector<u8> SNA (131103, 0);
	SNA[23] = 0x00; SNA[24] = 0xC0;				// SP
	SNA[27 + 0x0000] = 0x11;				// banco 5
	SNA[27 + 0x8000] = 0x33;				// C000: el banco 3
	SNA[49179] = 0x34; SNA[49180] = 0x12;			// PC
	SNA[49181] = 0x10 | 3;					// 7FFD: ROM 1, banco 3
	// los demás: 0, 1, 4, 6, 7
	SNA[49183 + 1 * 0x4000 + 7] = 0x55;			// el 1, 7
	SNA[49183 + 4 * 0x4000 + 9] = 0x99;			// el 7, 9
	std::vector<u8> GFX (0xC000 * 8, 0);
	for (unsigned a = 0; a < 0xC000; a++)			// sin color: el byte
		for (unsigned k = 0; k < 8; k++)
			GFX[a * 8 + k] = 0;
	GFX[0x8000 * 8 + 0] = 5;				// C000 (banco 3), color 5 en el bit 0
	std::vector<u8> GF1 (0x4000 * 8, 0);
	for (unsigned k = 0; k < 8; k++) GF1[7 * 8 + k] = (k & 1) ? 0xFF : 0x00;	// 0x55 sin color
	GF1[8 * 8 + 3] = 0x21;					// el 8, con color
	std::vector<u8> GFA (0x4000 * 8, 0);
	GFA[0x100 * 8 + 1] = 0x42;
	Parts.clear ();
	Parts[".SNA"] = SNA;
	Parts[".GF1"] = GF1;
	Parts[".GFA"] = GFA;
	const char *pCFG = "UpColorsMixed=0\n";
	Parts[".CFG"] = std::vector<u8> (pCFG, pCFG + strlen (pCFG));
	const char *pError = LoadClassic (GFX, "ThreeWeeks128k.gfx");
	uint8_t C5[8] = {0, 0, 0, 0, 0, 0, 0, 5}, C21[8] = {0, 0, 0, 0, 0x21, 0, 0, 0};
	chk ("128K clásico: se carga, con el PC y el 7FFD", pError == 0 && G.b128K && G.PC == 0x1234 && G.nPort7FFD == 0x13);
	chk ("128K clásico: los bancos del .SNA en su sitio",
	     G.Mem[5][0] == 0x11 && G.Mem[3][0] == 0x33 && G.Mem[1][7] == 0x55 && G.Mem[7][9] == 0x99);
	chk ("128K clásico: el .GFX en el banco de C000",
	     G.Planes[3][0] == (PlanesOf (C5) | Rep (0)) && G.Planes[5][0] == Rep (0x11));
	chk ("128K clásico: el .GF1 (sin color, el byte; con color, el suyo) y sin .GF7, el byte",
	     G.Planes[1][7] == Rep (0x55) && G.Planes[1][8] == PlanesOf (C21) && G.Planes[7][9] == Rep (0x99));
	uint8_t CA[8] = {0, 0, 0, 0, 0, 0, 0x42, 0};
	chk ("128K clásico: el .GFA, la ROM 0 en color", G.bROM[1] && G.ROM[1][0x100] == PlanesOf (CA) && G.ROM[1][0x101] == 0);
	chk ("128K clásico: no es de DOS (sin .CFG tampoco)", !G.bDOS);
	Parts.erase (".CFG");
	chk ("128K clásico: sin .CFG, no es de DOS", LoadClassic (GFX, "X.GFX") == 0 && !G.bDOS && !G.bMono);
	Parts.clear ();
}

// Un .ezx de mentira (sin comprimir): «Emuz», las ROM, los bancos, el estado y
// los trozos
#define EZX_RAM		(4 + 2 * 0x4000)
#define EZX_LOCK	(EZX_RAM + 8 * 0x4000)
#define EZX_STATE	(EZX_LOCK + 1)
#define EZX_SOUND	(EZX_STATE + 43)
#define EZX_CHUNKS	(EZX_SOUND + 17 + 4 + 30)
static void Chunk (std::vector<u8> &E, const char *pName, const std::vector<u8> &Data)
{
	E.insert (E.end (), pName, pName + 4);
	for (unsigned i = 0; i < 4; i++) E.push_back ((u8) (Data.size () >> (8 * i)));
	E.insert (E.end (), Data.begin (), Data.end ());
}
static std::vector<u8> MakeEZX (bool bLock)
{
	std::vector<u8> E (EZX_CHUNKS, 0);
	memcpy (E.data (), "Emuz", 4);
	E[EZX_RAM + 5 * 0x4000 + 0] = 0xFF;			// 4000
	E[EZX_RAM + 7 * 0x4000 + 0x10] = 0x7E;			// el banco 7
	E[EZX_RAM + 0 * 0x4000 + 0x10] = 0x01;			// el 0
	E[EZX_LOCK] = bLock ? 1 : 0;
	u8 *st = &E[EZX_STATE];
	static const u8 Regs[24] = {0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88, 0x99, 0xAA, 0xBB, 0xCC,
				    1, 2, 3, 4, 5, 6, 7, 8, 0x00, 0x80, 0x00, 0xFF};	// ..., PC 8000, SP FF00
	memcpy (st, Regs, 24);
	st[24] = 0x3F; st[25] = 0x12;				// I, R
	st[27] = 1; st[28] = 1;					// IFF1, IFF2
	st[30] = 2;						// IM 2
	st[35] = 1;						// la ROM 1
	st[36] = 7;						// el 7 en C000
	st[37] = 1;						// la pantalla del 7
	st[38] = 3;						// el borde
	E[EZX_SOUND] = 8;					// AY: el registro 8 elegido
	E[EZX_SOUND + 1 + 8] = 0x0F;
	// GFXM del banco 5: 4000 con color
	std::vector<u8> M (1 + 0x4000 * 8, 0);
	M[0] = 5;
	for (unsigned k = 0; k < 8; k++) M[1 + k] = (u8) (0x30 + k);
	Chunk (E, "NAME", std::vector<u8> (3, 'x'));
	Chunk (E, "GFXM", M);
	// GFXM 17: la ROM 1, la «!»
	std::vector<u8> R (1 + 0x4000 * 8, 0);
	R[0] = 17;
	for (unsigned k = 0; k < 8; k++) R[1 + 0x3D08 * 8 + k] = (u8) (0x20 + k);
	Chunk (E, "GFXM", R);
	// GFXB 0, de 256 x 192
	std::vector<u8> B (6 + 256 * 192, 0);
	B[2] = 0; B[3] = 1; B[4] = 192;				// 256 x 192
	B[6 + 5] = 0x66;
	Chunk (E, "GFXB", B);
	const char *pCFG = "UpColorsMixed=12\r\nBkOverFF=1\r\n";
	Chunk (E, "GFXC", std::vector<u8> (pCFG, pCFG + strlen (pCFG)));
	return E;
}

// Un NRV2E de solo literales (el bloque se cierra con la marca del final)
static void PutBit (std::vector<u8> &O, unsigned &nAt, unsigned &nLeft, unsigned b)
{
	if (nLeft == 0)
	{
		nAt = (unsigned) O.size ();
		O.push_back (0);
		nLeft = 8;
	}
	O[nAt] |= (u8) (b << --nLeft);
}
static std::vector<u8> PackNRV2E (const u8 *p, unsigned n)
{
	std::vector<u8> O;
	unsigned nAt = 0, nLeft = 0;
	for (unsigned i = 0; i < n; i++)
	{
		PutBit (O, nAt, nLeft, 1);
		O.push_back (p[i]);
	}
	PutBit (O, nAt, nLeft, 0);
	// el desplazamiento 0x1000002, en su código (de atrás adelante)
	uint32_t o = 0x1000002;
	unsigned nLast = o & 1;
	o >>= 1;
	std::vector<unsigned> Rounds;
	while (o != 1)
	{
		uint32_t v = o + 2;
		Rounds.push_back (v & 3);
		o = v >> 2;
	}
	for (unsigned i = (unsigned) Rounds.size (); i-- > 0; )
	{
		PutBit (O, nAt, nLeft, Rounds[i] >> 1);
		PutBit (O, nAt, nLeft, 0);
		PutBit (O, nAt, nLeft, Rounds[i] & 1);
	}
	PutBit (O, nAt, nLeft, nLast);
	PutBit (O, nAt, nLeft, 1);
	O.push_back (0xFF);
	return O;
}

static void TestEZX (void)
{
	std::vector<u8> E = MakeEZX (false);
	chk ("Spec256IsEZX: «Emuz» y «EZX»", Spec256IsEZX (E.data (), (unsigned) E.size ())
	     && Spec256IsEZX ((const u8 *) "EZX\1\0\0\0", 7) && !Spec256IsEZX ((const u8 *) "Emuz", 4));
	Parts.clear ();
	const char *pError = Spec256LoadEZX (E.data (), (unsigned) E.size (), "juego.ezx", ReadPart, 0, &G);
	uint8_t C5[8] = {0x37, 0x36, 0x35, 0x34, 0x33, 0x32, 0x31, 0x30};
	chk (".ezx de 128K: se carga, con el 7FFD (banco 7, su pantalla, la ROM 1)",
	     pError == 0 && G.b128K && G.nPort7FFD == (7 | 0x08 | 0x10));
	chk (".ezx: los registros (el PC, sin pila)",
	     G.AF == 0x2211 && G.BC == 0x4433 && G.IY == 0xCCBB && G.AF2 == 0x0201 && G.HL2 == 0x0807
	     && G.PC == 0x8000 && G.SP == 0xFF00 && G.I == 0x3F && G.R == 0x12 && G.bIFF1 && G.IM == 2 && G.nBorder == 3);
	chk (".ezx: los colores (GFXM 5) y los bancos sin GFXM, sin color",
	     G.Planes[5][0] == PlanesOf (C5) && G.Mem[5][0] == 0xFF && G.Planes[7][0x10] == Rep (0x7E)
	     && G.Planes[0][0x10] == Rep (0x01));
	uint8_t Font[8];
	for (unsigned k = 0; k < 8; k++) Font[k] = (u8) (0x20 + 7 - k);
	chk (".ezx: GFXM 17, la ROM 1 en color", G.bROM[0] && G.ROM[0][0x3D08] == PlanesOf (Font));
	chk (".ezx: GFXB (de 256 x 192) y GFXC (el .CFG)", G.bBackground && G.Background[0][5] == 0x66
	     && G.nUp == 12 && G.bBkOverFF);
	chk (".ezx: el AY", G.bAY && G.nAYSelected == 8 && G.AYRegs[8] == 0x0F);
	const char *pSide = "UpColorsMixed=3\n";
	Parts[".CFG"] = std::vector<u8> (pSide, pSide + strlen (pSide));
	chk (".ezx: un .CFG al lado manda", Spec256LoadEZX (E.data (), (unsigned) E.size (), "juego.ezx", ReadPart, 0, &G) == 0
					      && G.nUp == 3);
	Parts.clear ();

	E = MakeEZX (true);
	pError = Spec256LoadEZX (E.data (), (unsigned) E.size (), "juego.ezx", 0, 0, &G);
	chk (".ezx de 48K con el banco 7 en C000: en el 0", pError == 0 && !G.b128K && G.Mem[0][0x10] == 0x7E
	     && M48 (0x8010) == 0x7E);

	// comprimido, en dos bloques
	unsigned nHalf = 100000;
	std::vector<u8> Z = {'E', 'Z', 'X'};
	for (unsigned b = 0; b < 2; b++)
	{
		std::vector<u8> P = PackNRV2E (E.data () + b * nHalf, b == 0 ? nHalf : (unsigned) E.size () - nHalf);
		for (unsigned i = 0; i < 4; i++) Z.push_back ((u8) (P.size () >> (8 * i)));
		Z.insert (Z.end (), P.begin (), P.end ());
	}
	static TSpec256Game G2;
	pError = Spec256LoadEZX (Z.data (), (unsigned) Z.size (), "juego.ezx", 0, 0, &G2);
	chk (".ezx comprimido (NRV2E, dos bloques): lo mismo",
	     pError == 0 && memcmp (G2.Mem, G.Mem, sizeof G.Mem) == 0 && memcmp (G2.Planes, G.Planes, sizeof G.Planes) == 0
	     && G2.PC == G.PC && G2.nUp == G.nUp);
	Z[Z.size () - 1] ^= 1;
	chk (".ezx comprimido y roto: no", Spec256LoadEZX (Z.data (), (unsigned) Z.size (), "juego.ezx", 0, 0, &G2) != 0);
	E[0] = 'X';
	chk ("un .ezx sin «Emuz»: no", Spec256LoadEZX (E.data (), (unsigned) E.size (), "juego.ezx", 0, 0, &G2) != 0);
}

// F8: el .256 de un juego, y cargado otra vez, lo mismo
static void TestSave (void)
{
	std::vector<u8> F = Make256 ();
	F[MEM_BYTES + 28] = 0x80 | 0x10 | 6;			// 128K (y una opción del core)
	Spec256Load256 (F.data (), F.size (), &G);
	G.Planes[6][0x200] = 0x0102030405060708ULL;
	G.Mem[6][0x200] = 0x99;
	static TSpec256Game G2;
	static u8 Out[SPEC256_256_SIZE];
	Spec256Save256 (&G, Out);
	const char *pError = Spec256Load256 (Out, sizeof Out, &G2);
	bool bRules = G2.nBGRules == G.nBGRules && G2.nRules == G.nRules && G2.nMaster == G.nMaster;
	for (unsigned i = 0; bRules && i < G.nBGRules; i++)
		for (unsigned t = 0; t < 2; t++)
			bRules =    bRules && G2.BGRules[i].nAction == G.BGRules[i].nAction
				 && G2.BGRules[i].Test[t].nMode == G.BGRules[i].Test[t].nMode
				 && (G.BGRules[i].Test[t].nMode == 0
				     || (G2.BGRules[i].Test[t].nPhys == G.BGRules[i].Test[t].nPhys
					 && G2.BGRules[i].Test[t].nExpected == G.BGRules[i].Test[t].nExpected));
	chk ("F8: el .256 se vuelve a cargar igual (memoria, planos, registros, 7FFD)",
	     pError == 0 && memcmp (G2.Mem, G.Mem, sizeof G.Mem) == 0 && memcmp (G2.Planes, G.Planes, sizeof G.Planes) == 0
	     && G2.AF == G.AF && G2.PC == G.PC && G2.IY == G.IY && G2.IM == G.IM && G2.bIFF1 == G.bIFF1
	     && G2.b128K && G2.nPort7FFD == 0x16);
	chk ("F8: la mezcla, los fondos y sus reglas, RUL1, AYS1, CRD1",
	     G2.nUp == G.nUp && G2.bBkOverFF == G.bBkOverFF && G2.nBackgrounds == 4
	     && memcmp (G2.Background, G.Background, 4 * sizeof G.Background[0]) == 0 && G2.nBGDefault == G.nBGDefault
	     && bRules && G2.Rules[0].nXor == G.Rules[0].nXor && G2.Master[0].nFrom == G.Master[0].nFrom
	     && G2.Master[0].nTo == G.Master[0].nTo && G2.bDOS == G.bDOS && G2.bKeepF && G2.bIssue2 && G2.bAttrHide
	     && G2.bAY && G2.AYRegs[3] == G.AYRegs[3] && strcmp (G2.Credit[0], G.Credit[0]) == 0 && !G2.bNewer);
	chk ("F8: GRX1 (sin color, el byte de la ROM)", G2.bROM[0] && G2.ROM[0][0x3D05] == G.ROM[0][0x3D05]
	     && G2.ROM[0][0x3D04] == Rep (0));
	G.nPort7FFD = 0x30;
	G.b128K = false;
	Spec256Save256 (&G, Out);
	chk ("F8: uno de 48K, bloqueado", Spec256Load256 (Out, sizeof Out, &G2) == 0 && !G2.b128K);
}

// El .256 de Karabas Go, de mentira: la RAM y sus planos, los registros y la
// cola con todos sus bloques (128K, ROM 1 y ROM 0, dos fondos, las reglas de
// los de DOS y las ventanas)
static void TestK256 (void)
{
	const unsigned EXT = 0xC000 * 9 + 28;
	std::vector<u8> F (EXT, 0);
	F[0] = 0xA5;						// 4000
	for (unsigned i = 0; i < 8; i++) F[0xC000 + i] = (u8) (i + 1);	// sus planos
	F[0x8000 + 0x20] = 0xC3;				// C000 (banco 0)
	static const u8 Regs[28] = {0x11, 0x22, 0x33, 0x44, 0x3F, 0x7E, 0x00, 0xFE, 0x72, 0x00,
				    0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A,
				    0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x10, 0x08 | 1, 4};	// IFF2 (bit 3), IM 1
	memcpy (&F[0xC000 * 9], Regs, 28);
	chk ("K256: Spec256IsK256 (sin cola, 442396 bytes)", Spec256IsK256 (F.data (), (unsigned) F.size ())
	     && !Spec256Is256 ((unsigned) F.size ()) && !Spec256IsK256 (F.data (), 442397));
	const char *pError = Spec256LoadK256 (F.data (), (unsigned) F.size (), &G);
	uint64_t n0 = 0;
	for (unsigned i = 0; i < 8; i++) n0 |= (uint64_t) (i + 1) << (i * 8);
	chk ("K256 sin cola: la RAM, los planos y los registros (IFF2 en el bit 3)",
	     pError == 0 && !G.b128K && M48 (0) == 0xA5 && P48 (0) == n0 && M48 (0x8020) == 0xC3
	     && G.AF == 0x2211 && G.PC == 0x0072 && G.IY == 0x100F && G.bIFF2 && !G.bIFF1 && G.IM == 1
	     && G.nBorder == 4 && !G.bPalette);

	// la cola
	std::vector<u8> T (848, 0);
	memcpy (&T[0], "K256", 4);
	T[4] = 2;
	T[5] = 0x01 | 0x02 | 0x08 | 0x10 | 0x20 | 0x40 | 0x80;
	T[6] = 12; T[7] = 3;					// la mezcla
	T[8] = 2;						// dos fondos
	T[13] = 0xF1;						// una tabla de bytes al revés
	T[16 + 5 * 3] = 0x77;					// la paleta
	std::vector<u8> ROM1 (0x4000 * 8, 0), ROM0 (0x4000 * 8, 0);
	ROM1[0x3D08 * 8 + 2] = 0x55;
	ROM0[0x100 * 8] = 0x66;
	std::vector<u8> BG (2 * 49152, 0);
	BG[49152 + 9] = 0x42;					// el fondo 1
	std::vector<u8> B128 (8 + 5 * 0x4000 * 9, 0);
	B128[0] = 0x10 | 3;					// 7FFD: el banco 3
	B128[8 + 1 * 0x4000 * 9 + 7] = 0x99;			// el banco 3, byte 7
	B128[8 + 1 * 0x4000 * 9 + 0x4000 + 7 * 8 + 1] = 0x80;	// y sus planos
	std::vector<u8> Rules (160, 0);
	Rules[0] = 0x01 | 0x02;					// DOS y mono
	Rules[1] = 0xFE;					// sin regla: ninguno
	const u8 Conds[4][4] = {{0x00, 0x40, 0xFF, 0x07}, {0x01, 0x40, 0xFF, 0xC0}, {0x02, 0x40, 0x0F, 0x7C},
				{0xF4, 0xCB, 0xFF, 0x08}};	// 4000-4002 (=) y CBF4 (<)
	for (unsigned i = 0; i < 4; i++) memcpy (&Rules[4 + i * 4], Conds[i], 4);
	Rules[68] = 0x08;					// la 3, con «<»
	const u8 R0[4] = {1, 0x07, 0x00, 0}, R1[4] = {0xFD, 0x08, 0x00, 0}, R2[4] = {0xFF, 0, 0, 0};
	memcpy (&Rules[72], R0, 4); memcpy (&Rules[76], R1, 4); memcpy (&Rules[80], R2, 4);
	std::vector<u8> Win (64, 0);
	Win[0] = 1;
	const u8 W0[6] = {0xF2, 0xFF, 0xA6, 0xFF, 1, 0xFF};
	memcpy (&Win[8], W0, 6);
	for (auto *v : {&T, &ROM1, &ROM0, &BG, &B128, &Rules, &Win}) F.insert (F.end (), v->begin (), v->end ());
	pError = Spec256LoadK256 (F.data (), (unsigned) F.size (), &G);
	chk ("K256: las banderas (Paper00InkFF, BkOverFF), la mezcla, la paleta",
	     pError == 0 && G.bPaper00InkFF && G.bBkOverFF && !G.bAttrHide && G.nUp == 12 && G.nDown == 3
	     && G.bPalette && G.Palette[5][0] == 0x77);
	chk ("K256: las ROM en color", G.bROM[0] && G.ROM[0][0x3D08] == 0x550000ULL && G.bROM[1] && G.ROM[1][0x100] == 0x66);
	chk ("K256: los fondos", G.bBackground && G.nBackgrounds == 2 && G.Background[1][9] == 0x42);
	chk ("K256: de 128K, el 7FFD y los otros bancos",
	     G.b128K && G.nPort7FFD == 0x13 && G.Mem[3][7] == 0x99 && G.Planes[3][7] == 0x8000ULL);
	chk ("K256: las reglas de los de DOS (tres bytes seguidos, uno; «<»; el de antes)",
	     G.bDOS && G.bMono && G.nBGDefault == SPEC256_MAX_BG && G.nBGRules == 2
	     && G.BGRules[0].nAction == 1 && G.BGRules[0].Test[0].nAddr == 0x4000 && G.BGRules[0].Test[0].nWidth == 3
	     && G.BGRules[0].Test[0].nMask == 0x0FFFFF && G.BGRules[0].Test[0].nExpected == 0x0CC007
	     && G.BGRules[0].Test[0].nPhys == 5 * 0x4000 && G.BGRules[0].Test[1].nMode == 0
	     && G.BGRules[1].nAction == SPEC256_BG_HOLD && G.BGRules[1].Test[0].nMode == 3
	     && G.BGRules[1].Test[0].nAddr == 0xCBF4 && G.BGRules[1].Test[0].nExpected == 8);
	chk ("K256: las ventanas y la tabla de bytes al revés",
	     G.nRules == 2 && G.Rules[0].nLo == 0xF2 && G.Rules[0].nOp == 0xA6 && G.Rules[0].bNegate && G.Rules[0].nXor == 0xFF
	     && G.Rules[1].nLo == 0xF1 && G.Rules[1].nHi == 0xF1 && G.Rules[1].nMask == 0);
	chk ("K256: cortado, no", Spec256LoadK256 (F.data (), (unsigned) F.size () - 1, &G) != 0);

	// sin el bloque de las reglas: las de la cabecera (las del .CFG)
	F[EXT + 5] = 0;
	F[EXT + 8] = 0;
	F[EXT + 9] = 1;
	const u8 H0[4] = {2, 0x1B, 0x7D, 0x19};		// el 2 con 7D1B = 19
	memcpy (&F[EXT + 784], H0, 4);
	F.resize (EXT + 848);
	pError = Spec256LoadK256 (F.data (), (unsigned) F.size (), &G);
	chk ("K256: las reglas de la cabecera, «el de antes» sin ninguna",
	     pError == 0 && !G.b128K && G.nBGRules == 1 && G.BGRules[0].nAction == 2 && G.BGRules[0].Test[0].nAddr == 0x7D1B
	     && G.BGRules[0].Test[0].nExpected == 0x19 && G.nBGDefault == SPEC256_BG_HOLD && !G.bPaper00InkFF);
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
	G.nBackgrounds = 1;
	G.Background[0][0] = 0x21;			// el píxel 0; el 1, 0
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
	G.Background[0][2] = 0x22;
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
	G.nBackgrounds = 1;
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

	// Paper00InkFF (el .256 de Karabas Go): el 0, el papel; el FF, la tinta
	G.bAttrHide = false;
	G.bDOS = false;
	G.bPaper00InkFF = true;
	V.SetGame (&G);
	static const uint8_t CP[8] = {0, 0xFF, 0x10, 0, 0, 0, 0, 0};
	RenderCell (V, CP, 0x0D, 0, ULA);			// tinta 5, papel 1
	chk ("Paper00InkFF: el 0, el papel; el FF, la tinta; los demás, la paleta",
	     Screen[0] == RGB565 (0x0000D7) && Screen[1] == RGB565 (0x00D7D7) && Screen[2] == Pal (0x10));
	G.bPaper00InkFF = false;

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
	Screen[2] = 0x4321;					// el FF: la ULA lo pinta en otro cuadro
	Screen[3] = 0;
	V.Render (Screen, 256, 0, 0, Planes, RAM, false);
	chk ("caché: el FF, el píxel de la ULA de ahora (Three Weeks: el menú escrito tras el haz)",
	     Screen[2] == 0x4321 && Screen[3] == Pal (0x10));

	// el fondo que se elige: otro, y ninguno
	memset (&G, 0, sizeof G);
	G.nUp = 64;
	G.bBackground = true;
	G.nBackgrounds = 2;
	G.Background[0][0] = 0x31;
	G.Background[1][0] = 0x32;
	V.SetGame (&G);
	static const uint8_t C5[8] = {0, 0, 0, 0, 0, 0, 0, 0};
	RenderCell (V, C5, 0x07, 0, ULA);
	bool bFirst = Screen[0] == Pal (0x31);
	V.SelectBackground (1);
	V.Render (Screen, 256, 0, 0, Planes, RAM, false);
	bool bSecond = Screen[0] == Pal (0x32);
	V.SelectBackground (2);
	V.Render (Screen, 256, 0, 0, Planes, RAM, false);
	chk ("fondos: el 0, el 1 y ninguno (el color 0)", bFirst && bSecond && Screen[0] == Pal (0));

	// en una imagen con borde: x0, y0
	Planes[0] = PlanesOf (C1);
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
		M48 (0x4000 + i) = Prog[i];
		P48 (0x4000 + i) = Rep (Prog[i]);
	}
	static const uint8_t C[8] = {0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17};
	M48 (0x5000) = 0xFF;					// 0x9000, en el Z80
	P48 (0x5000) = PlanesOf (C);			// y sus colores
	M48 (0x1800) = 0x07;					// atributos
	M48 (0x1801) = 0x07;
	P48 (0x1800) = Rep (0x07);
	P48 (0x1801) = Rep (0x07);
	P48 (0) = PlanesOf (C);				// 0x4000, ya en color
	M48 (0) = 0xFF;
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

	// RUL1: el código cambiado para el maestro (en 8002, el NOP es CPL para
	// él; los planos hacen el NOP), Issue 2, y las reglas de los fondos
	memset (&G, 0, sizeof G);
	G.nUp = 64;
	static const u8 Prog2[] = {0x3E, 0x0F,			// LD A,0Fh
				   0x00,			// NOP (CPL para el maestro)
				   0x32, 0x02, 0x40,		// LD (4002h),A
				   0x3E, 0x01, 0x32, 0x00, 0x90,	// LD A,1 / LD (9000h),A
				   0xFB, 0x76, 0x18, 0xFC};	// EI / HALT / JR -4
	for (unsigned i = 0; i < sizeof Prog2; i++)
	{
		M48 (0x4000 + i) = Prog2[i];
		P48 (0x4000 + i) = Rep (Prog2[i]);
	}
	G.PC = 0x8000;
	G.SP = 0xFF00;
	G.IM = 1;
	G.nMaster = 1;
	G.Master[0] = {0x8002, 0x8002, 0x00, 0xFF, 0x2F};
	G.bIssue2 = true;
	G.bBackground = true;
	G.nBackgrounds = 2;
	G.nBGDefault = SPEC256_BG_HOLD;
	G.nBGRules = 1;
	G.BGRules[0].nAction = 1;
	G.BGRules[0].Test[0] = {0x9000, 2 * 0x4000 + 0x1000, true, 1, 1, 0xFF, 0x01, 0};
	S->SetIssue2 (FALSE);
	S->LoadSpec256 (&G);
	chk ("fondos: al empezar, el 0", S->GetSpec256Background () == 0);
	run (2);
	chk ("RUL1: el maestro hace CPL donde el juego en color tiene NOP; los planos, el NOP",
	     S->peek8 (0x4002) == 0xF0 && S->GetSpec256Planes (0x4002) == Rep (0x0F));
	chk ("BGX1: el juego escribe 1 en 9000: el fondo 1", S->GetSpec256Background () == 1);
	S->outPort (0x00FE, 0x08);				// solo MIC
	bool bIssue2 = (S->inPort (0x00FE) & 0x40) != 0;
	S->Reset ();
	S->outPort (0x00FE, 0x08);
	bool bIssue3 = (S->inPort (0x00FE) & 0x40) == 0;
	chk ("RUL1: el puerto FE como un Issue 2 con el juego; sin él, el de la opción (3)", bIssue2 && bIssue3);

	// un juego de 128K: el Spec256 128K; los planos siguen a la paginación
	// (el banco de C000, la ROM 0 y la pantalla del banco 7)
	memset (&G, 0, sizeof G);
	G.nUp = 64;
	G.b128K = true;
	G.nPort7FFD = 0x10;
	static const u8 Prog3[] = {0x01, 0xFD, 0x7F,		// LD BC,7FFDh
				   0x3E, 0x13, 0xED, 0x79,	// LD A,13h / OUT (C),A: el banco 3
				   0x3A, 0x00, 0xC0,		// LD A,(C000h)
				   0x32, 0x00, 0x40,		// LD (4000h),A
				   0x3E, 0x03, 0xED, 0x79,	// la ROM 0
				   0x3A, 0x00, 0x01,		// LD A,(0100h)
				   0x32, 0x01, 0x40,		// LD (4001h),A
				   0x3E, 0x1F, 0xED, 0x79,	// la ROM 1, el banco 7 y su pantalla
				   0x3A, 0x00, 0x40,		// LD A,(4000h)
				   0x32, 0x00, 0xC0,		// LD (C000h),A: la pantalla del 7
				   0xFB, 0x76, 0x18, 0xFC};	// EI / HALT / JR -4
	for (unsigned i = 0; i < sizeof Prog3; i++)
	{
		G.Mem[2][i] = Prog3[i];
		G.Planes[2][i] = Rep (Prog3[i]);
	}
	static const uint8_t C3[8] = {0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28};
	G.Mem[3][0] = 0xFF;
	G.Planes[3][0] = PlanesOf (C3);
	G.Mem[7][0x1800] = 0x07;
	G.Planes[7][0x1800] = Rep (0x07);
	G.bROM[1] = true;
	G.ROM[1][0x100] = 0x0102030405060708ULL;
	G.PC = 0x8000;
	G.SP = 0xBF00;
	G.IM = 1;
	S->SetModel (Model48K);
	pError = S->LoadSpec256 (&G);
	chk ("128K: el juego pasa al Spec256 128K", pError == 0 && S->GetModel () == ModelSpec256_128 && S->IsSpec256Game ());
	run (2);
	chk ("128K: el banco 3 en C000, con sus colores", S->GetSpec256BankPlanes (5, 0) == PlanesOf (C3));
	chk ("128K: la ROM 0, con los suyos", S->GetSpec256BankPlanes (5, 1) == 0x0102030405060708ULL);
	chk ("128K: el banco 7 en C000", S->GetSpec256BankPlanes (7, 0) == PlanesOf (C3) && S->GetSpec256Planes (0xC000) == PlanesOf (C3));
	chk ("128K: la imagen, de la pantalla del banco 7", pPaper[0] == Pal (0x21) && pPaper[7] == Pal (0x28));
	chk ("depurador: los planos de una dirección y de un banco",
	     S->DebugPlanePeek (0, -1, 0xC000) == (uint8_t) PlanesOf (C3) && S->DebugPlanePeek (7, 7, 0) == (uint8_t) (PlanesOf (C3) >> 56)
	     && S->DebugPlanePeek (3, 5, 1) == 0x05 && S->DebugPlanePeek (0, 8, 0) == 0xFF);
	char Json[2048];
	S->DebugJSON (Json, sizeof Json);
	chk ("depurador: el estado dice que hay planos", strstr (Json, "\"s256\":1") != 0);

	// F8: el .256 de ahora, y otra vez lo mismo
	static u8 Out[SPEC256_256_SIZE];
	static TSpec256Game G2;
	chk ("F8: el .256 (SaveState 3)", S->SaveState (3, Out, sizeof Out) == SPEC256_256_SIZE);
	pError = Spec256Load256 (Out, sizeof Out, &G2);
	chk ("F8: con la paginación, los registros y los planos de ahora",
	     pError == 0 && G2.b128K && G2.nPort7FFD == 0x1F && G2.Planes[7][0] == PlanesOf (C3) && G2.Mem[7][0] == 0xFF
	     && G2.PC == S->m_CPU.getRegPC () && G2.SP == S->m_CPU.getRegSP () && G2.Planes[5][1] == 0x0102030405060708ULL);
	chk ("F8: sin un juego, nada", (S->Reset (), S->SaveState (3, Out, sizeof Out) == 0));
	S->DebugJSON (Json, sizeof Json);
	chk ("depurador: sin el juego, ni planos", strstr (Json, "s256") == 0 && S->DebugPlanePeek (0, -1, 0x4000) == 0xFF);
}

int main (void)
{
	TestClassic ();
	Test128Classic ();
	Test256 ();
	TestEZX ();
	TestSave ();
	TestK256 ();
	TestVideo ();
	S = new CSpectrum (&kb, &tape);
	TestMachine ();
	printf (fails == 0 ? "todo OK\n" : "%d FALLOS\n", fails);
	return fails != 0;
}
