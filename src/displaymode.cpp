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
	m_bClockSaved (FALSE),
	m_nCTSBase (0)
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
	if (nResult == 0 && Reply == 0)
	{
		m_bClockSaved = FALSE;		// (el modo nuevo trae su reloj)
		m_nCTSBase = 0;
	}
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

#else	// Pi 5: el modo lo cambiamos nosotros (src/kms, de BMC64)

#include "kms/pi5/modeset.h"
#include "kms/pi5/regs.h"
#include "pi5plane.h"

static kms::Hvs *s_pHvs = 0;		// el de CPi5Plane (uno solo para todo)
static kms::ModeSetter *s_pModeSetter = 0;

// Entre parar y arrancar otra vez el canal del HVS: nuestra lista con la
// página que se ve (pi5plane.h) o, si no, la del firmware
static void Reinstall (void *pParam)
{
	CPi5Plane::Get ()->Reinstall ();
}

boolean CDisplayMode::Initialize (CInterruptSystem *pInterrupt)
{
	if (m_bTried)
	{
		return m_bAvailable;
	}
	m_bTried = TRUE;

	s_pHvs = CPi5Plane::Get ()->GetHvs ();
	if (s_pHvs == 0)
	{
		m_Error = "HVS";
		CLogger::Get ()->Write (From, LogWarning, "No HDMI port fed by the HVS");
		return FALSE;
	}
	m_nPort = s_pHvs->Port ();
	s_pModeSetter = new kms::ModeSetter;
	s_pModeSetter->SetPort (m_nPort);

	m_bAvailable = TRUE;
	CLogger::Get ()->Write (From, LogNotice, "HDMI%u, HVS %c channel %u, %ux%u", m_nPort,
				s_pHvs->SteppingD () ? 'D' : 'C', s_pHvs->Channel (),
				s_pHvs->Width (), s_pHvs->Height ());
	return TRUE;
}

boolean CDisplayMode::GetState (TDisplayState *pState)
{
	kms::Timing Timing;
	if (!m_bAvailable || !s_pModeSetter->Current (&Timing))
	{
		return FALSE;
	}
	memset (pState, 0, sizeof *pState);
	pState->nState = 1;
	pState->nWidth = Timing.h_active;
	pState->nHeight = Timing.v_active;
	pState->nFrameRate = (u32) (Timing.Refresh () + 0.5);
	pState->nGroup = DISPLAY_GROUP_CEA;
	pState->nMode = Timing.vic;
	return TRUE;
}

// Solo los modos CEA que conoce src/kms (del mismo tamaño que el de ahora)
int CDisplayMode::SetMode (unsigned nGroup, unsigned nMode)
{
	const kms::Timing *pTiming = nGroup == DISPLAY_GROUP_CEA ? kms::CtaMode (nMode) : 0;
	if (!m_bAvailable || pTiming == 0)
	{
		CLogger::Get ()->Write (From, LogNotice, "HDMI %s %u: not a mode the Pi 5 code knows",
					nGroup == DISPLAY_GROUP_CEA ? "CEA" : "DMT", nMode);
		return -1;
	}
	// (el sonido HDMI va a 48 kHz: ModeSetter ajusta su CTS al reloj nuevo)
	if (!s_pModeSetter->Set (*s_pHvs, *pTiming, 48000, Reinstall, 0))
	{
		return -1;
	}
	m_bClockSaved = FALSE;		// (el modo nuevo trae su reloj)
	m_nCTSBase = 0;
	return 0;
}

int CDisplayMode::SetCVT (unsigned nWidth, unsigned nHeight, unsigned nHz) { return -1; }
int CDisplayMode::GenCmd (const char *pCommand, CString *pResponse)	{ return -1; }

#endif

// El EDID por el mailbox: bloque 0 y sus ampliaciones (hasta 3)
boolean CDisplayMode::ReadEDID (TEDIDInfo *pInfo)
{
	memset (pInfo, 0, sizeof *pInfo);
	CBcmPropertyTags Tags;
	TPropertyTagEDIDBlock Block;
	static u8 Data[4][128];
	Block.nBlockNumber = 0;
	if (   !Tags.GetTag (PROPTAG_GET_EDID_BLOCK, &Block, sizeof Block, 4)
	    || Block.nStatus != EDID_STATUS_SUCCESS)
	{
		return FALSE;
	}
	memcpy (Data[0], Block.Block, 128);
	unsigned nExt = 0;
	for (unsigned b = 1; b <= Data[0][126] && b < 4; b++)
	{
		Block.nBlockNumber = b;
		if (   !Tags.GetTag (PROPTAG_GET_EDID_BLOCK, &Block, sizeof Block, 4)
		    || Block.nStatus != EDID_STATUS_SUCCESS)
		{
			break;
		}
		memcpy (Data[b], Block.Block, 128);
		nExt++;
	}
	return ParseEDID (Data[0], Data[1], nExt, pInfo);
}

// ---- el reloj de píxel ----------------------------------------------------
//
// Pi 1-3: PLLH del CM (base + 0x101000): CTRL (0x1160, divisor entero en
// los bits 0-9), FRAC (0x1260, 20 bits), ANA1 (0x1074, bit 11: predivisor
// 2). Frecuencia = 19,2 MHz × (div + frac/2^20) × prediv. Se escribe con la
// contraseña 0x5A000000.
// Pi 4: el bloque del HDMI0 en base + 0xF00F00, registro RM_OFFSET (0x98):
// proporcional al reloj; el bit 31 se respeta.
// Pi 5: igual, el RM_OFFSET del puerto que se usa (src/kms/pi5/regs.h).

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
	return TRUE;
#else
	if (!m_bAvailable)
	{
		return FALSE;
	}
	uintptr nReg = kms::FromBus (kms::Ports[m_nPort].rm) + kms::hdmi::RmOffset;
	if (!m_bClockSaved)
	{
		m_nClockOrig[0] = read32 (nReg);
		m_bClockSaved = TRUE;
	}
	double f = (double) (m_nClockOrig[0] & 0x7FFFFFFF) * (1.0 + nPPM / 1e6);
	write32 (nReg, ((u32) f & 0x7FFFFFFF) | (m_nClockOrig[0] & 0x80000000));
	return TRUE;
#endif
}

// El CTS (Cycle Time Stamp) del sonido HDMI: el número de ciclos del reloj
// de píxel en cada paquete; Circle lo calcula al empezar con el reloj de
// entonces. Con el reloj retocado, en la misma proporción. Los registros
// (CTS0 y CTS1) son los de hdmisoundbasedevice.cpp de Circle
#if RASPPI <= 3
#define HDMI_CTS0	(ARM_HDMI_BASE + 0xAC)
#define HDMI_CTS1	(ARM_HDMI_BASE + 0xB0)
#elif RASPPI == 4
#define HDMI_CTS0	(ARM_HDMI_BASE + 0xCC)
#define HDMI_CTS1	(ARM_HDMI_BASE + 0xD0)
#else
// (Pi 5: los del puerto que se usa, si el CTS es externo: bit 24 de CRP_CFG)
#define HDMI_CTS0	(kms::FromBus (kms::Ports[m_nPort].core) + kms::hdmi::Cts0)
#define HDMI_CTS1	(kms::FromBus (kms::Ports[m_nPort].core) + kms::hdmi::Cts1)
#endif

void CDisplayMode::AdjustHDMICTS (int nPPM)
{
#if RASPPI == 5
	// En la Pi 5, Circle calcula el CTS con el reloj PIXEL_BVB del firmware,
	// que no es el de píxel (a 1080p da 324000 en vez de 148500): la tele
	// saca mal el reloj del sonido. Aquí se calcula siempre con el reloj de
	// píxel del modo, como hace el ModeSetter de BMC64 (src/kms) al cambiar
	// de modo, también sin retoque
	u32 nCrp = m_bAvailable ? read32 (kms::FromBus (kms::Ports[m_nPort].core) + kms::hdmi::CrpCfg) : 0;
	kms::Timing Timing;
	if (!(nCrp & (1U << 24)) || !s_pModeSetter->Current (&Timing))
	{
		return;
	}
	u32 nBase = kms::AudioCts (Timing.pixel_hz, nCrp & 0xFFFFF, 48000);
	u32 nCTS = (u32) (((s64) nBase * (1000000 + nPPM) + 500000) / 1000000);
	if (m_nCTSBase != nBase)		// (al empezar o con otro modo)
	{
		CLogger::Get ()->Write (From, LogNotice, "HDMI sound CTS %u -> %u (%d ppm)", read32 (HDMI_CTS0), nCTS, nPPM);
		m_nCTSBase = nBase;
	}
	write32 (HDMI_CTS0, nCTS);
	write32 (HDMI_CTS1, nCTS);
#else
	if (m_nCTSBase == 0)
	{
		if (nPPM == 0)
		{
			return;			// (nada que tocar)
		}
		m_nCTSBase = read32 (HDMI_CTS0);
		if (m_nCTSBase == 0)
		{
			return;
		}
	}
	u32 nCTS = (u32) (((s64) m_nCTSBase * (1000000 + nPPM) + 500000) / 1000000);
	write32 (HDMI_CTS0, nCTS);
	write32 (HDMI_CTS1, nCTS);
#endif
}

void CDisplayMode::GetClockLimits (int *pMin, int *pMax)
{
#if RASPPI <= 3
	*pMin = -30000;
	*pMax = 30000;
#else			// (Pi 5: como la 4 hasta probarla)
	*pMin = -30000;
	*pMax = 5000;
#endif
}

boolean CDisplayMode::ReadEDIDInfo (TEDIDInfo *pInfo)
{
	if (ReadEDID (pInfo))
	{
		return TRUE;
	}
#if RASPPI == 5
	if (m_bAvailable)
	{
		const kms::Edid &rEdid = s_pModeSetter->GetEdid ();
		if (rEdid.valid)
		{
			memset (pInfo, 0, sizeof *pInfo);
			pInfo->bValid = true;
			pInfo->nBlocks = 1;
			for (unsigned i = 0; i < rEdid.vic_count && i < sizeof pInfo->VIC; i++)
			{
				pInfo->VIC[pInfo->nVICs++] = rEdid.vics[i];
			}
			strcpy (pInfo->Name, "?");
			return TRUE;
		}
	}
#endif
	return FALSE;
}

unsigned CDisplayMode::MeasureRefreshMilli (unsigned nFrames)
{
#if RASPPI == 5
	if (!m_bAvailable || nFrames == 0)
	{
		return 0;
	}
	// el contador de cuadros del canal (6 bits): esperar a que cambie
	unsigned nCount = s_pHvs->FrameCount ();
	if (!s_pHvs->WaitForChange (nCount, 100))
	{
		return 0;
	}
	unsigned nStart = CTimer::GetClockTicks ();
	for (unsigned i = 0; i < nFrames; i++)
	{
		nCount = s_pHvs->FrameCount ();
		if (!s_pHvs->WaitForChange (nCount, 100))
		{
			return 0;
		}
	}
	unsigned nMicros = CTimer::GetClockTicks () - nStart;
	if (nMicros == 0)
	{
		return 0;
	}
	return (unsigned) (((u64) nFrames * 1000000000 + nMicros / 2) / nMicros);
#else
	return 0;
#endif
}
