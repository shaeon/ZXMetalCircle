//
// machine.h - Modelos de Spectrum y sus temporizaciones
//
// Constantes tomadas de JSpeccy (machine/MachineTypes.java)
// (c) José Luis Sánchez, GPLv3
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _zx_machine_h
#define _zx_machine_h

#include <circle/util.h>

#ifndef N_
#define N_(text)	(text)		// (como en i18n.h: se traduce donde se use, con T)
#endif

enum TCodeModel
{
	CodeModel48K,
	CodeModel128K,
	CodeModelPlus3
};

// El orden de los valores se mantiene por compatibilidad; el orden en que se
// recorren con F7 está en ModelList (más abajo)
enum TModel
{
	Model48K = 0,
	Model128K,
	ModelPlus2A,
	Model16K,
	ModelPlus2,		// +2 gris (Amstrad), electrónicamente un 128K
	ModelPlus3,		// +3: el +2A con disquetera
	ModelPlus3E,		// +3e: el +3 con las ROMs de Garry Lancaster y una ZXMMC
	ModelTK90X,		// Microdigital TK90X (clon brasileño del 48K)
	ModelTK95,		// Microdigital TK95 (sucesor del TK90X)
	Model128KEs,		// 128K español (Investrónica, 1985): el 128K con sus ROMs
	ModelInves,		// Inves Spectrum+ (Investrónica, 1986): un 48K con el TAHC10 de TI
	ModelTC2048,		// Timex Computer 2048 (Portugal, 1984): un 48K con el SCLD
	ModelTC2068,		// Timex Computer 2068 (Portugal, 1985): SCLD, ROM de 24K, DOCK/EXROM
	ModelTS2068,		// Timex Sinclair 2068 (EE. UU., 1983): el TC2068 a 60 Hz
	ModelUK2086,		// Unipolbrit Komputer 2086 (Polonia, 1986): el TC2068 con su ROM
	Model48KEs,		// ZX Spectrum+ español (Investrónica, 1985): el 48K con la ROM en castellano
	ModelPentagon,		// Pentagon 128 (URSS, 1991): el clon ruso más extendido (guia-pentagon.md)
	ModelPentagon512,	// Pentagon 512: el 128 con 512 KB (bits 6 y 7 del 7FFD)
	ModelPentagon1024,	// Pentagon 1024SL v2.2: 1 MB (bit 5 del 7FFD) y el puerto EFF7
	ModelScorpion,		// Scorpion ZS-256 (Leningrado, 1991): 256 KB, el puerto 1FFD,
				// ROM de 64 KB con el monitor y TR-DOS, sin contención
	ModelSpec256,		// Spec256 (Iñigo Ayo y David Goti, 1999): el 48K con AY que
				// juega los juegos coloreados a 256 colores (guia-spec256.md)
	ModelSpec256_128,	// Spec256 128K: el 128K con los planos de color, para los
				// juegos de 128K de EmuZWin (Vladimir Kladov)
	ModelCount
};

enum TTKULA
{
	TKULA50Hz,		// Microdigital a 50 Hz (Uruguay, Argentina)
	TKULA60Hz,		// Microdigital a 60 Hz (Brasil)
	TKULAFerranti		// Ferranti (los primeros de exportación): tiempos del 48K
};

// Registro de modelos: lo que distingue a cada uno fuera de sus tiempos (que
// están en MachineTiming). De aquí salen la lista de F7 (en este orden), el
// nombre en cmdline.txt (model=) y en la configuración, y las preguntas «¿tiene
// disquetera?», «¿es un TK?»... Un modelo nuevo se añade aquí (y sus tiempos
// en MachineTiming) en vez de en cada sitio que repasa los modelos.
enum TModelFamily
{
	ModelFamilySinclair,		// 16K, 48K, 48K+ español, 128K, 128K español
	ModelFamilyAmstrad,		// +2, +2A, +3 (y el +3e, que usa su hardware)
	ModelFamilyMicrodigital,	// TK90X, TK95
	ModelFamilyInvestronica,	// Inves Spectrum+
	ModelFamilyTimex,		// TC2048, TC2068, TS2068
	ModelFamilyPentagon,		// «Rusos»: los Pentagon 128, 512 y 1024 y el Scorpion ZS-256
	ModelFamilyZX8x,		// ZX81 y la ZX81+ (no están en ModelList: ver OtherModelList)
	ModelFamilyOther,		// «Otros»: Spec256, el Jupiter Ace y el SAM Coupé
	ModelFamilyCount
};

// Nombre de cada familia en F7 (nombres propios: no se traducen, salvo
// «Rusos», que se pasa por T () al enseñarlo; ver ModelFamilyLabel)
static constexpr const char *ModelFamilyName[ModelFamilyCount] = {"Sinclair", "Amstrad", "Microdigital", "Investrónica", "Timex", N_("Rusos"), "ZX80/ZX81", N_("Otros")};

#define MODEL_DISK	(1 << 0)	// disquetera del +3
#define MODEL_ZXMMC	(1 << 1)	// ZXMMC (+3e): su disco duro, sin la DivMMC
#define MODEL_TK	(1 << 2)	// ULA y ROMs de Microdigital (tkula=, tkrom=)
#define MODEL_48K	(1 << 3)	// 16K o 48K de Sinclair: Issue 2/3, su paleta
#define MODEL_SNOW	(1 << 4)	// ULA de Sinclair: el efecto nieve (no el +2A/+3 ni los TK)
#define MODEL_INVES	(1 << 5)	// TAHC10 del Inves: OUT al FE con AND de la RAM, RAM bajo
					// la ROM, FF en I:R en cada INT, sin bus flotante
#define MODEL_TIMEX	(1 << 6)	// SCLD de los Timex: puertos FF y F4, FE decodificado
					// entero, sin bus flotante, sin ULAplus (guia-timex.md)
#define MODEL_DOCK	(1 << 7)	// TC2068/TS2068: ROM de 24K (HOME + EXROM), paginación
					// de 8 KB con el puerto F4 y el bit 7 del FF (DOCK/EXROM)
#define MODEL_ONEJOY	(1 << 8)	// UK2086: un solo puerto de joystick Timex (en el sitio
					// del otro lleva el de impresora)
#define MODEL_PENTAGON	(1 << 9)	// Pentagon: bus flotante solo en el puerto FF; Beta 128;
					// sin contención ni nieve (en sus tiempos)
#define MODEL_P512	(1 << 10)	// Pentagon 512: 32 bancos de RAM, los bits 6 y 7 del 7FFD
					// eligen los de encima de los 128 KB (como Fuse)
#define MODEL_P1024	(1 << 11)	// Pentagon 1024SL v2.2 (también MODEL_P512): 64 bancos,
					// el bit 5 del 7FFD es el bit 5 del banco y el puerto EFF7
					// (modo 128K, RAM en 0000 y 16 colores), como Fuse
#define MODEL_SCORPION	(1 << 12)	// Scorpion ZS-256: 16 bancos, el puerto 1FFD (bit 0 la RAM 0
					// en 0000, bit 1 la ROM del monitor, bit 4 los bancos 8-15),
					// ROM de 64 KB con su TR-DOS (el Beta 128 lo lleva dentro),
					// sin contención, bus flotante solo en el puerto FF
#define MODEL_SPEC256	(1 << 13)	// Spec256: el 48K con AY; con un juego cargado, los 8
					// planos de color detrás del Z80 (spec256.h)
#define MODEL_INTTIMING	(1 << 14)	// 128K y +2 gris: la INT, temprana o tardía (ulatiming=)

// «Versión de la ROM» del +2A y el +3 (plus2aver=, plus3ver=): 41 (4.1 inglés),
// 40 (4.0 inglés) o es (española), de roms/plus3-41.rom, plus3-40.rom o
// plus3-es.rom (las del +2A y el +3 son las mismas). 0: el modelo no la tiene
static constexpr const char *ModelROMVersionOption (TModel Model)
{
	return Model == ModelPlus2A ? "plus2aver" : Model == ModelPlus3 ? "plus3ver" : 0;
}

// La que se usa si no se dice otra (la de los nombres de antes: plus2a.rom era
// la 4.1 y plus3.rom la 4.0)
static constexpr const char *ModelROMVersionDefault (TModel Model)
{
	return Model == ModelPlus2A ? "41" : "40";
}

struct TModelInfo
{
	TModel Model;
	const char *pKey;		// en cmdline.txt (model=) y en la configuración
	const char *pAlias;		// otro nombre que se acepta en model= (0 si no hay)
	TModelFamily Family;
	unsigned nFlags;		// MODEL_*
	const char *pLabel;		// corto, para la línea de su familia en F7

	// Su ROM en SD:/roms (fase 3e): la opción de la configuración que la
	// elige, el fichero por defecto (0: según el idioma, el +3e), el tamaño y
	// el nombre para el aviso de las que faltan (0: hay una incluida en el
	// kernel, la del 48K y la del 128K). pROMOption = 0: no tiene una propia
	// (el 16K usa la del 48K; los TK, las de tkrom= y tklang=)
	const char *pROMOption;
	const char *pROMFile;
	unsigned nROMSize;
	const char *pROMShort;
};

static constexpr TModelInfo ModelList[ModelCount] =
{
	{Model16K,    "16k",    0,     ModelFamilySinclair,     MODEL_48K | MODEL_SNOW, "16K",
	 0,           0,            0,       0},
	{Model48K,    "48k",    0,     ModelFamilySinclair,     MODEL_48K | MODEL_SNOW, "48K",
	 "rom48",     "48.rom",     0x4000,  0},
	// el Spectrum+ que Investrónica vendía en España en 1985: el de Sinclair
	// (placa Issue 6A) con teclado español y la ROM de 48K traducida (la del
	// 48 BASIC del 128K español, ya corregida, y la del Inves con el © de
	// Sinclair)
	{Model48KEs,  "48kes",  "48es", ModelFamilySinclair,    MODEL_48K | MODEL_SNOW, "48ES",
	 "rom48es",   "48es.rom",   0x4000,  "48K+ ES"},
	{Model128K,   "128k",   0,     ModelFamilySinclair,     MODEL_SNOW | MODEL_INTTIMING, "128K",
	 "rom128",    "128.rom",    0x8000,  0},
	{Model128KEs, "128kes", "128es", ModelFamilySinclair,   MODEL_SNOW | MODEL_INTTIMING, "128ES",
	 "rom128es",  "128es.rom",  0x8000,  "128K ES"},
	{ModelPlus2,  "plus2",  "+2",  ModelFamilyAmstrad,      MODEL_SNOW | MODEL_INTTIMING, "+2",
	 "romplus2",  "plus2.rom",  0x8000,  "+2"},
	{ModelPlus2A, "plus2a", "+2a", ModelFamilyAmstrad,      0, "+2A",
	 "romplus2a", "plus2a.rom", 0x10000, "+2A"},
	{ModelPlus3,  "plus3",  "+3",  ModelFamilyAmstrad,      MODEL_DISK, "+3",
	 "romplus3",  "plus3.rom",  0x10000, "+3"},
	{ModelPlus3E, "plus3e", "+3e", ModelFamilyAmstrad,      MODEL_DISK | MODEL_ZXMMC, "+3e",
	 "romplus3e", 0,            0x10000, "+3e"},
	{ModelTK90X,  "tk90x",  0,     ModelFamilyMicrodigital, MODEL_TK, "TK90X",
	 0,           0,            0,       0},
	{ModelTK95,   "tk95",   0,     ModelFamilyMicrodigital, MODEL_TK, "TK95",
	 0,           0,            0,       0},
	{ModelInves,  "inves",  0,     ModelFamilyInvestronica, MODEL_INVES, "Inves",
	 "rominves",  "inves.rom",  0x4000,  "Inves"},
	{ModelTC2048, "tc2048", 0,     ModelFamilyTimex, MODEL_TIMEX, "TC2048",
	 "romtc2048", "tc2048.rom", 0x4000,  "TC2048"},
	{ModelTC2068, "tc2068", 0,     ModelFamilyTimex, MODEL_TIMEX | MODEL_DOCK, "TC2068",
	 "romts2068", "ts2068.rom", 0x6000,  "TS2068"},
	// (la misma ROM que el TC2068, como el 16K con la del 48K)
	{ModelTS2068, "ts2068", 0,     ModelFamilyTimex, MODEL_TIMEX | MODEL_DOCK, "TS2068",
	 0,           0,            0,       0},
	// su ROM: la de MAME (uk2086_h.rom, 16 KB de HOME) con la EXROM del
	// TS2068 detrás; también vale solo con los 16 KB
	{ModelUK2086, "uk2086", 0,     ModelFamilyTimex, MODEL_TIMEX | MODEL_DOCK | MODEL_ONEJOY, "UK2086",
	 "romuk2086", "uk2086.rom", 0x6000,  "UK2086"},
	// el Pentagon 128 (1991), el clon ruso más extendido: un 128K sin
	// contención, con sus tiempos (71680 T por cuadro) y su ROM, la de MAME,
	// ZEsarUX y ESPectrum (128p-0 con el menú y TR-DOS, 128p-1)
	{ModelPentagon, "pentagon", "pentagon128", ModelFamilyPentagon, MODEL_PENTAGON, "P128",
	 "rompentagon", "pentagon.rom", 0x8000, "Pentagon"},
	// el Pentagon 512: el mismo con 512 KB de RAM (la ROM, la del 128, como
	// el 16K con la del 48K)
	{ModelPentagon512, "pentagon512", "p512", ModelFamilyPentagon, MODEL_PENTAGON | MODEL_P512, "P512",
	 0,           0,            0,       0},
	// el Pentagon 1024SL v2.2: 1 MB, con la misma ROM
	{ModelPentagon1024, "pentagon1024", "p1024", ModelFamilyPentagon, MODEL_PENTAGON | MODEL_P512 | MODEL_P1024, "P1024",
	 0,           0,            0,       0},
	// el Scorpion ZS-256 (1991): su ROM 2.95 de 64 KB (BASIC 128, BASIC 48,
	// el monitor y TR-DOS), la de ZEsarUX
	{ModelScorpion, "scorpion", "zs256", ModelFamilyPentagon, MODEL_SCORPION, "ZS256",
	 "romscorpion", "scorpion.rom", 0x10000, "Scorpion"},
	// Spec256: el 48K (con su ROM, como el 16K) y un AY, como el programa de
	// DOS y el core de MiSTer; los juegos (.256, .GFX) le dan los colores
	{ModelSpec256, "spec256", 0,   ModelFamilyOther, MODEL_48K | MODEL_SPEC256, "Spec256",
	 0,           0,            0,       0},
	// Spec256 128K: el 128K (con sus ROM), para los juegos de 128K de
	// EmuZWin, que los jugaba en un 128K
	// (en F7, «S.128K»: «Spec256 128K» ocupaba mucho en la línea de «Otros»)
	{ModelSpec256_128, "spec256-128", "spec256_128", ModelFamilyOther, MODEL_SPEC256, "S.128K",
	 0,           0,            0,       0}
};

// Fila de ModelList de cada TModel (el valor de TModel no es el orden de F7),
// para no recorrer la tabla en cada pregunta
static constexpr unsigned char ModelRow[ModelCount] =
{
	1,	// Model48K
	3,	// Model128K
	6,	// ModelPlus2A
	0,	// Model16K
	5,	// ModelPlus2
	7,	// ModelPlus3
	8,	// ModelPlus3E
	9,	// ModelTK90X
	10,	// ModelTK95
	4,	// Model128KEs
	11,	// ModelInves
	12,	// ModelTC2048
	13,	// ModelTC2068
	14,	// ModelTS2068
	15,	// ModelUK2086
	2,	// Model48KEs
	16,	// ModelPentagon
	17,	// ModelPentagon512
	18,	// ModelPentagon1024
	19,	// ModelScorpion
	20,	// ModelSpec256
	21	// ModelSpec256_128
};

static constexpr bool ModelRowsMatch (unsigned i = 0)
{
	return i == ModelCount || (ModelList[ModelRow[i]].Model == (TModel) i && ModelRowsMatch (i + 1));
}
static_assert (ModelRowsMatch (), "ModelRow no lleva a la fila de cada modelo");

static inline const TModelInfo &GetModelInfo (TModel Model)
{
	return ModelList[ModelRow[Model]];
}

// El modelo cuya ROM usa (los que no tienen una propia: el 16K la del 48K, el
// TS2068 la del TC2068 y los Pentagon 512 y 1024 la del 128)
static constexpr TModel ModelROMOwner (TModel Model)
{
	return   Model == Model16K || Model == ModelSpec256 ? Model48K : Model == ModelSpec256_128 ? Model128K
	       : Model == ModelTS2068 ? ModelTC2068
	       : Model == ModelPentagon512 || Model == ModelPentagon1024 ? ModelPentagon : Model;
}

// Los modelos con ROM propia en SD:/roms, en el orden de F7 (de ahí salen la
// carga de ROMs y sus listas en la configuración)
static constexpr unsigned CountModelROMs (unsigned i = 0)
{
	return i >= ModelCount ? 0 : (ModelList[i].pROMOption != 0 ? 1 : 0) + CountModelROMs (i + 1);
}
static constexpr unsigned ModelROMCount = CountModelROMs ();

// El n-ésimo de ellos
static inline const TModelInfo &GetModelROMInfo (unsigned nROM)
{
	for (unsigned i = 0; i < ModelCount; i++)
	{
		if (ModelList[i].pROMOption != 0 && nROM-- == 0)
		{
			return ModelList[i];
		}
	}
	return ModelList[0];
}

static inline bool ModelHas (TModel Model, unsigned nFlag)
{
	return (GetModelInfo (Model).nFlags & nFlag) != 0;
}

// El modelo de un nombre de cmdline.txt o de la configuración ("plus2a" o
// "+2a", sin mirar mayúsculas); 0 si no es ninguno
static inline const TModelInfo *FindModel (const char *pName)
{
	for (unsigned i = 0; i < ModelCount; i++)
	{
		if (   strcasecmp (pName, ModelList[i].pKey) == 0
		    || (ModelList[i].pAlias != 0 && strcasecmp (pName, ModelList[i].pAlias) == 0))
		{
			return &ModelList[i];
		}
	}
	return 0;
}

// Opciones que cada modelo tiene puestas o no (turbosound=): la lista de los
// modelos que la tienen, separados por comas ("pentagon,128k"); "0" ninguno
// y "1" todos los que pueden llevarla. Como máscara, el bit de cada TModel.
// El TurboSound va con el AY en los puertos del 128K: no en los Timex (el
// del 2068 va en F5 y F6) ni el Inves (sin interfaz AY)
static inline bool ModelCanTurboSound (TModel Model)
{
	return !ModelHas (Model, MODEL_TIMEX | MODEL_INVES);
}

// El Beta 128 (beta128=), como ESPectrum: en los 16K, 48K, 48ES, TK, 128K,
// 128K español y +2, con TR-DOS cuando el BASIC de 48K está puesto. No en el
// +2A/+3/+3e (ESPectrum tampoco: otra paginación), los Timex (su puerto FF),
// el Inves ni el Pentagon (lo lleva siempre)
static inline bool ModelCanBeta (TModel Model)
{
	switch (Model)
	{
	case Model16K: case Model48K: case Model48KEs: case ModelTK90X: case ModelTK95:
	case Model128K: case Model128KEs: case ModelPlus2:
		return true;
	default:
		return false;
	}
}

// Las tarjetas de sonido de 8 bits, en los modelos para los que se hicieron
// (si hace falta, se añaden más): el SpecDrum de Cheetah, en los de Sinclair
// y el TC2048 (como Fuse); el Soundrive, en los rusos
static inline bool ModelCanSpecDrum (TModel Model)
{
	return GetModelInfo (Model).Family == ModelFamilySinclair || Model == ModelTC2048;
}
static inline bool ModelCanSoundrive (TModel Model)
{
	return ModelHas (Model, MODEL_PENTAGON | MODEL_SCORPION);
}

// MIDI Out (midiout.h): los que tienen el conector RS232/MIDI, con el bit 2
// del puerto A del AY: el 128K, el 128K español, el +2, el +2A, el +3 y el +3e
static inline bool ModelCanMIDI (TModel Model)
{
	switch (Model)
	{
	case Model128K: case Model128KEs: case ModelPlus2:
	case ModelPlus2A: case ModelPlus3: case ModelPlus3E:
		return true;
	default:
		return false;
	}
}

typedef bool TModelCan (TModel Model);

static inline unsigned ModelMaskFromList (const char *pList, TModelCan *pCan = ModelCanTurboSound)
{
	if (strcmp (pList, "1") == 0)
	{
		unsigned nMask = 0;
		for (unsigned i = 0; i < ModelCount; i++)
		{
			nMask |= pCan (ModelList[i].Model) ? 1U << ModelList[i].Model : 0;
		}
		return nMask;
	}
	unsigned nMask = 0;
	while (*pList != '\0')
	{
		char Name[16];
		unsigned n = 0;
		while (*pList != '\0' && *pList != ',')
		{
			if (n < sizeof Name - 1)
			{
				Name[n++] = *pList;
			}
			pList++;
		}
		Name[n] = '\0';
		if (*pList == ',')
		{
			pList++;
		}
		const TModelInfo *pInfo = FindModel (Name);
		if (pInfo != 0)
		{
			nMask |= 1U << pInfo->Model;
		}
	}
	return nMask;
}

// (la de arriba al revés; "1" si están todos, "0" si ninguno). Cada modelo,
// con el más corto de sus dos nombres (p512, zs256; no +2a), para que la lista quepa
// en la opción (SETTING_VALUE_LEN)
static inline void ModelListFromMask (unsigned nMask, char *pOut, unsigned nSize, TModelCan *pCan = ModelCanTurboSound)
{
	nMask &= ModelMaskFromList ("1", pCan);
	if (nMask == ModelMaskFromList ("1", pCan))
	{
		strcpy (pOut, "1");
		return;
	}
	pOut[0] = '\0';
	unsigned n = 0;
	for (unsigned i = 0; i < ModelCount; i++)
	{
		if (nMask & (1U << ModelList[i].Model))
		{
			const char *pName = ModelList[i].pKey;
			if (   ModelList[i].pAlias != 0 && ModelList[i].pAlias[0] != '+'
			    && strlen (ModelList[i].pAlias) < strlen (pName))
			{
				pName = ModelList[i].pAlias;
			}
			unsigned nLen = strlen (pName);
			if (n + nLen + 2 > nSize)
			{
				break;
			}
			if (n > 0)
			{
				pOut[n++] = ',';
			}
			strcpy (pOut + n, pName);
			n += nLen;
		}
	}
	if (n == 0)
	{
		strcpy (pOut, "0");
	}
}

// Los modelos que no son un Spectrum (fases Z1 y Z2, ver guia-zx81.md): la
// marca ZX80/ZX81 de F7, por orden de salida, y el Jupiter Ace y el SAM Coupé
// (en «Otros», detrás de los Spec256). En F7 y en la configuración van detrás de los del
// registro: su fila es ModelCount + n. La ZX81+ de Paul Farrow es un cartucho
// del 128K (kernelzx81.cpp); los ZX80 y ZX81, su propia máquina
// (zx81machine.h), en el orden de TZX8xBoard; el Ace y el SAM Coupé, las suyas
// (jupiterace.h y samcoupe.h)
enum TOtherModel
{
	OtherZX80,		// con su ROM de 4K
	OtherZX80ROM8K,		// con la de 8K (la del ZX81)
	OtherZX81,
	OtherZX81Plus,
	OtherJupiterAce,
	OtherSAMCoupe,
	OtherModelCount
};

struct TOtherModelInfo
{
	const char *pKey;		// en cmdline.txt (model=) y en la configuración
	const char *pLabel;		// corto, para la línea de su marca en F7
	const char *pName;		// en F7 (se traduce con T)
	TModelFamily Family;		// su marca en F7
};

static constexpr TOtherModelInfo OtherModelList[OtherModelCount] =
{
	{"zx80",     "ZX80",  "Sinclair ZX80", ModelFamilyZX8x},
	{"zx80-8k",  "ZX80/8K", "Sinclair ZX80 (ROM 8K)", ModelFamilyZX8x},
	{"zx81",     "ZX81",  "Sinclair ZX81", ModelFamilyZX8x},
	{"zx81plus", "ZX81+", N_("ZX81+ en el 128K (Paul Farrow)"), ModelFamilyZX8x},
	{"ace",      "Ace",   "Jupiter Ace", ModelFamilyOther},
	{"sam",      "SAM",   "SAM Coupé", ModelFamilyOther},
};

// La marca de un modelo por su fila (ModelCount + n: los otros)
static inline unsigned ModelRowFamily (unsigned nRow)
{
	return nRow < ModelCount ? (unsigned) ModelList[nRow].Family
	       : nRow < ModelCount + OtherModelCount ? (unsigned) OtherModelList[nRow - ModelCount].Family
	       : (unsigned) ModelFamilyZX8x;
}

// El modelo de los otros (OtherZX81...) por su nombre, o OtherModelCount
static inline unsigned FindOtherModel (const char *pName)
{
	for (unsigned i = 0; i < OtherModelCount; i++)
	{
		if (strcasecmp (pName, OtherModelList[i].pKey) == 0)
		{
			return i;
		}
	}
	return OtherModelCount;
}

struct TMachineTiming
{
	const char *pName;
	const char *pShortName;
	TCodeModel CodeModel;
	unsigned nClockFreq;
	int nTstatesFrame;
	int nTstatesLine;
	int nUpBorderWidth;
	int nScanLines;
	int nFirstScrByte;
	int nLastScrUpdate;
	int nOutOffset;
	int nOutBorderOffset;
	int nLengthINT;
	bool bHasAY;
	int nPaperCol;		// columna de la línea en la que empieza el papel (0 si no se
				// indica; 96 en la ULA de Microdigital de los TK)
	bool bNoContention;	// sin contención (el Inves)
	int nTopBorderEnd;	// líneas de borde de arriba que van al final del cuadro,
				// antes de la INT (0 si no; 59 en el Inves, cuya INT
				// llega 212 T antes del papel)
	bool bGenericULA;	// la imagen con los tiempos de esta tabla, como en el
				// 48K, aunque la memoria sea la del 128K (el Pentagon)
	int nBorderStep;	// t-states de cada cambio del borde (0 = 4, 8 píxeles,
				// la ULA de Sinclair; 1 en el Pentagon: 2 píxeles)
};

static const TMachineTiming MachineTiming[ModelCount] =
{
	// 48K
	{"ZX Spectrum 48K", "48k", CodeModel48K, 3500000, 69888, 224, 64, 312,
	 14336, 57246, 3, 0, 32, false},
	// 128K
	{"ZX Spectrum 128K", "128k", CodeModel128K, 3546900, 70908, 228, 63, 311,
	 14362, 58040, 1, 2, 36, true},
	// +2A
	{"ZX Spectrum +2A", "+2A", CodeModelPlus3, 3546900, 70908, 228, 63, 311,
	 14364, 58044, 1, -1, 32, true},
	// 16K (mismas temporizaciones que el 48K)
	{"ZX Spectrum 16K", "16k", CodeModel48K, 3500000, 69888, 224, 64, 312,
	 14336, 57246, 3, 0, 32, false},
	// +2 gris (mismas temporizaciones que el 128K)
	{"ZX Spectrum +2", "+2", CodeModel128K, 3546900, 70908, 228, 63, 311,
	 14362, 58040, 1, 2, 36, true},
	// +3 (mismas temporizaciones que el +2A)
	{"ZX Spectrum +3", "+3", CodeModelPlus3, 3546900, 70908, 228, 63, 311,
	 14364, 58044, 1, -1, 32, true},
	// +3e (mismo hardware que el +3)
	{"ZX Spectrum +3e", "+3e", CodeModelPlus3, 3546900, 70908, 228, 63, 311,
	 14364, 58044, 1, -1, 32, true},
	// TK90X y TK95 con ULA Ferranti: los tiempos del 48K (los primeros de
	// exportación a Uruguay y Argentina). La ULA de Microdigital (50 y 60 Hz)
	// tiene otros tiempos y vendrá aparte.
	{"Microdigital TK90X", "tk90x", CodeModel48K, 3500000, 69888, 224, 64, 312,
	 14336, 57246, 3, 0, 32, false},
	{"Microdigital TK95", "tk95", CodeModel48K, 3500000, 69888, 224, 64, 312,
	 14336, 57246, 3, 0, 32, false},
	// 128K español (mismo hardware y temporizaciones que el 128K inglés)
	{"ZX Spectrum 128K español", "128K ES", CodeModel128K, 3546900, 70908, 228, 63, 311,
	 14362, 58040, 1, 2, 36, true},
	// Inves Spectrum+: el TAHC10 de Texas Instruments en vez de la ULA. Reloj
	// de 17,7345 MHz / 5, 228 T por línea y 311 líneas (como el 128K), sin
	// contención; la INT llega 212 T antes de que lea el primer byte de la
	// pantalla (medido con analizador lógico, imd.guru), así que las 59
	// líneas del borde de arriba son las últimas del cuadro. Pulso de INT de
	// 36 T, como pico-spec-inves (nadie lo ha medido).
	{"Inves Spectrum+", "Inves", CodeModel48K, 3546900, 70908, 228, 0, 311,
	 212, 212 + 191 * 228 + 126, 1, 2, 36, false, 212, true, 59},
	// Timex Computer 2048: los tiempos del 48K, pero el SCLD empieza a leer
	// la pantalla 15 t-states antes (Fuse/libspectrum: primer píxel en
	// 14321, contención desde 14320); INT de 32 T. El papel empieza en la
	// columna -15 de cada línea (14321 = 64 x 224 - 15)
	{"Timex Computer 2048", "TC2048", CodeModel48K, 3500000, 69888, 224, 64, 312,
	 14321, 57246 - 15, 3, 0, 32, false, -15},
	// Timex Computer 2068: los mismos tiempos que el TC2048 (Fuse/libspectrum),
	// con el AY en los puertos F5 y F6 (a la mitad del reloj: 1,75 MHz)
	{"Timex Computer 2068", "TC2068", CodeModel48K, 3500000, 69888, 224, 64, 312,
	 14321, 57246 - 15, 3, 0, 32, true, -15},
	// Timex Sinclair 2068: el SCLD a 60 Hz (Fuse/libspectrum): reloj de
	// 3,528 MHz, 224 T por línea y 262 líneas (24 de borde arriba, 192 de
	// papel, 25 abajo y 21 de retrazado), primer píxel en 9169 (= 41 x 224
	// - 15) e INT de 32 T. El AY, a la mitad: 1,764 MHz
	{"Timex Sinclair 2068", "TS2068", CodeModel48K, 3528000, 58688, 224, 41, 262,
	 9169, 9169 + 191 * 224 + 126, 3, 0, 32, true, -15},
	// Unipolbrit Komputer 2086: PAL a 3,5 MHz, como el TC2068
	{"Unipolbrit Komputer 2086", "UK2086", CodeModel48K, 3500000, 69888, 224, 64, 312,
	 14321, 57246 - 15, 3, 0, 32, true, -15},
	// ZX Spectrum+ español: el Spectrum+ de Sinclair, con los tiempos del 48K
	{"ZX Spectrum+ español", "48K+ ES", CodeModel48K, 3500000, 69888, 224, 64, 312,
	 14336, 57246, 3, 0, 32, false},
	// Pentagon 128: 3,5 MHz (14 MHz / 4), 224 T por línea y 320 líneas:
	// 71680 T por cuadro, 48,83 cuadros por segundo (20480 us, como
	// ESPectrum; Fuse lo pone a 3,584 MHz para que salga a 50). La INT, de
	// 36 T, al principio del borrado vertical: 16 líneas de borrado y 64 de
	// borde antes del papel (80); el papel, 3648 T después que en el 48K
	// (ESPectrum, calibrado con demos: 17983 frente a 14335; Fuse dice 17988).
	// Las líneas empiezan 64 T antes del papel (nPaperCol). Sin contención.
	// El borde cambia en cualquier t-state (2 píxeles; sin el latch de 8
	// píxeles de la ULA de Sinclair), como en ESPectrum: un OUT al FE con el
	// t-state t (después del primer ciclo de E/S) pinta el color nuevo desde
	// el t + 1, y el borde está 3 T por detrás del papel (su píxel 0, en la
	// columna 67 de la línea; ESPectrum, y Fuse da 17988 para el primer
	// píxel): desfase del borde -2 con el papel en la columna 64.
	{"Pentagon 128", "Pentagon", CodeModel128K, 3500000, 71680, 224, 80, 320,
	 17984, 17984 + 191 * 224 + 126, 3, -2, 36, true, 64, true, 0, true, 1},
	// Pentagon 512: los mismos tiempos
	{"Pentagon 512", "Pentagon 512", CodeModel128K, 3500000, 71680, 224, 80, 320,
	 17984, 17984 + 191 * 224 + 126, 3, -2, 36, true, 64, true, 0, true, 1},
	// Pentagon 1024: los mismos tiempos
	{"Pentagon 1024", "Pentagon 1024", CodeModel128K, 3500000, 71680, 224, 80, 320,
	 17984, 17984 + 191 * 224 + 126, 3, -2, 36, true, 64, true, 0, true, 1},
	// Scorpion ZS-256: como ZEsarUX (y Xpeccy), los tiempos del 48K (224 T
	// por línea, 312 líneas, el papel en la línea 64) sin contención, con
	// INT de 36 T; la imagen, como la del 48K
	{"Scorpion ZS-256", "Scorpion", CodeModel128K, 3500000, 69888, 224, 64, 312,
	 14336, 57246, 3, 0, 36, true, 0, true, 0, true},
	// Spec256: los tiempos del 48K, con el AY (en 0xFFFD y 0xBFFD, como el
	// interfaz AY del 48K)
	{"Spec256", "Spec256", CodeModel48K, 3500000, 69888, 224, 64, 312,
	 14336, 57246, 3, 0, 32, true},
	// Spec256 128K: los tiempos del 128K
	{"Spec256 128K", "Spec256 128K", CodeModel128K, 3546900, 70908, 228, 63, 311,
	 14362, 58040, 1, 2, 36, true}
};

// El 48K de Sinclair, inglés o español (no el 16K): la LEC, el altavoz...
static inline bool IsSinclair48K (TModel Model)
{
	return Model == Model48K || Model == Model48KEs;
}
// TK90X y TK95 con la ULA de Microdigital (la que hicieron clonando la de
// Ferranti; funciona a 50 y a 60 Hz). Tiempos de ESPectrum: 228 T-states por
// línea, el papel empieza 96 T-states después del principio de la línea y el
// reloj es de unos 3,58 MHz (3,5 MHz x 1,021591929, el ajuste de cinta de
// ESPectrum). [modelo: 0 TK90X, 1 TK95][ULA: 0 a 50 Hz, 1 a 60 Hz]
static const TMachineTiming TKMicroTiming[2][2] =
{
	{
		{"Microdigital TK90X", "tk90x", CodeModel48K, 3575572, 71136, 228, 64, 312,
		 14688, 58362, 3, 0, 32, false, 96},
		{"Microdigital TK90X", "tk90x", CodeModel48K, 3575572, 59736, 228, 38, 262,
		 8760, 52434, 3, 0, 32, false, 96}
	},
	{
		{"Microdigital TK95", "tk95", CodeModel48K, 3575572, 71136, 228, 64, 312,
		 14688, 58362, 3, 0, 32, false, 96},
		{"Microdigital TK95", "tk95", CodeModel48K, 3575572, 59736, 228, 38, 262,
		 8760, 52434, 3, 0, 32, false, 96}
	}
};


// Geometría de la imagen generada: el borde más grande ("Huge border" de JSpeccy).
// Los demás tamaños de borde se obtienen recortando esta imagen al mostrarla.
#define BORDER_LEFT	64
#define BORDER_RIGHT	64
#define BORDER_TOP	56
#define BORDER_BOTTOM	56
#define SCREEN_WIDTH	(BORDER_LEFT + 256 + BORDER_RIGHT)	// 384
#define SCREEN_HEIGHT	(BORDER_TOP + 192 + BORDER_BOTTOM)	// 304

#define MAX_TSTATES_FRAME	72000	// mayor que cualquier nTstatesFrame + margen (TK a 50 Hz: 71136)

#endif
