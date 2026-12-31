//
// debugtarget.h - Lo que cada máquina le da al depurador de la web
//
// El depurador (kerneldebug.cpp, la página de webserver.cpp y debugctl.cpp)
// no sabe de qué máquina se trata: todo lo que necesita lo pide por aquí.
// Hoy lo dan CSpectrum (con el Pentagon, el Scorpion y demás modelos) y
// CZX81Machine (ZX80 y ZX81); una máquina nueva (ZX Evolution, Spec256...)
// solo tiene que dar esto.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _debugtarget_h
#define _debugtarget_h

#include "debugctl.h"
#include <circle/types.h>
#include <stdarg.h>
#include <stdio.h>

class Z80Regs;

// Lo que ve la CPU en una zona de la memoria: de nFrom, nSize bytes; pKind
// (ver DebugRegions de cada máquina y pgLine de la página) con su número
// (banco, ROM, página) o -1, si es de solo lectura y si es la pantalla
struct TDebugRegion
{
	uint16_t nFrom;
	uint16_t nSize;
	const char *pKind;
	int n;
	boolean bReadOnly;
	boolean bScreen;
};

class CDebugTarget
{
public:
	virtual ~CDebugTarget (void) {}

	// La CPU (para cambiar registros, la de escritura)
	virtual const Z80Regs *DebugCPU (void) const = 0;
	virtual Z80Regs *DebugCPUWrite (void) = 0;

	// El nombre del modelo, el t-state del cuadro, los t-states de un cuadro y
	// de una línea, el primero del papel (o -1), los cuadros desde el reset y
	// si el cuadro está a medias (paró el depurador)
	virtual const char *DebugModelName (void) const = 0;
	virtual int DebugTstate (void) const = 0;
	virtual unsigned DebugFrameTstates (void) const = 0;
	virtual unsigned DebugLineTstates (void) const = 0;
	virtual int DebugFirstPaperTstate (void) const = 0;
	virtual unsigned DebugFrameCount (void) const = 0;
	virtual boolean DebugIsFrameOpen (void) const = 0;

	// La memoria como la ve la CPU, sin efectos; escribir como el Z80 (nBank
	// >= 0: en ese banco de RAM); el «banco» de una dirección para los puntos
	// de parada (RAM, ROM, TDebugBankCode o -1); los bancos de RAM que se
	// pueden ver aparte (0: ninguno) y leer uno
	virtual uint8_t DebugPeek (uint16_t nAddress) const = 0;
	virtual void DebugPoke (uint16_t nAddress, int nBank, uint8_t nValue) = 0;
	virtual int DebugBank (uint16_t nAddress) const = 0;
	virtual unsigned DebugBankCount (void) const		{ return 0; }
	virtual uint8_t DebugBankPeek (unsigned nBank, uint16_t nOffset) const	{ return 0xFF; }
	// Spec256: el byte del plano de color nPlane (0-7) de una dirección (como
	// la ve la CPU, o la de un banco)
	virtual uint8_t DebugPlanePeek (unsigned nPlane, int nBank, uint16_t nAddress) const	{ return 0xFF; }
	virtual unsigned DebugRegions (TDebugRegion *pRegions, unsigned nMax) const = 0;

	// El depurador: el que para (puntos, pasos) y el que recibe cada acceso
	// (0: ninguno)
	virtual void DebugAttach (CDebugControl *pDebug) = 0;
	virtual void DebugWatch (CDebugControl *pWatch) = 0;

	// Lo propio de la máquina en el estado (paginación, AY...): pares
	// "clave":valor terminados en coma, en pBuffer (con su 0). Devuelve la
	// longitud
	virtual unsigned DebugJSON (char *pBuffer, unsigned nSize) const	{ if (nSize > 0) *pBuffer = 0; return 0; }

	// Lo que ha dibujado la ULA en este cuadro hasta ahora (el visor de la
	// pantalla): ancho, alto y dónde empieza el papel (x, y), en u16, y los
	// píxeles en RGB565 (de debajo del haz, los del cuadro anterior). 0: no
	// lo tiene
	virtual unsigned DebugScreen (u8 *pBuffer, unsigned nSize)	{ return 0; }
	// Los nombres que tiene el propio programa (las palabras del Forth del
	// Jupiter Ace): un objeto JSON {dirección:"nombre",...}; 0 si no tiene
	virtual unsigned DebugLabels (char *pBuffer, unsigned nSize)	{ return 0; }

	// Para debugctl.cpp (pParam: el CDebugTarget)
	static int BankOf (uint16_t nAddress, void *pParam)
		{ return ((const CDebugTarget *) pParam)->DebugBank (nAddress); }
	static uint8_t Peek (uint16_t nAddress, void *pParam)
		{ return ((const CDebugTarget *) pParam)->DebugPeek (nAddress); }
};

// Añade al JSON de DebugJSON (*pn: lo escrito); si no cabe, se queda en lo
// que quepa (siempre terminado en 0). Con vsnprintf, no snprintf: así el
// compilador no avisa de cada %02X que «podría no caber».
inline void DebugJSONAdd (char *pBuffer, unsigned nSize, unsigned *pn, const char *pFormat, ...)
	__attribute__ ((format (printf, 4, 5)));

inline void DebugJSONAdd (char *pBuffer, unsigned nSize, unsigned *pn, const char *pFormat, ...)
{
	if (*pn + 1 >= nSize)
	{
		return;
	}
	va_list Args;
	va_start (Args, pFormat);
	int r = vsnprintf (pBuffer + *pn, nSize - *pn, pFormat, Args);
	va_end (Args);
	if (r > 0)
	{
		*pn += (unsigned) r;
	}
	if (*pn >= nSize)
	{
		*pn = nSize - 1;
	}
}

#endif
