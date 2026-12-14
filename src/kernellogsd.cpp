//
// kernellogsd.cpp - El registro en la tarjeta (logsd=)
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// Para depurar en la Pi de otro sin adaptador serie: una vez por segundo, lo
// que ha ido al registro (CLogger, lo mismo que sale por el puerto serie) pasa
// al anillo de la página web «Registro» (logring.h, siempre) y, con logsd=, se
// añade a SD:/registro.txt. Con logsd=2, además cada informe de los teclados
// USB (modificadores y teclas) y todo lo que llega del receptor Logitech.
// Hasta 4 MB por arranque; cada arranque empieza con una línea de cabecera.
//
#include "kernel.h"
#include "version.h"
#include "logring.h"
#include <fatfs/ff.h>
#include <stdio.h>
#include <string.h>

#define LOGSD_FILE		"SD:/registro.txt"
#define LOGSD_MAX		(4 * 1024 * 1024)

static const char FromLogSD[] = "logsd";

// Desde la interrupción del teclado: solo se apunta en el anillo
void CKernel::LogKeyReport (unsigned nIndex, u8 ucModifiers, const u8 *pKeys)
{
	unsigned nIn = m_nKeyLogIn;
	unsigned nNext = (nIn + 1) % KEYLOG_RING;
	if (nNext == m_nKeyLogOut)
	{
		m_nKeyLogLost++;
		return;
	}
	u8 *p = m_KeyLog[nIn];
	p[0] = (u8) nIndex;
	p[1] = ucModifiers;
	memcpy (p + 2, pKeys, 6);
	m_nKeyLogIn = nNext;
}

void CKernel::FlushLogSD (void)
{
	// las teclas, al registro (fuera de la interrupción)
	while (m_nKeyLogOut != m_nKeyLogIn)
	{
		const u8 *p = m_KeyLog[m_nKeyLogOut];
		m_Logger.Write (FromLogSD, LogNotice, "ukbd%u: mods %02X keys %02X %02X %02X %02X %02X %02X",
				p[0] + 1, p[1], p[2], p[3], p[4], p[5], p[6], p[7]);
		m_nKeyLogOut = (m_nKeyLogOut + 1) % KEYLOG_RING;
	}
	if (m_nKeyLogLost > 0)
	{
		m_Logger.Write (FromLogSD, LogNotice, "(%u key reports lost)", m_nKeyLogLost);
		m_nKeyLogLost = 0;
	}

	unsigned nNow = m_Timer.GetUptime ();
	if (nNow < m_nLogSDNext)
	{
		return;
	}
	m_nLogSDNext = nNow + 1;

	static char Buffer[LOGGER_BUFSIZE];
	int nLen = m_Logger.Read (Buffer, sizeof Buffer, TRUE);
	if (nLen <= 0)
	{
		return;
	}
	LogRing ()->Append (Buffer, nLen);		// (la página web «Registro»)
	if (m_nLogSD == 0 || m_nLogSDBytes >= LOGSD_MAX)
	{
		return;
	}

	FIL File;
	if (f_open (&File, LOGSD_FILE, FA_WRITE | FA_OPEN_APPEND) != FR_OK)
	{
		return;
	}
	UINT nWritten = 0;
	if (m_nLogSDBytes == 0)
	{
		char Head[120];
		int n = snprintf (Head, sizeof Head, "\r\n=== ZXMetalCircle %s, logsd=%u ===\r\n",
				  ZXCIRCLE_VERSION, m_nLogSD);
		f_write (&File, Head, n, &nWritten);
		m_nLogSDBytes += nWritten;
	}
	f_write (&File, Buffer, nLen, &nWritten);
	m_nLogSDBytes += nWritten;
	if (m_nLogSDBytes >= LOGSD_MAX)
	{
		static const char Full[] = "\r\n(registro.txt: 4 MB en este arranque, no se apunta más)\r\n";
		f_write (&File, Full, sizeof Full - 1, &nWritten);
	}
	f_close (&File);
}
