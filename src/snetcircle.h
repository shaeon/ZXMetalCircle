//
// snetcircle.h - Red de la Pi (Circle) para los sockets de la Spectranet
//
// Cada socket del W5100 es un CSocket de Circle. Todo es sin bloquear salvo
// Connect (TCP), que detiene la emulación hasta que se conecta o falla. Las
// conexiones entrantes (Listen/Accept) se esperan en una tarea aparte, porque
// el Accept de Circle bloquea.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _zx_snetcircle_h
#define _zx_snetcircle_h

#include "cpucore.h"
#include "spectranet.h"
#include <circle/net/socket.h>

#define SNET_MAX_HANDLES	8

class CAcceptTask;
class CConnectTask;

class CSpectranetCircleNet : public CSpectranetNet
{
public:
	CSpectranetCircleNet (void);
	~CSpectranetCircleNet (void);

	boolean IsAvailable (void);
	int Open (boolean bTCP);
	boolean Bind (int h, u16 nPort);
	boolean ConnectStart (int h, const u8 *pIP, u16 nPort);
	int ConnectStatus (int h);
	boolean Listen (int h);
	int Accept (int h);
	int Send (int h, const u8 *pData, unsigned nLength);
	int SendTo (int h, const u8 *pData, unsigned nLength, const u8 *pIP, u16 nPort);
	int Recv (int h, u8 *pBuffer, unsigned nSize);
	int RecvFrom (int h, u8 *pBuffer, unsigned nSize, u8 *pIP, u16 *pPort);
	void Close (int h);
	boolean GetConfig (u8 *pIP, u8 *pMask, u8 *pGateway, u8 *pDNS);

private:
	CSocket *Get (int h)	{ return h >= 0 && h < SNET_MAX_HANDLES ? m_pSocket[h] : 0; }
	int NewHandle (CSocket *pSocket);

	CSocket *m_pSocket[SNET_MAX_HANDLES];
	CAcceptTask *m_pAccept[SNET_MAX_HANDLES];
	CConnectTask *m_pConnect[SNET_MAX_HANDLES];
	static boolean IsUnreachable (const u8 *pIP);
};

// Lo mismo para la máquina, que usa los sockets también a mitad del cuadro:
// los de Circle son del núcleo 0 (cpucore.h)
class CSpectranetCore0Net : public CSpectranetNet
{
public:
	CSpectranetCore0Net (CSpectranetNet *pNet) : m_pNet (pNet) {}

	boolean IsAvailable (void) override
		{ boolean r; OnCore0 ([&] { r = m_pNet->IsAvailable (); }); return r; }
	int Open (boolean bTCP) override
		{ int r; OnCore0 ([&] { r = m_pNet->Open (bTCP); }); return r; }
	boolean Bind (int h, u16 nPort) override
		{ boolean r; OnCore0 ([&] { r = m_pNet->Bind (h, nPort); }); return r; }
	boolean ConnectStart (int h, const u8 *pIP, u16 nPort) override
		{ boolean r; OnCore0 ([&] { r = m_pNet->ConnectStart (h, pIP, nPort); }); return r; }
	int ConnectStatus (int h) override
		{ int r; OnCore0 ([&] { r = m_pNet->ConnectStatus (h); }); return r; }
	boolean Listen (int h) override
		{ boolean r; OnCore0 ([&] { r = m_pNet->Listen (h); }); return r; }
	int Accept (int h) override
		{ int r; OnCore0 ([&] { r = m_pNet->Accept (h); }); return r; }
	int Send (int h, const u8 *pData, unsigned nLength) override
		{ int r; OnCore0 ([&] { r = m_pNet->Send (h, pData, nLength); }); return r; }
	int SendTo (int h, const u8 *pData, unsigned nLength, const u8 *pIP, u16 nPort) override
		{ int r; OnCore0 ([&] { r = m_pNet->SendTo (h, pData, nLength, pIP, nPort); }); return r; }
	int Recv (int h, u8 *pBuffer, unsigned nSize) override
		{ int r; OnCore0 ([&] { r = m_pNet->Recv (h, pBuffer, nSize); }); return r; }
	int RecvFrom (int h, u8 *pBuffer, unsigned nSize, u8 *pIP, u16 *pPort) override
		{ int r; OnCore0 ([&] { r = m_pNet->RecvFrom (h, pBuffer, nSize, pIP, pPort); }); return r; }
	void Close (int h) override
		{ OnCore0 ([&] { m_pNet->Close (h); }); }
	boolean GetConfig (u8 *pIP, u8 *pMask, u8 *pGateway, u8 *pDNS) override
		{ boolean r; OnCore0 ([&] { r = m_pNet->GetConfig (pIP, pMask, pGateway, pDNS); }); return r; }

private:
	CSpectranetNet *m_pNet;
};

#endif
