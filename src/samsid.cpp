//
// samsid.cpp - El SID del SAM Coupé (ver samsid.h)
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "samsid.h"
#include "sid.h"

#define CYCLE_TSTATES	6
#define STEP_CYCLES	5		// cada cuántos se mira la salida

CSAMSID::CSAMSID (void)
:	m_pSID (new SID),
	m_b8580 (FALSE),
	m_bInUse (FALSE),
	m_nNow (0),
	m_nArea (0),
	m_nCycles (0)
{
}

CSAMSID::~CSAMSID (void)
{
	delete m_pSID;
}

void CSAMSID::SetModel8580 (boolean bOn)
{
	m_b8580 = bOn;
	m_pSID->set_chip_model (bOn ? MOS8580 : MOS6581);
}

void CSAMSID::Reset (void)
{
	m_pSID->reset ();
	m_bInUse = FALSE;
	m_nArea = m_nCycles = 0;
}

void CSAMSID::RunTo (int nTstates)
{
	int nCycles = (nTstates - m_nNow) / CYCLE_TSTATES;
	if (nCycles <= 0)
	{
		return;
	}
	m_nNow += nCycles * CYCLE_TSTATES;
	while (nCycles > 0)
	{
		int n = nCycles < STEP_CYCLES ? nCycles : STEP_CYCLES;
		m_pSID->clock (n);
		m_nArea += m_pSID->output () * n;
		m_nCycles += n;
		nCycles -= n;
	}
}

void CSAMSID::Write (unsigned nRegister, u8 nValue, int nTstates)
{
	if (!m_bInUse)
	{
		m_bInUse = TRUE;
		m_nNow = nTstates;
	}
	RunTo (nTstates);
	m_pSID->write (nRegister & 0x1F, nValue);
}

void CSAMSID::Sample (int nTstates, int *pLeft, int *pRight)
{
	if (!m_bInUse)
	{
		*pLeft = *pRight = 0;
		return;
	}
	RunTo (nTstates);
	*pLeft = *pRight = m_nCycles > 0 ? m_nArea / m_nCycles : m_pSID->output ();
	m_nArea = m_nCycles = 0;
}

////////////////////////////////////////////////////////////////////////////////
// Los snapshots (.ssn, el bloque SID): sus registros y por dónde van sus
// contadores

void CSAMSID::SaveState (u8 *pBuffer) const
{
	SID::State S = m_pSID->read_state ();
	u8 *p = pBuffer;
	auto Put = [&] (u32 n) { for (unsigned i = 0; i < 4; i++) *p++ = (u8) (n >> 8 * i); };
	for (unsigned i = 0; i < 32; i++)
	{
		*p++ = i < 25 ? (u8) S.sid_register[i] : 0;
	}
	Put (S.bus_value);
	Put (S.bus_value_ttl);
	for (unsigned i = 0; i < 3; i++)
	{
		Put (S.accumulator[i]);
		Put (S.shift_register[i]);
		Put (S.rate_counter[i]);
		Put (S.rate_counter_period[i]);
		Put (S.exponential_counter[i]);
		Put (S.exponential_counter_period[i]);
		Put (S.envelope_counter[i]);
		Put (S.envelope_state[i]);
		Put (S.hold_zero[i]);
	}
}

void CSAMSID::LoadState (const u8 *pBuffer, int nTstates)
{
	Reset ();
	SID::State S;
	const u8 *p = pBuffer;
	auto Get = [&] (u32 nMax)
	{
		u32 n = p[0] | p[1] << 8 | p[2] << 16 | (u32) p[3] << 24;
		p += 4;
		return n < nMax ? n : nMax;
	};
	for (unsigned i = 0; i < 32; i++)
	{
		S.sid_register[i] = (char) *p++;
	}
	S.bus_value = Get (0xFF);
	S.bus_value_ttl = Get (0x2000);
	for (unsigned i = 0; i < 3; i++)
	{
		S.accumulator[i] = Get (0xFFFFFF);
		S.shift_register[i] = Get (0x7FFFFF);
		S.rate_counter[i] = Get (0x7FFF);
		S.rate_counter_period[i] = Get (0x7FFF);
		S.exponential_counter[i] = Get (0xFF);
		S.exponential_counter_period[i] = Get (0xFF);
		S.envelope_counter[i] = Get (0xFF);
		S.envelope_state[i] = (EnvelopeGenerator::State) Get (EnvelopeGenerator::RELEASE);
		S.hold_zero[i] = Get (1) != 0;
	}
	m_pSID->write_state (S);
	m_nNow = nTstates;
	m_bInUse = TRUE;
}
