//
// spec256file.cpp - Los juegos de Spec256: el .256 y el paquete clásico
// (ver spec256file.h)
//
// ZXMetalCircle
//
#include "spec256file.h"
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
#define BGX_END		(BG_END + 8 + 3 * SPEC256_BG_PIXELS + 8 * 64)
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
	pGame->bDOS = pGame->bMono = pGame->bAttrHide = false;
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

// El texto de los créditos: sin los espacios de los lados
static void SetCredit (char *pOut, const uint8_t *pIn)
{
	unsigned nFirst = 0, nLast = 32;
	while (nFirst < 32 && pIn[nFirst] == ' ')
	{
		nFirst++;
	}
	while (nLast > nFirst && pIn[nLast - 1] == ' ')
	{
		nLast--;
	}
	unsigned n = 0;
	for (unsigned i = nFirst; i < nLast; i++)
	{
		pOut[n++] = pIn[i] >= 0x20 && pIn[i] < 0x7F ? (char) pIn[i] : '?';
	}
	pOut[n] = '\0';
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

	if (nSize >= BG_END)
	{
		memcpy (pGame->Background, pData + BG_AT, SPEC256_BG_PIXELS);
		pGame->bBackground = true;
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

	if (nSize >= RUL_END && memcmp (pData + RUL_AT, "RUL1", 4) == 0)
	{
		uint8_t nFlags = pData[RUL_AT + 5];
		pGame->bDOS = (nFlags & 0x01) != 0;
		pGame->bMono = (nFlags & 0x02) != 0;
		pGame->bAttrHide = (nFlags & 0x20) != 0;
	}

	if (nSize >= AYS_END && memcmp (pData + AYS_AT, "AYS1", 4) == 0)
	{
		pGame->bAY = true;
		pGame->nAYSelected = pData[AYS_AT + 4];
		memcpy (pGame->AYRegs, pData + AYS_AT + 5, 16);
	}

	if (nSize >= CRD_END && memcmp (pData + CRD_AT, "CRD1", 4) == 0)
	{
		SetCredit (pGame->Credit[0], pData + CRD_AT + 4);
		SetCredit (pGame->Credit[1], pData + CRD_AT + 4 + 32);
	}

	if (nSize >= OPT_END && memcmp (pData + OPT_AT, "OPT1", 4) == 0)
	{
		pGame->bNewer = pData[OPT_AT + 4] > CORE_LEVEL;
	}

	return 0;
}

// El .CFG: líneas nombre=valor (las de los fondos, «NN: ...», más adelante)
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
		bool bNegative = j < nEnd && pCFG[j] == '-';
		if (bNegative)
		{
			j++;
		}
		if (j >= nEnd || !isdigit (pCFG[j]))
		{
			continue;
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

const char *Spec256LoadClassic (const uint8_t *pSNA, unsigned nSNA, const uint8_t *pGFX, unsigned nGFX,
				const uint8_t *pCFG, unsigned nCFG, const uint8_t *pB00, unsigned nB00,
				const uint8_t *pPAL, unsigned nPAL, TSpec256Game *pGame)
{
	if (nSNA == 131103)
	{
		return N_("Spec256: los juegos de 128K, todavía no");
	}
	if (pSNA == 0 || nSNA != 27 + 0xC000)
	{
		return N_("Spec256: falta el .SNA de 48K");
	}
	if (pGFX == 0 || nGFX != 0xC000 * 8)
	{
		return N_("Spec256: el .GFX no es de 393216 bytes");
	}
	Defaults (pGame);

	// el .SNA: el PC está en la pila; se empieza en el RETN de la ROM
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
	pGame->PC = 0x0072;
	if (pGame->SP < 0x4000 || pGame->SP == 0xFFFF)
	{
		return N_("Spec256: el .SNA no es válido (la pila)");
	}

	// la memoria; sin color, el byte en los 8 planos
	for (unsigned a = 0; a < 0xC000; a++)
	{
		uint8_t b = pSNA[27 + a];
		pGame->Mem[a] = b;
		uint64_t n = Transpose (pGFX + a * 8);
		pGame->Planes[a] = n == Rep ((uint8_t) n) ? Rep (b) : n;
	}

	// el .CFG; sin él, los de Spec256 de DOS (los 12 clásicos no lo traen)
	if (pCFG != 0 && nCFG > 0)
	{
		int n;
		if (CFGValue (pCFG, nCFG, "UpColorsMixed", &n))	 pGame->nUp = (uint8_t) n;
		if (CFGValue (pCFG, nCFG, "DownColorsMixed", &n)) pGame->nDown = (uint8_t) n;
		if (CFGValue (pCFG, nCFG, "UseBrightInMix", &n))	 pGame->bBrightInMix = n != 0;
		if (CFGValue (pCFG, nCFG, "UpMixPaper", &n))	 pGame->bUpMixPaper = n != 0;
		if (CFGValue (pCFG, nCFG, "DownMixPaper", &n))	 pGame->bDownMixPaper = n != 0;
		if (CFGValue (pCFG, nCFG, "BkOverFF", &n))	 pGame->bBkOverFF = n != 0;
	}
	else
	{
		pGame->bDOS = true;
		pGame->bMono = true;
	}

	// el fondo: el centro de los 320 x 200
	if (pB00 != 0 && nB00 == 64000)
	{
		for (unsigned y = 0; y < 192; y++)
		{
			memcpy (pGame->Background + y * 256, pB00 + (4 + y) * 320 + 32, 256);
		}
		pGame->bBackground = true;
	}

	// la paleta del juego (6 bits por componente, como la de VGA)
	if (pPAL != 0 && nPAL == 768)
	{
		for (unsigned i = 0; i < 256; i++)
		{
			for (unsigned c = 0; c < 3; c++)
			{
				unsigned v = pPAL[i * 3 + c] & 0x3F;
				pGame->Palette[i][c] = (uint8_t) ((v * 510 + 63) / 126);
			}
		}
		pGame->bPalette = true;
	}

	return 0;
}
