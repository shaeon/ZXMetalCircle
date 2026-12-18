//
// webdaemon.h - Servidor HTTP propio, por trozos (en vez de CHTTPDaemon)
//
// El CHTTPDaemon de Circle guarda la respuesta entera en un búfer (4 MB por
// conexión) y lo que se sube entero en otro, y el heap de Circle nunca vuelve a
// usar un bloque de más de 512 KB una vez liberado: cada conexión perdía al
// menos 4 MB, hasta quedarse la Pi sin memoria, y los ficheros tenían límite
// (4 MB al descargar, 32 MB al subir). Como el servidor web de BM-DOS (del
// mismo autor), este es una tarea con un socket que escucha y un cliente cada
// vez, y los ficheros van entre el socket y la tarjeta en trozos de 16 KB: sin
// más límite que el de FAT32, y la memoria reservada una sola vez.
//
// La interfaz es la de CHTTPDaemon (GetContent, WriteAccessLog), para que las
// páginas sigan igual, más:
//  - SendFileLater: desde GetContent, el fichero se manda después de la
//    cabecera, a trozos (las descargas);
//  - UploadBegin / UploadData / UploadEnd: las subidas (POST multipart), parte
//    a parte, mientras llegan; los campos sueltos del formulario se juntan
//    como «nombre=valor&...» y llegan a UploadBegin y a GetContent.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _zx_webdaemon_h
#define _zx_webdaemon_h

#include <circle/net/http.h>
#include <circle/net/netsubsystem.h>
#include <circle/net/socket.h>
#include <circle/net/ipaddress.h>
#include <circle/sched/task.h>
#include <circle/sched/synchronizationevent.h>
#include <circle/string.h>
#include <circle/types.h>
#include "netstats.h"

#define WEB_CHUNK_SIZE		(16 * 1024)	// los trozos entre el socket y la tarjeta
#define WEB_MAX_HEADER		(8 * 1024)	// la petición sin el cuerpo
#define WEB_MAX_FORM		(16 * 1024)	// un formulario normal, o los campos de uno multipart
#define WEB_HEADER_TIMEOUT	15		// segundos para que llegue la petición
#define WEB_WORKERS		4		// peticiones a la vez (los navegadores abren
						// conexiones de reserva que no mandan nada)

class CWebDaemon : public CTask
{
public:
	// nMaxContentSize: el búfer de las páginas (se reserva una vez)
	// pListener = 0: el que escucha (crea los WEB_WORKERS trabajadores con
	// CreateWorker al arrancar); si no, un trabajador suyo, con sus búferes
	// pedidos una sola vez
	CWebDaemon (CNetSubSystem *pNetSubSystem, unsigned nMaxContentSize, u16 nPort = HTTP_PORT,
		    unsigned nTimeoutSeconds = 60, CWebDaemon *pListener = 0, unsigned nWorker = 0);
	~CWebDaemon (void);

	void Run (void) override;

	// Como en CHTTPDaemon: la página en pBuffer (*pLength: su tamaño máximo y
	// lo que se ha escrito), *ppContentType si no es «text/html»
	virtual THTTPStatus GetContent (const char *pPath, const char *pParams, const char *pFormData,
					u8 *pBuffer, unsigned *pLength, const char **ppContentType) = 0;

	virtual void WriteAccessLog (const CIPAddress &rRemoteIP, THTTPRequestMethod RequestMethod,
				     const char *pRequestURI, THTTPStatus Status, unsigned nContentLength) {}

protected:
	virtual CWebDaemon *CreateWorker (unsigned nWorker) = 0;
	unsigned GetWorker (void) const { return m_nWorker; }	// 1..WEB_WORKERS

	// Medidas de la copia en curso (netstats.h); NetStatsEnd la apunta en el registro
	CNetStats m_NetStats;
	void NetStatsEnd (boolean bComplete);

	// Desde GetContent (que devuelve HTTPOK): la respuesta es este fichero de
	// la tarjeta, que se manda a trozos. pName: el nombre para el navegador
	void SendFileLater (const char *pSDPath, const char *pName);
	// Lo mismo, pero nBytes de relleno desde la memoria, sin la tarjeta (la
	// prueba de velocidad de la red: /speeddown)
	void SendPatternLater (u64 nBytes);
	// Lo que dice Content-Length de la petición en curso (0 si no lo dice)
	u64 GetContentLength (void) const	{ return m_nContentLength; }
	// Lo que ha llegado ya del cuerpo de la petición
	u64 GetBodyReceived (void) const	{ return m_nContentLength - m_nBodyLeft; }
	// Mientras se manda el fichero de SendFileLater, cada MB (para el aviso)
	virtual void SendProgress (const char *pName, u64 nSent, u64 nTotal) {}
	// En un POST multipart, si este campo sin fichero (un <textarea>) llega
	// como uno: UploadBegin con el nombre vacío y luego UploadData
	virtual boolean IsTextUpload (const char *pPath, const char *pName) { return FALSE; }

	// Una petición nueva (antes de nada: para dejar a cero lo de la anterior)
	virtual void RequestStart (void) {}

	// Subidas. UploadBegin, por cada parte con fichero: TRUE si se queda con
	// sus datos (si no, se descartan); UploadData con cada trozo (FALSE: se
	// descarta el resto); UploadEnd al acabar la parte (bComplete: llegó
	// entera y se escribió todo)
	virtual boolean UploadBegin (const char *pPath, const char *pParams, const char *pFormData,
				     const char *pFileName) { return FALSE; }
	virtual boolean UploadData (const u8 *pData, unsigned nLength) { return FALSE; }
	virtual void UploadEnd (boolean bComplete) {}

private:
	void Listen (void);
	void HandleClient (CSocket *pClient);
	boolean ReadHeader (CSocket *pClient);
	int Receive (CSocket *pClient, void *pBuffer, unsigned nLength);
	boolean SendAll (CSocket *pClient, const void *pData, unsigned nLength);
	boolean ReadForm (CSocket *pClient);
	boolean ReadMultipart (CSocket *pClient, const char *pBoundary);
	boolean FillWindow (CSocket *pClient);
	void AddField (const char *pName, const u8 *pValue, unsigned nLength);
	void Respond (CSocket *pClient, THTTPStatus Status, const char *pType, const u8 *pBody, unsigned nLength);
	boolean StreamFile (CSocket *pClient);

private:
	CNetSubSystem *m_pNetSubSystem;
	u16 m_nPort;
	CWebDaemon *m_pListener;
	unsigned m_nWorker;
	CWebDaemon *m_pWorker[WEB_WORKERS];	// (el que escucha)
	CSocket * volatile m_pClient;		// (un trabajador) la conexión que atiende
	CSynchronizationEvent m_Event;
	unsigned m_nTimeout;			// segundos sin recibir nada

	u8 *m_pContent;				// la página (una vez)
	unsigned m_nMaxContent;
	u8 *m_pChunk;				// los trozos de los ficheros (una vez)
	u8 *m_pWindow;				// lo que llega de un multipart, buscando la separación
	unsigned m_nWindow;

	// la petición
	char m_Header[WEB_MAX_HEADER + 1];
	unsigned m_nHeader;			// bytes en m_Header (con lo que llegó del cuerpo)
	unsigned m_nHeaderEnd;			// dónde empieza el cuerpo
	THTTPRequestMethod m_Method;
	char m_URI[HTTP_MAX_URI + 1];
	char m_Path[HTTP_MAX_PATH + 1];
	char m_Params[HTTP_MAX_PARAMS + 1];
	u64 m_nContentLength;
	u64 m_nBodyLeft;			// lo que queda por leer del cuerpo
	char m_ContentType[128];
	boolean m_bContinue;			// Expect: 100-continue
	char m_Form[WEB_MAX_FORM + 1];		// el formulario (o sus campos sueltos)
	unsigned m_nForm;

	// la respuesta por trozos
	CString m_StreamPath;
	CString m_StreamName;
	u64 m_nPatternBytes;			// SendPatternLater (0: un fichero)
};

#endif
