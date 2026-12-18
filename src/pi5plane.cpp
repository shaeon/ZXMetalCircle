//
// pi5plane.cpp
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// Pi 5: cambio de página con el HVS (ver pi5plane.h).
//
#include "pi5plane.h"

#if RASPPI >= 5

#include <circle/logger.h>
#include <circle/timer.h>
#include <circle/util.h>
#include <stdio.h>

static const char From[] = "pi5plane";

// Barridos que se espera a que el firmware enseñe el framebuffer nuevo
#define TAKE_TRIES		12
// Una página dada ya se ve si ha cambiado el contador de barridos (6 bits:
// da la vuelta en 64) o si ha pasado más de esto (us)
#define PENDING_MAX_US		40000

CPi5Plane *CPi5Plane::Get (void)
{
	static CPi5Plane *s_pThis = 0;
	if (s_pThis == 0)
	{
		s_pThis = new CPi5Plane;
	}
	return s_pThis;
}

CPi5Plane::CPi5Plane (void)
:	m_bTried (FALSE),
	m_bAttached (FALSE),
	m_bTaken (FALSE),
	m_nPitch (0),
	m_nWidth (0),
	m_nHeight (0),
	m_nPages (1),
	m_nFormat (0),
	m_nShown (0),
	m_nPending (-1),
	m_nPendingFrame (0),
	m_nPendingTicks (0),
	m_bScaled (FALSE),
	m_nSrcWidth (0),
	m_nSrcHeight (0),
	m_nDstX (0),
	m_nDstY (0),
	m_nDstWidth (0),
	m_nDstHeight (0),
	m_bNearest (TRUE),
	m_nFlips (0),
	m_nReplaced (0)
{
	strcpy (m_Error, "?");
}

#define SET_ERROR(...)	snprintf (m_Error, sizeof m_Error, __VA_ARGS__)

kms::Hvs *CPi5Plane::GetHvs (void)
{
	if (!m_bTried)
	{
		m_bTried = TRUE;
		m_bAttached = m_Hvs.Attach ();
	}
	return m_bAttached ? &m_Hvs : 0;
}

boolean CPi5Plane::Take (CBcmFrameBuffer *pFrameBuffer, unsigned nWidth, unsigned nHeight,
			 unsigned nPages, u8 *const *ppPages)
{
	m_bTaken = FALSE;
	if (pFrameBuffer == 0 || GetHvs () == 0)
	{
		SET_ERROR ("HVS");
		return FALSE;
	}
	// Con dos se dibujaría en la que aún se ve hasta el barrido siguiente
	if (nPages != PI5PLANE_PAGES)
	{
		CLogger::Get ()->Write (From, LogWarning, "Only %u framebuffer pages", nPages);
		SET_ERROR ("%u pag.", nPages);
		return FALSE;
	}
	u64 nARM = (uintptr) pFrameBuffer->GetBuffer ();
	unsigned nPitch = pFrameBuffer->GetPitch ();

	// La lista del firmware con el framebuffer nuevo: puede tardar un barrido
	// en ponerla. Se vuelve a enganchar el HVS para leerla (y para no pisar
	// la memoria que use ahora el firmware).
	u64 nFW = 0;
	boolean bFound = FALSE;
	for (unsigned i = 0; i < TAKE_TRIES && !bFound; i++)
	{
		m_Hvs.WaitForChange (m_Hvs.FrameCount (), 100);
		if (!m_Hvs.Attach ())
		{
			m_bAttached = FALSE;
			CLogger::Get ()->Write (From, LogWarning, "HVS lost");
			SET_ERROR ("HVS lost");
			return FALSE;
		}
		nFW = m_Hvs.FirmwareAddress ();
		// (la misma alineación dentro de la página de 4 KB que el
		// framebuffer: si no, el firmware aún enseña otra cosa)
		bFound =    nFW != 0
			 && m_Hvs.FirmwarePitch () == nPitch
			 && ((nFW ^ nARM) & 0xFFF) == 0
			 && m_Hvs.FirmwareFormat () != 0;
	}
	if (!bFound)
	{
		CLogger::Get ()->Write (From, LogWarning,
					"The firmware's plane is not the framebuffer (%llx, pitch %u, ARM %llx, pitch %u)",
					(unsigned long long) nFW, m_Hvs.FirmwarePitch (),
					(unsigned long long) nARM, nPitch);
		SET_ERROR ("fw %llx/%u/%x", (unsigned long long) nFW, m_Hvs.FirmwarePitch (), (unsigned) m_Hvs.FirmwareFormat ());
		return FALSE;
	}

	if (ppPages != 0)
	{
		// Páginas propias: solo si el HVS lee la memoria donde el ARM (así
		// lee el framebuffer del firmware); si no, solo leería este
		if (nFW != nARM)
		{
			CLogger::Get ()->Write (From, LogWarning,
						"The HVS reads the framebuffer at %llx, not at %llx",
						(unsigned long long) nFW, (unsigned long long) nARM);
			SET_ERROR ("fw %llx != %llx", (unsigned long long) nFW,
				   (unsigned long long) nARM);
			return FALSE;
		}
		for (unsigned i = 0; i < nPages; i++)
		{
			m_nAddress[i] = (u64) (uintptr) ppPages[i];
		}
	}
	else
	{
		for (unsigned i = 0; i < nPages; i++)
		{
			m_nAddress[i] = nFW + (u64) i * nPitch * nHeight;
		}
	}
	m_nPitch = nPitch;
	m_nWidth = nWidth;
	m_nHeight = nHeight;
	m_nPages = nPages;
	m_nFormat = m_Hvs.FirmwareFormat ();
	m_bScaled = FALSE;			// (lo pone CVideo después, si toca)

	if (!ShowPage (0, FALSE))
	{
		CLogger::Get ()->Write (From, LogWarning, "Cannot show a %ux%u plane", nWidth, nHeight);
		SET_ERROR ("Show");
		m_Hvs.Restore ();
		return FALSE;
	}
	// El HVS tiene que seguir barriendo con nuestra lista
	unsigned nCount = m_Hvs.FrameCount ();
	if (   !m_Hvs.WaitForChange (nCount, 100)
	    || !m_Hvs.WaitForChange (m_Hvs.FrameCount (), 100))
	{
		CLogger::Get ()->Write (From, LogWarning, "The HVS stopped with our list");
		SET_ERROR ("stopped");
		m_Hvs.Restore ();
		return FALSE;
	}

	m_nShown = 0;
	m_nPending = -1;
	m_bTaken = TRUE;
	m_Error[0] = '\0';
	CLogger::Get ()->Write (From, LogNotice,
				"Page flipping by the HVS: %u pages of %ux%u %s, framebuffer at %llx (ARM %llx), format %x",
				nPages, nWidth, nHeight, ppPages != 0 ? "in memory" : "in the framebuffer",
				(unsigned long long) nFW, (unsigned long long) nARM, m_nFormat);
	return TRUE;
}

void CPi5Plane::Release (void)
{
	m_Lock.Acquire ();
	boolean bTaken = m_bTaken;
	m_bTaken = FALSE;
	if (bTaken)
	{
		m_Hvs.Restore ();
	}
	m_Lock.Release ();

	if (bTaken)
	{
		// (la lista del firmware se toma en el barrido siguiente: hasta
		// entonces se sigue leyendo el framebuffer)
		m_Hvs.WaitForChange (m_Hvs.FrameCount (), 100);
	}
}

unsigned CPi5Plane::Flip (unsigned nPage)
{
	m_Lock.Acquire ();
	if (!m_bTaken || nPage >= m_nPages)
	{
		m_Lock.Release ();
		return nPage;
	}

	ShowNext (nPage);

	unsigned nNext = FreePage ();
	m_Lock.Release ();
	return nNext;
}

// Da la página nPage para el barrido siguiente (con m_Lock)
boolean CPi5Plane::ShowNext (unsigned nPage)
{
	unsigned nCount = m_Hvs.FrameCount ();
	if (   m_nPending >= 0
	    && (   nCount != m_nPendingFrame
		|| CTimer::GetClockTicks () - m_nPendingTicks > PENDING_MAX_US))
	{
		m_nShown = m_nPending;		// ya se ve
		m_nPending = -1;
	}

	// Si la anterior aún espera (dos cuadros en un barrido), se cambia por
	// esta sin tocar la lista que se está viendo; la anterior queda libre
	boolean bReplace = m_nPending >= 0;
	if (!ShowPage (nPage, bReplace))
	{
		return FALSE;
	}
	m_nFlips++;
	if (bReplace)
	{
		m_nReplaced++;
	}
	m_nPending = nPage;
	m_nPendingFrame = nCount;
	m_nPendingTicks = CTimer::GetClockTicks ();
	return TRUE;
}

boolean CPi5Plane::SetScale (unsigned nSrcWidth, unsigned nSrcHeight,
			     int x, int y, unsigned nWidth, unsigned nHeight, boolean bNearest)
{
	m_Lock.Acquire ();
	if (!m_bTaken)
	{
		m_bScaled = FALSE;
		m_Lock.Release ();
		return FALSE;
	}

	m_bScaled = nSrcWidth != 0;
	m_nSrcWidth = nSrcWidth;
	m_nSrcHeight = nSrcHeight;
	m_nDstX = x;
	m_nDstY = y;
	m_nDstWidth = nWidth;
	m_nDstHeight = nHeight;
	m_bNearest = bNearest;

	// Se prueba ya con la página de ahora (las páginas se acaban de limpiar):
	// si el HVS no puede (memoria de líneas, tamaños), sin escalar
	unsigned nPage = m_nPending >= 0 ? (unsigned) m_nPending : m_nShown;
	boolean bOK = ShowNext (nPage);
	if (!bOK && m_bScaled)
	{
		CLogger::Get ()->Write (From, LogWarning, "Cannot scale %ux%u to %ux%u",
					nSrcWidth, nSrcHeight, nWidth, nHeight);
		m_bScaled = FALSE;
		ShowNext (nPage);
	}
	else if (bOK && m_bScaled)
	{
		CLogger::Get ()->Write (From, LogNotice, "Scaled by the HVS: %ux%u to %ux%u at %d,%d (%s)",
					nSrcWidth, nSrcHeight, nWidth, nHeight, x, y,
					bNearest ? "sharp" : "smooth");
	}
	boolean bScaled = m_bScaled;
	m_Lock.Release ();
	return bScaled;
}

void CPi5Plane::Reinstall (void)
{
	m_Lock.Acquire ();
	if (m_bTaken)
	{
		// (canal parado: la lista nueva se toma al arrancarlo)
		unsigned nPage = m_nPending >= 0 ? (unsigned) m_nPending : m_nShown;
		if (ShowPage (nPage, FALSE))
		{
			m_nShown = nPage;
			m_nPending = -1;
		}
		else
		{
			m_bTaken = FALSE;
			m_Hvs.Restore ();
		}
	}
	else if (m_bAttached)
	{
		m_Hvs.Restore ();
	}
	m_Lock.Release ();
}

boolean CPi5Plane::ShowPage (unsigned nPage, boolean bReplace)
{
	kms::Plane Plane;
	memset (&Plane, 0, sizeof Plane);
	Plane.address = m_nAddress[nPage];
	Plane.pitch = m_nPitch;
	if (m_bScaled)
	{
		// La imagen del Spectrum arriba a la izquierda de la página; el HVS
		// la amplía a su sitio en la pantalla
		Plane.src_width = m_nSrcWidth;
		Plane.src_height = m_nSrcHeight;
		Plane.x = m_nDstX;
		Plane.y = m_nDstY;
		Plane.width = m_nDstWidth;
		Plane.height = m_nDstHeight;
		Plane.nearest = m_bNearest;
	}
	else
	{
		// Como la enseñaba el firmware: arriba a la izquierda, sin escalar
		// (y sin salirse de la pantalla)
		unsigned nWidth = m_nWidth < m_Hvs.Width () ? m_nWidth : m_Hvs.Width ();
		unsigned nHeight = m_nHeight < m_Hvs.Height () ? m_nHeight : m_Hvs.Height ();
		Plane.src_width = nWidth;
		Plane.src_height = nHeight;
		Plane.x = 0;
		Plane.y = 0;
		Plane.width = nWidth;
		Plane.height = nHeight;
		Plane.nearest = true;
	}
	Plane.alpha = false;
	Plane.format = m_nFormat;

	return bReplace ? m_Hvs.Replace (&Plane, 1) : m_Hvs.Show (&Plane, 1);
}

unsigned CPi5Plane::FreePage (void) const
{
	for (unsigned i = 0; i < m_nPages; i++)
	{
		if (i != m_nShown && (m_nPending < 0 || i != (unsigned) m_nPending))
		{
			return i;
		}
	}
	return m_nShown;			// (no pasa con tres páginas)
}

#endif
