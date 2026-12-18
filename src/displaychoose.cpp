//
// displaychoose.cpp
//
// Ver displaychoose.h.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "displaychoose.h"
#include <string.h>

// Los modos CEA de 60 Hz y su pareja de 50 (mismo tamaño y mismo reloj de
// píxel: el sonido HDMI no cambia)
static const uint8_t CEAPairs[][2] =
{
	{2, 17}, {3, 18},		// 480p / 576p (4:3 y 16:9)
	{4, 19},			// 720p
	{5, 20},			// 1080i
	{6, 21}, {7, 22},		// 480i / 576i
	{16, 31},			// 1080p
};

unsigned CEAPartner (unsigned nVIC, bool b50)
{
	for (unsigned i = 0; i < sizeof CEAPairs / sizeof CEAPairs[0]; i++)
	{
		if (CEAPairs[i][0] == nVIC || CEAPairs[i][1] == nVIC)
		{
			return CEAPairs[i][b50 ? 1 : 0];
		}
	}
	return 0;
}

bool ParseEDID (const uint8_t *pBase, const uint8_t *pExt, unsigned nExt, TEDIDInfo *pInfo)
{
	memset (pInfo, 0, sizeof *pInfo);
	static const uint8_t Header[8] = {0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00};
	if (pBase == 0 || memcmp (pBase, Header, 8) != 0)
	{
		return false;
	}
	pInfo->bValid = true;
	pInfo->nBlocks = 1 + pBase[126];

	// los cuatro descriptores de 18 bytes
	for (unsigned d = 0; d < 4; d++)
	{
		const uint8_t *p = pBase + 54 + d * 18;
		if (p[0] != 0 || p[1] != 0)
		{
			if (d == 0)		// el DTD preferido
			{
				unsigned nClock = (p[0] | p[1] << 8) * 10000;
				unsigned nHA = p[2] | (p[4] >> 4) << 8, nHB = p[3] | (p[4] & 15) << 8;
				unsigned nVA = p[5] | (p[7] >> 4) << 8, nVB = p[6] | (p[7] & 15) << 8;
				unsigned nTotal = (nHA + nHB) * (nVA + nVB);
				pInfo->nPrefWidth = nHA;
				pInfo->nPrefHeight = nVA;
				if (nTotal != 0)
				{
					pInfo->nPrefHz = (nClock + nTotal / 2) / nTotal;
				}
			}
			continue;
		}
		if (p[3] == 0xFD)		// rango (con los bits de +255 de EDID 1.4)
		{
			pInfo->nMinVHz = p[5] + ((p[4] & 1) ? 255 : 0);
			pInfo->nMaxVHz = p[6] + ((p[4] & 2) ? 255 : 0);
		}
		else if (p[3] == 0xFC)		// nombre
		{
			unsigned n = 0;
			for (; n < 13 && p[5 + n] != 0x0A; n++)
			{
				pInfo->Name[n] = (char) p[5 + n];
			}
			pInfo->Name[n] = '\0';
		}
	}

	// las ampliaciones CEA-861: los VIC del bloque de vídeo (SVD)
	for (unsigned b = 0; b < nExt && pExt != 0; b++)
	{
		const uint8_t *e = pExt + b * 128;
		if (e[0] != 0x02)
		{
			continue;
		}
		unsigned nEnd = e[2];
		for (unsigned i = 4; i < nEnd && i < 127; )
		{
			unsigned nTag = e[i] >> 5, nLen = e[i] & 31;
			if (nTag == 2)
			{
				for (unsigned k = 1; k <= nLen && i + k < 127; k++)
				{
					// (VIC 1-64: el bit 7 es «nativo»; desde el 129, 8 bits)
					uint8_t v = e[i + k];
					uint8_t nVIC = (v >= 129 && v <= 192) ? v & 0x7F : v;
					if (pInfo->nVICs < sizeof pInfo->VIC)
					{
						pInfo->VIC[pInfo->nVICs++] = nVIC;
					}
				}
			}
			i += nLen + 1;
		}
	}
	return true;
}

static bool HasVIC (const TEDIDInfo &rEDID, unsigned nVIC)
{
	for (unsigned i = 0; i < rEDID.nVICs; i++)
	{
		if (rEDID.VIC[i] == nVIC)
		{
			return true;
		}
	}
	return false;
}

static bool NearHz (unsigned nHz, unsigned nTarget)
{
	return nHz + 1 >= nTarget && nHz <= nTarget + 1;
}

static void Keep (TDisplayAction *pAction, const char *pReason)
{
	pAction->Type = DisplayKeep;
	pAction->pReason = pReason;
}

// Volver al modo del arranque. Si era el de hdmi_cvt (DMT 87), con un CVT:
// el DMT 87 sería el último CVT pedido
static void BackToBoot (const TDisplayState &rBoot, TDisplayAction *pAction)
{
	if (rBoot.nGroup == DISPLAY_GROUP_DMT && rBoot.nMode == DISPLAY_DMT_CUSTOM)
	{
		pAction->Type = DisplayCVT;
		pAction->nWidth = rBoot.nWidth;
		pAction->nHeight = rBoot.nHeight;
		pAction->nHz = rBoot.nFrameRate;
	}
	else
	{
		pAction->Type = DisplayMode;
		pAction->nGroup = rBoot.nGroup;
		pAction->nMode = rBoot.nMode;
	}
	pAction->pReason = "boot mode";
}

void DisplayChoose (const TDisplayState &rCur, const TDisplayState &rBoot,
		    const TEDIDInfo &rEDID, unsigned nTarget, TDisplayAction *pAction)
{
	memset (pAction, 0, sizeof *pAction);

	bool bAtBoot = rCur.nGroup == rBoot.nGroup && rCur.nMode == rBoot.nMode
		    && rCur.nWidth == rBoot.nWidth && rCur.nHeight == rBoot.nHeight
		    && rCur.nFrameRate == rBoot.nFrameRate;

	if (rCur.nWidth == 0 || rCur.nGroup == 0)
	{
		Keep (pAction, "no HDMI mode");
		return;
	}

	if (nTarget == 0)
	{
		if (bAtBoot)
		{
			Keep (pAction, "already the boot mode");
		}
		else
		{
			BackToBoot (rBoot, pAction);
		}
		return;
	}

	if (NearHz (rCur.nFrameRate, nTarget))
	{
		Keep (pAction, "already at that rate");
		return;
	}

	// el del arranque, si es de ese tamaño y esa frecuencia
	if (   !bAtBoot && NearHz (rBoot.nFrameRate, nTarget)
	    && rBoot.nWidth == rCur.nWidth && rBoot.nHeight == rCur.nHeight)
	{
		BackToBoot (rBoot, pAction);
		return;
	}

	// una tele: la pareja CEA, si está en el EDID (o si el EDID no la dice)
	if (rCur.nGroup == DISPLAY_GROUP_CEA)
	{
		unsigned nVIC = CEAPartner (rCur.nMode, nTarget == 50);
		if (nVIC != 0)
		{
			if (rEDID.bValid && rEDID.nVICs > 0 && !HasVIC (rEDID, nVIC))
			{
				Keep (pAction, "the screen does not list the CEA mode");
				return;
			}
			pAction->Type = DisplayMode;
			pAction->nGroup = DISPLAY_GROUP_CEA;
			pAction->nMode = nVIC;
			pAction->pReason = "CEA pair";
			return;
		}
	}

	// un monitor (o un modo CEA sin pareja): un modo a medida, si el rango
	// del EDID lo admite
	if (rCur.nScanMode != 0)
	{
		Keep (pAction, "interlaced");
		return;
	}
	if (!rEDID.bValid || rEDID.nMinVHz == 0 || rEDID.nMaxVHz == 0)
	{
		Keep (pAction, "no refresh range in the EDID");
		return;
	}
	if (nTarget < rEDID.nMinVHz || nTarget > rEDID.nMaxVHz)
	{
		Keep (pAction, "out of the screen's refresh range");
		return;
	}
	pAction->Type = DisplayCVT;
	pAction->nWidth = rCur.nWidth;
	pAction->nHeight = rCur.nHeight;
	pAction->nHz = nTarget;
	pAction->pReason = "CVT";
}

unsigned DisplayMachineMilliHz (unsigned nClockHz, unsigned nFrameTstates)
{
	if (nFrameTstates == 0)
	{
		return 0;
	}
	return (unsigned) (((unsigned long long) nClockHz * 1000 + nFrameTstates / 2) / nFrameTstates);
}

bool DisplayGenlockPPM (unsigned nMachineMilliHz, unsigned nDisplayMilliHz,
			int nMinPPM, int nMaxPPM, int *pPPM)
{
	*pPPM = 0;
	if (nMachineMilliHz == 0 || nDisplayMilliHz == 0)
	{
		return false;
	}
	// (m / d - 1) × 10^6, redondeado
	long long nNum = ((long long) nMachineMilliHz - (long long) nDisplayMilliHz) * 1000000;
	long long nPPM = (nNum >= 0 ? nNum + nDisplayMilliHz / 2 : nNum - (long long) nDisplayMilliHz / 2)
		       / (long long) nDisplayMilliHz;
	if (nPPM < nMinPPM || nPPM > nMaxPPM)
	{
		return false;
	}
	*pPPM = (int) nPPM;
	return true;
}

unsigned DisplayMachineHz (unsigned nClockHz, unsigned nFrameTstates)
{
	if (nFrameTstates == 0)
	{
		return 50;
	}
	// Hz × 10 para no depender de la coma flotante
	unsigned long long nHz10 = (unsigned long long) nClockHz * 10 / nFrameTstates;
	return nHz10 > 550 ? 60 : 50;
}
