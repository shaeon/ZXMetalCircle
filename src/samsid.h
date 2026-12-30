//
// samsid.h - El SID del SAM Coupé (la interfaz de Quazar), con reSID
//
// El chip de sonido del Commodore 64, en el puerto D4: el registro, en A8-A12.
// Solo se escribe. Va a 1 MHz (6 t-states). Mientras ningún programa lo use, no
// gasta nada.
//
// reSID (third_party/resid), de Dag Lem, da el sonido ciclo a ciclo; aquí se
// saca la media de lo que dura cada muestra.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _zx_samsid_h
#define _zx_samsid_h

#include "audiomixer.h"
#include <circle/types.h>

class SID;

class CSAMSID : public CMixerChip
{
public:
	CSAMSID (void);
	~CSAMSID (void);

	void SetModel8580 (boolean bOn);	// FALSE: el 6581
	boolean Is8580 (void) const		{ return m_b8580; }
	void Reset (void);
	void Write (unsigned nRegister, u8 nValue, int nTstates);
	boolean IsInUse (void) const		{ return m_bInUse; }

	// CMixerChip
	void Sample (int nTstates, int *pLeft, int *pRight) override;
	void EndFrame (int nTstatesFrame) override	{ m_nNow -= nTstatesFrame; }

	enum { STATE_SIZE = 32 + 4 * (2 + 9 * 3) };
	void SaveState (u8 *pBuffer) const;
	void LoadState (const u8 *pBuffer, int nTstates);

private:
	void RunTo (int nTstates);

	SID *m_pSID;
	boolean m_b8580;
	boolean m_bInUse;
	int m_nNow;			// hasta qué t-state del cuadro ha andado
	int m_nArea, m_nCycles;		// lo sumado desde la última muestra
};

#endif
