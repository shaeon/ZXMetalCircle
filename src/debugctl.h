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

	// Antes de seguir: lo que hay que hacer, desde el PC y SP de ahora.
	// ModeOver: si la instrucción no es una llamada, es un paso. La primera
	// instrucción nunca para (para poder seguir desde un punto de parada)
	void Start (TMode Mode, uint16_t nPC, uint16_t nSP, uint16_t nTarget, TDebugRead *pRead, void *pParam);
	void Stop (void)			{ m_Mode = ModeNone; m_bSkip = false; }
	// Al seguir desde donde paró (por la pausa, «Avanzar un cuadro»…): que
	// no vuelva a parar en la misma instrucción
	void SkipNext (void)			{ m_bSkip = true; }

	bool IsArmed (void) const		{ return m_Mode != ModeNone || m_nBreaks > 0; }

	// Antes de cada instrucción: true = parar aquí (y GetReason dice por qué)
	bool Check (uint16_t nPC, uint16_t nSP, TDebugBankOf *pBankOf, void *pParam);

	// Por qué ha parado: 0 nada, 1 punto de parada, 2 paso, 3 seguir hasta aquí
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
};

#endif
