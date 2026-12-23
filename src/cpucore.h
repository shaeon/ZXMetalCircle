//
// cpucore.h - La máquina emulada en su propio núcleo (el 2)
//
// En las Pi de varios núcleos, el núcleo 0 lleva el bucle del emulador, el
// USB, la red, la tarjeta y el sonido; el 1 amplía la imagen (videocore.h) y
// el 2 emula: el Z80, la ULA, el AY y los periféricos (CMachine::RunFrame).
//
//   - El núcleo 0 encarga un cuadro (Start) y, hasta que acaba (IsDone), sigue
//     con las tareas de la red. Entre cuadro y cuadro, el 2 está parado: los
//     menús, las cargas y los snapshots tocan la máquina como siempre.
//   - Lo que el cuadro necesita y solo puede hacer el 0 (la tarjeta, la red,
//     FatFs...) se lo pide con OnCore0: el 2 espera y el 0 lo hace en Serve.
//     Desde cualquier otro núcleo, OnCore0 lo hace en el momento.
//   - Las tareas de Circle que miran o cambian la máquina (el depurador de la
//     web) esperan antes a que no haya un cuadro en marcha (CKernel).
//
// Con un solo núcleo (la Pi 1 y la Zero, y las pruebas en el PC), OnCore0 es
// una llamada normal y esta clase no existe.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _zx_cpucore_h
#define _zx_cpucore_h

#ifndef CPUCORE_TEST
#include <circle/sysconfig.h>
#endif

#if defined (ARM_ALLOW_MULTI_CORE) || defined (CPUCORE_TEST)

#define CPU_CORE		2

#ifdef CPUCORE_TEST
// (test/host/cpucore_test.cpp: los núcleos son hilos)
unsigned CPUCoreThis (void);
void CPUCoreSleep (void);
void CPUCoreWake (void);
#else
#include <circle/multicore.h>
#include <circle/synchronize.h>
inline unsigned CPUCoreThis (void)	{ return CMultiCoreSupport::ThisCore (); }
// WFE no se pierde un aviso (SEV) que llegue justo antes
inline void CPUCoreSleep (void)		{ asm volatile ("wfe"); }
inline void CPUCoreWake (void)		{ DataSyncBarrier (); asm volatile ("sev"); }
#endif

class CCPUCore
{
public:
	typedef void TFunc (void *pParam);

	// Núcleo 0: encarga un trabajo (solo con el anterior acabado)
	static void Start (TFunc *pFunc, void *pParam)
	{
		s_pJob = pFunc;
		s_pJobParam = pParam;
		__atomic_store_n (&s_bJob, true, __ATOMIC_RELEASE);
		CPUCoreWake ();
	}
	static bool IsDone (void)	{ return !__atomic_load_n (&s_bJob, __ATOMIC_ACQUIRE); }

	// Núcleo 0, mientras no acaba: hace lo que el 2 haya pedido (TRUE: algo)
	static bool Serve (void)
	{
		if (!__atomic_load_n (&s_bRequest, __ATOMIC_ACQUIRE))
		{
			return false;
		}
		(*s_pRequest) (s_pRequestParam);
		__atomic_store_n (&s_bRequest, false, __ATOMIC_RELEASE);
		CPUCoreWake ();
		return true;
	}

	// Núcleo 2: espera trabajos y los hace. No vuelve
	static void Loop (void)
	{
		for (;;)
		{
			if (IsDone ())
			{
				CPUCoreSleep ();
				continue;
			}
			(*s_pJob) (s_pJobParam);
			__atomic_store_n (&s_bJob, false, __ATOMIC_RELEASE);
		}
	}

	// Núcleo 2: que lo haga el 0, y espera a que termine
	static void Request (TFunc *pFunc, void *pParam)
	{
		s_pRequest = pFunc;
		s_pRequestParam = pParam;
		__atomic_store_n (&s_bRequest, true, __ATOMIC_RELEASE);
		while (__atomic_load_n (&s_bRequest, __ATOMIC_ACQUIRE))
		{
			CPUCoreSleep ();
		}
	}

private:
	static inline TFunc *s_pJob = 0;
	static inline void *s_pJobParam = 0;
	static inline bool s_bJob = false;
	static inline TFunc *s_pRequest = 0;
	static inline void *s_pRequestParam = 0;
	static inline bool s_bRequest = false;
};

template <class T> inline void OnCore0 (T Func)
{
	if (CPUCoreThis () != CPU_CORE)
	{
		Func ();
		return;
	}
	CCPUCore::Request ([] (void *pParam) { (*static_cast<T *> (pParam)) (); }, &Func);
}

#else

template <class T> inline void OnCore0 (T Func)
{
	Func ();
}

#endif

#endif
