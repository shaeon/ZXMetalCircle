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
