//
// cmos.cpp - El reloj CMOS del Pentagon 1024 (ver cmos.h)
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "cmos.h"
#include <string.h>

// Registros
#define REG_SECONDS	0x00
#define REG_MINUTES	0x02
#define REG_HOURS	0x04
#define REG_WEEKDAY	0x06		// (en m_Regs, lo que va del contador a la fecha)
#define REG_DAY		0x07
#define REG_MONTH	0x08
#define REG_YEAR	0x09
#define REG_A		0x0A
#define REG_B		0x0B
#define REG_C		0x0C
#define REG_D		0x0D

#define B_SET		0x80		// la hora parada para cambiarla
#define B_UIE		0x10
#define B_DM		0x04		// 1 = binario, 0 = BCD
#define B_24H		0x02

#define C_IRQF		0x80
#define C_UF		0x10

#define D_VRT		0x80		// la pila está bien

CCMOS::CCMOS (void)
:	m_nAddress (0),
	m_nOffset (0),
	m_nHost (0),
	m_bShadow (FALSE),
	m_bShadowWritten (FALSE),
	m_nLastUpdate (0),
	m_bModified (FALSE)
{
	memset (m_Regs, 0, sizeof m_Regs);
	m_Regs[REG_A] = 0x26;			// 32768 Hz, 1024 Hz
	m_Regs[REG_B] = B_24H;
	m_Regs[0x11] = 0xAA;			// la Gluk: el reloj en uso (con 55, «NO CMOS»; la tecla 9)
}

u8 CCMOS::Encode (int nValue) const
{
	if (m_Regs[REG_B] & B_DM)
	{
		return (u8) nValue;
	}
	return (u8) (((nValue / 10) << 4) | (nValue % 10));
}

int CCMOS::Decode (u8 nValue) const
{
	if (m_Regs[REG_B] & B_DM)
	{
		return nValue;
	}
	return (nValue >> 4) * 10 + (nValue & 0x0F);
}

u8 CCMOS::ReadData (void)
{
	u8 nReg = m_nAddress;
	if (nReg > REG_D || nReg == REG_A || nReg == REG_B || (nReg < REG_WEEKDAY && (nReg & 1)))
	{
		if (nReg == REG_A)
		{
			return m_Regs[REG_A] & 0x7F;		// UIP a 0
		}
		return m_Regs[nReg];				// memoria, B y las alarmas
	}

	if (nReg == REG_C)
	{
		u8 nFlags = m_Regs[REG_C];
		s64 nNow = Now ();
		if (nNow != m_nLastUpdate && !(m_Regs[REG_B] & B_SET))
		{
			m_nLastUpdate = nNow;
			nFlags |= C_UF;
		}
		if ((nFlags & C_UF) && (m_Regs[REG_B] & B_UIE))
		{
			nFlags |= C_IRQF;
		}
		m_Regs[REG_C] = 0;				// leerlo lo borra
		return nFlags;
	}

	if (nReg == REG_D)
	{
		return D_VRT;
	}

	TDateTime Time;
	if (m_bShadow)
	{
		Time = m_Shadow;
	}
	else
	{
		Split (Now (), &Time);
	}

	switch (nReg)
	{
	case REG_SECONDS:	return Encode (Time.nSecond);
	case REG_MINUTES:	return Encode (Time.nMinute);
	case REG_WEEKDAY:	return Encode (m_bShadow ? Time.nWeekDay : WeekDay (Time.nWeekDay));
	case REG_DAY:		return Encode (Time.nDay);
	case REG_MONTH:		return Encode (Time.nMonth);
	case REG_YEAR:		return Encode (Time.nYear % 100);

	case REG_HOURS:
		if (m_Regs[REG_B] & B_24H)
		{
			return Encode (Time.nHour);
		}
		else
		{
			int nHour = Time.nHour % 12;
			return Encode (nHour == 0 ? 12 : nHour) | (Time.nHour >= 12 ? 0x80 : 0);
		}

	default:
		return 0xFF;
	}
}

void CCMOS::WriteData (u8 nValue)
{
	u8 nReg = m_nAddress;

	if (nReg == REG_C || nReg == REG_D)
	{
		return;						// de solo lectura
	}

	if (nReg == REG_B)
	{
		u8 nOld = m_Regs[REG_B];
		if (!(nOld & B_SET) && (nValue & B_SET) && !m_bShadow)
		{
			Split (Now (), &m_Shadow);		// la hora se para
			m_Shadow.nWeekDay = WeekDay (m_Shadow.nWeekDay);
			m_bShadow = TRUE;
			m_bShadowWritten = FALSE;
		}
		if ((nOld ^ nValue) & ~B_SET)
		{
			m_bModified = TRUE;
		}
		m_Regs[REG_B] = nValue;
		if (!(nValue & B_SET) && m_bShadow)
		{
			Commit ();				// sigue desde la hora puesta
		}
		return;
	}

	if (nReg > REG_D || nReg == REG_A || (nReg < REG_WEEKDAY && (nReg & 1)))
	{
		if (m_Regs[nReg] != nValue)
		{
			m_Regs[nReg] = nValue;
			m_bModified = TRUE;
		}
		return;
	}

	// la hora o la fecha
	if (!m_bShadow)
	{
		Split (Now (), &m_Shadow);
		m_Shadow.nWeekDay = WeekDay (m_Shadow.nWeekDay);
		m_bShadow = TRUE;
	}
	m_bShadowWritten = TRUE;

	switch (nReg)
	{
	case REG_SECONDS:	m_Shadow.nSecond = Decode (nValue) % 60;	break;
	case REG_MINUTES:	m_Shadow.nMinute = Decode (nValue) % 60;	break;
	case REG_WEEKDAY:	m_Shadow.nWeekDay = Decode (nValue);		break;
	case REG_DAY:		m_Shadow.nDay = Decode (nValue);		break;
	case REG_MONTH:		m_Shadow.nMonth = Decode (nValue);		break;

	case REG_YEAR:
		{
			int nYear = Decode (nValue) % 100;
			m_Shadow.nYear = nYear < 70 ? 2000 + nYear : 1900 + nYear;
		}
		break;

	case REG_HOURS:
		if (m_Regs[REG_B] & B_24H)
		{
			m_Shadow.nHour = Decode (nValue) % 24;
		}
		else
		{
			m_Shadow.nHour = Decode (nValue & 0x7F) % 12 + (nValue & 0x80 ? 12 : 0);
		}
		break;
	}

	if (!(m_Regs[REG_B] & B_SET))
	{
		Commit ();
	}
}

// Fin de poner la hora: la diferencia con la de la Pi
void CCMOS::Commit (void)
{
	if (m_bShadowWritten)
	{
		if (m_Shadow.nMonth < 1 || m_Shadow.nMonth > 12)
		{
			m_Shadow.nMonth = 1;
		}
		if (m_Shadow.nDay < 1 || m_Shadow.nDay > 31)
		{
			m_Shadow.nDay = 1;
		}
		s64 nTime = Join (m_Shadow);
		m_nOffset = nTime - (s64) m_nHost;

		// el día de la semana es un contador aparte: sigue con el que tenía
		// o con el que se ha escrito, sea cual sea la fecha
		TDateTime Time;
		Split (nTime, &Time);
		m_Regs[REG_WEEKDAY] = (u8) (((m_Shadow.nWeekDay - Time.nWeekDay) % 7 + 7) % 7);
		m_bModified = TRUE;
	}
	m_bShadow = FALSE;
	m_bShadowWritten = FALSE;
}

void CCMOS::GetDateTime (TDateTime *pTime) const
{
	Split (Now (), pTime);
	pTime->nWeekDay = WeekDay (pTime->nWeekDay);
}

int CCMOS::WeekDay (int nISO) const
{
	return (nISO - 1 + m_Regs[REG_WEEKDAY] % 7) % 7 + 1;
}

// Días desde el 1-1-1970 y la fecha (el algoritmo de Howard Hinnant)
void CCMOS::Split (s64 nSeconds, TDateTime *pTime)
{
	s64 nDays = nSeconds / 86400;
	s64 nRest = nSeconds % 86400;
	if (nRest < 0)
	{
		nRest += 86400;
		nDays--;
	}
	pTime->nHour = (int) (nRest / 3600);
	pTime->nMinute = (int) (nRest / 60 % 60);
	pTime->nSecond = (int) (nRest % 60);
	pTime->nWeekDay = (int) (((nDays + 3) % 7 + 7) % 7) + 1;	// 1 = lunes; el 1-1-1970, jueves

	s64 z = nDays + 719468;
	s64 era = (z >= 0 ? z : z - 146096) / 146097;
	unsigned doe = (unsigned) (z - era * 146097);
	unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
	unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
	unsigned mp = (5 * doy + 2) / 153;
	pTime->nDay = (int) (doy - (153 * mp + 2) / 5 + 1);
	pTime->nMonth = (int) (mp < 10 ? mp + 3 : mp - 9);
	pTime->nYear = (int) (yoe + era * 400 + (pTime->nMonth <= 2));
}

s64 CCMOS::Join (const TDateTime &Time)
{
	s64 y = Time.nYear - (Time.nMonth <= 2);
	s64 era = (y >= 0 ? y : y - 399) / 400;
	unsigned yoe = (unsigned) (y - era * 400);
	unsigned m = (unsigned) Time.nMonth;
	unsigned doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + Time.nDay - 1;
	unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
	s64 nDays = era * 146097 + (s64) doe - 719468;

	return nDays * 86400 + Time.nHour * 3600 + Time.nMinute * 60 + Time.nSecond;
}

void CCMOS::GetState (u8 *pBuffer) const
{
	memcpy (pBuffer, m_Regs, CMOS_SIZE);
	pBuffer[REG_C] = 0;
	u64 nOffset = (u64) m_nOffset;
	for (unsigned i = 0; i < 8; i++)
	{
		pBuffer[CMOS_SIZE + i] = (u8) (nOffset >> (i * 8));
	}
}

boolean CCMOS::SetState (const u8 *pBuffer, unsigned nSize)
{
	if (nSize != CMOS_STATE_SIZE)
	{
		return FALSE;
	}
	memcpy (m_Regs, pBuffer, CMOS_SIZE);
	m_Regs[REG_B] &= ~B_SET;
	u64 nOffset = 0;
	for (unsigned i = 0; i < 8; i++)
	{
		nOffset |= (u64) pBuffer[CMOS_SIZE + i] << (i * 8);
	}
	m_nOffset = (s64) nOffset;
	m_bShadow = FALSE;
	m_bModified = FALSE;
	return TRUE;
}
