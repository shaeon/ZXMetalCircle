//
// tsfm.h - TurboSound FM (NedoPC): la parte FM de sus dos YM2203
//
// La TurboSound FM lleva dos YM2203 en lugar de los dos AY de la
// TurboSound: cada uno es un AY (el SSG, que aquí siguen siendo los dos
// CAY8912 de siempre) más tres canales FM de cuatro operadores. Esta clase
// es solo la parte FM, con el núcleo ymfm de Aaron Giles (BSD-3,
// third_party/ymfm).
//
// Desde el Spectrum, los mismos puertos que la TurboSound (el documento de
// NedoPC: «11111<fm><stat><sel>» escrito en 0xFFFD):
//  - bit 0 (sel): el chip (como en la TurboSound: 1 el primero, 0 el
//    segundo);
//  - bit 1 (stat): 0 = leer 0xFFFD da el estado del FM; 1 = el registro del
//    SSG, como un AY;
//  - bit 2 (fm): 1 = la generación FM parada; 0 = en marcha.
//  - Al hacer reset: el primero, el registro del SSG y el FM parado (así un
//    programa que no la conoce la oye como un AY).
// El resto de valores en 0xFFFD es el registro: 0x00-0x0F del SSG (el AY) y
// 0x10-0xFF del FM, que se escribe por 0xBFFD.
//
// Sin temporizadores ni BUSY (el estado da 0 salvo lo que diga ymfm). Cada
// chip va a la frecuencia de la CPU (3,5 MHz en el Pentagon), y el FM sale a
// reloj / (preescala × 12) muestras por segundo (48,6 kHz con la preescala 6
// de siempre); aquí se pasa a 48 kHz cogiendo la última. Un chip que no ha
// recibido nada para el FM no se calcula.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _zx_tsfm_h
#define _zx_tsfm_h

#include <circle/types.h>

class CYM2203FM;

class CTurboSoundFM
{
public:
	CTurboSoundFM (void);
	~CTurboSoundFM (void);

	void Reset (void);
	void SetClock (unsigned nClockFreq)	{ m_nClockFreq = nClockFreq; }

	// nChip 0 o 1 (el de la TurboSound)
	void WriteAddress (unsigned nChip, u8 nAddress);	// 0x10-0xFF (y 0x2D-0x2F, la preescala)
	void WriteData (unsigned nChip, u8 nValue);		// al registro elegido (si es del FM)
	u8 ReadStatus (unsigned nChip);
	u8 GetAddress (unsigned nChip) const	{ return m_nAddress[nChip]; }

	void SetBlocked (boolean bBlocked)	{ m_bBlocked = bBlocked; }
	boolean IsBlocked (void) const		{ return m_bBlocked; }

	// Una muestra a 48 kHz: los dos FM sumados (mono)
	int Sample (void);

	// Para los snapshots: los registros del FM escritos (0x10-0xFF; los
	// demás, a 0) y volver a ponerlos
	const u8 *GetRegisters (unsigned nChip) const	{ return m_Regs[nChip]; }
	void SetRegisters (const u8 *pRegs0, const u8 *pRegs1);	// (las notas, sin tocar)

private:
	CYM2203FM *m_pChip[2];
	u8 m_Regs[2][256];
	u8 m_nAddress[2];
	boolean m_bUsed[2];		// ha recibido algo para el FM
	boolean m_bBlocked;
	unsigned m_nClockFreq;
	unsigned m_nPhase[2];
	int m_nLast[2];
};

#endif
