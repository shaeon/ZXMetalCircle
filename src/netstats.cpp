//
// netstats.cpp - Medidas de las copias por la red con la emulación en marcha
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "netstats.h"
#include <string.h>

TNetFrameCounters CNetStats::s_Frames;
unsigned CNetStats::s_nActive = 0;
void (*CNetStats::s_pContext) (CString *pContext) = 0;
const unsigned *CNetStats::s_pResent = 0;
const unsigned *CNetStats::s_pOutOfOrder = 0;

CNetStats::CNetStats (void)
:	m_bActive (FALSE),
	m_nStartUs (0),
	m_nBytes (0),
	m_nWaitUs (0),
	m_nSDUs (0),
	m_nSDOps (0),
	m_nSDMaxUs (0),
	m_nResent (0),
	m_nOutOfOrder (0)
{
	memset (&m_Start, 0, sizeof m_Start);
}

void CNetStats::Begin (const char *pKind, const char *pName, u64 nNowUs)
{
	if (m_bActive)
	{
		return;
	}
	if (s_nActive++ == 0)
	{
		s_Frames.nLateMaxUs = 0;	// (el mayor retraso, desde la primera copia)
	}
	m_bActive = TRUE;
	m_Kind = pKind;
	m_Name = pName;
	m_nStartUs = nNowUs;
	m_nBytes = 0;
	m_nWaitUs = 0;
	m_nSDUs = 0;
	m_nSDOps = 0;
	m_nSDMaxUs = 0;
	m_Start = s_Frames;
	m_nResent = s_pResent != 0 ? *s_pResent : 0;
	m_nOutOfOrder = s_pOutOfOrder != 0 ? *s_pOutOfOrder : 0;
}

void CNetStats::AddSD (unsigned nUs)
{
	m_nSDUs += nUs;
	m_nSDOps++;
	if (nUs > m_nSDMaxUs)
	{
		m_nSDMaxUs = nUs;
	}
}

void CNetStats::End (u64 nNowUs, boolean bComplete, const char *pContext, CString *pLine)
{
	if (!m_bActive)
	{
		*pLine = "";
		return;
	}
	m_bActive = FALSE;
	if (s_nActive > 0)
	{
		s_nActive--;
	}
	TNetFrameCounters Diff;
	Diff.nFrames = s_Frames.nFrames - m_Start.nFrames;
	Diff.nMenuFrames = s_Frames.nMenuFrames - m_Start.nMenuFrames;
	Diff.nEmuUs = s_Frames.nEmuUs - m_Start.nEmuUs;
	Diff.nSharedUs = s_Frames.nSharedUs - m_Start.nSharedUs;
	Diff.nYieldAfterUs = s_Frames.nYieldAfterUs - m_Start.nYieldAfterUs;
	Diff.nIdleUs = s_Frames.nIdleUs - m_Start.nIdleUs;
	Diff.nLate = s_Frames.nLate - m_Start.nLate;
	Diff.nLateMaxUs = s_Frames.nLateMaxUs;
	Format (pLine, m_Kind, m_Name, m_nBytes, nNowUs > m_nStartUs ? nNowUs - m_nStartUs : 0,
		m_nWaitUs, m_nSDUs, m_nSDOps, m_nSDMaxUs, Diff, bComplete, pContext);
	if (s_pResent != 0 && s_pOutOfOrder != 0)
	{
		CString Part;
		Part.Format ("; TCP segments: %u resent by the Pi, %u received out of order",
			     *s_pResent - m_nResent, *s_pOutOfOrder - m_nOutOfOrder);
		pLine->Append (Part);
	}
}

void CNetStats::FrameLate (unsigned nLateUs)
{
	s_Frames.nLate++;
	if (nLateUs > s_Frames.nLateMaxUs)
	{
		s_Frames.nLateMaxUs = nLateUs;
	}
}

// milisegundos con una cifra decimal
static void Ms (CString *pOut, u64 nUs)
{
	pOut->Format ("%u.%u", (unsigned) (nUs / 1000), (unsigned) (nUs % 1000 / 100));
}

void CNetStats::Format (CString *pLine, const char *pKind, const char *pName, u64 nBytes,
			u64 nTotalUs, u64 nWaitUs, u64 nSDUs, unsigned nSDOps, unsigned nSDMaxUs,
			const TNetFrameCounters &rDiff, boolean bComplete, const char *pContext)
{
	unsigned nKBs = nTotalUs > 0 ? (unsigned) (nBytes * 1000000ULL / 1024 / nTotalUs) : 0;
	CString Total, Wait, SD, SDMax, Part;
	Ms (&Total, nTotalUs);
	Ms (&Wait, nWaitUs);
	Ms (&SD, nSDUs);
	Ms (&SDMax, nSDMaxUs);
	pLine->Format ("net: %s %s%s: %llu KB in %s ms = %u KB/s; network wait %s ms, SD %s ms (%u ops, max %s ms)",
		       pKind, pName, bComplete ? "" : " (cut)", (unsigned long long) (nBytes / 1024),
		       (const char *) Total, nKBs, (const char *) Wait, (const char *) SD, nSDOps,
		       (const char *) SDMax);
	if (rDiff.nFrames > 0)
	{
		CString Emu, After, Idle, LateMax;
		Ms (&Emu, rDiff.nEmuUs / rDiff.nFrames);
		Emu.Append (" ms");
		if (rDiff.nSharedUs > 0)	// (la máquina, en el núcleo 2)
		{
			CString Shared;
			Ms (&Shared, rDiff.nSharedUs / rDiff.nFrames);
			Emu.Append (" (core 0 free for the tasks ");
			Emu.Append (Shared);
			Emu.Append (" ms)");
		}
		Ms (&After, rDiff.nYieldAfterUs / rDiff.nFrames);
		Ms (&Idle, rDiff.nIdleUs / rDiff.nFrames);
		Ms (&LateMax, rDiff.nLateMaxUs);
		Part.Format ("; %llu frames: per frame emulating %s, tasks after it %s ms, waiting %s ms; late %llu (max %s ms)",
			     (unsigned long long) rDiff.nFrames, (const char *) Emu, (const char *) After,
			     (const char *) Idle, (unsigned long long) rDiff.nLate, (const char *) LateMax);
		pLine->Append (Part);
	}
	if (rDiff.nMenuFrames > 0)
	{
		Part.Format ("; %llu loops with a menu open or paused", (unsigned long long) rDiff.nMenuFrames);
		pLine->Append (Part);
	}
	if (pContext != 0 && *pContext != '\0')
	{
		pLine->Append ("; ");
		pLine->Append (pContext);
	}
}
