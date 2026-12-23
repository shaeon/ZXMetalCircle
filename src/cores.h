//
// cores.h - Los núcleos de la Pi: quién hace qué
//
//   0: el bucle del emulador, USB, red, tarjeta, sonido
//   1: la ampliación de la imagen (videocore.h; en la Pi 5 la hace el HVS)
//   2: la máquina emulada (cpucore.h)
//   3: libre
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _zx_cores_h
#define _zx_cores_h

#include <circle/sysconfig.h>

#ifdef ARM_ALLOW_MULTI_CORE

#include <circle/memory.h>
#include <circle/multicore.h>
#include "cpucore.h"
#include "videocore.h"

class CCores : public CMultiCoreSupport
{
public:
	// pVideoCore = 0: la imagen, en el núcleo 0 (o el HVS)
	CCores (CVideoCore *pVideoCore)
	:	CMultiCoreSupport (CMemorySystem::Get ()),
		m_pVideoCore (pVideoCore)
	{
	}

	boolean Start (void)		{ return Initialize (); }	// arranca los núcleos 1-3

	void Run (unsigned nCore) override
	{
		if (nCore == 1 && m_pVideoCore != 0)
		{
			m_pVideoCore->Loop ();
		}
		else if (nCore == CPU_CORE)
		{
			CCPUCore::Loop ();
		}
	}

private:
	CVideoCore *m_pVideoCore;
};

#endif

#endif
