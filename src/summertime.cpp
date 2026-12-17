//
// summertime.cpp - El horario de verano (dst=): europeo o de EE. UU. y Canadá
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "summertime.h"

static bool IsLeap (unsigned nYear)
{
	return (nYear % 4 == 0 && nYear % 100 != 0) || nYear % 400 == 0;
}

static unsigned DaysOfMonth (unsigned nMonth, unsigned nYear)	// nMonth desde 0
{
	static const unsigned Days[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
	return nMonth == 1 && IsLeap (nYear) ? 29 : Days[nMonth];
}

int SummerTimeMinutes (unsigned nUTC, int nZoneMinutes, TSummerRule Rule)
{
	switch (Rule)
	{
	case SummerRuleAlways:
		return 60;

	case SummerRuleEU:
	case SummerRuleUS:
		break;

	default:
		return 0;
	}

	// el año: el de la hora local (alrededor de Año Nuevo no hay cambios)
	long long nLocal = (long long) nUTC + nZoneMinutes * 60LL;
	if (nLocal < 0)
	{
		return 0;
	}
	unsigned nDays = (unsigned) (nLocal / 86400);
	unsigned nYear = 1970;
	while (nDays >= (IsLeap (nYear) ? 366U : 365U))
	{
		nDays -= IsLeap (nYear) ? 366 : 365;
		nYear++;
	}
	unsigned nYearStart = (unsigned) (nLocal / 86400) - nDays;	// días hasta el 1 de enero

	// día del año (desde 0) del primer día de un mes y día de la semana (0 = domingo; 1/1/1970, jueves)
	auto MonthStart = [nYear] (unsigned nMonth) -> unsigned
	{
		unsigned nDay = 0;
		for (unsigned m = 0; m < nMonth; m++)
		{
			nDay += DaysOfMonth (m, nYear);
		}
		return nDay;
	};
	auto Weekday = [nYearStart] (unsigned nDay) -> unsigned { return (nYearStart + nDay + 4) % 7; };

	long long nStart, nEnd;		// en segundos UTC
	if (Rule == SummerRuleEU)
	{
		unsigned nMarch = MonthStart (3) - 1;		// último de marzo
		nMarch -= Weekday (nMarch);			// el último domingo
		unsigned nOctober = MonthStart (10) - 1;
		nOctober -= Weekday (nOctober);
		nStart = (nYearStart + nMarch) * 86400LL + 3600;
		nEnd = (nYearStart + nOctober) * 86400LL + 3600;
	}
	else
	{
		unsigned nMarch = MonthStart (2);
		nMarch += (7 - Weekday (nMarch)) % 7 + 7;	// el segundo domingo de marzo
		unsigned nNovember = MonthStart (10);
		nNovember += (7 - Weekday (nNovember)) % 7;	// el primer domingo de noviembre
		// a las 02:00 de allí: con la hora de invierno al empezar y la de verano al acabar
		nStart = (nYearStart + nMarch) * 86400LL + 7200 - nZoneMinutes * 60LL;
		nEnd = (nYearStart + nNovember) * 86400LL + 7200 - (nZoneMinutes + 60) * 60LL;
	}

	return (long long) nUTC >= nStart && (long long) nUTC < nEnd ? 60 : 0;
}
