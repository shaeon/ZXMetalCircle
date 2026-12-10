// Frecuencia de la pantalla al vuelo (displaychoose.cpp): el EDID (nombre,
// rango de refresco, modo preferido y los VIC de la ampliación CEA, con el
// bit de «nativo») y qué modo se pide en cada caso: tele con la pareja CEA,
// tele de EE. UU. sin modos de 50 Hz, monitor fuera y dentro de rango,
// volver al modo del arranque (también uno de hdmi_cvt) y los Hz de las
// máquinas. Los EDID se montan aquí con los campos de un televisor y de dos
// monitores de verdad (1080p).
//
//   g++ -O2 -std=c++17 -I../../src -o display_test display_test.cpp ../../src/displaychoose.cpp
#include "displaychoose.h"
#include <stdio.h>
#include <string.h>

static int fails = 0;
static void chk (const char *pName, bool b)
{
	printf ("%s %s\n", b ? "ok   " : "FALLO", pName);
	if (!b) fails++;
}

// Un bloque 0 con el DTD de 1080p60 (148,5 MHz, 2200 x 1125), el rango y el
// nombre
static void MakeBase (uint8_t *p, unsigned nMinV, unsigned nMaxV, const char *pName, unsigned nExt)
{
	memset (p, 0, 128);
	static const uint8_t Header[8] = {0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00};
	memcpy (p, Header, 8);
	p[18] = 1; p[19] = 3;			// EDID 1.3
	uint8_t *d = p + 54;			// DTD
	d[0] = 14850 & 0xFF; d[1] = 14850 >> 8;
	d[2] = 1920 & 0xFF; d[3] = 280 & 0xFF; d[4] = (1920 >> 8) << 4 | (280 >> 8);
	d[5] = 1080 & 0xFF; d[6] = 45; d[7] = (1080 >> 8) << 4;
	d = p + 72;				// rango
	d[3] = 0xFD; d[5] = nMinV; d[6] = nMaxV; d[7] = 15; d[8] = 80; d[9] = 17;
	d = p + 90;				// nombre
	d[3] = 0xFC;
	size_t n = strlen (pName);
	memcpy (d + 5, pName, n);
	d[5 + n] = 0x0A;
	for (unsigned i = 6 + n; i < 18; i++) d[i] = 0x20;
	d = p + 108;				// sin usar
	d[3] = 0x10;
	p[126] = nExt;
}

// Una ampliación CEA-861 con un bloque de vídeo
static void MakeCEA (uint8_t *p, const uint8_t *pSVD, unsigned nSVD)
{
	memset (p, 0, 128);
	p[0] = 0x02; p[1] = 0x03;
	p[4] = 2 << 5 | nSVD;
	memcpy (p + 5, pSVD, nSVD);
	p[2] = 5 + nSVD;			// (aquí empezarían los DTD)
}

static TDisplayState State (unsigned nGroup, unsigned nMode, unsigned w, unsigned h, unsigned hz, unsigned i = 0)
{
	TDisplayState s;
	memset (&s, 0, sizeof s);
	s.nGroup = nGroup; s.nMode = nMode; s.nWidth = w; s.nHeight = h; s.nFrameRate = hz; s.nScanMode = i;
	return s;
}

static bool Is (const TDisplayAction &a, TDisplayActionType t, unsigned g = 0, unsigned m = 0)
{
	if (a.Type != t) return false;
	if (t == DisplayMode) return a.nGroup == g && a.nMode == m;
	return true;
}

int main (void)
{
	// --- el EDID ---
	uint8_t TV[2][128];
	static const uint8_t TVSVD[] = {0x90, 31, 4, 19, 2, 17, 5, 20, 3, 18};	// 16 nativo
	MakeBase (TV[0], 24, 76, "LG TV", 1);
	MakeCEA (TV[1], TVSVD, sizeof TVSVD);
	TEDIDInfo Info;
	chk ("tele: EDID válido", ParseEDID (TV[0], TV[1], 1, &Info));
	chk ("tele: nombre", strcmp (Info.Name, "LG TV") == 0);
	chk ("tele: rango 24-76", Info.nMinVHz == 24 && Info.nMaxVHz == 76);
	chk ("tele: preferido 1920x1080@60", Info.nPrefWidth == 1920 && Info.nPrefHeight == 1080 && Info.nPrefHz == 60);
	chk ("tele: 10 VIC, el primero 16 (sin el bit de nativo)", Info.nVICs == 10 && Info.VIC[0] == 16 && Info.VIC[1] == 31);
	chk ("tele: 2 bloques", Info.nBlocks == 2);
	uint8_t Bad[128] = {0};
	chk ("sin cabecera: no es un EDID", !ParseEDID (Bad, 0, 0, &Info) && !Info.bValid);

	TEDIDInfo TVInfo, USInfo, Mon60, Mon50, NoEDID;
	ParseEDID (TV[0], TV[1], 1, &TVInfo);
	uint8_t US[2][128];
	static const uint8_t USSVD[] = {0x90, 4, 2, 3, 5};		// solo 60 Hz
	MakeBase (US[0], 59, 61, "US TV", 1);
	MakeCEA (US[1], USSVD, sizeof USSVD);
	ParseEDID (US[0], US[1], 1, &USInfo);
	uint8_t M[128];
	MakeBase (M, 56, 76, "DELL U2412M", 0);
	ParseEDID (M, 0, 0, &Mon60);
	MakeBase (M, 48, 75, "BenQ GW2480", 0);
	ParseEDID (M, 0, 0, &Mon50);
	chk ("monitor: sin VIC", Mon50.nVICs == 0 && Mon50.nMinVHz == 48);
	memset (&NoEDID, 0, sizeof NoEDID);

	// --- qué modo ---
	TDisplayAction a;
	TDisplayState T1080p60 = State (DISPLAY_GROUP_CEA, 16, 1920, 1080, 60);
	TDisplayState T1080p50 = State (DISPLAY_GROUP_CEA, 31, 1920, 1080, 50);
	DisplayChoose (T1080p60, T1080p60, TVInfo, 50, &a);
	chk ("tele 1080p60 → 50: CEA 31", Is (a, DisplayMode, DISPLAY_GROUP_CEA, 31));
	DisplayChoose (T1080p60, T1080p60, TVInfo, 60, &a);
	chk ("tele 1080p60 → 60: nada", Is (a, DisplayKeep));
	DisplayChoose (T1080p50, T1080p60, TVInfo, 60, &a);
	chk ("tele en 31 (arrancó en 16) → 60: el del arranque", Is (a, DisplayMode, DISPLAY_GROUP_CEA, 16));
	DisplayChoose (T1080p50, T1080p60, TVInfo, 0, &a);
	chk ("tele en 31 → sin cambiar: CEA 16", Is (a, DisplayMode, DISPLAY_GROUP_CEA, 16));
	DisplayChoose (T1080p60, T1080p60, TVInfo, 0, &a);
	chk ("en el del arranque → sin cambiar: nada", Is (a, DisplayKeep));
	DisplayChoose (T1080p50, T1080p50, TVInfo, 60, &a);
	chk ("tele que arrancó a 50 → 60: CEA 16", Is (a, DisplayMode, DISPLAY_GROUP_CEA, 16));
	TDisplayState T720 = State (DISPLAY_GROUP_CEA, 4, 1280, 720, 60);
	DisplayChoose (T720, T720, TVInfo, 50, &a);
	chk ("tele 720p60 → 50: CEA 19", Is (a, DisplayMode, DISPLAY_GROUP_CEA, 19));
	DisplayChoose (T1080p60, T1080p60, USInfo, 50, &a);
	chk ("tele de EE. UU. sin el 31 → 50: nada", Is (a, DisplayKeep));
	DisplayChoose (T720, T720, NoEDID, 50, &a);
	chk ("sin EDID, CEA 4 → 50: CEA 19 igual", Is (a, DisplayMode, DISPLAY_GROUP_CEA, 19));
	TDisplayState T1080i = State (DISPLAY_GROUP_CEA, 5, 1920, 1080, 60, 1);
	DisplayChoose (T1080i, T1080i, TVInfo, 50, &a);
	chk ("1080i60 → 50: CEA 20", Is (a, DisplayMode, DISPLAY_GROUP_CEA, 20));
	TDisplayState VGA = State (DISPLAY_GROUP_CEA, 1, 640, 480, 60);
	DisplayChoose (VGA, VGA, TVInfo, 50, &a);
	chk ("CEA 1 (640x480, sin pareja), tele 24-76 → 50: CVT", Is (a, DisplayCVT) && a.nWidth == 640 && a.nHz == 50);

	TDisplayState D1080 = State (DISPLAY_GROUP_DMT, 82, 1920, 1080, 60);
	DisplayChoose (D1080, D1080, Mon60, 50, &a);
	chk ("monitor 56-76 → 50: nada (fuera de rango)", Is (a, DisplayKeep));
	DisplayChoose (D1080, D1080, Mon50, 50, &a);
	chk ("monitor 48-75 → 50: CVT 1920x1080@50",
	     Is (a, DisplayCVT) && a.nWidth == 1920 && a.nHeight == 1080 && a.nHz == 50);
	DisplayChoose (D1080, D1080, NoEDID, 50, &a);
	chk ("monitor sin EDID → 50: nada", Is (a, DisplayKeep));
	TDisplayState DCVT50 = State (DISPLAY_GROUP_DMT, 87, 1920, 1080, 50);
	DisplayChoose (DCVT50, D1080, Mon50, 60, &a);
	chk ("monitor en CVT 50 → 60: DMT 82 (el del arranque)", Is (a, DisplayMode, DISPLAY_GROUP_DMT, 82));
	TDisplayState BootCVT = State (DISPLAY_GROUP_DMT, 87, 1920, 1080, 60);
	DisplayChoose (DCVT50, BootCVT, Mon50, 0, &a);
	chk ("arrancó con hdmi_cvt 60 → sin cambiar: CVT a 60 (no DMT 87)",
	     Is (a, DisplayCVT) && a.nHz == 60 && a.nWidth == 1920);
	TDisplayState DInt = State (DISPLAY_GROUP_DMT, 39, 1920, 1080, 60, 1);
	DisplayChoose (DInt, DInt, Mon50, 50, &a);
	chk ("DMT entrelazado → 50: nada", Is (a, DisplayKeep));
	TDisplayState Off = State (0, 0, 0, 0, 0);
	DisplayChoose (Off, Off, TVInfo, 50, &a);
	chk ("sin modo HDMI: nada", Is (a, DisplayKeep));

	// --- los Hz de las máquinas ---
	chk ("48K (3,5 MHz, 69888 T): 50", DisplayMachineHz (3500000, 69888) == 50);
	chk ("128K: 50", DisplayMachineHz (3546900, 70908) == 50);
	chk ("Pentagon (48,8 Hz): 50", DisplayMachineHz (3500000, 71680) == 50);
	chk ("TS2068 (3,528 MHz, 224 x 262): 60", DisplayMachineHz (3528000, 224 * 262) == 60);
	chk ("TK a 60 Hz (3,58 MHz, 228 x 262): 60", DisplayMachineHz (3580000, 228 * 262) == 60);
	chk ("sin cuadro: 50", DisplayMachineHz (3500000, 0) == 50);
	chk ("CEAPartner (16, 50) = 31, (31, 60) = 16, (1, …) = 0",
	     CEAPartner (16, true) == 31 && CEAPartner (31, false) == 16 && CEAPartner (1, true) == 0);

	// --- «Frecuencia exacta» ---
	chk ("48K: 50,080 Hz", DisplayMachineMilliHz (3500000, 69888) == 50080);
	chk ("Pentagon: 48,828 Hz", DisplayMachineMilliHz (3500000, 71680) == 48828);
	chk ("TS2068: 60,115 Hz", DisplayMachineMilliHz (3528000, 224 * 262) == 60115);
	int nPPM = 0;
	chk ("48K en 50,000: +1600 ppm", DisplayGenlockPPM (50080, 50000, -30000, 5000, &nPPM) && nPPM == 1600);
	chk ("Pentagon en 50,000: −23440 ppm", DisplayGenlockPPM (48828, 50000, -30000, 30000, &nPPM) && nPPM == -23440);
	chk ("128K en 50,000: +420 ppm", DisplayGenlockPPM (50021, 50000, -30000, 5000, &nPPM) && nPPM == 420);
	chk ("TS2068 en 60,000: +1900 ppm", DisplayGenlockPPM (60114, 60000, -30000, 5000, &nPPM) && nPPM == 1900);
	chk ("TK 60 en 59,940 (480p): −167 ppm", DisplayGenlockPPM (59930, 59940, -30000, 5000, &nPPM) && nPPM == -167);
	chk ("48K en 60 Hz: fuera de los topes, 0",
	     !DisplayGenlockPPM (50080, 60000, -30000, 30000, &nPPM) && nPPM == 0);
	chk ("+0,6 % con tope +0,5 % (Pi 4): no", !DisplayGenlockPPM (50300, 50000, -30000, 5000, &nPPM));
	chk ("sin medida de la pantalla: no", !DisplayGenlockPPM (50080, 0, -30000, 30000, &nPPM));
	chk ("ya exacta: 0 ppm", DisplayGenlockPPM (50000, 50000, -30000, 5000, &nPPM) && nPPM == 0);

	printf (fails ? "\n%d FALLOS\n" : "\ntodo bien\n", fails);
	return fails ? 1 : 0;
}
