//
// displaychoose.h
//
// Frecuencia de la pantalla al vuelo: qué modo HDMI pedir para ir a 50 o a
// 60 Hz sin cambiar el tamaño, y el EDID. Funciones puras, sin nada de Circle
// (se prueban en el PC: test/host/display_test.cpp).
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _displaychoose_h
#define _displaychoose_h

#include <stdint.h>

#define DISPLAY_GROUP_CEA	1
#define DISPLAY_GROUP_DMT	2
#define DISPLAY_DMT_CUSTOM	87	// el modo DMT del hdmi_cvt

struct TDisplayState
{
	uint32_t nState;	// bits del servicio de TV (HDMI encendido, DVI/HDMI...)
	uint32_t nWidth;
	uint32_t nHeight;
	uint32_t nFrameRate;	// Hz enteros, según el firmware
	uint32_t nGroup;	// DISPLAY_GROUP_*
	uint32_t nMode;		// el VIC (CEA) o el número DMT
	uint32_t nScanMode;	// 1 = entrelazado
};

// Lo que interesa del EDID
struct TEDIDInfo
{
	bool	bValid;
	unsigned nBlocks;
	uint8_t	VIC[64];	// los modos CEA de la ampliación CEA-861 (SVD)
	unsigned nVICs;
	unsigned nMinVHz;	// el rango de refresco vertical (0 si no lo dice)
	unsigned nMaxVHz;
	unsigned nPrefWidth;	// el modo preferido (primer DTD)
	unsigned nPrefHeight;
	unsigned nPrefHz;
	char	Name[14];
};

// Lee el EDID: el bloque 0 (128 bytes) y las ampliaciones que haya (cada
// una, 128 bytes; pExt puede ser 0 con nExt = 0). FALSE si el bloque 0 no
// es un EDID
bool ParseEDID (const uint8_t *pBase, const uint8_t *pExt, unsigned nExt, TEDIDInfo *pInfo);

// El modo CEA del mismo tamaño a 50 (b50) o a 60 Hz; 0 si no tiene pareja
unsigned CEAPartner (unsigned nVIC, bool b50);

enum TDisplayActionType
{
	DisplayKeep,		// no hay que hacer nada (o no se puede: pReason)
	DisplayMode,		// nGroup y nMode
	DisplayCVT		// un modo a medida: nWidth x nHeight a nHz
};

struct TDisplayAction
{
	TDisplayActionType Type;
	unsigned nGroup;
	unsigned nMode;
	unsigned nWidth;
	unsigned nHeight;
	unsigned nHz;
	const char *pReason;	// (en inglés, para el registro)
};

// Qué hacer para que la pantalla vaya a nTarget Hz (50 o 60) con el tamaño
// de ahora, o, con nTarget = 0, para volver al modo del arranque (Boot)
void DisplayChoose (const TDisplayState &rCur, const TDisplayState &rBoot,
		    const TEDIDInfo &rEDID, unsigned nTarget, TDisplayAction *pAction);

// La frecuencia que pide una máquina (reloj y T-states por cuadro): 60 si
// pasa de 55 Hz; si no, 50
unsigned DisplayMachineHz (unsigned nClockHz, unsigned nFrameTstates);

// La frecuencia exacta de una máquina, en milésimas de Hz (48K: 50080)
unsigned DisplayMachineMilliHz (unsigned nClockHz, unsigned nFrameTstates);

// «Frecuencia exacta»: cuánto hay que retocar el reloj de píxel (en partes
// por millón) para que la pantalla, que va a nDisplayMilliHz, vaya a
// nMachineMilliHz. FALSE (y 0) si se sale de los topes de esa Pi o falta
// una de las dos medidas
bool DisplayGenlockPPM (unsigned nMachineMilliHz, unsigned nDisplayMilliHz,
			int nMinPPM, int nMaxPPM, int *pPPM);

#endif
