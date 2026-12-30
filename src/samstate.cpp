//
// samstate.cpp - Los snapshots del SAM Coupé: el .ssn
//
// Formato propio de ZXMetalCircle, en bloques, como el .SZX del Spectrum: está
// explicado entero en docs/14_sam_snapshot.md (y _es.md). Si cambia aquí,
// tiene que cambiar allí.
//
// Los disquetes no van dentro: solo su nombre (los pone el kernel).
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "samcoupe.h"
#include "deflate.h"
#include "inflate.h"
#include "version.h"
#include <string.h>

#define VERSION_MAJOR		1		// si sube, los programas de antes no lo entienden
#define VERSION_MINOR		0
#define HEADER_SIZE		16
#define BLOCK_HEADER		8

static const u8 Magic[8] = {'S', 'A', 'M', 'S', 'N', 'A', 'P', 0x1A};

// los tamaños de los bloques en la versión 1.0
#define MACH_SIZE		8
#define Z80_SIZE		30
#define ASIC_SIZE		38
#define FDC_SIZE		8

#define MIDI_BYTE_TSTATES	1920
#define ERROR_FORMAT		N_("No es un snapshot .ssn válido")

namespace
{

u32 CRC32 (u32 nCRC, const u8 *p, unsigned n)
{
	static u32 Table[256];
	if (Table[1] == 0)
	{
		for (unsigned i = 0; i < 256; i++)
		{
			u32 c = i;
			for (unsigned b = 0; b < 8; b++)
			{
				c = c & 1 ? c >> 1 ^ 0xEDB88320 : c >> 1;
			}
			Table[i] = c;
		}
	}
	nCRC = ~nCRC;
	while (n-- > 0)
	{
		nCRC = nCRC >> 8 ^ Table[(u8) (nCRC ^ *p++)];
	}
	return ~nCRC;
}

unsigned Get16 (const u8 *p)	{ return p[0] | p[1] << 8; }
u32 Get32 (const u8 *p)		{ return p[0] | p[1] << 8 | p[2] << 16 | (u32) p[3] << 24; }

int Limit (int n, int nMin, int nMax)	{ return n < nMin ? nMin : n > nMax ? nMax : n; }

// Escribe los bloques, sin pasarse del búfer
class CWriter
{
public:
	CWriter (u8 *pBuffer, unsigned nMax) : m_p (pBuffer), m_nMax (nMax), m_n (0), m_nBlock (0) {}

	void Byte (u8 nValue)		{ if (m_n < m_nMax) m_p[m_n] = nValue; m_n++; }
	void Word (unsigned nValue)	{ Byte ((u8) nValue); Byte ((u8) (nValue >> 8)); }
	void Long (u32 nValue)		{ Word (nValue & 0xFFFF); Word (nValue >> 16); }
	void Bytes (const void *p, unsigned n)
	{
		if (n <= Left ())
		{
			memcpy (m_p + m_n, p, n);
		}
		m_n += n;
	}

	void Begin (const char *pID)
	{
		Bytes (pID, 4);
		Long (0);
		m_nBlock = m_n;
	}
	void End (void)			// (ahora se sabe cuánto ocupa)
	{
		unsigned n = m_n;
		m_n = m_nBlock - 4;
		Long (n - m_nBlock);
		m_n = n;
	}

	u8 *Here (void)			{ return m_p + m_n; }
	unsigned Left (void) const	{ return m_n < m_nMax ? m_nMax - m_n : 0; }
	void Skip (unsigned n)		{ m_n += n; }
	unsigned Size (void) const	{ return m_n; }
	boolean IsFull (void) const	{ return m_n > m_nMax; }

private:
	u8 *m_p;
	unsigned m_nMax, m_n, m_nBlock;
};

}

////////////////////////////////////////////////////////////////////////////////

boolean CSAMCoupe::SetDiskName (unsigned nUnit, const char *pPath)
{
	if (nUnit >= SAM_DRIVES || strlen (pPath) >= sizeof m_DiskName[0])
	{
		return FALSE;
	}
	strcpy (m_DiskName[nUnit], pPath);
	return TRUE;
}

boolean CSAMCoupe::SetAtomName (const char *pPath)
{
	if (strlen (pPath) >= sizeof m_AtomName)
	{
		return FALSE;
	}
	strcpy (m_AtomName, pPath);
	return TRUE;
}

const char *CSAMCoupe::CanSaveState (void) const
{
	// a media lectura (o arrancando de un disco) no se podría seguir igual
	if (IsDiskSpinning () || m_bBootDOSIn || m_nBootFrames > 0)
	{
		return N_("Espera a que pare la disquetera");
	}
	if (m_AtomLite.IsBusy ())
	{
		return N_("El disco duro está en uso: prueba otra vez");
	}
	return 0;
}

unsigned CSAMCoupe::SaveState (unsigned nFormat, u8 *pBuffer, unsigned nBufferSize)
{
	CWriter W (pBuffer, nBufferSize);
	W.Bytes (Magic, sizeof Magic);
	W.Byte (VERSION_MAJOR);
	W.Byte (VERSION_MINOR);
	W.Word (0);
	W.Long (0);

	static const char Creator[] = "ZXMetalCircle " ZXCIRCLE_VERSION;
	W.Begin ("CREA");
	W.Bytes (Creator, sizeof Creator - 1);
	W.End ();

	W.Begin ("MACH");
	W.Word (GetRAMSize ());
	W.Byte (GetExternalRAM ());
	W.Byte (0);
	W.Long (CRC32 (0, m_ROM, sizeof m_ROM));
	W.End ();

	// Entre un prefijo DD o FD y su instrucción no hay un registro que lo
	// diga: se vuelve al prefijo
	unsigned nPrefix = m_CPU.isPrefixPending () ? 1 : 0;
	W.Begin ("Z80 ");
	W.Word (m_CPU.getRegAF ());
	W.Word (m_CPU.getRegBC ());
	W.Word (m_CPU.getRegDE ());
	W.Word (m_CPU.getRegHL ());
	W.Word (m_CPU.getRegAFx ());
	W.Word (m_CPU.getRegBCx ());
	W.Word (m_CPU.getRegDEx ());
	W.Word (m_CPU.getRegHLx ());
	W.Word (m_CPU.getRegIX ());
	W.Word (m_CPU.getRegIY ());
	W.Word (m_CPU.getRegSP ());
	W.Word (m_CPU.getRegPC () - nPrefix);
	W.Word (m_CPU.getMemPtr ());
	W.Byte (m_CPU.getRegI ());
	u8 nR = m_CPU.getRegR ();
	W.Byte ((nR & 0x80) | ((nR - nPrefix) & 0x7F));
	W.Byte (m_CPU.getIM ());
	W.Byte (  (m_CPU.isIFF1 () ? 0x01 : 0) | (m_CPU.isIFF2 () ? 0x02 : 0)
		| (m_CPU.isHalted () ? 0x04 : 0) | (m_CPU.isPendingEI () ? 0x08 : 0));
	W.End ();

	W.Begin ("ASIC");
	W.Long (m_nTstates);
	W.Byte (m_nLMPR);
	W.Byte (m_nHMPR);
	W.Byte (m_nVMPR);
	W.Byte (m_nBorder);
	W.Byte (m_nLine);
	W.Byte (m_nLEPR);
	W.Byte (m_nHEPR);
	W.Byte (m_nAttr);
	W.Byte (m_nHPEN);
	W.Byte ((m_nFlash % 16) | (m_bFlash ? 0x10 : 0));
	W.Bytes (m_CLUT, 16);
	int nWake = m_nAsicWake - m_nTstates;
	W.Long (nWake > 0 ? nWake : 0);
	int nMIDI = m_nMIDIInt + MIDI_BUSY_TSTATES - m_nTstates;
	W.Long (nMIDI > 0 ? nMIDI : 0);
	W.End ();

	W.Begin ("SAA ");
	u8 SAA[CSAA1099::STATE_SIZE];
	m_SAA.SaveState (SAA);
	W.Bytes (SAA, sizeof SAA);
	W.End ();

	if (m_bSID && m_SID.IsInUse ())
	{
		W.Begin ("SID ");
		u8 SID[CSAMSID::STATE_SIZE];
		m_SID.SaveState (SID);
		W.Bytes (SID, sizeof SID);
		W.End ();
	}
	if (m_BlueAlpha.IsInUse ())
	{
		W.Begin ("BLUE");
		W.Byte (m_BlueAlpha.GetData ());
		W.Byte (m_BlueAlpha.GetEnable ());
		W.Byte (m_BlueAlpha.GetFlags (Now ()));
		W.Byte (0);
		W.End ();
	}

	for (unsigned i = 0; i < SAM_DRIVES; i++)
	{
		CWD1772::TSavedState S;
		m_pFDC[i]->Sync (Now ());
		m_pFDC[i]->SaveState (&S);
		W.Begin ("FDC ");
		W.Byte (i);
		W.Byte (S.nTrack);
		W.Byte (S.nSector);
		W.Byte (S.nData);
		W.Byte (S.nErrors);
		W.Byte ((S.bTypeI ? 0x01 : 0) | (S.bStepIn ? 0x02 : 0));
		W.Byte (S.nCyl);
		W.Byte (S.nSide);
		W.End ();
	}

	for (unsigned i = 0; i < SAM_DRIVES; i++)
	{
		if (m_pDisk[i] != 0)
		{
			W.Begin ("DISK");
			W.Byte (i);
			W.Byte (0);
			W.Bytes (m_DiskName[i], strlen (m_DiskName[i]));
			W.End ();
		}
	}

	if (HasAtomLite ())
	{
		W.Begin ("ATOM");
		W.Byte (m_AtomLite.GetRegister ());
		W.Byte (0);
		W.Bytes (m_AtomName, strlen (m_AtomName));
		W.End ();
	}

	for (unsigned i = 0; i < m_nPages + m_nExtPages; i++)
	{
		const u8 *pPage = DebugPage (i);	// (las suyas, y detrás las de la externa)
		W.Begin (i < m_nPages ? "RAM " : "XRAM");
		W.Byte (i < m_nPages ? i : i - m_nPages);
		if (W.Left () < 1 + SAM_PAGE_SIZE)
		{
			return 0;
		}
		unsigned nSize = ZlibDeflate (pPage, SAM_PAGE_SIZE, W.Here () + 1, SAM_PAGE_SIZE - 1);
		W.Byte (nSize != 0 ? 1 : 0);
		if (nSize != 0)
		{
			W.Skip (nSize);
		}
		else
		{
			W.Bytes (pPage, SAM_PAGE_SIZE);
		}
		W.End ();
	}

	if (W.IsFull ())
	{
		return 0;
	}
	u32 nCRC = CRC32 (0, pBuffer, W.Size ());
	W.Begin ("CRC ");
	W.Long (nCRC);
	W.End ();
	return W.IsFull () ? 0 : W.Size ();
}

////////////////////////////////////////////////////////////////////////////////
// Primero se mira que esté todo, sin tocar nada

const char *CSAMCoupe::LoadState (const u8 *pData, unsigned nSize, const char *pFileName)
{
	if (nSize < HEADER_SIZE || memcmp (pData, Magic, sizeof Magic) != 0)
	{
		return ERROR_FORMAT;
	}
	if (pData[8] > VERSION_MAJOR)
	{
		return N_("Snapshot de una versión más nueva");
	}

	const u8 *pMach = 0, *pZ80 = 0, *pASIC = 0, *pSAA = 0, *pSID = 0, *pBlue = 0;
	const u8 *pFDC[SAM_DRIVES] = {0, 0}, *pDisk[SAM_DRIVES] = {0, 0}, *pPage[SAM_PAGES] = {0};
	static const u8 *pExt[SAM_MAX_EXT_MB * SAM_PAGES_PER_MB];
	static unsigned nExt[SAM_MAX_EXT_MB * SAM_PAGES_PER_MB];
	memset (pExt, 0, sizeof pExt);
	const u8 *pAtom = 0;
	unsigned nAtom = 0, nDisk[SAM_DRIVES] = {0, 0}, nPage[SAM_PAGES] = {0};
	boolean bCRC = FALSE;
	unsigned nPos = HEADER_SIZE;
	while (!bCRC && nPos + BLOCK_HEADER <= nSize)
	{
		const u8 *pID = pData + nPos, *p = pID + BLOCK_HEADER;
		u32 n = Get32 (pID + 4);
		if (n > nSize - nPos - BLOCK_HEADER)
		{
			return ERROR_FORMAT;		// cortado
		}
		auto Is = [&] (const char *pName, unsigned nMin) { return memcmp (pID, pName, 4) == 0 && n >= nMin; };
		if (Is ("MACH", MACH_SIZE))				pMach = p;
		else if (Is ("Z80 ", Z80_SIZE))				pZ80 = p;
		else if (Is ("ASIC", ASIC_SIZE))			pASIC = p;
		else if (Is ("SAA ", CSAA1099::STATE_SIZE))		pSAA = p;
		else if (Is ("SID ", CSAMSID::STATE_SIZE))		pSID = p;
		else if (Is ("BLUE", 4))				pBlue = p;
		else if (Is ("FDC ", FDC_SIZE) && p[0] < SAM_DRIVES)	pFDC[p[0]] = p;
		else if (Is ("DISK", 2) && p[0] < SAM_DRIVES)
		{
			pDisk[p[0]] = p + 2;
			nDisk[p[0]] = n - 2;
		}
		else if (Is ("ATOM", 2))
		{
			pAtom = p;
			nAtom = n - 2;
		}
		else if (Is ("XRAM", 2) && (p[1] == 1 || (p[1] == 0 && n == 2 + SAM_PAGE_SIZE)))
		{
			pExt[p[0]] = p + 1;
			nExt[p[0]] = n - 2;
		}
		else if (Is ("RAM ", 2) && p[0] < SAM_PAGES && (p[1] == 1 || (p[1] == 0 && n == 2 + SAM_PAGE_SIZE)))
		{
			pPage[p[0]] = p + 1;
			nPage[p[0]] = n - 2;
		}
		else if (Is ("CRC ", 4))
		{
			if (Get32 (p) != CRC32 (0, pData, nPos))
			{
				return ERROR_FORMAT;
			}
			bCRC = TRUE;
		}						// (los demás, se saltan)
		nPos += BLOCK_HEADER + n;
	}
	unsigned nKB = pMach != 0 ? Get16 (pMach) : 0;
	if (!bCRC || pZ80 == 0 || pASIC == 0 || (nKB != 256 && nKB != 512) || pMach[2] > SAM_MAX_EXT_MB)
	{
		return ERROR_FORMAT;
	}
	for (unsigned i = 0; i < nKB / 16; i++)
	{
		if (pPage[i] == 0)
		{
			return ERROR_FORMAT;
		}
	}

	// ahora sí
	ConfigureExternalRAM (pMach[2]);
	SetRAMSize (nKB);
	if (GetExternalRAM () != pMach[2])
	{
		return N_("Sin memoria");
	}
	for (unsigned i = 0; i < m_nPages + m_nExtPages; i++)
	{
		u8 *pTo = DebugPage (i);
		const u8 *pFrom = i < m_nPages ? pPage[i] : pExt[i - m_nPages];
		if (pFrom == 0)
		{
			continue;		// (de la externa puede faltar alguna: como al encender)
		}
		if (pFrom[0] == 0)
		{
			memcpy (pTo, pFrom + 1, SAM_PAGE_SIZE);
		}
		else if (ZlibInflate (pFrom + 1, i < m_nPages ? nPage[i] : nExt[i - m_nPages], pTo, SAM_PAGE_SIZE) != SAM_PAGE_SIZE)
		{
			PowerOn ();
			return ERROR_FORMAT;
		}
	}

	const u8 *p = pZ80;
	m_CPU.setRegAF (Get16 (p));
	m_CPU.setRegBC (Get16 (p + 2));
	m_CPU.setRegDE (Get16 (p + 4));
	m_CPU.setRegHL (Get16 (p + 6));
	m_CPU.setRegAFx (Get16 (p + 8));
	m_CPU.setRegBCx (Get16 (p + 10));
	m_CPU.setRegDEx (Get16 (p + 12));
	m_CPU.setRegHLx (Get16 (p + 14));
	m_CPU.setRegIX (Get16 (p + 16));
	m_CPU.setRegIY (Get16 (p + 18));
	m_CPU.setRegSP (Get16 (p + 20));
	m_CPU.setRegPC (Get16 (p + 22));
	m_CPU.setMemPtr (Get16 (p + 24));
	m_CPU.setRegI (p[26]);
	m_CPU.setRegR (p[27]);
	m_CPU.setIM (p[28] == 2 ? Z80::IM2 : p[28] == 1 ? Z80::IM1 : Z80::IM0);
	m_CPU.setIFF1 (p[29] & 0x01);
	m_CPU.setIFF2 (p[29] & 0x02);
	m_CPU.setHalted (p[29] & 0x04);
	m_CPU.setPendingEI (p[29] & 0x08);

	p = pASIC;
	m_nTstates = Limit ((int) Get32 (p), 0, SAM_FRAME_TSTATES);
	m_nLMPR = p[4];
	m_nHMPR = p[5];
	m_nVMPR = p[6] & 0x7F;
	m_nBorder = p[7];
	m_nLine = p[8];
	m_nLEPR = p[9];
	m_nHEPR = p[10];
	m_nAttr = p[11];
	m_nHPEN = p[12];
	m_nFlash = p[13] & 15;
	m_bFlash = (p[13] & 0x10) != 0;
	for (unsigned i = 0; i < 16; i++)
	{
		m_CLUT[i] = p[14 + i] & 0x7F;
		m_Color[i] = m_RGB[m_CLUT[i]];
	}
	m_nAsicWake = m_nTstates + Limit ((int) Get32 (p + 30), 0, SAM_ASIC_STARTUP);
	int nMIDI = Limit ((int) Get32 (p + 34), 0, 2 * MIDI_BYTE_TSTATES);
	m_nMIDIInt = nMIDI != 0 ? m_nTstates + nMIDI - MIDI_BUSY_TSTATES : (int) MIDI_IDLE;
	m_nKeysAt = m_nTstates - SAM_FRAME_TSTATES;	// (el teclado, a leerlo)
	UpdatePaging ();
	UpdateContention ();
	RestoreBeeper ();

	if (pSAA != 0)
	{
		m_SAA.LoadState (pSAA);
	}
	if (pSID != 0 && m_bSID)		// (sin él, o sin el bloque, como al encender)
	{
		m_SID.LoadState (pSID, m_nTstates);
	}
	if (pBlue != 0 && m_bBlueAlpha)
	{
		m_BlueAlpha.Set (pBlue[0], pBlue[1], pBlue[2], Now ());
		m_Audio.SetSampler (pBlue[0]);
	}
	for (unsigned i = 0; i < SAM_DRIVES; i++)
	{
		if (pFDC[i] != 0)
		{
			p = pFDC[i];
			CWD1772::TSavedState S = {p[1], p[2], p[3], p[4], (p[5] & 0x01) != 0, (p[5] & 0x02) != 0, p[6], p[7]};
			m_pFDC[i]->RestoreState (S);
		}
		m_bDiskWanted[i] = pDisk[i] != 0;
		unsigned n = nDisk[i] < sizeof m_DiskName[i] ? nDisk[i] : 0;
		if (n != 0)
		{
			memcpy (m_DiskName[i], pDisk[i], n);
		}
		m_DiskName[i][n] = '\0';
	}
	nAtom = nAtom < sizeof m_AtomName ? nAtom : 0;
	if (nAtom != 0)
	{
		memcpy (m_AtomName, pAtom + 2, nAtom);
	}
	m_AtomName[nAtom] = '\0';
	m_AtomLite.SetRegister (pAtom != 0 ? pAtom[0] : 0);
	return 0;
}
