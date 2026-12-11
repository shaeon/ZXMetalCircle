//
// padassign.cpp
//
// A qué jugador va cada mando conectado (ver padassign.h)
//
#include "padassign.h"
#include <stdlib.h>
#include <string.h>

static boolean IsAuto (const char *p)
{
	return p == 0 || p[0] == '\0' || strcmp (p, "auto") == 0;
}

// Cuánto mide el modelo ("vvvv:pppp") al principio de un id o un valor
static unsigned ModelLength (const char *p)
{
	unsigned n = 0;
	while (p[n] != '\0' && p[n] != '@' && p[n] != '#')
	{
		n++;
	}
	return n;
}

static boolean SameModel (const char *pWant, unsigned nModel, const char *pId)
{
	return ModelLength (pId) == nModel && strncmp (pWant, pId, nModel) == 0;
}

// El mando que corresponde a pWant, que no sea nExcept; -1 si no hay:
// - "auto": el primero conectado;
// - "vvvv:pppp@ruta": ese modelo en ese puerto o, si no está, el único
//   conectado de ese modelo (si hay más de uno, no se sabe cuál: ninguno);
// - "vvvv:pppp#n" (de antes de recordar el puerto): el n-ésimo de ese modelo;
// - "vvvv:pppp": el primero de ese modelo
// (bExact: sin lo de «el único de ese modelo»)
static int Pick (unsigned nPads, const char *const Ids[], const boolean bConnected[],
		 const char *pWant, int nExcept, boolean bExact = FALSE)
{
	if (IsAuto (pWant))
	{
		for (unsigned i = 0; i < nPads; i++)
		{
			if (bConnected[i] && (int) i != nExcept)
			{
				return i;
			}
		}
		return -1;
	}

	unsigned nModel = ModelLength (pWant);
	const char *pSuffix = pWant + nModel;
	unsigned nNth = *pSuffix == '#' ? (unsigned) atoi (pSuffix + 1) : 1;
	int nOnly = -1;
	unsigned nSame = 0;
	for (unsigned i = 0; i < nPads; i++)
	{
		if (!bConnected[i] || !SameModel (pWant, nModel, Ids[i]))
		{
			continue;
		}
		if (*pSuffix == '@')
		{
			if (strcmp (Ids[i] + nModel, pSuffix) == 0)
			{
				return (int) i == nExcept ? -1 : (int) i;	// ese mando, en ese puerto
			}
			if ((int) i != nExcept)
			{
				nOnly = i;
				nSame++;
			}
			continue;
		}
		if (*pSuffix == '#')
		{
			// el n-ésimo de su modelo (cuenta también el del otro jugador,
			// como cuando el id llevaba el número)
			if (--nNth == 0)
			{
				return (int) i == nExcept ? -1 : (int) i;
			}
			continue;
		}
		if ((int) i != nExcept)
		{
			return i;		// "vvvv:pppp": el primero libre de ese modelo
		}
	}
	return nSame == 1 && !bExact ? nOnly : -1;
}

void AssignPads (unsigned nPads, const char *const Ids[], const boolean bConnected[],
		 const char *pPad1, const char *pPad2, const char *pExtra, boolean bPlayer2,
		 u8 Players[])
{
	// Primero los mandos concretos que están en su puerto (de los dos
	// jugadores, el 1 antes), luego los concretos que no están en el suyo, y
	// al final "auto", para que nadie se quede con el mando del otro
	boolean bWant1 = !IsAuto (pPad1);
	boolean bWant2 = bPlayer2 && !IsAuto (pPad2);
	int nP1 = -1, nP2 = -1;
	if (bWant1)
	{
		nP1 = Pick (nPads, Ids, bConnected, pPad1, -1, TRUE);
	}
	if (bWant2)
	{
		nP2 = Pick (nPads, Ids, bConnected, pPad2, nP1, TRUE);
	}
	if (bWant1 && nP1 < 0)
	{
		nP1 = Pick (nPads, Ids, bConnected, pPad1, nP2);
	}
	if (bWant2 && nP2 < 0)
	{
		nP2 = Pick (nPads, Ids, bConnected, pPad2, nP1);
	}
	if (!bWant1)
	{
		nP1 = Pick (nPads, Ids, bConnected, "auto", nP2);
	}
	if (bPlayer2 && !bWant2)
	{
		nP2 = Pick (nPads, Ids, bConnected, "auto", nP1);
	}

	u8 nExtra =   pExtra != 0 && strcmp (pExtra, "menu") == 0 ? PAD_ASSIGN_MENU
		    : (pExtra != 0 && strcmp (pExtra, "p2") == 0 && bPlayer2 ? 1 : 0);
	for (unsigned i = 0; i < nPads; i++)
	{
		Players[i] = (int) i == nP1 ? 0 : ((int) i == nP2 ? 1 : nExtra);
	}
}
