//
// spec256file.h - Los juegos de Spec256: el .256 de Alberto Conde (el
// formato del core de MiSTer) y el paquete clásico de Spec256 y EmuZWin
// (.SNA + .GFX + .B00 + .CFG + .PAL), del 48K
//
// Lo que necesita el emulador para jugarlo: la memoria del Z80, la de los 8
// planos (cada dirección, un byte por plano: el byte p del u64, el plano p,
// el bit p del color), los registros, el fondo, la mezcla de colores con el
// atributo (.CFG), el renderizado (DOS o EmuZWin), la aritmética mono, el
// juego de caracteres de la ROM en color (GRX1), el estado del AY (AYS1) y
// los créditos (CRD1).
//
// Los formatos (sin código de ellos): tools/sna_gfx_to_256.py,
// tools/cfg_to_256.py y tools/spec256_rules.py de SPEC256_MISTER (Alberto
// Conde, GPL-3), y docs/SIMD.md de karabas-go-core-spec256 (Andy Karpov).
//
// ZXMetalCircle
//
#ifndef _spec256file_h
#define _spec256file_h

#include <stdint.h>

#define SPEC256_BG_PIXELS	(256 * 192)

struct TSpec256Game
{
	// la RAM del 48K (0x4000-0xFFFF): la del Z80 y la de los planos
	uint8_t Mem[0xC000];
	uint64_t Planes[0xC000];

	// el juego de caracteres de la ROM (0x3D00-0x3FFF) en color (GRX1)
	bool bROMFont;
	uint64_t ROMFont[0x300];

	// los registros (PC, el del .SNA de 48K: 0x0072, el RETN de la ROM)
	uint16_t AF, BC, DE, HL, AF2, BC2, DE2, HL2, IX, IY, SP, PC;
	uint8_t I, R, IM, nBorder;
	bool bIFF1, bIFF2;

	// la mezcla con el atributo (.CFG): los nUp índices de arriba y los
	// nDown de abajo, la media con la tinta (o el papel)
	uint8_t nUp, nDown;
	bool bBrightInMix, bUpMixPaper, bDownMixPaper;
	bool bBkOverFF;			// el fondo también en el FF (salvo tinta 7)

	// el fondo (256 x 192, un índice por píxel)
	bool bBackground;
	uint8_t Background[SPEC256_BG_PIXELS];

	// RUL1 (en el paquete clásico: sin .CFG, los de Spec256 de DOS)
	bool bDOS;			// renderizado de DOS: C0-FF, la tinta; FF no pasa
	bool bMono;			// aritmética mono
	bool bAttrHide;			// tinta = papel: como en el Spectrum

	// la paleta (sin .PAL, la de Spec256)
	bool bPalette;
	uint8_t Palette[256][3];

	// el AY (AYS1)
	bool bAY;
	uint8_t nAYSelected;
	uint8_t AYRegs[16];

	// los créditos (CRD1): el nombre del juego y quién lo coloreó
	char Credit[2][33];

	// el .256 pide un core más nuevo (OPT1)
	bool bNewer;
};

// Un .256 (de 48K). 0 si va bien; si no, el error (en español, para T ())
const char *Spec256Load256 (const uint8_t *pData, unsigned nSize, TSpec256Game *pGame);

// El paquete clásico: el .SNA de 48K y el .GFX (los dos hacen falta), y el
// .CFG, el .B00 (320 x 200: se toma el centro) y el .PAL si los hay (0)
const char *Spec256LoadClassic (const uint8_t *pSNA, unsigned nSNA, const uint8_t *pGFX, unsigned nGFX,
				const uint8_t *pCFG, unsigned nCFG, const uint8_t *pB00, unsigned nB00,
				const uint8_t *pPAL, unsigned nPAL, TSpec256Game *pGame);

// ¿Es un .256 de Alberto Conde? (por el tamaño)
bool Spec256Is256 (unsigned nSize);

// La paleta de Spec256 (la de SPEC256.EXE v1.2: 6 bits por componente,
// escalados a 8 como round (v * 255 / 63))
extern const uint8_t Spec256Palette[256][3];

#endif
