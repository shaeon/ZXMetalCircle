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
// de romlabels.cpp valen solo con ella (vista como la CPU: con la divMMC o el
// Multiface encima, no)
static boolean IsROM48 (CSpectrum *pSpectrum)
{
	static const u8 Start[] = {0xF3, 0xAF, 0x11, 0xFF, 0xFF, 0xC3, 0xCB, 0x11};
	static const u8 KeyInput[] = {0xFD, 0xCB, 0x02, 0x5E};	// 10A8 KEY-INPUT
	for (unsigned i = 0; i < sizeof Start; i++)
	{
		if (CSpectrum::DebugRead ((u16) i, pSpectrum) != Start[i])
		{
			return FALSE;
		}
	}
	for (unsigned i = 0; i < sizeof KeyInput; i++)
	{
		if (CSpectrum::DebugRead ((u16) (0x10A8 + i), pSpectrum) != KeyInput[i])
		{
			return FALSE;
		}
	}
	return TRUE;
}

static void AppendHex (CString *pOut, CSpectrum *pSpectrum, u16 nAddress, unsigned nCount)	// (como la CPU)
{
	static const char Digits[] = "0123456789ABCDEF";
	char Buf[2 * 256 + 1];
	unsigned n = 0;
	for (unsigned i = 0; i < nCount && n + 2 < sizeof Buf; i++)
	{
		u8 b = CSpectrum::DebugRead ((u16) (nAddress + i), pSpectrum);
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
		     pTiming->pName, m_bPaused || m_Menu.IsOpen () ? 1 : 0, m_pSpectrum->GetFrameCount (),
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
		     pCPU->isHalted () ? 1 : 0, pCPU->getMemPtr (), IsROM48 (m_pSpectrum) ? 1 : 0);
	pJSON->Append (Part);

	// por qué ha parado (1 punto de parada, 2 paso, 3 hasta aquí, 4
	// vigilancia, 5 línea del cuadro), si el cuadro está a medias, el banco
	// del PC, dónde empieza el papel y los puntos de parada ([dirección,
	// banco, condición, cada, veces])
	char Cond[32];
	Part.Format ("\"why\":%u,\"open\":%u,\"pcb\":%d,\"fsb\":%d,\"bp\":[", m_Debug.GetReason (),
		     m_pSpectrum->IsFrameOpen () ? 1 : 0, CSpectrum::DebugBankOf (pCPU->getRegPC (), m_pSpectrum),
		     pTiming->nFirstScrByte);
	pJSON->Append (Part);
	for (unsigned i = 0; i < m_Debug.GetBreakCount (); i++)
	{
		CDebugControl::FormatCondition (m_Debug.GetBreakCondition (i), Cond, sizeof Cond);
		Part.Format ("%s[%u,%d,\"%s\",%u,%u]", i > 0 ? "," : "", m_Debug.GetBreakAddress (i), m_Debug.GetBreakBank (i),
			     Cond, m_Debug.GetBreakEvery (i), m_Debug.GetBreakHits (i));
		pJSON->Append (Part);
	}
	pJSON->Append ("],");

	// las vigilancias ([qué, desde, hasta, máscara, condición, cada, veces])
	// y la que ha hecho parar ([qué, dirección o puerto, valor, PC de la
	// instrucción])
	pJSON->Append ("\"wp\":[");
	for (unsigned i = 0; i < m_Debug.GetWatchCount (); i++)
	{
		CDebugControl::FormatCondition (m_Debug.GetWatchCondition (i), Cond, sizeof Cond);
		Part.Format ("%s[%u,%u,%u,%u,\"%s\",%u,%u]", i > 0 ? "," : "", m_Debug.GetWatchKind (i), m_Debug.GetWatchFrom (i),
			     m_Debug.GetWatchTo (i), m_Debug.GetWatchMask (i), Cond, m_Debug.GetWatchEvery (i), m_Debug.GetWatchHits (i));
		pJSON->Append (Part);
	}
	pJSON->Append ("],");

	// las líneas del cuadro (t-states), la que ha hecho parar y el historial
	// (en pausa: [dirección, sus 4 bytes], de la más antigua a la de ahora)
	pJSON->Append ("\"rs\":[");
	for (unsigned i = 0; i < m_Debug.GetRasterCount (); i++)
	{
		Part.Format ("%s%u", i > 0 ? "," : "", m_Debug.GetRasterTstate (i));
		pJSON->Append (Part);
	}
	Part.Format ("],\"rh\":%u,\"tron\":%u,\"heat\":%u,\"hacc\":%u,\"pl\":%u,\"plf\":%u,", m_Debug.GetRasterHit (),
		     m_Debug.IsTraceOn () ? 1 : 0, m_Debug.IsHeatOn () ? 1 : 0, m_Debug.IsHeatAccumulate () ? 1 : 0,
		     m_Debug.IsPortLogOn () ? 1 : 0, m_Debug.IsPortLogFull () ? 1 : 0);
	pJSON->Append (Part);

	// los puertos usados: [puerto, entradas, salidas, último valor, PC, último (4 E / 8 S)]
	pJSON->Append ("\"ports\":[");
	for (unsigned i = 0; i < m_Debug.GetPortCount (); i++)
	{
		const CDebugControl::TPortEntry &E = m_Debug.GetPort (i);
		Part.Format ("%s[%u,%u,%u,%u,%u,%u]", i > 0 ? "," : "", E.nPort, E.nIn, E.nOut, E.nValue, E.nPC, E.nLastKind);
		pJSON->Append (Part);
	}
	pJSON->Append ("],");

	// el AY (y el segundo de la TurboSound): sus 16 registros, el elegido, el
	// reloj y cuál es el activo
	if (m_pSpectrum->HasAY ())
	{
		pJSON->Append ("\"ay\":[");
		for (unsigned nChip = 0; nChip < (m_pSpectrum->HasTurboSound () ? 2U : 1U); nChip++)
		{
			const CAY8912 *pAY = nChip == 0 ? m_pSpectrum->GetAY () : m_pSpectrum->GetAY2 ();
			Part.Format ("%s[\"", nChip > 0 ? "," : "");
			pJSON->Append (Part);
			for (unsigned r = 0; r < 16; r++)
			{
				Part.Format ("%02X", pAY->GetRegister (r));
				pJSON->Append (Part);
			}
			Part.Format ("\",%u]", pAY->GetAddressLatch ());
			pJSON->Append (Part);
		}
		Part.Format ("],\"ayc\":%u,\"ayk\":%u,", pTiming->nClockFreq / 2,
			     m_pSpectrum->HasTurboSound () ? m_pSpectrum->GetTurboSoundChip () : 0);
		pJSON->Append (Part);
	}
	if (m_Debug.IsTraceOn () && (m_bPaused || m_Menu.IsOpen ()))
	{
		pJSON->Append ("\"tr\":[");
		for (unsigned i = 0; i < m_Debug.GetTraceCount (); i++)
		{
			u16 a = m_Debug.GetTrace (i);
			Part.Format ("%s[%u,\"%02X%02X%02X%02X\"]", i > 0 ? "," : "", a, CSpectrum::DebugRead (a, m_pSpectrum),
				     CSpectrum::DebugRead ((u16) (a + 1), m_pSpectrum), CSpectrum::DebugRead ((u16) (a + 2), m_pSpectrum),
				     CSpectrum::DebugRead ((u16) (a + 3), m_pSpectrum));
			pJSON->Append (Part);
		}
		pJSON->Append ("],");
	}
	if (m_Debug.GetReason () == 4)
	{
		Part.Format ("\"hit\":[%u,%u,%u,%u],", m_Debug.GetHitKind (), m_Debug.GetHitAddress (),
			     m_Debug.GetHitValue (), m_Debug.GetHitPC ());
		pJSON->Append (Part);
	}

	// qué ve la CPU en cada zona: [desde, bytes, qué, número, solo lectura,
	// pantalla] (CSpectrum::DebugRegions), y los puertos de paginación
	pJSON->Append ("\"pg\":[");
	CSpectrum::TDebugRegion Regions[16];
	unsigned nRegions = m_pSpectrum->DebugRegions (Regions, 16);
	for (unsigned i = 0; i < nRegions; i++)
	{
		const CSpectrum::TDebugRegion &R = Regions[i];
		Part.Format ("%s[%u,%u,\"%s\",%d,%u,%u]", i > 0 ? "," : "", R.nFrom, R.nSize, R.pKind, R.n,
			     R.bReadOnly ? 1 : 0, R.bScreen ? 1 : 0);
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
	AppendHex (pJSON, m_pSpectrum, nCode, 208);

	// la pila: 16 valores, cada uno con los 3 bytes de antes de esa dirección
	// (para ver si es la vuelta de un CALL o de un RST)
	pJSON->Append ("\",\"st\":[");
	u16 nSP = pCPU->getRegSP ();
	for (unsigned i = 0; i < 16; i++)
	{
		u16 nAddr = (u16) (nSP + 2 * i);
		u16 nValue = CSpectrum::DebugRead (nAddr, m_pSpectrum) | (CSpectrum::DebugRead ((u16) (nAddr + 1), m_pSpectrum) << 8);
		Part.Format ("%s[%u,%u,\"", i > 0 ? "," : "", nAddr, nValue);
		pJSON->Append (Part);
		AppendHex (pJSON, m_pSpectrum, (u16) (nValue - 3), 3);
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
		pBuffer[i] = CSpectrum::DebugRead ((u16) (nAddress + i), m_pSpectrum);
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
		p++;
		if (*p >= '0' && *p <= '9')
		{
			int nBank = 0;
			for (; *p >= '0' && *p <= '9'; p++)
			{
				nBank = nBank * 10 + (*p - '0');
			}
			*pBank = nBank;
		}
		else
		{
			// lo que tapa la memoria (TDebugBankCode): 0066:mf, 0000:div...
			static const struct { const char *pName; int nCode; } Names[] =
			{
				{"mf", DebugBankMF}, {"div", DebugBankDiv}, {"trdos", DebugBankTRDOS}, {"if1", DebugBankIF1},
				{"if2", DebugBankIF2}, {"snet", DebugBankSnet}, {"lec", DebugBankLEC}, {"dock", DebugBankDock},
				{"exrom", DebugBankEXROM}
			};
			unsigned i = 0;
			while (i < sizeof Names / sizeof Names[0] && strcasecmp (p, Names[i].pName) != 0)
			{
				i++;
			}
			if (i == sizeof Names / sizeof Names[0])
			{
				return FALSE;
			}
			*pBank = Names[i].nCode;
		}
	}
	*pAddress = (u16) nAddress;
	return nDigits > 0;
}

// Un número en hexadecimal de hasta nMax cifras; deja p tras él
static boolean ParseHex (const char **pp, unsigned nMax, unsigned *pValue)
{
	const char *p = *pp;
	unsigned nValue = 0, nDigits = 0;
	for (;; p++, nDigits++)
	{
		char c = *p;
		unsigned v = c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10
			   : c >= 'a' && c <= 'f' ? c - 'a' + 10 : 16;
		if (v > 15)
		{
			break;
		}
		if (nDigits >= nMax)
		{
			return FALSE;
		}
		nValue = nValue * 16 + v;
	}
	*pp = p;
	*pValue = nValue;
	return nDigits > 0;
}

// w+:<qué>:<desde>[-<hasta>] (memoria) o w+:<qué>:<puerto>[&<máscara>]
static boolean ParseWatch (const char *p, unsigned *pKind, u16 *pFrom, u16 *pTo, u16 *pMask)
{
	unsigned nKind = 0, nFrom, nTo, nMask = 0xFFFF;
	for (; *p >= '0' && *p <= '9'; p++)
	{
		nKind = nKind * 10 + (*p - '0');
	}
	if (*p++ != ':' || !ParseHex (&p, 4, &nFrom))
	{
		return FALSE;
	}
	nTo = nFrom;
	if (*p == '-' && (p++, !ParseHex (&p, 4, &nTo)))
	{
		return FALSE;
	}
	if (*p == '&' && (p++, !ParseHex (&p, 4, &nMask)))
	{
		return FALSE;
	}
	*pKind = nKind;
	*pFrom = (u16) nFrom;
	*pTo = (u16) nTo;
	*pMask = (u16) nMask;
	return *p == '\0';
}

// r:<registro>=<valor>: cambiar un registro (en pausa)
boolean CKernel::DebugSetRegister (const char *p)
{
	char Name[4];
	unsigned n = 0;
	for (; *p != '\0' && *p != '=' && n < sizeof Name - 1; p++)
	{
		Name[n++] = *p;
	}
	Name[n] = '\0';
	unsigned v;
	if (*p++ != '=' || !ParseHex (&p, 4, &v) || *p != '\0')
	{
		return FALSE;
	}
	Z80 *pCPU = m_pSpectrum->GetCPUForDebug ();
	static const char *Names[] = {"AF", "BC", "DE", "HL", "AF'", "BC'", "DE'", "HL'", "IX", "IY", "SP", "PC", "I", "R"};
	unsigned i = 0;
	while (i < sizeof Names / sizeof Names[0] && strcmp (Name, Names[i]) != 0)
	{
		i++;
	}
	u16 w = (u16) v;
	switch (i)
	{
	case 0:		pCPU->setRegAF (w);	break;
	case 1:		pCPU->setRegBC (w);	break;
	case 2:		pCPU->setRegDE (w);	break;
	case 3:		pCPU->setRegHL (w);	break;
	case 4:		pCPU->setRegAFx (w);	break;
	case 5:		pCPU->setRegBCx (w);	break;
	case 6:		pCPU->setRegDEx (w);	break;
	case 7:		pCPU->setRegHLx (w);	break;
	case 8:		pCPU->setRegIX (w);	break;
	case 9:		pCPU->setRegIY (w);	break;
	case 10:	pCPU->setRegSP (w);	break;
	case 11:	pCPU->setRegPC (w);	pCPU->setHalted (false);	break;
	case 12:	pCPU->setRegI ((u8) w);	break;
	case 13:	pCPU->setRegR ((u8) w);	break;
	default:	return FALSE;
	}
	return TRUE;
}

// m:<dirección>[:<banco>]=<bytes en hexadecimal>: escribir en la memoria
boolean CKernel::DebugSetMemory (const char *p)
{
	unsigned nAddress, nBank = 0;
	if (!ParseHex (&p, 4, &nAddress))
	{
		return FALSE;
	}
	int nBankArg = -1;
	if (*p == ':')
	{
		for (p++; *p >= '0' && *p <= '9'; p++)
		{
			nBank = nBank * 10 + (*p - '0');
		}
		nBankArg = (int) nBank;
	}
	if (*p++ != '=')
	{
		return FALSE;
	}
	u8 Data[32];
	unsigned nCount = 0;
	while (*p != '\0' && nCount < sizeof Data)
	{
		unsigned v;
		const char *q = p;
		if (!ParseHex (&q, 2, &v) || q != p + 2)
		{
			return FALSE;
		}
		Data[nCount++] = (u8) v;
		p = q;
	}
	for (unsigned i = 0; i < nCount; i++)
	{
		m_pSpectrum->DebugWrite ((u16) (nAddress + i), nBankArg, Data[i]);
	}
	return nCount > 0;
}

// «...|<condición>|<cada>»: lo de antes de la primera «|» a pMain, y la
// condición y cada cuántas veces (vacías: ninguna y todas)
static boolean SplitExtras (const char *pCommand, char *pMain, unsigned nSize, TDebugCondition *pCond,
			    unsigned *pEvery)
{
	unsigned n = 0;
	while (pCommand[n] != '\0' && pCommand[n] != '|' && n + 1 < nSize)
	{
		pMain[n] = pCommand[n];
		n++;
	}
	pMain[n] = '\0';
	const char *p = pCommand + n;
	char Cond[40];
	unsigned c = 0;
	if (*p == '|')
	{
		for (p++; *p != '\0' && *p != '|' && c + 1 < sizeof Cond; p++)
		{
			Cond[c++] = *p;
		}
	}
	Cond[c] = '\0';
	*pEvery = 0;
	if (*p == '|')
	{
		for (p++; *p >= '0' && *p <= '9'; p++)
		{
			*pEvery = *pEvery * 10 + (*p - '0');
		}
	}
	return CDebugControl::ParseCondition (Cond, pCond);
}

// pause, run, frame, step, over, out, to:<dir>, bp+:<dir>[:banco][|cond|cada],
// bp-:..., bpclear, w+:...[|cond|cada], w-:<n>, wclear, rs+:<t-state>,
// rs-:<n>, tr:0|1, r:<registro>=<valor>, m:<dir>[:banco]=<bytes>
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
	char Main[48];
	TDebugCondition Cond;
	unsigned nEvery;
	if (   strncmp (pCommand, "bp+:", 4) == 0
	    && SplitExtras (pCommand + 4, Main, sizeof Main, &Cond, &nEvery)
	    && ParseBreak (Main, &nAddress, &nBank))
	{
		m_Debug.AddBreak (nAddress, nBank, &Cond, nEvery);
		return;
	}
	if (strncmp (pCommand, "rs+:", 4) == 0 || strncmp (pCommand, "rs-:", 4) == 0)
	{
		unsigned n = 0;
		for (const char *p = pCommand + 4; *p >= '0' && *p <= '9'; p++)
		{
			n = n * 10 + (*p - '0');
		}
		if (pCommand[2] == '+')
		{
			m_Debug.AddRaster (n);
		}
		else
		{
			m_Debug.RemoveRaster (n);
		}
		return;
	}
	// el mapa de memoria y los puertos usados
	if (   strncmp (pCommand, "heat", 4) == 0 || strncmp (pCommand, "hacc:", 5) == 0
	    || strncmp (pCommand, "ports", 5) == 0)
	{
		if (strcmp (pCommand, "heat:1") == 0 || strcmp (pCommand, "heat:0") == 0)
		{
			m_Debug.SetHeat (pCommand[5] == '1');
		}
		else if (strcmp (pCommand, "heatclr") == 0)
		{
			m_Debug.ClearHeat ();
		}
		else if (strcmp (pCommand, "hacc:1") == 0 || strcmp (pCommand, "hacc:0") == 0)
		{
			m_Debug.SetHeatAccumulate (pCommand[5] == '1');
		}
		else if (strcmp (pCommand, "ports:1") == 0 || strcmp (pCommand, "ports:0") == 0)
		{
			m_Debug.SetPortLog (pCommand[6] == '1');
		}
		else if (strcmp (pCommand, "portsclr") == 0)
		{
			m_Debug.ClearPortLog ();
		}
		m_pSpectrum->SetWatch (m_Debug.NeedsAccess () ? &m_Debug : 0);
		return;
	}
	if (strcmp (pCommand, "tr:1") == 0 || strcmp (pCommand, "tr:0") == 0)
	{
		m_Debug.SetTrace (pCommand[3] == '1');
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
	if (strncmp (pCommand, "w+:", 3) == 0 || strncmp (pCommand, "w-:", 3) == 0 || strcmp (pCommand, "wclear") == 0)
	{
		unsigned nKind;
		u16 nFrom, nTo, nMask;
		if (   pCommand[1] == '+' && SplitExtras (pCommand + 3, Main, sizeof Main, &Cond, &nEvery)
		    && ParseWatch (Main, &nKind, &nFrom, &nTo, &nMask))
		{
			m_Debug.AddWatch (nKind, nFrom, nTo, nMask, &Cond, nEvery);
		}
		else if (pCommand[1] == '-')
		{
			unsigned n = 0;
			for (const char *p = pCommand + 3; *p >= '0' && *p <= '9'; p++)
			{
				n = n * 10 + (*p - '0');
			}
			m_Debug.RemoveWatch (n);
		}
		else if (pCommand[1] == 'c')
		{
			m_Debug.ClearWatches ();
		}
		m_pSpectrum->SetWatch (m_Debug.NeedsAccess () ? &m_Debug : 0);
		return;
	}
	if (strncmp (pCommand, "r:", 2) == 0 || strncmp (pCommand, "m:", 2) == 0)
	{
		if (bStopped)			// (solo en pausa)
		{
			if (pCommand[0] == 'r')
			{
				DebugSetRegister (pCommand + 2);
			}
			else
			{
				DebugSetMemory (pCommand + 2);
			}
		}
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

unsigned CKernel::WebDebugHeat (u8 *pBuffer, unsigned nSize, void *pParam)
{
	return ((CKernel *) pParam)->m_Debug.GetHeat (pBuffer, nSize);
}

void CKernel::WebDebugCommand (const char *pCommand, void *pParam)
{
	((CKernel *) pParam)->DebugCommand (pCommand);
}
