//
// kernellogitech.cpp
//
// Logitech K400 Plus: lo que llega por la interfaz HID++ del receptor
// Unifying (la 2, la colección 0xFF00), que Circle no lee.
//
// Las teclas F1-F12 sin Fn (logifn=1, ver SendLogitechFn en kernel.cpp) se
// pierden cuando el teclado se duerme mucho rato: al despertar vuelve a
// enlazar con el receptor y se queda como viene. Solaar (Linux) lo arregla
// así: le pide al receptor los avisos de conexión (registro 0x00, bit
// «wireless» 0x000100) y, con cada aviso 0x41 de enlace hecho, manda otra vez
// los ajustes. Aquí igual: se lee la interfaz, con el aviso 0x41 del K400
// Plus (WPID 404D) se manda la orden y, si el teclado contesta con error
// (dormido o enlazando todavía), se repite cada medio segundo unas veces.
// Leer la interfaz también vacía la cola de respuestas del receptor, que
// antes nadie leía.
//
// Formatos (HID++ 1.0 corto, 7 bytes):
//   10 FF 80 00 00 01 00	escribir el registro 0x00 del receptor (avisos)
//   10 dd 41 pp ff wl wh	aviso de conexión del aparato dd; ff & 0x40 =
//				sin enlace; WPID wh:wl
//   10 dd 8F ss ff ee 00	error HID++ 1.0 (ss:ff = la orden; ee el error)
//   11 dd FF ss ff ee ...	error HID++ 2.0 (largo)
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "kernel.h"
#include <stdio.h>
#include <circle/usb/usbendpoint.h>
#include <circle/usb/usbrequest.h>
#include <circle/usb/usb.h>
#include <circle/timer.h>
#include <circle/util.h>
#include <string.h>

static const char FromKernel[] = "zxcircle";

#define LOGITECH_K400P_WPID	0x404D		// K400 Plus
#define LOGITECH_RETRY_US	500000		// tras un error, otra vez a los 0,5 s
#define LOGITECH_MAX_TRIES	8
#define LOGITECH_BUF_SIZE	64

// Al conectar el receptor: el punto de entrada de la interfaz 2, la lectura
// y los avisos de conexión
void CKernel::LogitechAttach (unsigned nIndex)
{
	m_nLogitechDevice[nIndex] = 1;		// (el primero emparejado, hasta que avise)
	m_nLogitechTries[nIndex] = 0;
	m_nLogitechRetryAt[nIndex] = 0;
	m_nLogitechErrors[nIndex] = 0;
	m_nLogitechGen[nIndex]++;

	CUSBKeyboardDevice *pKeyboard = m_pKeyboards[nIndex];
	if (pKeyboard == 0)
	{
		return;
	}
	CUSBDevice *pDevice = pKeyboard->GetDevice ();

	// el descriptor del punto de entrada de interrupción de la interfaz 2
	const TUSBConfigurationDescriptor *pConfig = pDevice->GetConfigurationDescriptor ();
	if (pConfig == 0)
	{
		return;
	}
	const u8 *p = (const u8 *) pConfig;
	const u8 *pEnd = p + pConfig->wTotalLength;
	const TUSBEndpointDescriptor *pEndpointDesc = 0;
	boolean bInterface = FALSE;
	while (p + 2 <= pEnd && p[0] >= 2 && p + p[0] <= pEnd)
	{
		if (p[1] == DESCRIPTOR_INTERFACE)
		{
			const TUSBInterfaceDescriptor *pIf = (const TUSBInterfaceDescriptor *) p;
			bInterface = pIf->bInterfaceNumber == 2 && pIf->bAlternateSetting == 0;
		}
		else if (bInterface && p[1] == DESCRIPTOR_ENDPOINT)
		{
			const TUSBEndpointDescriptor *pEp = (const TUSBEndpointDescriptor *) p;
			if ((pEp->bEndpointAddress & 0x80) && (pEp->bmAttributes & 0x03) == 0x03)
			{
				pEndpointDesc = pEp;
				break;
			}
		}
		p += p[0];
	}
	if (pEndpointDesc == 0)
	{
		m_Logger.Write (FromKernel, LogWarning, "Logitech ukbd%u: no HID++ endpoint", nIndex + 1);
		return;
	}

	// (el punto y el búfer no se liberan al desconectar: puede quedar una
	// lectura pendiente; son unos pocos bytes por conexión)
	m_pLogitechEndpoint[nIndex] = new CUSBEndpoint (pDevice, pEndpointDesc);
	if (m_pLogitechBuffer[nIndex] == 0)
	{
		m_pLogitechBuffer[nIndex] = new u8[LOGITECH_BUF_SIZE];
	}
	if (m_pLogitechEndpoint[nIndex] == 0 || m_pLogitechBuffer[nIndex] == 0)
	{
		m_pLogitechEndpoint[nIndex] = 0;
		return;
	}
	LogitechStartRead (nIndex);

	// los avisos de conexión del receptor (solo «wireless»: el bit de
	// «programa presente», 0x000800, cambia lo que mandan algunas teclas)
	static const u8 Notify[7] = {0x10, 0xFF, 0x80, 0x00, 0x00, 0x01, 0x00};
	SendLogitechReport (nIndex, Notify);
}

boolean CKernel::LogitechStartRead (unsigned nIndex)
{
	CUSBEndpoint *pEndpoint = m_pLogitechEndpoint[nIndex];
	if (pEndpoint == 0 || m_pKeyboards[nIndex] == 0)
	{
		return FALSE;
	}
	unsigned nSize = pEndpoint->GetMaxPacketSize ();
	if (nSize == 0 || nSize > LOGITECH_BUF_SIZE)
	{
		nSize = LOGITECH_BUF_SIZE;
	}
	CUSBRequest *pURB = new CUSBRequest (pEndpoint, m_pLogitechBuffer[nIndex], nSize);
	if (pURB == 0)
	{
		return FALSE;
	}
	pURB->SetCompletionRoutine (LogitechCompletion,
				    (void *) (uintptr) (nIndex | m_nLogitechGen[nIndex] << 8), this);
	return m_pKeyboards[nIndex]->GetHost ()->SubmitAsyncRequest (pURB);
}

// (en la interrupción del USB) a la cola, y otra lectura
void CKernel::LogitechCompletion (CUSBRequest *pURB, void *pParam, void *pContext)
{
	CKernel *pThis = static_cast<CKernel *> (pContext);
	unsigned nIndex = (uintptr) pParam & 0xFF;
	unsigned nGen = (uintptr) pParam >> 8;
	boolean bOK = pURB->GetStatus () != 0;
	// (si ha fallado, como al desenchufar el receptor, Circle no deja preguntar
	// el tamaño: se para)
	unsigned nLength = bOK ? pURB->GetResultLength () : 0;
	delete pURB;

	if (   nIndex >= MAX_KEYBOARDS
	    || (nGen & 0xFFFFFF) != (pThis->m_nLogitechGen[nIndex] & 0xFFFFFF)
	    || pThis->m_pKeyboards[nIndex] == 0
	    || !pThis->m_bLogitech[nIndex])
	{
		return;				// desconectado: no se lee más
	}
	if (!bOK)
	{
		if (++pThis->m_nLogitechErrors[nIndex] >= 3)
		{
			return;
		}
	}
	else
	{
		pThis->m_nLogitechErrors[nIndex] = 0;
		unsigned nNext = (pThis->m_nLogitechQueueIn + 1) % LOGITECH_QUEUE;
		if (nLength > 0 && nNext != pThis->m_nLogitechQueueOut)
		{
			if (nLength > LOGITECH_REPORT)
			{
				nLength = LOGITECH_REPORT;
			}
			u8 *pSlot = pThis->m_LogitechQueue[pThis->m_nLogitechQueueIn];
			memset (pSlot, 0, LOGITECH_REPORT + 1);
			pSlot[0] = nIndex;
			memcpy (pSlot + 1, pThis->m_pLogitechBuffer[nIndex], nLength);
			pThis->m_nLogitechQueueIn = nNext;
		}
	}
	pThis->LogitechStartRead (nIndex);
}

// Desde UpdateUSB: lo que ha llegado y las repeticiones
void CKernel::LogitechPoll (void)
{
	while (m_nLogitechQueueOut != m_nLogitechQueueIn)
	{
		const u8 *pSlot = m_LogitechQueue[m_nLogitechQueueOut];
		unsigned nIndex = pSlot[0];
		const u8 *r = pSlot + 1;
		m_nLogitechQueueOut = (m_nLogitechQueueOut + 1) % LOGITECH_QUEUE;
		if (nIndex >= MAX_KEYBOARDS || !m_bLogitech[nIndex])
		{
			continue;
		}
		if (m_nLogSD >= 2)
		{
			// (logsd=2) todo lo que llega del receptor por la interfaz 2
			unsigned nLen = r[0] == 0x11 ? LOGITECH_REPORT : 7;
			char Hex[3 * LOGITECH_REPORT + 1];
			for (unsigned i = 0; i < nLen; i++)
			{
				snprintf (Hex + 3 * i, 4, " %02X", r[i]);
			}
			m_Logger.Write (FromKernel, LogNotice, "Logitech ukbd%u <-%s", nIndex + 1, Hex);
		}

		if (r[0] == 0x10 && r[2] == 0x41)
		{
			// aviso de conexión
			unsigned nWPID = r[5] | r[6] << 8;
			boolean bLink = !(r[4] & 0x40);
			m_Logger.Write (FromKernel, LogNotice, "Logitech ukbd%u: device %u (%04X) %s",
					nIndex + 1, r[1], nWPID, bLink ? "linked" : "link lost");
			if (nWPID == LOGITECH_K400P_WPID)
			{
				m_nLogitechDevice[nIndex] = r[1];
				if (bLink && m_bLogitechFn)
				{
					m_nLogitechTries[nIndex] = 0;
					SendLogitechFn (nIndex);
				}
			}
		}
		else if (   r[1] == m_nLogitechDevice[nIndex]
			 && ((r[0] == 0x10 && r[2] == 0x8F) || (r[0] == 0x11 && r[2] == 0xFF))
			 && r[3] == 0x09)
		{
			// error de la orden de las teclas F: otra vez dentro de un rato
			m_Logger.Write (FromKernel, LogNotice, "Logitech ukbd%u: F1-F12 error %02X (try %u)",
					nIndex + 1, r[5], m_nLogitechTries[nIndex]);
			if (m_nLogitechTries[nIndex] < LOGITECH_MAX_TRIES)
			{
				m_nLogitechRetryAt[nIndex] = (CTimer::GetClockTicks () + LOGITECH_RETRY_US) | 1;
			}
		}
		else if (r[1] == m_nLogitechDevice[nIndex] && r[2] == 0x09)
		{
			// la respuesta buena
			m_Logger.Write (FromKernel, LogNotice, "Logitech ukbd%u: F1-F12 OK", nIndex + 1);
			m_nLogitechRetryAt[nIndex] = 0;
		}
	}

	unsigned nNow = CTimer::GetClockTicks ();
	for (unsigned i = 0; i < MAX_KEYBOARDS; i++)
	{
		if (   m_nLogitechRetryAt[i] != 0
		    && (int) (nNow - m_nLogitechRetryAt[i]) >= 0)
		{
			m_nLogitechRetryAt[i] = 0;
			if (m_bLogitech[i])
			{
				SendLogitechFn (i);
			}
		}
	}
}

// Un informe HID++ corto al receptor (SET_REPORT a la interfaz 2)
int CKernel::SendLogitechReport (unsigned nIndex, const u8 *pReport)
{
	CUSBKeyboardDevice *pKeyboard = m_pKeyboards[nIndex];
	if (pKeyboard == 0)
	{
		return -1;
	}
	DMA_BUFFER (u8, Report, 7);
	memcpy (Report, pReport, 7);
	return pKeyboard->GetHost ()->ControlMessage (pKeyboard->GetEndpoint0 (),
				REQUEST_OUT | REQUEST_CLASS | REQUEST_TO_INTERFACE,
				0x09,		// SET_REPORT
				0x0210,		// informe de salida 0x10
				2,		// interfaz HID++ del receptor
				Report, 7);
}
