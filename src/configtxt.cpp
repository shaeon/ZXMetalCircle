//
// configtxt.cpp - Leer y cambiar una opción de config.txt
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "configtxt.h"
#include <string.h>

// La línea que empieza en p: su final (sin el salto) y el comienzo de la
// siguiente
static const char *LineEnd (const char *p)
{
	while (*p != '\0' && *p != '\r' && *p != '\n')
	{
		p++;
	}
	return p;
}

static const char *NextLine (const char *p)
{
	p = LineEnd (p);
	if (*p == '\r') p++;
	if (*p == '\n') p++;
	return p;
}

static const char *SkipSpaces (const char *p, const char *pEnd)
{
	while (p < pEnd && (*p == ' ' || *p == '\t'))
	{
		p++;
	}
	return p;
}

// Si la línea [p, pEnd) es «pKey = valor», el comienzo del valor; si no, 0
static const char *MatchKey (const char *p, const char *pEnd, const char *pKey)
{
	p = SkipSpaces (p, pEnd);
	unsigned nKey = strlen (pKey);
	if ((unsigned) (pEnd - p) < nKey || strncmp (p, pKey, nKey) != 0)
	{
		return 0;
	}
	p = SkipSpaces (p + nKey, pEnd);
	if (p >= pEnd || *p != '=')
	{
		return 0;
	}
	return SkipSpaces (p + 1, pEnd);
}

static bool IsSection (const char *p, const char *pEnd)
{
	p = SkipSpaces (p, pEnd);
	return p < pEnd && *p == '[';
}

bool ConfigTxtGet (const char *pText, const char *pKey, char *pValue, unsigned nSize)
{
	for (const char *p = pText; *p != '\0'; p = NextLine (p))
	{
		const char *pEnd = LineEnd (p);
		if (IsSection (p, pEnd))
		{
			break;
		}
		const char *pVal = MatchKey (p, pEnd, pKey);
		if (pVal != 0)
		{
			unsigned n = 0;
			while (pVal < pEnd && *pVal != ' ' && *pVal != '\t' && *pVal != '#' && n + 1 < nSize)
			{
				pValue[n++] = *pVal++;
			}
			pValue[n] = '\0';
			return true;
		}
	}
	return false;
}

bool ConfigTxtSet (const char *pText, const char *pKey, const char *pValue, char *pOut, unsigned nOutSize)
{
	// dónde va la línea nueva: en lugar de la de la opción o antes de la
	// primera sección (o al final)
	const char *pFrom = 0, *pTo = 0;
	for (const char *p = pText; ; p = NextLine (p))
	{
		const char *pEnd = LineEnd (p);
		if (*p == '\0' || IsSection (p, pEnd))
		{
			pFrom = pTo = p;		// (se añade)
			break;
		}
		if (MatchKey (p, pEnd, pKey) != 0)
		{
			pFrom = p;
			pTo = pEnd;			// (sin el salto, que se queda)
			break;
		}
	}

	// el salto de línea del fichero (CRLF si lo usa)
	const char *pNewLine = strchr (pText, '\r') != 0 ? "\r\n" : "\n";
	bool bAdd = pFrom == pTo;

	unsigned nPrefix = pFrom - pText;
	unsigned nNeeded = nPrefix + strlen (pKey) + 1 + strlen (pValue) + strlen (pTo) + 2 * strlen (pNewLine) + 1;
	if (nNeeded > nOutSize)
	{
		return false;
	}

	char *q = pOut;
	memcpy (q, pText, nPrefix);
	q += nPrefix;
	// (si se añade al final y la última línea no tiene salto, se le pone)
	if (bAdd && *pTo == '\0' && nPrefix > 0 && pText[nPrefix - 1] != '\n')
	{
		strcpy (q, pNewLine);
		q += strlen (pNewLine);
	}
	strcpy (q, pKey);
	q += strlen (pKey);
	*q++ = '=';
	strcpy (q, pValue);
	q += strlen (pValue);
	if (bAdd)
	{
		strcpy (q, pNewLine);
		q += strlen (pNewLine);
	}
	strcpy (q, pTo);
	return true;
}

bool ConfigTxtDelete (const char *pText, const char *pKey, char *pOut, unsigned nOutSize)
{
	char *q = pOut;
	bool bTop = true;
	for (const char *p = pText; *p != '\0'; )
	{
		const char *pEnd = LineEnd (p);
		const char *pNext = NextLine (p);
		if (bTop && IsSection (p, pEnd))
		{
			bTop = false;
		}
		if (!bTop || MatchKey (p, pEnd, pKey) == 0)
		{
			unsigned n = pNext - p;
			if ((unsigned) (q - pOut) + n + 1 > nOutSize)
			{
				return false;
			}
			memcpy (q, p, n);
			q += n;
		}
		p = pNext;
	}
	if ((unsigned) (q - pOut) + 1 > nOutSize)
	{
		return false;
	}
	*q = '\0';
	return true;
}

// Los modos de «Modo HDMI»: el valor de la opción, el grupo y el número
// (1 = CEA, de teles; 2 = DMT, de monitores de PC)
static const struct { const char *pValue; const char *pGroup; const char *pMode; } HDMIModes[] =
{
	{"31", "1", "31"},	// 1080p 50 Hz 16:9
	{"19", "1", "19"},	// 720p 50 Hz 16:9
	{"16", "1", "16"},	// 1080p 60 Hz 16:9
	{"4", "1", "4"},	// 720p 60 Hz 16:9
	{"17", "1", "17"},	// 576p 50 Hz 4:3
	{"18", "1", "18"},	// 576p 50 Hz 16:9
	{"2", "1", "2"},	// 480p 60 Hz 4:3
	{"3", "1", "3"},	// 480p 60 Hz 16:9
	{"dmt9", "2", "9"},	// 800x600 60 Hz
	{"dmt16", "2", "16"},	// 1024x768 60 Hz
	{"dmt35", "2", "35"},	// 1280x1024 60 Hz
};

const char *ConfigTxtHDMIMode (const char *pText)
{
	char Value[8];
	if (pText == 0)
	{
		return "auto";
	}
	if (ConfigTxtGet (pText, "hdmi_safe", Value, sizeof Value) && strcmp (Value, "1") == 0)
	{
		return "safe";
	}
	char Group[8];
	if (   !ConfigTxtGet (pText, "hdmi_group", Group, sizeof Group)
	    || !ConfigTxtGet (pText, "hdmi_mode", Value, sizeof Value))
	{
		return "auto";
	}
	for (unsigned i = 0; i < sizeof HDMIModes / sizeof HDMIModes[0]; i++)
	{
		if (strcmp (Group, HDMIModes[i].pGroup) == 0 && strcmp (Value, HDMIModes[i].pMode) == 0)
		{
			return HDMIModes[i].pValue;
		}
	}
	return "auto";
}

bool ConfigTxtSetHDMI (const char *pText, const char *pMode, bool bSafe, char *pOut, unsigned nOutSize)
{
	static char A[CONFIG_TXT_HDMI_MAX];
	static char B[CONFIG_TXT_HDMI_MAX];
	if (   !ConfigTxtDelete (pText, "hdmi_safe", A, sizeof A)
	    || !ConfigTxtDelete (A, "hdmi_mode", B, sizeof B)
	    || !ConfigTxtDelete (B, "hdmi_group", A, sizeof A))
	{
		return false;
	}
	for (unsigned i = 0; i < sizeof HDMIModes / sizeof HDMIModes[0]; i++)
	{
		if (strcmp (pMode, HDMIModes[i].pValue) == 0)
		{
			if (   !ConfigTxtSet (A, "hdmi_group", HDMIModes[i].pGroup, B, sizeof B)
			    || !ConfigTxtSet (B, "hdmi_mode", HDMIModes[i].pMode, A, sizeof A))
			{
				return false;
			}
			break;
		}
	}
	if (bSafe)
	{
		return ConfigTxtSet (A, "hdmi_safe", "1", pOut, nOutSize);
	}
	if (strlen (A) + 1 > nOutSize)
	{
		return false;
	}
	strcpy (pOut, A);
	return true;
}

// Los valores de «Salida de vídeo» con compuesto y su sdtv_mode
static const struct { const char *pValue; const char *pMode; } VideoModes[] =
{
	{"pal",		"18"},		// PAL progresivo (288 líneas)
	{"pali",	"2"},		// PAL entrelazado
	{"ntsc",	"16"},		// NTSC progresivo (240 líneas)
	{"ntsci",	"0"},		// NTSC entrelazado
};

const char *ConfigTxtVideo (const char *pText)
{
	char Value[8];
	if (   pText == 0
	    || !(   (ConfigTxtGet (pText, "hdmi_ignore_hotplug", Value, sizeof Value) && strcmp (Value, "1") == 0)
		 || (ConfigTxtGet (pText, "enable_tvout", Value, sizeof Value) && strcmp (Value, "1") == 0))
	    || !ConfigTxtGet (pText, "sdtv_mode", Value, sizeof Value))
	{
		return "hdmi";
	}
	for (unsigned i = 0; i < sizeof VideoModes / sizeof VideoModes[0]; i++)
	{
		if (strcmp (Value, VideoModes[i].pMode) == 0)
		{
			return VideoModes[i].pValue;
		}
	}
	return "hdmi";
}

bool ConfigTxtSetVideo (const char *pText, const char *pVideo, char *pOut, unsigned nOutSize)
{
	static char A[CONFIG_TXT_HDMI_MAX];
	static char B[CONFIG_TXT_HDMI_MAX];

	// disable_overscan, si está, se vuelve a poner detrás (con las sdtv_
	// delante no hace efecto); con compuesto, siempre
	char Overscan[8];
	bool bOverscan = ConfigTxtGet (pText, "disable_overscan", Overscan, sizeof Overscan);

	// fuera todo lo del compuesto (también lo de antes, si cambia de modo)
	static const char *Keys[] = {"sdtv_mode", "sdtv_aspect", "hdmi_ignore_hotplug", "enable_tvout", "disable_overscan"};
	const char *pFrom = pText;
	char *pTo = A;
	for (unsigned i = 0; i < sizeof Keys / sizeof Keys[0]; i++)
	{
		if (!ConfigTxtDelete (pFrom, Keys[i], pTo, CONFIG_TXT_HDMI_MAX))
		{
			return false;
		}
		pFrom = pTo;
		pTo = pTo == A ? B : A;
	}

	const char *pMode = 0;
	for (unsigned i = 0; i < sizeof VideoModes / sizeof VideoModes[0]; i++)
	{
		if (strcmp (pVideo, VideoModes[i].pValue) == 0)
		{
			pMode = VideoModes[i].pMode;
		}
	}
	if (pMode != 0)
	{
		// el compuesto: el modo, 4:3, aunque haya un HDMI enchufado (Pi 0-3)
		// y encendido (la Pi 4 lo necesita y apaga el HDMI; en las demás ya
		// es lo de siempre)
		const char *Set[][2] =
		{
			{"sdtv_mode", pMode}, {"sdtv_aspect", "1"}, {"hdmi_ignore_hotplug", "1"}, {"enable_tvout", "1"}
		};
		for (unsigned i = 0; i < sizeof Set / sizeof Set[0]; i++)
		{
			if (!ConfigTxtSet (pFrom, Set[i][0], Set[i][1], pTo, CONFIG_TXT_HDMI_MAX))
			{
				return false;
			}
			pFrom = pTo;
			pTo = pTo == A ? B : A;
		}
		if (!bOverscan)
		{
			strcpy (Overscan, "1");
			bOverscan = true;
		}
	}
	if (bOverscan)
	{
		return ConfigTxtSet (pFrom, "disable_overscan", Overscan, pOut, nOutSize);
	}
	if (strlen (pFrom) + 1 > nOutSize)
	{
		return false;
	}
	strcpy (pOut, pFrom);
	return true;
}
