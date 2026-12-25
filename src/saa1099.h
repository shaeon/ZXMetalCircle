//
// saa1099.h - El chip de sonido Philips SAA1099 (el del SAM Coupé)
//
// Seis canales de tono con su volumen a cada lado, dos generadores de ruido y
// dos envolventes. Va a 8 MHz y todo en él cambia en múltiplos exactos de ese
// reloj: medio periodo de un tono son (511 - tono) x 256 / 2^octava ciclos, y
// el ruido va cada 256, 512 o 1024. Así que no se emula ciclo a ciclo: se va
// de un cambio al siguiente, y cada muestra es la media exacta de lo que ha
// sonado en ella (sin los silbidos de tomar un valor suelto).
//
// Lo que se sabe de cómo se comporta (el orden de octava y tono, las
// envolventes que esperan a su punto, el ruido, la mezcla) es de SAASound, de
// Dave Hooper y Simon Owen, que lo midieron en chips de verdad.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _zx_saa1099_h
#define _zx_saa1099_h

#include <circle/types.h>

#define SAA_CLOCK		8000000

class CSAA1099
{
public:
	// nCPUClock y el reloj del SAA van a la par: 3 t-states son 4 ciclos
	CSAA1099 (void);

	void Reset (void);			// (también el tiempo: al principio de un cuadro)

	// nTstates: del cuadro, a 6 MHz
	void WriteAddress (u8 nValue, int nTstates);
	void WriteData (u8 nValue, int nTstates);

	// La media desde la muestra anterior (de 0 a unos 31700 por lado)
	void Sample (int nTstates, int *pLeft, int *pRight);
	void EndFrame (int nFrameTstates)	{ m_nNow -= Clocks (nFrameTstates); Shift (Clocks (nFrameTstates)); }

	// El estado, para los snapshots (docs/14_sam_snapshot.md): siempre
	// STATE_SIZE bytes
	enum { STATE_SIZE = 88 };
	void SaveState (u8 *pState) const;
	void LoadState (const u8 *pState);

private:
	struct TTone
	{
		int nNext;		// cuándo cambia
		int nHalf;		// medio periodo
		u8 nLevel;
		u8 nOffset, nOctave;	// los de ahora
		u8 nNewOffset, nNewOctave;
		boolean bNew;		// hay otros esperando al cambio
		boolean bOctaveOnly;	// de ellos, ahora solo la octava
	};
	struct TNoise
	{
		int nNext;
		u32 nShift;		// registro de 18 bits; suena el bit 0
		u8 nSource;		// 0-2: 31,25, 15,6 o 7,8 kHz; 3: el tono 0 o 3
	};
	struct TEnvelope
	{
		boolean bOn;
		boolean bExternal;	// la mueve elegir su registro, no el tono 1 o 4
		boolean bInvertRight;
		boolean bLowRes;	// de 3 bits
		u8 nShape;
		u8 nPhase, nPos;
		boolean bEnded;		// en un punto en el que hace caso al momento
		boolean bNew;		// hay otra esperando
		u8 nNew;
		u8 nLeft, nRight;
	};

	static int Clocks (int nTstates)	{ return nTstates * 4 / 3; }
	void Shift (int nClocks);
	void RunTo (int nClock);
	void UpdateOutput (void);
	void ToneEdge (unsigned nTone);
	void SetHalf (TTone &rTone)		{ rTone.nHalf = (511 - rTone.nOffset) * (256 >> rTone.nOctave); }
	void SetOffset (unsigned nTone, u8 nValue);
	void SetOctave (unsigned nTone, u8 nValue);
	void SetSource (unsigned nNoise, u8 nSource);
	void NoiseStep (unsigned nNoise);
	void EnvelopeWrite (TEnvelope &rEnv, u8 nValue);
	void EnvelopeStart (TEnvelope &rEnv, u8 nValue);
	void EnvelopeTick (TEnvelope &rEnv);
	void EnvelopeLevels (TEnvelope &rEnv);
	void SetSync (boolean bSync);

private:
	TTone m_Tone[6];
	TNoise m_Noise[2];
	TEnvelope m_Env[2];
	u8 m_nAddress;
	u8 m_nVolume[6];		// izquierda, abajo; derecha, arriba
	u8 m_nToneOn, m_nNoiseOn;	// un bit por canal
	boolean m_bEnabled;
	boolean m_bSync;		// parado y en su sitio

	int m_nNow;			// ciclos del cuadro
	int m_nSampleStart;
	int m_nOutLeft, m_nOutRight;	// lo que suena ahora (0-2880)
	boolean m_bChanged;
	int m_nAreaLeft, m_nAreaRight;	// lo acumulado en esta muestra
};

#endif
