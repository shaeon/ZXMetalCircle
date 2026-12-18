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
	pGame->b128K = false;
	pGame->nPort7FFD = 0x30;		// (48K: la ROM del 48K, bloqueada)
	pGame->bROM[0] = pGame->bROM[1] = false;
	memset (pGame->ROM, 0, sizeof pGame->ROM);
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
	pGame->bPaper00InkFF = false;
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

// Las condiciones de los fondos: de la dirección del Z80 (en la memoria del
// juego: 4000 el banco 5, 8000 el 2 y C000 el de entonces) a la de los
// bancos; las que no caben en un banco, con su valor de ahora
static void PhysTests (TSpec256Game *pGame)
{
	for (unsigned i = 0; i < pGame->nBGRules; i++)
	{
		for (unsigned t = 0; t < 2; t++)
		{
			TSpec256BGTest &T = pGame->BGRules[i].Test[t];
			if (T.bMapped && T.nAddr >= 0x4000 && (T.nAddr & 0x3FFF) + T.nWidth <= 0x4000)
			{
				T.nPhys = Spec256BankOf (pGame, T.nAddr) * 0x4000 + (T.nAddr & 0x3FFF);
			}
			else
			{
				T.bMapped = false;
				T.nPhys = 0;
			}
		}
	}
}

const char *Spec256Load256 (const uint8_t *pData, unsigned nSize, TSpec256Game *pGame)
{
	if (!Spec256Is256 (nSize))
	{
		return N_("No es un juego de Spec256 (.256)");
	}
	Defaults (pGame);

	// el 7FFD (los bits 6 y 7 son opciones del core): con la paginación
	// bloqueada (bit 5), un juego de 48K
	uint8_t nPort = pData[PORT_AT] & 0x3F;
	pGame->b128K = !(nPort & 0x20);
	pGame->nPort7FFD = pGame->b128K ? nPort : 0x30;

	// la RAM: los 8 bancos (en uno de 48K valen el 5, el 2 y el 0)
	for (unsigned b = 0; b < 8; b++)
	{
		const uint8_t *p = pData + b * 0x4000 * 9;
		for (unsigned o = 0; o < 0x4000; o++, p += 9)
		{
			uint64_t n = 0;
			for (unsigned i = 0; i < 8; i++)
			{
				n |= (uint64_t) p[i] << (i * 8);
			}
			pGame->Planes[b][o] = n;
			pGame->Mem[b][o] = p[8];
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
	pGame->bIFF1 = (r[26] & 0x04) != 0;	// ({IFF2, IFF1} en los bits 3 y 2)
	pGame->bIFF2 = (r[26] & 0x08) != 0;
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
				T.nMode = e[3] >> 4;
				T.nWidth = e[3] & 0x0F;
				if (T.nWidth < 1 || T.nWidth > 4)
				{
					T.nWidth = 1;
				}
				T.nPhys = e[0] | (e[1] << 8) | (e[2] << 16);
				T.bMapped = T.nPhys < 0x20000 && (T.nPhys & 0x3FFF) + T.nWidth <= 0x4000;
				// (la del Z80, si está a la vista: para el depurador y las pruebas)
				unsigned nBank = T.nPhys >> 14;
				T.nAddr = (uint16_t) (  (nBank == 5 ? 0x4000 : nBank == 2 ? 0x8000
							 : nBank == Spec256BankOf (pGame, 0xC000) ? 0xC000 : 0)
						      | (T.nPhys & 0x3FFF));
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
			pGame->ROM[0][0x3D00 + a] = n;
		}
		pGame->bROM[0] = true;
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
					nValue |= (uint32_t) pRead (T.nPhys + b, pParam) << (8 * b);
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
// tools/spec256_games.ini y tools/README.md de SPEC256_MISTER y GAME_FIXES de spec256.py de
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
	// los .ezx (el .GFX, el que se hace con los bancos que ve el Z80) y los
	// de la misma colección sin la tabla de MiSTer
	{"953330520e824859", "Cybernoid II", "EmuZWin: Armando Quaranta", false, nullptr, nullptr, nullptr, "80C8=CB; 80C9=16; 80CA=CB; 80CB=0E; 8136=CB; 8137=1E; 8138=CB; 8139=06", "80C8-80CB; 8136-8139", -1, -1, 0, false, nullptr},
	{"f939757473182c7d", "Chuckie Egg", "EmuZWin: Ville Torren", false, nullptr, nullptr, nullptr, nullptr, nullptr, -1, -1, 0, false, nullptr},
	{"b7ee4ef48259529f", "Bruce Lee", "EmuZWin: Armando Quaranta", false, nullptr, nullptr, nullptr, nullptr, nullptr, 0x07, 1, 0, false, nullptr},
	{"2676058b102320b7", "Chuckie Egg", "EmuZWin: Ville Torren", false, nullptr, nullptr, nullptr, nullptr, nullptr, -1, -1, 0, false, nullptr},
	{"c3875f20f2659202", "Cybernoid II", "EmuZWin: Armando Quaranta", false, nullptr, nullptr, nullptr, "80C8=CB; 80C9=16; 80CA=CB; 80CB=0E; 8136=CB; 8137=1E; 8138=CB; 8139=06", "80C8-80CB; 8136-8139", -1, -1, 0, false, nullptr},
	{"af46583bb7cbd62d", "Treasure Island Dizzy", "EmuZWin: Jao Paulo", false, nullptr, nullptr, nullptr, nullptr, nullptr, -1, -1, 0, false, nullptr},
	{"b13209643ef47279", "Exolon", "EmuZWin: Jao Paulo", false, nullptr, nullptr, nullptr, nullptr, nullptr, -1, -1, 0, false, nullptr},
	{"28c9e25535e7966f", "Gun Runner", "EmuZWin: Jao Paulo", false, nullptr, nullptr, nullptr, nullptr, nullptr, -1, -1, 0, false, nullptr},
	{"3293dab56b5362b7", "Head over Heels", "EmuZWin: Anthony Lycett", false, "B9; 40-FF op=0A/EF", nullptr, nullptr, nullptr, nullptr, -1, -1, 0, false, nullptr},
	{"c4afea0e070542d2", "Highway Encounter", "EmuZWin: MatGubbins", false, nullptr, nullptr, nullptr, nullptr, nullptr, -1, -1, 0, false, nullptr},
	{"2277dd878d717d66", "Mad Mix 2: Castillo Fantasmas", "EmuZWin: Jao Paulo", false, "5B", nullptr, nullptr, nullptr, "5B1C-5B1F; 5B3C-5B3D", -1, -1, 0, false, nullptr},
	{"935eb662f5f9c83d", "Pac-Mania", "EmuZWin: Jao Paulo", false, nullptr, nullptr, nullptr, nullptr, nullptr, -1, -1, 0, false, nullptr},
	{"01383e5a1aeb2ddf", "Renegade", "EmuZWin: Ralf", false, nullptr, nullptr, nullptr, nullptr, nullptr, -1, -1, 0, false, nullptr},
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
			uint16_t a = (uint16_t) (nPage << 8);
			const uint8_t *pMem = &Spec256Mem (pGame, a);
			const uint64_t *pPlanes = &Spec256Planes (pGame, a);
			bool bPlain = true;
			for (unsigned i = 0; i < 256 && bPlain; i++)
			{
				bPlain = pPlanes[i] == Rep (pMem[i]);
			}
			bTable = bPlain && IsWiring (pMem);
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


// Una ROM en color (.GFB, .GFA, ROM0.GFX, o la de un .ezx: un byte de color
// por píxel, 16384 x 8) a los planos de la ROM nROM (0: la del 48K; 1: la 0
// del 128K). Con bFontOnly, solo el juego de caracteres (3D00-3FFF: el
// ROM0.GFX de los de DOS, sacado de otra ROM). El papel (bit 0 en la ROM del
// 48K) con el índice nTransparent pasa a 0. Una palabra a 0 se queda en 0:
// sin color (el byte de la ROM de la máquina)
extern "C" const unsigned char rom_48[];
static void ROMColours (const uint8_t *pRaw, unsigned nROM, bool bFontOnly, int nTransparent,
			TSpec256Game *pGame)
{
	for (unsigned a = bFontOnly ? 0x3D00 : 0; a < 0x4000; a++)
	{
		uint8_t Group[8];
		memcpy (Group, pRaw + a * 8, 8);
		for (unsigned k = 0; k < 8 && nTransparent >= 0 && nROM == 0; k++)
		{
			if (!((rom_48[a] >> k) & 1) && Group[k] == nTransparent)
			{
				Group[k] = 0;
			}
		}
		pGame->ROM[nROM][a] = Transpose (Group);
	}
	pGame->bROM[nROM] = true;
}

// El .SNA (de 48K o de 128K): la memoria y los registros. En el de 48K, el PC
// está en la pila y se empieza en el RETN de la ROM
static const char *ReadSNA (const uint8_t *pSNA, int nSNA, TSpec256Game *pGame)
{
	if (nSNA != 27 + 0xC000 && nSNA != 131103)
	{
		return N_("Spec256: falta el .SNA");
	}
	const uint8_t *h = pSNA;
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
	if (nSNA == 27 + 0xC000)
	{
		pGame->PC = 0x0072;
		if (pGame->SP < 0x4000 || pGame->SP == 0xFFFF)
		{
			return N_("Spec256: el .SNA no es válido (la pila)");
		}
		memcpy (pGame->Mem[5], pSNA + 27, 0x4000);
		memcpy (pGame->Mem[2], pSNA + 27 + 0x4000, 0x4000);
		memcpy (pGame->Mem[0], pSNA + 27 + 0x8000, 0x4000);
		return 0;
	}

	// el de 128K: 5, 2 y el de C000; el PC y el 7FFD; los demás bancos
	pGame->b128K = true;
	pGame->PC = Word (pSNA + 49179);
	pGame->nPort7FFD = pSNA[49181] & 0x3F;
	unsigned nPaged = pGame->nPort7FFD & 7;
	memcpy (pGame->Mem[5], pSNA + 27, 0x4000);
	memcpy (pGame->Mem[2], pSNA + 27 + 0x4000, 0x4000);
	memcpy (pGame->Mem[nPaged], pSNA + 27 + 0x8000, 0x4000);
	const uint8_t *p = pSNA + 49183;
	for (unsigned b = 0; b < 8; b++)
	{
		if (b != 5 && b != 2 && b != nPaged)
		{
			memcpy (pGame->Mem[b], p, 0x4000);
			p += 0x4000;
		}
	}
	return 0;
}

// Los colores del paquete clásico (y del .ezx), con la memoria y los
// registros ya puestos: el .GFX (lo que ve el Z80: 4000-FFFF) y lo demás con
// pReadPart. pBuffer, de nBuffer bytes, para leer
static const char *Colours (const uint8_t *pGFX, const char *pName, TSpec256ReadPart *pReadPart,
			    void *pParam, TSpec256Game *pGame, uint8_t *pBuffer, unsigned nBuffer)
{
	const TKnownGame *pKnown = FindKnown (pGFX, 0xC000 * 8);

	// el .CFG (se guarda al final del búfer)
	uint8_t *pCFG = pBuffer + nBuffer - 0x2000;
	int nCFG = pReadPart (".CFG", pCFG, 0x2000, pParam);
	if (nCFG < 0 || nCFG > 0x2000)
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

	// sin .CFG (o en la tabla), los de Spec256 de DOS (todos de 48K)
	pGame->bDOS = pKnown != 0 ? pKnown->bDOS : nCFG == 0 && !pGame->b128K;
	pGame->bMono = pGame->bDOS;

	// la memoria de los planos; sin color (los 8 planos iguales), el byte
	// del Z80 (en los de DOS, solo si es ese mismo byte)
	for (unsigned a = 0; a < 0xC000; a++)
	{
		uint16_t nAddr = (uint16_t) (0x4000 + a);
		uint8_t nMem = Spec256Mem (pGame, nAddr);
		uint64_t n = Transpose (pGFX + a * 8);
		bool bPlain = n == Rep ((uint8_t) n) && (!pGame->bDOS || (uint8_t) n == nMem);
		Spec256Planes (pGame, nAddr) = bPlain ? Rep (nMem) : n;
	}
	// los demás bancos (los de 128K): los .GF0-.GF7, o sin color
	for (unsigned b = 0; b < 8; b++)
	{
		if (b == 5 || b == 2 || b == Spec256BankOf (pGame, 0xC000))
		{
			continue;
		}
		char Ext[8] = ".GF0";
		Ext[3] = (char) ('0' + b);
		bool bGF = pGame->b128K && pReadPart (Ext, pBuffer, 0x4000 * 8, pParam) == 0x4000 * 8;
		for (unsigned o = 0; o < 0x4000; o++)
		{
			uint64_t n = bGF ? Transpose (pBuffer + o * 8) : 0;
			pGame->Planes[b][o] = !bGF || n == Rep ((uint8_t) n) ? Rep (pGame->Mem[b][o]) : n;
		}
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
				Spec256Mem (pGame, (uint16_t) nAddr) = (uint8_t) nValue;
			}
		}
		for (p = pKnown->pDecolour; p != 0 && *p != '\0'; )
		{
			p = NextItem (p, Item, sizeof Item);
			uint32_t nFrom, nTo;
			if (ParseRange (Item, &nFrom, &nTo))
			{
				for (uint32_t a = nFrom < 0x4000 ? 0x4000 : nFrom; a <= nTo && a <= 0xFFFF; a++)
				{
					Spec256Planes (pGame, (uint16_t) a) = Rep (Spec256Mem (pGame, (uint16_t) a));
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
				for (uint32_t a = nFrom < 0x4000 ? 0x4000 : nFrom; a <= nTo && a <= 0xFFFF; a++)
				{
					uint64_t &n = Spec256Planes (pGame, (uint16_t) a);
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
			for (unsigned b = 0; b < 8; b++)
			{
				for (unsigned o = 0; o < 0x4000; o++)
				{
					uint64_t &n = pGame->Planes[b][o];
					uint8_t nMem = pGame->Mem[b][o];
					if (n == Rep (nMem))
					{
						continue;
					}
					for (unsigned k = 0; k < 8; k++)
					{
						if (!((nMem >> k) & 1) && ColorOf (n, k) == pKnown->nTransparent)
						{
							n = WithColor (n, k, 0);
						}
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
	PhysTests (pGame);

	// las ROM en color: el .GFB (EmuZWin; si no, el juego de caracteres del
	// ROM0.GFX de la carpeta, los de DOS) y, en los de 128K, el .GFA
	int nTransparent = pKnown != 0 ? pKnown->nTransparent : -1;
	if (pReadPart (".GFB", pBuffer, nBuffer, pParam) >= 0x4000 * 8)
	{
		ROMColours (pBuffer, 0, false, nTransparent, pGame);
	}
	else if (pReadPart ("/ROM0.GFX", pBuffer, nBuffer, pParam) >= 0x4000 * 8)
	{
		ROMColours (pBuffer, 0, true, nTransparent, pGame);
	}
	if (pGame->b128K && pReadPart (".GFA", pBuffer, nBuffer, pParam) >= 0x4000 * 8)
	{
		ROMColours (pBuffer, 1, false, -1, pGame);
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
	return 0;
}

#define CLASSIC_BUFFER	134672		// (el .GFB más grande; el .SNA de 128K cabe)

const char *Spec256LoadClassic (const uint8_t *pGFX, unsigned nGFX, const char *pName,
				TSpec256ReadPart *pReadPart, void *pParam, TSpec256Game *pGame)
{
	if (pGFX == 0 || nGFX != 0xC000 * 8)
	{
		return N_("Spec256: el .GFX no es de 393216 bytes");
	}
	uint8_t *pBuffer = new uint8_t[CLASSIC_BUFFER];
	if (pBuffer == 0)
	{
		return N_("Spec256: no hay memoria");
	}
	Defaults (pGame);
	const char *pError = ReadSNA (pBuffer, pReadPart (".SNA", pBuffer, 131103, pParam), pGame);
	if (pError == 0)
	{
		pError = Colours (pGFX, pName, pReadPart, pParam, pGame, pBuffer, CLASSIC_BUFFER);
	}
	delete [] pBuffer;
	return pError;
}

// ---------------------------------------------------------------------------
// El .ezx de EmuZWin 2.4 (EZX.md de karabas-go-tools, de EZXFormat_Eng.htm de
// EmuZWin_Addons.zip): «Emuz», la ROM 0 y la 1, los bancos 0-7, Lock7FFD, el
// estado del Z80, el del AY, y trozos (nombre, longitud, datos): GFXM (los
// colores de un banco: 0-7 la RAM, 16 la ROM 0, 17 la ROM 1), GFXB (un
// fondo), GFXP (una paleta), GFXC (el .CFG). Comprimido: «EZX» y bloques de
// UCL NRV2E (con un búfer de 8 bits), cada uno con su longitud delante
// ---------------------------------------------------------------------------

#define EZX_ROMS	4
#define EZX_RAM		(4 + 2 * 0x4000)
#define EZX_LOCK	(EZX_RAM + 8 * 0x4000)		// 163844
#define EZX_STATE	(EZX_LOCK + 1)			// 43 bytes
#define EZX_SOUND	(EZX_STATE + 43)		// el último FFFD y los 16 registros
#define EZX_CHUNKS	(EZX_SOUND + 17 + 4 + 30)	// 163939
#define EZX_MAX		(4 * 1024 * 1024)		// (lo más que se desempaqueta)

bool Spec256IsEZX (const uint8_t *pData, unsigned nSize)
{
	return    (nSize >= 3 && memcmp (pData, "EZX", 3) == 0)
	       || (nSize >= EZX_CHUNKS && memcmp (pData, "Emuz", 4) == 0);
}

// Un bloque de UCL NRV2E (ucl_nrv2e_decompress_8) a pOut (lo que había
// delante, también: las referencias pueden ir a bloques de antes no, solo
// al suyo). Los bytes que da, o -1 si está mal
static int NRV2E (const uint8_t *pIn, unsigned nIn, uint8_t *pOut, unsigned nMax)
{
	unsigned ip = 0, op = 0, nBits = 0, nLastOffset = 1;
	bool bError = false;
	auto GetBit = [&] () -> unsigned
	{
		if (nBits & 0x7F)
		{
			nBits *= 2;
		}
		else
		{
			if (ip >= nIn)
			{
				bError = true;
				return 0;
			}
			nBits = pIn[ip++] * 2 + 1;
		}
		return (nBits >> 8) & 1;
	};
	for (;;)
	{
		while (GetBit ())
		{
			if (bError || ip >= nIn || op >= nMax)
			{
				return -1;
			}
			pOut[op++] = pIn[ip++];
		}
		uint32_t nOffset = 1;
		for (;;)
		{
			nOffset = nOffset * 2 + GetBit ();
			if (GetBit ())
			{
				break;
			}
			nOffset = (nOffset - 1) * 2 + GetBit ();
			if (bError || nOffset > 0x2000000)
			{
				return -1;
			}
		}
		unsigned nLength;
		if (nOffset == 2)
		{
			nOffset = nLastOffset;
			nLength = GetBit ();
		}
		else
		{
			if (ip >= nIn)
			{
				return -1;
			}
			nOffset = (nOffset - 3) * 256 + pIn[ip++];
			if (nOffset == 0xFFFFFFFF)
			{
				break;			// el final
			}
			nLength = (nOffset ^ 0xFFFFFFFF) & 1;
			nOffset = (nOffset >> 1) + 1;
			nLastOffset = nOffset;
		}
		if (nLength)
		{
			nLength = 1 + GetBit ();
		}
		else if (GetBit ())
		{
			nLength = 3 + GetBit ();
		}
		else
		{
			nLength = 1;
			do
			{
				nLength = nLength * 2 + GetBit ();
				if (bError || nLength > nMax)
				{
					return -1;
				}
			}
			while (!GetBit ());
			nLength += 3;
		}
		if (nOffset > 0x500)
		{
			nLength++;
		}
		if (bError || nOffset > op || op + nLength + 1 > nMax)
		{
			return -1;
		}
		for (unsigned i = 0; i <= nLength; i++, op++)
		{
			pOut[op] = pOut[op - nOffset];
		}
	}
	return !bError && ip == nIn ? (int) op : -1;
}

// Un trozo del .ezx (el primero con ese nombre y, si nSub >= 0, ese primer
// byte, o los dos primeros en GFXB y GFXP). 0 si no está
static const uint8_t *EZXChunk (const uint8_t *pEZX, unsigned nSize, const char *pName, int nSub, unsigned *pLength)
{
	unsigned p = EZX_CHUNKS;
	while (p + 8 <= nSize)
	{
		unsigned n = Long (pEZX + p + 4);
		if (n > nSize - p - 8)
		{
			return 0;
		}
		const uint8_t *pData = pEZX + p + 8;
		if (   memcmp (pEZX + p, pName, 4) == 0
		    && (   nSub < 0
			|| (n >= 1 && memcmp (pName, "GFXM", 4) == 0 && pData[0] == nSub)
			|| (n >= 2 && memcmp (pName, "GFXM", 4) != 0 && Word (pData) == nSub)))
		{
			*pLength = n;
			return pData;
		}
		p += 8 + n;
	}
	return 0;
}

struct TEZXParts
{
	const uint8_t *pEZX;
	unsigned nSize;
	TSpec256ReadPart *pReadPart;		// los de al lado (el .CFG)
	void *pParam;
};

// Lo que pide el paquete clásico, de los trozos del .ezx
static int EZXPart (const char *pExt, uint8_t *pBuffer, unsigned nMax, void *pParam)
{
	TEZXParts *p = (TEZXParts *) pParam;
	unsigned n;
	const uint8_t *pData;
	if (strcmp (pExt, ".CFG") == 0)
	{
		int nSide = p->pReadPart != 0 ? p->pReadPart (".CFG", pBuffer, nMax, p->pParam) : -1;
		if (nSide >= 0 && (unsigned) nSide <= nMax)
		{
			return nSide;			// (el de al lado manda)
		}
		pData = EZXChunk (p->pEZX, p->nSize, "GFXC", -1, &n);
		if (pData == 0 || n > nMax)
		{
			return -1;
		}
		memcpy (pBuffer, pData, n);
		return (int) n;
	}
	if (strncmp (pExt, ".GF", 3) == 0 && pExt[4] == '\0')
	{
		int nBank = pExt[3] == 'A' ? 16 : pExt[3] == 'B' ? 17 : pExt[3] - '0';
		pData = EZXChunk (p->pEZX, p->nSize, "GFXM", nBank, &n);
		if (pData == 0 || n != 1 + 0x4000 * 8 || nMax < 0x4000 * 8)
		{
			return -1;
		}
		memcpy (pBuffer, pData + 1, 0x4000 * 8);
		return 0x4000 * 8;
	}
	if (pExt[0] == '.' && pExt[1] == 'B' && isdigit ((unsigned char) pExt[2]) && isdigit ((unsigned char) pExt[3]))
	{
		// un fondo de 320 x 200 o de 256 x 192 (al centro de uno de 320 x 200)
		pData = EZXChunk (p->pEZX, p->nSize, "GFXB", (pExt[2] - '0') * 10 + (pExt[3] - '0'), &n);
		if (pData == 0 || n < 6 || nMax < 64000)
		{
			return -1;
		}
		unsigned w = Word (pData + 2), h = Word (pData + 4);
		if (w == 320 && h == 200 && n >= 6 + 64000)
		{
			memcpy (pBuffer, pData + 6, 64000);
			return 64000;
		}
		if (w == 256 && h == 192 && n >= 6 + 256 * 192)
		{
			memset (pBuffer, 0, 64000);
			for (unsigned y = 0; y < 192; y++)
			{
				memcpy (pBuffer + (4 + y) * 320 + 32, pData + 6 + y * 256, 256);
			}
			return 64000;
		}
		return -1;
	}
	if (strcmp (pExt, ".PAL") == 0)
	{
		// la de número más bajo
		for (unsigned nPal = 0; nPal < 100; nPal++)
		{
			pData = EZXChunk (p->pEZX, p->nSize, "GFXP", (int) nPal, &n);
			if (pData != 0 && n >= 2 + 768 && nMax >= 768)
			{
				memcpy (pBuffer, pData + 2, 768);
				return 768;
			}
		}
	}
	return -1;
}

const char *Spec256LoadEZX (const uint8_t *pData, unsigned nSize, const char *pName,
			    TSpec256ReadPart *pReadPart, void *pParam, TSpec256Game *pGame)
{
	if (!Spec256IsEZX (pData, nSize))
	{
		return N_("No es un juego de Spec256 (.ezx)");
	}

	// desempaquetado
	uint8_t *pEZX = 0;
	unsigned nEZX = nSize;
	if (memcmp (pData, "EZX", 3) == 0)
	{
		pEZX = new uint8_t[EZX_MAX];
		if (pEZX == 0)
		{
			return N_("Spec256: no hay memoria");
		}
		nEZX = 0;
		unsigned p = 3;
		while (p < nSize)
		{
			unsigned n = p + 4 <= nSize ? Long (pData + p) : 0;
			int nOut = n != 0 && n <= nSize - p - 4 ? NRV2E (pData + p + 4, n, pEZX + nEZX, EZX_MAX - nEZX) : -1;
			if (nOut < 0)
			{
				delete [] pEZX;
				return N_("Spec256: el .ezx está mal");
			}
			nEZX += (unsigned) nOut;
			p += 4 + n;
		}
		pData = pEZX;
	}
	if (nEZX < EZX_CHUNKS || memcmp (pData, "Emuz", 4) != 0)
	{
		delete [] pEZX;
		return N_("Spec256: el .ezx está mal");
	}

	Defaults (pGame);
	const uint8_t *s = pData + EZX_STATE;
	const char *pError = 0;
	if (s[35] > 1)
	{
		pError = N_("Spec256: el .ezx se grabó con TR-DOS o el Interface 1");
	}
	else
	{
		pGame->AF = Word (s + 0);
		pGame->BC = Word (s + 2);
		pGame->DE = Word (s + 4);
		pGame->HL = Word (s + 6);
		pGame->IX = Word (s + 8);
		pGame->IY = Word (s + 10);
		pGame->AF2 = Word (s + 12);
		pGame->BC2 = Word (s + 14);
		pGame->DE2 = Word (s + 16);
		pGame->HL2 = Word (s + 18);
		pGame->PC = Word (s + 20);
		pGame->SP = Word (s + 22);
		pGame->I = s[24];
		pGame->R = s[25];
		pGame->bIFF1 = s[27] != 0;
		pGame->bIFF2 = s[28] != 0;
		pGame->IM = s[30] & 3;
		pGame->nBorder = s[38] & 7;
		unsigned nPaged = s[36] & 7;
		pGame->b128K = pData[EZX_LOCK] == 0;
		if (pGame->b128K)
		{
			pGame->nPort7FFD = (uint8_t) (nPaged | (s[37] ? 0x08 : 0) | (s[35] ? 0x10 : 0));
			memcpy (pGame->Mem, pData + EZX_RAM, sizeof pGame->Mem);
		}
		else
		{
			// el 48K: los bancos 5 y 2 y el de C000 (puede no ser el 0)
			memcpy (pGame->Mem[5], pData + EZX_RAM + 5 * 0x4000, 0x4000);
			memcpy (pGame->Mem[2], pData + EZX_RAM + 2 * 0x4000, 0x4000);
			memcpy (pGame->Mem[0], pData + EZX_RAM + nPaged * 0x4000, 0x4000);
		}

		// el AY, si no está como al encender
		const uint8_t *a = pData + EZX_SOUND;
		bool bReset = true, bZero = true;
		for (unsigned r = 0; r < 16; r++)
		{
			bReset = bReset && a[1 + r] == (r == 7 ? 0xFF : 0);
			bZero = bZero && a[1 + r] == 0;
		}
		if (!bReset && !bZero)
		{
			pGame->bAY = true;
			pGame->nAYSelected = a[0] & 0x0F;
			memcpy (pGame->AYRegs, a + 1, 16);
		}

		// lo que ve el Z80, como un .GFX: los colores de los bancos 5, 2 y
		// el de C000 (sin GFXM, los bytes del banco, sin color)
		uint8_t *pGFX = new uint8_t[0xC000 * 8 + CLASSIC_BUFFER];
		if (pGFX == 0)
		{
			pError = N_("Spec256: no hay memoria");
		}
		else
		{
			const unsigned Banks[3] = {5, 2, nPaged};
			for (unsigned i = 0; i < 3; i++)
			{
				unsigned n;
				const uint8_t *pM = EZXChunk (pData, nEZX, "GFXM", (int) Banks[i], &n);
				uint8_t *pOut = pGFX + i * 0x4000 * 8;
				if (pM != 0 && n == 1 + 0x4000 * 8)
				{
					memcpy (pOut, pM + 1, 0x4000 * 8);
				}
				else
				{
					const uint8_t *pRAM = pData + EZX_RAM + Banks[i] * 0x4000;
					for (unsigned o = 0; o < 0x4000; o++)
					{
						for (unsigned k = 0; k < 8; k++)
						{
							pOut[o * 8 + k] = (pRAM[o] >> k) & 1 ? 0xFF : 0x00;
						}
					}
				}
			}
			TEZXParts Parts = {pData, nEZX, pReadPart, pParam};
			pError = Colours (pGFX, pName, EZXPart, &Parts, pGame, pGFX + 0xC000 * 8, CLASSIC_BUFFER);
			delete [] pGFX;
		}
	}
	delete [] pEZX;
	return pError;
}

// ---------------------------------------------------------------------------
// F8: el .256
// ---------------------------------------------------------------------------

static void PutWord (uint8_t *p, uint16_t n)
{
	p[0] = (uint8_t) n;
	p[1] = (uint8_t) (n >> 8);
}

static void PutLong (uint8_t *p, uint32_t n)
{
	for (unsigned i = 0; i < 4; i++)
	{
		p[i] = (uint8_t) (n >> (8 * i));
	}
}

static uint8_t BGAction (uint8_t nAction)
{
	return nAction == SPEC256_BG_HOLD ? 255 : nAction < 4 ? nAction : 4;
}

void Spec256Save256 (const TSpec256Game *pGame, uint8_t *pOut)
{
	memset (pOut, 0, SPEC256_256_SIZE);

	// la memoria: los 8 bancos, 8 planos y el byte del maestro
	for (unsigned b = 0; b < 8; b++)
	{
		uint8_t *p = pOut + b * 0x4000 * 9;
		for (unsigned o = 0; o < 0x4000; o++, p += 9)
		{
			for (unsigned i = 0; i < 8; i++)
			{
				p[i] = (uint8_t) (pGame->Planes[b][o] >> (i * 8));
			}
			p[8] = pGame->Mem[b][o];
		}
	}

	uint8_t *r = pOut + REGS_AT;
	PutWord (r + 0, pGame->AF);
	PutWord (r + 2, pGame->AF2);
	r[4] = pGame->I;
	r[5] = pGame->R;
	PutWord (r + 6, pGame->SP);
	PutWord (r + 8, pGame->PC);
	PutWord (r + 10, pGame->BC);
	PutWord (r + 12, pGame->DE);
	PutWord (r + 14, pGame->HL);
	PutWord (r + 16, pGame->IX);
	PutWord (r + 18, pGame->BC2);
	PutWord (r + 20, pGame->DE2);
	PutWord (r + 22, pGame->HL2);
	PutWord (r + 24, pGame->IY);
	r[26] = (uint8_t) ((pGame->bIFF2 ? 0x08 : 0) | (pGame->bIFF1 ? 0x04 : 0) | (pGame->IM & 3));
	r[27] = pGame->nBorder & 7;
	pOut[PORT_AT] = pGame->b128K ? pGame->nPort7FFD & 0x1F : 0x30;

	pOut[CFG_AT] = pGame->nUp;
	pOut[CFG_AT + 1] = pGame->nDown;
	pOut[CFG_AT + 2] = (uint8_t) (  0x80 | (pGame->bBrightInMix ? 0x01 : 0) | (pGame->bUpMixPaper ? 0x02 : 0)
				      | (pGame->bDownMixPaper ? 0x04 : 0) | (pGame->bBkOverFF ? 0x08 : 0));

	// los fondos (el .256 lleva 4) y sus reglas (8)
	if (pGame->bBackground && pGame->nBackgrounds > 0)
	{
		memcpy (pOut + BG_AT, pGame->Background[0], SPEC256_BG_PIXELS);
	}
	uint8_t *x = pOut + BGX_AT;
	memcpy (x, "BGX1", 4);
	unsigned nBGs = pGame->bBackground ? (pGame->nBackgrounds < 4 ? pGame->nBackgrounds : 4) : 0;
	unsigned nRules = pGame->nBGRules < 8 ? pGame->nBGRules : 8;
	x[4] = (uint8_t) nBGs;
	x[5] = (uint8_t) nRules;
	x[6] = nRules > 0 ? BGAction (pGame->nBGDefault) : 0;
	for (unsigned b = 1; b < nBGs; b++)
	{
		memcpy (pOut + BGX_BACKS + (b - 1) * SPEC256_BG_PIXELS, pGame->Background[b], SPEC256_BG_PIXELS);
	}
	for (unsigned i = 0; i < nRules; i++)
	{
		const TSpec256BGRule &R = pGame->BGRules[i];
		uint8_t *q = pOut + BGX_RULES + i * 64;
		q[0] = BGAction (R.nAction);
		for (unsigned t = 0; t < 2; t++)
		{
			const TSpec256BGTest &T = R.Test[t];
			uint8_t *e = q + 2 + t * 16;
			if (T.nMode == 0)
			{
				continue;
			}
			// (una fuera de la RAM, en la ROM: el core no la ve cambiar)
			uint32_t nPhys = T.bMapped ? T.nPhys : 0x20000;
			e[0] = (uint8_t) nPhys;
			e[1] = (uint8_t) (nPhys >> 8);
			e[2] = (uint8_t) (nPhys >> 16);
			e[3] = (uint8_t) ((T.nMode << 4) | T.nWidth);
			PutLong (e + 4, T.nMask);
			PutLong (e + 8, T.nExpected);
			PutLong (e + 12, T.nInitial);
		}
	}

	// el juego de caracteres de la ROM en color
	if (pGame->bROM[0])
	{
		uint8_t *g = pOut + GRX_AT;
		memcpy (g, "GRX1", 4);
		for (unsigned a = 0; a < 0x300; a++)
		{
			// (sin color: el byte de la ROM en los 8 planos)
			uint64_t n = pGame->ROM[0][0x3D00 + a];
			n = n != 0 ? n : Rep (rom_48[0x3D00 + a]);
			for (unsigned i = 0; i < 8; i++)
			{
				g[4 + a * 8 + i] = (uint8_t) (n >> (i * 8));
			}
		}
	}

	// RUL1: las banderas, las ventanas y los códigos del maestro (8 en total)
	uint8_t *u = pOut + RUL_AT;
	memcpy (u, "RUL1", 4);
	u[4] = 1;
	u[5] = (uint8_t) (  (pGame->bDOS ? RUL_DOS : 0) | (pGame->bMono ? RUL_MONO : 0) | (pGame->bHoldData ? RUL_HOLD : 0)
			  | (pGame->bIssue2 ? RUL_ISSUE2 : 0) | (pGame->bKeepF ? RUL_KEEPF : 0)
			  | (pGame->bAttrHide ? RUL_ATTRHIDE : 0));
	unsigned nCount = 0;
	for (unsigned i = 0; i < pGame->nRules && nCount < 8; i++, nCount++)
	{
		const TSpec256Rule &R = pGame->Rules[i];
		uint8_t *q = u + 8 + nCount * 8;
		q[0] = R.nLo;
		q[1] = R.nHi;
		q[2] = R.nOp;
		q[3] = R.nMask;
		q[4] = (uint8_t) (1 | (R.bNegate ? 2 : 0));
		q[5] = R.nXor;
	}
	for (unsigned i = 0; i < pGame->nMaster && nCount < 8; i++, nCount++)
	{
		const TSpec256MasterRule &M = pGame->Master[i];
		uint8_t *q = u + 8 + nCount * 8;
		q[0] = (uint8_t) (M.nFrom >> 8);
		q[1] = (uint8_t) (M.nTo >> 8);
		q[2] = M.nOp;
		q[3] = M.nMask;
		q[4] = 1 | 4;
		q[5] = M.nValue;
		q[6] = (uint8_t) M.nFrom;
		q[7] = (uint8_t) M.nTo;
	}
	u[6] = (uint8_t) nCount;

	if (pGame->bAY)
	{
		memcpy (pOut + AYS_AT, "AYS1", 4);
		pOut[AYS_AT + 4] = pGame->nAYSelected;
		memcpy (pOut + AYS_AT + 5, pGame->AYRegs, 16);
	}

	memcpy (pOut + CRD_AT, "CRD1", 4);
	for (unsigned l = 0; l < 2; l++)
	{
		uint8_t *c = pOut + CRD_AT + 4 + l * 32;
		memset (c, ' ', 32);
		memcpy (c, pGame->Credit[l], strlen (pGame->Credit[l]) < 32 ? strlen (pGame->Credit[l]) : 32);
	}

	memcpy (pOut + OPT_AT, "OPT1", 4);
	pOut[OPT_AT + 4] = CORE_LEVEL;
}

// ---------------------------------------------------------------------------
// El .256 de Karabas Go (spec256.py de karabas-go-tools, Andy Karpov): la RAM
// de 4000-FFFF (los bancos 5, 2 y 0), sus planos (8 bytes por dirección, el
// byte p el plano p), los registros (como en el de Alberto) y, si sigue
// «K256», la cola: banderas, mezcla, fondos y reglas, paleta, las páginas de
// las tablas de bytes al revés, los planos de las ROM, los fondos, el bloque
// de 128K, el de las reglas (los 12 de DOS) y el de las ventanas
// ---------------------------------------------------------------------------

#define K256_MEM	0				// la RAM, 49152 bytes
#define K256_PLANES	0xC000				// sus planos, 8 bytes por dirección
#define K256_REGS	(K256_PLANES + 0xC000 * 8)	// 442368
#define K256_EXT	(K256_REGS + 28)		// 442396
#define K256_HEAD	848				// cabecera, paleta y 16 reglas

bool Spec256IsK256 (const uint8_t *pData, unsigned nSize)
{
	return    nSize == K256_EXT
	       || (nSize >= K256_EXT + K256_HEAD && memcmp (pData + K256_EXT, "K256", 4) == 0);
}

static uint64_t Word64 (const uint8_t *p)
{
	uint64_t n = 0;
	for (unsigned i = 0; i < 8; i++)
	{
		n |= (uint64_t) p[i] << (i * 8);
	}
	return n;
}

// Una regla de fondos de condiciones de un byte (dirección, máscara, valor,
// «<»): las seguidas con «=» se juntan en una de hasta 4 bytes; caben dos.
// FALSE si no cabe
struct TK256Cond
{
	uint16_t nAddr;
	uint8_t nMask, nValue;
	bool bLess;
};

static bool K256Rule (const TK256Cond *pConds, unsigned nConds, uint8_t nAction, TSpec256Game *pGame)
{
	if (pGame->nBGRules >= SPEC256_MAX_BGRULES)
	{
		return false;
	}
	TSpec256BGRule R;
	memset (&R, 0, sizeof R);
	R.nAction = nAction;
	unsigned nTests = 0;
	for (unsigned i = 0; i < nConds; i++)
	{
		const TK256Cond &C = pConds[i];
		TSpec256BGTest *pLast = nTests > 0 ? &R.Test[nTests - 1] : 0;
		if (   pLast != 0 && !C.bLess && pLast->nMode == 1 && pLast->nWidth < 4
		    && C.nAddr == (uint16_t) (pLast->nAddr + pLast->nWidth))
		{
			pLast->nMask |= (uint32_t) C.nMask << (8 * pLast->nWidth);
			pLast->nExpected |= (uint32_t) (C.nValue & C.nMask) << (8 * pLast->nWidth);
			pLast->nWidth++;
			continue;
		}
		if (nTests >= 2)
		{
			return false;
		}
		TSpec256BGTest &T = R.Test[nTests++];
		T.nAddr = C.nAddr;
		T.bMapped = C.nAddr >= 0x4000;
		T.nMode = C.bLess ? 3 : 1;
		T.nWidth = 1;
		T.nMask = C.nMask;
		T.nExpected = C.bLess ? C.nValue : (C.nValue & C.nMask);
	}
	pGame->BGRules[pGame->nBGRules++] = R;
	return true;
}

static uint8_t K256Action (uint8_t n)
{
	return n == 0xFD || n == 0xFF ? SPEC256_BG_HOLD : n >= SPEC256_MAX_BG ? SPEC256_MAX_BG : n;
}

const char *Spec256LoadK256 (const uint8_t *pData, unsigned nSize, TSpec256Game *pGame)
{
	if (!Spec256IsK256 (pData, nSize))
	{
		return N_("No es un juego de Spec256 (.256)");
	}
	Defaults (pGame);

	// la memoria: 4000-FFFF son los bancos 5, 2 y 0
	static const unsigned Banks[3] = {5, 2, 0};
	for (unsigned s = 0; s < 3; s++)
	{
		memcpy (pGame->Mem[Banks[s]], pData + K256_MEM + s * 0x4000, 0x4000);
		for (unsigned o = 0; o < 0x4000; o++)
		{
			pGame->Planes[Banks[s]][o] = Word64 (pData + K256_PLANES + (s * 0x4000 + o) * 8);
		}
	}

	// los registros, en el orden del core (los del de Alberto)
	const uint8_t *r = pData + K256_REGS;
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
	pGame->bIFF1 = (r[26] & 0x04) != 0;
	pGame->bIFF2 = (r[26] & 0x08) != 0;
	pGame->IM = r[26] & 0x03;
	pGame->nBorder = r[27] & 0x07;
	if (nSize == K256_EXT)
	{
		return 0;			// (sin la cola: nada más)
	}

	// la cabecera
	const uint8_t *h = pData + K256_EXT;
	uint8_t nFlags = h[5];
	pGame->bPaper00InkFF = (nFlags & 0x02) != 0;
	pGame->bAttrHide = (nFlags & 0x04) != 0;
	pGame->bBkOverFF = (nFlags & 0x08) != 0;
	pGame->nUp = h[6];
	pGame->nDown = h[7];
	unsigned nBackgrounds = h[8];
	for (unsigned i = 0; i < 256; i++)
	{
		memcpy (pGame->Palette[i], h + 16 + i * 3, 3);
	}
	pGame->bPalette = true;

	// lo que sigue, cada parte si su bandera lo dice
	unsigned nNeeded = K256_HEAD + ((nFlags & 0x01) ? 0x4000 * 8 : 0) + ((nFlags & 0x10) ? 0x4000 * 8 : 0)
			 + nBackgrounds * SPEC256_BG_PIXELS + ((nFlags & 0x20) ? 8 + 5 * 0x4000 * 9 : 0)
			 + ((nFlags & 0x40) ? 160 : 0) + ((nFlags & 0x80) ? 64 : 0);
	if (nSize < K256_EXT + nNeeded)
	{
		return N_("Spec256: el .256 está cortado");
	}
	const uint8_t *p = h + K256_HEAD;
	for (unsigned nROM = 0; nROM < 2; nROM++)
	{
		if (nFlags & (nROM == 0 ? 0x01 : 0x10))
		{
			for (unsigned a = 0; a < 0x4000; a++, p += 8)
			{
				pGame->ROM[nROM][a] = Word64 (p);
			}
			pGame->bROM[nROM] = true;
		}
	}
	for (unsigned b = 0; b < nBackgrounds; b++, p += SPEC256_BG_PIXELS)
	{
		if (b < SPEC256_MAX_BG)
		{
			memcpy (pGame->Background[b], p, SPEC256_BG_PIXELS);
		}
	}
	pGame->nBackgrounds = nBackgrounds < SPEC256_MAX_BG ? nBackgrounds : SPEC256_MAX_BG;
	pGame->bBackground = pGame->nBackgrounds > 0;
	if (nFlags & 0x20)
	{
		// de 128K: el 7FFD y los bancos 1, 3, 4, 6 y 7
		pGame->b128K = true;
		pGame->nPort7FFD = p[0] & 0x3F;
		p += 8;
		static const unsigned Others[5] = {1, 3, 4, 6, 7};
		for (unsigned i = 0; i < 5; i++)
		{
			memcpy (pGame->Mem[Others[i]], p, 0x4000);
			p += 0x4000;
			for (unsigned o = 0; o < 0x4000; o++, p += 8)
			{
				pGame->Planes[Others[i]][o] = Word64 (p);
			}
		}
	}

	// las reglas de los fondos: las del bloque (los de DOS) o las de la
	// cabecera (las del .CFG: «NN: addr=VVh»)
	if (nFlags & 0x40)
	{
		const uint8_t *t = p;
		p += 160;
		pGame->bDOS = (t[0] & 0x01) != 0;
		pGame->bMono = (t[0] & 0x02) != 0;
		pGame->nBGDefault = t[1] == 0xFE ? SPEC256_MAX_BG : K256Action (t[1]);
		unsigned nLess = Word (t + 68);
		for (unsigned i = 0; i < 16; i++)
		{
			const uint8_t *q = t + 72 + i * 4;
			unsigned nNeed = Word (q + 1);
			if (q[0] == 0xFF || nNeed == 0)
			{
				continue;
			}
			TK256Cond Conds[16];
			unsigned nConds = 0;
			for (unsigned c = 0; c < 16; c++)
			{
				if (nNeed & (1 << c))
				{
					const uint8_t *e = t + 4 + c * 4;
					Conds[nConds++] = {(uint16_t) Word (e), e[2], e[3], (nLess & (1 << c)) != 0};
				}
			}
			// por dirección (las de varios bytes, juntas)
			for (unsigned a = 1; a < nConds; a++)
			{
				for (unsigned b = a; b > 0 && Conds[b].nAddr < Conds[b - 1].nAddr; b--)
				{
					TK256Cond x = Conds[b];
					Conds[b] = Conds[b - 1];
					Conds[b - 1] = x;
				}
			}
			K256Rule (Conds, nConds, q[0] == 0xFE ? SPEC256_MAX_BG : K256Action (q[0]), pGame);
		}
	}
	else if (h[9] > 0)
	{
		for (unsigned i = 0; i < 16 && i < h[9]; i++)
		{
			const uint8_t *q = h + 784 + i * 4;
			if (q[0] != 0xFF)
			{
				TK256Cond C = {(uint16_t) Word (q + 1), 0xFF, q[3], false};
				K256Rule (&C, 1, K256Action (q[0]), pGame);
			}
		}
		pGame->nBGDefault = SPEC256_BG_HOLD;
	}
	PhysTests (pGame);

	// las ventanas de lectura y las tablas de bytes al revés (cada carril
	// lee por su dirección en esas páginas)
	if (nFlags & 0x80)
	{
		for (unsigned i = 0; i < p[0] && i < 8; i++)
		{
			const uint8_t *w = p + 8 + i * 6;
			TSpec256Rule R = {w[0], w[1], w[2], w[3], (w[4] & 1) != 0, w[5]};
			AddRule (pGame, R);
		}
	}
	for (unsigned i = 0; i < 3; i++)
	{
		if (h[13 + i] != 0)
		{
			TSpec256Rule R = {h[13 + i], h[13 + i], 0, 0, false, 0};
			AddRule (pGame, R);
		}
	}
	return 0;
}
