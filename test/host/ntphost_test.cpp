// ntp= (el servidor de hora): qué nombres y qué IP se admiten en la
// configuración y en cmdline.txt (CSettings::IsValidHost), y que la fila es
// de las que se escriben, en la página de la red, con «automático» vacía.
//
//   g++ -O2 -std=c++17 -I. -I$S -o ntphost_test ntphost_test.cpp $S/settings.cpp t_stub.cpp
#include "settings.h"
#include <stdio.h>
#include <string.h>

static int fails = 0;
static void chk (const char *pWhat, bool bOK)
{
	printf ("%s  %s\n", bOK ? "ok   " : "FALLO", pWhat);
	if (!bOK) fails++;
}

int main (void)
{
	const char *Good[] = {"", "pool.ntp.org", "es.pool.ntp.org", "ntp.lan", "router", "192.168.1.1",
			      "time-a.nist.gov", "0.europe.pool.ntp.org", "fritz.box",
			      "a23456789012345678901234567890123456789012345.b"};	// 47
	const char *Bad[] = {"Pool.ntp.org", ".ntp.lan", "ntp.lan.", "ntp..lan", "-ntp.lan", "ntp-.lan",
			     "ntp.-lan", "ntp lan", "ntp_lan", "ntp.lan/x", "a23456789012345678901234567890123456789012345.bc"};
	for (const char *p : Good)
	{
		char Name[80]; snprintf (Name, sizeof Name, "vale: \"%s\"", p);
		chk (Name, CSettings::IsValidHost (p));
	}
	for (const char *p : Bad)
	{
		char Name[80]; snprintf (Name, sizeof Name, "no vale: \"%s\"", p);
		chk (Name, !CSettings::IsValidHost (p));
	}

	CSettings S;
	int n = S.Find ("ntp");
	chk ("existe la fila ntp", n >= 0);
	if (n >= 0)
	{
		chk ("se escribe (IsEditable, IsHost)", CSettings::IsEditable (n) && CSettings::IsHost (n));
		chk ("en la página de la red (la de dns)", S.GetDef (n).nPage == S.GetDef (S.Find ("dns")).nPage);
		chk ("vacía: automático", strcmp (S.GetValue (n), "") == 0 && strcmp (S.GetValueName (n), "automático") == 0);
		S.SetValue ("ntp", "ntp.lan");
		chk ("con valor: el valor", strcmp (S.GetValueName (n), "ntp.lan") == 0);
		chk ("no es de config.txt ni contraseña", !CSettings::IsConfigTxt (n) && !CSettings::IsPassword (n));
	}

	printf (fails ? "\n%d FALLOS\n" : "\ntodo OK\n", fails);
	return fails ? 1 : 0;
}
