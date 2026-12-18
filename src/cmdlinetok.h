//
// cmdlinetok.h - Las opciones de cmdline.txt, una a una
//
// Se separan con espacios; entre comillas, los espacios no separan:
// autorun="mis juegos/manic miner.tap" es una sola opción. (Lo usan la
// lectura de la configuración, CSettings::Merge al guardar y CheckOptions.)
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _zx_cmdlinetok_h
#define _zx_cmdlinetok_h

// El fin de la opción que empieza en p: el primer espacio, tabulador o fin de
// línea que no va entre comillas
static inline const char *CmdLineTokenEnd (const char *p)
{
	bool bQuoted = false;
	while (*p != '\0' && *p != '\r' && *p != '\n' && (bQuoted || (*p != ' ' && *p != '\t')))
	{
		if (*p == '"')
		{
			bQuoted = !bQuoted;
		}
		p++;
	}
	return p;
}

// El valor (pValue, nValue: tal cual en la línea) sin las comillas, en pOut;
// devuelve su largo
static inline unsigned CmdLineUnquote (const char *pValue, unsigned nValue, char *pOut, unsigned nSize)
{
	unsigned n = 0;
	for (unsigned i = 0; i < nValue && n + 1 < nSize; i++)
	{
		if (pValue[i] != '"')
		{
			pOut[n++] = pValue[i];
		}
	}
	pOut[n] = '\0';
	return n;
}

#endif
