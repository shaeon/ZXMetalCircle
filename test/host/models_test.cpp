// El registro de modelos (machine.h): de él salen model=, F7 (por familias,
// con el nombre corto de cada modelo), las opciones
// en gris de la configuración y, desde la fase 3e, las ROMs de cada modelo
// (la opción que la elige, su fichero, su tamaño y el nombre del aviso de las
// que faltan). Se compara con la tabla de ROMs que tenía el kernel, copiada
// aquí tal cual, y se mira que FindModel y ModelHas sigan dando lo mismo.
//
//   g++ -O2 -std=c++17 -I. -I$S -o models_test models_test.cpp
#include <cstddef>
#include "machine.h"
#include <stdio.h>
#include <string.h>

static int fails = 0;
static void chk (const char *n, bool ok) { printf ("%s %s\n", ok ? "ok   " : "FALLO", n); if (!ok) fails++; }

static bool Same (const char *a, const char *b) { return a == b || (a != 0 && b != 0 && strcmp (a, b) == 0); }

// kernel.cpp, s_ModelROMs (hasta la fase 3d)
static const struct { const char *pOption, *pDefault; unsigned nSize; TModel Model; const char *pShort; } Old[] =
{
	{"rom48",     "48.rom",     0x4000,  Model48K,    0},
	{"rom48es",   "48es.rom",   0x4000,  Model48KEs,  "48K+ ES"},	// nueva (Spectrum+ español)
	{"rom128",    "128.rom",    0x8000,  Model128K,   0},
	{"rom128es",  "128es.rom",  0x8000,  Model128KEs, "128K ES"},	// nueva (fase 4)
	{"romplus2",  "plus2.rom",  0x8000,  ModelPlus2,  "+2"},
	{"romplus2a", "plus2a.rom", 0x10000, ModelPlus2A, "+2A"},
	{"romplus3",  "plus3.rom",  0x10000, ModelPlus3,  "+3"},
	{"romplus3e", 0,            0x10000, ModelPlus3E, "+3e"},
	{"rominves",  "inves.rom",  0x4000,  ModelInves,  "Inves"},		// nueva (fase 4)
	{"romtc2048", "tc2048.rom", 0x4000,  ModelTC2048, "TC2048"},		// nueva (fase 4, Timex)
	{"romts2068", "ts2068.rom", 0x6000,  ModelTC2068, "TS2068"},		// nueva (fase 4, Timex)
	{"romuk2086", "uk2086.rom", 0x6000,  ModelUK2086, "UK2086"},		// nueva (fase 4, Timex, T4)
	{"rompentagon", "pentagon.rom", 0x8000, ModelPentagon, "Pentagon"},	// nueva (Pentagon, P0)
	{"romscorpion", "scorpion.rom", 0x10000, ModelScorpion, "Scorpion"},	// nueva (Scorpion, S0)
};

int main ()
{
	chk ("los modelos con ROM propia", ModelROMCount == sizeof Old / sizeof Old[0]);
	bool bSame = true;
	for (unsigned i = 0; i < ModelROMCount && i < sizeof Old / sizeof Old[0]; i++)
	{
		const TModelInfo &M = GetModelROMInfo (i);
		bool b =    M.Model == Old[i].Model && Same (M.pROMOption, Old[i].pOption)
			 && Same (M.pROMFile, Old[i].pDefault) && M.nROMSize == Old[i].nSize
			 && Same (M.pROMShort, Old[i].pShort);
		if (!b) printf ("  distinta: %u (%s)\n", i, M.pKey);
		bSame = bSame && b;
	}
	chk ("las ROMs del registro, como la tabla que tenía el kernel (y en su orden)", bSame);

	chk ("16K y TK sin ROM propia",    GetModelInfo (Model16K).pROMOption == 0
					&& GetModelInfo (ModelTK90X).pROMOption == 0
					&& GetModelInfo (ModelTK95).pROMOption == 0);
	chk ("FindModel: clave y alias",   FindModel ("plus2a") != 0 && FindModel ("+2A") != 0
					&& FindModel ("+2a")->Model == ModelPlus2A && FindModel ("zs256")->Model == ModelScorpion
					&& FindModel ("atm") == 0);
	chk ("128K español: Sinclair, tras el 128K, con nieve y su ROM",
	     ModelRow[Model128KEs] == ModelRow[Model128K] + 1 && GetModelInfo (Model128KEs).Family == ModelFamilySinclair
	     && ModelHas (Model128KEs, MODEL_SNOW) && FindModel ("128kes")->Model == Model128KEs
	     && FindModel ("128es")->Model == Model128KEs
	     && MachineTiming[Model128KEs].CodeModel == CodeModel128K
	     && MachineTiming[Model128KEs].nTstatesFrame == MachineTiming[Model128K].nTstatesFrame);
	chk ("Spectrum+ español: Sinclair, tras el 48K, 48K con nieve, los tiempos del 48K y su ROM",
	     ModelRow[Model48KEs] == ModelRow[Model48K] + 1 && GetModelInfo (Model48KEs).Family == ModelFamilySinclair
	     && ModelHas (Model48KEs, MODEL_48K | MODEL_SNOW) && ModelHas (Model48KEs, MODEL_48K)
	     && FindModel ("48kes")->Model == Model48KEs && FindModel ("48es")->Model == Model48KEs
	     && IsSinclair48K (Model48KEs) && IsSinclair48K (Model48K) && !IsSinclair48K (Model16K)
	     && MachineTiming[Model48KEs].CodeModel == CodeModel48K
	     && MachineTiming[Model48KEs].nTstatesFrame == MachineTiming[Model48K].nTstatesFrame
	     && MachineTiming[Model48KEs].nFirstScrByte == MachineTiming[Model48K].nFirstScrByte
	     && MachineTiming[Model48KEs].nClockFreq == MachineTiming[Model48K].nClockFreq
	     && !MachineTiming[Model48KEs].bHasAY && !MachineTiming[Model48KEs].bNoContention);
	chk ("Inves: Investrónica, sin nieve, 3,5469 MHz, 228 x 311, sin contención, INT 212 T antes del papel",
	     GetModelInfo (ModelInves).Family == ModelFamilyInvestronica && !ModelHas (ModelInves, MODEL_SNOW)
	     && ModelHas (ModelInves, MODEL_INVES) && !ModelHas (ModelInves, MODEL_48K)
	     && FindModel ("inves")->Model == ModelInves
	     && MachineTiming[ModelInves].nClockFreq == 3546900 && MachineTiming[ModelInves].nTstatesLine == 228
	     && MachineTiming[ModelInves].nScanLines == 311 && MachineTiming[ModelInves].nTstatesFrame == 228 * 311
	     && MachineTiming[ModelInves].bNoContention && MachineTiming[ModelInves].nFirstScrByte == 212
	     && MachineTiming[ModelInves].nTopBorderEnd == 59
	     && MachineTiming[ModelInves].nScanLines - MachineTiming[ModelInves].nTopBorderEnd - 192 == 60);	// 56 + 4 de sincronismo
	chk ("TC2048: Timex, sin nieve, los tiempos del 48K con el papel 15 T antes",
	     GetModelInfo (ModelTC2048).Family == ModelFamilyTimex && !ModelHas (ModelTC2048, MODEL_SNOW)
	     && ModelHas (ModelTC2048, MODEL_TIMEX) && !ModelHas (ModelTC2048, MODEL_48K)
	     && FindModel ("tc2048")->Model == ModelTC2048
	     && MachineTiming[ModelTC2048].nClockFreq == 3500000 && MachineTiming[ModelTC2048].nTstatesFrame == 69888
	     && MachineTiming[ModelTC2048].nFirstScrByte == 14321 && MachineTiming[ModelTC2048].nLengthINT == 32
	     && MachineTiming[ModelTC2048].nPaperCol == -15 && !MachineTiming[ModelTC2048].bHasAY);
	chk ("TC2068: Timex con DOCK/EXROM, los tiempos del TC2048, su ROM de 24 KB",
	     GetModelInfo (ModelTC2068).Family == ModelFamilyTimex && ModelHas (ModelTC2068, MODEL_TIMEX | MODEL_DOCK)
	     && ModelHas (ModelTC2068, MODEL_DOCK) && !ModelHas (ModelTC2048, MODEL_DOCK)
	     && FindModel ("tc2068")->Model == ModelTC2068 && GetModelInfo (ModelTC2068).nROMSize == 0x6000
	     && MachineTiming[ModelTC2068].nFirstScrByte == 14321 && MachineTiming[ModelTC2068].nPaperCol == -15);
	chk ("TS2068: el TC2068 a 60 Hz (3,528 MHz, 224 x 262, papel en 9169), con su ROM",
	     GetModelInfo (ModelTS2068).Family == ModelFamilyTimex && ModelHas (ModelTS2068, MODEL_TIMEX | MODEL_DOCK)
	     && FindModel ("ts2068")->Model == ModelTS2068 && GetModelInfo (ModelTS2068).pROMOption == 0
	     && MachineTiming[ModelTS2068].nClockFreq == 3528000 && MachineTiming[ModelTS2068].nTstatesFrame == 224 * 262
	     && MachineTiming[ModelTS2068].nScanLines == 262 && MachineTiming[ModelTS2068].nFirstScrByte == 9169
	     && MachineTiming[ModelTS2068].nUpBorderWidth * 224 - 15 == 9169 && MachineTiming[ModelTS2068].bHasAY);
	chk ("Timex, la última familia del registro (F7 no cambia los números de las demás), la 6, ZX80/ZX81, y la 7, «Otros»",
	     ModelFamilyTimex == ModelFamilyCount - 4 && ModelList[ModelCount - 7].Model == ModelUK2086
	     && ModelFamilyZX8x == ModelFamilyCount - 2 && strcmp (ModelFamilyName[ModelFamilyZX8x], "ZX80/ZX81") == 0
	     && ModelFamilyOther == ModelFamilyCount - 1 && strcmp (ModelFamilyName[ModelFamilyOther], "Otros") == 0);
	chk ("ZX80/ZX81: el ZX80 (model=zx80 y zx80-8k), el ZX81 (zx81) y la ZX81+ (zx81plus), fuera del registro",
	     FindOtherModel ("zx80") == OtherZX80 && FindOtherModel ("zx80-8k") == OtherZX80ROM8K
	     && FindOtherModel ("zx81") == OtherZX81 && FindOtherModel ("ZX81plus") == OtherZX81Plus
	     && FindOtherModel ("48k") == OtherModelCount && FindModel ("zx81") == 0
	     && [] { for (unsigned i = 0; i < ModelCount; i++) if (ModelList[i].Family == ModelFamilyZX8x) return false; return true; } ());
	chk ("Pentagon: los «Rusos» (antes de ZX80/ZX81), el sexto por la cola del registro, sin nieve ni contención, sus tiempos",
	     ModelFamilyPentagon == ModelFamilyCount - 3 && ModelList[ModelCount - 6].Model == ModelPentagon
	     && GetModelInfo (ModelPentagon).Family == ModelFamilyPentagon
	     && strcmp (ModelFamilyName[ModelFamilyPentagon], "Rusos") == 0
	     && FindModel ("pentagon")->Model == ModelPentagon && FindModel ("pentagon128")->Model == ModelPentagon
	     && ModelHas (ModelPentagon, MODEL_PENTAGON) && !ModelHas (ModelPentagon, MODEL_SNOW)
	     && MachineTiming[ModelPentagon].CodeModel == CodeModel128K
	     && MachineTiming[ModelPentagon].nClockFreq == 3500000
	     && MachineTiming[ModelPentagon].nTstatesFrame == 71680
	     && MachineTiming[ModelPentagon].nTstatesLine * MachineTiming[ModelPentagon].nScanLines == 71680
	     && MachineTiming[ModelPentagon].nLengthINT == 36
	     && MachineTiming[ModelPentagon].bNoContention && MachineTiming[ModelPentagon].bGenericULA
	     && MachineTiming[ModelPentagon].bHasAY
	     && MachineTiming[ModelPentagon].nFirstScrByte
		== MachineTiming[ModelPentagon].nUpBorderWidth * 224 + MachineTiming[ModelPentagon].nPaperCol);
	chk ("Pentagon 512: el quinto por la cola, en su marca («P512»), con la ROM del 128 y sus mismos tiempos",
	     ModelList[ModelCount - 5].Model == ModelPentagon512
	     && GetModelInfo (ModelPentagon512).Family == ModelFamilyPentagon
	     && strcmp (GetModelInfo (ModelPentagon512).pLabel, "P512") == 0
	     && FindModel ("pentagon512")->Model == ModelPentagon512 && FindModel ("p512")->Model == ModelPentagon512
	     && ModelHas (ModelPentagon512, MODEL_PENTAGON | MODEL_P512) && !ModelHas (ModelPentagon, MODEL_P512)
	     && GetModelInfo (ModelPentagon512).pROMOption == 0 && ModelROMOwner (ModelPentagon512) == ModelPentagon
	     && ModelROMOwner (Model16K) == Model48K && ModelROMOwner (ModelTS2068) == ModelTC2068
	     && ModelROMOwner (Model128K) == Model128K
	     && memcmp (&MachineTiming[ModelPentagon512].CodeModel, &MachineTiming[ModelPentagon].CodeModel,
			sizeof (TMachineTiming) - offsetof (TMachineTiming, CodeModel)) == 0);
	chk ("Pentagon 1024: el cuarto por la cola, en su marca («P1024»), con la ROM del 128 y sus mismos tiempos",
	     ModelList[ModelCount - 4].Model == ModelPentagon1024
	     && GetModelInfo (ModelPentagon1024).Family == ModelFamilyPentagon
	     && strcmp (GetModelInfo (ModelPentagon1024).pLabel, "P1024") == 0
	     && FindModel ("pentagon1024")->Model == ModelPentagon1024 && FindModel ("p1024")->Model == ModelPentagon1024
	     && ModelHas (ModelPentagon1024, MODEL_PENTAGON | MODEL_P512 | MODEL_P1024) && !ModelHas (ModelPentagon512, MODEL_P1024)
	     && GetModelInfo (ModelPentagon1024).pROMOption == 0 && ModelROMOwner (ModelPentagon1024) == ModelPentagon
	     && memcmp (&MachineTiming[ModelPentagon1024].CodeModel, &MachineTiming[ModelPentagon].CodeModel,
			sizeof (TMachineTiming) - offsetof (TMachineTiming, CodeModel)) == 0);
	chk ("Scorpion ZS-256: el antepenúltimo, el último de los «Rusos» («ZS256»), con su ROM de 64 KB, 16 bancos y sin contención",
	     ModelList[ModelCount - 3].Model == ModelScorpion
	     && GetModelInfo (ModelScorpion).Family == ModelFamilyPentagon
	     && strcmp (GetModelInfo (ModelScorpion).pLabel, "ZS256") == 0
	     && FindModel ("scorpion")->Model == ModelScorpion
	     && ModelHas (ModelScorpion, MODEL_SCORPION) && !ModelHas (ModelScorpion, MODEL_PENTAGON)
	     && ModelROMOwner (ModelScorpion) == ModelScorpion
	     && MachineTiming[ModelScorpion].CodeModel == CodeModel128K && MachineTiming[ModelScorpion].bNoContention
	     && MachineTiming[ModelScorpion].nTstatesFrame == 69888 && MachineTiming[ModelScorpion].nLengthINT == 36);
	chk ("Spec256: el penúltimo, en «Otros», el 48K (su ROM) con AY, sus tiempos",
	     ModelList[ModelCount - 2].Model == ModelSpec256
	     && GetModelInfo (ModelSpec256).Family == ModelFamilyOther
	     && strcmp (GetModelInfo (ModelSpec256).pLabel, "Spec256") == 0
	     && FindModel ("spec256")->Model == ModelSpec256
	     && ModelHas (ModelSpec256, MODEL_SPEC256 | MODEL_48K) && !ModelHas (ModelSpec256, MODEL_SNOW)
	     && !ModelHas (Model48K, MODEL_SPEC256)
	     && GetModelInfo (ModelSpec256).pROMOption == 0 && ModelROMOwner (ModelSpec256) == Model48K
	     && MachineTiming[ModelSpec256].CodeModel == CodeModel48K && MachineTiming[ModelSpec256].bHasAY
	     && MachineTiming[ModelSpec256].nTstatesFrame == 69888 && !MachineTiming[ModelSpec256].bNoContention);
	chk ("Spec256 128K: el último, en «Otros», el 128K (sus ROM y sus tiempos) con los planos",
	     ModelList[ModelCount - 1].Model == ModelSpec256_128
	     && GetModelInfo (ModelSpec256_128).Family == ModelFamilyOther
	     && strcmp (GetModelInfo (ModelSpec256_128).pLabel, "Spec256 128K") == 0
	     && FindModel ("spec256-128")->Model == ModelSpec256_128 && FindModel ("spec256_128")->Model == ModelSpec256_128
	     && ModelHas (ModelSpec256_128, MODEL_SPEC256) && !ModelHas (ModelSpec256_128, MODEL_48K | MODEL_SNOW)
	     && GetModelInfo (ModelSpec256_128).pROMOption == 0 && ModelROMOwner (ModelSpec256_128) == Model128K
	     && memcmp (&MachineTiming[ModelSpec256_128].CodeModel, &MachineTiming[Model128K].CodeModel,
			sizeof (TMachineTiming) - offsetof (TMachineTiming, CodeModel)) == 0);
	chk ("UK2086: Timex, el TC2068 con su ROM, un solo joystick",
	     GetModelInfo (ModelUK2086).Family == ModelFamilyTimex && FindModel ("uk2086")->Model == ModelUK2086
	     && ModelHas (ModelUK2086, MODEL_TIMEX | MODEL_DOCK | MODEL_ONEJOY)
	     && !ModelHas (ModelTC2068, MODEL_ONEJOY)
	     && MachineTiming[ModelUK2086].nTstatesFrame == MachineTiming[ModelTC2068].nTstatesFrame
	     && MachineTiming[ModelUK2086].nClockFreq == 3500000 && MachineTiming[ModelUK2086].bHasAY);
	chk ("ModelHas: disco del +3 y +3e", ModelHas (ModelPlus3, MODEL_DISK) && ModelHas (ModelPlus3E, MODEL_DISK)
					&& !ModelHas (ModelPlus2A, MODEL_DISK));
	chk ("F7: cada modelo con nombre corto y una familia con nombre",
	     [] { for (unsigned i = 0; i < ModelCount; i++) if (ModelList[i].pLabel == 0 || ModelList[i].pLabel[0] == 0
		  || ModelList[i].Family >= ModelFamilyCount || ModelFamilyName[ModelList[i].Family] == 0) return false; return true; } ());
	chk ("F7: los de una familia, seguidos (en el orden de F7)",
	     [] { for (unsigned i = 1; i < ModelCount; i++) if (ModelList[i].Family < ModelList[i - 1].Family) return false; return true; } ());
	chk ("cada modelo, una vez",       [] { for (unsigned i = 0; i < ModelCount; i++) if (GetModelInfo (ModelList[i].Model).Model != ModelList[i].Model) return false; return true; } ());

	printf (fails == 0 ? "todo OK\n" : "%d FALLOS\n", fails);
	return fails != 0;
}
