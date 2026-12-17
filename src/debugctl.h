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
#define DEBUG_MAX_RASTERS	4
#define DEBUG_TRACE_SIZE	256	// el historial: las últimas instrucciones
#define DEBUG_MAX_PORTS		64	// los puertos usados (distintos)
#define DEBUG_HEAT_SIZE		0x10000

// Lo que vigila una vigilancia (se pueden juntar)
#define WATCH_READ		1	// leer de la memoria (no el código que se ejecuta)
#define WATCH_WRITE		2	// escribir en la memoria
#define WATCH_IN		4	// leer de un puerto
#define WATCH_OUT		8	// escribir en un puerto
#define WATCH_EXEC		16	// (solo el mapa de memoria: código que se ejecuta)
#define WATCH_MEMORY		(WATCH_READ | WATCH_WRITE)
#define WATCH_PORT		(WATCH_IN | WATCH_OUT)

// El banco de una dirección: en 0000-3FFF el número de ROM; en el resto, el
// banco de RAM; -1 si no se sabe (algo encima, como la divMMC)
typedef int TDebugBankOf (uint16_t nAddress, void *pParam);
// Leer un byte como la CPU
typedef uint8_t TDebugRead (uint16_t nAddress, void *pParam);
// Lo que tapa la memoria de abajo, para los puntos de parada con «banco»
// (además de los números de RAM y de ROM): 0066:mf, 0000:div...
enum TDebugBankCode
{
	DebugBankMF = 1001,		// Multiface
	DebugBankDiv,			// divMMC / divIDE
	DebugBankTRDOS,			// Beta 128
	DebugBankIF1,			// ROM del Interface 1
	DebugBankIF2,			// cartucho del Interface 2
	DebugBankSnet,			// Spectranet
	DebugBankLEC,
	DebugBankDock,			// Timex: cartucho
	DebugBankEXROM			// Timex: EXROM
};

// Qué hay en un puerto en el momento de usarlo (para los puertos usados): un
// código corto que la página traduce (PDEV en webserver.cpp); 0 si nada
typedef const char *TDebugPortName (uint16_t nPort, unsigned nKind, uint8_t nValue, void *pParam);

// Un registro para las condiciones (DebugRegA..., TDebugOperand)
typedef uint16_t TDebugReg (unsigned nReg, void *pParam);

// Los operandos de una condición: los registros y, en las vigilancias, el
// valor que se lee o se escribe (V)
enum TDebugOperand
{
	DebugRegNone,
	DebugRegA, DebugRegF, DebugRegB, DebugRegC, DebugRegD, DebugRegE, DebugRegH, DebugRegL,
	DebugRegAF, DebugRegBC, DebugRegDE, DebugRegHL, DebugRegIX, DebugRegIY, DebugRegSP,
	DebugRegPC, DebugRegI, DebugRegR,
	DebugRegValue,
	DebugRegCount
};

// «A=05», «HL>=4000», «V&10=10» (el bit 4 del valor), «BC!=0»: un operando,
// una máscara si se quiere, una comparación y un número (hexadecimal)
struct TDebugCondition
{
	uint8_t nOperand;		// TDebugOperand (DebugRegNone: siempre)
	uint8_t nOp;			// 1 =, 2 !=, 3 <, 4 >, 5 <=, 6 >=
	uint16_t nMask;
	uint16_t nValue;
};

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
		ModeTo,		// hasta una dirección («seguir hasta aquí»)
		ModeIntReturn	// (un paso al que le llegó una interrupción: hasta que vuelve)
	};

	CDebugControl (void);
	~CDebugControl (void)			{ SetHeat (false); }

	// Condiciones: «» = ninguna; false si no se entiende
	static bool ParseCondition (const char *pText, TDebugCondition *pCond);
	static void FormatCondition (const TDebugCondition &rCond, char *pOut, unsigned nSize);
	// De dónde leer los registros (CSpectrum::SetDebug)
	void SetRegReader (TDebugReg *pReg, void *pParam)	{ m_pReg = pReg; m_pRegParam = pParam; }

	// Puntos de parada: dirección y banco (-1: cualquiera); con condición y
	// «cada N veces» (0: todas) si se quiere. Si ya está, cambia las dos
	bool AddBreak (uint16_t nAddress, int nBank, const TDebugCondition *pCond = 0, unsigned nEvery = 0);
	bool RemoveBreak (uint16_t nAddress, int nBank);
	void ClearBreaks (void)			{ m_nBreaks = 0; }
	unsigned GetBreakCount (void) const	{ return m_nBreaks; }
	uint16_t GetBreakAddress (unsigned i) const	{ return m_Break[i].nAddress; }
	int GetBreakBank (unsigned i) const	{ return m_Break[i].nBank; }
	const TDebugCondition &GetBreakCondition (unsigned i) const	{ return m_Break[i].Cond; }
	unsigned GetBreakEvery (unsigned i) const	{ return m_Break[i].nEvery; }
	unsigned GetBreakHits (unsigned i) const	{ return m_Break[i].nHits; }

	// Vigilancias: en la memoria, de nFrom a nTo; en los puertos, los que
	// cumplen (puerto & nMask) == (nFrom & nMask)
	bool AddWatch (unsigned nKind, uint16_t nFrom, uint16_t nTo, uint16_t nMask,
		       const TDebugCondition *pCond = 0, unsigned nEvery = 0);
	bool RemoveWatch (unsigned nIndex);
	void ClearWatches (void)		{ m_nWatches = 0; m_bHit = false; }
	unsigned GetWatchCount (void) const	{ return m_nWatches; }
	unsigned GetWatchKind (unsigned i) const	{ return m_Watch[i].nKind; }
	uint16_t GetWatchFrom (unsigned i) const	{ return m_Watch[i].nFrom; }
	uint16_t GetWatchTo (unsigned i) const	{ return m_Watch[i].nTo; }
	uint16_t GetWatchMask (unsigned i) const	{ return m_Watch[i].nMask; }
	const TDebugCondition &GetWatchCondition (unsigned i) const	{ return m_Watch[i].Cond; }
	unsigned GetWatchEvery (unsigned i) const	{ return m_Watch[i].nEvery; }
	unsigned GetWatchHits (unsigned i) const	{ return m_Watch[i].nHits; }

	// Parar en un t-state del cuadro (una línea y columna): antes de la
	// primera instrucción que empieza en él o después, en cada cuadro
	bool AddRaster (unsigned nTstate);
	bool RemoveRaster (unsigned nIndex);
	void ClearRasters (void)		{ m_nRasters = 0; }
	unsigned GetRasterCount (void) const	{ return m_nRasters; }
	unsigned GetRasterTstate (unsigned i) const	{ return m_Raster[i]; }

	// El historial: las direcciones de las últimas instrucciones (mientras
	// está puesto, el depurador mira cada instrucción)
	void SetTrace (bool bOn);
	bool IsTraceOn (void) const		{ return m_bTrace; }
	unsigned GetTraceCount (void) const	{ return m_nTraceCount; }
	uint16_t GetTrace (unsigned i) const	// 0: la más antigua
	{
		return m_Trace[(m_nTraceNext + DEBUG_TRACE_SIZE - m_nTraceCount + i) % DEBUG_TRACE_SIZE];
	}

	// Cada acceso a la memoria o a un puerto (lo llama CSpectrum solo si hay
	// vigilancias): si cumple una, para antes de la instrucción siguiente
	void Access (unsigned nKind, uint16_t nAddress, uint8_t nValue)
	{
		if (m_pHeatNow != 0 && (nKind & (WATCH_MEMORY | WATCH_EXEC)))
		{
			m_pHeatNow[nAddress] |= (uint8_t) nKind;
		}
		if (m_bPortLog && (nKind & WATCH_PORT))
		{
			LogPort (nKind, nAddress, nValue);
		}
		if (!m_bHit && (m_nWatchKinds & nKind))
		{
			AccessSlow (nKind, nAddress, nValue);
		}
	}
	// CSpectrum tiene que avisar de cada acceso (vigilancias, mapa, puertos)
	bool NeedsAccess (void) const		{ return m_nWatches > 0 || m_pHeatNow != 0 || m_bPortLog; }

	// El mapa de memoria: qué bytes se han leído (WATCH_READ), escrito
	// (WATCH_WRITE) o ejecutado (WATCH_EXEC) en el último cuadro (o desde
	// que se empezó, si se acumula). Pide 128 KB mientras está puesto
	bool SetHeat (bool bOn);
	bool IsHeatOn (void) const		{ return m_pHeatNow != 0; }
	void SetHeatAccumulate (bool bOn)	{ m_bHeatAccumulate = bOn; }
	bool IsHeatAccumulate (void) const	{ return m_bHeatAccumulate; }
	void ClearHeat (void);
	void EndFrame (void);			// (CSpectrum, al acabar cada cuadro)
	// el último cuadro y lo que va de este, juntos
	unsigned GetHeat (uint8_t *pOut, unsigned nSize) const;

	// Los puertos usados: cada uno distinto, con las entradas y salidas, el
	// último valor y la instrucción que lo usó la última vez
	struct TPortEntry
	{
		uint16_t nPort;
		uint8_t nValue;			// el último
		uint8_t nLastKind;		// WATCH_IN o WATCH_OUT (el último)
		uint16_t nPC;			// la instrucción del último
		unsigned nIn, nOut;
		const char *pName;		// lo que contestó la última vez (TDebugPortName)
	};
	void SetPortNamer (TDebugPortName *pNamer, void *pParam)	{ m_pPortNamer = pNamer; m_pNamerParam = pParam; }
	void SetPortLog (bool bOn)		{ m_bPortLog = bOn; }
	bool IsPortLogOn (void) const		{ return m_bPortLog; }
	void ClearPortLog (void)		{ m_nPorts = 0; m_bPortsFull = false; }
	unsigned GetPortCount (void) const	{ return m_nPorts; }
	const TPortEntry &GetPort (unsigned i) const	{ return m_Ports[i]; }
	bool IsPortLogFull (void) const		{ return m_bPortsFull; }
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

	// «Paso» sin entrar en las interrupciones: si en el paso llega una (INT o
	// NMI), sigue hasta que vuelve (en el ZX81 en modo SLOW hay una NMI en
	// cada línea). De fábrica, sí
	void SetSkipInterrupts (bool bOn)	{ m_bSkipInts = bOn; }
	bool IsSkipInterrupts (void) const	{ return m_bSkipInts; }

	// Lo mismo al pausar o al avanzar un cuadro: se para entre dos cuadros,
	// justo cuando se acaba de aceptar la INT del cuadro siguiente (y en el
	// ZX81 en SLOW, la NMI). JustInterrupted: si la CPU está en la primera
	// instrucción de la rutina (PC en 0038, en la de IM 2 con el bus a FF o
	// en 0066, con IFF1 a 0) y adónde volverá; StartIntReturn: seguir hasta
	// que vuelva allí con la pila como estaba (GetReason 6); si no vuelve,
	// quien lo llamó para al cabo de un rato con SetReason (7)
	static bool JustInterrupted (uint16_t nPC, uint16_t nSP, bool bIFF1, bool bIFF2, unsigned nIM, uint8_t nI,
				     TDebugRead *pRead, void *pParam, uint16_t *pReturn);
	void StartIntReturn (uint16_t nReturn, uint16_t nSP, TDebugRead *pRead, void *pParam);
	bool IsIntReturning (void) const	{ return m_Mode == ModeIntReturn; }
	void SetReason (unsigned nReason)	{ m_nReason = nReason; }

	bool IsArmed (void) const
	{
		return m_Mode != ModeNone || m_nBreaks > 0 || m_nWatches > 0 || m_nRasters > 0 || m_bTrace || m_bPortLog;
	}

	// Antes de cada instrucción, con el t-state del cuadro: true = parar aquí
	// (y GetReason dice por qué)
	bool Check (uint16_t nPC, uint16_t nSP, int nTstate, TDebugBankOf *pBankOf, void *pParam);

	// Por qué ha parado: 0 nada, 1 punto de parada, 2 paso, 3 seguir hasta
	// aquí, 4 vigilancia, 5 línea del cuadro (GetRasterHit: cuál), 6 pausa
	// tras volver de la interrupción, 7 pausa: la interrupción no ha vuelto
	unsigned GetReason (void) const		{ return m_nReason; }
	void ClearReason (void)			{ m_nReason = 0; }
	unsigned GetRasterHit (void) const	{ return m_nRasterHit; }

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
		TDebugCondition Cond;
		unsigned nEvery;
		unsigned nHits;
	};
	// la condición se cumple y toca parar (cuenta las veces)
	bool Matches (const TDebugCondition &rCond, unsigned nEvery, unsigned *pHits, uint8_t nValue);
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
		TDebugCondition Cond;
		unsigned nEvery;
		unsigned nHits;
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

	TDebugReg *m_pReg;
	void *m_pRegParam;

	TDebugPortName *m_pPortNamer;
	void *m_pNamerParam;

	bool m_bSkipInts;
	bool m_bFromPause;		// (ModeIntReturn desde la pausa: GetReason 6)
	bool m_bStepPushes;		// y toca el SP (CALL, RST, PUSH, POP, RET, LD SP...)

	unsigned m_Raster[DEBUG_MAX_RASTERS];
	unsigned m_nRasters;
	int m_nLastTstate;		// el de la instrucción anterior (-1: ninguna)
	unsigned m_nRasterHit;

	uint8_t *m_pHeatNow;		// el cuadro de ahora
	uint8_t *m_pHeatLast;		// el anterior (o lo acumulado)
	bool m_bHeatAccumulate;

	bool m_bPortLog;
	TPortEntry m_Ports[DEBUG_MAX_PORTS];
	unsigned m_nPorts;
	bool m_bPortsFull;
	void LogPort (unsigned nKind, uint16_t nPort, uint8_t nValue);

	bool m_bTrace;
	uint16_t m_Trace[DEBUG_TRACE_SIZE];
	unsigned m_nTraceNext;
	unsigned m_nTraceCount;
};

#endif
