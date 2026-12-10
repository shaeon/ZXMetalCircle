//
// displaymode.h
//
// El modo HDMI al vuelo, sin reiniciar (fase 0 de «Frecuencia de la
// pantalla»: prueba). En las Pi 1 a 4, por el servicio de TV del firmware
// (TVSV, como tvservice -e en Raspberry Pi OS) y el de órdenes (GCMD, como
// vcgencmd hdmi_cvt), sobre VCHIQ (addon/vc4/vchiq de Circle). El EDID se
// lee por el mailbox. Y el retoque fino del reloj de píxel (la idea del
// «genlock» de RGBtoHDMI): PLLH en las Pi 1-3, el divisor del HDMI0 en la 4.
//
// No se arranca nada hasta la primera llamada (Initialize): sin ella, el
// emulador queda como siempre. En QEMU y en la Pi 5 no hay servicio de TV.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _displaymode_h
#define _displaymode_h

#include <circle/interrupt.h>
#include <circle/string.h>
#include <circle/types.h>

#define DISPLAY_GROUP_CEA	1
#define DISPLAY_GROUP_DMT	2

struct TDisplayState
{
	u32	nState;		// bits del servicio de TV (HDMI encendido, DVI/HDMI...)
	u32	nWidth;
	u32	nHeight;
	u32	nFrameRate;	// Hz enteros, según el firmware
	u32	nGroup;		// DISPLAY_GROUP_*
	u32	nMode;		// el VIC (CEA) o el número DMT
	u32	nScanMode;	// 1 = entrelazado
};

// Lo que interesa del EDID
struct TEDIDInfo
{
	boolean	bValid;
	unsigned nBlocks;
	u8	VIC[64];	// los modos CEA de la ampliación CEA-861 (SVD)
	unsigned nVICs;
	unsigned nMinVHz;	// el rango de refresco vertical (0 si no lo dice)
	unsigned nMaxVHz;
	unsigned nPrefWidth;	// el modo preferido (primer DTD)
	unsigned nPrefHeight;
	unsigned nPrefHz;
	char	Name[14];
};

class CDisplayMode
{
public:
	CDisplayMode (void);
	~CDisplayMode (void);

	// Arranca VCHIQ y abre los servicios (la primera vez). FALSE si no hay
	boolean Initialize (CInterruptSystem *pInterrupt);
	boolean IsAvailable (void) const	{ return m_bAvailable; }
	const char *GetError (void) const	{ return m_Error; }

	boolean GetState (TDisplayState *pState);
	// Cambia al modo (grupo y número): 0 si el firmware lo acepta
	int SetMode (unsigned nGroup, unsigned nMode);
	// Un modo a medida (hdmi_cvt) y luego DMT 87
	int SetCVT (unsigned nWidth, unsigned nHeight, unsigned nHz);
	// Una orden de vcgencmd; la respuesta, en Response
	int GenCmd (const char *pCommand, CString *pResponse);

	// El EDID (no necesita VCHIQ)
	static boolean ReadEDID (TEDIDInfo *pInfo);

	// El reloj de píxel: el valor del registro y retocarlo en ppm sobre el
	// que había la primera vez (0 = volver a él)
	boolean GetPixelClock (double *pMHz);
	boolean AdjustPixelClock (int nPPM);

private:
	int SendTV (u32 nCommand, const void *pParam, unsigned nParamLen,
		    void *pReply, unsigned nReplyLen);
	boolean WaitMessage (void *hService, void *pBuffer, unsigned nSize, unsigned *pLength,
			     unsigned nTimeoutMs);

private:
	boolean	m_bTried;
	boolean	m_bAvailable;
	CString	m_Error;
	void	*m_pVCHIQ;		// CVCHIQDevice
	void	*m_hInstance;
	void	*m_hTV;			// servicio TVSV
	void	*m_hTVNotify;		// TVNT (sus avisos no se usan, pero hay que abrirlo)
	void	*m_hGenCmd;		// GCMD

	boolean	m_bClockSaved;
	u32	m_nClockOrig[2];	// PLLH: CTRL y FRAC; Pi 4: RM_OFFSET
};

#endif
