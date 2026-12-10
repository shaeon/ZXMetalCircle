//
// displaymode.cpp
//
// Ver displaymode.h. El protocolo de los servicios es el de
// interface/vmcs_host de Circle (vc_vchi_tvservice.c y vc_vchi_gencmd.c, del
// userland de Raspberry Pi, BSD): una orden de 32 bits seguida de sus
// parámetros, y la respuesta como mensaje del mismo servicio. Aquí, sin vcos
// (que en Circle solo compila en 32 bits): directamente con vchi_*.
//
// Los registros del reloj de píxel son los que usa RGBtoHDMI (GPL 3).
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "displaymode.h"
#include <circle/bcmpropertytags.h>
#include <circle/bcm2835.h>
#include <circle/memio.h>
#include <circle/memory.h>
#include <circle/timer.h>
#include <circle/sched/scheduler.h>
#include <circle/logger.h>
#include <circle/util.h>

#if RASPPI <= 4
#include <vc4/vchiq/vchiqdevice.h>
#include <vc4/vchi/vchi.h>
#endif

static const char From[] = "display";

// Servicio de TV (vc_tvservice_defs.h)
#define TV_VERSION		1
#define TV_GET_DISPLAY_STATE	23
#define TV_HDMI_ON_EXPLICIT	3
#define TV_HDMI_MODE_HDMI	2
#define GENCMD_VERSION		1
#define REPLY_TIMEOUT_MS	3000

CDisplayMode::CDisplayMode (void)
:	m_bTried (FALSE),
	m_bAvailable (FALSE),
	m_pVCHIQ (0),
	m_hInstance (0),
	m_hTV (0),
	m_hTVNotify (0),
	m_hGenCmd (0),
	m_bClockSaved (FALSE)
{
}

CDisplayMode::~CDisplayMode (void)
{
}

#if RASPPI <= 4

// Los mensajes se recogen sondeando (WaitMessage): el aviso no hace falta
static void Callback (void *pParam, VCHI_CALLBACK_REASON_T Reason, void *hMessage)
{
}

boolean CDisplayMode::Initialize (CInterruptSystem *pInterrupt)
{
	if (m_bTried)
	{
		return m_bAvailable;
	}
	m_bTried = TRUE;

	CVCHIQDevice *pVCHIQ = new CVCHIQDevice (CMemorySystem::Get (), pInterrupt);
	m_pVCHIQ = pVCHIQ;
	if (pVCHIQ == 0 || !pVCHIQ->Initialize ())
	{
		m_Error = "VCHIQ";
		CLogger::Get ()->Write (From, LogWarning, "VCHIQ not available");
		return FALSE;
	}

	VCHI_INSTANCE_T hInstance;
	if (vchi_initialise (&hInstance) != 0 || vchi_connect (0, 0, hInstance) != 0)
	{
		m_Error = "VCHI";
		CLogger::Get ()->Write (From, LogWarning, "Cannot connect VCHI");
		return FALSE;
	}
	m_hInstance = hInstance;

	struct { const char *pName; void **ppHandle; int nVersion; } Services[] =
	{
		{"TVSV", &m_hTV, TV_VERSION},
		{"TVNT", &m_hTVNotify, TV_VERSION},
		{"GCMD", &m_hGenCmd, GENCMD_VERSION},
	};
	for (unsigned i = 0; i < sizeof Services / sizeof Services[0]; i++)
	{
		const char *p = Services[i].pName;
		SERVICE_CREATION_T Params;
		memset (&Params, 0, sizeof Params);
		Params.version.version = Services[i].nVersion;
		Params.version.version_min = Services[i].nVersion;
		Params.service_id = MAKE_FOURCC (p);
		Params.callback = Callback;
		Params.callback_param = this;
		VCHI_SERVICE_HANDLE_T hService;
		if (vchi_service_open (hInstance, &Params, &hService) != 0)
		{
			m_Error.Format ("%s", p);
			CLogger::Get ()->Write (From, LogWarning, "Cannot open service %s", p);
			return FALSE;
		}
		*Services[i].ppHandle = hService;
		vchi_service_release (hService);
	}

	m_bAvailable = TRUE;
	CLogger::Get ()->Write (From, LogNotice, "TV and gencmd services ready");
	return TRUE;
}

// Espera un mensaje del servicio (sondeando: los mensajes los trae la tarea
// de VCHIQ, que corre en los Yield del planificador)
boolean CDisplayMode::WaitMessage (void *hService, void *pBuffer, unsigned nSize, unsigned *pLength,
				   unsigned nTimeoutMs)
{
	unsigned nStart = CTimer::GetClockTicks ();
	while (CTimer::GetClockTicks () - nStart < nTimeoutMs * 1000)
	{
		uint32_t nLength = 0;
		if (vchi_msg_dequeue ((VCHI_SERVICE_HANDLE_T) hService, pBuffer, nSize,
				      &nLength, VCHI_FLAGS_NONE) == 0)
		{
			*pLength = nLength;
			return TRUE;
		}
		CScheduler::Get ()->Yield ();
	}
	return FALSE;
}

int CDisplayMode::SendTV (u32 nCommand, const void *pParam, unsigned nParamLen,
			  void *pReply, unsigned nReplyLen)
{
	if (!m_bAvailable)
	{
		return -1;
	}
	VCHI_SERVICE_HANDLE_T hService = (VCHI_SERVICE_HANDLE_T) m_hTV;
	u32 Command = nCommand;
	VCHI_MSG_VECTOR_T Vector[2] = {{&Command, sizeof Command}, {pParam, (int32_t) nParamLen}};

	vchi_service_use (hService);
	// (lo que hubiera de antes, fuera)
	u8 Junk[128];
	uint32_t nJunk;
	while (vchi_msg_dequeue (hService, Junk, sizeof Junk, &nJunk, VCHI_FLAGS_NONE) == 0) {}

	int nResult = vchi_msg_queuev (hService, Vector, nParamLen ? 2 : 1,
				       VCHI_FLAGS_BLOCK_UNTIL_QUEUED, 0);
	if (nResult == 0)
	{
		unsigned nLength = 0;
		u8 Buffer[128];
		if (!WaitMessage (hService, Buffer, sizeof Buffer, &nLength, REPLY_TIMEOUT_MS))
		{
			nResult = -2;
		}
		else
		{
			memcpy (pReply, Buffer, nLength < nReplyLen ? nLength : nReplyLen);
			if (nLength < nReplyLen)
			{
				memset ((u8 *) pReply + nLength, 0, nReplyLen - nLength);
			}
		}
	}
	vchi_service_release (hService);
	return nResult;
}

boolean CDisplayMode::GetState (TDisplayState *pState)
{
	u8 Reply[64];
	if (SendTV (TV_GET_DISPLAY_STATE, 0, 0, Reply, sizeof Reply) != 0)
	{
		return FALSE;
	}
	// TV_DISPLAY_STATE_T: state, y HDMI_DISPLAY_STATE_T: state, width,
	// height, frame_rate (16), scan_mode (16), group, mode
	auto U32 = [&] (unsigned n) { u32 v; memcpy (&v, Reply + n, 4); return v; };
	auto U16 = [&] (unsigned n) { u16 v; memcpy (&v, Reply + n, 2); return (u32) v; };
	pState->nState = U32 (0);
	pState->nWidth = U32 (8);
	pState->nHeight = U32 (12);
	pState->nFrameRate = U16 (16);
	pState->nScanMode = U16 (18);
	pState->nGroup = U32 (20);
	pState->nMode = U32 (24);
	return TRUE;
}

int CDisplayMode::SetMode (unsigned nGroup, unsigned nMode)
{
	u32 Param[3] = {TV_HDMI_MODE_HDMI, nGroup, nMode};
	s32 Reply = -1;
	int nResult = SendTV (TV_HDMI_ON_EXPLICIT, Param, sizeof Param, &Reply, sizeof Reply);
	CLogger::Get ()->Write (From, LogNotice, "HDMI explicit %s %u: %d / %d",
				nGroup == DISPLAY_GROUP_CEA ? "CEA" : "DMT", nMode, nResult, (int) Reply);
	return nResult != 0 ? nResult : Reply;
}

int CDisplayMode::GenCmd (const char *pCommand, CString *pResponse)
{
	if (!m_bAvailable)
	{
		return -1;
	}
	VCHI_SERVICE_HANDLE_T hService = (VCHI_SERVICE_HANDLE_T) m_hGenCmd;
	vchi_service_use (hService);
	u8 Junk[128];
	uint32_t nJunk;
	while (vchi_msg_dequeue (hService, Junk, sizeof Junk, &nJunk, VCHI_FLAGS_NONE) == 0) {}

	int nResult = vchi_msg_queue (hService, pCommand, strlen (pCommand) + 1,
				      VCHI_FLAGS_BLOCK_UNTIL_QUEUED, 0);
	if (nResult == 0)
	{
		static char Buffer[1024 + 1];
		unsigned nLength = 0;
		if (!WaitMessage (hService, Buffer, sizeof Buffer - 1, &nLength, REPLY_TIMEOUT_MS)
		    || nLength < 4)
		{
			nResult = -2;
		}
		else
		{
			s32 nCode;
			memcpy (&nCode, Buffer, 4);
			Buffer[nLength] = '\0';
			if (pResponse != 0)
			{
				*pResponse = Buffer + 4;
			}
			nResult = nCode;
		}
	}
	vchi_service_release (hService);
	CLogger::Get ()->Write (From, LogNotice, "gencmd \"%s\": %d %s", pCommand, nResult,
				pResponse != 0 ? (const char *) *pResponse : "");
	return nResult;
}

int CDisplayMode::SetCVT (unsigned nWidth, unsigned nHeight, unsigned nHz)
{
	CString Command;
	Command.Format ("hdmi_cvt %u %u %u 3 0 0 0", nWidth, nHeight, nHz);
	CString Response;
	int nResult = GenCmd (Command, &Response);
	if (nResult != 0)
	{
		return nResult;
	}
	return SetMode (DISPLAY_GROUP_DMT, 87);
}

#else	// Pi 5: no hay servicio de TV

boolean CDisplayMode::Initialize (CInterruptSystem *pInterrupt)
{
	m_bTried = TRUE;
	m_Error = "Pi 5";
	return FALSE;
}
boolean CDisplayMode::GetState (TDisplayState *pState)		{ return FALSE; }
int CDisplayMode::SetMode (unsigned nGroup, unsigned nMode)		{ return -1; }
int CDisplayMode::SetCVT (unsigned nWidth, unsigned nHeight, unsigned nHz) { return -1; }
int CDisplayMode::GenCmd (const char *pCommand, CString *pResponse)	{ return -1; }

#endif

// El EDID por el mailbox: bloque 0 y sus ampliaciones
boolean CDisplayMode::ReadEDID (TEDIDInfo *pInfo)
{
	memset (pInfo, 0, sizeof *pInfo);
	CBcmPropertyTags Tags;
	TPropertyTagEDIDBlock Block;
	u8 Base[128];
	Block.nBlockNumber = 0;
	if (   !Tags.GetTag (PROPTAG_GET_EDID_BLOCK, &Block, sizeof Block, 4)
	    || Block.nStatus != EDID_STATUS_SUCCESS)
	{
		return FALSE;
	}
	memcpy (Base, Block.Block, 128);
	static const u8 Header[8] = {0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00};
	if (memcmp (Base, Header, 8) != 0)
	{
		return FALSE;
	}
	pInfo->bValid = TRUE;
	pInfo->nBlocks = 1 + Base[126];

	// los cuatro descriptores de 18 bytes
	for (unsigned d = 0; d < 4; d++)
	{
		const u8 *p = Base + 54 + d * 18;
		if (p[0] != 0 || p[1] != 0)
		{
			if (d == 0)		// el DTD preferido
			{
				unsigned nClock = (p[0] | p[1] << 8) * 10000;
				unsigned nHA = p[2] | (p[4] >> 4) << 8, nHB = p[3] | (p[4] & 15) << 8;
				unsigned nVA = p[5] | (p[7] >> 4) << 8, nVB = p[6] | (p[7] & 15) << 8;
				pInfo->nPrefWidth = nHA;
				pInfo->nPrefHeight = nVA;
				if ((nHA + nHB) * (nVA + nVB) != 0)
				{
					pInfo->nPrefHz = (nClock + (nHA + nHB) * (nVA + nVB) / 2) / ((nHA + nHB) * (nVA + nVB));
				}
			}
			continue;
		}
		if (p[3] == 0xFD)		// rango
		{
			pInfo->nMinVHz = p[5] + ((p[4] & 1) ? 255 : 0);
			pInfo->nMaxVHz = p[6] + ((p[4] & 2) ? 255 : 0);
		}
		else if (p[3] == 0xFC)		// nombre
		{
			unsigned n = 0;
			for (; n < 13 && p[5 + n] != 0x0A; n++)
			{
				pInfo->Name[n] = p[5 + n];
			}
			pInfo->Name[n] = '\0';
		}
	}

	// las ampliaciones CEA-861: los VIC de los SVD
	for (unsigned b = 1; b < pInfo->nBlocks && b < 4; b++)
	{
		Block.nBlockNumber = b;
		if (   !Tags.GetTag (PROPTAG_GET_EDID_BLOCK, &Block, sizeof Block, 4)
		    || Block.nStatus != EDID_STATUS_SUCCESS || Block.Block[0] != 0x02)
		{
			continue;
		}
		const u8 *e = Block.Block;
		unsigned nEnd = e[2];
		for (unsigned i = 4; i < nEnd && i < 127; )
		{
			unsigned nTag = e[i] >> 5, nLen = e[i] & 31;
			if (nTag == 2)		// vídeo
			{
				for (unsigned k = 1; k <= nLen && i + k < 127; k++)
				{
					if (pInfo->nVICs < sizeof pInfo->VIC)
					{
						pInfo->VIC[pInfo->nVICs++] = e[i + k] & 0x7F;
					}
				}
			}
			i += nLen + 1;
		}
	}
	return TRUE;
}

// ---- el reloj de píxel ----------------------------------------------------
//
// Pi 1-3: PLLH del CM (base + 0x101000): CTRL (0x1160, divisor entero en
// los bits 0-9), FRAC (0x1260, 20 bits), ANA1 (0x1074, bit 11: predivisor
// 2). Frecuencia = 19,2 MHz × (div + frac/2^20) × prediv. Se escribe con la
// contraseña 0x5A000000.
// Pi 4: el bloque del HDMI0 en base + 0xF00F00, registro RM_OFFSET (0x98):
// proporcional al reloj; el bit 31 se respeta.

#if RASPPI <= 3
#define CM_BASE_ADDR	(ARM_IO_BASE + 0x101000)
#define PLLH_ANA1	(CM_BASE_ADDR + 0x1074)
#define PLLH_CTRL	(CM_BASE_ADDR + 0x1160)
#define PLLH_FRAC	(CM_BASE_ADDR + 0x1260)
#define CM_PASSWORD	0x5A000000
#define CRYSTAL_MHZ	19.2
#elif RASPPI == 4
#define HDMI0_RM_OFFSET	(ARM_IO_BASE + 0xF00F00 + 0x98)
#endif

boolean CDisplayMode::GetPixelClock (double *pMHz)
{
#if RASPPI <= 3
	u32 nCtrl = read32 (PLLH_CTRL), nFrac = read32 (PLLH_FRAC);
	unsigned nPre = (read32 (PLLH_ANA1) >> 11) & 1 ? 2 : 1;
	*pMHz = CRYSTAL_MHZ * ((nCtrl & 0x3FF) + (double) (nFrac & 0xFFFFF) / (1 << 20)) * nPre;
	return TRUE;
#elif RASPPI == 4
	*pMHz = (double) (read32 (HDMI0_RM_OFFSET) & 0x7FFFFFFF);	// (en unidades del registro)
	return TRUE;
#else
	return FALSE;
#endif
}

boolean CDisplayMode::AdjustPixelClock (int nPPM)
{
#if RASPPI <= 3
	if (!m_bClockSaved)
	{
		m_nClockOrig[0] = read32 (PLLH_CTRL);
		m_nClockOrig[1] = read32 (PLLH_FRAC);
		m_bClockSaved = TRUE;
	}
	double f = (m_nClockOrig[0] & 0x3FF) + (double) (m_nClockOrig[1] & 0xFFFFF) / (1 << 20);
	f *= 1.0 + nPPM / 1e6;
	unsigned nDiv = (unsigned) f;
	unsigned nFrac = (unsigned) ((f - nDiv) * (1 << 20));
	if (nFrac > 0xFFFFF) nFrac = 0xFFFFF;
	if (nDiv != (m_nClockOrig[0] & 0x3FF) || nPPM == 0)
	{
		write32 (PLLH_CTRL, CM_PASSWORD | (m_nClockOrig[0] & 0x00FFFC00) | nDiv);
	}
	write32 (PLLH_FRAC, CM_PASSWORD | nFrac);
	CLogger::Get ()->Write (From, LogNotice, "PLLH %s%d ppm: div %u frac %u (read %u %u)", nPPM < 0 ? "" : "+", nPPM,
				nDiv, nFrac, read32 (PLLH_CTRL) & 0x3FF, read32 (PLLH_FRAC) & 0xFFFFF);
	return TRUE;
#elif RASPPI == 4
	if (!m_bClockSaved)
	{
		m_nClockOrig[0] = read32 (HDMI0_RM_OFFSET);
		m_bClockSaved = TRUE;
	}
	double f = (double) (m_nClockOrig[0] & 0x7FFFFFFF) * (1.0 + nPPM / 1e6);
	u32 nNew = ((u32) f & 0x7FFFFFFF) | (m_nClockOrig[0] & 0x80000000);
	write32 (HDMI0_RM_OFFSET, nNew);
	CLogger::Get ()->Write (From, LogNotice, "HDMI0 RM_OFFSET %s%d ppm: %08X -> %08X (read %08X)", nPPM < 0 ? "" : "+", nPPM,
				m_nClockOrig[0], nNew, read32 (HDMI0_RM_OFFSET));
	return TRUE;
#else
	return FALSE;
#endif
}
