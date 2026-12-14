//
// kerneldebug.cpp - Lo que pide el depurador de la página web (debugweb=)
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// La página (webserver.cpp, /debug) pide el estado de la máquina en JSON y
// trozos de memoria, y manda las órdenes (pausa, seguir, avanzar un cuadro).
// Se mira entre cuadro y cuadro (la web corre cuando el bucle cede), así que
// lo que se lee está entero. Fase 1: mirar; solo en los Spectrum.
//
#include "kernel.h"
#include "webserver.h"
#include <circle/util.h>

// La ROM del 48K (o la de BASIC del 128K/+3, que lleva lo mismo): los nombres
// de romlabels.cpp valen solo con ella
static boolean IsROM48 (const CMemory *pMem)
{
	static const u8 Start[] = {0xF3, 0xAF, 0x11, 0xFF, 0xFF, 0xC3, 0xCB, 0x11};
	static const u8 KeyInput[] = {0xFD, 0xCB, 0x02, 0x5E};	// 10A8 KEY-INPUT
	for (unsigned i = 0; i < sizeof Start; i++)
	{
		if (pMem->Read (i) != Start[i])
		{
			return FALSE;
		}
	}
	for (unsigned i = 0; i < sizeof KeyInput; i++)
	{
		if (pMem->Read (0x10A8 + i) != KeyInput[i])
		{
			return FALSE;
		}
	}
	return TRUE;
}

static void AppendHex (CString *pOut, const CMemory *pMem, u16 nAddress, unsigned nCount)
{
	static const char Digits[] = "0123456789ABCDEF";
	char Buf[2 * 256 + 1];
	unsigned n = 0;
	for (unsigned i = 0; i < nCount && n + 2 < sizeof Buf; i++)
	{
		u8 b = pMem->Read ((u16) (nAddress + i));
		Buf[n++] = Digits[b >> 4];
		Buf[n++] = Digits[b & 15];
	}
	Buf[n] = '\0';
	pOut->Append (Buf);
}

boolean CKernel::DebugState (CString *pJSON)
{
	if (IsZX81Active () || IsRealZX81Active ())
	{
		return FALSE;
	}
	const Z80 *pCPU = m_pSpectrum->GetCPU ();
	const CMemory *pMem = m_pSpectrum->GetMemory ();
	const TMachineTiming *pTiming = m_pSpectrum->GetTiming ();
	CString Part;

	*pJSON = "{";
	Part.Format ("\"m\":\"%s\",\"p\":%u,\"f\":%u,\"t\":%d,\"ft\":%d,\"lw\":%d,",
		     pTiming->pName, m_bPaused || m_Menu.IsOpen () ? 1 : 0, m_nFrames,
		     m_pSpectrum->GetFrameTstate (), pTiming->nTstatesFrame, pTiming->nTstatesLine);
	pJSON->Append (Part);
	Part.Format ("\"r\":{\"AF\":%u,\"BC\":%u,\"DE\":%u,\"HL\":%u,\"AF'\":%u,\"BC'\":%u,\"DE'\":%u,\"HL'\":%u,"
		     "\"IX\":%u,\"IY\":%u,\"SP\":%u,\"PC\":%u,\"I\":%u,\"R\":%u},",
		     pCPU->getRegAF (), pCPU->getRegBC (), pCPU->getRegDE (), pCPU->getRegHL (),
		     pCPU->getRegAFx (), pCPU->getRegBCx (), pCPU->getRegDEx (), pCPU->getRegHLx (),
		     pCPU->getRegIX (), pCPU->getRegIY (), pCPU->getRegSP (), pCPU->getRegPC (),
		     pCPU->getRegI (), pCPU->getRegR ());
	pJSON->Append (Part);
	Part.Format ("\"im\":%u,\"iff1\":%u,\"iff2\":%u,\"halt\":%u,\"wz\":%u,\"rom48\":%u,",
		     (unsigned) pCPU->getIM (), pCPU->isIFF1 () ? 1 : 0, pCPU->isIFF2 () ? 1 : 0,
		     pCPU->isHalted () ? 1 : 0, pCPU->getMemPtr (), IsROM48 (pMem) ? 1 : 0);
	pJSON->Append (Part);

	// por qué ha parado (1 punto de parada, 2 paso, 3 hasta aquí), si el
	// cuadro está a medias, el banco del PC y los puntos de parada
	Part.Format ("\"why\":%u,\"open\":%u,\"pcb\":%d,\"bp\":[", m_Debug.GetReason (),
		     m_pSpectrum->IsFrameOpen () ? 1 : 0, CSpectrum::DebugBankOf (pCPU->getRegPC (), m_pSpectrum));
	pJSON->Append (Part);
	for (unsigned i = 0; i < m_Debug.GetBreakCount (); i++)
	{
		Part.Format ("%s[%u,%d]", i > 0 ? "," : "", m_Debug.GetBreakAddress (i), m_Debug.GetBreakBank (i));
		pJSON->Append (Part);
	}
	pJSON->Append ("],");

	// qué hay en cada trozo de 16 KB, y los puertos de paginación
	pJSON->Append ("\"pg\":[");
	for (unsigned nSlot = 0; nSlot < 4; nSlot++)
	{
		const u8 *pPage = pMem->ReadPage (nSlot);
		int nBank = pMem->RAMBankOf (pPage);
		if (nBank >= 0)
		{
			Part.Format ("%s\"r%d%s\"", nSlot > 0 ? "," : "", nBank, pPage == pMem->GetScreenPage () ? "s" : "");
		}
		else if (nSlot == 0 && pMem->ReadChunk (0) != pPage)
		{
			Part.Format ("\"x\"");			// (otra cosa encima: divMMC, Multiface...)
		}
		else
		{
			Part.Format ("%s\"o%u\"", nSlot > 0 ? "," : "", nSlot == 0 ? pMem->GetROMNumber () : 0);
		}
		pJSON->Append (Part);
	}
	pJSON->Append ("],");
	TCodeModel Code = pMem->GetCodeModel ();
	Part.Format ("\"nb\":%u,", Code == CodeModel128K || Code == CodeModelPlus3 ? pMem->GetRAMBanks () : 0);
	pJSON->Append (Part);
	if (Code == CodeModel128K || Code == CodeModelPlus3)
	{
		Part.Format ("\"p7\":%u,", pMem->GetPort7FFD ());
		pJSON->Append (Part);
		if (Code == CodeModelPlus3 || ModelHas (m_pSpectrum->GetModel (), MODEL_SCORPION))
		{
			Part.Format ("\"p1\":%u,", pMem->GetPort1FFD ());
			pJSON->Append (Part);
		}
	}

	// el código alrededor del PC (el desensamblado lo hace la página)
	u16 nPC = pCPU->getRegPC ();
	u16 nCode = (u16) (nPC - 48);
	Part.Format ("\"ca\":%u,\"cb\":\"", nCode);
	pJSON->Append (Part);
	AppendHex (pJSON, pMem, nCode, 208);

	// la pila: 16 valores, cada uno con los 3 bytes de antes de esa dirección
	// (para ver si es la vuelta de un CALL o de un RST)
	pJSON->Append ("\",\"st\":[");
	u16 nSP = pCPU->getRegSP ();
	for (unsigned i = 0; i < 16; i++)
	{
		u16 nAddr = (u16) (nSP + 2 * i);
		u16 nValue = pMem->Read (nAddr) | (pMem->Read ((u16) (nAddr + 1)) << 8);
		Part.Format ("%s[%u,%u,\"", i > 0 ? "," : "", nAddr, nValue);
		pJSON->Append (Part);
		AppendHex (pJSON, pMem, (u16) (nValue - 3), 3);
		pJSON->Append ("\"]");
	}
	pJSON->Append ("]}");
	return TRUE;
}

// nCount bytes desde nAddress, como los ve la CPU (nBank < 0) o de un banco
// de RAM (nAddress dentro de él). Devuelve los leídos
unsigned CKernel::DebugRead (unsigned nAddress, int nBank, u8 *pBuffer, unsigned nCount)
{
	if (IsZX81Active () || IsRealZX81Active ())
	{
		return 0;
	}
	const CMemory *pMem = m_pSpectrum->GetMemory ();
	if (nBank >= 0)
	{
		if ((unsigned) nBank >= pMem->GetRAMBanks ())
		{
			return 0;
		}
		const u8 *pBank = pMem->Bank ((unsigned) nBank);
		for (unsigned i = 0; i < nCount; i++)
		{
			pBuffer[i] = pBank[(nAddress + i) & 0x3FFF];
		}
		return nCount;
	}
	for (unsigned i = 0; i < nCount; i++)
	{
		pBuffer[i] = pMem->Read ((u16) (nAddress + i));
	}
	return nCount;
}

// "dirección[:banco]" en hexadecimal (banco en decimal; sin él, -1)
static boolean ParseBreak (const char *p, u16 *pAddress, int *pBank)
{
	unsigned nAddress = 0, nDigits = 0;
	for (; *p != '\0' && *p != ':'; p++, nDigits++)
	{
		char c = *p;
		unsigned v = c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10
			   : c >= 'a' && c <= 'f' ? c - 'a' + 10 : 16;
		if (v > 15 || nDigits >= 4)
		{
			return FALSE;
		}
		nAddress = nAddress * 16 + v;
	}
	*pBank = -1;
	if (*p == ':')
	{
		int nBank = 0;
		for (p++; *p >= '0' && *p <= '9'; p++)
		{
			nBank = nBank * 10 + (*p - '0');
		}
		*pBank = nBank;
	}
	*pAddress = (u16) nAddress;
	return nDigits > 0;
}

// pause, run, frame, step, over, out, to:<dir>, bp+:<dir>[:banco], bp-:...,
// bpclear
void CKernel::DebugCommand (const char *pCommand)
{
	if (IsZX81Active () || IsRealZX81Active ())
	{
		return;
	}
	const Z80 *pCPU = m_pSpectrum->GetCPU ();
	u16 nAddress;
	int nBank;
	boolean bStopped = m_bPaused && !m_Menu.IsOpen ();
	CDebugControl::TMode Mode = CDebugControl::ModeNone;
	u16 nTarget = 0;

	if (strcmp (pCommand, "pause") == 0)
	{
		m_bPaused = TRUE;
		return;
	}
	if (strcmp (pCommand, "frame") == 0)
	{
		if (bStopped)
		{
			m_Debug.ClearReason ();
			m_bDebugFrame = TRUE;		// (el bucle hace un cuadro y vuelve a la pausa)
		}
		return;
	}
	if (strncmp (pCommand, "bp+:", 4) == 0 && ParseBreak (pCommand + 4, &nAddress, &nBank))
	{
		m_Debug.AddBreak (nAddress, nBank);
		return;
	}
	if (strncmp (pCommand, "bp-:", 4) == 0 && ParseBreak (pCommand + 4, &nAddress, &nBank))
	{
		m_Debug.RemoveBreak (nAddress, nBank);
		return;
	}
	if (strcmp (pCommand, "bpclear") == 0)
	{
		m_Debug.ClearBreaks ();
		return;
	}

	if (strcmp (pCommand, "run") == 0)
	{
		Mode = CDebugControl::ModeNone;
	}
	else if (strcmp (pCommand, "step") == 0)
	{
		Mode = CDebugControl::ModeStep;
	}
	else if (strcmp (pCommand, "over") == 0)
	{
		Mode = CDebugControl::ModeOver;
	}
	else if (strcmp (pCommand, "out") == 0)
	{
		Mode = CDebugControl::ModeOut;
	}
	else if (strncmp (pCommand, "to:", 3) == 0 && ParseBreak (pCommand + 3, &nAddress, &nBank))
	{
		Mode = CDebugControl::ModeTo;
		nTarget = nAddress;
	}
	else
	{
		return;
	}
	if (Mode != CDebugControl::ModeNone && !bStopped)
	{
		return;				// (paso a paso, solo en pausa)
	}
	m_Debug.Start (Mode, pCPU->getRegPC (), pCPU->getRegSP (), nTarget, CSpectrum::DebugRead, m_pSpectrum);
	m_bPaused = FALSE;
	m_nNextFrameTime = 0;
}

// Para la web (webserver.h)
boolean CKernel::WebDebugState (CString *pJSON, void *pParam)
{
	return ((CKernel *) pParam)->DebugState (pJSON);
}

unsigned CKernel::WebDebugRead (unsigned nAddress, int nBank, u8 *pBuffer, unsigned nCount, void *pParam)
{
	return ((CKernel *) pParam)->DebugRead (nAddress, nBank, pBuffer, nCount);
}

void CKernel::WebDebugCommand (const char *pCommand, void *pParam)
{
	((CKernel *) pParam)->DebugCommand (pCommand);
}
