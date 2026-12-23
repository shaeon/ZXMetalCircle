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
#include <strings.h>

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

// [all]: lo que sigue vale para todos los modelos, como la parte de arriba
static bool IsAllSection (const char *p, const char *pEnd)
{
	p = SkipSpaces (p, pEnd);
	if (pEnd - p < 5 || strncasecmp (p, "[all]", 5) != 0)
	{
		return false;
	}
	p = SkipSpaces (p + 5, pEnd);
	return p == pEnd || *p == '#';
}

bool ConfigTxtGet (const char *pText, const char *pKey, char *pValue, unsigned nSize)
{
	// (la última que vale, como hace el firmware: la de más abajo de la
	// parte de arriba o de una sección [all])
	bool bGlobal = true, bFound = false;
	for (const char *p = pText; *p != '\0'; p = NextLine (p))
	{
		const char *pEnd = LineEnd (p);
		if (IsSection (p, pEnd))
		{
			bGlobal = IsAllSection (p, pEnd);
			continue;
		}
		const char *pVal = bGlobal ? MatchKey (p, pEnd, pKey) : 0;
		if (pVal != 0)
		{
			unsigned n = 0;
			while (pVal < pEnd && *pVal != ' ' && *pVal != '\t' && *pVal != '#' && n + 1 < nSize)
			{
				pValue[n++] = *pVal++;
			}
			pValue[n] = '\0';
			bFound = true;
		}
	}
	return bFound;
}

// pText sin las líneas de pKey que valen para todos (la parte de arriba y las
// secciones [all]), salvo la primera de arriba si bKeepFirst. false si no
// cabe en pOut
static bool DeleteGlobal (const char *pText, const char *pKey, bool bKeepFirst, char *pOut, unsigned nOutSize)
{
	char *q = pOut;
	bool bGlobal = true, bTop = true;
	for (const char *p = pText; *p != '\0'; )
	{
		const char *pEnd = LineEnd (p);
		const char *pNext = NextLine (p);
		if (IsSection (p, pEnd))
		{
			bTop = false;
			bGlobal = IsAllSection (p, pEnd);
		}
		else if (bGlobal && MatchKey (p, pEnd, pKey) != 0)
		{
			if (!(bKeepFirst && bTop))
			{
				p = pNext;		// (fuera)
				continue;
			}
			bKeepFirst = false;
		}
		unsigned n = pNext - p;
		if ((unsigned) (q - pOut) + n + 1 > nOutSize)
		{
			return false;
		}
		memcpy (q, p, n);
		q += n;
		p = pNext;
	}
	if ((unsigned) (q - pOut) + 1 > nOutSize)
	{
		return false;
	}
	*q = '\0';
	return true;
}

static bool IsComment (const char *p, const char *pEnd)
{
	p = SkipSpaces (p, pEnd);
	return p < pEnd && *p == '#';
}

static bool IsBlank (const char *p, const char *pEnd)
{
	return SkipSpaces (p, pEnd) == pEnd;
}

bool ConfigTxtSet (const char *pText, const char *pKey, const char *pValue, char *pOut, unsigned nOutSize)
{
	// Una sola línea de la opción para todos: fuera las repetidas de la parte
	// de arriba y las de las secciones [all] (el firmware se queda con la
	// última: con dos, la nueva no valdría)
	static char Clean[CONFIG_TXT_HDMI_MAX + 256];
	if (!DeleteGlobal (pText, pKey, true, Clean, sizeof Clean))
	{
		return false;
	}
	pText = Clean;

	// Dónde va la línea nueva: en lugar de la de la opción o, si no está,
	// tras la última línea de la parte de arriba, antes de la primera sección
	// (o al final). Si encima de la sección hay líneas en blanco y comentarios
	// pegados a ella («# Pi 3 y Zero 2 W: ...» sobre [pi3]), van con la
	// sección: la línea nueva queda delante. Una
	// opción que se quedó ahí (lo hacían las versiones de antes) se lleva
	// también arriba.
	const char *pFound = 0, *pFoundEnd = 0;
	const char *pTail = 0;			// blancos y comentarios seguidos antes de la sección
	bool bTailComments = false;
	const char *pSection = 0;
	for (const char *p = pText; ; p = NextLine (p))
	{
		const char *pEnd = LineEnd (p);
		if (*p == '\0' || IsSection (p, pEnd))
		{
			pSection = p;
			break;
		}
		if (MatchKey (p, pEnd, pKey) != 0)
		{
			if (pFound == 0)
			{
				pFound = p;
				pFoundEnd = pEnd;
			}
			continue;		// (no corta los blancos y comentarios de antes de la sección)
		}
		if (IsBlank (p, pEnd))
		{
			if (pTail == 0 || bTailComments)	// (los comentarios de antes de un blanco no van con la sección)
			{
				pTail = p;
				bTailComments = false;
			}
		}
		else if (IsComment (p, pEnd))
		{
			if (pTail == 0)
			{
				pTail = p;
			}
			bTailComments = true;
		}
		else
		{
			pTail = 0;
		}
	}
	const char *pInsert = *pSection != '\0' && pTail != 0 ? pTail : pSection;

	// la línea de la opción, si se cambia en su sitio (sin el salto, que se
	// queda); o el sitio donde se añade y, si estaba pegada a la sección, la
	// línea que se quita (con su salto)
	const char *pFrom, *pTo, *pSkip = 0, *pSkipEnd = 0;
	if (pFound != 0 && pFound < pInsert)
	{
		pFrom = pFound;
		pTo = pFoundEnd;
	}
	else
	{
		pFrom = pTo = pInsert;
		if (pFound != 0)
		{
			pSkip = pFound;
			pSkipEnd = NextLine (pFound);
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
	if (pSkip != 0)
	{
		memcpy (q, pTo, pSkip - pTo);
		q += pSkip - pTo;
		strcpy (q, pSkipEnd);
	}
	else
	{
		strcpy (q, pTo);
	}
	return true;
}

bool ConfigTxtDelete (const char *pText, const char *pKey, char *pOut, unsigned nOutSize)
{
	return DeleteGlobal (pText, pKey, false, pOut, nOutSize);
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
	{"21", "1", "21"},	// 576i 50 Hz 4:3 (entrelazado; el firmware repite cada píxel)
	{"22", "1", "22"},	// 576i 50 Hz 16:9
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
	// disable_overscan=1 (el de fábrica): sin él, en los modos de tele el
	// firmware deja un marco negro (32 píxeles en 576p/480p, 48 en 720p y
	// 1080p) y la imagen ya no va píxel a píxel. Se pone si falta y no hay un
	// overscan elegido a mano (ni disable_overscan=0)
	char Value[8];
	if (   !ConfigTxtGet (A, "disable_overscan", Value, sizeof Value)
	    && !ConfigTxtGet (A, "overscan_left", Value, sizeof Value)
	    && !ConfigTxtGet (A, "overscan_right", Value, sizeof Value)
	    && !ConfigTxtGet (A, "overscan_top", Value, sizeof Value)
	    && !ConfigTxtGet (A, "overscan_bottom", Value, sizeof Value))
	{
		if (!ConfigTxtSet (A, "disable_overscan", "1", B, sizeof B))
		{
			return false;
		}
		strcpy (A, B);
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
