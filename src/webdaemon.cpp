//
// webdaemon.cpp - Servidor HTTP propio, por trozos (ver webdaemon.h)
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "webdaemon.h"
#include <circle/logger.h>
#include <circle/net/in.h>
#include <circle/sched/scheduler.h>
#include <circle/timer.h>
#include <circle/util.h>
#include <fatfs/ff.h>
#include <stdio.h>
#include <strings.h>

static const char FromWeb[] = "web";

#define WINDOW_SIZE		(2 * WEB_CHUNK_SIZE + 256)
#define MAX_PART_HEADER		2048
#define MAX_BOUNDARY		HTTP_MAX_MULTIPART_BOUNDARY

CWebDaemon::CWebDaemon (CNetSubSystem *pNetSubSystem, unsigned nMaxContentSize, u16 nPort,
			unsigned nTimeoutSeconds, CWebDaemon *pListener, unsigned nWorker)
:	m_pNetSubSystem (pNetSubSystem),
	m_nPort (nPort),
	m_pListener (pListener),
	m_nWorker (nWorker),
	m_pClient (0),
	m_nTimeout (nTimeoutSeconds),
	m_pContent (pListener != 0 ? new u8[nMaxContentSize] : 0),
	m_nMaxContent (nMaxContentSize),
	m_pChunk (pListener != 0 ? new u8[WEB_CHUNK_SIZE] : 0),
	m_pWindow (pListener != 0 ? new u8[WINDOW_SIZE] : 0),
	m_nWindow (0),
	m_nHeader (0),
	m_nHeaderEnd (0),
	m_Method (HTTPRequestMethodUnknown),
	m_nContentLength (0),
	m_nBodyLeft (0),
	m_nForm (0),
	m_nPatternBytes (0)
{
	m_Form[0] = '\0';
	for (unsigned i = 0; i < WEB_WORKERS; i++)
	{
		m_pWorker[i] = 0;
	}
}

CWebDaemon::~CWebDaemon (void)
{
	delete [] m_pWindow;
	delete [] m_pChunk;
	delete [] m_pContent;
}

void CWebDaemon::Run (void)
{
	if (m_pListener == 0)
	{
		Listen ();
		return;
	}

	// Un trabajador: espera a que el que escucha le dé una conexión
	for (;;)
	{
		m_Event.Wait ();
		m_Event.Clear ();
		CSocket *pClient = m_pClient;
		if (pClient == 0)
		{
			continue;
		}
		// (poco tiempo para la petición: los navegadores abren conexiones
		// de reserva que a lo mejor no usan; el cuerpo, con más)
		pClient->SetOptionReceiveTimeout (WEB_HEADER_TIMEOUT * 1000000);
		HandleClient (pClient);
		delete pClient;			// cierra la conexión
		m_pClient = 0;			// (libre otra vez)
	}
}

// Los trabajadores se crean al arrancar y viven siempre, con sus búferes: el
// heap de Circle no vuelve a usar los bloques grandes que se liberan
void CWebDaemon::Listen (void)
{
	for (unsigned i = 0; i < WEB_WORKERS; i++)
	{
		m_pWorker[i] = CreateWorker (i + 1);
	}

	CSocket Listener (m_pNetSubSystem, IPPROTO_TCP);
	if (Listener.Bind (m_nPort) < 0 || Listener.Listen (WEB_WORKERS) < 0)
	{
		CLogger::Get ()->Write (FromWeb, LogError, "Cannot listen on port %u", m_nPort);
		return;
	}

	for (;;)
	{
		CIPAddress ForeignIP;
		u16 nForeignPort;
		CSocket *pClient = Listener.Accept (&ForeignIP, &nForeignPort);
		if (pClient == 0)
		{
			CScheduler::Get ()->MsSleep (100);
			continue;
		}

		// Al primero libre (si están todos ocupados, se espera)
		for (;;)
		{
			CWebDaemon *pFree = 0;
			for (unsigned i = 0; i < WEB_WORKERS && pFree == 0; i++)
			{
				if (m_pWorker[i] != 0 && m_pWorker[i]->m_pClient == 0)
				{
					pFree = m_pWorker[i];
				}
			}
			if (pFree != 0)
			{
				pFree->m_pClient = pClient;
				pFree->m_Event.Set ();
				break;
			}
			CScheduler::Get ()->MsSleep (20);
		}
	}
}

void CWebDaemon::SendFileLater (const char *pSDPath, const char *pName)
{
	m_StreamPath = pSDPath;
	m_StreamName = pName;
	m_nPatternBytes = 0;
}

void CWebDaemon::SendPatternLater (u64 nBytes)
{
	m_StreamPath = "-";
	m_StreamName = "speedtest.bin";
	m_nPatternBytes = nBytes;
}

////////////////////////////////////////////////////////////////////////////////
// Una petición

static const char *StatusText (THTTPStatus Status)
{
	switch (Status)
	{
	case HTTPOK:			return "OK";
	case HTTPBadRequest:		return "Bad Request";
	case HTTPNotFound:		return "Not Found";
	case HTTPRequestEntityTooLarge:	return "Request Entity Too Large";
	case HTTPRequestURITooLong:	return "Request-URI Too Long";
	case HTTPInternalServerError:	return "Internal Server Error";
	case HTTPMethodNotImplemented:	return "Method Not Implemented";
	case HTTPVersionNotSupported:	return "Version Not Supported";
	default:			return "Unknown Error";
	}
}

void CWebDaemon::HandleClient (CSocket *pClient)
{
	RequestStart ();
	m_StreamPath = "";
	m_StreamName = "";
	m_nPatternBytes = 0;
	m_nForm = 0;
	m_Form[0] = '\0';
	m_Path[0] = '\0';
	m_Params[0] = '\0';
	m_URI[0] = '\0';

	THTTPStatus Status = HTTPOK;
	if (!ReadHeader (pClient))
	{
		if (m_nHeader == 0)
		{
			return;			// (no ha llegado nada: se ha ido)
		}
		Status = m_Method == HTTPRequestMethodUnknown && m_URI[0] != '\0' ? HTTPMethodNotImplemented
										   : HTTPBadRequest;
	}
	else if (m_Method == HTTPRequestMethodPost)
	{
		// (curl y otros esperan esto antes de mandar un cuerpo grande)
		static const char Continue[] = "HTTP/1.1 100 Continue\r\n\r\n";
		if (m_bContinue && m_nHeaderEnd == m_nHeader)
		{
			SendAll (pClient, Continue, sizeof Continue - 1);
		}
		pClient->SetOptionReceiveTimeout (m_nTimeout * 1000000);
		if (strncasecmp (m_ContentType, "multipart/form-data", 19) == 0)
		{
			const char *pBoundary = strstr (m_ContentType, "boundary=");
			if (pBoundary == 0 || !ReadMultipart (pClient, pBoundary + 9))
			{
				Status = HTTPBadRequest;
			}
		}
		else if (!ReadForm (pClient))
		{
			Status = m_nContentLength > WEB_MAX_FORM ? HTTPRequestEntityTooLarge : HTTPBadRequest;
		}
	}

	unsigned nLength = m_nMaxContent;
	const char *pType = "text/html";
	if (Status == HTTPOK)
	{
		Status = GetContent (m_Path, m_Params, m_Form, m_pContent, &nLength, &pType);
		if (nLength > m_nMaxContent)
		{
			nLength = m_nMaxContent;
		}
	}

	if (Status == HTTPOK && m_StreamPath.GetLength () > 0)
	{
		if (StreamFile (pClient))
		{
			return;
		}
		Status = HTTPNotFound;
	}

	if (Status != HTTPOK)
	{
		const char *pText = StatusText (Status);
		CString Page;
		Page.Format ("<!DOCTYPE html>\n<html>\n<head><title>%u %s</title></head>\n"
			     "<body><h1>%s</h1></body>\n</html>\n", Status, pText, pText);
		nLength = Page.GetLength ();
		if (nLength > m_nMaxContent)
		{
			nLength = m_nMaxContent;
		}
		memcpy (m_pContent, (const char *) Page, nLength);
		pType = "text/html";
	}

	const u8 *pIP = pClient->GetForeignIP ();
	if (pIP != 0)
	{
		CIPAddress IP (pIP);
		WriteAccessLog (IP, m_Method, m_URI, Status, nLength);
	}

	Respond (pClient, Status, pType, m_pContent, nLength);
}

int CWebDaemon::Receive (CSocket *pClient, void *pBuffer, unsigned nLength)
{
	// (con tiempo de espera: SetOptionReceiveTimeout)
	return pClient->Receive (pBuffer, nLength, 0);
}

boolean CWebDaemon::SendAll (CSocket *pClient, const void *pData, unsigned nLength)
{
	const u8 *p = (const u8 *) pData;
	while (nLength > 0)
	{
		unsigned nPart = nLength < WEB_CHUNK_SIZE ? nLength : WEB_CHUNK_SIZE;
		int n = pClient->Send (p, nPart, 0);
		if (n <= 0)
		{
			return FALSE;
		}
		p += n;
		nLength -= n;
	}
	return TRUE;
}

void CWebDaemon::Respond (CSocket *pClient, THTTPStatus Status, const char *pType, const u8 *pBody,
			  unsigned nLength)
{
	CString Header;
	Header.Format ("HTTP/1.1 %u %s\r\n"
		       "Server: ZXMetalCircle\r\n"
		       "Content-Type: %s\r\n"
		       "Content-Length: %u\r\n"
		       "Connection: close\r\n"
		       "\r\n", Status, StatusText (Status), pType, nLength);
	if (   SendAll (pClient, (const char *) Header, Header.GetLength ())
	    && m_Method != HTTPRequestMethodHead && nLength > 0)
	{
		SendAll (pClient, pBody, nLength);
	}
}

// La línea de la petición y las cabeceras, hasta la línea vacía; lo que llegue
// detrás (el principio del cuerpo) se queda en m_Header desde m_nHeaderEnd
boolean CWebDaemon::ReadHeader (CSocket *pClient)
{
	m_nHeader = 0;
	m_nHeaderEnd = 0;
	m_Method = HTTPRequestMethodUnknown;
	m_nContentLength = 0;
	m_nBodyLeft = 0;
	m_ContentType[0] = '\0';
	m_bContinue = FALSE;

	char *pEnd = 0;
	while (pEnd == 0)
	{
		if (m_nHeader >= WEB_MAX_HEADER)
		{
			return FALSE;
		}
		int n = Receive (pClient, m_Header + m_nHeader, WEB_MAX_HEADER - m_nHeader);
		if (n <= 0)
		{
			return FALSE;
		}
		m_nHeader += n;
		m_Header[m_nHeader] = '\0';
		pEnd = strstr (m_Header, "\r\n\r\n");
	}
	*pEnd = '\0';
	m_nHeaderEnd = pEnd + 4 - m_Header;

	// GET /ruta?parámetros HTTP/1.1
	char *pLine = m_Header;
	char *pNext = strstr (pLine, "\r\n");
	if (pNext != 0)
	{
		*pNext = '\0';
		pNext += 2;
	}
	char *pURI = strchr (pLine, ' ');
	if (pURI == 0)
	{
		return FALSE;
	}
	*pURI++ = '\0';
	char *pVersion = strchr (pURI, ' ');
	if (pVersion == 0 || strncmp (pVersion + 1, "HTTP/1.", 7) != 0)
	{
		return FALSE;
	}
	*pVersion = '\0';
	if (strlen (pURI) > HTTP_MAX_URI)
	{
		return FALSE;
	}
	strcpy (m_URI, pURI);

	if (strcmp (pLine, "GET") == 0)		m_Method = HTTPRequestMethodGet;
	else if (strcmp (pLine, "POST") == 0)	m_Method = HTTPRequestMethodPost;
	else if (strcmp (pLine, "HEAD") == 0)	m_Method = HTTPRequestMethodHead;
	else
	{
		return FALSE;
	}

	char *pQuery = strchr (pURI, '?');
	if (pQuery != 0)
	{
		*pQuery++ = '\0';
		if (strlen (pQuery) > HTTP_MAX_PARAMS)
		{
			return FALSE;
		}
		strcpy (m_Params, pQuery);
	}
	if (strlen (pURI) > HTTP_MAX_PATH || pURI[0] != '/')
	{
		return FALSE;
	}
	strcpy (m_Path, pURI);

	// las cabeceras que importan
	while (pNext != 0 && *pNext != '\0')
	{
		char *pField = pNext;
		pNext = strstr (pField, "\r\n");
		if (pNext != 0)
		{
			*pNext = '\0';
			pNext += 2;
		}
		if (strncasecmp (pField, "Content-Length:", 15) == 0)
		{
			m_nContentLength = strtoull (pField + 15, 0, 10);
		}
		else if (strncasecmp (pField, "Expect:", 7) == 0)
		{
			m_bContinue = strstr (pField + 7, "100-continue") != 0;
		}
		else if (strncasecmp (pField, "Content-Type:", 13) == 0)
		{
			const char *p = pField + 13;
			while (*p == ' ')
			{
				p++;
			}
			strncpy (m_ContentType, p, sizeof m_ContentType - 1);
			m_ContentType[sizeof m_ContentType - 1] = '\0';
		}
	}
	m_nBodyLeft = m_nContentLength;

	return TRUE;
}

// Un formulario normal (application/x-www-form-urlencoded), entero en m_Form
boolean CWebDaemon::ReadForm (CSocket *pClient)
{
	if (m_nContentLength > WEB_MAX_FORM)
	{
		return FALSE;
	}
	unsigned nWant = (unsigned) m_nContentLength;
	unsigned nHave = m_nHeader - m_nHeaderEnd;
	if (nHave > nWant)
	{
		nHave = nWant;
	}
	memcpy (m_Form, m_Header + m_nHeaderEnd, nHave);
	while (nHave < nWant)
	{
		int n = Receive (pClient, m_Form + nHave, nWant - nHave);
		if (n <= 0)
		{
			return FALSE;
		}
		nHave += n;
	}
	m_Form[nHave] = '\0';
	m_nForm = nHave;
	m_nBodyLeft = 0;
	return TRUE;
}

// Más cuerpo al final de la ventana: primero lo que llegó con la cabecera,
// luego del socket (sin pasar de Content-Length). FALSE si no ha llegado nada
boolean CWebDaemon::FillWindow (CSocket *pClient)
{
	unsigned nRoom = WINDOW_SIZE - m_nWindow;
	if (nRoom == 0)
	{
		return FALSE;
	}
	if (m_nHeaderEnd < m_nHeader)
	{
		unsigned n = m_nHeader - m_nHeaderEnd;
		if (n > nRoom)
		{
			n = nRoom;
		}
		memcpy (m_pWindow + m_nWindow, m_Header + m_nHeaderEnd, n);
		m_nHeaderEnd += n;
		m_nWindow += n;
		m_nBodyLeft = m_nBodyLeft > n ? m_nBodyLeft - n : 0;
		return TRUE;
	}
	if (m_nBodyLeft == 0)
	{
		return FALSE;
	}
	unsigned nWant = m_nBodyLeft < nRoom ? (unsigned) m_nBodyLeft : nRoom;
	u64 nWaitStart = CTimer::GetClockTicks64 ();
	int n = Receive (pClient, m_pWindow + m_nWindow, nWant);
	if (m_NetStats.IsActive ())
	{
		m_NetStats.AddWait ((unsigned) (CTimer::GetClockTicks64 () - nWaitStart));
	}
	if (n <= 0)
	{
		return FALSE;
	}
	m_nWindow += n;
	m_nBodyLeft -= n;
	return TRUE;
}

static int Find (const u8 *pData, unsigned nLength, const char *pNeedle, unsigned nNeedle)
{
	if (nLength < nNeedle)
	{
		return -1;
	}
	for (unsigned i = 0; i + nNeedle <= nLength; i++)
	{
		if (pData[i] == (u8) pNeedle[0] && memcmp (pData + i, pNeedle, nNeedle) == 0)
		{
			return i;
		}
	}
	return -1;
}

// «nombre=valor&» al formulario, con el valor codificado como en una URL
void CWebDaemon::AddField (const char *pName, const u8 *pValue, unsigned nLength)
{
	static const char Hex[] = "0123456789ABCDEF";
	CString Field;
	Field.Format ("%s%s=", m_nForm > 0 ? "&" : "", pName);
	for (unsigned i = 0; i < nLength; i++)
	{
		u8 c = pValue[i];
		char Text[4];
		if (   (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')
		    || c == '-' || c == '_' || c == '.')
		{
			Text[0] = c;
			Text[1] = '\0';
		}
		else
		{
			Text[0] = '%';
			Text[1] = Hex[c >> 4];
			Text[2] = Hex[c & 0x0F];
			Text[3] = '\0';
		}
		Field.Append (Text);
	}
	unsigned n = Field.GetLength ();
	if (m_nForm + n <= WEB_MAX_FORM)
	{
		memcpy (m_Form + m_nForm, (const char *) Field, n);
		m_nForm += n;
		m_Form[m_nForm] = '\0';
	}
}

// Un POST multipart/form-data mientras llega: cada fichero a UploadData, a
// trozos; los demás campos a m_Form
boolean CWebDaemon::ReadMultipart (CSocket *pClient, const char *pBoundary)
{
	// la separación entre partes: CRLF "--" y el boundary (la primera, sin
	// CRLF: se pone uno delante del cuerpo para buscarlas todas igual)
	char Delimiter[MAX_BOUNDARY + 8];
	unsigned nBoundary = 0;
	if (*pBoundary == '"')
	{
		pBoundary++;
	}
	while (   pBoundary[nBoundary] != '\0' && pBoundary[nBoundary] != '"'
	       && pBoundary[nBoundary] != ';' && nBoundary < MAX_BOUNDARY)
	{
		nBoundary++;
	}
	if (   nBoundary == 0
	    || (pBoundary[nBoundary] != '\0' && pBoundary[nBoundary] != '"' && pBoundary[nBoundary] != ';'))
	{
		return FALSE;
	}
	memcpy (Delimiter, "\r\n--", 4);
	memcpy (Delimiter + 4, pBoundary, nBoundary);
	unsigned nDelimiter = 4 + nBoundary;

	m_pWindow[0] = '\r';
	m_pWindow[1] = '\n';
	m_nWindow = 2;

	boolean bFirst = TRUE;			// el preámbulo antes de la primera parte
	for (;;)
	{
		// hasta la separación (los datos de la parte o el preámbulo)
		boolean bFile = FALSE, bTaking = FALSE, bWrote = TRUE;
		char Name[64] = "";
		u8 Value[256];
		unsigned nValue = 0;
		if (!bFirst)
		{
			// las cabeceras de la parte, hasta la línea vacía
			int nEnd;
			while ((nEnd = Find (m_pWindow, m_nWindow, "\r\n\r\n", 4)) < 0)
			{
				if (m_nWindow > MAX_PART_HEADER || !FillWindow (pClient))
				{
					return FALSE;
				}
			}
			char Header[MAX_PART_HEADER + 1];
			unsigned nHeader = (unsigned) nEnd < MAX_PART_HEADER ? nEnd : MAX_PART_HEADER;
			memcpy (Header, m_pWindow, nHeader);
			Header[nHeader] = '\0';
			m_nWindow -= nEnd + 4;
			memmove (m_pWindow, m_pWindow + nEnd + 4, m_nWindow);

			// Content-Disposition: form-data; name="f"; filename="juego.tap"
			const char *pName = strstr (Header, " name=\"");
			if (pName == 0)
			{
				pName = strstr (Header, ";name=\"");
			}
			if (pName != 0)
			{
				pName += 7;
				unsigned i = 0;
				while (pName[i] != '"' && pName[i] != '\0' && i < sizeof Name - 1)
				{
					Name[i] = pName[i];
					i++;
				}
				Name[i] = '\0';
			}
			const char *pFileName = strstr (Header, "filename=\"");
			if (pFileName != 0)
			{
				bFile = TRUE;
				pFileName += 10;
				char FileName[HTTP_MAX_PATH + 1];
				unsigned i = 0;
				while (pFileName[i] != '"' && pFileName[i] != '\0' && i < HTTP_MAX_PATH)
				{
					FileName[i] = pFileName[i];
					i++;
				}
				FileName[i] = '\0';
				// (sin fichero elegido llega con el nombre vacío)
				bTaking =    FileName[0] != '\0'
					  && UploadBegin (m_Path, m_Params, m_Form, FileName);
			}
			else if (Name[0] != '\0' && IsTextUpload (m_Path, Name))
			{
				// un campo de texto que va como un fichero (el del editor):
				// a UploadData a trozos, sin el límite de los demás campos
				bFile = TRUE;
				bTaking = UploadBegin (m_Path, m_Params, m_Form, "");
			}
		}

		for (;;)
		{
			int nAt = Find (m_pWindow, m_nWindow, Delimiter, nDelimiter);
			unsigned nData = nAt >= 0 ? (unsigned) nAt
				       : m_nWindow > nDelimiter - 1 ? m_nWindow - (nDelimiter - 1) : 0;
			if (nData > 0 && !bFirst)
			{
				if (bTaking)
				{
					if (!UploadData (m_pWindow, nData))
					{
						bTaking = FALSE;
						bWrote = FALSE;
					}
				}
				else if (!bFile)
				{
					unsigned n = nData < sizeof Value - nValue ? nData : sizeof Value - nValue;
					memcpy (Value + nValue, m_pWindow, n);
					nValue += n;
				}
			}
			m_nWindow -= nData;
			memmove (m_pWindow, m_pWindow + nData, m_nWindow);
			if (nAt >= 0)
			{
				break;
			}
			if (!FillWindow (pClient))
			{
				// cortado a medias
				if (bTaking)
				{
					UploadEnd (FALSE);
				}
				return FALSE;
			}
		}

		// la separación: detrás, "--" (la última) o CRLF (otra parte)
		while (m_nWindow < nDelimiter + 2)
		{
			if (!FillWindow (pClient))
			{
				if (bTaking)
				{
					UploadEnd (FALSE);
				}
				return FALSE;
			}
		}
		boolean bLast = m_pWindow[nDelimiter] == '-' && m_pWindow[nDelimiter + 1] == '-';
		m_nWindow -= nDelimiter + 2;
		memmove (m_pWindow, m_pWindow + nDelimiter + 2, m_nWindow);

		if (bTaking)
		{
			UploadEnd (bWrote);
		}
		else if (!bFirst && !bFile && Name[0] != '\0')
		{
			AddField (Name, Value, nValue);
		}
		bFirst = FALSE;

		if (bLast)
		{
			break;
		}
	}

	// el epílogo, si lo hay, sin más
	while (m_nBodyLeft > 0)
	{
		m_nWindow = 0;
		if (!FillWindow (pClient))
		{
			break;
		}
	}
	m_nWindow = 0;
	return TRUE;
}

// El fichero de SendFileLater, a trozos
boolean CWebDaemon::StreamFile (CSocket *pClient)
{
	FIL File;
	boolean bPattern = m_nPatternBytes > 0;
	if (!bPattern && f_open (&File, m_StreamPath, FA_READ | FA_OPEN_EXISTING) != FR_OK)
	{
		return FALSE;
	}
	FSIZE_t nSize = bPattern ? m_nPatternBytes : f_size (&File);
	if (bPattern)
	{
		for (unsigned i = 0; i < WEB_CHUNK_SIZE; i++)
		{
			m_pChunk[i] = (u8) (i * 7 + (i >> 8));	// (un relleno cualquiera)
		}
	}

	// el nombre entre comillas, sin comillas ni barras dentro y sin lo que no
	// sea ASCII ('_'); y, si tiene letras de fuera (acentos, ruso...), también
	// en UTF-8 con filename* (RFC 6266), que es el que usan los navegadores
	CString Name, NameUTF8;
	boolean bASCII = TRUE;
	for (const char *p = m_StreamName; *p != '\0'; p++)
	{
		u8 b = (u8) *p;
		char c[4] = {b == '"' || b == '\\' || b < ' ' || b >= 0x7F ? '_' : (char) b, '\0'};
		Name.Append (c);
		if (   (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || (b >= '0' && b <= '9')
		    || b == '.' || b == '-' || b == '_')
		{
			NameUTF8.Append (c);
		}
		else
		{
			static const char Hex[] = "0123456789ABCDEF";
			char e[4] = {'%', Hex[b >> 4], Hex[b & 15], '\0'};
			NameUTF8.Append (e);
			bASCII &= b < 0x80;
		}
	}
	CString Extra;
	if (!bASCII)
	{
		Extra.Format ("; filename*=UTF-8''%s", (const char *) NameUTF8);
	}
	CString Header;
	Header.Format ("HTTP/1.1 200 OK\r\n"
		       "Server: ZXMetalCircle\r\n"
		       "Content-Type: application/octet-stream\r\n"
		       "Content-Length: %llu\r\n"
		       "Content-Disposition: attachment; filename=\"%s\"%s\r\n"
		       "Connection: close\r\n"
		       "\r\n", (unsigned long long) nSize, (const char *) Name, (const char *) Extra);

	const u8 *pIP = pClient->GetForeignIP ();
	if (pIP != 0)
	{
		CIPAddress IP (pIP);
		WriteAccessLog (IP, m_Method, m_URI, HTTPOK, (unsigned) nSize);
	}

	if (SendAll (pClient, (const char *) Header, Header.GetLength ()) && m_Method != HTTPRequestMethodHead)
	{
		FSIZE_t nSent = 0;
		m_NetStats.Begin (bPattern ? "download speedtest" : "download", m_StreamName, CTimer::GetClockTicks64 ());
		while (nSent < nSize)
		{
			UINT nRead = 0;
			u64 nT0 = CTimer::GetClockTicks64 ();
			FRESULT Result = FR_OK;
			if (bPattern)
			{
				nRead = nSize - nSent < WEB_CHUNK_SIZE ? (UINT) (nSize - nSent) : WEB_CHUNK_SIZE;
			}
			else
			{
				Result = f_read (&File, m_pChunk, WEB_CHUNK_SIZE, &nRead);
			}
			u64 nT1 = CTimer::GetClockTicks64 ();
			m_NetStats.AddSD ((unsigned) (nT1 - nT0));
			if (Result != FR_OK || nRead == 0)
			{
				break;
			}
			boolean bSent = SendAll (pClient, m_pChunk, nRead);
			m_NetStats.AddWait ((unsigned) (CTimer::GetClockTicks64 () - nT1));
			if (!bSent)
			{
				break;
			}
			m_NetStats.AddBytes (nRead);
			if ((nSent >> 20) != ((nSent + nRead) >> 20))
			{
				SendProgress (m_StreamName, nSent + nRead, nSize);
			}
			nSent += nRead;
		}
		NetStatsEnd (nSent == nSize);
	}
	if (!bPattern)
	{
		f_close (&File);
	}
	return TRUE;
}

// La línea de la copia en el registro (netstats.h)
void CWebDaemon::NetStatsEnd (boolean bComplete)
{
	if (!m_NetStats.IsActive ())
	{
		return;
	}
	CString Context, Line;
	u64 nNow = CTimer::GetClockTicks64 ();	// (con la WiFi, el contexto pregunta al chip)
	if (CNetStats::s_pContext != 0)
	{
		(*CNetStats::s_pContext) (&Context);
	}
	m_NetStats.End (nNow, bComplete, Context, &Line);
	CLogger::Get ()->Write ("web", LogNotice, "%s", (const char *) Line);
}
