//
// tsfm.cpp - TurboSound FM (NedoPC): la parte FM de sus dos YM2203
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "tsfm.h"
#include "audiomixer.h"
#include <ymfm_opn.h>
#include <string.h>

// El YM2203 de ymfm, con su paso del FM a la vista (el SSG de ymfm no se usa)
class CYM2203FM : public ymfm::ym2203
{
public:
	CYM2203FM (ymfm::ymfm_interface &Interface) : ymfm::ym2203 (Interface) {}

	int ClockFM (void)
	{
		clock_fm ();
		return m_last_fm.data[0];
	}
	unsigned GetPrescale (void)	{ return m_fm.clock_prescale (); }
};

static ymfm::ymfm_interface Interface[2];	// (sin temporizadores ni BUSY)

// El nivel del FM frente al AY (un canal del AY da hasta unos 3500)
#define FM_SHIFT	1

CTurboSoundFM::CTurboSoundFM (void)
:	m_bBlocked (TRUE),
	m_nClockFreq (3500000)
{
	for (unsigned i = 0; i < 2; i++)
	{
		m_pChip[i] = new CYM2203FM (Interface[i]);
	}
	Reset ();
}

CTurboSoundFM::~CTurboSoundFM (void)
{
	for (unsigned i = 0; i < 2; i++)
	{
		delete m_pChip[i];
	}
}

void CTurboSoundFM::Reset (void)
{
	for (unsigned i = 0; i < 2; i++)
	{
		m_pChip[i]->reset ();
		m_pChip[i]->write_address (0x2D);	// la preescala de siempre (6)
		memset (m_Regs[i], 0, sizeof m_Regs[i]);
		m_nAddress[i] = 0;
		m_bUsed[i] = FALSE;
		m_nPhase[i] = 0;
		m_nLast[i] = 0;
	}
	m_bBlocked = TRUE;
}

void CTurboSoundFM::WriteAddress (unsigned nChip, u8 nAddress)
{
	m_nAddress[nChip] = nAddress;
	m_pChip[nChip]->write_address (nAddress);
}

void CTurboSoundFM::WriteData (unsigned nChip, u8 nValue)
{
	u8 nAddress = m_nAddress[nChip];
	if (nAddress < 0x10)
	{
		return;				// (del SSG: va al AY)
	}
	m_Regs[nChip][nAddress] = nValue;
	m_pChip[nChip]->write_data (nValue);
	m_bUsed[nChip] = TRUE;
}

u8 CTurboSoundFM::ReadStatus (unsigned nChip)
{
	return m_pChip[nChip]->read_status ();
}

void CTurboSoundFM::SetRegisters (const u8 *pRegs0, const u8 *pRegs1)
{
	Reset ();
	const u8 *pRegs[2] = {pRegs0, pRegs1};
	for (unsigned i = 0; i < 2; i++)
	{
		for (unsigned nReg = 0x10; nReg < 0x100; nReg++)
		{
			// sin la 0x28 (pulsar y soltar las notas: empiezan sin sonar) ni
			// las de la preescala (que no guardan nada)
			if (nReg == 0x28 || (nReg >= 0x2D && nReg <= 0x2F) || pRegs[i][nReg] == 0)
			{
				continue;
			}
			WriteAddress (i, nReg);
			WriteData (i, pRegs[i][nReg]);
		}
	}
}

int CTurboSoundFM::Sample (void)
{
	if (m_bBlocked)
	{
		return 0;
	}

	int nSum = 0;
	for (unsigned i = 0; i < 2; i++)
	{
		if (!m_bUsed[i])
		{
			continue;
		}
		// muestras del FM a reloj / (preescala × 12) por segundo
		unsigned nDiv = m_pChip[i]->GetPrescale () * 12;
		m_nPhase[i] += m_nClockFreq;
		while (m_nPhase[i] >= AUDIO_SAMPLE_RATE * nDiv)
		{
			m_nPhase[i] -= AUDIO_SAMPLE_RATE * nDiv;
			m_nLast[i] = m_pChip[i]->ClockFM ();
		}
		nSum += m_nLast[i];
	}

	return nSum >> FM_SHIFT;
}
