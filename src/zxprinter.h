//
// zxprinter.h - La impresora ZX Printer de Sinclair (fase Z5a, ver guia-zx81.md)
//
// Una impresora de chispa: el estilete recorre el papel metalizado de
// izquierda a derecha, 256 puntos por línea, y quema los que la CPU le dice.
// Se maneja con el puerto FB (la placa solo mira A2): al escribir, el bit 2
// para el motor (1) o lo pone en marcha (0), el bit 1 lo hace ir despacio y
// el bit 7 enciende el estilete; al leer, el bit 0 es la rueda que avisa de
// cada punto, el bit 6 a 0 dice que está y el bit 7, que el estilete está en
// el borde del papel (o encendido). La ROM del ZX81 (LPRINT, LLIST, COPY)
// espera la rueda y dice punto a punto si lo quema.
//
// El tiempo es el de Fuse (peripherals/printer.c, que viene de xz80 de Ian
// Collier): cada punto, 440 t-states a 3,5 MHz (la mitad despacio), 384 por
// línea con 256 en el papel; aquí, con el reloj de cada máquina.
//
// Lo impreso se queda en el «papel» (hasta ZXP_MAX_ROWS líneas de puntos)
// hasta que se arranca (F11): entonces se graba como PNG y, si se reconoce,
// como texto (como Fuse: cada 8 líneas se buscan los caracteres de la ROM).
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _zx_zxprinter_h
#define _zx_zxprinter_h

#include <circle/types.h>

#define ZXP_WIDTH		256		// puntos por línea
#define ZXP_ROW_BYTES		(ZXP_WIDTH / 8)
#define ZXP_MAX_ROWS		2048		// 256 líneas de texto (unos 2,6 m de papel)
#define ZXP_TEXT_MAX		(ZXP_MAX_ROWS / 8 * (32 * 3 + 1) + 1)	// (UTF-8)

class CZXPrinter
{
public:
	CZXPrinter (void);

	// El reloj de la máquina (para el tiempo de cada punto) y el dibujo de
	// sus 64 caracteres (8 bytes cada uno, como el de la ROM del ZX81 en
	// 0x1E00), para sacar el texto; 0: sin texto
	void SetClock (unsigned nClockFreq);
	void SetFont (const u8 *pFont)		{ m_pFont = pFont; }

	// nNow: el t-state de la máquina (sin vuelta: desde que se encendió)
	void Write (u8 nValue, u64 nNow);
	u8 Read (u64 nNow) const;
	void Stop (u64 nNow);			// (el reset: para el motor)

	// El papel: las líneas de puntos (32 bytes cada una, bit 7 a la
	// izquierda, 1 = quemado) y el texto reconocido
	unsigned GetRows (void) const		{ return m_nRows; }
	const u8 *GetRow (unsigned nRow) const	{ return m_Paper[nRow]; }
	const char *GetText (void) const	{ return m_Text; }
	boolean HasText (void) const;		// (algo más que espacios)
	// Casi lleno: hay que arrancarlo ya (lo que no cabe se pierde)
	boolean IsFull (void) const		{ return m_nRows >= ZXP_MAX_ROWS - 32; }
	// Arrancar el papel: se queda vacío (el motor sigue como esté)
	void Tear (void);

	// El papel como PNG en blanco y negro (sin comprimir); 0 si no cabe
	unsigned MakePNG (u8 *pBuffer, unsigned nBufferSize) const;

private:
	void OutputLine (void);
	void OutputText (void);
	int Position (u64 nNow, int *pPixel, int *pSpeed) const;

private:
	int m_nCyclesPerPixel;		// a la velocidad 1 (despacio); la 2, la mitad
	int m_nSpeed, m_nNewSpeed;	// 0 parado, 1 despacio, 2 deprisa
	u64 m_nStart;			// t-state del punto -64 de la línea actual
	int m_nPixel;			// el último punto que se ha dicho
	boolean m_bStylus;
	u8 m_Line[ZXP_WIDTH];
	unsigned m_nLineOfChar;		// líneas de puntos desde que arrancó (para el texto)

	const u8 *m_pFont;

	u8 m_Paper[ZXP_MAX_ROWS][ZXP_ROW_BYTES];
	unsigned m_nRows;
	char m_Text[ZXP_TEXT_MAX];
	unsigned m_nTextLen;
};

#endif
