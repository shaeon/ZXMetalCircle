//
// usbport.cpp - El puerto USB de un aparato (ver usbport.h)
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "usbport.h"
#include <circle/usb/usbstandardhub.h>
#include <stdio.h>

#define MAX_TIERS	7		// (USB admite 5 hubs seguidos)

void USBPortPath (CUSBDevice *pDevice, char *pPath, unsigned nSize)
{
	pPath[0] = '\0';
	if (pDevice == 0 || nSize == 0)
	{
		return;
	}

	// de abajo arriba: el puerto en cada hub (GetParentHub y GetParentPortIndex,
	// que build.sh añade a Circle), hasta el aparato del puerto del controlador
	unsigned Ports[MAX_TIERS];
	unsigned nPorts = 0;
	CUSBDevice *pDev = pDevice;
	while (pDev != 0 && pDev->GetParentHub () != 0)
	{
		if (nPorts >= MAX_TIERS)
		{
			return;
		}
		Ports[nPorts++] = pDev->GetParentPortIndex () + 1;
		pDev = pDev->GetParentHub ()->GetDevice ();
	}
	if (pDev == 0)
	{
		return;
	}
#if RASPPI >= 4
	unsigned nRoot = pDev->GetRootHubPortID ();	// xHCI: hay varios
#else
	unsigned nRoot = 1;				// DWHCI: uno solo
#endif

	unsigned n = snprintf (pPath, nSize, "%u", nRoot);
	for (unsigned i = nPorts; i-- > 0 && n < nSize; )
	{
		n += snprintf (pPath + n, nSize - n, "%s%u", i == nPorts - 1 ? "-" : ".", Ports[i]);
	}
	if (n >= nSize)
	{
		pPath[0] = '\0';		// (no cabe: mejor nada que media)
	}
}
