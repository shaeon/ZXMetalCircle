//
// logring.h - Lo último del registro, para la página web («Registro»)
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// El registro de Circle (CLogger) solo guarda 16 KB y se vacía al leerlo:
// una vez por segundo el kernel pasa lo nuevo aquí (y de aquí a la SD con
// logsd=). Es un anillo de LOGRING_SIZE bytes; cada byte tiene su posición
// desde el arranque (64 bits), así que la página pide «desde la posición N»
// y recibe solo lo nuevo, y si lo pedido ya se ha pisado, se dice.
//
// Sin nada de Circle: se prueba en el PC (test/host/logring_test.cpp).
//
#ifndef _logring_h
#define _logring_h

#include <stdint.h>

#define LOGRING_SIZE	(256 * 1024)

class CLogRing
{
public:
	CLogRing (void);

	void Append (const char *pData, unsigned nLength);

	// Lo que hay desde nFrom (como mucho nSize bytes, cortado en un final de
	// línea si cabe). *pNext: la posición para la próxima vez; *pLost: lo
	// pedido ya no estaba (se empieza por lo más antiguo). Devuelve los bytes
	unsigned Read (uint64_t nFrom, char *pBuffer, unsigned nSize, uint64_t *pNext, bool *pLost) const;

	uint64_t GetEnd (void) const		{ return m_nEnd; }	// lo escrito desde el arranque
	uint64_t GetStart (void) const;				// lo más antiguo que queda

private:
	char m_Data[LOGRING_SIZE];
	uint64_t m_nEnd;
};

// El del emulador (lo llena el kernel, lo lee la web)
CLogRing *LogRing (void);

#endif
