//
// netstats.h - Medidas de las copias por la red con la emulación en marcha
//
// Para saber qué frena una subida o una descarga por la web: cuánto se espera
// a que lleguen (o salgan) los datos, cuánto tarda la tarjeta y qué les pasa a
// los cuadros del emulador mientras tanto (cuánto dura la emulación, cuánto
// les da a las tareas de red, cuántos llegan tarde). Al acabar cada copia,
// una línea en el registro («net: ...»). No cambia nada de cómo se copia.
//
// Todo va en el núcleo 0 (las tareas de Circle no se interrumpen entre sí):
// sin cerrojos. Los contadores de los cuadros son globales y crecen siempre;
// cada copia se queda con los de su principio y resta al acabar.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _zx_netstats_h
#define _zx_netstats_h

#include <circle/string.h>
#include <circle/types.h>

// Lo de los cuadros (lo apunta el bucle del kernel)
struct TNetFrameCounters
{
	u64	nFrames;		// cuadros emulados
	u64	nMenuFrames;		// vueltas con un menú abierto o en pausa (sin emular)
	u64	nEmuUs;			// emulando (RunFrame y lo de cada cuadro)
	u64	nSharedUs;		// de eso, el núcleo 0 en las tareas (la máquina, en el 2)
	u64	nYieldAfterUs;		// en las tareas tras cada cuadro (la red, la tarjeta...)
	u64	nIdleUs;		// esperando el cuadro siguiente (también en las tareas)
	u64	nLate;			// cuadros que empiezan tarde (más de 1 ms)
	unsigned nLateMaxUs;		// el mayor retraso desde que empezó la primera copia activa
};

class CNetStats
{
public:
	CNetStats (void);

	// Las de cada copia (un objeto por trabajador de la web)
	void Begin (const char *pKind, const char *pName, u64 nNowUs);
	boolean IsActive (void) const { return m_bActive; }
	void AddBytes (u64 nBytes)		{ m_nBytes += nBytes; }
	void AddWait (unsigned nUs)		{ m_nWaitUs += nUs; }	// esperando la red
	void AddSD (unsigned nUs);					// una lectura o escritura
	// Al acabar: la línea del registro (pContext: el modelo, la red...)
	void End (u64 nNowUs, boolean bComplete, const char *pContext, CString *pLine);

	// Las de los cuadros
	static TNetFrameCounters s_Frames;
	static unsigned s_nActive;		// copias en curso
	static void FrameLate (unsigned nLateUs);
	static void (*s_pContext) (CString *pContext);	// lo pone el kernel (modelo, red)
	// los de TCP (los pone el kernel; crecen siempre): segmentos que la Pi ha
	// repetido y que le han llegado fuera de orden. Son de todas las conexiones
	static const unsigned *s_pResent, *s_pOutOfOrder;

	// La línea (pura, para la prueba en el PC)
	static void Format (CString *pLine, const char *pKind, const char *pName, u64 nBytes,
			    u64 nTotalUs, u64 nWaitUs, u64 nSDUs, unsigned nSDOps, unsigned nSDMaxUs,
			    const TNetFrameCounters &rDiff, boolean bComplete, const char *pContext);

private:
	boolean m_bActive;
	CString m_Kind;
	CString m_Name;
	u64 m_nStartUs;
	u64 m_nBytes;
	u64 m_nWaitUs;
	u64 m_nSDUs;
	unsigned m_nSDOps;
	unsigned m_nSDMaxUs;
	unsigned m_nResent, m_nOutOfOrder;	// (los del principio)
	TNetFrameCounters m_Start;
};

#endif
