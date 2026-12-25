//
// wd1772.cpp - El controlador de disquetes WD1772, con su unidad
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "wd1772.h"
#include <circle/util.h>

#define NEVER			(~0ULL)

#define STATUS_BUSY		0x01
#define STATUS_DRQ		0x02		// (con el tipo I, el índice)
#define STATUS_LOST		0x04		// (con el tipo I, la pista 0)
#define STATUS_CRC		0x08
#define STATUS_NOTFOUND		0x10
#define STATUS_DELETED		0x20		// (con el tipo I, el motor ya va)
#define STATUS_PROTECTED	0x40
#define STATUS_MOTOR		0x80

#define COMMAND_NOSPINUP	0x08
#define COMMAND_DELAY		0x04		// (y con el tipo I, comprobar la pista)
#define COMMAND_UPDATE		0x10
#define COMMAND_MULTIPLE	0x10

#define SPINUP_TURNS		6
#define SEARCH_TURNS		5
#define MOTOR_OFF_TURNS		10		// (nueve enteras)
#define SETTLE_MS		15
#define INDEX_MS		4		// lo que dura el agujero
#define COMMAND_US		18		// lo que tarda en hacerse cargo de una orden

// grabar un sector: los bytes desde el CRC de su cabecera
#define WRITE_DRQ		2		// pide el primer dato
#define WRITE_CHECK		11		// tiene que haber llegado
#define WRITE_START		22		// empieza a grabar: 12 ceros,
#define WRITE_MARKS		(WRITE_START + 12)	// tres marcas,
#define WRITE_TYPE		(WRITE_MARKS + 3)	// el tipo
#define WRITE_DATA		(WRITE_TYPE + 1)	// y los datos

CWD1772::CWD1772 (unsigned nClock)
:	m_nClock (nClock),
	m_nRevolution (nClock / 5),
	m_pDisk (0),
	m_nCyl (0),
	m_nSide (0),
	m_nNow (0),
	m_nLastUse (0)
{
	Reset ();
}

void CWD1772::Reset (void)
{
	m_nCommand = 0;
	m_nTrack = 0xFF;
	m_nSector = 1;
	m_nData = 0;
	m_bBusy = FALSE;
	m_bDRQ = FALSE;
	m_bTypeI = TRUE;
	m_nErrors = 0;
	m_State = StateIdle;
	m_nNext = NEVER;
	m_bMotor = FALSE;
	m_nMotorOn = 0;
	m_nMotorOff = NEVER;
	m_nCount = 0;
	m_nTurns = 0;
	m_bStepIn = FALSE;
	m_nPos = 0;
	m_nMarks = 0;
	m_nSize = 512;
	m_nCRC = 0;
	m_nOut = 0;
	m_bOutCRC = FALSE;
	memset (m_ID, 0, sizeof m_ID);
}

void CWD1772::SetDisk (CRawFloppy *pDisk, u64 nTstates)
{
	Sync (nTstates);
	m_pDisk = pDisk;
	if (!m_bBusy)
	{
		if (m_bMotor)
		{
			m_nMotorOff = pDisk != 0 ? (m_nNow / m_nRevolution + MOTOR_OFF_TURNS) * m_nRevolution : NEVER;
		}
		return;
	}
	// con una orden a medias: lo que espera al disco se para o sigue
	switch (m_State)
	{
	case StateSpinUp:
	case StateWaitIndex:
		m_nNext = pDisk != 0 ? NextIndex (m_nNow) : NEVER;
		break;

	case StateStart:
	case StateStep:
	case StateSettle:
		break;

	case StateWriteSector:
	case StateWriteTrack:
	case StateWriteTrackWait:
		End ();				// (a medio grabar no se sigue en otro disco)
		break;

	default:
		ScheduleByte ();
		break;
	}
}

void CWD1772::SetSide (unsigned nSide, u64 nTstates)
{
	if (nSide != m_nSide)
	{
		Sync (nTstates);
		m_nSide = nSide;
		if (m_State >= StateFindID)
		{
			ScheduleByte ();
		}
	}
}

void CWD1772::SaveState (TSavedState *pState) const
{
	pState->nTrack = m_nTrack;
	pState->nSector = m_nSector;
	pState->nData = m_nData;
	pState->nErrors = m_nErrors;
	pState->bTypeI = m_bTypeI;
	pState->bStepIn = m_bStepIn;
	pState->nCyl = m_nCyl;
	pState->nSide = m_nSide;
}

void CWD1772::RestoreState (const TSavedState &rState)
{
	Reset ();
	m_nTrack = rState.nTrack;
	m_nSector = rState.nSector;
	m_nData = rState.nData;
	m_nErrors = rState.nErrors & (STATUS_PROTECTED | STATUS_DELETED | STATUS_NOTFOUND | STATUS_CRC | STATUS_LOST);
	m_bTypeI = rState.bTypeI;
	m_bStepIn = rState.bStepIn;
	m_nCyl = rState.nCyl < RAWFLOPPY_CYLS ? rState.nCyl : RAWFLOPPY_CYLS - 1;
	m_nSide = rState.nSide & 1;
}

u8 CWD1772::Read (unsigned nReg, u64 nTstates)
{
	Sync (nTstates);
	switch (nReg & 3)
	{
	case 1:	return m_nTrack;
	case 2:	return m_nSector;
	case 3:
		m_bDRQ = FALSE;
		return m_nData;
	default:
		break;
	}

	u8 nStatus = m_nErrors | (m_bBusy ? STATUS_BUSY : 0) | (m_bMotor ? STATUS_MOTOR : 0);
	if (m_bTypeI)
	{
		if (m_nCyl == 0)
		{
			nStatus |= STATUS_LOST;		// la pista 0
		}
		if (m_bMotor && m_nNow - m_nMotorOn >= (u64) SPINUP_TURNS * m_nRevolution)
		{
			nStatus |= STATUS_DELETED;	// el motor ya va
		}
		if (m_pDisk != 0)
		{
			if (m_pDisk->IsWriteProtected ())
			{
				nStatus |= STATUS_PROTECTED;
			}
			if (m_bMotor && m_nNow % m_nRevolution < Milliseconds (INDEX_MS))
			{
				nStatus |= STATUS_DRQ;	// el índice
			}
		}
	}
	else if (m_bDRQ)
	{
		nStatus |= STATUS_DRQ;
	}
	return nStatus;
}

void CWD1772::Write (unsigned nReg, u8 nValue, u64 nTstates)
{
	Sync (nTstates);
	switch (nReg & 3)
	{
	case 0:
		Command (nValue);
		break;

	case 1:
		if (!m_bBusy)
		{
			m_nTrack = nValue;
		}
		break;

	case 2:
		if (!m_bBusy)
		{
			m_nSector = nValue;
		}
		break;

	default:
		m_nData = nValue;
		m_bDRQ = FALSE;
		break;
	}
}

void CWD1772::Sync (u64 nTstates)
{
	while (m_nNext <= nTstates)
	{
		m_nNow = m_nNext;
		Event ();
	}
	if (m_nNow < nTstates)
	{
		m_nNow = nTstates;
	}
	if (m_bMotor && m_nMotorOff <= m_nNow)
	{
		m_bMotor = FALSE;
		m_nMotorOff = NEVER;
	}
	if (m_bBusy && m_pDisk != 0)
	{
		m_nLastUse = m_nNow;
	}
}

////////////////////////////////////////////////////////////////////////////////
// Las órdenes

void CWD1772::Command (u8 nCommand)
{
	if ((nCommand & 0xF0) == 0xD0)		// tipo IV: dejarlo
	{
		if (!m_bBusy)
		{
			m_bTypeI = TRUE;	// (el estado, el del tipo I)
			m_nErrors = 0;
		}
		m_bDRQ = FALSE;
		// también enciende el motor: SAMDOS mira así si hay disco (el
		// agujero pasa)
		if (!m_bMotor)
		{
			m_bMotor = TRUE;
			m_nMotorOn = m_nNow;
		}
		End ();
		return;
	}
	if (m_bBusy)
	{
		return;
	}

	m_nCommand = nCommand;
	m_bBusy = TRUE;
	m_bDRQ = FALSE;
	m_nErrors = 0;
	m_bTypeI = !(nCommand & 0x80);
	m_nMotorOff = NEVER;
	boolean bWasOn = m_bMotor;
	if (!m_bMotor)
	{
		m_bMotor = TRUE;
		m_nMotorOn = m_nNow;
	}
	if (!bWasOn && !(nCommand & COMMAND_NOSPINUP))
	{
		m_State = StateSpinUp;
		m_nCount = SPINUP_TURNS;
		m_nNext = m_pDisk != 0 ? NextIndex (m_nNow) : NEVER;
		return;
	}
	Begin ();
}

void CWD1772::Begin (void)
{
	if (m_bTypeI)
	{
		static const u8 Rates[4] = {6, 12, 2, 3};
		m_nSize = (unsigned) Milliseconds (Rates[m_nCommand & 3]);	// (lo que tarda un paso)
		m_nCount = 0;
		switch (m_nCommand & 0xE0)
		{
		case 0x00:			// RESTORE y SEEK
			if (!(m_nCommand & 0x10))
			{
				m_nTrack = 0xFF;
				m_nData = 0;
			}
			NextStep ();
			return;

		case 0x40:	m_bStepIn = TRUE;	break;
		case 0x60:	m_bStepIn = FALSE;	break;
		default:				break;
		}
		if (m_nCommand & COMMAND_UPDATE)
		{
			m_nTrack += m_bStepIn ? 1 : -1;
		}
		NextStep ();
		return;
	}

	m_State = StateStart;
	m_nNext = m_nNow + (m_nCommand & COMMAND_DELAY ? Milliseconds (SETTLE_MS) : 0);
}

// Un paso: del SEEK, hacia el registro de datos; de los demás, uno solo
void CWD1772::NextStep (void)
{
	if ((m_nCommand & 0xE0) == 0x00)
	{
		if (m_nTrack == m_nData)
		{
			EndSteps ();
			return;
		}
		m_bStepIn = m_nData > m_nTrack;
		m_nTrack += m_bStepIn ? 1 : -1;
	}
	else if (m_nCount++ > 0)
	{
		EndSteps ();
		return;
	}

	if (!m_bStepIn && m_nCyl == 0)		// ya está en la 0
	{
		m_nTrack = 0;
		EndSteps ();
		return;
	}
	if (m_bStepIn && m_nCyl < RAWFLOPPY_CYLS - 1)
	{
		m_nCyl++;
	}
	else if (!m_bStepIn)
	{
		m_nCyl--;
	}
	m_State = StateStep;
	m_nNext = m_nNow + m_nSize;
}

void CWD1772::EndSteps (void)
{
	if (m_nCommand & COMMAND_DELAY)		// comprobar la pista
	{
		m_State = StateSettle;
		m_nNext = m_nNow + Milliseconds (SETTLE_MS);
	}
	else
	{
		End ();
	}
}

void CWD1772::End (void)
{
	m_bBusy = FALSE;
	m_State = StateIdle;
	m_nNext = NEVER;
	m_nMotorOff = m_pDisk != 0 ? (m_nNow / m_nRevolution + MOTOR_OFF_TURNS) * m_nRevolution : NEVER;
}

void CWD1772::Event (void)
{
	switch (m_State)
	{
	case StateIdle:
		m_nNext = NEVER;
		break;

	case StateSpinUp:
		if (--m_nCount == 0)
		{
			Begin ();
		}
		else
		{
			m_nNext += m_nRevolution;
		}
		break;

	case StateStart:
		if ((m_nCommand & 0xE0) == 0xA0 || (m_nCommand & 0xF0) == 0xF0)		// grabar
		{
			if (m_pDisk != 0 && m_pDisk->IsWriteProtected ())
			{
				m_nErrors |= STATUS_PROTECTED;
				End ();
				break;
			}
		}
		if ((m_nCommand & 0xF0) == 0xF0)
		{
			m_bDRQ = TRUE;
			m_State = StateWriteTrackWait;	// el primer byte, en lo que duran tres
			m_nNext = m_nNow + 3 * m_nRevolution / RAWFLOPPY_TRACK + (u64) m_nClock * COMMAND_US / 1000000;
		}
		else if ((m_nCommand & 0xF0) == 0xE0)
		{
			m_State = StateWaitIndex;
			m_nNext = m_pDisk != 0 ? NextIndex (m_nNow) : NEVER;
		}
		else
		{
			FindID ();
		}
		break;

	case StateStep:
		NextStep ();
		break;

	case StateSettle:
		FindID ();
		break;

	case StateWriteTrackWait:
		if (m_bDRQ)
		{
			m_nErrors |= STATUS_LOST;
			m_bDRQ = FALSE;
			End ();
			break;
		}
		m_State = StateWaitIndex;
		m_nNext = m_pDisk != 0 ? NextIndex (m_nNow) : NEVER;
		break;

	case StateWaitIndex:
		if ((m_nCommand & 0xF0) == 0xF0)
		{
			m_State = StateWriteTrack;
			m_bOutCRC = FALSE;
			m_nMarks = 0;
			LoadTrackByte ();
		}
		else
		{
			m_State = StateReadTrack;
		}
		ScheduleByte ();
		break;

	default:
		ByteEvent ();
		break;
	}
}

////////////////////////////////////////////////////////////////////////////////
// Byte a byte

unsigned CWD1772::TrackLength (void) const
{
	unsigned nLength = m_pDisk != 0 ? m_pDisk->GetLength (m_nCyl, m_nSide) : 0;
	return nLength != 0 ? nLength : RAWFLOPPY_TRACK;
}

void CWD1772::ScheduleByte (void)
{
	if (m_pDisk == 0)
	{
		m_nNext = NEVER;
		return;
	}
	unsigned nLength = TrackLength ();
	u64 nTurn = m_nNow - m_nNow % m_nRevolution;
	m_nPos = (unsigned) ((m_nNow - nTurn) * nLength / m_nRevolution);
	// (redondeado hacia arriba, para que al llegar ya sea el siguiente)
	m_nNext = nTurn + ((u64) (m_nPos + 1) * m_nRevolution + nLength - 1) / nLength;
}

void CWD1772::FindID (void)
{
	m_State = StateFindID;
	m_nTurns = 0;
	m_nMarks = 0;
	ScheduleByte ();
}

void CWD1772::DataByte (u8 nByte)
{
	if (m_bDRQ)
	{
		m_nErrors |= STATUS_LOST;
	}
	m_nData = nByte;
	m_bDRQ = TRUE;
}

// Ha pasado un byte entero (el m_nPos)
void CWD1772::ByteEvent (void)
{
	boolean bIndex = m_nPos + 1 >= TrackLength ();	// con él acaba la vuelta
	boolean bMark;
	u8 nByte = m_pDisk->ReadByte (m_nCyl, m_nSide, m_nPos, &bMark);
	bMark = bMark && nByte == 0xA1;

	switch (m_State)
	{
	case StateFindID:
	case StateFindData:
		if (bMark)
		{
			if (m_nMarks++ == 0)
			{
				m_nCRC = 0xFFFF;
			}
			m_nCRC = CRawFloppy::CRC (m_nCRC, nByte);
		}
		else
		{
			boolean bType = m_nMarks >= 3;
			m_nMarks = 0;
			m_nCRC = CRawFloppy::CRC (m_nCRC, nByte);
			if (m_State == StateFindID)
			{
				if (bType && nByte == 0xFE)
				{
					m_State = StateReadID;
					m_nCount = 0;
				}
			}
			else if (bType && (nByte & 0xFC) == 0xF8)
			{
				if (nByte < 0xFA)
				{
					m_nErrors |= STATUS_DELETED;
				}
				else
				{
					m_nErrors &= ~STATUS_DELETED;
				}
				m_State = StateReadData;
				m_nCount = 0;
				break;
			}
			else if (bType)
			{
				m_State = StateFindID;	// (la cabecera de otro sector)
				if (nByte == 0xFE)
				{
					m_State = StateReadID;
					m_nCount = 0;
				}
				break;
			}
		}
		if (m_State == StateFindData && ++m_nCount > 43 + 4)
		{
			m_State = StateFindID;
		}
		break;

	case StateReadID:
		m_nCRC = CRawFloppy::CRC (m_nCRC, nByte);
		m_ID[m_nCount++] = nByte;
		if ((m_nCommand & 0xF0) == 0xC0)
		{
			DataByte (nByte);
		}
		if (m_nCount == 6)
		{
			IDRead ();
			if (!m_bBusy)
			{
				return;
			}
		}
		break;

	case StateReadData:
		m_nCRC = CRawFloppy::CRC (m_nCRC, nByte);
		DataByte (nByte);
		if (++m_nCount == m_nSize)
		{
			m_State = StateReadCRC;
			m_nCount = 0;
		}
		break;

	case StateReadCRC:
		m_nCRC = CRawFloppy::CRC (m_nCRC, nByte);
		if (++m_nCount == 2)
		{
			if (m_nCRC != 0)
			{
				m_nErrors |= STATUS_CRC;
				End ();
				return;
			}
			if (!(m_nCommand & COMMAND_MULTIPLE))
			{
				End ();
				return;
			}
			m_nSector++;
			FindID ();
		}
		break;

	case StateWriteSector:
		WriteSectorByte ();
		if (!m_bBusy)
		{
			return;
		}
		break;

	case StateWriteTrack:
		WriteTrackByte ();
		if (bIndex)
		{
			m_bDRQ = FALSE;
			End ();
			return;
		}
		break;

	case StateReadTrack:
		DataByte (nByte);
		if (bIndex)
		{
			End ();
			return;
		}
		break;

	default:
		break;
	}

	// buscando un sector: cinco vueltas y se deja
	if (bIndex && (m_State == StateFindID || m_State == StateFindData || m_State == StateReadID) && ++m_nTurns >= SEARCH_TURNS)
	{
		m_nErrors |= STATUS_NOTFOUND;
		End ();
		return;
	}
	ScheduleByte ();
}

// La cabecera de un sector, entera
void CWD1772::IDRead (void)
{
	boolean bGood = m_nCRC == 0;
	m_State = StateFindID;
	m_nMarks = 0;
	if ((m_nCommand & 0xF0) == 0xC0)	// leer una cabecera: esta misma
	{
		m_nSector = m_ID[0];
		if (!bGood)
		{
			m_nErrors |= STATUS_CRC;
		}
		End ();
		return;
	}
	if (m_ID[0] != m_nTrack || (!m_bTypeI && m_ID[2] != m_nSector))
	{
		return;
	}
	if (!bGood)
	{
		m_nErrors |= STATUS_CRC;
		return;
	}
	m_nErrors &= ~STATUS_CRC;
	if (m_bTypeI)
	{
		End ();
		return;
	}
	m_nSize = 128 << (m_ID[3] & 3);
	m_nCount = 0;
	m_State = (m_nCommand & 0x20) ? StateWriteSector : StateFindData;
}

void CWD1772::WriteSectorByte (void)
{
	unsigned n = ++m_nCount;		// el byte que ha pasado, desde 1
	unsigned nEnd = WRITE_DATA + m_nSize;
	if (n == WRITE_DRQ)
	{
		m_bDRQ = TRUE;
	}
	else if (n == WRITE_CHECK && m_bDRQ)
	{
		m_bDRQ = FALSE;
		m_nErrors |= STATUS_LOST;
		End ();
		return;
	}
	if (n <= WRITE_START)
	{
		return;
	}
	n--;					// desde 0
	if (n < WRITE_MARKS)
	{
		PutByte (0x00);
		m_nCRC = 0xFFFF;
	}
	else if (n < WRITE_TYPE)
	{
		PutByte (0xA1, TRUE);
	}
	else if (n < nEnd)
	{
		PutByte (n == WRITE_TYPE ? (m_nCommand & 0x01 ? 0xF8 : 0xFB) : m_nOut);
		if (n + 1 < nEnd)		// el siguiente
		{
			if (m_bDRQ)
			{
				m_nErrors |= STATUS_LOST;
				m_nOut = 0;
			}
			else
			{
				m_nOut = m_nData;
			}
			m_bDRQ = n + 2 < nEnd;
		}
	}
	else if (n == nEnd)
	{
		m_nOut = m_nCRC & 0xFF;
		PutByte (m_nCRC >> 8);
	}
	else if (n == nEnd + 1)
	{
		PutByte (m_nOut);
	}
	else
	{
		PutByte (0xFF);
		if (!(m_nCommand & COMMAND_MULTIPLE))
		{
			End ();
			return;
		}
		m_nSector++;
		m_State = StateFindID;
		m_nTurns = 0;
		m_nMarks = 0;
	}
}

// Formatear: lo que manda el programa, con F5 (marca A1), F6 (marca C2) y F7
// (los dos bytes del CRC)
void CWD1772::LoadTrackByte (void)
{
	if (m_bDRQ)
	{
		m_nErrors |= STATUS_LOST;
		m_nOut = 0;
	}
	else
	{
		m_nOut = m_nData;
	}
	m_bDRQ = TRUE;
}

void CWD1772::WriteTrackByte (void)
{
	if (m_bOutCRC)
	{
		m_bOutCRC = FALSE;
		PutByte (m_nOut);
		LoadTrackByte ();
		return;
	}
	if (m_nOut == 0xF7)
	{
		m_nOut = m_nCRC & 0xFF;
		m_bOutCRC = TRUE;
		PutByte (m_nCRC >> 8);
		return;
	}
	if (m_nOut == 0xF5)
	{
		if (m_nMarks++ == 0)
		{
			m_nCRC = 0xFFFF;
		}
		PutByte (0xA1, TRUE);
	}
	else
	{
		m_nMarks = 0;
		PutByte (m_nOut == 0xF6 ? 0xC2 : m_nOut, m_nOut == 0xF6);
	}
	LoadTrackByte ();
}
