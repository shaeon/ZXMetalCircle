// romlabels_test.cpp - Las tablas de nombres de la ROM del 48K y del ZX81 para
// el depurador (romlabels.cpp, romlabels81.cpp): ordenadas, sin repetir, sin
// comillas (van tal cual a /dbglabels.js) y con algunos nombres conocidos
#include "romlabels.h"
#include <stdio.h>
#include <string.h>

static int fails = 0;
static void chk (const char *pWhat, bool bOK)
{
	printf ("%s  %s\n", bOK ? "ok   " : "FALLO", pWhat);
	if (!bOK) fails++;
}

static void Table (const char *pName, const TROMLabel *pTable, unsigned nCount, unsigned nROMEnd, unsigned nMin)
{
	char Buf[128];
	bool bSorted = true, bNames = true;
	unsigned nInROM = 0;
	for (unsigned i = 0; i < nCount; i++)
	{
		if (i > 0 && pTable[i].nAddress <= pTable[i - 1].nAddress) bSorted = false;
		const char *p = pTable[i].pName;
		if (*p == '\0' || strlen (p) > 24 || strchr (p, '"') || strchr (p, '\\')) bNames = false;
		if (pTable[i].nAddress < nROMEnd) nInROM++;
	}
	snprintf (Buf, sizeof Buf, "%s: %u nombres, ordenados y sin repetir", pName, nCount);
	chk (Buf, bSorted && nCount >= nMin);
	snprintf (Buf, sizeof Buf, "%s: nombres válidos para JavaScript", pName);
	chk (Buf, bNames);
	snprintf (Buf, sizeof Buf, "%s: %u en la ROM", pName, nInROM);
	chk (Buf, nInROM >= nMin);
}

static const char *Find (const TROMLabel *pTable, unsigned nCount, unsigned nAddress)
{
	for (unsigned i = 0; i < nCount; i++)
	{
		if (pTable[i].nAddress == nAddress) return pTable[i].pName;
	}
	return "";
}

int main (void)
{
	Table ("48K", ROMLabels48, ROMLabels48Count, 0x4000, 900);
	Table ("ZX81", ROMLabels81, ROMLabels81Count, 0x2000, 600);
	chk ("ZX81: todos por debajo de $2000", ROMLabels81[ROMLabels81Count - 1].nAddress < 0x2000);
	chk ("48K: $0556 LD-BYTES", strcmp (Find (ROMLabels48, ROMLabels48Count, 0x0556), "LD-BYTES") == 0);
	chk ("ZX81: $0000 START", strcmp (Find (ROMLabels81, ROMLabels81Count, 0x0000), "START") == 0);
	chk ("ZX81: $0A2A CLS", strcmp (Find (ROMLabels81, ROMLabels81Count, 0x0A2A), "CLS") == 0);
	chk ("ZX81: $0F46 BREAK-1", strcmp (Find (ROMLabels81, ROMLabels81Count, 0x0F46), "BREAK-1") == 0);
	chk ("ZX81: $0340 LOAD", strcmp (Find (ROMLabels81, ROMLabels81Count, 0x0340), "LOAD") == 0);
	chk ("ZX81: $02F6 SAVE", strcmp (Find (ROMLabels81, ROMLabels81Count, 0x02F6), "SAVE") == 0);
	printf (fails ? "\n%d FALLOS\n" : "\nTodo bien\n", fails);
	return fails ? 1 : 0;
}
