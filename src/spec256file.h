//
// spec256file.h - Los juegos de Spec256: el .256 de Alberto Conde (el
// formato del core de MiSTer) y el paquete clásico de Spec256 y EmuZWin
// (.SNA + .GFX + .B00... + .CFG + .PAL + .GFB), del 48K
//
// Lo que necesita el emulador para jugarlo: la memoria del Z80, la de los 8
// planos (cada dirección, un byte por plano: el byte p del u64, el plano p,
// el bit p del color), los registros, los fondos y las reglas que los eligen
// (BGX1), la mezcla de colores con el atributo (.CFG), el renderizado (DOS o
// EmuZWin), la aritmética mono, las ventanas de lectura y los códigos
// cambiados para el maestro (RUL1), el juego de caracteres de la ROM en color
// (GRX1), el estado del AY (AYS1) y los créditos (CRD1).
//
// El paquete clásico no trae lo que cada juego necesita además de sus
// colores: eso sale de una tabla de los juegos conocidos (por el SHA-256 de
// su .GFX), la de las herramientas de SPEC256_MISTER (spec256_games.ini y las
// reglas de fondos de spec256_bg_rules.py, sacadas del ejecutable de Spec256
// de DOS), y de buscar en la memoria las tablas que solo reordenan bits.
//
// Los formatos (sin código de ellos): tools/*.py de SPEC256_MISTER (Alberto
// Conde, GPL-3) y docs/SIMD.md de karabas-go-core-spec256 (Andy Karpov).
//
// ZXMetalCircle
//
#ifndef _spec256file_h
#define _spec256file_h

#include <stdint.h>
#include "spec256.h"

#define SPEC256_BG_PIXELS	(256 * 192)
#define SPEC256_MAX_BG		8	// fondos (el .256, 4; el paquete clásico, hasta 8)
#define SPEC256_MAX_BGRULES	16
#define SPEC256_BG_HOLD		255	// la regla deja el fondo que había
#define SPEC256_MAX_MASTER	8

// Una condición de una regla de fondos (BGX1): los nWidth bytes de nAddr (en
// el 48K), con la máscara, comparados con nExpected (1 =, 2 ≠, 3 <, 4 ≥;
// 0, siempre). Fuera de la RAM del 48K, nInitial
struct TSpec256BGTest
{
	uint16_t nAddr;
	bool bMapped;
	uint8_t nMode, nWidth;
	uint32_t nMask, nExpected, nInitial;
};

// Una regla de fondos: si se cumplen las dos condiciones, el fondo nAction
// (0..SPEC256_MAX_BG - 1; uno de más, ninguno; SPEC256_BG_HOLD, el de antes)
struct TSpec256BGRule
{
	uint8_t nAction;
	TSpec256BGTest Test[2];
};

// Un código cambiado para el maestro (RUL1, «master opcode»): en las
// direcciones nFrom-nTo, si el byte cumple ((byte ^ nOp) & nMask) == 0, el
// maestro lee nValue y los planos el byte de la memoria (Knight Lore: el
// juego en color tiene NOP donde el original hace CPL)
struct TSpec256MasterRule
{
	uint16_t nFrom, nTo;
	uint8_t nOp, nMask, nValue;
};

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

	// los fondos (256 x 192, un índice por píxel) y cómo se eligen
	bool bBackground;		// hay fondo (el primero, al menos)
	unsigned nBackgrounds;		// cuántos (los que faltan, en blanco)
	uint8_t Background[SPEC256_MAX_BG][SPEC256_BG_PIXELS];
	uint8_t nBGDefault;		// sin regla que se cumpla (SPEC256_BG_HOLD: el de antes)
	unsigned nBGRules;
	TSpec256BGRule BGRules[SPEC256_MAX_BGRULES];

	// RUL1 (en el paquete clásico, de la tabla)
	bool bDOS;			// renderizado de DOS: C0-FF, la tinta; FF no pasa
	bool bMono;			// aritmética mono
	bool bAttrHide;			// tinta = papel: como en el Spectrum
	bool bIssue2;			// el puerto FE como un Issue 2
	bool bKeepF;			// PUSH AF tras POP AF: el F de cada plano
	bool bHoldData;			// (Army Moves: no se emula)
	unsigned nRules;
	TSpec256Rule Rules[SPEC256_MAX_RULES];
	unsigned nMaster;
	TSpec256MasterRule Master[SPEC256_MAX_MASTER];

	// la paleta (sin .PAL, la de Spec256)
	bool bPalette;
	uint8_t Palette[256][3];

	// el AY (AYS1)
	bool bAY;
	uint8_t nAYSelected;
	uint8_t AYRegs[16];

	// los créditos (CRD1, o de la tabla): el nombre del juego y quién lo
	// coloreó
	char Credit[2][33];

	// el .256 pide un core más nuevo (OPT1)
	bool bNewer;
};

// Un .256 (de 48K). 0 si va bien; si no, el error (en español, para T ())
const char *Spec256Load256 (const uint8_t *pData, unsigned nSize, TSpec256Game *pGame);

// Lee la parte pExt del paquete clásico (".SNA", ".CFG", ".B00".., ".PAL",
// ".GFB"; con '/' delante, un fichero de la misma carpeta: "/ROM0.GFX") a
// pBuffer: los bytes, o -1 si no está o no cabe en nMax
typedef int TSpec256ReadPart (const char *pExt, uint8_t *pBuffer, unsigned nMax, void *pParam);

// El paquete clásico: el .GFX y el resto con pReadPart (el .SNA de 48K hace
// falta). pName: el nombre del fichero, sin la carpeta (para reconocer los de
// DOS como los reconocía su programa)
const char *Spec256LoadClassic (const uint8_t *pGFX, unsigned nGFX, const char *pName,
				TSpec256ReadPart *pReadPart, void *pParam, TSpec256Game *pGame);

// ¿Es un .256 de Alberto Conde? (por el tamaño)
bool Spec256Is256 (unsigned nSize);

// El fondo que eligen las reglas en este cuadro (nSelected: el de antes).
// pRead lee la memoria del Z80
typedef uint8_t TSpec256ReadMem (uint16_t nAddress, void *pParam);
unsigned Spec256SelectBackground (const TSpec256BGRule *pRules, unsigned nRules, uint8_t nDefault,
				  unsigned nSelected, TSpec256ReadMem *pRead, void *pParam);

// La paleta de Spec256 (la de SPEC256.EXE v1.2: 6 bits por componente,
// escalados a 8 como round (v * 255 / 63))
extern const uint8_t Spec256Palette[256][3];

#endif
