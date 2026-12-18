//
// summertime.h - El horario de verano (dst=): europeo o de EE. UU. y Canadá
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _zx_summertime_h
#define _zx_summertime_h

enum TSummerRule
{
	SummerRuleOff,		// dst=0
	SummerRuleEU,		// dst=1: del último domingo de marzo al último de octubre, a la 01:00 UTC
	SummerRuleAlways,	// dst=on
	SummerRuleUS		// dst=us: del segundo domingo de marzo al primero de noviembre, a las 02:00 de allí
};

// Minutos que se suman a la zona (nZoneMinutes, la de tz=) en el instante nUTC
// (segundos desde 1970): 0 o 60
int SummerTimeMinutes (unsigned nUTC, int nZoneMinutes, TSummerRule Rule);

#endif
