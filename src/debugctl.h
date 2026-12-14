//
// debugctl.h - Puntos de parada y paso a paso del depurador de la web
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// CSpectrum::RunFrame llama a Check antes de cada instrucción mientras está
// armado (hay puntos de parada o un paso en marcha); si dice que hay que
// parar, el cuadro se queda a medias y sigue desde ahí la próxima vez. Así
// se para en cualquier instrucción, no solo entre cuadro y cuadro.
//
// Sin nada de Circle: se prueba en el PC (test/host/debugctl_test.cpp).
//
#ifndef _debugctl_h
#define _debugctl_h

#include <stdint.h>

#define DEBUG_MAX_BREAKS	16
#define DEBUG_MAX_WATCHES	8

// Lo que vigila una vigilancia (se pueden juntar)
#define WATCH_READ		1	// leer de la memoria (no el código que se ejecuta)
#define WATCH_WRITE		2	// escribir en la memoria
#define WATCH_IN		4	// leer de un puerto
#define WATCH_OUT		8	// escribir en un puerto
#define WATCH_MEMORY		(WATCH_READ | WATCH_WRITE)
#define WATCH_PORT		(WATCH_IN | WATCH_OUT)

// El banco de una dirección: en 0000-3FFF el número de ROM; en el resto, el
// banco de RAM; -1 si no se sabe (algo encima, como la divMMC)
typedef int TDebugBankOf (uint16_t nAddress, void *pParam);
// Leer un byte como la CPU
typedef uint8_t TDebugRead (uint16_t nAddress, void *pParam);

class CDebugControl
{
public:
	enum TMode
	{
		ModeNone,	// solo los puntos de parada (o nada)
		ModeStep,	// una instrucción
		ModeOver,	// hasta la siguiente (saltando CALL, RST, DJNZ, LDIR…)
		ModeOut,	// hasta salir de la rutina (tras un RET que deja SP por
				// encima del de ahora)
		ModeTo		// hasta una dirección («seguir hasta aquí»)
	};

	CDebugControl (void);

	// Puntos de parada: dirección y banco (-1: cualquiera)
	bool AddBreak (uint16_t nAddress, int nBank);
	bool RemoveBreak (uint16_t nAddress, int nBank);
	void ClearBreaks (void)			{ m_nBreaks = 0; }
	unsigned GetBreakCount (void) const	{ return m_nBreaks; }
	uint16_t GetBreakAddress (unsigned i) const	{ return m_Break[i].nAddress; }
	int GetBreakBank (unsigned i) const	{ return m_Break[i].nBank; }

	// Vigilancias: en la memoria, de nFrom a nTo; en los puertos, los que
	// cumplen (puerto & nMask) == (nFrom & nMask)
	bool AddWatch (unsigned nKind, uint16_t nFrom, uint16_t nTo, uint16_t nMask);
	bool RemoveWatch (unsigned nIndex);
	void ClearWatches (void)		{ m_nWatches = 0; m_bHit = false; }
	unsigned GetWatchCount (void) const	{ return m_nWatches; }
	unsigned GetWatchKind (unsigned i) const	{ return m_Watch[i].nKind; }
	uint16_t GetWatchFrom (unsigned i) const	{ return m_Watch[i].nFrom; }
	uint16_t GetWatchTo (unsigned i) const	{ return m_Watch[i].nTo; }
	uint16_t GetWatchMask (unsigned i) const	{ return m_Watch[i].nMask; }

	// Cada acceso a la memoria o a un puerto (lo llama CSpectrum solo si hay
	// vigilancias): si cumple una, para antes de la instrucción siguiente
	void Access (unsigned nKind, uint16_t nAddress, uint8_t nValue)
	{
		if (!m_bHit && (m_nWatchKinds & nKind))
		{
			AccessSlow (nKind, nAddress, nValue);
		}
	}
	// La última que ha hecho parar: qué, dónde, el valor y el PC de la
	// instrucción que lo hizo
	unsigned GetHitKind (void) const	{ return m_nHitKind; }
	uint16_t GetHitAddress (void) const	{ return m_nHitAddress; }
	uint8_t GetHitValue (void) const	{ return m_nHitValue; }
	uint16_t GetHitPC (void) const		{ return m_nHitPC; }

	// Antes de seguir: lo que hay que hacer, desde el PC y SP de ahora.
	// ModeOver: si la instrucción no es una llamada, es un paso. La primera
	// instrucción nunca para (para poder seguir desde un punto de parada)
	void Start (TMode Mode, uint16_t nPC, uint16_t nSP, uint16_t nTarget, TDebugRead *pRead, void *pParam);
	void Stop (void)			{ m_Mode = ModeNone; m_bSkip = false; }
	// Al seguir desde donde paró (por la pausa, «Avanzar un cuadro»…): que
	// no vuelva a parar en la misma instrucción
	void SkipNext (void)			{ m_bSkip = true; }

	bool IsArmed (void) const		{ return m_Mode != ModeNone || m_nBreaks > 0 || m_nWatches > 0; }

	// Antes de cada instrucción: true = parar aquí (y GetReason dice por qué)
	bool Check (uint16_t nPC, uint16_t nSP, TDebugBankOf *pBankOf, void *pParam);

	// Por qué ha parado: 0 nada, 1 punto de parada, 2 paso, 3 seguir hasta
	// aquí, 4 vigilancia
	unsigned GetReason (void) const		{ return m_nReason; }
	void ClearReason (void)			{ m_nReason = 0; }

	// Bytes de la instrucción en nAddress, y si es una «llamada» (algo que
	// vuelve a la siguiente: CALL, RST, DJNZ, LDIR y demás repetidas, HALT)
	static unsigned InstructionLength (uint16_t nAddress, TDebugRead *pRead, void *pParam);
	static bool IsCallLike (uint16_t nAddress, TDebugRead *pRead, void *pParam);
	// RET, RET cc, RETI, RETN
	static bool IsReturn (uint16_t nAddress, TDebugRead *pRead, void *pParam);

private:
	struct TBreak
	{
		uint16_t nAddress;
		int nBank;
	};
	TBreak m_Break[DEBUG_MAX_BREAKS];
	unsigned m_nBreaks;

	TMode m_Mode;
	bool m_bSkip;			// la primera instrucción no para
	uint16_t m_nSP0;
	uint16_t m_nTarget;
	unsigned m_nReason;
	TDebugRead *m_pRead;		// (los de Start, para mirar los RET)
	void *m_pReadParam;
	bool m_bLastRet;		// la instrucción que se está haciendo es un RET

	struct TWatch
	{
		unsigned nKind;
		uint16_t nFrom;
		uint16_t nTo;
		uint16_t nMask;
	};
	TWatch m_Watch[DEBUG_MAX_WATCHES];
	unsigned m_nWatches;
	unsigned m_nWatchKinds;		// lo de todas juntas (para mirar deprisa)
	void UpdateKinds (void);
	void AccessSlow (unsigned nKind, uint16_t nAddress, uint8_t nValue);

	bool m_bHit;			// una vigilancia: parar en la siguiente
	unsigned m_nHitKind;
	uint16_t m_nHitAddress;
	uint8_t m_nHitValue;
	uint16_t m_nHitPC;
	uint16_t m_nLastPC;		// el de la instrucción que se está haciendo
};

#endif
