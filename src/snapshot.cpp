//
// snapshot.cpp
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "snapshot.h"
#include "i18n.h"
#include "inflate.h"
#include <circle/util.h>

static inline u16 Word (const u8 *p)	{ return p[0] | (p[1] << 8); }
static inline u32 DWord (const u8 *p)	{ return p[0] | (p[1] << 8) | (p[2] << 16) | ((u32) p[3] << 24); }
static inline void PutWord (u8 *p, u16 n)	{ p[0] = n & 0xFF; p[1] = n >> 8; }
static inline void PutDWord (u8 *p, u32 n)	{ p[0] = n; p[1] = n >> 8; p[2] = n >> 16; p[3] = n >> 24; }

static inline boolean Is48 (TModel Model)
{
	return MachineTiming[Model].CodeModel == CodeModel48K;
}

static boolean HasExtension (const char *pName, const char *pExt)
{
	size_t nLen = strlen (pName);
	size_t nExtLen = strlen (pExt);
	return nLen > nExtLen && strcasecmp (pName + nLen - nExtLen, pExt) == 0;
}

const char *CSnapshot::Load (CSpectrum *pSpectrum, const u8 *pData, unsigned nSize,
			     const char *pFileName)
{
	if (HasExtension (pFileName, ".sna"))	return LoadSNA (pSpectrum, pData, nSize);
	if (HasExtension (pFileName, ".z80"))	return LoadZ80 (pSpectrum, pData, nSize);
	if (HasExtension (pFileName, ".szx"))	return LoadSZX (pSpectrum, pData, nSize);
	if (HasExtension (pFileName, ".sp"))	return LoadSP (pSpectrum, pData, nSize);

	return N_("Formato de snapshot desconocido");
}

void CSnapshot::SetModel (CSpectrum *pSpectrum, TModel Model)
{
	const TModel RequestedModel = Model;	// el del snapshot
	// un snapshot de +3 cargado en el +3e se queda en el +3e (mismo hardware)
	if (Model == ModelPlus3 && pSpectrum->m_Model == ModelPlus3E)
	{
		Model = ModelPlus3E;
	}
	// y uno de 128K en el 128K español, en el español (los formatos no lo
	// distinguen: se graba como 128K)
	if (Model == Model128K && pSpectrum->m_Model == Model128KEs)
	{
		Model = Model128KEs;
	}
	// y uno de 48K en el Spectrum+ español, el Inves o el TC2048, en él (es lo
	// que se quiere probar; el español se graba como 48K)
	if (   Model == Model48K
	    && (pSpectrum->m_Model == Model48KEs || pSpectrum->m_Model == ModelInves || pSpectrum->m_Model == ModelTC2048))
	{
		Model = pSpectrum->m_Model;
	}
	// y uno del TC2068 en el UK2086, en él (los formatos no lo distinguen: se
	// graba como TC2068, con su ROM en el .SZX)
	if (Model == ModelTC2068 && pSpectrum->m_Model == ModelUK2086)
	{
		Model = ModelUK2086;
	}
	// y uno de 128K en el Pentagon o el Scorpion, en él (es lo que se quiere
	// probar: la mayoría de los .SNA de 128K rusos son de Pentagon)
	if (Model == Model128K && ModelHas (pSpectrum->m_Model, MODEL_PENTAGON | MODEL_SCORPION))
	{
		Model = pSpectrum->m_Model;
	}
	// y uno del Pentagon 128 en el 512 o el 1024, en él (le caben; el 1024, en
	// su modo 128K, abajo)
	if (Model == ModelPentagon && ModelHas (pSpectrum->m_Model, MODEL_P512))
	{
		Model = pSpectrum->m_Model;
	}
	// uno del Pentagon o el Scorpion sin su ROM, en el 128K
	if (ModelHas (Model, MODEL_PENTAGON | MODEL_SCORPION) && !pSpectrum->IsModelAvailable (Model))
	{
		Model = Model128K;	// (el del 512 pierde lo de encima de los 128 KB)
	}
	// uno del TC2048 sin su ROM, en el 48K (sus modos de vídeo se pierden)
	if (Model == ModelTC2048 && !pSpectrum->IsModelAvailable (ModelTC2048))
	{
		Model = Model48K;
	}

	pSpectrum->m_IF2.m_bInserted = FALSE;	// el snapshot trae su propia memoria
	pSpectrum->m_Dock.Eject ();		// (y el .SZX, su .DCK si lo tenía)
	pSpectrum->m_bBuiltInDock = FALSE;
	pSpectrum->SetModel (Model);		// incluye reset (y pone el «Cartucho Spectrum», si está elegido)
	pSpectrum->UnpageMultiface ();
	pSpectrum->m_Beta.Unpage ();		// (el reset con la Gluk la deja puesta; el snapshot dice)

	// un snapshot de 128K o del Pentagon 128 en el 1024: en el modo 128K del
	// EFF7 (el bit 5 del 7FFD bloquea, como en el que lo grabó)
	if (Model == ModelPentagon1024 && RequestedModel != ModelPentagon1024)
	{
		pSpectrum->m_Mem.SetPortEFF7 (0x04);
	}

	// El reset deja paginada la Spectranet para que arranque su firmware; el
	// snapshot sigue donde estaba, con la ROM del Spectrum (si no, sus llamadas
	// a la ROM, como KEY-SCAN, acaban en la de la Spectranet)
	pSpectrum->m_Snet.Unpage ();
}

// .SZX con su cartucho: el «Cartucho Spectrum» que puso SetModel, fuera
void CSnapshot::ClearBuiltInDock (CSpectrum *pSpectrum)
{
	if (pSpectrum->m_bBuiltInDock)
	{
		pSpectrum->m_Dock.Eject ();
		pSpectrum->m_bBuiltInDock = FALSE;
	}
}

void CSnapshot::Finish (CSpectrum *pSpectrum)
{
	u8 nIssueMask = (pSpectrum->m_bIssue2 && pSpectrum->m_pTiming->CodeModel == CodeModel48K) ? 0x18 : 0x10;
	pSpectrum->m_bEarOut = (pSpectrum->m_nPortFE & nIssueMask) != 0;
	pSpectrum->DockChanged ();		// (el cartucho del .SZX)
	pSpectrum->UpdatePaging ();
	pSpectrum->m_Audio.Reset ();
	pSpectrum->m_Audio.SetCovox (pSpectrum->m_nCovoxValue);		// (los DAC siguen como estaban)
	for (unsigned i = 0; i < 4; i++)
	{
		pSpectrum->m_Audio.SetSoundrive (i, pSpectrum->m_SoundriveValue[i]);
	}
	pSpectrum->m_Audio.SetSpecDrum (pSpectrum->m_nSpecDrumValue);
	pSpectrum->m_CPU.setHalted (false);
	pSpectrum->m_CPU.setPendingEI (false);
	pSpectrum->m_CPU.setNMI (false);
}

////////////////////////////////////////////////////////////////////////////////
// .SP (Pedro Gimeno: emulador «Spectrum» y VgaSpec). Solo 16K y 48K.
//
//   0  "SP"			 20  DE'
//   2  longitud del bloque	 22  HL'
//   4  dirección del bloque	 24  AF'
//   6  BC			 26  R
//   8  DE			 27  I
//  10  HL			 28  SP
//  12  AF (F, A)		 30  PC
//  14  IX			 32  0
//  16  IY			 34  borde
//  18  BC'			 35  0
//				 36  estado: bit 0 IFF1, 1 IM2 (si no, IM1), 2 IFF2,
//				     3 reservado (IM0 en algunas versiones), 4
//				     interrupción pendiente, 5 fase del parpadeo
//  38  la memoria: "longitud" bytes desde "dirección" (49152 desde 16384, o
//      16384 desde 16384 en un 16K). Con longitud y dirección a 0, una ROM de
//      16 KB y después los 48 KB de RAM (un programa con su propia ROM): la
//      ROM va como cartucho del Interface 2, que ocupa el mismo sitio, así
//      que se quita con F11 o al cambiar de modelo, como un cartucho.
//
// El bit 3 no se mira: la documentación del propio emulador lo da por
// reservado (ESPectrum tampoco lo usa). La interrupción pendiente no hace falta:
// el primer cuadro tras cargar empieza con la interrupción. La fase del
// parpadeo no se guarda en ningún otro formato y no se nota.

#define SP_HEADER_SIZE	38

const char *CSnapshot::LoadSP (CSpectrum *p, const u8 *pData, unsigned nSize)
{
	if (nSize < SP_HEADER_SIZE || pData[0] != 'S' || pData[1] != 'P')
	{
		return N_("Snapshot no válido");
	}

	unsigned nLength = Word (pData + 2);
	unsigned nStart = Word (pData + 4);
	boolean bROM = nLength == 0 && nStart == 0;
	if (bROM)
	{
		nStart = 0x4000;
		nLength = 0xC000;
		if (nSize != SP_HEADER_SIZE + 0x4000 + nLength)
		{
			return N_("Snapshot no válido");
		}
	}
	else if (   nLength == 0 || nStart < 0x4000 || nStart + nLength > 0x10000
		 || nSize < SP_HEADER_SIZE + nLength)
	{
		return N_("Snapshot no válido");
	}

	// 16K si el bloque cabe entero en los primeros 16 KB de RAM
	SetModel (p, nStart + nLength <= 0x8000 ? Model16K : Model48K);

	const u8 *pMem = pData + SP_HEADER_SIZE;
	if (bROM)
	{
		memcpy (p->m_IF2.m_ROM, pMem, 0x4000);	// (SetModel ha quitado el cartucho)
		p->m_IF2.m_bInserted = TRUE;
		pMem += 0x4000;
	}
	for (unsigned i = 0; i < nLength; i++)
	{
		unsigned nAddress = nStart + i;		// 0x4000-0xFFFF
		static const unsigned Banks[4] = {0, 5, 2, 0};
		p->m_Mem.m_RAM[Banks[nAddress >> 14]][nAddress & 0x3FFF] = pMem[i];
	}

	Z80Regs &CPU = p->m_CPU;
	CPU.setRegBC (Word (pData + 6));
	CPU.setRegDE (Word (pData + 8));
	CPU.setRegHL (Word (pData + 10));
	CPU.setRegAF (Word (pData + 12));
	CPU.setRegIX (Word (pData + 14));
	CPU.setRegIY (Word (pData + 16));
	CPU.setRegBCx (Word (pData + 18));
	CPU.setRegDEx (Word (pData + 20));
	CPU.setRegHLx (Word (pData + 22));
	CPU.setRegAFx (Word (pData + 24));
	CPU.setRegR (pData[26]);
	CPU.setRegI (pData[27]);
	CPU.setRegSP (Word (pData + 28));
	CPU.setRegPC (Word (pData + 30));
	p->m_nPortFE = pData[34] & 0x07;

	u16 nStatus = Word (pData + 36);
	CPU.setIFF1 ((nStatus & 0x01) != 0);
	CPU.setIFF2 ((nStatus & 0x04) != 0);
	CPU.setIM ((nStatus & 0x02) ? Z80::IM2 : Z80::IM1);

	p->m_Mem.m_nPort7FFD = 0;
	Finish (p);

	return 0;
}

////////////////////////////////////////////////////////////////////////////////
// .SNA

const char *CSnapshot::LoadSNA (CSpectrum *p, const u8 *pData, unsigned nSize)
{
	boolean b128K;
	if (nSize == 49179)
	{
		b128K = FALSE;
	}
	else if (nSize == 131103 || nSize == 147487)
	{
		b128K = TRUE;
	}
	else
	{
		return N_("Tamaño de .SNA no válido");
	}

	if (b128K)
	{
		// En un +2A se queda en +2A; en otro caso, 128K
		SetModel (p, (p->m_Model == ModelPlus2A || p->m_Model == ModelPlus2 || p->m_Model == ModelPlus3
			      || p->m_Model == ModelPlus3E)
			     ? p->m_Model : Model128K);
	}
	else
	{
		SetModel (p, Model48K);
	}

	Z80Regs &CPU = p->m_CPU;
	CPU.setRegI (pData[0]);
	CPU.setRegHLx (Word (pData + 1));
	CPU.setRegDEx (Word (pData + 3));
	CPU.setRegBCx (Word (pData + 5));
	CPU.setRegAFx (Word (pData + 7));
	CPU.setRegHL (Word (pData + 9));
	CPU.setRegDE (Word (pData + 11));
	CPU.setRegBC (Word (pData + 13));
	CPU.setRegIY (Word (pData + 15));
	CPU.setRegIX (Word (pData + 17));
	CPU.setIFF2 ((pData[19] & 0x04) != 0);
	CPU.setIFF1 ((pData[19] & 0x04) != 0);
	CPU.setRegR (pData[20]);
	CPU.setRegAF (Word (pData + 21));
	CPU.setRegSP (Word (pData + 23));
	switch (pData[25] & 3)
	{
	case 0:  CPU.setIM (Z80::IM0); break;
	case 1:  CPU.setIM (Z80::IM1); break;
	default: CPU.setIM (Z80::IM2); break;
	}
	p->m_nPortFE = pData[26] & 0x07;

	const u8 *pRAM = pData + 27;

	if (!b128K)
	{
		memcpy (p->m_Mem.m_RAM[5], pRAM, 0x4000);
		memcpy (p->m_Mem.m_RAM[2], pRAM + 0x4000, 0x4000);
		memcpy (p->m_Mem.m_RAM[0], pRAM + 0x8000, 0x4000);

		// El PC está en la pila
		u16 nSP = CPU.getRegSP ();
		u8 nLow = 0, nHigh = 0;
		if (nSP >= 0x4000)
		{
			nLow = p->m_Mem.m_RAM[nSP < 0x8000 ? 5 : (nSP < 0xC000 ? 2 : 0)][nSP & 0x3FFF];
		}
		u16 nSP1 = nSP + 1;
		if (nSP1 >= 0x4000)
		{
			nHigh = p->m_Mem.m_RAM[nSP1 < 0x8000 ? 5 : (nSP1 < 0xC000 ? 2 : 0)][nSP1 & 0x3FFF];
		}
		CPU.setRegPC (nLow | (nHigh << 8));
		CPU.setRegSP (nSP + 2);

		p->m_Mem.m_nPort7FFD = 0;
	}
	else
	{
		const u8 *pExtra = pData + 27 + 0xC000;
		CPU.setRegPC (Word (pExtra));
		p->m_Mem.m_nPort7FFD = pExtra[2];
		// pExtra[3]: TR-DOS paginado (con el Beta 128 del Pentagon)
		if (pExtra[3] != 0 && p->m_Beta.IsConnected ())
		{
			p->m_Beta.Page ();	// (Finish recalcula las páginas)
		}

		unsigned nPaged = p->m_Mem.m_nPort7FFD & 0x07;
		memcpy (p->m_Mem.m_RAM[5], pRAM, 0x4000);
		memcpy (p->m_Mem.m_RAM[2], pRAM + 0x4000, 0x4000);
		memcpy (p->m_Mem.m_RAM[nPaged], pRAM + 0x8000, 0x4000);

		const u8 *pBank = pExtra + 4;
		for (unsigned nBank = 0; nBank < 8; nBank++)
		{
			if (nBank == 2 || nBank == 5 || nBank == nPaged)
			{
				continue;
			}
			memcpy (p->m_Mem.m_RAM[nBank], pBank, 0x4000);
			pBank += 0x4000;
		}
	}

	p->m_nTstates = 0;
	Finish (p);

	return 0;
}

////////////////////////////////////////////////////////////////////////////////
// .Z80

boolean CSnapshot::DecompressZ80 (const u8 *pIn, unsigned nInSize, u8 *pOut, unsigned nOutSize,
				  boolean bEndMarker)
{
	unsigned i = 0, o = 0;
	while (i < nInSize && o < nOutSize)
	{
		if (   bEndMarker && i + 3 < nInSize
		    && pIn[i] == 0x00 && pIn[i + 1] == 0xED && pIn[i + 2] == 0xED && pIn[i + 3] == 0x00)
		{
			break;
		}

		if (i + 3 < nInSize && pIn[i] == 0xED && pIn[i + 1] == 0xED)
		{
			unsigned nCount = pIn[i + 2];
			u8 nByte = pIn[i + 3];
			i += 4;
			while (nCount-- && o < nOutSize)
			{
				pOut[o++] = nByte;
			}
		}
		else
		{
			pOut[o++] = pIn[i++];
		}
	}

	return o == nOutSize;
}

unsigned CSnapshot::CompressZ80 (const u8 *pIn, unsigned nInSize, u8 *pOut, unsigned nOutSize)
{
	unsigned i = 0, o = 0;
	while (i < nInSize)
	{
		u8 nByte = pIn[i];
		unsigned nRun = 1;
		while (i + nRun < nInSize && pIn[i + nRun] == nByte && nRun < 255)
		{
			nRun++;
		}

		if (nRun >= 5 || (nByte == 0xED && nRun >= 2))
		{
			if (o + 4 > nOutSize) return 0;
			pOut[o++] = 0xED;
			pOut[o++] = 0xED;
			pOut[o++] = nRun;
			pOut[o++] = nByte;
			i += nRun;
		}
		else if (nByte == 0xED)
		{
			// tras un ED suelto, el byte siguiente va siempre literal
			if (o + 2 > nOutSize) return 0;
			pOut[o++] = 0xED;
			i++;
			if (i < nInSize)
			{
				pOut[o++] = pIn[i++];
			}
		}
		else
		{
			if (o + 1 > nOutSize) return 0;
			pOut[o++] = nByte;
			i++;
		}
	}

	return o;
}

const char *CSnapshot::LoadZ80 (CSpectrum *p, const u8 *pData, unsigned nSize)
{
	if (nSize < 30)
	{
		return N_("Fichero .Z80 demasiado corto");
	}

	u8 nFlags1 = pData[12] == 0xFF ? 1 : pData[12];
	u16 nPC = Word (pData + 6);
	boolean bV1 = nPC != 0;

	TModel Model = Model48K;
	unsigned nHeaderLen = 30;
	u8 n7FFD = 0, n1FFD = 0, nSCLD = 0, nHSR = 0;
	unsigned nTstates = 0;
	boolean bHasTstates = FALSE;
	boolean bAY = FALSE;
	boolean bAY48 = FALSE;

	if (!bV1)
	{
		if (nSize < 32)
		{
			return N_("Fichero .Z80 truncado");
		}

		unsigned nExtra = Word (pData + 30);
		nHeaderLen = 32 + nExtra;
		if (nSize < nHeaderLen || nExtra < 23)
		{
			return N_("Fichero .Z80 truncado");
		}

		nPC = Word (pData + 32);
		u8 nHardware = pData[34];
		boolean bV2 = nExtra == 23;

		if (bV2)
		{
			if (nHardware <= 1)		Model = Model48K;
			else if (nHardware == 3 || nHardware == 4)	Model = Model128K;
			else return N_("Hardware del .Z80 no soportado");
		}
		else
		{
			switch (nHardware)
			{
			case 0: case 1: case 3:		Model = Model48K;	break;
			case 4: case 5: case 6:		Model = Model128K;	break;
			case 9:				Model = ModelPentagon;	break;
			case 10:			Model = ModelScorpion;	break;
			case 12:			Model = ModelPlus2;	break;
			case 7: case 8:			Model = ModelPlus3;	break;
			case 13:			Model = ModelPlus2A;	break;
			case 14:			Model = ModelTC2048;	break;
			case 15:			Model = ModelTC2068;	break;
			case 128:			Model = ModelTS2068;	break;
			default: return N_("Hardware del .Z80 no soportado");
			}
		}

		// bit 7 del byte 37: hardware modificado (48K -> 16K, 128K -> +2)
		if (pData[37] & 0x80)
		{
			if (Model == Model48K)		Model = Model16K;
			else if (Model == Model128K)	Model = ModelPlus2;
		}

		n7FFD = pData[35];
		bAY = !Is48 (Model);
		// bit 2 del byte 37: AY en un 48K (una interfaz con los puertos del
		// 128K, como el Melodik)
		bAY48 = Is48 (Model) && (pData[37] & 0x04) != 0;
		if (!bV2 && (nHardware == 14 || nHardware == 15 || nHardware == 128))
		{
			nSCLD = pData[36];	// Timex: el último OUT al puerto FF (en
		}				// los demás, 0xFF es el Interface 1 paginado)
		if (!bV2 && (nHardware == 15 || nHardware == 128))
		{
			nHSR = pData[35];	// TC2068: el F4 (en los demás, el 7FFD)
		}

		if (!bV2)
		{
			// contador de t-states (esquema de Fuse)
			unsigned nLow = Word (pData + 55);
			unsigned nHigh = pData[57];
			unsigned nFrame = MachineTiming[Model].nTstatesFrame;
			unsigned nQuarter = nFrame / 4;
			int nT = (int) ((((nHigh + 1) % 4) + 1) * nQuarter) - (int) (nLow + 1);
			if (nT >= 0 && (unsigned) nT < nFrame)
			{
				nTstates = nT;
				bHasTstates = TRUE;
			}

			if (nExtra >= 55)
			{
				n1FFD = pData[86];
			}
		}
	}

	SetModel (p, Model);
	if (bAY48 && CSpectrum::AYInterfaceFits (p->m_Model))
	{
		p->SetAYInterface (TRUE);	// el kernel lo ve (SyncSetting)
		bAY = TRUE;
	}

	Z80Regs &CPU = p->m_CPU;
	CPU.setRegA (pData[0]);
	CPU.setFlags (pData[1]);
	CPU.setRegBC (Word (pData + 2));
	CPU.setRegHL (Word (pData + 4));
	CPU.setRegPC (nPC);
	CPU.setRegSP (Word (pData + 8));
	CPU.setRegI (pData[10]);
	CPU.setRegR ((pData[11] & 0x7F) | ((nFlags1 & 0x01) << 7));
	p->m_nPortFE = (nFlags1 >> 1) & 0x07;
	CPU.setRegDE (Word (pData + 13));
	CPU.setRegBCx (Word (pData + 15));
	CPU.setRegDEx (Word (pData + 17));
	CPU.setRegHLx (Word (pData + 19));
	CPU.setRegAFx ((pData[21] << 8) | pData[22]);
	CPU.setRegIY (Word (pData + 23));
	CPU.setRegIX (Word (pData + 25));
	CPU.setIFF1 (pData[27] != 0);
	CPU.setIFF2 (pData[28] != 0);
	p->m_bIssue2 = (pData[29] & 0x04) != 0;		// bit 2: emulación Issue 2
	switch (pData[29] & 3)
	{
	case 0:  CPU.setIM (Z80::IM0); break;
	case 1:  CPU.setIM (Z80::IM1); break;
	default: CPU.setIM (Z80::IM2); break;
	}

	if (bV1)
	{
		const u8 *pMem = pData + 30;
		unsigned nMemSize = nSize - 30;
		static u8 Buffer[0xC000];

		if (nFlags1 & 0x20)
		{
			if (!DecompressZ80 (pMem, nMemSize, Buffer, sizeof Buffer, TRUE))
			{
				return N_("Datos del .Z80 corruptos");
			}
		}
		else
		{
			if (nMemSize < sizeof Buffer)
			{
				return N_("Fichero .Z80 truncado");
			}
			memcpy (Buffer, pMem, sizeof Buffer);
		}

		memcpy (p->m_Mem.m_RAM[5], Buffer, 0x4000);
		memcpy (p->m_Mem.m_RAM[2], Buffer + 0x4000, 0x4000);
		memcpy (p->m_Mem.m_RAM[0], Buffer + 0x8000, 0x4000);
	}
	else
	{
		unsigned nPos = nHeaderLen;
		while (nPos + 3 <= nSize)
		{
			unsigned nLen = Word (pData + nPos);
			u8 nPage = pData[nPos + 2];
			nPos += 3;

			boolean bCompressed = nLen != 0xFFFF;
			if (!bCompressed)
			{
				nLen = 0x4000;
			}
			if (nPos + nLen > nSize)
			{
				return N_("Fichero .Z80 truncado");
			}

			int nBank = -1;
			if (Is48 (Model))
			{
				if (nPage == 4)		nBank = 2;
				else if (nPage == 5)	nBank = 0;
				else if (nPage == 8)	nBank = 5;
			}
			else if (nPage >= 3 && nPage < 3 + (Model == ModelScorpion ? 16 : 8))
			{
				nBank = nPage - 3;
			}

			if (nBank >= 0)
			{
				if (bCompressed)
				{
					if (!DecompressZ80 (pData + nPos, nLen, p->m_Mem.m_RAM[nBank], 0x4000, FALSE))
					{
						return N_("Datos del .Z80 corruptos");
					}
				}
				else
				{
					memcpy (p->m_Mem.m_RAM[nBank], pData + nPos, 0x4000);
				}
			}

			nPos += nLen;
		}

		if (!Is48 (Model))
		{
			p->m_Mem.m_nPort7FFD = n7FFD;
			if (MachineTiming[Model].CodeModel == CodeModelPlus3 || Model == ModelScorpion)
			{
				p->m_Mem.m_nPort1FFD = n1FFD;	// (en el Pentagon 1024 se queda el EFF7 de SetModel)
			}
		}

		if (bAY && nHeaderLen >= 55)
		{
			for (unsigned nReg = 0; nReg < 16; nReg++)
			{
				p->m_AY.SetAddressLatch (nReg);
				p->m_AY.WriteRegister (pData[39 + nReg]);
			}
			p->m_AY.SetAddressLatch (pData[38]);
		}
	}

	p->SetSCLD (nSCLD, nHSR);	// (solo en los Timex; el F4, en el TC2068)
	p->m_nTstates = bHasTstates ? nTstates : 0;
	Finish (p);

	return 0;
}

unsigned CSnapshot::SaveZ80 (CSpectrum *p, u8 *pBuffer, unsigned nBufferSize)
{
	if (ModelHas (p->m_Model, MODEL_P512) || p->m_Mem.IsTKMEM ())
	{
		return 0;		// el .z80 no tiene sitio para los 512 KB ni 1 MB (va en .SZX)
	}
	const unsigned nExtra =    MachineTiming[p->m_Model].CodeModel == CodeModelPlus3
				|| p->m_Model == ModelScorpion ? 55 : 54;	// (con el 1FFD, como Fuse)
	const unsigned nHeaderLen = 32 + nExtra;
	if (nBufferSize < nHeaderLen)
	{
		return 0;
	}

	memset (pBuffer, 0, nHeaderLen);
	Z80Regs &CPU = p->m_CPU;

	pBuffer[0] = CPU.getRegA ();
	pBuffer[1] = CPU.getFlags ();
	PutWord (pBuffer + 2, CPU.getRegBC ());
	PutWord (pBuffer + 4, CPU.getRegHL ());
	PutWord (pBuffer + 6, 0);			// PC = 0 -> versión 2/3
	PutWord (pBuffer + 8, CPU.getRegSP ());
	pBuffer[10] = CPU.getRegI ();
	pBuffer[11] = CPU.getRegR () & 0x7F;
	pBuffer[12] = ((CPU.getRegR () >> 7) & 0x01) | ((p->m_nPortFE & 0x07) << 1);
	PutWord (pBuffer + 13, CPU.getRegDE ());
	PutWord (pBuffer + 15, CPU.getRegBCx ());
	PutWord (pBuffer + 17, CPU.getRegDEx ());
	PutWord (pBuffer + 19, CPU.getRegHLx ());
	pBuffer[21] = CPU.getRegAFx () >> 8;
	pBuffer[22] = CPU.getRegAFx () & 0xFF;
	PutWord (pBuffer + 23, CPU.getRegIY ());
	PutWord (pBuffer + 25, CPU.getRegIX ());
	pBuffer[27] = CPU.isIFF1 () ? 1 : 0;
	pBuffer[28] = CPU.isIFF2 () ? 1 : 0;
	pBuffer[29] = (CPU.getIM () == Z80::IM0 ? 0 : (CPU.getIM () == Z80::IM1 ? 1 : 2))
		      | (p->m_bIssue2 ? 0x04 : 0);

	PutWord (pBuffer + 30, nExtra);
	PutWord (pBuffer + 32, CPU.getRegPC ());
	switch (p->m_Model)
	{
	case Model48K:
	case Model48KEs:
	case ModelInves:
	case ModelTK90X:
	case ModelTK95:
	case Model16K:		pBuffer[34] = 0;	break;
	case Model128K:
	case Model128KEs:	pBuffer[34] = 4;	break;
	case ModelPentagon:	pBuffer[34] = 9;	break;
	case ModelScorpion:	pBuffer[34] = 10;	break;
	case ModelPlus2:	pBuffer[34] = 12;	break;
	case ModelPlus2A:	pBuffer[34] = 13;	break;
	case ModelPlus3:
	case ModelPlus3E:	pBuffer[34] = 7;	break;
	case ModelTC2048:	pBuffer[34] = 14;	break;
	case ModelTC2068:	pBuffer[34] = 15;	break;	// (el .DCK no cabe: F8 graba en SZX)
	case ModelUK2086:	pBuffer[34] = 15;	break;	// (como el TC2068)
	case ModelTS2068:	pBuffer[34] = 128;	break;
	default:					break;
	}
	pBuffer[35] = Is48 (p->m_Model) ? (p->m_bTimexDock ? p->m_nHSR : 0) : p->m_Mem.m_nPort7FFD;
	pBuffer[36] = p->m_bTimex ? p->m_nSCLD : 0;	// Timex: el último OUT al puerto FF
	pBuffer[37] = 0x03 | (p->m_bAY ? 0x04 : 0)
		      | (p->m_Model == Model16K ? 0x80 : 0);	// 16K: 48K con hardware modificado
	pBuffer[38] = p->m_AY.GetAddressLatch ();
	for (unsigned nReg = 0; nReg < 16; nReg++)
	{
		pBuffer[39 + nReg] = p->m_AY.GetRegister (nReg);
	}

	// contador de t-states (esquema de Fuse)
	unsigned nQuarter = p->m_pTiming->nTstatesFrame / 4;
	unsigned nT = p->m_nTstates >= 0 ? (unsigned) p->m_nTstates : 0;
	if (nT >= (unsigned) p->m_pTiming->nTstatesFrame)
	{
		nT %= p->m_pTiming->nTstatesFrame;
	}
	PutWord (pBuffer + 55, nQuarter - (nT % nQuarter) - 1);
	pBuffer[57] = (nT / nQuarter + 3) % 4;
	pBuffer[61] = 0xFF;	// 0x0000-0x1FFF es ROM
	pBuffer[62] = 0xFF;	// 0x2000-0x3FFF es ROM
	if (nExtra == 55)
	{
		pBuffer[86] = p->m_Mem.m_nPort1FFD;
	}

	unsigned nPos = nHeaderLen;

	static const u8 Pages48K[3][2] = {{4, 2}, {5, 0}, {8, 5}};	// página .Z80, banco
	unsigned nPages = p->m_Model == Model16K ? 1 : (Is48 (p->m_Model) ? 3 : p->m_Mem.GetRAMBanks ());

	for (unsigned i = 0; i < nPages; i++)
	{
		u8 nPage, nBank;
		if (p->m_Model == Model16K)
		{
			nPage = 8;		// solo 0x4000-0x7FFF
			nBank = 5;
		}
		else if (Is48 (p->m_Model))
		{
			nPage = Pages48K[i][0];
			nBank = Pages48K[i][1];
		}
		else
		{
			nPage = i + 3;
			nBank = i;
		}

		if (nPos + 3 + 0x4000 > nBufferSize)
		{
			return 0;
		}

		unsigned nLen = CompressZ80 (p->m_Mem.m_RAM[nBank], 0x4000, pBuffer + nPos + 3, 0x4000 - 1);
		if (nLen == 0)
		{
			// no merece la pena comprimir
			PutWord (pBuffer + nPos, 0xFFFF);
			memcpy (pBuffer + nPos + 3, p->m_Mem.m_RAM[nBank], 0x4000);
			nLen = 0x4000;
		}
		else
		{
			PutWord (pBuffer + nPos, nLen);
		}
		pBuffer[nPos + 2] = nPage;

		nPos += 3 + nLen;
	}

	return nPos;
}

////////////////////////////////////////////////////////////////////////////////
// .SZX

const char *CSnapshot::LoadSZX (CSpectrum *p, const u8 *pData, unsigned nSize)
{
	if (nSize < 8 || memcmp (pData, "ZXST", 4) != 0)
	{
		return N_("Fichero .SZX no válido");
	}

	TModel Model;
	switch (pData[6])
	{
	case 0:			Model = Model16K;	break;
	case 1:			Model = Model48K;	break;
	case 2:			Model = Model128K;	break;
	case 3:			Model = ModelPlus2;	break;
	case 4:			Model = ModelPlus2A;	break;
	case 5:			Model = ModelPlus3;	break;
	case 7:			Model = ModelPentagon;	break;
	case 10:		Model = ModelScorpion;	break;
	case 13:		Model = ModelPentagon512; break;
	case 14:		Model = ModelPentagon1024; break;
	case 8:			Model = ModelTC2048;	break;
	case 9:			Model = ModelTC2068;	break;
	case 12:		Model = ModelTS2068;	break;
	default:		return N_("Modelo del .SZX no soportado");
	}

	SetModel (p, Model);

	static u8 PageBuffer[0x4000];
	Z80Regs &CPU = p->m_CPU;
	boolean bHaveZ80 = FALSE;

	unsigned nPos = 8;
	while (nPos + 8 <= nSize)
	{
		const u8 *pID = pData + nPos;
		u32 nLen = DWord (pData + nPos + 4);
		const u8 *pBlock = pData + nPos + 8;
		nPos += 8;
		if (nPos + nLen > nSize)
		{
			return N_("Fichero .SZX truncado");
		}

		if (memcmp (pID, "TKMM", 4) == 0 && nLen >= 2)
		{
			// TKMEM-128 (ver SaveSZX): el TK con ella (el kernel lo ve,
			// SyncSetting), antes de los registros y las páginas
			p->m_bTKMEMWanted = TRUE;
			SetModel (p, pBlock[1] == 1 ? ModelTK95 : ModelTK90X);
			p->m_Mem.m_nPort7FFD = pBlock[0];
		}
		else if (memcmp (pID, "Z80R", 4) == 0 && nLen >= 37)
		{
			CPU.setRegAF (Word (pBlock + 0));
			CPU.setRegBC (Word (pBlock + 2));
			CPU.setRegDE (Word (pBlock + 4));
			CPU.setRegHL (Word (pBlock + 6));
			CPU.setRegAFx (Word (pBlock + 8));
			CPU.setRegBCx (Word (pBlock + 10));
			CPU.setRegDEx (Word (pBlock + 12));
			CPU.setRegHLx (Word (pBlock + 14));
			CPU.setRegIX (Word (pBlock + 16));
			CPU.setRegIY (Word (pBlock + 18));
			CPU.setRegSP (Word (pBlock + 20));
			CPU.setRegPC (Word (pBlock + 22));
			CPU.setRegI (pBlock[24]);
			CPU.setRegR (pBlock[25]);
			CPU.setIFF1 (pBlock[26] != 0);
			CPU.setIFF2 (pBlock[27] != 0);
			switch (pBlock[28] & 3)
			{
			case 0:  CPU.setIM (Z80::IM0); break;
			case 1:  CPU.setIM (Z80::IM1); break;
			default: CPU.setIM (Z80::IM2); break;
			}
			u32 nCycles = DWord (pBlock + 29);
			p->m_nTstates = nCycles < (u32) p->m_pTiming->nTstatesFrame ? nCycles : 0;
			if (nLen >= 37)
			{
				CPU.setMemPtr (Word (pBlock + 35));
			}
			bHaveZ80 = TRUE;
		}
		else if (memcmp (pID, "SPCR", 4) == 0 && nLen >= 4)
		{
			p->m_nPortFE = (pBlock[3] & 0x18) | (pBlock[0] & 0x07);
			if (!Is48 (Model))
			{
				p->m_Mem.m_nPort7FFD = pBlock[1];
			}
			if (MachineTiming[Model].CodeModel == CodeModelPlus3 || Model == ModelPentagon1024 || Model == ModelScorpion)
			{
				p->m_Mem.m_nPort1FFD = pBlock[2];	// (en el 1024, el EFF7, como Fuse)
			}
		}
		else if (memcmp (pID, "RAMP", 4) == 0 && nLen >= 3)
		{
			u16 nFlags = Word (pBlock);
			u8 nPage = pBlock[2];
			const u8 *pPageData = pBlock + 3;
			unsigned nDataLen = nLen - 3;

			if (nPage < p->m_Mem.GetRAMBanks ())
			{
				if (nFlags & 0x01)
				{
					if (ZlibInflate (pPageData, nDataLen, PageBuffer, sizeof PageBuffer) != 0x4000)
					{
						return N_("Datos del .SZX corruptos");
					}
					memcpy (p->m_Mem.m_RAM[nPage], PageBuffer, 0x4000);
				}
				else if (nDataLen >= 0x4000)
				{
					memcpy (p->m_Mem.m_RAM[nPage], pPageData, 0x4000);
				}
			}
		}
		else if (   memcmp (pID, "AY\0\0", 4) == 0 && nLen >= 18
			 && (p->m_bAY || ((pBlock[0] & 0x02) && CSpectrum::AYInterfaceFits (p->m_Model))))
		{
			// en un 48K, el bit 1 (ZXSTAYF_128AY): la interfaz con los puertos
			// del 128K
			p->SetAYInterface (p->m_bAYInterface || !p->m_bAY);
			for (unsigned nReg = 0; nReg < 16; nReg++)
			{
				p->m_AY.SetAddressLatch (nReg);
				p->m_AY.WriteRegister (pBlock[2 + nReg]);
			}
			p->m_AY.SetAddressLatch (pBlock[1]);
		}
		else if (   memcmp (pID, "AY2\0", 4) == 0 && nLen >= 18
			 && p->m_bAY && !p->m_bTimexDock)
		{
			// el segundo AY del TurboSound (bloque nuestro; los demás
			// emuladores no lo tienen y se lo saltan): el bit 0, el chip
			// elegido es este
			p->SetTurboSound (TRUE);	// el kernel lo ve (SyncSetting)
			for (unsigned nReg = 0; nReg < 16; nReg++)
			{
				p->m_AY2.SetAddressLatch (nReg);
				p->m_AY2.WriteRegister (pBlock[2 + nReg]);
			}
			p->m_AY2.SetAddressLatch (pBlock[1]);
			p->m_nAYChip = pBlock[0] & 0x01;
		}
		else if (   memcmp (pID, "TSFM", 4) == 0 && nLen >= 1 + 2 * 256
			 && p->m_pAY2 != 0)
		{
			// TurboSound FM (bloque nuestro, después del «AY2»): bit 0, 0xFFFD
			// da el estado; bit 1, el FM parado; y los registros del FM de
			// los dos chips (las notas empiezan sin sonar)
			p->SetTSFM (TRUE);		// el kernel lo ve (SyncSetting)
			p->m_FM.SetRegisters (pBlock + 1, pBlock + 1 + 256);
			p->m_bFMStatus = (pBlock[0] & 0x01) != 0;
			p->m_FM.SetBlocked ((pBlock[0] & 0x02) != 0);
		}
		else if (memcmp (pID, "COVX", 4) == 0 && nLen >= 1 && ModelHas (p->m_Model, MODEL_PENTAGON | MODEL_SCORPION))
		{
			// Covox (Fuse): el valor del DAC; el Pentagon que lo trae lo lleva
			p->SetCovox (TRUE);		// el kernel lo ve (SyncSetting)
			p->m_nCovoxValue = pBlock[0];
			p->m_Audio.SetCovox (pBlock[0]);
		}
		else if (memcmp (pID, "DRUM", 4) == 0 && nLen >= 1 && ModelCanSpecDrum (p->m_Model))
		{
			// SpecDrum (Fuse): el valor del DAC (el kernel lo ve, SyncSetting)
			p->SetSpecDrumModels (p->m_nSpecDrumModels | 1U << p->m_Model);
			p->m_nSpecDrumValue = pBlock[0];
		}
		else if (   memcmp (pID, "SDRV", 4) == 0 && nLen >= 5 && pBlock[0] >= 1 && pBlock[0] <= 2
			 && ModelCanSoundrive (p->m_Model))
		{
			// Soundrive (bloque nuestro): el modo y los cuatro DAC (el
			// kernel ve el modo, SyncSetting)
			p->SetSoundriveModels (p->m_nSoundriveModels | 1U << p->m_Model);
			p->SetSoundriveMode (pBlock[0]);
			for (unsigned i = 0; i < 4; i++)
			{
				p->m_SoundriveValue[i] = pBlock[1 + i];
				p->m_Audio.SetSoundrive (i, pBlock[1 + i]);
			}
		}
		else if (memcmp (pID, "PLTT", 4) == 0 && nLen >= 66 && p->m_ULA.m_bULAplusEnabled)
		{
			// ULAplus: flags (bit 0 = activa), registro actual y 64 colores
			for (unsigned i = 0; i < 64; i++)
			{
				p->m_ULA.SetULAplusColor (i, pBlock[2 + i]);
			}
			p->m_ULA.m_bULAplusActive = (pBlock[0] & 0x01) != 0;
			p->m_ULA.m_bULAplusUsed = TRUE;
			p->m_ULA.m_nULAplusRegister = pBlock[1] & 0x7F;
			if (p->m_ULA.m_nULAplusRegister > 0x40)
			{
				p->m_ULA.m_nULAplusRegister = 0x40;
			}
		}
		else if (   memcmp (pID, "B128", 4) == 0 && nLen >= 10
			 && (p->m_Beta.IsConnected () || (ModelCanBeta (p->m_Model) && p->HasBeta128ROM ())))
		{
			// Beta 128 (como Fuse): flags (bit 2 = TR-DOS paginado), unidades,
			// sistema (0xFF), pista, sector, datos y estado del WD1793. Un
			// 48K o 128K que lo lleva se lo pone a su modelo (beta128=)
			if (!p->m_Beta.IsConnected ())
			{
				p->SetBeta128 (TRUE);		// el kernel lo ve (SyncSetting)
			}
			p->m_Beta.SetRegisters (pBlock[5], pBlock[6], pBlock[7], pBlock[8]);
			if (DWord (pBlock) & 0x04)
			{
				p->m_Beta.Page ();	// (Finish recalcula las páginas)
			}
		}
		else if (memcmp (pID, "IF2R", 4) == 0 && nLen >= 4)
		{
			// cartucho del Interface 2: tamaño comprimido (4 bytes) + datos zlib
			static u8 CartBuffer[0x4000];
			u32 nCompressed = DWord (pBlock);
			if (   nCompressed <= nLen - 4
			    && ZlibInflate (pBlock + 4, nCompressed, CartBuffer, sizeof CartBuffer) == 0x4000)
			{
				memcpy (p->m_IF2.m_ROM, CartBuffer, 0x4000);
				p->m_IF2.m_bInserted = MachineTiming[Model].CodeModel != CodeModelPlus3;
			}
		}
		else if (memcmp (pID, "SCLD", 4) == 0 && nLen >= 2)
		{
			p->SetSCLD (pBlock[1], pBlock[0]);	// Timex: puertos FF y F4
		}
		else if (memcmp (pID, "DOCK", 4) == 0 && nLen >= 3 && p->m_bTimexDock)
		{
			// TC2068: un trozo de 8 KB del cartucho. Flags: bit 0 comprimido,
			// bit 1 RAM, bit 2 DOCK (si no, EXROM)
			static u8 ChunkBuffer[DOCK_CHUNK_SIZE];
			u16 nFlags = Word (pBlock);
			u8 nChunk = pBlock[2];
			const u8 *pChunk = pBlock + 3;
			if (nFlags & 0x01)
			{
				if (ZlibInflate (pBlock + 3, nLen - 3, ChunkBuffer, sizeof ChunkBuffer) != DOCK_CHUNK_SIZE)
				{
					return N_("Datos del .SZX corruptos");
				}
				pChunk = ChunkBuffer;
			}
			else if (nLen - 3 < DOCK_CHUNK_SIZE)
			{
				return N_("Fichero .SZX truncado");
			}
			ClearBuiltInDock (p);
			p->m_Dock.SetChunk ((nFlags & 0x04) ? DockBankDock : DockBankEXROM, nChunk, pChunk, (nFlags & 0x02) != 0);
		}
		else if (memcmp (pID, "ROM\0", 4) == 0 && nLen >= 6 && p->m_bTimexDock)
		{
			// TC2068: una ROM distinta de la de la máquina es un cartucho de
			// HOME (Time Word, el emulador del Spectrum...): sus 16 KB de HOME
			static u8 ROMBuffer[0x6000];
			u32 nROMSize = DWord (pBlock + 2);
			const u8 *pROM = pBlock + 6;
			if (nROMSize < 0x4000 || nROMSize > sizeof ROMBuffer)
			{
				return N_("Datos del .SZX corruptos");
			}
			if (Word (pBlock) & 0x01)
			{
				if (ZlibInflate (pBlock + 6, nLen - 6, ROMBuffer, nROMSize) != (int) nROMSize)
				{
					return N_("Datos del .SZX corruptos");
				}
				pROM = ROMBuffer;
			}
			else if (nLen - 6 < nROMSize)
			{
				return N_("Fichero .SZX truncado");
			}
			const u8 *pMachineROM = p->m_pModelROM[p->m_Model];	// (el puesto: UK2086)
			if (pMachineROM == 0 || memcmp (pROM, pMachineROM, 0x4000) != 0)
			{
				ClearBuiltInDock (p);
				p->m_Dock.SetChunk (DockBankHome, 0, pROM, FALSE);
				p->m_Dock.SetChunk (DockBankHome, 1, pROM + DOCK_CHUNK_SIZE, FALSE);
			}
		}
		// el resto de bloques (teclado, joystick, etc.) se ignoran

		nPos += nLen;
	}

	if (!bHaveZ80)
	{
		return N_("El .SZX no tiene registros del Z80");
	}

	Finish (p);

	return 0;
}

////////////////////////////////////////////////////////////////////////////////
// Grabación .SNA

unsigned CSnapshot::SaveSNA (CSpectrum *p, u8 *pBuffer, unsigned nBufferSize)
{
	if (ModelHas (p->m_Model, MODEL_P512 | MODEL_SCORPION) || p->m_Mem.IsTKMEM ())
	{
		return 0;		// ni el .SNA (los Pentagon 512 y 1024 y el Scorpion van en .SZX)
	}
	Z80Regs &CPU = p->m_CPU;
	boolean b48 = Is48 (p->m_Model);
	unsigned nPaged = p->m_Mem.m_nPort7FFD & 0x07;

	unsigned nSize = 27 + 0xC000;
	if (!b48)
	{
		unsigned nRemaining = 0;
		for (unsigned nBank = 0; nBank < 8; nBank++)
		{
			if (nBank != 2 && nBank != 5 && nBank != nPaged)
			{
				nRemaining++;
			}
		}
		nSize += 4 + nRemaining * 0x4000;
	}
	if (nSize > nBufferSize)
	{
		return 0;
	}

	u16 nSP = CPU.getRegSP ();
	pBuffer[0] = CPU.getRegI ();
	PutWord (pBuffer + 1, CPU.getRegHLx ());
	PutWord (pBuffer + 3, CPU.getRegDEx ());
	PutWord (pBuffer + 5, CPU.getRegBCx ());
	PutWord (pBuffer + 7, CPU.getRegAFx ());
	PutWord (pBuffer + 9, CPU.getRegHL ());
	PutWord (pBuffer + 11, CPU.getRegDE ());
	PutWord (pBuffer + 13, CPU.getRegBC ());
	PutWord (pBuffer + 15, CPU.getRegIY ());
	PutWord (pBuffer + 17, CPU.getRegIX ());
	pBuffer[19] = CPU.isIFF2 () ? 0x04 : 0x00;
	pBuffer[20] = CPU.getRegR ();
	PutWord (pBuffer + 21, CPU.getRegAF ());
	pBuffer[25] = CPU.getIM () == Z80::IM0 ? 0 : (CPU.getIM () == Z80::IM1 ? 1 : 2);
	pBuffer[26] = p->m_nPortFE & 0x07;

	u8 *pRAM = pBuffer + 27;
	memcpy (pRAM, p->m_Mem.m_RAM[5], 0x4000);
	memcpy (pRAM + 0x4000, p->m_Mem.m_RAM[2], 0x4000);
	memcpy (pRAM + 0x8000, p->m_Mem.m_RAM[b48 ? 0 : nPaged], 0x4000);

	if (b48)
	{
		// el PC va a la pila (en la copia; la máquina no se toca)
		u16 nPC = CPU.getRegPC ();
		nSP -= 2;
		if (nSP >= 0x4000)
		{
			pRAM[nSP - 0x4000] = nPC & 0xFF;
		}
		if ((u16) (nSP + 1) >= 0x4000)
		{
			pRAM[(u16) (nSP + 1) - 0x4000] = nPC >> 8;
		}
		PutWord (pBuffer + 23, nSP);
	}
	else
	{
		PutWord (pBuffer + 23, nSP);

		u8 *pExtra = pBuffer + 27 + 0xC000;
		PutWord (pExtra, CPU.getRegPC ());
		pExtra[2] = p->m_Mem.m_nPort7FFD;
		pExtra[3] = p->m_Beta.IsPaged () ? 1 : 0;	// TR-DOS paginado

		u8 *pBank = pExtra + 4;
		for (unsigned nBank = 0; nBank < 8; nBank++)
		{
			if (nBank != 2 && nBank != 5 && nBank != nPaged)
			{
				memcpy (pBank, p->m_Mem.m_RAM[nBank], 0x4000);
				pBank += 0x4000;
			}
		}
	}

	return nSize;
}

////////////////////////////////////////////////////////////////////////////////
// Grabación .SZX (sin comprimir)

unsigned CSnapshot::SaveSZX (CSpectrum *p, u8 *pBuffer, unsigned nBufferSize)
{
	Z80Regs &CPU = p->m_CPU;
	unsigned nPos = 0;

	#define NEED(n)	if (nPos + (n) > nBufferSize) return 0

	NEED (8);
	memcpy (pBuffer, "ZXST", 4);
	pBuffer[4] = 1;		// versión 1.4
	pBuffer[5] = 4;
	switch (p->m_Model)
	{
	case Model16K:		pBuffer[6] = 0;	break;
	case Model48K:
	case Model48KEs:	pBuffer[6] = 1;	break;
	case Model128K:
	case Model128KEs:	pBuffer[6] = 2;	break;
	case ModelPentagon:	pBuffer[6] = 7;	break;
	case ModelScorpion:	pBuffer[6] = 10; break;
	case ModelPentagon512:	pBuffer[6] = 13; break;
	case ModelPentagon1024:	pBuffer[6] = 14; break;
	case ModelPlus2:	pBuffer[6] = 3;	break;
	case ModelPlus2A:	pBuffer[6] = 4;	break;
	case ModelPlus3:
	case ModelPlus3E:	pBuffer[6] = 5;	break;
	case ModelTC2048:	pBuffer[6] = 8;	break;
	case ModelTC2068:	pBuffer[6] = 9;	break;
	case ModelUK2086:	pBuffer[6] = 9;	break;		// (como el TC2068, con su ROM)
	case ModelTS2068:	pBuffer[6] = 12;	break;
	default:		pBuffer[6] = 1;	break;
	}
	pBuffer[7] = p->HasLateINT () ? 1 : 0;		// ZXSTMF_ALTERNATETIMINGS: los «tardíos»
	nPos = 8;

	// Creador
	NEED (8 + 36);
	memcpy (pBuffer + nPos, "CRTR", 4);
	PutDWord (pBuffer + nPos + 4, 36);
	memset (pBuffer + nPos + 8, 0, 36);
	strcpy ((char *) pBuffer + nPos + 8, "ZXCircle");
	nPos += 8 + 36;

	// TK90X/TK95 con la TKMEM-128 (bloque nuestro, antes de los registros: el
	// .SZX no tiene TK; la máquina va como 48K): el 7FFD y el modelo (0 el
	// TK90X, 1 el TK95). Las páginas van todas, la 8 es la RAM interna
	if (p->m_Mem.IsTKMEM ())
	{
		NEED (8 + 4);
		memcpy (pBuffer + nPos, "TKMM", 4);
		PutDWord (pBuffer + nPos + 4, 4);
		pBuffer[nPos + 8] = p->m_Mem.m_nPort7FFD;
		pBuffer[nPos + 9] = p->m_Model == ModelTK95 ? 1 : 0;
		pBuffer[nPos + 10] = pBuffer[nPos + 11] = 0;
		nPos += 8 + 4;
	}

	// Registros del Z80
	NEED (8 + 37);
	memcpy (pBuffer + nPos, "Z80R", 4);
	PutDWord (pBuffer + nPos + 4, 37);
	u8 *q = pBuffer + nPos + 8;
	PutWord (q + 0, CPU.getRegAF ());
	PutWord (q + 2, CPU.getRegBC ());
	PutWord (q + 4, CPU.getRegDE ());
	PutWord (q + 6, CPU.getRegHL ());
	PutWord (q + 8, CPU.getRegAFx ());
	PutWord (q + 10, CPU.getRegBCx ());
	PutWord (q + 12, CPU.getRegDEx ());
	PutWord (q + 14, CPU.getRegHLx ());
	PutWord (q + 16, CPU.getRegIX ());
	PutWord (q + 18, CPU.getRegIY ());
	PutWord (q + 20, CPU.getRegSP ());
	PutWord (q + 22, CPU.getRegPC ());
	q[24] = CPU.getRegI ();
	q[25] = CPU.getRegR ();
	q[26] = CPU.isIFF1 () ? 1 : 0;
	q[27] = CPU.isIFF2 () ? 1 : 0;
	q[28] = CPU.getIM () == Z80::IM0 ? 0 : (CPU.getIM () == Z80::IM1 ? 1 : 2);
	PutDWord (q + 29, p->m_nTstates >= 0 ? p->m_nTstates : 0);
	q[33] = p->m_pTiming->nLengthINT;
	q[34] = (CPU.isPendingEI () ? 0x01 : 0) | (CPU.isHalted () ? 0x02 : 0);
	PutWord (q + 35, CPU.getMemPtr ());
	nPos += 8 + 37;

	// Puertos
	NEED (8 + 8);
	memcpy (pBuffer + nPos, "SPCR", 4);
	PutDWord (pBuffer + nPos + 4, 8);
	q = pBuffer + nPos + 8;
	memset (q, 0, 8);
	q[0] = p->m_nPortFE & 0x07;
	q[1] = Is48 (p->m_Model) ? 0 : p->m_Mem.m_nPort7FFD;
	q[2] =    MachineTiming[p->m_Model].CodeModel == CodeModelPlus3 || p->m_Model == ModelPentagon1024
	       || p->m_Model == ModelScorpion ? p->m_Mem.m_nPort1FFD : 0;		// (en el 1024, el EFF7, como Fuse)
	q[3] = p->m_nPortFE;
	nPos += 8 + 8;

	// Timex: puertos F4 (HSR) y FF (modo de vídeo)
	if (p->m_bTimex)
	{
		NEED (8 + 2);
		memcpy (pBuffer + nPos, "SCLD", 4);
		PutDWord (pBuffer + nPos + 4, 2);
		pBuffer[nPos + 8] = p->m_nHSR;
		pBuffer[nPos + 9] = p->m_nSCLD;
		nPos += 8 + 2;
	}

	// Beta 128 del Pentagon (como Fuse, sin la ROM: la de siempre)
	if (p->m_Beta.IsConnected ())
	{
		NEED (8 + 10);
		memcpy (pBuffer + nPos, "B128", 4);
		PutDWord (pBuffer + nPos + 4, 10);
		q = pBuffer + nPos + 8;
		PutDWord (q, 0x01 | (p->m_Beta.IsPaged () ? 0x04 : 0));	// conectado (y paginado)
		q[4] = BETA_DRIVES;
		q[5] = p->m_Beta.GetSystemRegister ();
		q[6] = p->m_Beta.GetTrackRegister ();
		q[7] = p->m_Beta.GetSectorRegister ();
		q[8] = p->m_Beta.GetDataRegister ();
		q[9] = p->m_Beta.GetStatusRegister ();
		nPos += 8 + 10;
	}

	// TC2068: el cartucho. DOCK y EXROM, trozo a trozo (bloques DOCK, como
	// Fuse); lo de HOME, como una ROM distinta (bloque ROM: HOME + EXROM)
	if (p->m_Dock.IsInserted ())
	{
		for (unsigned nBank = DockBankDock; nBank <= DockBankEXROM; nBank++)
		{
			for (unsigned c = 0; c < 8; c++)
			{
				const u8 *pChunk = p->m_Dock.GetChunk (nBank, c);
				if (pChunk == 0)
				{
					continue;
				}
				NEED (8 + 3 + DOCK_CHUNK_SIZE);
				memcpy (pBuffer + nPos, "DOCK", 4);
				PutDWord (pBuffer + nPos + 4, 3 + DOCK_CHUNK_SIZE);
				q = pBuffer + nPos + 8;
				PutWord (q, (p->m_Dock.IsRAM (nBank, c) ? 0x02 : 0) | (nBank == DockBankDock ? 0x04 : 0));
				q[2] = c;
				memcpy (q + 3, pChunk, DOCK_CHUNK_SIZE);
				nPos += 8 + 3 + DOCK_CHUNK_SIZE;
			}
		}
	}
	// (el UK2086 se graba como TC2068: siempre con su ROM)
	if (p->m_Dock.IsInserted () || p->m_Model == ModelUK2086)
	{
		const u8 *pHome0 = p->m_Dock.GetChunk (DockBankHome, 0);
		const u8 *pHome1 = p->m_Dock.GetChunk (DockBankHome, 1);
		const u8 *pMachineROM = p->m_pModelROM[p->m_Model];
		if ((pHome0 != 0 || pHome1 != 0 || p->m_Model == ModelUK2086) && pMachineROM != 0)
		{
			NEED (8 + 6 + 0x6000);
			memcpy (pBuffer + nPos, "ROM\0", 4);
			PutDWord (pBuffer + nPos + 4, 6 + 0x6000);
			q = pBuffer + nPos + 8;
			PutWord (q, 0);			// sin comprimir
			PutDWord (q + 2, 0x6000);
			memcpy (q + 6, pHome0 != 0 ? pHome0 : pMachineROM, DOCK_CHUNK_SIZE);
			memcpy (q + 6 + DOCK_CHUNK_SIZE, pHome1 != 0 ? pHome1 : pMachineROM + DOCK_CHUNK_SIZE, DOCK_CHUNK_SIZE);
			memcpy (q + 6 + 0x4000, pMachineROM + 0x4000, 0x2000);	// la EXROM
			nPos += 8 + 6 + 0x6000;
		}
	}

	// AY (en un 48K, el bit 1: la interfaz con los puertos del 128K)
	if (p->m_bAY)
	{
		NEED (8 + 18);
		memcpy (pBuffer + nPos, "AY\0\0", 4);
		PutDWord (pBuffer + nPos + 4, 18);
		q = pBuffer + nPos + 8;
		q[0] = p->m_pTiming->bHasAY ? 0 : 0x02;
		q[1] = p->m_AY.GetAddressLatch ();
		for (unsigned nReg = 0; nReg < 16; nReg++)
		{
			q[2 + nReg] = p->m_AY.GetRegister (nReg);
		}
		nPos += 8 + 18;
	}

	// TurboSound: el segundo AY, en un bloque nuestro (ver LoadSZX)
	if (p->m_pAY2 != 0)
	{
		NEED (8 + 18);
		memcpy (pBuffer + nPos, "AY2\0", 4);
		PutDWord (pBuffer + nPos + 4, 18);
		q = pBuffer + nPos + 8;
		q[0] = p->m_nAYChip != 0 ? 0x01 : 0;
		q[1] = p->m_AY2.GetAddressLatch ();
		for (unsigned nReg = 0; nReg < 16; nReg++)
		{
			q[2 + nReg] = p->m_AY2.GetRegister (nReg);
		}
		nPos += 8 + 18;
	}

	// TurboSound FM: los registros del FM, en otro bloque nuestro
	if (p->m_bTSFM)
	{
		NEED (8 + 1 + 2 * 256);
		memcpy (pBuffer + nPos, "TSFM", 4);
		PutDWord (pBuffer + nPos + 4, 1 + 2 * 256);
		q = pBuffer + nPos + 8;
		q[0] = (p->m_bFMStatus ? 0x01 : 0) | (p->m_FM.IsBlocked () ? 0x02 : 0);
		memcpy (q + 1, p->m_FM.GetRegisters (0), 256);
		memcpy (q + 1 + 256, p->m_FM.GetRegisters (1), 256);
		nPos += 8 + 1 + 2 * 256;
	}

	// Covox (como Fuse: el valor del DAC y tres bytes reservados)
	if (p->m_bCovox && ModelHas (p->m_Model, MODEL_PENTAGON | MODEL_SCORPION))
	{
		NEED (8 + 4);
		memcpy (pBuffer + nPos, "COVX", 4);
		PutDWord (pBuffer + nPos + 4, 4);
		q = pBuffer + nPos + 8;
		q[0] = p->m_nCovoxValue;
		q[1] = q[2] = q[3] = 0;
		nPos += 8 + 4;
	}

	// SpecDrum (como Fuse: el valor del DAC)
	if (p->IsSpecDrumOn ())
	{
		NEED (8 + 1);
		memcpy (pBuffer + nPos, "DRUM", 4);
		PutDWord (pBuffer + nPos + 4, 1);
		pBuffer[nPos + 8] = p->m_nSpecDrumValue;
		nPos += 8 + 1;
	}

	// Soundrive (bloque nuestro): el modo y los cuatro DAC
	if (p->IsSoundriveOn ())
	{
		NEED (8 + 5);
		memcpy (pBuffer + nPos, "SDRV", 4);
		PutDWord (pBuffer + nPos + 4, 5);
		q = pBuffer + nPos + 8;
		q[0] = p->m_nSoundriveMode;
		memcpy (q + 1, p->m_SoundriveValue, 4);
		nPos += 8 + 5;
	}

	// ULAplus
	if (p->m_ULA.m_bULAplusEnabled)
	{
		NEED (8 + 66);
		memcpy (pBuffer + nPos, "PLTT", 4);
		PutDWord (pBuffer + nPos + 4, 66);
		q = pBuffer + nPos + 8;
		q[0] = p->m_ULA.m_bULAplusActive ? 1 : 0;
		q[1] = p->m_ULA.m_nULAplusRegister;
		memcpy (q + 2, p->m_ULA.m_ULAplusPalette, 64);
		nPos += 8 + 66;
	}

	// Páginas de RAM, sin comprimir
	static const u8 Pages48K[] = {5, 2, 0};
	static const u8 Pages16K[] = {5};
	u8 PagesAll[RAM_BANKS];		// los 128K: 8; el Pentagon 512: 32; el 1024: 64
	for (unsigned i = 0; i < RAM_BANKS; i++)
	{
		PagesAll[i] = i;
	}
	const u8 *pPages;
	unsigned nPages;
	if (p->m_Model == Model16K)	{ pPages = Pages16K;  nPages = 1; }
	else if (Is48 (p->m_Model) && !p->m_Mem.IsTKMEM ())	{ pPages = Pages48K;  nPages = 3; }
	else				{ pPages = PagesAll;  nPages = p->m_Mem.GetRAMBanks (); }

	for (unsigned i = 0; i < nPages; i++)
	{
		NEED (8 + 3 + 0x4000);
		memcpy (pBuffer + nPos, "RAMP", 4);
		PutDWord (pBuffer + nPos + 4, 3 + 0x4000);
		q = pBuffer + nPos + 8;
		PutWord (q, 0);			// sin comprimir
		q[2] = pPages[i];
		memcpy (q + 3, p->m_Mem.m_RAM[pPages[i]], 0x4000);
		nPos += 8 + 3 + 0x4000;
	}

	#undef NEED

	return nPos;
}

////////////////////////////////////////////////////////////////////////////////
// CSpectrum: el estado de la máquina (CMachine, ver machinebase.h)

const char *CSpectrum::GetStateExt (unsigned nFormat) const
{
	static const char *Ext[4] = {"z80", "sna", "szx", "256"};
	return Ext[nFormat < 4 ? nFormat : 0];
}

const char *CSpectrum::LoadState (const u8 *pData, unsigned nSize, const char *pFileName)
{
	return CSnapshot::Load (this, pData, nSize, pFileName);
}

const char *CSpectrum::CanSaveState (void) const
{
	if (IsLECPaged ())
	{
		return N_("Con la memoria LEC en uso no se graban snapshots");
	}
	return 0;
}

unsigned CSpectrum::SaveState (unsigned nFormat, u8 *pBuffer, unsigned nBufferSize)
{
	switch (nFormat)
	{
	case 1:  return CSnapshot::SaveSNA (this, pBuffer, nBufferSize);
	case 2:  return CSnapshot::SaveSZX (this, pBuffer, nBufferSize);
	case 3:  // Spec256: el juego con sus colores
		return nBufferSize >= SPEC256_256_SIZE && SaveSpec256 (pBuffer) ? SPEC256_256_SIZE : 0;
	default: return CSnapshot::SaveZ80 (this, pBuffer, nBufferSize);
	}
}
