//
// ula.h - La ULA del Spectrum: imagen, borde, colores, contención y bus flotante
//
// Fase 2 de la capa de máquinas: lo que hace la ULA (o la Gate Array del
// +2A/+3, o la ULA de los TK) sale de CSpectrum. CSpectrum le dice en qué
// t-state va y qué página es la pantalla; la ULA pinta, dice cuánto retrasa a
// la CPU (contención) y qué se ve en el bus cuando nadie lo ocupa. Los tiempos
// salen de TMachineTiming, así que un modelo con otra ULA (Pentagon, Timex...)
// pondrá aquí lo que cambia.
//
// Lo que se hace en cada acceso de la CPU (Delay, UpdateScreen, DrawCell)
// está aquí mismo, inline: CSpectrum lo tiene dentro (m_ULA, sin punteros ni
// funciones virtuales), y el compilador lo mete en su sitio como antes.
//
// Lógica portada a C++ desde JSpeccy (machine/Spectrum.java)
// (c) José Luis Sánchez, GPLv3
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _zx_ula_h
#define _zx_ula_h

#include "machine.h"
#include "palette.h"
#include "widelines.h"
#include <circle/types.h>
#include <circle/util.h>

#define ULA_NO_PIXEL	(-1)

class CULA
{
	friend class CSnapshot;		// la paleta de ULAplus en los SZX

public:
	CULA (void);

	// Al elegir el modelo: tablas de tiempos, contención y paleta
	void SetTiming (const TMachineTiming *pTiming);
	// Reset de la máquina: ULAplus apagada
	void Reset (void);

	// La página de RAM que se ve en la pantalla (la elige la paginación)
	void SetScreenPage (const u8 *pPage)	{ m_pScreenPage = pPage; }
	const u8 *GetScreenPage (void) const	{ return m_pScreenPage; }
	// Pentagon 1024 con 16 colores (bit 0 del EFF7, como Fuse): la otra página
	// de la pantalla (la 4 con la 5, la 6 con la 7), o 0. Cada byte da dos
	// píxeles: tinta + brillo (bits 0-2 y 6) y papel + flash (bits 3-5 y 7),
	// con el color 8-15 de brillo; los 8 píxeles de una celda salen de la
	// otra página, la de la pantalla, la otra + 0x2000 y la de la pantalla
	// + 0x2000 (antes de cambiarla, UpdateScreen)
	void SetPentagon16Page (const u8 *pPage)	{ m_p16Page = pPage; }
	const u8 *GetPentagon16Page (void) const	{ return m_p16Page; }

	TPixel *GetScreen (void)		{ return m_Screen; }
	boolean GetFlash (void) const		{ return m_bFlash; }	// la fase del parpadeo

	// Contención: t-states que espera la CPU si accede a memoria o puertos
	// lentos en el t-state nTstates
	u8 Delay (int nTstates) const		{ return m_Delay[nTstates]; }

	// Comienzo y final del cuadro. nBorder: el color del borde (0-7) que
	// queda para el resto del cuadro
	void StartFrame (void)
	{
		if (m_bWideUsed)
		{
			// Timex: las líneas de 512 se vuelven a marcar al pintarlas
			memset (m_Wide.Wide, 0, sizeof m_Wide.Wide);
			m_bWideUsed = FALSE;
		}
		m_nStep = 0;
		m_nLastChgBorder = m_nFirstBorderUpdate;
	}
	void EndFrame (unsigned nBorder);

	// Pinta la pantalla hasta el t-state nTstates (antes de cambiar lo que
	// se ve: escribir en la pantalla, cambiar la página o los colores)
	void UpdateScreen (int nTstates)
	{
		if (m_nTimexMode != 0 || m_bWideUsed || m_p16Page != 0)
		{
			// otro modo del SCLD, o una línea de 512 (fuera de línea, y solo
			// si hay algo que pintar: casi siempre no, en cada escritura)
			if (m_nStep < m_nSteps && m_StepStates[m_nStep] <= nTstates)
			{
				UpdateScreenTimex (nTstates);
			}
			return;
		}
		while (m_nStep < m_nSteps && m_StepStates[m_nStep] <= nTstates)
		{
			unsigned nAddr = m_StepAddr[m_nStep++];
			DrawCell (nAddr, m_pScreenPage[nAddr], m_pScreenPage[m_Scr2Attr[nAddr]]);
		}
	}
	// Pinta el borde hasta nTstates con el color nBorder (0-7), el que había
	// hasta ahora (antes de cambiarlo con OUT)
	void UpdateBorder (int nTstates, unsigned nBorder);

	// Efecto nieve: en el T4 del M1 (nTstates, después de contar el M1) con I
	// apuntando a memoria lenta (pPage) y R ya incrementado
	void Snow (const u8 *pPage, int nTstates, u8 nR);

	// Bus flotante del 48K/128K: lo que lee la ULA de la pantalla en
	// nTstates (0xFF si no lee nada)
	u8 FloatingBus (int nTstates) const;
	// Pentagon con la modificación «puerto #FF» (registro de atributos): el
	// atributo de la celda que se está pintando, FF en el borde
	u8 AttributePort (int nTstates) const;
	// Lo que lee la Gate Array del +2A/+3 en la fila nRow (0-191) y la
	// columna nCol (0-123) de su recorrido
	u8 VideoFetch (int nRow, int nCol) const;

	// «Error de brillo» del Inves (aproximado, como lo emulaba ZEsarUX): en
	// una celda con tinta o papel negro con brillo y la de su izquierda sin
	// brillo, el primer píxel sale azul (rayas verticales de 8 píxeles)
	void SetBrightError (boolean bOn)	{ m_bBrightError = bOn; }
	boolean IsBrightError (void) const	{ return m_bBrightError; }

	// Timex: el modo de vídeo del SCLD (bits 0-5 del puerto FF; antes hay que
	// pintar hasta ahora la pantalla y el borde con el modo de antes)
	//   0: normal; 1: segunda pantalla (0x6000); 2: color extendido (atributos
	//   de 8 x 1 en 0x6000 + la dirección del píxel); 3: lo mismo, todo de
	//   0x6000; 6: 512 x 192, las columnas pares de 0x4000 y las impares de
	//   0x6000, tinta de los bits 3-5 y papel el contrario, con brillo (el borde,
	//   del color del papel); 4, 5 y 7: los raros de 512 (los de Fuse)
	void SetTimexMode (u8 nMode)		{ m_nTimexMode = nMode & 0x3F; }
	u8 GetTimexMode (void) const		{ return m_nTimexMode; }
	// Las líneas de 512 del cuadro (marcadas las que tienen alguna celda de 512)
	TWideLines *GetWideLines (void)		{ return &m_Wide; }

	// Colores
	void SetPureBlack (boolean bPureBlack)	{ m_bPureBlack = bPureBlack; UpdatePalette (); }
	boolean IsPureBlack (void) const	{ return m_bPureBlack; }
	TPixel GetStdColor (unsigned nIndex) const	{ return m_StdColor[nIndex & 15]; }

	// ULAplus (64 colores, puertos 0xBF3B/0xFF3B)
	void SetULAplusEnabled (boolean bEnabled)	{ m_bULAplusEnabled = bEnabled; }
	boolean IsULAplusEnabled (void) const		{ return m_bULAplusEnabled; }
	boolean IsULAplusActive (void) const		{ return m_bULAplusActive; }
	boolean IsULAplusInUse (void) const		{ return m_bULAplusActive || m_bULAplusUsed; }
	// Un puerto de ULAplus (con ULAplus conectada)
	boolean IsULAplusPort (u16 nPort) const
	{
		u16 nMasked = nPort & 0xC0FF;
		return m_bULAplusEnabled && (nMasked == 0x803B || nMasked == 0xC03B);
	}
	u8 ULAplusRead (void) const;
	// nTstates y nBorder: para pintar antes lo anterior con los colores de antes
	void ULAplusWrite (u16 nPort, u8 nValue, int nTstates, unsigned nBorder);

private:
	void BuildTables (void);
	void UpdatePalette (void);
	int TstatesToBorderPix (int nTstates);
	void SetULAplusColor (unsigned nIndex, u8 nColor);
	TPixel BorderColor (unsigned nBorder) const
	{
		if (m_nTimexMode & 0x04)
		{
			return m_StdColor[8 | (7 - (m_nTimexMode >> 3))];	// Timex a 512: el papel
		}
		// con ULAplus, el borde usa los colores de papel de la subpaleta 0
		return m_bULAplusActive ? m_ULAplusColor[8 + (nBorder & 0x07)] : m_StdColor[nBorder & 0x07];
	}

	void DrawCell (unsigned nAddr, u8 nByte, u8 nAttr)
	{
		m_nLastByte = nByte;
		m_nLastAttr = nAttr;

		TPixel nInk, nPaper;
		if (m_bULAplusActive)
		{
			// FLASH y BRIGHT eligen una de las 4 subpaletas de 16 colores
			unsigned nCLUT = (nAttr & 0xC0) >> 2;
			nInk = m_ULAplusColor[nCLUT | (nAttr & 0x07)];
			nPaper = m_ULAplusColor[nCLUT | 0x08 | ((nAttr >> 3) & 0x07)];
		}
		else
		{
			nInk = m_StdColor[m_Ink[nAttr]];
			nPaper = m_StdColor[m_Paper[nAttr]];
			if ((nAttr & 0x80) && m_bFlash)
			{
				TPixel nTemp = nInk; nInk = nPaper; nPaper = nTemp;
			}
		}

		TPixel *pPixel = &m_Screen[m_BufAddr[nAddr]];
		for (unsigned nMask = 0x80; nMask != 0; nMask >>= 1)
		{
			*pPixel++ = (nByte & nMask) ? nInk : nPaper;
		}

		if (m_bBrightError && !m_bULAplusActive)
		{
			BrightError (nAddr, nByte, nAttr);
		}
	}
	void BrightError (unsigned nAddr, u8 nByte, u8 nAttr);

	// Timex (ula.cpp)
	void UpdateScreenTimex (int nTstates);
	void DrawTimexCell (unsigned nAddr);
	void DrawPentagon16Cell (unsigned nAddr);
	void MarkWide (unsigned nLine, unsigned nCol);

private:
	const TMachineTiming *m_pTiming;
	const u8 *m_pScreenPage;

	TPixel m_Screen[SCREEN_WIDTH * SCREEN_HEIGHT];
	TPixel m_StdColor[16];		// colores normales del Spectrum en RGB565
	boolean m_bPureBlack;
	boolean m_bBrightError;

	u8 m_Delay[MAX_TSTATES_FRAME + 128];		// contención
	int m_States2Border[MAX_TSTATES_FRAME + 128];
	int m_StepStates[6144];
	u16 m_StepAddr[6144];
	unsigned m_nSteps, m_nStep;
	int m_nFirstBorderUpdate, m_nLastBorderUpdate, m_nLastChgBorder;
	int m_nTopGapEnd;		// TS2068: el principio de la primera línea (su borde
					// izquierdo es del cuadro anterior); 0 si no hay
	u16 m_ScrAddr[192];		// offset (0-0x17FF) del primer byte de cada línea
	u16 m_Scr2Attr[6144];
	u32 m_BufAddr[6144];
	u8 m_Ink[256], m_Paper[256];
	boolean m_bFlash;
	unsigned m_nFrames;
	u8 m_nLastByte, m_nLastAttr;	// lo último que leyó la ULA (para el doble efecto)

	// ULAplus
	boolean m_bULAplusEnabled;
	boolean m_bULAplusActive;
	boolean m_bULAplusUsed;		// se ha escrito en ella desde el reset
	u8 m_nULAplusRegister;		// 0-63 = entrada de la paleta, 0x40 = modo
	u8 m_ULAplusPalette[64];	// GGGRRRBB
	TPixel m_ULAplusColor[64];

	// Timex
	u8 m_nTimexMode;		// bits 0-5 del puerto FF
	const u8 *m_p16Page;		// Pentagon 1024 con 16 colores
	boolean m_bWideUsed;		// alguna línea de m_Wide marcada en este cuadro
	TWideLines m_Wide;
};

#endif
