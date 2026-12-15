//
// spec256file.cpp - Los juegos de Spec256: el .256 y el paquete clásico
// (ver spec256file.h)
//
// ZXMetalCircle
//
#include "spec256file.h"
#include "sha256.h"
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

#ifndef N_
#define N_(text)	(text)		// (como en i18n.h: se traduce donde se use, con T)
#endif

// La paleta de SPEC256.EXE v1.2 (6 bits por componente, de la paleta VGA del
// programa), escalada a 8 bits: round (v * 255 / 63)
#define S(v)	((uint8_t) (((v) * 510 + 63) / 126))
const uint8_t Spec256Palette[256][3] =
{
	{S( 0), S( 0), S( 0)}, {S( 0), S( 0), S(38)}, {S( 5), S(11), S(42)}, {S(13), S(24), S(46)},	// 00
	{S(22), S(36), S(50)}, {S(32), S(47), S(54)}, {S(44), S(56), S(58)}, {S(57), S(63), S(63)},	// 04
	{S(45), S( 0), S( 0)}, {S(47), S( 5), S( 5)}, {S(50), S(12), S(12)}, {S(52), S(20), S(20)},	// 08
	{S(55), S(29), S(29)}, {S(57), S(38), S(38)}, {S(60), S(48), S(48)}, {S(63), S(59), S(59)},	// 0C
	{S( 0), S(13), S( 8)}, {S( 1), S(20), S(14)}, {S( 5), S(27), S(20)}, {S(11), S(34), S(28)},	// 10
	{S(19), S(41), S(35)}, {S(28), S(48), S(44)}, {S(39), S(55), S(52)}, {S(52), S(63), S(61)},	// 14
	{S(63), S(18), S( 0)}, {S(63), S(29), S( 7)}, {S(63), S(39), S(15)}, {S(63), S(47), S(24)},	// 18
	{S(63), S(54), S(32)}, {S(63), S(58), S(41)}, {S(63), S(61), S(49)}, {S(63), S(63), S(58)},	// 1C
	{S(25), S(10), S( 0)}, {S(30), S(14), S( 2)}, {S(35), S(19), S( 8)}, {S(41), S(25), S(14)},	// 20
	{S(46), S(32), S(22)}, {S(52), S(39), S(31)}, {S(57), S(47), S(41)}, {S(63), S(57), S(53)},	// 24
	{S(31), S( 0), S(18)}, {S(35), S( 4), S(22)}, {S(40), S(10), S(28)}, {S(44), S(18), S(34)},	// 28
	{S(49), S(27), S(40)}, {S(53), S(38), S(47)}, {S(58), S(50), S(55)}, {S(63), S(63), S(63)},	// 2C
	{S( 2), S( 8), S(28)}, {S( 6), S(12), S(33)}, {S(11), S(17), S(38)}, {S(18), S(24), S(43)},	// 30
	{S(25), S(31), S(48)}, {S(34), S(39), S(53)}, {S(44), S(47), S(58)}, {S(55), S(57), S(63)},	// 34
	{S(12), S(31), S( 8)}, {S(16), S(35), S( 7)}, {S(20), S(40), S( 7)}, {S(26), S(44), S( 6)},	// 38
	{S(33), S(49), S( 5)}, {S(42), S(53), S( 3)}, {S(51), S(58), S( 1)}, {S(63), S(63), S( 0)},	// 3C
	{S(48), S( 0), S( 0)}, {S(43), S( 5), S( 0)}, {S(46), S(12), S( 0)}, {S(49), S(20), S( 0)},	// 40
	{S(53), S(30), S( 0)}, {S(56), S(40), S( 0)}, {S(59), S(51), S( 0)}, {S(63), S(63), S( 0)},	// 44
	{S(18), S(18), S(12)}, {S(24), S(24), S(17)}, {S(30), S(30), S(22)}, {S(37), S(37), S(28)},	// 48
	{S(43), S(43), S(34)}, {S(50), S(50), S(40)}, {S(56), S(56), S(47)}, {S(63), S(63), S(54)},	// 4C
	{S( 0), S( 0), S( 0)}, {S(16), S(16), S(16)}, {S(24), S(24), S(24)}, {S(31), S(31), S(31)},	// 50
	{S(39), S(39), S(39)}, {S(46), S(46), S(46)}, {S(54), S(54), S(54)}, {S(62), S(62), S(62)},	// 54
	{S(40), S(27), S(21)}, {S(43), S(31), S(24)}, {S(46), S(35), S(27)}, {S(49), S(40), S(30)},	// 58
	{S(53), S(45), S(34)}, {S(56), S(49), S(38)}, {S(59), S(54), S(42)}, {S(63), S(59), S(46)},	// 5C
	{S( 0), S(42), S(50)}, {S( 5), S(44), S(51)}, {S(12), S(46), S(53)}, {S(19), S(49), S(55)},	// 60
	{S(26), S(51), S(56)}, {S(34), S(54), S(58)}, {S(43), S(57), S(60)}, {S(52), S(60), S(62)},	// 64
	{S( 0), S(52), S( 0)}, {S( 5), S(53), S( 5)}, {S(11), S(55), S(11)}, {S(18), S(56), S(18)},	// 68
	{S(25), S(58), S(25)}, {S(32), S(59), S(32)}, {S(40), S(61), S(40)}, {S(48), S(63), S(48)},	// 6C
	{S(19), S(19), S(25)}, {S(23), S(23), S(30)}, {S(28), S(28), S(35)}, {S(34), S(34), S(41)},	// 70
	{S(39), S(39), S(46)}, {S(45), S(45), S(52)}, {S(50), S(50), S(57)}, {S(57), S(57), S(63)},	// 74
	{S(34), S(32), S( 0)}, {S(38), S(36), S( 3)}, {S(42), S(40), S( 8)}, {S(46), S(44), S(14)},	// 78
	{S(50), S(48), S(20)}, {S(54), S(53), S(28)}, {S(58), S(57), S(36)}, {S(63), S(62), S(46)},	// 7C
	{S(13), S(21), S(21)}, {S(14), S(27), S(27)}, {S(14), S(33), S(33)}, {S(14), S(39), S(39)},	// 80
	{S(12), S(45), S(45)}, {S( 9), S(51), S(51)}, {S( 5), S(57), S(57)}, {S( 1), S(63), S(63)},	// 84
	{S( 0), S( 0), S( 0)}, {S( 0), S( 0), S( 6)}, {S( 0), S( 0), S(13)}, {S( 0), S( 0), S(19)},	// 88
	{S( 0), S( 0), S(26)}, {S( 0), S( 0), S(33)}, {S( 0), S( 0), S(40)}, {S( 0), S( 0), S(47)},	// 8C
	{S( 0), S( 0), S( 0)}, {S( 6), S( 0), S( 0)}, {S(13), S( 0), S( 0)}, {S(19), S( 0), S( 0)},	// 90
	{S(26), S( 0), S( 0)}, {S(33), S( 0), S( 0)}, {S(40), S( 0), S( 0)}, {S(47), S( 0), S( 0)},	// 94
	{S( 0), S( 0), S( 0)}, {S( 6), S( 0), S( 6)}, {S(13), S( 0), S(13)}, {S(19), S( 0), S(19)},	// 98
	{S(26), S( 0), S(26)}, {S(33), S( 0), S(33)}, {S(40), S( 0), S(40)}, {S(47), S( 0), S(47)},	// 9C
	{S( 0), S( 0), S( 0)}, {S( 0), S( 6), S( 0)}, {S( 0), S(13), S( 0)}, {S( 0), S(19), S( 0)},	// A0
	{S( 0), S(26), S( 0)}, {S( 0), S(33), S( 0)}, {S( 0), S(40), S( 0)}, {S( 0), S(47), S( 0)},	// A4
	{S( 0), S( 0), S( 0)}, {S( 0), S( 6), S( 6)}, {S( 0), S(13), S(13)}, {S( 0), S(19), S(19)},	// A8
	{S( 0), S(26), S(26)}, {S( 0), S(33), S(33)}, {S( 0), S(40), S(40)}, {S( 0), S(47), S(47)},	// AC
	{S( 0), S( 0), S( 0)}, {S( 6), S( 6), S( 0)}, {S(13), S(13), S( 0)}, {S(19), S(19), S( 0)},	// B0
	{S(26), S(26), S( 0)}, {S(33), S(33), S( 0)}, {S(40), S(40), S( 0)}, {S(47), S(47), S( 0)},	// B4
	{S( 0), S( 0), S( 0)}, {S( 6), S( 6), S( 6)}, {S(13), S(13), S(13)}, {S(19), S(19), S(19)},	// B8
	{S(26), S(26), S(26)}, {S(33), S(33), S(33)}, {S(40), S(40), S(40)}, {S(47), S(47), S(47)},	// BC
	{S( 0), S( 0), S( 0)}, {S( 0), S( 0), S( 0)}, {S( 0), S( 0), S( 0)}, {S( 0), S( 0), S( 0)},	// C0
	{S( 0), S( 0), S( 0)}, {S( 0), S( 0), S( 0)}, {S( 0), S( 0), S( 0)}, {S( 0), S( 0), S( 0)},	// C4
	{S( 0), S( 0), S(15)}, {S( 0), S( 0), S(21)}, {S( 0), S( 0), S(28)}, {S( 0), S( 0), S(35)},	// C8
	{S( 0), S( 0), S(42)}, {S( 0), S( 0), S(49)}, {S( 0), S( 0), S(56)}, {S( 0), S( 0), S(63)},	// CC
	{S(15), S( 0), S( 0)}, {S(21), S( 0), S( 0)}, {S(28), S( 0), S( 0)}, {S(35), S( 0), S( 0)},	// D0
	{S(42), S( 0), S( 0)}, {S(49), S( 0), S( 0)}, {S(56), S( 0), S( 0)}, {S(63), S( 0), S( 0)},	// D4
	{S(15), S( 0), S(15)}, {S(21), S( 0), S(21)}, {S(28), S( 0), S(28)}, {S(35), S( 0), S(35)},	// D8
	{S(42), S( 0), S(42)}, {S(49), S( 0), S(49)}, {S(56), S( 0), S(56)}, {S(63), S( 0), S(63)},	// DC
	{S( 0), S(15), S( 0)}, {S( 0), S(21), S( 0)}, {S( 0), S(28), S( 0)}, {S( 0), S(35), S( 0)},	// E0
	{S( 0), S(42), S( 0)}, {S( 0), S(49), S( 0)}, {S( 0), S(56), S( 0)}, {S( 0), S(63), S( 0)},	// E4
	{S( 0), S( 0), S( 0)}, {S( 0), S( 8), S( 8)}, {S( 0), S(17), S(17)}, {S( 0), S(26), S(26)},	// E8
	{S( 0), S(35), S(35)}, {S( 0), S(44), S(44)}, {S( 0), S(54), S(54)}, {S( 0), S(63), S(63)},	// EC
	{S(15), S(15), S( 0)}, {S(21), S(21), S( 0)}, {S(28), S(28), S( 0)}, {S(35), S(35), S( 0)},	// F0
	{S(42), S(42), S( 0)}, {S(49), S(49), S( 0)}, {S(56), S(56), S( 0)}, {S(63), S(63), S( 0)},	// F4
	{S(15), S(15), S(15)}, {S(21), S(21), S(21)}, {S(28), S(28), S(28)}, {S(35), S(35), S(35)},	// F8
	{S(42), S(42), S(42)}, {S(49), S(49), S(49)}, {S(56), S(56), S(56)}, {S(63), S(63), S(63)},	// FC
};
#undef S

// El .256 de Alberto Conde: por cada dirección de los 8 bancos de 128K, los
// 8 bytes de los planos y el del Z80; luego los registros, el 7FFD, la mezcla
// del .CFG, el fondo y los bloques con nombre (siempre en el mismo sitio)
#define MEM_BYTES	(131072 * 9)
#define REGS_AT		MEM_BYTES			// 28 bytes
#define PORT_AT		(MEM_BYTES + 28)
#define CFG_AT		(MEM_BYTES + 29)		// 3 bytes
#define BG_AT		(MEM_BYTES + 32)
#define BG_END		(BG_AT + SPEC256_BG_PIXELS)
#define BGX_AT		BG_END				// 'BGX1', fondos, nº de reglas...
#define BGX_BACKS	(BGX_AT + 8)			// B01-B03
#define BGX_RULES	(BGX_BACKS + 3 * SPEC256_BG_PIXELS)	// 8 reglas de 64 bytes
#define BGX_END		(BGX_RULES + 8 * 64)
#define GRX_AT		BGX_END				// 'GRX1' + 768 x 8
#define GRX_END		(GRX_AT + 4 + 0x300 * 8)
#define RUL_AT		GRX_END				// 'RUL1', 72 bytes
#define RUL_END		(RUL_AT + 72)
#define AYS_AT		RUL_END				// 'AYS1', 21 bytes
#define AYS_END		(AYS_AT + 21)
#define CRD_AT		AYS_END				// 'CRD1' + 2 x 32
#define CRD_END		(CRD_AT + 4 + 64)
#define OPT_AT		CRD_END				// 'OPT1', 256 bytes
#define OPT_END		(OPT_AT + 256)
#define CORE_LEVEL	1				// el nivel de OPT1 que entendemos

// RUL1: las banderas
#define RUL_DOS		0x01
#define RUL_MONO	0x02
#define RUL_HOLD	0x04
#define RUL_ISSUE2	0x08
#define RUL_KEEPF	0x10
#define RUL_ATTRHIDE	0x20

bool Spec256Is256 (unsigned nSize)
{
	return nSize >= BG_AT && nSize <= OPT_END;
}

static void Defaults (TSpec256Game *pGame)
{
	memset (pGame->Mem, 0, sizeof pGame->Mem);
	memset (pGame->Planes, 0, sizeof pGame->Planes);
	pGame->bROMFont = false;
	pGame->AF = pGame->BC = pGame->DE = pGame->HL = 0;
	pGame->AF2 = pGame->BC2 = pGame->DE2 = pGame->HL2 = 0;
	pGame->IX = pGame->IY = 0;
	pGame->SP = 0xFFFF;
	pGame->PC = 0;
	pGame->I = pGame->R = pGame->IM = pGame->nBorder = 0;
	pGame->bIFF1 = pGame->bIFF2 = false;
	// sin .CFG, lo de EmuZWin: los 64 de arriba, con la tinta
	pGame->nUp = 64;
	pGame->nDown = 0;
	pGame->bBrightInMix = pGame->bUpMixPaper = pGame->bDownMixPaper = false;
	pGame->bBkOverFF = false;
	pGame->bBackground = false;
	pGame->nBackgrounds = 0;
	pGame->nBGDefault = 0;
	pGame->nBGRules = 0;
	pGame->bDOS = pGame->bMono = pGame->bAttrHide = false;
	pGame->bIssue2 = pGame->bKeepF = pGame->bHoldData = false;
	pGame->nRules = 0;
	pGame->nMaster = 0;
	pGame->bPalette = false;
	pGame->bAY = false;
	pGame->nAYSelected = 0;
	memset (pGame->AYRegs, 0, sizeof pGame->AYRegs);
	memset (pGame->Credit, 0, sizeof pGame->Credit);
	pGame->bNewer = false;
}

static uint16_t Word (const uint8_t *p)
{
	return p[0] | (p[1] << 8);
}

static uint32_t Long (const uint8_t *p)
{
	return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t) p[3] << 24);
}

// 8 bytes de color (uno por píxel: el k, el del bit k) -> 8 planos (el byte
// p, el bit p de cada color)
static uint64_t Transpose (const uint8_t *pColor)
{
	uint64_t n = 0;
	for (unsigned p = 0; p < 8; p++)
	{
		unsigned b = 0;
		for (unsigned k = 0; k < 8; k++)
		{
			b |= ((pColor[k] >> p) & 1) << k;
		}
		n |= (uint64_t) b << (p * 8);
	}
	return n;
}

// El color del píxel del bit k de unos planos
static uint8_t ColorOf (uint64_t nPlanes, unsigned k)
{
	uint8_t v = 0;
	for (unsigned p = 0; p < 8; p++)
	{
		v |= ((nPlanes >> (p * 8 + k)) & 1) << p;
	}
	return v;
}

static uint64_t WithColor (uint64_t nPlanes, unsigned k, uint8_t v)
{
	for (unsigned p = 0; p < 8; p++)
	{
		uint64_t nBit = 1ULL << (p * 8 + k);
		nPlanes = (v >> p) & 1 ? nPlanes | nBit : nPlanes & ~nBit;
	}
	return nPlanes;
}

static uint64_t Rep (uint8_t b)
{
	return b * 0x0101010101010101ULL;
}

// Los 3 bytes de la mezcla (.CFG): con el bit 7 del tercero, valen; sin él,
// los de EmuZWin
static void SetMix (TSpec256Game *pGame, uint8_t nUp, uint8_t nDown, uint8_t nFlags)
{
	if (!(nFlags & 0x80))
	{
		return;
	}
	pGame->nUp = nUp;
	pGame->nDown = nDown;
	pGame->bBrightInMix = (nFlags & 0x01) != 0;
	pGame->bUpMixPaper = (nFlags & 0x02) != 0;
	pGame->bDownMixPaper = (nFlags & 0x04) != 0;
	pGame->bBkOverFF = (nFlags & 0x08) != 0;
}

// El texto de los créditos: sin los espacios de los lados, en ASCII
static void SetCredit (char *pOut, const uint8_t *pIn, unsigned nIn)
{
	unsigned nFirst = 0, nLast = nIn;
	while (nFirst < nIn && pIn[nFirst] == ' ')
	{
		nFirst++;
	}
	while (nLast > nFirst && (pIn[nLast - 1] == ' ' || pIn[nLast - 1] == '\0'))
	{
		nLast--;
	}
	unsigned n = 0;
	for (unsigned i = nFirst; i < nLast && n < 32; i++)
	{
		pOut[n++] = pIn[i] >= 0x20 && pIn[i] < 0x7F ? (char) pIn[i] : '?';
	}
	pOut[n] = '\0';
}

// Una dirección física de los 8 bancos (BGX1) en el 48K (bancos 5, 2 y 0)
static bool MapPhysical (uint32_t nPhys, uint16_t *pAddr)
{
	static const int Slot[8] = {3, -1, 2, -1, -1, 1, -1, -1};
	int s = Slot[(nPhys >> 14) & 7];
	if (s < 0 || nPhys >= 0x20000)
	{
		return false;
	}
	*pAddr = (uint16_t) (s * 0x4000 + (nPhys & 0x3FFF));
	return true;
}

const char *Spec256Load256 (const uint8_t *pData, unsigned nSize, TSpec256Game *pGame)
{
	if (!Spec256Is256 (nSize))
	{
		return N_("No es un juego de Spec256 (.256)");
	}
	Defaults (pGame);

	// solo el 48K: la paginación bloqueada (bit 5 del 7FFD)
	uint8_t nPort = pData[PORT_AT];
	if (!(nPort & 0x20))
	{
		return N_("Spec256: los juegos de 128K, todavía no");
	}

	// la RAM: los bancos 5, 2 y 0
	static const unsigned Banks[3] = {5, 2, 0};
	for (unsigned s = 0; s < 3; s++)
	{
		const uint8_t *p = pData + Banks[s] * 0x4000 * 9;
		for (unsigned o = 0; o < 0x4000; o++, p += 9)
		{
			uint64_t n = 0;
			for (unsigned i = 0; i < 8; i++)
			{
				n |= (uint64_t) p[i] << (i * 8);
			}
			pGame->Planes[s * 0x4000 + o] = n;
			pGame->Mem[s * 0x4000 + o] = p[8];
		}
	}

	// los registros, en el orden del core
	const uint8_t *r = pData + REGS_AT;
	pGame->AF = Word (r + 0);
	pGame->AF2 = Word (r + 2);
	pGame->I = r[4];
	pGame->R = r[5];
	pGame->SP = Word (r + 6);
	pGame->PC = Word (r + 8);
	pGame->BC = Word (r + 10);
	pGame->DE = Word (r + 12);
	pGame->HL = Word (r + 14);
	pGame->IX = Word (r + 16);
	pGame->BC2 = Word (r + 18);
	pGame->DE2 = Word (r + 20);
	pGame->HL2 = Word (r + 22);
	pGame->IY = Word (r + 24);
	pGame->bIFF1 = (r[26] & 0x08) != 0;
	pGame->bIFF2 = (r[26] & 0x04) != 0;
	pGame->IM = r[26] & 0x03;
	pGame->nBorder = r[27] & 0x07;

	SetMix (pGame, pData[CFG_AT], pData[CFG_AT + 1], pData[CFG_AT + 2]);

	// el fondo, y con BGX1, otros tres y las reglas que los eligen
	if (nSize >= BG_END)
	{
		memcpy (pGame->Background[0], pData + BG_AT, SPEC256_BG_PIXELS);
		pGame->bBackground = true;
		pGame->nBackgrounds = 1;
	}
	if (   nSize >= BGX_END && memcmp (pData + BGX_AT, "BGX1", 4) == 0
	    && pData[BGX_AT + 4] <= 4 && pData[BGX_AT + 5] <= 8)
	{
		for (unsigned b = 1; b < 4; b++)
		{
			memcpy (pGame->Background[b], pData + BGX_BACKS + (b - 1) * SPEC256_BG_PIXELS, SPEC256_BG_PIXELS);
		}
		pGame->nBackgrounds = 4;
		// (el 4, transparente: en el .256 no hay más de 4)
		uint8_t nDefault = pData[BGX_AT + 6];
		pGame->nBGDefault = nDefault == 255 ? SPEC256_BG_HOLD : nDefault >= 4 ? SPEC256_MAX_BG : nDefault;
		pGame->nBGRules = pData[BGX_AT + 5];
		for (unsigned i = 0; i < pGame->nBGRules; i++)
		{
			const uint8_t *q = pData + BGX_RULES + i * 64;
			TSpec256BGRule &R = pGame->BGRules[i];
			R.nAction = q[0] == 255 ? SPEC256_BG_HOLD : q[0] >= 4 ? SPEC256_MAX_BG : q[0];
			for (unsigned t = 0; t < 2; t++)
			{
				const uint8_t *e = q + 2 + t * 16;
				TSpec256BGTest &T = R.Test[t];
				T.bMapped = MapPhysical (e[0] | (e[1] << 8) | (e[2] << 16), &T.nAddr);
				T.nMode = e[3] >> 4;
				T.nWidth = e[3] & 0x0F;
				if (T.nWidth < 1 || T.nWidth > 4)
				{
					T.nWidth = 1;
				}
				T.nMask = Long (e + 4);
				T.nExpected = Long (e + 8);
				T.nInitial = Long (e + 12);
			}
		}
	}

	if (nSize >= GRX_END && memcmp (pData + GRX_AT, "GRX1", 4) == 0)
	{
		const uint8_t *p = pData + GRX_AT + 4;
		for (unsigned a = 0; a < 0x300; a++, p += 8)
		{
			uint64_t n = 0;
			for (unsigned i = 0; i < 8; i++)
			{
				n |= (uint64_t) p[i] << (i * 8);
			}
			pGame->ROMFont[a] = n;
		}
		pGame->bROMFont = true;
	}

	if (nSize >= RUL_END && memcmp (pData + RUL_AT, "RUL1", 4) == 0 && pData[RUL_AT + 4] == 1)
	{
		uint8_t nFlags = pData[RUL_AT + 5];
		pGame->bDOS = (nFlags & RUL_DOS) != 0;
		pGame->bMono = (nFlags & RUL_MONO) != 0;
		pGame->bHoldData = (nFlags & RUL_HOLD) != 0;
		pGame->bIssue2 = (nFlags & RUL_ISSUE2) != 0;
		pGame->bKeepF = (nFlags & RUL_KEEPF) != 0;
		pGame->bAttrHide = (nFlags & RUL_ATTRHIDE) != 0;
		unsigned nCount = pData[RUL_AT + 6];
		for (unsigned i = 0; i < nCount && i < 8; i++)
		{
			const uint8_t *q = pData + RUL_AT + 8 + i * 8;
			if (!(q[4] & 1))
			{
				continue;
			}
			if (q[4] & 4)
			{
				if (pGame->nMaster < SPEC256_MAX_MASTER)
				{
					TSpec256MasterRule &M = pGame->Master[pGame->nMaster++];
					M.nFrom = (uint16_t) ((q[0] << 8) | q[6]);
					M.nTo = (uint16_t) ((q[1] << 8) | q[7]);
					M.nOp = q[2];
					M.nMask = q[3];
					M.nValue = q[5];
				}
			}
			else if (pGame->nRules < SPEC256_MAX_RULES)
			{
				TSpec256Rule &R = pGame->Rules[pGame->nRules++];
				R.nLo = q[0];
				R.nHi = q[1];
				R.nOp = q[2];
				R.nMask = q[3];
				R.bNegate = (q[4] & 2) != 0;
				R.nXor = q[5];
			}
		}
	}

	if (nSize >= AYS_END && memcmp (pData + AYS_AT, "AYS1", 4) == 0)
	{
		pGame->bAY = true;
		pGame->nAYSelected = pData[AYS_AT + 4];
		memcpy (pGame->AYRegs, pData + AYS_AT + 5, 16);
	}

	if (nSize >= CRD_END && memcmp (pData + CRD_AT, "CRD1", 4) == 0)
	{
		SetCredit (pGame->Credit[0], pData + CRD_AT + 4, 32);
		SetCredit (pGame->Credit[1], pData + CRD_AT + 4 + 32, 32);
	}

	if (nSize >= OPT_END && memcmp (pData + OPT_AT, "OPT1", 4) == 0)
	{
		pGame->bNewer = pData[OPT_AT + 4] > CORE_LEVEL;
	}

	return 0;
}

unsigned Spec256SelectBackground (const TSpec256BGRule *pRules, unsigned nRules, uint8_t nDefault,
				  unsigned nSelected, TSpec256ReadMem *pRead, void *pParam)
{
	unsigned nAction = nDefault;
	for (unsigned i = 0; i < nRules; i++)
	{
		bool bAll = true;
		for (unsigned t = 0; t < 2 && bAll; t++)
		{
			const TSpec256BGTest &T = pRules[i].Test[t];
			if (T.nMode == 0)
			{
				continue;
			}
			uint32_t nValue = T.nInitial;
			if (T.bMapped)
			{
				nValue = 0;
				for (unsigned b = 0; b < T.nWidth; b++)
				{
					uint16_t a = (uint16_t) (T.nAddr + b);
					nValue |= (uint32_t) (a >= 0x4000 ? pRead (a, pParam) : 0) << (8 * b);
				}
			}
			uint32_t nActual = nValue & T.nMask, nWanted = T.nExpected & T.nMask;
			switch (T.nMode)
			{
			case 1:	bAll = nActual == nWanted;	break;
			case 2:	bAll = nActual != nWanted;	break;
			case 3:	bAll = nActual < nWanted;	break;
			case 4:	bAll = nActual >= nWanted;	break;
			default: bAll = false;			break;
			}
		}
		if (bAll)
		{
			nAction = pRules[i].nAction;
			break;
		}
	}
	return nAction == SPEC256_BG_HOLD || nAction > SPEC256_MAX_BG ? nSelected : nAction;
}

// ---------------------------------------------------------------------------
// El paquete clásico

// Lo que cada juego conocido necesita además de sus colores (de
// tools/spec256_games.ini de SPEC256_MISTER y GAME_FIXES de spec256.py de
// karabas-go-tools): por el principio del SHA-256 de su .GFX. Las reglas de
// fondos son las rutinas de fondos de SPEC256.EXE con el juego de cada una
// como las lee karabas-go-tools (DOS_ROUTINES y DOS_GAMES: probado en la placa;
// la tabla de SPEC256_MISTER las tiene corridas). Su forma: «el de por defecto
// | fondo:condición[;condición] | ...» con condición «dirección,bytes,eq|ne|lt|ge,
// valor[,máscara]» (todo en hexadecimal); fondo 4: ninguno; 255: el que hay.
// Knight Lore va sin el xor=FF de MiSTer en su segunda ventana: con él, la
// tinta del atributo llena las celdas alrededor de los sprites (Mini G)
struct TKnownGame
{
	const char *pSHA;
	const char *pName;
	const char *pCredit;
	bool bDOS;			// los de Spec256 de DOS: DOS, mono, fondos por reglas
	const char *pRules;		// «F2-FF op!=A6 xor=FF; ...»
	const char *pMaster;		// «D7B3-D7FC 00=2F; ...»
	const char *pToInk;		// direcciones que pasan a C0 + brillo (la tinta)
	const char *pPatches;		// «B085=04; ...»: bytes del Z80
	const char *pDecolour;		// direcciones sin color
	int nTransparent;		// el índice que en el papel pasa a 0 (-1: ninguno)
	int nBkOverFF;			// -1: el del .CFG
	int nPortFE;			// 2: Issue 2
	bool bHoldData;
	const char *pBGRules;
};

static const TKnownGame KnownGames[] =
{
	{"64b69dbbe5ada358", "Army Moves (Part 1)", "Spec256 DOS: David Goti", true, nullptr, nullptr, nullptr, nullptr, nullptr, -1, -1, 0, true, "0|1:CC1C,2,eq,0"},
	{"5b3902298130ff81", "Army Moves (Part 2)", "Spec256 DOS: David Goti", true, nullptr, nullptr, nullptr, nullptr, nullptr, -1, -1, 0, true, "1|2:CBF4,1,lt,8|0:CBF4,1,lt,14"},
	{"f412073d373eb1d0", "Cybernoid", "Spec256 DOS: Alberto Rodriguez", true, nullptr, nullptr, nullptr, nullptr, nullptr, -1, -1, 0, false, "0"},
	{"c6b2361d1da2e257", "Game Over (Part 1)", "Spec256 DOS: David Goti", true, nullptr, nullptr, nullptr, nullptr, nullptr, -1, -1, 0, false, "0|1:5800,1,eq,7"},
	{"4a7820b89e455b22", "Game Over (Part 2)", "Spec256 DOS: David Goti", true, nullptr, nullptr, nullptr, nullptr, nullptr, -1, -1, 0, false, "1|1:5800,1,eq,7|0:BEB2,1,lt,5"},
	{"2cb748344ce97515", "Jetpac", "Spec256 DOS: David Goti", true, nullptr, nullptr, "7C65-7E08", nullptr, nullptr, -1, -1, 0, false, "0"},
	{"8143a1ca795f7d03", "Knight Lore", "Spec256 DOS: Inigo Ayo", true, "F1; F2-FF op!=A6", "D7B3-D7FC 00=2F", nullptr, nullptr, nullptr, -1, -1, 0, false, "1|4:4000,4,eq,0;4020,4,eq,F87CC007|3:4000,4,eq,0;4010,2,eq,4040|0:4000,4,eq,0;4040,2,eq,2FF|4:4000,4,eq,0|2:4000,4,eq,FC000000"},
	{"4e2bd8cc07a4f955", "Phantis (Part 1)", "Spec256 DOS: David Goti", true, nullptr, nullptr, nullptr, nullptr, nullptr, -1, -1, 0, false, "0|1:CC02,1,eq,3"},
	{"1a38f8773a4a202d", "Abu Simbel Profanation", "Spec256 DOS: Imanol Zalbidea", true, nullptr, nullptr, nullptr, nullptr, nullptr, -1, -1, 0, false, "0"},
	{"8f568671d4b75fa8", "Sabre Wulf", "Spec256 DOS: Inigo Ayo", true, "F0-FF", "BC17-BC17 00=2F", nullptr, nullptr, nullptr, -1, -1, 0, false, "0"},
	{"9244af650a4fdf7b", "Solomon's Key", "Spec256 DOS: Alberto Rodriguez", true, nullptr, nullptr, nullptr, nullptr, nullptr, -1, -1, 0, false, "0"},
	{"303b283d8e98a55a", "Underwurlde", "Spec256 DOS: David Goti", true, "F0-FF", nullptr, nullptr, nullptr, nullptr, -1, -1, 0, false, "0|2:5802,1,eq,47|255:5AE0,1,eq,7,7|1:5AE0,1,eq,46"},
	{"f44250eeb8c761fc", "Atic Atac", "EmuZWin: Jao Paulo", false, nullptr, nullptr, nullptr, nullptr, nullptr, -1, -1, 0, false, nullptr},
	{"70c9665cd71bfa75", "Booty", "EmuZWin: Ynicky", false, nullptr, nullptr, nullptr, nullptr, nullptr, -1, -1, 0, false, nullptr},
	{"d2445e3a1016f753", "Dizzy - Ultimate Cartoon Adv.", "EmuZWin: Jao Paulo", false, nullptr, nullptr, nullptr, nullptr, nullptr, -1, -1, 0, false, nullptr},
	{"5d13320900ac7f1f", "Into the Eagle's Nest", "EmuZWin: Ynicky", false, nullptr, nullptr, nullptr, nullptr, nullptr, -1, -1, 0, false, nullptr},
	{"d0fb0170c8fc83ff", "Jilly's Farm Vol. 1 - SokoBAArn", "EmuZWin: Ynicky", false, nullptr, nullptr, nullptr, nullptr, nullptr, -1, -1, 0, false, nullptr},
	{"d41a2fd6fe648170", "Lode Runner", "Coloured with EmuZWin", false, nullptr, nullptr, nullptr, nullptr, nullptr, -1, -1, 0, false, nullptr},
	{"42639603e5fd8719", "Renegade", "EmuZWin: Ralf", false, nullptr, nullptr, nullptr, nullptr, nullptr, -1, -1, 0, false, nullptr},
	{"41b51a7520aec297", "Ruff and Reddy", "EmuZWin: Ynicky", false, nullptr, nullptr, nullptr, nullptr, nullptr, -1, -1, 0, false, nullptr},
	{"5e18e53eb0031241", "Scooby-Doo", "EmuZWin: Armando Quaranta", false, "FC; 40-FF op=0A/EF", nullptr, nullptr, nullptr, nullptr, -1, -1, 0, false, nullptr},
	{"db2adff0b0739af5", "That Sinking Feeling", "EmuZWin: Ynicky", false, nullptr, nullptr, nullptr, nullptr, nullptr, -1, 1, 0, false, nullptr},
	{"0f0e6cff9fb42527", "Three Weeks in Paradise", "EmuZWin: Ynicky", false, nullptr, nullptr, nullptr, nullptr, nullptr, -1, -1, 0, false, nullptr},
	{"bb641429e76a9533", "Atom Ant", "EmuZWin: Ynicky", false, nullptr, nullptr, nullptr, nullptr, nullptr, -1, -1, 0, false, nullptr},
	{"e16c1967674fd064", "Bruce Lee", "EmuZWin: Armando Quaranta", false, nullptr, nullptr, nullptr, nullptr, nullptr, 0x07, 1, 0, false, nullptr},
	{"04e1297fb39216c7", "Bubbler", "EmuZWin: MatGubbins", false, "F9-FF", nullptr, nullptr, nullptr, nullptr, -1, -1, 0, false, nullptr},
	{"b3bd8ac8bc8a7d7f", "Everyone's a Wally", "EmuZWin: Ynicky", false, nullptr, nullptr, nullptr, nullptr, nullptr, -1, -1, 0, false, nullptr},
	{"1b0d9bf726299180", "Page & the Curse of the Pharaoh", "EmuZWin: Ynicky", false, nullptr, nullptr, nullptr, nullptr, nullptr, -1, -1, 0, false, nullptr},
	{"9f157b620f8d98ba", "Silkworm", "EmuZWin: Ynicky", false, nullptr, nullptr, nullptr, nullptr, nullptr, -1, -1, 0, false, nullptr},
};

static const TKnownGame *FindKnown (const uint8_t *pGFX, unsigned nGFX)
{
	uint8_t Digest[32];
	SHA256 (pGFX, nGFX, Digest);
	char Hex[17];
	static const char Digits[] = "0123456789abcdef";
	for (unsigned i = 0; i < 8; i++)
	{
		Hex[2 * i] = Digits[Digest[i] >> 4];
		Hex[2 * i + 1] = Digits[Digest[i] & 15];
	}
	Hex[16] = '\0';
	for (const TKnownGame &K : KnownGames)
	{
		if (strcmp (K.pSHA, Hex) == 0)
		{
			return &K;
		}
	}
	return 0;
}

// Lo que se lee de los textos de la tabla y del .CFG
static const char *SkipSpaces (const char *p)
{
	while (*p == ' ' || *p == '\t')
	{
		p++;
	}
	return p;
}

static bool HexNumber (const char **pp, uint32_t *pValue)
{
	const char *p = SkipSpaces (*pp);
	if (!isxdigit ((unsigned char) *p))
	{
		return false;
	}
	*pValue = (uint32_t) strtoul (p, (char **) pp, 16);
	return true;
}

// «F2-FF op!=A6/FF xor=FF» -> una ventana
static bool ParseRule (const char *p, TSpec256Rule *pRule)
{
	uint32_t nLo, nHi;
	if (!HexNumber (&p, &nLo))
	{
		return false;
	}
	nHi = nLo;
	if (*p == '-')
	{
		p++;
		if (!HexNumber (&p, &nHi))
		{
			return false;
		}
	}
	pRule->nLo = (uint8_t) nLo;
	pRule->nHi = (uint8_t) nHi;
	pRule->nOp = pRule->nMask = pRule->nXor = 0;
	pRule->bNegate = false;
	for (;;)
	{
		p = SkipSpaces (p);
		uint32_t v;
		if (strncmp (p, "op!=", 4) == 0 || strncmp (p, "op=", 3) == 0)
		{
			pRule->bNegate = p[2] == '!';
			p += pRule->bNegate ? 4 : 3;
			if (!HexNumber (&p, &v))
			{
				return false;
			}
			pRule->nOp = (uint8_t) v;
			pRule->nMask = 0xFF;
			if (*p == '/')
			{
				p++;
				if (!HexNumber (&p, &v))
				{
					return false;
				}
				pRule->nMask = (uint8_t) v;
			}
		}
		else if (strncmp (p, "xor=", 4) == 0)
		{
			p += 4;
			if (!HexNumber (&p, &v))
			{
				return false;
			}
			pRule->nXor = (uint8_t) v;
		}
		else
		{
			return *p == '\0' || *p == ';';
		}
	}
}

// Las partes de una lista «a; b; c», una a una
static const char *NextItem (const char *p, char *pItem, unsigned nMax)
{
	p = SkipSpaces (p);
	unsigned n = 0;
	while (*p != '\0' && *p != ';')
	{
		if (n + 1 < nMax)
		{
			pItem[n++] = *p;
		}
		p++;
	}
	pItem[n] = '\0';
	return *p == ';' ? p + 1 : p;
}

// «7C65-7E08; 8000» -> desde, hasta
static bool ParseRange (const char *p, uint32_t *pFrom, uint32_t *pTo)
{
	if (!HexNumber (&p, pFrom))
	{
		return false;
	}
	*pTo = *pFrom;
	if (*p == '-')
	{
		p++;
		return HexNumber (&p, pTo);
	}
	return true;
}

// Una condición «CC1C,2,eq,0[,máscara]»
static bool ParseTest (const char *p, TSpec256BGTest *pTest)
{
	uint32_t nAddr, nWidth, nValue, nMask;
	if (!HexNumber (&p, &nAddr) || *p++ != ',' || !HexNumber (&p, &nWidth) || *p++ != ',')
	{
		return false;
	}
	static const char *Ops[] = {"eq", "ne", "lt", "ge"};
	pTest->nMode = 0;
	for (unsigned i = 0; i < 4; i++)
	{
		if (strncmp (p, Ops[i], 2) == 0)
		{
			pTest->nMode = (uint8_t) (i + 1);
		}
	}
	p += 2;
	if (pTest->nMode == 0 || *p++ != ',' || !HexNumber (&p, &nValue) || nWidth < 1 || nWidth > 4)
	{
		return false;
	}
	nMask = nWidth == 4 ? 0xFFFFFFFF : (1U << (8 * nWidth)) - 1;
	if (*p == ',')
	{
		p++;
		if (!HexNumber (&p, &nMask))
		{
			return false;
		}
	}
	pTest->nAddr = (uint16_t) nAddr;
	pTest->bMapped = nAddr >= 0x4000;
	pTest->nWidth = (uint8_t) nWidth;
	pTest->nMask = nMask;
	pTest->nExpected = nValue;
	pTest->nInitial = 0;
	return true;
}

// Las reglas de fondos de la tabla: «defecto|fondo:cond;cond|...»
static void ParseBGRules (const char *p, TSpec256Game *pGame)
{
	uint32_t nDefault;
	if (!HexNumber (&p, &nDefault))
	{
		return;
	}
	pGame->nBGDefault = nDefault == 255 ? SPEC256_BG_HOLD : (uint8_t) nDefault;
	while (*p == '|' && pGame->nBGRules < SPEC256_MAX_BGRULES)
	{
		p++;
		uint32_t nAction;
		char *pEnd;
		nAction = (uint32_t) strtoul (p, &pEnd, 10);		// (el fondo, en decimal)
		p = pEnd;
		if (*p++ != ':')
		{
			return;
		}
		TSpec256BGRule &R = pGame->BGRules[pGame->nBGRules];
		memset (&R, 0, sizeof R);
		R.nAction = nAction == 255 ? SPEC256_BG_HOLD : (uint8_t) nAction;
		for (unsigned t = 0; t < 2; t++)
		{
			char Item[48];
			unsigned n = 0;
			while (*p != '\0' && *p != ';' && *p != '|' && n + 1 < sizeof Item)
			{
				Item[n++] = *p++;
			}
			Item[n] = '\0';
			if (!ParseTest (Item, &R.Test[t]))
			{
				return;
			}
			if (*p != ';')
			{
				break;
			}
			p++;
		}
		pGame->nBGRules++;
	}
}

// El .CFG: líneas nombre=valor (las de los fondos, «NN: ...», aparte)
static bool CFGValue (const uint8_t *pCFG, unsigned nCFG, const char *pName, int *pValue)
{
	unsigned nName = strlen (pName);
	unsigned i = 0;
	while (i < nCFG)
	{
		unsigned nStart = i;
		while (i < nCFG && pCFG[i] != '\n' && pCFG[i] != '\r')
		{
			i++;
		}
		unsigned nEnd = i;
		while (i < nCFG && (pCFG[i] == '\n' || pCFG[i] == '\r'))
		{
			i++;
		}
		while (nStart < nEnd && (pCFG[nStart] == ' ' || pCFG[nStart] == '\t'))
		{
			nStart++;
		}
		if (nEnd - nStart <= nName || memchr (pCFG + nStart, ':', nEnd - nStart) != 0)
		{
			continue;
		}
		bool bSame = true;
		for (unsigned k = 0; k < nName && bSame; k++)
		{
			bSame = tolower (pCFG[nStart + k]) == tolower ((unsigned char) pName[k]);
		}
		unsigned j = nStart + nName;
		while (bSame && j < nEnd && (pCFG[j] == ' ' || pCFG[j] == '\t'))
		{
			j++;
		}
		if (!bSame || j >= nEnd || pCFG[j] != '=')
		{
			continue;
		}
		j++;
		while (j < nEnd && (pCFG[j] == ' ' || pCFG[j] == '\t'))
		{
			j++;
		}
		// un número o un nombre (GFXReader=Normal): -1 si es un nombre
		bool bNegative = j < nEnd && pCFG[j] == '-';
		if (bNegative)
		{
			j++;
		}
		if (j >= nEnd || !isdigit (pCFG[j]))
		{
			*pValue = -1;
			return true;
		}
		int n = 0;
		while (j < nEnd && isdigit (pCFG[j]))
		{
			n = n * 10 + (pCFG[j++] - '0');
		}
		*pValue = bNegative ? -n : n;
		return true;
	}
	return false;
}

// El texto de un valor del .CFG (GFXReader=KnightLore), sin espacios, en
// minúsculas, solo letras y números
static bool CFGText (const uint8_t *pCFG, unsigned nCFG, const char *pName, char *pOut, unsigned nMax)
{
	unsigned nName = strlen (pName);
	for (unsigned i = 0; i + nName < nCFG; i++)
	{
		if ((i == 0 || pCFG[i - 1] == '\n' || pCFG[i - 1] == '\r') && strncasecmp ((const char *) pCFG + i, pName, nName) == 0)
		{
			unsigned j = i + nName;
			while (j < nCFG && (pCFG[j] == ' ' || pCFG[j] == '\t'))
			{
				j++;
			}
			if (j >= nCFG || pCFG[j] != '=')
			{
				continue;
			}
			unsigned n = 0;
			for (j++; j < nCFG && pCFG[j] != '\n' && pCFG[j] != '\r'; j++)
			{
				if (isalnum (pCFG[j]) && n + 1 < nMax)
				{
					pOut[n++] = (char) tolower (pCFG[j]);
				}
			}
			pOut[n] = '\0';
			return true;
		}
	}
	return false;
}

// Las líneas de fondos del .CFG de EmuZWin: «NN: dir [& m1, m2] = b1, b2... [; dir ...]»
// (números en decimal, o en hexadecimal con h). Los fondos que se nombran
// van a pSlots (en el orden en que salen); cada línea, una regla
static unsigned CFGNumber (const char **pp, bool *pOK)
{
	const char *p = SkipSpaces (*pp);
	const char *q = p;
	while (isxdigit ((unsigned char) *q))
	{
		q++;
	}
	bool bHex = *q == 'h' || *q == 'H';
	unsigned n = (unsigned) strtoul (p, (char **) pp, bHex ? 16 : 10);
	if (*pp == p)
	{
		*pOK = false;
	}
	if (bHex)
	{
		(*pp)++;
	}
	return n;
}

static void CFGProbes (const uint8_t *pCFG, unsigned nCFG, TSpec256Game *pGame, unsigned *pSlots, unsigned *pnSlots)
{
	unsigned i = 0;
	while (i < nCFG)
	{
		char Line[160];
		unsigned n = 0;
		while (i < nCFG && pCFG[i] != '\n' && pCFG[i] != '\r')
		{
			if (n + 1 < sizeof Line)
			{
				Line[n++] = (char) pCFG[i];
			}
			i++;
		}
		Line[n] = '\0';
		while (i < nCFG && (pCFG[i] == '\n' || pCFG[i] == '\r'))
		{
			i++;
		}
		const char *p = SkipSpaces (Line);
		if (!isdigit ((unsigned char) *p))
		{
			continue;
		}
		char *pEnd;
		unsigned nBG = (unsigned) strtoul (p, &pEnd, 10);
		if (*pEnd != ':' || pGame->nBGRules >= SPEC256_MAX_BGRULES)
		{
			continue;
		}
		p = pEnd + 1;

		// el fondo: su sitio (los primeros SPEC256_MAX_BG distintos)
		unsigned nSlot = SPEC256_MAX_BG;
		for (unsigned s = 0; s < *pnSlots; s++)
		{
			if (pSlots[s] == nBG)
			{
				nSlot = s;
			}
		}
		if (nSlot == SPEC256_MAX_BG && *pnSlots < SPEC256_MAX_BG)
		{
			nSlot = *pnSlots;
			pSlots[(*pnSlots)++] = nBG;
		}

		TSpec256BGRule &R = pGame->BGRules[pGame->nBGRules];
		memset (&R, 0, sizeof R);
		R.nAction = (uint8_t) nSlot;
		bool bOK = true;
		unsigned nTests = 0;
		while (*SkipSpaces (p) != '\0' && bOK)
		{
			unsigned nAddr = CFGNumber (&p, &bOK);
			uint8_t Masks[4] = {0xFF, 0xFF, 0xFF, 0xFF}, Values[4];
			unsigned nMasks = 0, nValues = 0;
			p = SkipSpaces (p);
			if (*p == '&')
			{
				p++;
				do
				{
					if (nMasks < 4)
					{
						Masks[nMasks] = (uint8_t) CFGNumber (&p, &bOK);
					}
					nMasks++;
					p = SkipSpaces (p);
				}
				while (*p == ',' && p++);
			}
			p = SkipSpaces (p);
			if (*p++ != '=')
			{
				bOK = false;
				break;
			}
			do
			{
				if (nValues < 4)
				{
					Values[nValues] = (uint8_t) CFGNumber (&p, &bOK);
				}
				nValues++;
				p = SkipSpaces (p);
			}
			while (*p == ',' && p++);
			if (nValues > 4 || nTests >= 2 || (nMasks != 0 && nMasks != nValues))
			{
				bOK = false;
				break;
			}
			TSpec256BGTest &T = R.Test[nTests++];
			T.nAddr = (uint16_t) nAddr;
			T.bMapped = nAddr >= 0x4000 && nAddr <= 0xFFFF;
			T.nMode = 1;
			T.nWidth = (uint8_t) nValues;
			T.nMask = T.nExpected = T.nInitial = 0;
			for (unsigned b = 0; b < nValues; b++)
			{
				T.nMask |= (uint32_t) Masks[b] << (8 * b);
				T.nExpected |= (uint32_t) Values[b] << (8 * b);
			}
			p = SkipSpaces (p);
			if (*p == ';')
			{
				p++;
			}
		}
		if (bOK && nTests > 0)
		{
			pGame->nBGRules++;
		}
	}
}

// Las tablas de 256 bytes que solo reordenan bits (cada bit de la salida es
// un bit de la entrada, negado o no, o fijo; y no todo igual): leídas por
// cada plano con su dirección conservan el color (spec256_rules.py, wiring)
static bool IsWiring (const uint8_t *pTable)
{
	bool bAllSame = true;
	for (unsigned i = 1; i < 256 && bAllSame; i++)
	{
		bAllSame = pTable[i] == pTable[0];
	}
	if (bAllSame)
	{
		return false;
	}
	for (unsigned k = 0; k < 8; k++)
	{
		bool bConst = true;
		for (unsigned i = 1; i < 256 && bConst; i++)
		{
			bConst = ((pTable[i] >> k) & 1) == ((pTable[0] >> k) & 1);
		}
		if (bConst)
		{
			continue;
		}
		bool bFound = false;
		for (unsigned j = 0; j < 8 && !bFound; j++)
		{
			bool bSame = true, bNeg = true;
			for (unsigned i = 0; i < 256 && (bSame || bNeg); i++)
			{
				unsigned o = (pTable[i] >> k) & 1, s = (i >> j) & 1;
				bSame = bSame && o == s;
				bNeg = bNeg && o != s;
			}
			bFound = bSame || bNeg;
		}
		if (!bFound)
		{
			return false;
		}
	}
	return true;
}

// ¿La regla de cualquier código rRule ya cubre estas páginas?
static bool Covered (const TSpec256Rule &R, const TSpec256Game *pGame)
{
	for (unsigned i = 0; i < pGame->nRules; i++)
	{
		const TSpec256Rule &O = pGame->Rules[i];
		if (O.nMask == 0 && O.nLo <= R.nLo && R.nHi <= O.nHi)
		{
			return true;
		}
	}
	return false;
}

static void AddRule (TSpec256Game *pGame, const TSpec256Rule &R)
{
	if (pGame->nRules < SPEC256_MAX_RULES && !Covered (R, pGame))
	{
		pGame->Rules[pGame->nRules++] = R;
	}
}

// Las tablas de la memoria sin color: una ventana de cualquier código por
// cada tramo de páginas (con un hueco de una página, como Underwurlde)
static void TableRules (TSpec256Game *pGame)
{
	int nLo = -1, nHi = -1;
	TSpec256Rule Found[64];
	unsigned nFound = 0;
	for (unsigned nPage = 0x40; nPage <= 0x100; nPage++)
	{
		bool bTable = false;
		if (nPage < 0x100)
		{
			unsigned a = (nPage - 0x40) << 8;
			bool bPlain = true;
			for (unsigned i = 0; i < 256 && bPlain; i++)
			{
				bPlain = pGame->Planes[a + i] == Rep (pGame->Mem[a + i]);
			}
			bTable = bPlain && IsWiring (pGame->Mem + a);
		}
		if (bTable)
		{
			if (nLo >= 0 && (int) nPage - nHi <= 2)
			{
				nHi = nPage;
			}
			else
			{
				if (nLo >= 0 && nFound < 64)
				{
					Found[nFound++] = {(uint8_t) nLo, (uint8_t) nHi, 0, 0, false, 0};
				}
				nLo = nHi = nPage;
			}
		}
	}
	if (nLo >= 0 && nFound < 64)
	{
		Found[nFound++] = {(uint8_t) nLo, (uint8_t) nHi, 0, 0, false, 0};
	}
	for (unsigned i = 0; i < nFound; i++)
	{
		AddRule (pGame, Found[i]);
	}
}

// Los «perfiles» de lectura del Spec256 de EmuZWin (GFXReader, o por el
// nombre del fichero, como su programa) y GFXPrivateBCDE
static void LegacyRules (TSpec256Game *pGame, unsigned nProfile, bool bBCDE)
{
	static const TSpec256Rule Profile1[] = {{0xF0, 0xFF, 0x0A, 0xFF, false, 0}};
	static const TSpec256Rule Profile2[] = {{0x64, 0x64, 0x1A, 0xFF, false, 0}};
	static const TSpec256Rule Profile3[] = {{0xF1, 0xF1, 0x0A, 0xFF, false, 0}, {0xF2, 0xFF, 0xAE, 0xFF, false, 0}};
	static const TSpec256Rule Profile4[] = {{0xBE, 0xBE, 0xB6, 0xFF, false, 0}};
	static const TSpec256Rule Profile5[] = {{0x7B, 0x7B, 0xA0, 0xFF, false, 0}};
	static const TSpec256Rule Profile6[] = {{0x6B, 0x6B, 0xA0, 0xFF, false, 0}};
	static const struct { const TSpec256Rule *p; unsigned n; } Profiles[7] =
	{
		{0, 0}, {Profile1, 1}, {Profile2, 1}, {Profile3, 2}, {Profile4, 1}, {Profile5, 1}, {Profile6, 1}
	};
	if (nProfile < 7)
	{
		for (unsigned i = 0; i < Profiles[nProfile].n; i++)
		{
			AddRule (pGame, Profiles[nProfile].p[i]);
		}
	}
	if (bBCDE)
	{
		static const TSpec256Rule BCDE = {0x40, 0xFF, 0x0A, 0xEF, false, 0};
		AddRule (pGame, BCDE);
	}
}

// El perfil por el nombre del fichero o por GFXReader del .CFG
static unsigned ProfileOf (const char *pText)
{
	static const struct { const char *pKey; unsigned n; } Names[] =
	{
		{"underw", 1}, {"sabrew", 1}, {"exolon", 2}, {"knlore", 3}, {"knightlore", 3},
		{"rene", 4}, {"eawally", 5}, {"everybodys", 5}, {"wally", 5}, {"threeweeks", 6}
	};
	char Compact[64];
	unsigned n = 0;
	for (const char *p = pText; *p != '\0' && n + 1 < sizeof Compact; p++)
	{
		if (isalnum ((unsigned char) *p))
		{
			Compact[n++] = (char) tolower ((unsigned char) *p);
		}
	}
	Compact[n] = '\0';
	for (const auto &N : Names)
	{
		if (strstr (Compact, N.pKey) != 0)
		{
			return N.n;
		}
	}
	return 0;
}

// El brillo de un color de la paleta, de 1 a 7 (to_ink)
static uint8_t Shade (uint8_t nIndex)
{
	const uint8_t *c = Spec256Palette[nIndex];
	unsigned nLuma = 299 * c[0] + 587 * c[1] + 114 * c[2];	// x 1000
	int n = (int) ((7 * nLuma + 255 * 500) / (255 * 1000));
	return (uint8_t) (n < 1 ? 1 : n > 7 ? 7 : n);
}

// El juego de caracteres de una ROM en color (.GFB, ROM0.GFX: un byte de
// color por píxel, 16384 x 8): de 3D00 a 3FFF. El papel (bit 0 en la ROM del
// 48K) con el índice nTransparent pasa a 0
extern "C" const unsigned char rom_48[];
static void ROMFont (const uint8_t *pRaw, int nTransparent, TSpec256Game *pGame)
{
	for (unsigned a = 0x3D00; a < 0x4000; a++)
	{
		uint8_t Group[8];
		memcpy (Group, pRaw + a * 8, 8);
		for (unsigned k = 0; k < 8 && nTransparent >= 0; k++)
		{
			if (!((rom_48[a] >> k) & 1) && Group[k] == nTransparent)
			{
				Group[k] = 0;
			}
		}
		pGame->ROMFont[a - 0x3D00] = Transpose (Group);
	}
	pGame->bROMFont = true;
}

const char *Spec256LoadClassic (const uint8_t *pGFX, unsigned nGFX, const char *pName,
				TSpec256ReadPart *pReadPart, void *pParam, TSpec256Game *pGame)
{
	if (pGFX == 0 || nGFX != 0xC000 * 8)
	{
		return N_("Spec256: el .GFX no es de 393216 bytes");
	}
	const unsigned nBuffer = 134672;		// (el .GFB más grande)
	uint8_t *pBuffer = new uint8_t[nBuffer];
	if (pBuffer == 0)
	{
		return N_("Spec256: no hay memoria");
	}
	Defaults (pGame);
	const char *pError = 0;

	// el .SNA: el PC está en la pila; se empieza en el RETN de la ROM
	int nSNA = pReadPart (".SNA", pBuffer, 131103, pParam);
	if (nSNA == 131103)
	{
		pError = N_("Spec256: los juegos de 128K, todavía no");
	}
	else if (nSNA != 27 + 0xC000)
	{
		pError = N_("Spec256: falta el .SNA de 48K");
	}
	else
	{
		const uint8_t *h = pBuffer;
		pGame->I = h[0];
		pGame->HL2 = Word (h + 1);
		pGame->DE2 = Word (h + 3);
		pGame->BC2 = Word (h + 5);
		pGame->AF2 = Word (h + 7);
		pGame->HL = Word (h + 9);
		pGame->DE = Word (h + 11);
		pGame->BC = Word (h + 13);
		pGame->IY = Word (h + 15);
		pGame->IX = Word (h + 17);
		pGame->bIFF1 = pGame->bIFF2 = (h[19] & 0x04) != 0;
		pGame->R = h[20];
		pGame->AF = Word (h + 21);
		pGame->SP = Word (h + 23);
		pGame->IM = h[25] & 0x03;
		pGame->nBorder = h[26] & 0x07;
		pGame->PC = 0x0072;
		if (pGame->SP < 0x4000 || pGame->SP == 0xFFFF)
		{
			pError = N_("Spec256: el .SNA no es válido (la pila)");
		}
		memcpy (pGame->Mem, pBuffer + 27, 0xC000);
	}
	if (pError != 0)
	{
		delete [] pBuffer;
		return pError;
	}

	const TKnownGame *pKnown = FindKnown (pGFX, nGFX);

	// el .CFG (se guarda al final del búfer, que el .SNA ya no necesita)
	uint8_t *pCFG = pBuffer + nBuffer - 0x2000;
	int nCFG = pReadPart (".CFG", pCFG, 0x2000, pParam);
	if (nCFG < 0)
	{
		nCFG = 0;
	}
	unsigned nProfile = ProfileOf (pName);
	bool bBCDE = false;
	if (nCFG > 0)
	{
		int n;
		if (CFGValue (pCFG, nCFG, "UpColorsMixed", &n) && n >= 0)	pGame->nUp = (uint8_t) n;
		if (CFGValue (pCFG, nCFG, "DownColorsMixed", &n) && n >= 0)	pGame->nDown = (uint8_t) n;
		if (CFGValue (pCFG, nCFG, "UseBrightInMix", &n))	pGame->bBrightInMix = n > 0;
		if (CFGValue (pCFG, nCFG, "UpMixPaper", &n))		pGame->bUpMixPaper = n > 0;
		if (CFGValue (pCFG, nCFG, "DownMixPaper", &n))		pGame->bDownMixPaper = n > 0;
		if (CFGValue (pCFG, nCFG, "BkOverFF", &n))		pGame->bBkOverFF = n > 0;
		if (CFGValue (pCFG, nCFG, "GFXPrivateBCDE", &n))	bBCDE = n == 1;
		char Reader[32];
		if (CFGText (pCFG, nCFG, "GFXReader", Reader, sizeof Reader))
		{
			nProfile = strcmp (Reader, "normal") == 0 || strcmp (Reader, "default") == 0 ? 0 : ProfileOf (Reader);
		}
	}

	// sin .CFG (o en la tabla), los de Spec256 de DOS
	pGame->bDOS = pKnown != 0 ? pKnown->bDOS : nCFG == 0;
	pGame->bMono = pGame->bDOS;

	// la memoria de los planos; sin color (los 8 planos iguales), el byte
	// del Z80 (en los de DOS, solo si es ese mismo byte)
	for (unsigned a = 0; a < 0xC000; a++)
	{
		uint64_t n = Transpose (pGFX + a * 8);
		bool bPlain = n == Rep ((uint8_t) n) && (!pGame->bDOS || (uint8_t) n == pGame->Mem[a]);
		pGame->Planes[a] = bPlain ? Rep (pGame->Mem[a]) : n;
	}

	// lo que dice la tabla del juego
	if (pKnown != 0)
	{
		char Item[64];
		const char *p;
		for (p = pKnown->pPatches; p != 0 && *p != '\0'; )
		{
			p = NextItem (p, Item, sizeof Item);
			const char *q = Item;
			uint32_t nAddr, nValue;
			if (HexNumber (&q, &nAddr) && *q++ == '=' && HexNumber (&q, &nValue) && nAddr >= 0x4000 && nAddr <= 0xFFFF)
			{
				pGame->Mem[nAddr - 0x4000] = (uint8_t) nValue;
			}
		}
		for (p = pKnown->pDecolour; p != 0 && *p != '\0'; )
		{
			p = NextItem (p, Item, sizeof Item);
			uint32_t nFrom, nTo;
			if (ParseRange (Item, &nFrom, &nTo))
			{
				for (uint32_t a = nFrom; a <= nTo && a <= 0xFFFF; a++)
				{
					if (a >= 0x4000)
					{
						pGame->Planes[a - 0x4000] = Rep (pGame->Mem[a - 0x4000]);
					}
				}
			}
		}
		for (p = pKnown->pToInk; p != 0 && *p != '\0'; )
		{
			// cada píxel con color pasa a C0 + su brillo: el renderizado de
			// DOS le da la tinta del atributo (el cohete de Jetpac)
			p = NextItem (p, Item, sizeof Item);
			uint32_t nFrom, nTo;
			if (ParseRange (Item, &nFrom, &nTo))
			{
				for (uint32_t a = nFrom; a <= nTo && a <= 0xFFFF; a++)
				{
					if (a < 0x4000)
					{
						continue;
					}
					uint64_t &n = pGame->Planes[a - 0x4000];
					for (unsigned k = 0; k < 8; k++)
					{
						uint8_t v = ColorOf (n, k);
						if (v != 0)
						{
							n = WithColor (n, k, (uint8_t) (0xC0 | Shade (v)));
						}
					}
				}
			}
		}
		if (pKnown->nTransparent >= 0)
		{
			// el papel (bit 0 en el Z80) de ese índice pasa a 0
			for (unsigned a = 0; a < 0xC000; a++)
			{
				uint64_t &n = pGame->Planes[a];
				if (n == Rep (pGame->Mem[a]))
				{
					continue;
				}
				for (unsigned k = 0; k < 8; k++)
				{
					if (!((pGame->Mem[a] >> k) & 1) && ColorOf (n, k) == pKnown->nTransparent)
					{
						n = WithColor (n, k, 0);
					}
				}
			}
		}
		if (pKnown->nBkOverFF >= 0)
		{
			pGame->bBkOverFF = pKnown->nBkOverFF != 0;
		}
		pGame->bIssue2 = pKnown->nPortFE == 2;
		pGame->bHoldData = pKnown->bHoldData;
		for (p = pKnown->pRules; p != 0 && *p != '\0'; )
		{
			p = NextItem (p, Item, sizeof Item);
			TSpec256Rule R;
			if (ParseRule (Item, &R) && pGame->nRules < SPEC256_MAX_RULES)
			{
				pGame->Rules[pGame->nRules++] = R;
			}
		}
		for (p = pKnown->pMaster; p != 0 && *p != '\0'; )
		{
			// «D7B3-D7FC 00=2F»
			p = NextItem (p, Item, sizeof Item);
			const char *q = Item;
			uint32_t nFrom, nTo, nOp, nValue;
			if (   HexNumber (&q, &nFrom) && *q++ == '-' && HexNumber (&q, &nTo)
			    && HexNumber (&q, &nOp) && *q++ == '=' && HexNumber (&q, &nValue)
			    && pGame->nMaster < SPEC256_MAX_MASTER)
			{
				pGame->Master[pGame->nMaster++] = {(uint16_t) nFrom, (uint16_t) nTo, (uint8_t) nOp, 0xFF, (uint8_t) nValue};
			}
		}
		strncpy (pGame->Credit[0], pKnown->pName, 32);
		strncpy (pGame->Credit[1], pKnown->pCredit, 32);
	}

	// los de EmuZWin: las tablas que solo reordenan bits y los perfiles
	if (!pGame->bDOS)
	{
		TableRules (pGame);
		LegacyRules (pGame, nProfile, bBCDE);
	}

	// los fondos: los de DOS, B00-B03 y las reglas de su programa; los de
	// EmuZWin, los que nombra el .CFG (si no, el B00)
	unsigned Slots[SPEC256_MAX_BG];
	unsigned nSlots = 0;
	if (pGame->bDOS)
	{
		for (unsigned b = 0; b < 4; b++)
		{
			Slots[nSlots++] = b;
		}
		if (pKnown != 0 && pKnown->pBGRules != 0)
		{
			ParseBGRules (pKnown->pBGRules, pGame);
		}
	}
	else
	{
		if (nCFG > 0)
		{
			CFGProbes (pCFG, nCFG, pGame, Slots, &nSlots);
		}
		if (pGame->nBGRules > 0)
		{
			pGame->nBGDefault = SPEC256_BG_HOLD;
		}
		else
		{
			Slots[nSlots++] = 0;
		}
	}
	memset (pGame->Background, 0, sizeof pGame->Background);
	bool bHave[SPEC256_MAX_BG] = {false};
	for (unsigned s = 0; s < nSlots; s++)
	{
		char Ext[8] = ".B00";
		Ext[2] = (char) ('0' + Slots[s] / 10 % 10);
		Ext[3] = (char) ('0' + Slots[s] % 10);
		if (pReadPart (Ext, pBuffer, 64000, pParam) == 64000)
		{
			for (unsigned y = 0; y < 192; y++)
			{
				memcpy (pGame->Background[s] + y * 256, pBuffer + (4 + y) * 320 + 32, 256);
			}
			pGame->bBackground = true;
			bHave[s] = true;
		}
	}
	// un fondo sin su fichero no se ve (Army Moves 1 y Game Over 1 no traen el B01, ni en los
	// archivos originales): una regla que lo pide deja la imagen sin fondo
	if (pGame->nBGDefault < SPEC256_MAX_BG && !bHave[pGame->nBGDefault])
	{
		pGame->nBGDefault = SPEC256_MAX_BG;
	}
	for (unsigned i = 0; i < pGame->nBGRules; i++)
	{
		if (pGame->BGRules[i].nAction < SPEC256_MAX_BG && !bHave[pGame->BGRules[i].nAction])
		{
			pGame->BGRules[i].nAction = SPEC256_MAX_BG;
		}
	}
	if (pGame->bBackground)
	{
		pGame->nBackgrounds = nSlots;
	}
	else
	{
		pGame->nBGRules = 0;
	}
	// las condiciones fuera de la RAM, con el byte de la memoria de ahora
	for (unsigned i = 0; i < pGame->nBGRules; i++)
	{
		for (unsigned t = 0; t < 2; t++)
		{
			TSpec256BGTest &T = pGame->BGRules[i].Test[t];
			if (!T.bMapped || T.nAddr + T.nWidth > 0x10000)
			{
				T.bMapped = false;
			}
		}
	}

	// el juego de caracteres de la ROM en color: el .GFB (EmuZWin) o el
	// ROM0.GFX de la carpeta (los de DOS)
	int nROM = pReadPart (".GFB", pBuffer, nBuffer, pParam);
	if (nROM < 0x4000 * 8)
	{
		nROM = pReadPart ("/ROM0.GFX", pBuffer, nBuffer, pParam);
	}
	if (nROM >= 0x4000 * 8)
	{
		ROMFont (pBuffer, pKnown != 0 ? pKnown->nTransparent : -1, pGame);
	}

	// la paleta del juego (6 bits por componente, como la de VGA)
	if (pReadPart (".PAL", pBuffer, 768, pParam) == 768)
	{
		for (unsigned i = 0; i < 256; i++)
		{
			for (unsigned c = 0; c < 3; c++)
			{
				unsigned v = pBuffer[i * 3 + c] & 0x3F;
				pGame->Palette[i][c] = (uint8_t) ((v * 510 + 63) / 126);
			}
		}
		pGame->bPalette = true;
	}

	delete [] pBuffer;
	return 0;
}
