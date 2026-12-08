//
// cmos.h - El reloj CMOS del Pentagon 1024 (КР512ВИ1, el MC146818 soviético)
//
// El Pentagon 1024SL lleva un reloj con 64 bytes de memoria y pila: los
// registros 0x00-0x09 son la hora y la fecha, 0x0A-0x0D los de control y
// 0x0E-0x3F, memoria (la Gluk guarda ahí su configuración). Desde el
// Spectrum, como en Xpeccy y Unreal Speccy, con el bit 7 del EFF7 a 1:
//  - escribir en 0xDFF7: el registro;
//  - leer o escribir en 0xBFF7: su valor.
// (descodificados con (puerto & 0xF008) == 0xD000 y 0xB000).
//
// La hora es la de la Pi (la de internet, con la zona de la configuración)
// más la diferencia que haya puesto el programa al cambiarla, como en el
// chip de verdad cuando se pone en hora. El día de la semana es un contador
// aparte (de 1 a 7) que cuenta con los días; sin cambiarlo, el 1 es el lunes,
// como en la Gluk (el MC146818 de un PC lo usa con el 1 en domingo; aquí lo
// que diga el programa que lo ponga). Sin interrupciones (no llegan al
// Z80 en el Pentagon); el registro C da el aviso de fin de actualización
// (UF) una vez por segundo. El bit UIP del registro A siempre a 0.
//
// La memoria, los registros de control y la diferencia de hora son lo que
// guarda la pila: se graban en la tarjeta (ver CKernel::SaveCMOS).
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _zx_cmos_h
#define _zx_cmos_h

#include <circle/types.h>

#define CMOS_SIZE		64
#define CMOS_STATE_SIZE		(CMOS_SIZE + 8)		// los registros y la diferencia (s64)
#define CMOS_CHIPS		2	// el del Pentagon 1024 y el de la SMUC del Scorpion

class CCMOS
{
public:
	CCMOS (void);

	// la hora de la Pi: segundos desde 1970, hora local
	void SetHostTime (u64 nSeconds)		{ m_nHost = nSeconds; }
	u64 GetHostTime (void) const		{ return m_nHost; }

	void WriteAddress (u8 nValue)		{ m_nAddress = nValue & (CMOS_SIZE - 1); }
	void WriteData (u8 nValue);
	u8 ReadData (void);

	// lo que guarda la pila
	void GetState (u8 *pBuffer) const;
	boolean SetState (const u8 *pBuffer, unsigned nSize);
	boolean IsModified (void) const		{ return m_bModified; }
	void ClearModified (void)		{ m_bModified = FALSE; }

	// fecha y hora que da el chip ahora mismo (para las pruebas)
	struct TDateTime
	{
		int nYear;		// completo (1970...)
		int nMonth;		// 1-12
		int nDay;		// 1-31
		int nHour;		// 0-23
		int nMinute;
		int nSecond;
		int nWeekDay;		// 1-7 (el contador del chip)
	};
	void GetDateTime (TDateTime *pTime) const;

private:
	s64 Now (void) const			{ return (s64) m_nHost + m_nOffset; }
	u8 Encode (int nValue) const;
	int Decode (u8 nValue) const;
	void Commit (void);
	int WeekDay (int nISO) const;

	static void Split (s64 nSeconds, TDateTime *pTime);
	static s64 Join (const TDateTime &Time);

private:
	u8 m_nAddress;
	u8 m_Regs[CMOS_SIZE];		// (0x00-0x09 solo para las alarmas)
	s64 m_nOffset;			// la hora del chip menos la de la Pi
	u64 m_nHost;

	boolean m_bShadow;		// cambiando la hora (SET o escribiendo)
	boolean m_bShadowWritten;
	TDateTime m_Shadow;

	s64 m_nLastUpdate;		// para el UF del registro C
	boolean m_bModified;
};

#endif
