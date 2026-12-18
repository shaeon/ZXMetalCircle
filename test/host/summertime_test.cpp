// summertime_test.cpp - El horario de verano europeo y el de EE. UU. y Canadá (summertime.cpp)
#include "summertime.h"
#include <stdio.h>

static int fails = 0;
static void chk (const char *pWhat, bool bOK)
{
	printf ("%s  %s\n", bOK ? "ok   " : "FALLO", pWhat);
	if (!bOK) fails++;
}

// justo antes y justo en el cambio (instantes UTC calculados aparte)
static void Change (const char *pWhat, unsigned nUTC, int nZone, TSummerRule Rule, int nBefore, int nAfter)
{
	char Buf[128];
	snprintf (Buf, sizeof Buf, "%s: %d antes, %d después", pWhat, nBefore, nAfter);
	chk (Buf, SummerTimeMinutes (nUTC - 1, nZone, Rule) == nBefore && SummerTimeMinutes (nUTC, nZone, Rule) == nAfter);
}

int main (void)
{
	Change ("Europa 2026, 29 de marzo 01:00 UTC", 1774746000, 60, SummerRuleEU, 0, 60);
	Change ("Europa 2026, 25 de octubre 01:00 UTC", 1792890000, 60, SummerRuleEU, 60, 0);
	Change ("Europa 2028 (bisiesto), 26 de marzo", 1837645200, 0, SummerRuleEU, 0, 60);
	Change ("Europa 2028, 29 de octubre", 1856394000, 120, SummerRuleEU, 60, 0);
	Change ("Dallas (UTC-6) 2026, 8 de marzo 02:00", 1772956800, -360, SummerRuleUS, 0, 60);
	Change ("Dallas 2026, 1 de noviembre 02:00", 1793516400, -360, SummerRuleUS, 60, 0);
	Change ("Nueva York (UTC-5) 2027, 14 de marzo", 1805007600, -300, SummerRuleUS, 0, 60);
	Change ("Nueva York 2027, 7 de noviembre", 1825567200, -300, SummerRuleUS, 60, 0);
	Change ("Vancouver (UTC-8) 2024 (bisiesto), 10 de marzo", 1710064800, -480, SummerRuleUS, 0, 60);
	Change ("Vancouver 2024, 3 de noviembre", 1730624400, -480, SummerRuleUS, 60, 0);

	// entre los dos: en Dallas ya es verano y en Europa todavía no
	chk ("15 de marzo de 2026: EE. UU. sí, Europa no",
	     SummerTimeMinutes (1773576000, -360, SummerRuleUS) == 60 && SummerTimeMinutes (1773576000, 60, SummerRuleEU) == 0);
	chk ("invierno y Año Nuevo: no", SummerTimeMinutes (1798761600, -360, SummerRuleUS) == 0
					  && SummerTimeMinutes (1798761600, 840, SummerRuleEU) == 0);
	chk ("julio: sí en los dos", SummerTimeMinutes (1783000000, -360, SummerRuleUS) == 60
				   && SummerTimeMinutes (1783000000, 60, SummerRuleEU) == 60);
	chk ("siempre y nunca", SummerTimeMinutes (1798761600, 0, SummerRuleAlways) == 60
			       && SummerTimeMinutes (1783000000, 60, SummerRuleOff) == 0);
	chk ("antes de 1970 en hora local: no", SummerTimeMinutes (0, -720, SummerRuleUS) == 0);

	printf (fails == 0 ? "todo OK\n" : "%d FALLOS\n", fails);
	return fails != 0;
}
