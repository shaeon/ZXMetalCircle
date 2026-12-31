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
static boolean IsROM48 (const CDebugTarget *pTarget)
{
	static const u8 Start[] = {0xF3, 0xAF, 0x11, 0xFF, 0xFF, 0xC3, 0xCB, 0x11};
	static const u8 KeyInput[] = {0xFD, 0xCB, 0x02, 0x5E};	// 10A8 KEY-INPUT
	for (unsigned i = 0; i < sizeof Start; i++)
	{
		if (pTarget->DebugPeek ((u16) i) != Start[i])
		{
			return FALSE;
		}
	}
	for (unsigned i = 0; i < sizeof KeyInput; i++)
	{
		if (pTarget->DebugPeek ((u16) (0x10A8 + i)) != KeyInput[i])
		{
			return FALSE;
		}
	}
	return TRUE;
}

// La ROM «mejorada» del ZX81 (ediciones 2 y 3, y la de la ZX81+, que cambia
// unos saltos pero deja las rutinas donde estaban): los nombres de
// romlabels81.cpp. La primera edición tiene casi todo corrido.
static boolean IsROM81 (const CDebugTarget *pTarget)
{
	static const struct
	{
		u16 nAddress;
		u8 Bytes[6];
		unsigned nCount;
	}
	Check[] =
	{
		{0x0002, {0x01, 0xFF, 0x7F, 0xC3}, 4},		// START: LD BC,$7FFF / JP (RAM-CHECK)
		{0x0029, {0x9D, 0x19}, 2},				// JP CALCULATE ($199D; en la 1.ª, $199C)
		{0x0300, {0x46, 0x0F}, 2},
		{0x03A9, {0x55, 0x0F}, 2},
		{0x1915, {0x00, 0xB0, 0x00, 0x31, 0x00, 0x30}, 6},	// stk-zero, stk-one...
	};
	for (const auto &C : Check)
	{
		for (unsigned i = 0; i < C.nCount; i++)
		{
			if (pTarget->DebugPeek ((u16) (C.nAddress + i)) != C.Bytes[i])
			{
				return FALSE;
			}
		}
	}
	return TRUE;
}

static void AppendHex (CString *pOut, const CDebugTarget *pTarget, u16 nAddress, unsigned nCount)	// (como la CPU)
{
	static const char Digits[] = "0123456789ABCDEF";
	char Buf[2 * 256 + 1];
	unsigned n = 0;
	for (unsigned i = 0; i < nCount && n + 2 < sizeof Buf; i++)
	{
		u8 b = pTarget->DebugPeek ((u16) (nAddress + i));
		Buf[n++] = Digits[b >> 4];
		Buf[n++] = Digits[b & 15];
	}
	Buf[n] = '\0';
	pOut->Append (Buf);
}

boolean CKernel::DebugState (CString *pJSON)
{
	CDebugTarget *pTarget = DebugTarget ();
	if (pTarget == 0)
	{
		return FALSE;
	}
	const Z80Regs *pCPU = pTarget->DebugCPU ();
	CString Part;

	*pJSON = "{";
	Part.Format ("\"m\":\"%s\",\"p\":%u,\"f\":%u,\"t\":%d,\"ft\":%u,\"lw\":%u,\"si2\":%u,",
		     pTarget->DebugModelName (), m_bPaused || m_Menu.IsOpen () ? 1 : 0, pTarget->DebugFrameCount (),
		     pTarget->DebugTstate (), pTarget->DebugFrameTstates (), pTarget->DebugLineTstates (),
		     m_Debug.IsSkipInterrupts () ? 1 : 0);
	pJSON->Append (Part);
	Part.Format ("\"r\":{\"AF\":%u,\"BC\":%u,\"DE\":%u,\"HL\":%u,\"AF'\":%u,\"BC'\":%u,\"DE'\":%u,\"HL'\":%u,"
		     "\"IX\":%u,\"IY\":%u,\"SP\":%u,\"PC\":%u,\"I\":%u,\"R\":%u},",
		     pCPU->getRegAF (), pCPU->getRegBC (), pCPU->getRegDE (), pCPU->getRegHL (),
		     pCPU->getRegAFx (), pCPU->getRegBCx (), pCPU->getRegDEx (), pCPU->getRegHLx (),
		     pCPU->getRegIX (), pCPU->getRegIY (), pCPU->getRegSP (), pCPU->getRegPC (),
		     pCPU->getRegI (), pCPU->getRegR ());
	pJSON->Append (Part);
	Part.Format ("\"im\":%u,\"iff1\":%u,\"iff2\":%u,\"halt\":%u,\"wz\":%u,\"rom48\":%u,\"rom81\":%u,",
		     (unsigned) pCPU->getIM (), pCPU->isIFF1 () ? 1 : 0, pCPU->isIFF2 () ? 1 : 0,
		     pCPU->isHalted () ? 1 : 0, pCPU->getMemPtr (), IsROM48 (pTarget) ? 1 : 0, IsROM81 (pTarget) ? 1 : 0);
	pJSON->Append (Part);

	// por qué ha parado (1 punto de parada, 2 paso, 3 hasta aquí, 4
	// vigilancia, 5 línea del cuadro), si el cuadro está a medias, el banco
	// del PC, dónde empieza el papel y los puntos de parada ([dirección,
	// banco, condición, cada, veces])
	char Cond[32];
	Part.Format ("\"why\":%u,\"open\":%u,\"pcb\":%d,\"fsb\":%d,\"bp\":[", m_Debug.GetReason (),
		     pTarget->DebugIsFrameOpen () ? 1 : 0, pTarget->DebugBank (pCPU->getRegPC ()),
		     pTarget->DebugFirstPaperTstate ());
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
		Part.Format ("%s[%u,%u,%u,%u,%u,%u,\"%s\"]", i > 0 ? "," : "", E.nPort, E.nIn, E.nOut, E.nValue, E.nPC,
			     E.nLastKind, E.pName != 0 ? E.pName : "");
		pJSON->Append (Part);
	}
	pJSON->Append ("],");

	// lo propio de la máquina: paginación, AY, ZX81... (CDebugTarget::DebugJSON)
	{
		char Buf[256];
		pTarget->DebugJSON (Buf, sizeof Buf);
		pJSON->Append (Buf);
	}
	if (m_Debug.IsTraceOn () && (m_bPaused || m_Menu.IsOpen ()))
	{
		pJSON->Append ("\"tr\":[");
		for (unsigned i = 0; i < m_Debug.GetTraceCount (); i++)
		{
			u16 a = m_Debug.GetTrace (i);
			Part.Format ("%s[%u,\"%02X%02X%02X%02X\"]", i > 0 ? "," : "", a, pTarget->DebugPeek (a),
				     pTarget->DebugPeek ((u16) (a + 1)), pTarget->DebugPeek ((u16) (a + 2)),
				     pTarget->DebugPeek ((u16) (a + 3)));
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
	// pantalla] (CDebugTarget::DebugRegions)
	pJSON->Append ("\"pg\":[");
	TDebugRegion Regions[64];
	unsigned nRegions = pTarget->DebugRegions (Regions, 64);
	for (unsigned i = 0; i < nRegions; i++)
	{
		const TDebugRegion &R = Regions[i];
		Part.Format ("%s[%u,%u,\"%s\",%d,%u,%u]", i > 0 ? "," : "", R.nFrom, R.nSize, R.pKind, R.n,
			     R.bReadOnly ? 1 : 0, R.bScreen ? 1 : 0);
		pJSON->Append (Part);
	}
	pJSON->Append ("],");

	// el código alrededor del PC (el desensamblado lo hace la página)
	u16 nPC = pCPU->getRegPC ();
	u16 nCode = (u16) (nPC - 48);
	Part.Format ("\"ca\":%u,\"cb\":\"", nCode);
	pJSON->Append (Part);
	AppendHex (pJSON, pTarget, nCode, 208);

	// la pila: 16 valores, cada uno con los 3 bytes de antes de esa dirección
	// (para ver si es la vuelta de un CALL o de un RST)
	pJSON->Append ("\",\"st\":[");
	u16 nSP = pCPU->getRegSP ();
	for (unsigned i = 0; i < 16; i++)
	{
		u16 nAddr = (u16) (nSP + 2 * i);
		u16 nValue = pTarget->DebugPeek (nAddr) | (pTarget->DebugPeek ((u16) (nAddr + 1)) << 8);
		Part.Format ("%s[%u,%u,\"", i > 0 ? "," : "", nAddr, nValue);
		pJSON->Append (Part);
		AppendHex (pJSON, pTarget, (u16) (nValue - 3), 3);
		pJSON->Append ("\"]");
	}
	pJSON->Append ("]}");
	return TRUE;
}

// nCount bytes desde nAddress, como los ve la CPU (nBank < 0) o de un banco
// de RAM (nAddress dentro de él). Devuelve los leídos
unsigned CKernel::DebugRead (unsigned nAddress, int nBank, int nPlane, u8 *pBuffer, unsigned nCount)
{
	const CDebugTarget *pTarget = DebugTarget ();
	if (pTarget == 0)
	{
		return 0;
	}
	if (nPlane >= 0)
	{
		// Spec256: el byte de ese plano de color
		if (nBank >= 0 && (unsigned) nBank >= pTarget->DebugBankCount ())
		{
			return 0;
		}
		for (unsigned i = 0; i < nCount; i++)
		{
			pBuffer[i] = pTarget->DebugPlanePeek ((unsigned) nPlane, nBank, (u16) (nAddress + i));
		}
		return nCount;
	}
	if (nBank >= 0)
	{
		if ((unsigned) nBank >= pTarget->DebugBankCount ())
		{
			return 0;
		}
		for (unsigned i = 0; i < nCount; i++)
		{
			pBuffer[i] = pTarget->DebugBankPeek ((unsigned) nBank, (u16) ((nAddress + i) & 0x3FFF));
		}
		return nCount;
	}
	for (unsigned i = 0; i < nCount; i++)
	{
		pBuffer[i] = pTarget->DebugPeek ((u16) (nAddress + i));
	}
	return nCount;
}

// El objetivo del depurador: la máquina que corre (0: ninguna; el ZX81+ del
// cartucho es un 128K que emula un ZX81: no se depura)
CDebugTarget *CKernel::DebugTarget (void)
{
	if (IsRealZX81Active ())
	{
		return m_pZX81Machine;
	}
	if (IsJupiterAceActive ())
	{
		return m_pJupiterAce;
	}
	if (IsSAMActive ())
	{
		return m_pSAM;
	}
	if (IsZX81Active ())
	{
		return 0;
	}
	return m_pSpectrum;
}

// Cada acceso, al depurador solo si quiere verlos (vigilancias, mapa,
// puertos); en las dos máquinas (la que no corre, no hace nada)
void CKernel::UpdateDebugHooks (void)
{
	CDebugControl *pWatch = m_Debug.NeedsAccess () ? &m_Debug : 0;
	m_pSpectrum->DebugWatch (pWatch);
	if (m_pZX81Machine != 0)
	{
		m_pZX81Machine->DebugWatch (pWatch);
	}
	if (m_pJupiterAce != 0)
	{
		m_pJupiterAce->DebugWatch (pWatch);
	}
	if (m_pSAM != 0)
	{
		m_pSAM->DebugWatch (pWatch);
	}
}

// ¿El depurador ha dejado el cuadro a medias en la máquina que corre?
boolean CKernel::DebugFrameOpen (void) const
{
	if (m_pMachine == m_pSpectrum)
	{
		return m_pSpectrum->IsFrameOpen ();
	}
	if (IsJupiterAceActive ())
	{
		return m_pJupiterAce->DebugIsFrameOpen ();
	}
	if (IsSAMActive ())
	{
		return m_pSAM->DebugIsFrameOpen ();
	}
	return m_pZX81Machine != 0 && m_pMachine == m_pZX81Machine && m_pZX81Machine->DebugIsFrameOpen ();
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
	CDebugTarget *pTarget = DebugTarget ();
	if (pTarget == 0)
	{
		return FALSE;
	}
	Z80Regs *pCPU = pTarget->DebugCPUWrite ();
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
	CDebugTarget *pTarget = DebugTarget ();
	if (pTarget == 0)
	{
		return FALSE;
	}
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
		pTarget->DebugPoke ((u16) (nAddress + i), nBankArg, Data[i]);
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
	CDebugTarget *pTarget = DebugTarget ();
	if (pTarget == 0)
	{
		return;
	}
	const Z80Regs *pCPU = pTarget->DebugCPU ();
	u16 nAddress;
	int nBank;
	boolean bStopped = m_bPaused && !m_Menu.IsOpen ();
	CDebugControl::TMode Mode = CDebugControl::ModeNone;
	u16 nTarget = 0;

	if (strcmp (pCommand, "pause") == 0)
	{
		if (!m_bPaused)
		{
			m_bPaused = TRUE;
			if (!DebugFrameOpen ())
			{
				DebugPauseAfterInterrupt ();	// (entre dos cuadros: justo en la INT)
			}
		}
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
		UpdateDebugHooks ();
		return;
	}
	if (strcmp (pCommand, "si:1") == 0 || strcmp (pCommand, "si:0") == 0)
	{
		m_Debug.SetSkipInterrupts (pCommand[3] == '1');	// paso sin entrar en las interrupciones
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
		UpdateDebugHooks ();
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
	m_Debug.Start (Mode, pCPU->getRegPC (), pCPU->getRegSP (), nTarget, CDebugTarget::Peek, pTarget);
	m_bPaused = FALSE;
	m_nNextFrameTime = 0;
}

// «Paso sin interrupciones» también al pausar y al avanzar un cuadro: los dos
// paran entre dos cuadros, que es justo cuando se acepta la INT del cuadro
// siguiente (en un 48K esperando en un HALT, siempre en 0038). Si la CPU
// está en la primera instrucción de la rutina, sigue hasta que vuelve y para
// allí (si no vuelve en dos cuadros, para donde esté)
boolean CKernel::DebugPauseAfterInterrupt (void)
{
	CDebugTarget *pTarget = DebugTarget ();
	if (pTarget == 0 || !m_Debug.IsSkipInterrupts ())
	{
		return FALSE;
	}
	const Z80Regs *pCPU = pTarget->DebugCPU ();
	u16 nReturn;
	if (!CDebugControl::JustInterrupted (pCPU->getRegPC (), pCPU->getRegSP (), pCPU->isIFF1 (), pCPU->isIFF2 (),
					     pCPU->getIM () == Z80::IM2 ? 2 : 1, pCPU->getRegI (),
					     CDebugTarget::Peek, pTarget, &nReturn))
	{
		return FALSE;
	}
	m_Debug.StartIntReturn (nReturn, pCPU->getRegSP (), CDebugTarget::Peek, pTarget);
	m_bPaused = FALSE;
	m_nNextFrameTime = 0;
	m_nIntReturnFrames = 2;
	return TRUE;
}

// Para la web (webserver.h)
// Las llama la tarea de la web: la máquina puede estar a mitad de un cuadro, en
// su núcleo; se espera a que acabe
boolean CKernel::WebDebugState (CString *pJSON, void *pParam)
{
	((CKernel *) pParam)->WaitMachineIdle ();
	return ((CKernel *) pParam)->DebugState (pJSON);
}

unsigned CKernel::WebDebugRead (unsigned nAddress, int nBank, int nPlane, u8 *pBuffer, unsigned nCount, void *pParam)
{
	((CKernel *) pParam)->WaitMachineIdle ();
	return ((CKernel *) pParam)->DebugRead (nAddress, nBank, nPlane, pBuffer, nCount);
}

unsigned CKernel::WebDebugScreen (u8 *pBuffer, unsigned nSize, void *pParam)
{
	((CKernel *) pParam)->WaitMachineIdle ();
	CKernel *pThis = (CKernel *) pParam;
	CDebugTarget *pTarget = pThis->DebugTarget ();
	if (pTarget == 0 || !pThis->m_bPaused)		// (solo en pausa: con la emulación en marcha cambia sola)
	{
		return 0;
	}
	return pTarget->DebugScreen (pBuffer, nSize);
}

// Los nombres del programa (las palabras del Forth del Ace): un objeto JSON
unsigned CKernel::WebDebugLabels (u8 *pBuffer, unsigned nSize, void *pParam)
{
	((CKernel *) pParam)->WaitMachineIdle ();
	CDebugTarget *pTarget = ((CKernel *) pParam)->DebugTarget ();
	unsigned n = pTarget != 0 ? pTarget->DebugLabels ((char *) pBuffer, nSize) : 0;
	if (n == 0 && nSize >= 2)
	{
		memcpy (pBuffer, "{}", 2);
		n = 2;
	}
	return n;
}

unsigned CKernel::WebDebugHeat (u8 *pBuffer, unsigned nSize, void *pParam)
{
	((CKernel *) pParam)->WaitMachineIdle ();
	return ((CKernel *) pParam)->m_Debug.GetHeat (pBuffer, nSize);
}

void CKernel::WebDebugCommand (const char *pCommand, void *pParam)
{
	((CKernel *) pParam)->WaitMachineIdle ();
	((CKernel *) pParam)->DebugCommand (pCommand);
}
