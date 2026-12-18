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
// En la Pi 5 el firmware no tiene servicio de TV: el modo lo cambiamos
// nosotros, retemporizando el HDMI con el código de BMC64 (src/kms, GPL 3,
// de BMA800XL): mismo tamaño, mismo framebuffer (el del firmware), solo los
// modos CEA que conoce (720p y 1080p a 50 y 60 Hz). El reloj de píxel, su
// RM_OFFSET como en la Pi 4.
//
// No se arranca nada hasta la primera llamada (Initialize): sin ella, el
// emulador queda como siempre. En QEMU no hay servicio de TV.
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
#include "displaychoose.h"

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
	// Igual, y en la Pi 5, si no, lo que lee src/kms (solo los VIC)
	boolean ReadEDIDInfo (TEDIDInfo *pInfo);

	// La frecuencia en milésimas de Hz, contando nFrames cuadros con el
	// contador del HVS (Pi 5; 0 en las demás)
	unsigned MeasureRefreshMilli (unsigned nFrames);

	// El reloj de píxel: retocarlo en ppm sobre el que puso el firmware con
	// el modo (0 = volver a él). FALSE en la Pi 5
	boolean AdjustPixelClock (int nPPM);
	// Y el CTS del sonido HDMI con él (si suena por HDMI), para que el sonido
	// siga a 48 kHz justos; ForgetCTS, cuando el sonido empieza de nuevo
	void AdjustHDMICTS (int nPPM);
	void ForgetCTS (void)			{ m_nCTSBase = 0; }
	// Los topes de esta Pi, en ppm (lo probado: Pi 4 −5 %/+1 %, Pi 3 ±5 %)
	static void GetClockLimits (int *pMin, int *pMax);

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
	u32	m_nCTSBase;		// el CTS que puso Circle (0: por leer)
	unsigned m_nPort;		// Pi 5: el puerto HDMI (0 o 1)
};

#endif
