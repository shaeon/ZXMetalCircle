//
// midiout.cpp
//
// MIDI Out del 128K: ver midiout.h
//
#include "midiout.h"
#include <string.h>

CMIDIOut::CMIDIOut (void)
:	m_nPeriod256 (3546900ULL * 256 / MIDI_BAUD)
{
	Reset ();
}

void CMIDIOut::SetClock (unsigned nClockHz)
{
	m_nPeriod256 = (u64) nClockHz * 256 / MIDI_BAUD;
}

void CMIDIOut::Reset (void)
{
	m_bLevel = TRUE;
	m_State = StateIdle;
	m_nBit = 0;
	m_nByte = 0;
	m_nErrors = 0;
	m_nIn = m_nOut = 0;
}

void CMIDIOut::SetLine (u64 nTstate, boolean bLevel)
{
	Process (nTstate * 256);		// lo de antes, con la línea como estaba
	if (bLevel == m_bLevel)
	{
		return;
	}
	m_bLevel = bLevel;

	if (!bLevel && m_State == StateIdle)
	{
		m_State = StateReceiving;	// el bit de arranque
		m_nStart256 = nTstate * 256;
		m_nBit = 0;
		m_nByte = 0;
	}
	else if (bLevel && m_State == StateWaitHigh)
	{
		m_State = StateIdle;
	}
}

void CMIDIOut::Flush (u64 nTstate)
{
	Process (nTstate * 256);
}

// Cada bit se mira en su mitad: el de datos i en 1,5 + i bits tras la bajada
// del de arranque, el de parada en 9,5
void CMIDIOut::Process (u64 nTime256)
{
	while (m_State == StateReceiving)
	{
		u64 nSample = m_nStart256 + m_nPeriod256 * (2 * m_nBit + 3) / 2;
		if (nSample >= nTime256)
		{
			return;
		}

		if (m_nBit < 8)
		{
			if (m_bLevel)
			{
				m_nByte |= 1 << m_nBit;
			}
			m_nBit++;
		}
		else if (m_bLevel)
		{
			Put (m_nByte);
			m_State = StateIdle;
		}
		else
		{
			m_nErrors++;			// sin bit de parada: se tira
			m_State = StateWaitHigh;
		}
	}
}

void CMIDIOut::Put (u8 nByte)
{
	if (m_nIn - m_nOut < MIDI_OUT_BUFFER)
	{
		m_Buffer[m_nIn++ & (MIDI_OUT_BUFFER - 1)] = nByte;
	}
}

unsigned CMIDIOut::Read (u8 *pBuffer, unsigned nMax)
{
	unsigned n = 0;
	while (n < nMax && m_nOut != m_nIn)
	{
		pBuffer[n++] = m_Buffer[m_nOut++ & (MIDI_OUT_BUFFER - 1)];
	}
	return n;
}

// Los bytes de datos de cada estado
static unsigned DataBytes (u8 nStatus)
{
	switch (nStatus & 0xF0)
	{
	case 0xC0: case 0xD0:	return 1;
	case 0xF0:
		return nStatus == 0xF2 ? 2 : nStatus == 0xF1 || nStatus == 0xF3 ? 1 : 0;
	default:		return 2;
	}
}

unsigned CMIDIMessages::Feed (u8 nByte, u8 *pMessage)
{
	if (nByte >= 0xF8)			// tiempo real: solo, en cualquier momento
	{
		pMessage[0] = nByte;
		return 1;
	}

	if (m_bSysEx)
	{
		if (nByte == 0xF7 || nByte < 0x80)
		{
			if (m_nLength < MIDI_SYSEX_MAX)
			{
				m_Message[m_nLength++] = nByte;
			}
			if (nByte != 0xF7)
			{
				return 0;
			}
			m_bSysEx = FALSE;
			if (m_Message[m_nLength - 1] != 0xF7)
			{
				m_nLength = 0;		// demasiado largo: se tira
				return 0;
			}
			unsigned n = m_nLength;
			memcpy (pMessage, m_Message, n);
			m_nLength = 0;
			return n;
		}
		m_bSysEx = FALSE;		// otro estado corta el SysEx (se tira)
		m_nLength = 0;
	}

	if (nByte >= 0x80)			// un estado
	{
		if (nByte == 0xF0)
		{
			m_bSysEx = TRUE;
			m_Message[0] = nByte;
			m_nLength = 1;
			m_nStatus = 0;
			return 0;
		}
		if (nByte == 0xF7)
		{
			return 0;
		}
		m_Message[0] = nByte;
		m_nLength = 1;
		m_nNeed = DataBytes (nByte);
		m_nStatus = nByte < 0xF0 ? nByte : 0;	// los de sistema anulan el running status
	}
	else					// un dato
	{
		if (m_nNeed == 0)
		{
			if (m_nStatus == 0)
			{
				return 0;		// sin estado: se tira
			}
			m_Message[0] = m_nStatus;	// running status
			m_nLength = 1;
			m_nNeed = DataBytes (m_nStatus);
		}
		m_Message[m_nLength++] = nByte;
		m_nNeed--;
	}

	if (m_nNeed > 0)
	{
		return 0;
	}
	unsigned n = m_nLength;
	memcpy (pMessage, m_Message, n);
	m_nLength = 0;
	return n;
}
