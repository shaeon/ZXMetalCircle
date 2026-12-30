//
// saa1099.cpp - El chip de sonido Philips SAA1099 (el del SAM Coupé)
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "saa1099.h"
#include <circle/util.h>

#define SCALE		11		// seis canales al máximo (2880): casi 32767

CSAA1099::CSAA1099 (void)
{
	Reset ();
}

void CSAA1099::Reset (void)
{
	m_nNow = m_nSampleStart = 0;
	memset (m_Env, 0, sizeof m_Env);
	m_Env[0].bEnded = m_Env[1].bEnded = TRUE;
	for (unsigned i = 0; i < 6; i++)
	{
		TTone &T = m_Tone[i];
		memset (&T, 0, sizeof T);
		T.nLevel = 1;
		SetHalf (T);
		T.nNext = T.nHalf;
		m_nVolume[i] = 0;
	}
	for (unsigned i = 0; i < 2; i++)
	{
		m_Noise[i].nShift = 0xFFFFFFFF;	// (como SAASound)
		m_Noise[i].nSource = 0;
		m_Noise[i].nNext = 256;
	}
	m_nAddress = 0;
	m_nToneOn = m_nNoiseOn = 0;
	m_bEnabled = FALSE;
	m_bSync = FALSE;
	m_nOutLeft = m_nOutRight = 0;
	m_bChanged = FALSE;
	m_nAreaLeft = m_nAreaRight = 0;
}

void CSAA1099::Shift (int nClocks)
{
	m_nSampleStart -= nClocks;
	for (unsigned i = 0; i < 6; i++)
	{
		m_Tone[i].nNext -= nClocks;
	}
	for (unsigned i = 0; i < 2; i++)
	{
		if (m_Noise[i].nSource != 3)	// (con 3, lo que le faltaba)
		{
			m_Noise[i].nNext -= nClocks;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////
// El tiempo

void CSAA1099::RunTo (int nClock)
{
	while (m_nNow < nClock)
	{
		if (m_bChanged)
		{
			UpdateOutput ();
		}
		int nNext = nClock;
		if (!m_bSync)
		{
			for (unsigned i = 0; i < 6; i++)
			{
				if (m_Tone[i].nNext < nNext)
				{
					nNext = m_Tone[i].nNext;
				}
			}
			for (unsigned i = 0; i < 2; i++)
			{
				if (m_Noise[i].nSource != 3 && m_Noise[i].nNext < nNext)
				{
					nNext = m_Noise[i].nNext;
				}
			}
		}
		m_nAreaLeft += m_nOutLeft * (nNext - m_nNow);
		m_nAreaRight += m_nOutRight * (nNext - m_nNow);
		m_nNow = nNext;
		if (m_bSync)
		{
			break;
		}
		for (unsigned i = 0; i < 2; i++)
		{
			if (m_Noise[i].nSource != 3 && m_Noise[i].nNext == nNext)
			{
				m_Noise[i].nNext += 256 << m_Noise[i].nSource;
				NoiseStep (i);
			}
		}
		for (unsigned i = 0; i < 6; i++)
		{
			if (m_Tone[i].nNext == nNext)
			{
				ToneEdge (i);
			}
		}
	}
}

void CSAA1099::Sample (int nTstates, int *pLeft, int *pRight)
{
	RunTo (Clocks (nTstates));
	int nClocks = m_nNow - m_nSampleStart;
	if (nClocks > 0)
	{
		*pLeft = m_nAreaLeft * SCALE / nClocks;
		*pRight = m_nAreaRight * SCALE / nClocks;
	}
	else
	{
		*pLeft = m_nOutLeft * SCALE;
		*pRight = m_nOutRight * SCALE;
	}
	m_nSampleStart = m_nNow;
	m_nAreaLeft = m_nAreaRight = 0;
}

////////////////////////////////////////////////////////////////////////////////
// La mezcla. El tono solo o el ruido solo suenan a todo su volumen; los dos
// juntos, a la mitad cuando coinciden. Con envolvente (canales 2 y 5), su
// volumen y el del canal se multiplican como lo hace el chip, con pulsos: se
// pierde el bit bajo del volumen, y la señal va al revés

void CSAA1099::UpdateOutput (void)
{
	m_bChanged = FALSE;
	m_nOutLeft = m_nOutRight = 0;
	if (!m_bEnabled || m_bSync)
	{
		return;
	}
	for (unsigned i = 0; i < 6; i++)
	{
		unsigned nTone = m_Tone[i].nLevel;
		unsigned nNoise = m_Noise[i / 3].nShift & 1;
		unsigned nLevel = 0;		// 0-2
		if (m_nToneOn & (1 << i))
		{
			nLevel = m_nNoiseOn & (1 << i) ? nTone * (2 - nNoise) : nTone * 2;
		}
		else if (m_nNoiseOn & (1 << i))
		{
			nLevel = nNoise * 2;
		}
		unsigned nLeft = m_nVolume[i] & 15, nRight = m_nVolume[i] >> 4;
		const TEnvelope &E = m_Env[i / 3];
		if (i % 3 == 2 && E.bOn)
		{
			m_nOutLeft += (((nLeft >> 1) * E.nLeft + 1) >> 1) * 4 * (2 - nLevel);
			m_nOutRight += (((nRight >> 1) * E.nRight + 1) >> 1) * 4 * (2 - nLevel);
		}
		else
		{
			m_nOutLeft += nLeft * nLevel * 16;
			m_nOutRight += nRight * nLevel * 16;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////
// Los tonos. Lo que se escribe espera al siguiente cambio; si se mandan la
// octava y después el tono, en ese cambio solo entra la octava, y el tono, en
// el de después

void CSAA1099::ToneEdge (unsigned nTone)
{
	TTone &T = m_Tone[nTone];
	T.nLevel ^= 1;
	m_bChanged = TRUE;
	if (nTone == 1 || nTone == 4)
	{
		TEnvelope &E = m_Env[nTone / 3];
		if (E.bOn && !E.bExternal)
		{
			EnvelopeTick (E);
		}
	}
	else if ((nTone == 0 || nTone == 3) && m_Noise[nTone / 3].nSource == 3)
	{
		NoiseStep (nTone / 3);
	}

	if (T.bNew)
	{
		T.nOctave = T.nNewOctave;
		if (!T.bOctaveOnly)
		{
			T.nOffset = T.nNewOffset;
			T.bNew = FALSE;
		}
		T.bOctaveOnly = FALSE;
		SetHalf (T);
	}
	T.nNext += T.nHalf;
}

void CSAA1099::SetOffset (unsigned nTone, u8 nValue)
{
	TTone &T = m_Tone[nTone];
	T.nNewOffset = nValue;
	if (m_bSync)
	{
		T.nOffset = nValue;
		T.nOctave = T.nNewOctave;
		T.bNew = T.bOctaveOnly = FALSE;
		SetHalf (T);
		return;
	}
	T.bNew = TRUE;
	if (T.nNewOctave == T.nOctave)
	{
		T.bOctaveOnly = TRUE;
	}
}

void CSAA1099::SetOctave (unsigned nTone, u8 nValue)
{
	TTone &T = m_Tone[nTone];
	T.nNewOctave = nValue & 7;
	T.bOctaveOnly = FALSE;
	if (m_bSync)
	{
		T.nOctave = T.nNewOctave;
		T.nOffset = T.nNewOffset;
		T.bNew = FALSE;
		SetHalf (T);
		return;
	}
	T.bNew = TRUE;
}

////////////////////////////////////////////////////////////////////////////////
// El ruido: x^18 + x^11 + x

void CSAA1099::NoiseStep (unsigned nNoise)
{
	u32 &n = m_Noise[nNoise].nShift;
	n = n & 1 ? (n >> 1) ^ 0x20400 : n >> 1;
	m_bChanged = TRUE;
}

void CSAA1099::SetSource (unsigned nNoise, u8 nSource)
{
	TNoise &N = m_Noise[nNoise];
	if (nSource == N.nSource)
	{
		return;
	}
	// lo que le queda, en ciclos a 31,25 kHz (con 3 se queda parado)
	int nLeft = N.nSource == 3 ? N.nNext : (N.nNext - m_nNow) >> N.nSource;
	N.nSource = nSource;
	N.nNext = nSource == 3 ? nLeft : m_nNow + ((nLeft > 0 ? nLeft : 1) << nSource);
}

////////////////////////////////////////////////////////////////////////////////
// Las envolventes: 0 cero, 1 al máximo, 2 y 3 bajar (una vez o siempre), 4 y 5
// subir y bajar, 6 y 7 subir

void CSAA1099::EnvelopeLevels (TEnvelope &rEnv)
{
	boolean bLoop = rEnv.nShape & 1;
	unsigned nLevel = 0;
	if (!rEnv.bEnded || bLoop)
	{
		boolean bDown = rEnv.nShape == 2 || rEnv.nShape == 3 || (rEnv.nShape < 6 && rEnv.nPhase != 0);
		nLevel =   rEnv.nShape == 0 ? 0
			 : rEnv.nShape == 1 ? 15
			 : bDown ? 15 - rEnv.nPos : rEnv.nPos;
	}
	unsigned nMax = 15;
	if (rEnv.bLowRes)
	{
		nLevel &= 14;
		nMax = 14;
	}
	rEnv.nLeft = nLevel;
	rEnv.nRight = rEnv.bInvertRight ? nMax - nLevel : nLevel;
	m_bChanged = TRUE;
}

void CSAA1099::EnvelopeStart (TEnvelope &rEnv, u8 nValue)
{
	rEnv.nPhase = rEnv.nPos = 0;
	rEnv.bInvertRight = nValue & 0x01;
	rEnv.nShape = (nValue >> 1) & 7;
	rEnv.bLowRes = (nValue & 0x10) != 0;
	rEnv.bExternal = (nValue & 0x20) != 0;
	rEnv.bOn = (nValue & 0x80) != 0;
	rEnv.bEnded = !rEnv.bOn;
	EnvelopeLevels (rEnv);
}

void CSAA1099::EnvelopeWrite (TEnvelope &rEnv, u8 nValue)
{
	boolean bOn = (nValue & 0x80) != 0;
	if (!bOn)
	{
		if (rEnv.bOn)
		{
			rEnv.bOn = FALSE;
			rEnv.bEnded = TRUE;
			m_bChanged = TRUE;
		}
		return;
	}
	rEnv.bOn = TRUE;
	m_bChanged = TRUE;

	// la resolución cambia al momento, a mitad de la onda
	boolean bLowRes = (nValue & 0x10) != 0;
	if (bLowRes && !rEnv.bLowRes)
	{
		rEnv.nPos &= 14;
	}
	else if (!bLowRes && rEnv.bLowRes)
	{
		rEnv.nPos |= 1;
	}
	rEnv.bLowRes = bLowRes;

	if (rEnv.bEnded)
	{
		EnvelopeStart (rEnv, nValue);
		rEnv.bNew = FALSE;
	}
	else					// lo demás espera a que acabe la onda
	{
		EnvelopeLevels (rEnv);
		rEnv.bNew = TRUE;
		rEnv.nNew = nValue;
	}
}

void CSAA1099::EnvelopeTick (TEnvelope &rEnv)
{
	if (rEnv.bEnded)
	{
		return;
	}
	boolean bPoint = FALSE;
	rEnv.nPos += rEnv.bLowRes ? 2 : 1;
	if (rEnv.nPos >= 16)
	{
		unsigned nPhases = rEnv.nShape == 4 || rEnv.nShape == 5 ? 2 : 1;
		if (++rEnv.nPhase < nPhases)
		{
			rEnv.nPos -= 16;
		}
		else
		{
			bPoint = TRUE;
			if (rEnv.nShape & 1)
			{
				rEnv.nPhase = 0;
				rEnv.nPos -= 16;
			}
			else
			{
				rEnv.bEnded = TRUE;
			}
		}
	}
	if (rEnv.bNew && bPoint)
	{
		rEnv.bNew = FALSE;
		EnvelopeStart (rEnv, rEnv.nNew);
	}
	else
	{
		EnvelopeLevels (rEnv);
	}
}

////////////////////////////////////////////////////////////////////////////////
// Los registros

void CSAA1099::SetSync (boolean bSync)
{
	if (bSync == m_bSync)
	{
		return;
	}
	m_bSync = bSync;
	m_bChanged = TRUE;
	for (unsigned i = 0; i < 6; i++)
	{
		TTone &T = m_Tone[i];
		if (bSync)
		{
			T.nLevel = 1;
			T.nOctave = T.nNewOctave;
			T.nOffset = T.nNewOffset;
			SetHalf (T);
		}
		else
		{
			T.nNext = m_nNow + T.nHalf;
		}
	}
	for (unsigned i = 0; i < 2; i++)
	{
		TNoise &N = m_Noise[i];
		N.nNext = N.nSource == 3 ? 256 : m_nNow + (256 << N.nSource);
	}
}

void CSAA1099::WriteAddress (u8 nValue, int nTstates)
{
	RunTo (Clocks (nTstates));
	m_nAddress = nValue & 31;
	if (m_nAddress == 24 || m_nAddress == 25)
	{
		TEnvelope &E = m_Env[m_nAddress - 24];
		if (E.bOn && E.bExternal)
		{
			EnvelopeTick (E);
		}
	}
}

void CSAA1099::WriteData (u8 nValue, int nTstates)
{
	RunTo (Clocks (nTstates));
	switch (m_nAddress)
	{
	case 0: case 1: case 2: case 3: case 4: case 5:
		m_nVolume[m_nAddress] = nValue;
		m_bChanged = TRUE;
		break;

	case 8: case 9: case 10: case 11: case 12: case 13:
		SetOffset (m_nAddress - 8, nValue);
		break;

	case 16: case 17: case 18:
		SetOctave ((m_nAddress - 16) * 2, nValue);
		SetOctave ((m_nAddress - 16) * 2 + 1, nValue >> 4);
		break;

	case 20:
		m_nToneOn = nValue & 0x3F;
		m_bChanged = TRUE;
		break;

	case 21:
		m_nNoiseOn = nValue & 0x3F;
		m_bChanged = TRUE;
		break;

	case 22:
		SetSource (0, nValue & 3);
		SetSource (1, (nValue >> 4) & 3);
		break;

	case 24: case 25:
		EnvelopeWrite (m_Env[m_nAddress - 24], nValue);
		break;

	case 28:
		SetSync ((nValue & 0x02) != 0);
		m_bEnabled = nValue & 0x01;
		m_bChanged = TRUE;
		break;

	default:
		break;
	}
}

////////////////////////////////////////////////////////////////////////////////
// El estado: lo que falta para cada cambio va contado desde ahora, y ahora,
// desde el principio del cuadro (en ciclos de 8 MHz)

void CSAA1099::SaveState (u8 *pState) const
{
	u8 *p = pState;
	auto Put32 = [&] (int n) { for (unsigned i = 0; i < 4; i++) *p++ = (u8) ((u32) n >> 8 * i); };
	Put32 (m_nNow);
	*p++ = m_nAddress;
	*p++ = (m_bEnabled ? 0x01 : 0) | (m_bSync ? 0x02 : 0);
	*p++ = m_nToneOn;
	*p++ = m_nNoiseOn;
	for (unsigned i = 0; i < 6; i++)
	{
		const TTone &T = m_Tone[i];
		*p++ = m_nVolume[i];
		*p++ = T.nOffset;
		*p++ = T.nNewOffset;
		*p++ = T.nOctave | T.nNewOctave << 4;
		*p++ = T.nLevel | (T.bNew ? 0x02 : 0) | (T.bOctaveOnly ? 0x04 : 0);
		Put32 (m_bSync ? T.nHalf : T.nNext - m_nNow);
	}
	for (unsigned i = 0; i < 2; i++)
	{
		const TNoise &N = m_Noise[i];
		*p++ = N.nSource;
		Put32 (N.nShift);
		Put32 (N.nSource == 3 ? N.nNext : N.nNext - m_nNow);
	}
	for (unsigned i = 0; i < 2; i++)
	{
		const TEnvelope &E = m_Env[i];
		*p++ =   (E.bInvertRight ? 0x01 : 0) | E.nShape << 1 | (E.bLowRes ? 0x10 : 0)
		       | (E.bExternal ? 0x20 : 0) | (E.bOn ? 0x80 : 0);
		*p++ = (E.bEnded ? 0x01 : 0) | (E.bNew ? 0x02 : 0) | E.nPhase << 2;
		*p++ = E.nPos;
		*p++ = E.nNew;
	}
	static_assert (4 + 4 + 6 * 9 + 2 * 9 + 2 * 4 == STATE_SIZE, "El tamaño del estado del SAA1099");
}

void CSAA1099::LoadState (const u8 *pState)
{
	const u8 *p = pState;
	auto Get32 = [&] (void) { u32 n = p[0] | p[1] << 8 | p[2] << 16 | (u32) p[3] << 24; p += 4; return (int) n; };
	auto Limit = [] (int n, int nMin, int nMax) { return n < nMin ? nMin : n > nMax ? nMax : n; };
	Reset ();
	m_nNow = m_nSampleStart = Limit (Get32 (), -SAA_CLOCK, SAA_CLOCK);
	m_nAddress = *p++ & 31;
	m_bEnabled = p[0] & 0x01;
	m_bSync = (*p++ & 0x02) != 0;
	m_nToneOn = *p++ & 0x3F;
	m_nNoiseOn = *p++ & 0x3F;
	for (unsigned i = 0; i < 6; i++)
	{
		TTone &T = m_Tone[i];
		m_nVolume[i] = *p++;
		T.nOffset = *p++;
		T.nNewOffset = *p++;
		T.nOctave = *p & 7;
		T.nNewOctave = (*p++ >> 4) & 7;
		T.nLevel = *p & 0x01;
		T.bNew = (*p & 0x02) != 0;
		T.bOctaveOnly = (*p++ & 0x04) != 0;
		SetHalf (T);
		T.nNext = m_nNow + Limit (Get32 (), 1, 511 * 256);
	}
	for (unsigned i = 0; i < 2; i++)
	{
		TNoise &N = m_Noise[i];
		N.nSource = *p++ & 3;
		N.nShift = (u32) Get32 ();
		int nNext = Limit (Get32 (), 1, 1024);
		N.nNext = N.nSource == 3 ? nNext : m_nNow + nNext;
	}
	for (unsigned i = 0; i < 2; i++)
	{
		TEnvelope &E = m_Env[i];
		E.bInvertRight = *p & 0x01;
		E.nShape = (*p >> 1) & 7;
		E.bLowRes = (*p & 0x10) != 0;
		E.bExternal = (*p & 0x20) != 0;
		E.bOn = (*p++ & 0x80) != 0;
		E.bEnded = *p & 0x01;
		E.bNew = (*p & 0x02) != 0;
		E.nPhase = (*p++ >> 2) & 1;
		E.nPos = *p++ & 15;
		E.nNew = *p++;
		EnvelopeLevels (E);
	}
	m_bChanged = TRUE;
}
