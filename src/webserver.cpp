//
// webserver.cpp - Servidor web de ZXMetalCircle: navegador de la SD con subida,
//                 descarga, borrado, creación de carpetas y carga en el Spectrum
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "webserver.h"
#include "webfiles.h"
#include "filetypes.h"
#include "zipfile.h"
#include <circle/bcmrandom.h>
#include "i18n.h"
#include "exclusions.h"
#include "version.h"
#include "download/zxinfo.h"
#include "download/circleglue.h"
#include "filecopy.h"
#include "optcheck.h"
#include "settings.h"
#include "logring.h"
#include "romlabels.h"
#include <circle/sched/scheduler.h>
#include <circle/sched/task.h>
#include <circle/logger.h>
#include <circle/util.h>
#include <circle/timer.h>
#include <fatfs/ff.h>

#define MAX_PAGE_SIZE		(2 * 1024 * 1024)	// las páginas (el búfer se reserva una vez); los
							// ficheros van a trozos, sin límite de tamaño
#define REQUEST_TIMEOUT		60			// segundos sin recibir nada
#define EDIT_MAX_SIZE		(256 * 1024)		// lo más grande que abre el editor de textos

////////////////////////////////////////////////////////////////////////////////
// Utilidades para la web

static const char *FindLast (const char *pString, char ch)
{
	const char *pLast = 0;
	for (; *pString != '\0'; pString++)
	{
		if (*pString == ch)
		{
			pLast = pString;
		}
	}
	return pLast;
}

static int HexValue (char ch)
{
	if (ch >= '0' && ch <= '9') return ch - '0';
	if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
	if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
	return -1;
}

static void URLDecode (const char *pIn, unsigned nInLen, char *pOut, unsigned nOutSize)
{
	unsigned o = 0;
	for (unsigned i = 0; i < nInLen && pIn[i] != '\0' && o < nOutSize - 1; i++)
	{
		if (pIn[i] == '+')
		{
			pOut[o++] = ' ';
		}
		else if (   pIn[i] == '%' && i + 2 < nInLen
			 && HexValue (pIn[i + 1]) >= 0 && HexValue (pIn[i + 2]) >= 0)
		{
			pOut[o++] = (char) (HexValue (pIn[i + 1]) * 16 + HexValue (pIn[i + 2]));
			i += 2;
		}
		else
		{
			pOut[o++] = pIn[i];
		}
	}
	pOut[o] = '\0';
}

// Busca "nombre=valor" en los parámetros de la URL y lo decodifica
static boolean GetParam (const char *pParams, const char *pName, char *pOut, unsigned nOutSize)
{
	size_t nNameLen = strlen (pName);
	const char *p = pParams;
	while (p != 0 && *p != '\0')
	{
		const char *pEnd = strchr (p, '&');
		unsigned nLen = pEnd != 0 ? pEnd - p : strlen (p);
		if (nLen > nNameLen && strncmp (p, pName, nNameLen) == 0 && p[nNameLen] == '=')
		{
			URLDecode (p + nNameLen + 1, nLen - nNameLen - 1, pOut, nOutSize);
			return TRUE;
		}
		p = pEnd != 0 ? pEnd + 1 : 0;
	}

	pOut[0] = '\0';
	return FALSE;
}

static void URLEncode (const char *pIn, CString *pOut)
{
	static const char Hex[] = "0123456789ABCDEF";
	*pOut = "";
	for (const unsigned char *p = (const unsigned char *) pIn; *p != '\0'; p++)
	{
		char Buf[4];
		if (   (*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9')
		    || *p == '-' || *p == '_' || *p == '.' || *p == '/')
		{
			Buf[0] = *p;
			Buf[1] = '\0';
		}
		else
		{
			Buf[0] = '%';
			Buf[1] = Hex[*p >> 4];
			Buf[2] = Hex[*p & 15];
			Buf[3] = '\0';
		}
		pOut->Append (Buf);
	}
}

static void HTMLEscape (const char *pIn, CString *pOut)
{
	*pOut = "";
	for (const char *p = pIn; *p != '\0'; p++)
	{
		switch (*p)
		{
		case '<':  pOut->Append ("&lt;");	break;
		case '>':  pOut->Append ("&gt;");	break;
		case '&':  pOut->Append ("&amp;");	break;
		case '"':  pOut->Append ("&quot;");	break;
		default:
			{
				char Buf[2] = {*p, '\0'};
				pOut->Append (Buf);
			}
			break;
		}
	}
}

// Ruta relativa a la SD, sin ".." ni barras invertidas; devuelve "" si no vale
// Lo que usa el emulador (lo registra el kernel)
static TWebInUse s_pInUse = 0;
static void *s_pInUseParam = 0;

void WebSetInUseCheck (TWebInUse pFunc, void *pParam)
{
	s_pInUse = pFunc;
	s_pInUseParam = pParam;
}

static bool InUse (const char *pPath)
{
	return s_pInUse != 0 && (*s_pInUse) (pPath, s_pInUseParam);
}

// Lo del sistema, mientras esté protegido (webprotect=1, en la configuración
// de la Pi: desde la web no se puede cambiar)
static bool Protected (const char *pPath)
{
	return WebProtect () && WebIsSystem (pPath);
}

static bool ProtectedFolder (const char *pDir)
{
	return WebProtect () && WebIsSystemFolder (pDir);
}

// Código de seguridad: va en todos los enlaces y formularios de la página, y
// se exige en lo que cambia algo. Una página de fuera no lo conoce, así que no
// puede hacer que el navegador borre o cargue algo con un enlace escondido
static char s_CSRF[20] = "";

// Lo que se está moviendo: "mover" lo marca, se navega a la carpeta de destino
// y "Pegar aquí" lo mueve. Una sola cosa a la vez (la web es para una persona)
static char s_Cut[HTTP_MAX_PATH + 1] = "";
static bool s_bCutCopy = false;		// "copiar" en vez de "mover": se pega una copia

static bool IsHardDisk (const char *pName);
static void BusyFile (const char *pFormat, const char *pPath, unsigned nSize);
static void BusyProgress (const char *pFormat, const char *pPath, u64 nDone, u64 nTotal);
static const char *BaseOf (const char *pPath);

static bool ValidCSRF (const char *pParams, const char *pFormData);
static boolean ConfigRequest (const char *pChanges, CString *pResult);
static const TWebDebug *s_pDebug = 0;		// el depurador (WebSetDebug)
static boolean HaveSettings (void);

static boolean CleanPath (const char *pIn, char *pOut, unsigned nOutSize)
{
	if (strstr (pIn, "..") != 0 || strchr (pIn, '\\') != 0 || strchr (pIn, ':') != 0)
	{
		return FALSE;
	}

	while (*pIn == '/')
	{
		pIn++;
	}

	strncpy (pOut, pIn, nOutSize - 1);
	pOut[nOutSize - 1] = '\0';

	size_t nLen = strlen (pOut);
	while (nLen > 0 && pOut[nLen - 1] == '/')
	{
		pOut[--nLen] = '\0';
	}

	return TRUE;
}

static boolean HasExtension (const char *pName, const char *pExt)
{
	size_t nLen = strlen (pName);
	size_t nExtLen = strlen (pExt);
	return nLen > nExtLen && strcasecmp (pName + nLen - nExtLen, pExt) == 0;
}

static const char PageStyle[] =
	"<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">"
	"<title>ZXMetalCircle</title><style>"
	"body{font-family:sans-serif;background:#10123a;color:#e8e8e8;margin:0;padding:12px}"
	"h1{color:#eeeb46;font-size:1.3em;margin:0 0 4px}"
	"a{color:#7fd6ff}.st{color:#8a8ca0;font-size:.9em}"
	".msg{background:#36efde;color:#000;padding:6px;margin:8px 0;white-space:pre-line;overflow-wrap:anywhere}"
	"table{border-collapse:collapse;width:100%}table.f{table-layout:fixed}"
	"td{padding:6px;border-bottom:1px solid #2a2c5a;vertical-align:middle}"
	"td.n{overflow:hidden;text-overflow:ellipsis;white-space:nowrap}"
	"td.s{text-align:right;color:#8a8ca0;white-space:nowrap;width:5.5em}"
	"form{margin:10px 0;padding:8px;background:#1c1f55;display:flex;flex-wrap:wrap;gap:6px;align-items:center}"
	"form input[name=q],form input[name=n]{flex:1;min-width:8em;max-width:20em}input[type=file]{max-width:100%}"
	"form.i{display:inline;margin:0;padding:0;background:none}"
	"form.i button,.cut a{background:none;border:0;color:#7fd6ff;padding:0;font:inherit;"
	"text-decoration:underline;cursor:pointer}"
	".pr{color:#8a8ca0}.cut{background:#3a3d8a;padding:6px;margin:8px 0}"
	"td.a{position:relative;width:2.2em;text-align:right}.t{display:none}"
	"label.m{display:inline-block;padding:0 .5em;font-size:1.4em;line-height:1;color:#7fd6ff;cursor:pointer}"
	".acts{display:none;position:absolute;right:4px;top:100%;z-index:5;background:#1c1f55;"
	"border:1px solid #3a3d8a;min-width:11em;text-align:left;padding:4px 0}"
	".t:checked~.acts{display:block}"
	".acts>*,.acts>form.i{display:block;padding:9px 14px;white-space:nowrap}"
	".acts a{text-decoration:none}.acts form.i button{text-decoration:none;padding:0;text-align:left}"
	"@media(min-width:720px){td.s{width:6em}td.a{width:auto;white-space:nowrap;text-align:left}"
	"label.m{display:none}.acts{display:inline;position:static;background:none;border:0;"
	"min-width:0;padding:0}.acts>*,.acts>form.i{display:inline;padding:0;margin-right:.7em}"
	".acts a,.acts form.i button{text-decoration:underline}}"
	"</style></head><body>";

static bool IsHardDisk (const char *pName)
{
	return GetFileKind (pName) == FileHardDisk;
}

// Texto para JavaScript entre comillas simples: sin comillas simples ni '\'
static void JSText (const char *pText, CString *pOut)
{
	*pOut = "";
	for (const char *p = pText; *p != '\0'; p++)
	{
		char c[2] = {*p == '\'' || *p == '\\' ? ' ' : *p, '\0'};
		pOut->Append (c);
	}
}

////////////////////////////////////////////////////////////////////////////////
// Servidor web

CZXWebServer::CZXWebServer (CNetSubSystem *pNetSubSystem, CZXWebServer *pListener, unsigned nWorker)
:	CWebDaemon (pNetSubSystem, MAX_PAGE_SIZE, HTTP_PORT, REQUEST_TIMEOUT, pListener, nWorker),
	m_pNet (pNetSubSystem),
	m_bUploadOpen (FALSE),
	m_bUploadExists (FALSE),
	m_nUploadSaved (0),
	m_nUploadParts (0),
	m_nUploadFailed (0),
	m_nUploadShownMB (0),
	m_pEdit (0),
	m_nEdit (0),
	m_bEditing (FALSE),
	m_bEditSaved (FALSE)
{
	m_bSpeedUp = FALSE;
	m_Token[0] = '\0';
	if (s_CSRF[0] == '\0')
	{
		CBcmRandomNumberGenerator Random;
		CString Code;
		Code.Format ("%08x%08x", Random.GetNumber (), Random.GetNumber ());
		strncpy (s_CSRF, Code, sizeof s_CSRF - 1);
	}
}

CWebDaemon *CZXWebServer::CreateWorker (unsigned nWorker)
{
	return new CZXWebServer (m_pNet, this, nWorker);
}

void CZXWebServer::WriteAccessLog (const CIPAddress &rRemoteIP, THTTPRequestMethod RequestMethod,
				   const char *pRequestURI, THTTPStatus Status, unsigned nContentLength)
{
	// sin registro: el puerto serie va lento y no aporta nada al usuario
}

////////////////////////////////////////////////////////////////////////////////
// Contraseña (webpass=): el servidor web de Circle no da las cabeceras de la
// petición (ni cookies ni Authorization) ni deja poner cabeceras en la
// respuesta, así que no hay contraseña "del navegador". Tras entrar con la
// contraseña se crea una clave de sesión al azar, que va en cada enlace y
// formulario de las páginas (parámetro k). Las claves se pierden al apagar.
// Va sin cifrar (HTTP): protege de curiosos de la red local, no de espías.

#define MAX_SESSIONS		6
#define LOGIN_MAX_FAILS		5
#define LOGIN_LOCK_SECONDS	30

static char s_Sessions[MAX_SESSIONS][17];
static unsigned s_nNextSession = 0;
static unsigned s_nLoginFails = 0;
static unsigned s_nLoginLockUntil = 0;		// segundos (CTimer::GetUptime)
static u64 s_nRandom = 0;

static u64 Random64 (void)
{
	if (s_nRandom == 0)
	{
		s_nRandom = CTimer::GetClockTicks64 () * 0x9E3779B97F4A7C15ULL | 1;
	}
	s_nRandom ^= CTimer::GetClockTicks64 ();	// mezcla el momento de cada petición
	s_nRandom ^= s_nRandom << 13;
	s_nRandom ^= s_nRandom >> 7;
	s_nRandom ^= s_nRandom << 17;
	return s_nRandom;
}

static boolean ValidSession (const char *pToken)
{
	if (strlen (pToken) != 16)
	{
		return FALSE;
	}
	for (unsigned i = 0; i < MAX_SESSIONS; i++)
	{
		if (s_Sessions[i][0] != '\0' && strcmp (s_Sessions[i], pToken) == 0)
		{
			return TRUE;
		}
	}
	return FALSE;
}

static const char *NewSession (void)
{
	char *pSlot = s_Sessions[s_nNextSession];
	s_nNextSession = (s_nNextSession + 1) % MAX_SESSIONS;
	u64 nValue = Random64 ();
	static const char Hex[] = "0123456789abcdef";
	for (unsigned i = 0; i < 16; i++)
	{
		pSlot[i] = Hex[(nValue >> (4 * i)) & 15];
	}
	pSlot[16] = '\0';
	return pSlot;
}

// Añade la clave de sesión a la página: a los enlaces internos (href="/...")
// y a la acción de los formularios POST como ?k=, y a todos los formularios
// como campo oculto (el navegador quita la parte ?... de la acción de un GET).
// Se escribe en un búfer reservado de una vez: añadir carácter a carácter a
// un CString lo copia entero cada vez y una carpeta grande tardaría mucho.
void CZXWebServer::AddToken (CString *pHtml)
{
	const char *pIn = *pHtml;
	unsigned nInLen = strlen (pIn);

	// lo que se añade: el código de seguridad y, con contraseña, la clave
	CString QueryText, HiddenText;
	if (m_Token[0] != '\0')
	{
		QueryText.Format ("k=%s&t=%s", m_Token, s_CSRF);
		HiddenText.Format ("<input type=\"hidden\" name=\"k\" value=\"%s\">"
				   "<input type=\"hidden\" name=\"t\" value=\"%s\">", m_Token, s_CSRF);
	}
	else
	{
		QueryText.Format ("t=%s", s_CSRF);
		HiddenText.Format ("<input type=\"hidden\" name=\"t\" value=\"%s\">", s_CSRF);
	}
	const char *Hidden = HiddenText;
	unsigned nHidden = strlen (Hidden);
	const char *pQuery = QueryText;
	unsigned nToken = strlen (pQuery);

	// cuántos sitios: cada uno añade como mucho la clave o el campo oculto
	unsigned nPlaces = 0;
	for (const char *q = pIn; (q = strchr (q, '<')) != 0; q++)
	{
		nPlaces++;
	}
	unsigned nMax = nInLen + nPlaces * (nHidden + nToken + 4) + 1;
	char *pOut = new char[nMax];
	if (pOut == 0)
	{
		return;
	}
	unsigned nOut = 0;
	auto Put = [&] (const char *pText, unsigned nLen)
	{
		if (nOut + nLen < nMax)
		{
			memcpy (pOut + nOut, pText, nLen);
			nOut += nLen;
		}
	};

	const char *p = pIn;
	boolean bInForm = FALSE;		// dentro de una etiqueta <form ...>
	boolean bPostForm = FALSE;
	while (*p != '\0')
	{
		if (strncmp (p, "<form", 5) == 0)
		{
			const char *pClose = strchr (p, '>');
			bInForm = pClose != 0;
			bPostForm = FALSE;
			for (const char *q = p; pClose != 0 && q + 13 <= pClose; q++)
			{
				if (strncmp (q, "method=\"post\"", 13) == 0)
				{
					bPostForm = TRUE;
				}
			}
		}

		boolean bHref = strncmp (p, "href=\"/", 7) == 0;
		boolean bAction = bInForm && bPostForm && strncmp (p, "action=\"/", 9) == 0;
		if (bHref || bAction)
		{
			const char *pOpen = strchr (p, '"');
			const char *pEnd = pOpen != 0 ? strchr (pOpen + 1, '"') : 0;
			if (pEnd != 0)
			{
				boolean bQuery = FALSE;
				for (const char *q = p; q < pEnd; q++)
				{
					bQuery |= *q == '?';
				}
				Put (p, pEnd - p);
				Put (bQuery ? "&" : "?", 1);
				Put (pQuery, nToken);
				p = pEnd;
				continue;
			}
		}

		if (*p == '>' && bInForm)
		{
			Put (">", 1);
			Put (Hidden, nHidden);	// detrás de la etiqueta <form ...>
			bInForm = FALSE;
			p++;
			continue;
		}

		Put (p, 1);
		p++;
	}
	pOut[nOut] = '\0';
	*pHtml = pOut;
	delete [] pOut;
}

THTTPStatus CZXWebServer::SendLogin (const char *pMessage, u8 *pBuffer, unsigned *pLength)
{
	CString Html, Line;
	Html.Format ("<!DOCTYPE html><html lang=\"%s\"><head><meta charset=\"utf-8\">"
		     "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">"
		     "<title>ZXMetalCircle</title><style>"
		     "body{font-family:sans-serif;background:#10123a;color:#e8e8e8;margin:0;padding:12px}"
		     "h1{color:#eeeb46;font-size:1.3em}.msg{background:#36efde;color:#000;padding:6px;margin:8px 0}"
		     "form{margin:10px 0;padding:8px;background:#1c1f55}"
		     "</style></head><body>", CI18n::Get ()->GetLanguage ());
	Line.Format ("<h1>ZXMetalCircle %s</h1>", ZXCIRCLE_VERSION);
	Html.Append (Line);
	if (pMessage != 0 && *pMessage != '\0')
	{
		Line.Format ("<div class=\"msg\">%s</div>", pMessage);
		Html.Append (Line);
	}
	Line.Format ("<form method=\"post\" action=\"/login\">%s <input type=\"password\" name=\"p\" autofocus> "
		     "<input type=\"submit\" value=\"%s\"></form></body></html>",
		     T ("Contraseña:"), T ("Entrar"));
	Html.Append (Line);

	unsigned nLen = Html.GetLength ();
	if (nLen > *pLength)
	{
		return HTTPContentBufferTooSmall;
	}
	memcpy (pBuffer, (const char *) Html, nLen);
	*pLength = nLen;
	return HTTPOK;
}

THTTPStatus CZXWebServer::GetContent (const char *pPath, const char *pParams, const char *pFormData,
				      u8 *pBuffer, unsigned *pLength, const char **ppContentType)
{
	char Arg[HTTP_MAX_PATH + 1];
	char Clean[HTTP_MAX_PATH + 1];

	// contraseña: sin una clave de sesión válida, solo la página de entrada
	m_Token[0] = '\0';
	const char *pPassword = WebPassword ();
	if (*pPassword != '\0')
	{
		if (strcmp (pPath, "/login") == 0)
		{
			char Try[40];
			GetParam (pFormData, "p", Try, sizeof Try);
			unsigned nNow = CTimer::Get ()->GetUptime ();
			if (nNow < s_nLoginLockUntil)
			{
				return SendLogin (T ("Demasiados intentos: espera unos segundos"), pBuffer, pLength);
			}
			if (strcmp (Try, pPassword) != 0)
			{
				if (++s_nLoginFails >= LOGIN_MAX_FAILS)
				{
					s_nLoginFails = 0;
					s_nLoginLockUntil = nNow + LOGIN_LOCK_SECONDS;
				}
				return SendLogin (T ("Contraseña incorrecta"), pBuffer, pLength);
			}
			s_nLoginFails = 0;
			strcpy (m_Token, NewSession ());
			return SendDirectory ("", "", pBuffer, pLength);
		}
		char Token[24];
		GetParam (pParams, "k", Token, sizeof Token);
		if (!ValidSession (Token))
		{
			if (strncmp (pPath, "/sd/", 4) == 0)
			{
				return HTTPNotFound;		// (Circle no tiene 403)
			}
			return SendLogin ("", pBuffer, pLength);
		}
		strcpy (m_Token, Token);
	}

	// solo lectura: nada de subir, borrar, crear carpetas ni descargar a la SD
	boolean bReadOnly = WebMode () == 2;

	// /sd/<ruta>: descarga de un fichero
	if (strncmp (pPath, "/sd/", 4) == 0)
	{
		URLDecode (pPath + 4, strlen (pPath + 4), Arg, sizeof Arg);
		if (!CleanPath (Arg, Clean, sizeof Clean))
		{
			return HTTPBadRequest;
		}
		return SendFile (Clean);
	}

	GetParam (pParams, "d", Arg, sizeof Arg);
	if (!CleanPath (Arg, Clean, sizeof Clean))
	{
		Clean[0] = '\0';
	}

	CString Message;

	boolean bChanges =    strcmp (pPath, "/up") == 0 || strcmp (pPath, "/del") == 0
			   || strcmp (pPath, "/mkdir") == 0 || strcmp (pPath, "/bajar") == 0
			   || strcmp (pPath, "/ren") == 0 || strcmp (pPath, "/mv") == 0
			   || strcmp (pPath, "/cp") == 0 || strcmp (pPath, "/edsave") == 0
			   || (strcmp (pPath, "/config") == 0 && pFormData != 0 && *pFormData != '\0')
			   || strcmp (pPath, "/pi") == 0 || strcmp (pPath, "/dbgcmd") == 0;
	if ((bChanges || strcmp (pPath, "/load") == 0) && !ValidCSRF (pParams, pFormData))
	{
		Message = T ("Petición caducada: vuelve a cargar la página");
	}
	else if (bReadOnly && bChanges)
	{
		Message = T ("La web está en modo solo lectura");
	}
	else if (strcmp (pPath, "/ren") == 0)
	{
		Message = Rename (pParams);
	}
	else if (strcmp (pPath, "/mv") == 0)
	{
		Message = Move (pParams);
	}
	else if (strcmp (pPath, "/cp") == 0)
	{
		Message = Copy (pParams);
	}
	else if (strncmp (pPath, "/debug", 6) == 0 || strncmp (pPath, "/dbg", 4) == 0)
	{
		if (!WebDebug () || s_pDebug == 0)
		{
			if (strcmp (pPath, "/debug") != 0)
			{
				return HTTPNotFound;
			}
			Message = T ("El depurador por la web está apagado («Depurador por web», página 9, en la Pi)");
		}
		else if (strcmp (pPath, "/debug") == 0)
		{
			return SendDebug (pBuffer, pLength);
		}
		else if (strcmp (pPath, "/dbgdata") == 0)
		{
			return SendDebugData (pParams, pBuffer, pLength, ppContentType);
		}
		else if (strcmp (pPath, "/dbglabels.js") == 0)
		{
			return SendDebugLabels (pBuffer, pLength, ppContentType);
		}
		else if (strcmp (pPath, "/dbgcmd") == 0)
		{
			char Cmd[96];
			if (GetParam (pFormData, "c", Cmd, sizeof Cmd))
			{
				s_pDebug->pCommand (Cmd, s_pDebug->pParam);
			}
			*ppContentType = "text/plain";
			*pLength = 2;
			memcpy (pBuffer, "ok", 2);
			return HTTPOK;
		}
		else
		{
			return HTTPNotFound;
		}
	}
	else if (strcmp (pPath, "/speeddown") == 0 || strcmp (pPath, "/speedup") == 0)
	{
		// la prueba de velocidad de la red (página del registro): bajar
		// mb= MB de relleno desde la memoria, o subirlos (se tiran: ver
		// UploadBegin); sin la tarjeta, para separar la red de la SD
		if (!WebLog ())
		{
			return HTTPNotFound;
		}
		if (pPath[6] == 'd')
		{
			char MB[8];
			unsigned nMB = 0;
			if (GetParam (pParams, "mb", MB, sizeof MB))
			{
				for (const char *p = MB; *p >= '0' && *p <= '9'; p++)
				{
					nMB = nMB * 10 + (*p - '0');
				}
			}
			if (nMB < 1 || nMB > 256)
			{
				nMB = 16;
			}
			SendPatternLater ((u64) nMB << 20);
		}
		*ppContentType = "text/plain";
		*pLength = 2;
		memcpy (pBuffer, "ok", 2);
		return HTTPOK;
	}
	else if (strcmp (pPath, "/log") == 0 || strcmp (pPath, "/logdata") == 0)
	{
		if (!WebLog ())
		{
			if (pPath[4] == 'd')
			{
				return HTTPNotFound;
			}
			Message = T ("El registro por la web está apagado («Registro por web», página 9, en la Pi)");
		}
		else
		{
			return pPath[4] == 'd' ? SendLogData (pParams, pBuffer, pLength, ppContentType)
					       : SendLog (pBuffer, pLength);
		}
	}
	else if (strcmp (pPath, "/config") == 0)
	{
		char Page[8];
		unsigned nPage = 0;
		GetParam (pParams, "p", Page, sizeof Page);
		for (const char *q = Page; *q >= '0' && *q <= '9' && nPage < 1000; q++)
		{
			nPage = nPage * 10 + (*q - '0');
		}
		if (!WebConfig () || !HaveSettings ())
		{
			Message = T ("La configuración desde la web está apagada («Configuración por web», página 9, en la Pi)");
		}
		else
		{
			if (pFormData != 0 && *pFormData != '\0')
			{
				Message = SaveConfig (nPage, pFormData);	// (y así ya se ha vuelto a leer)
			}
			else
			{
				ConfigRequest ("", &Message);		// cmdline.txt, otra vez (o el aviso)
			}
			return SendConfig (nPage, Message, pBuffer, pLength);
		}
	}
	else if (strcmp (pPath, "/pi") == 0)
	{
		if (!WebConfig () || !HaveSettings ())
		{
			Message = T ("La configuración desde la web está apagada («Configuración por web», página 9, en la Pi)");
		}
		else
		{
			return SendPi (pFormData, pBuffer, pLength);
		}
	}
	else if (strcmp (pPath, "/edit") == 0 || strcmp (pPath, "/edsave") == 0)
	{
		if (pPath[3] == 's')
		{
			Message = EditResult ();
		}
		char File[HTTP_MAX_PATH + 1], CleanFile[HTTP_MAX_PATH + 1];
		if (   GetParam (pParams, "f", File, sizeof File) && CleanPath (File, CleanFile, sizeof CleanFile)
		    && CleanFile[0] != '\0')
		{
			return SendEditor (CleanFile, Message, pBuffer, pLength);
		}
	}
	else if (strcmp (pPath, "/zip") == 0)
	{
		char File[HTTP_MAX_PATH + 1], CleanFile[HTTP_MAX_PATH + 1];
		if (   GetParam (pParams, "f", File, sizeof File) && CleanPath (File, CleanFile, sizeof CleanFile)
		    && HasExtension (CleanFile, ".zip"))
		{
			return SendZip (Clean, CleanFile, pBuffer, pLength);
		}
	}
	else if (strcmp (pPath, "/cut") == 0)
	{
		char File[HTTP_MAX_PATH + 1], CleanFile[HTTP_MAX_PATH + 1];
		if (   GetParam (pParams, "f", File, sizeof File) && CleanPath (File, CleanFile, sizeof CleanFile)
		    && CleanFile[0] != '\0')
		{
			strcpy (s_Cut, CleanFile);
			char Copy[4];
			s_bCutCopy = GetParam (pParams, "c", Copy, sizeof Copy) && Copy[0] == '1';
		}
	}
	else if (strcmp (pPath, "/nocut") == 0)
	{
		s_Cut[0] = '\0';
	}
	else if (strcmp (pPath, "/up") == 0)
	{
		Message = UploadResult ();
	}
	else if (strcmp (pPath, "/del") == 0 || strcmp (pPath, "/load") == 0)
	{
		char File[HTTP_MAX_PATH + 1], CleanFile[HTTP_MAX_PATH + 1];
		GetParam (pParams, "f", File, sizeof File);
		if (File[0] != '\0' && CleanPath (File, CleanFile, sizeof CleanFile))
		{
			CString SDPath;
			SDPath.Format ("SD:/%s", CleanFile);

			if (pPath[1] == 'd')
			{
				FILINFO Info;
				boolean bDir = f_stat (SDPath, &Info) == FR_OK && (Info.fattrib & AM_DIR);
				FRESULT Result;
				if (Protected (CleanFile))
				{
					Message.Format (T ("Protegido: %s"), CleanFile);
				}
				else if (InUse (CleanFile))
				{
					Message.Format (T ("En uso: %s (sácalo antes)"), CleanFile);
				}
				else if ((Result = f_unlink (SDPath)) == FR_OK)
				{
					Message.Format (T ("Borrado: %s"), CleanFile);
				}
				else
				{
					Message.Format (bDir && Result == FR_DENIED ? T ("La carpeta no está vacía: %s")
										  : T ("No se pudo borrar %s"), CleanFile);
				}
			}
			else
			{
				char Entry[HTTP_MAX_PATH + 1];
				if (GetParam (pParams, "e", Entry, sizeof Entry) && Entry[0] != '\0')
				{
					CString ZipEntry;		// un fichero de dentro del ZIP
					ZipEntry.Format ("%s|%s", (const char *) SDPath, Entry);
					WebRequestLoad (ZipEntry);
					Message.Format (T ("Cargando en el Spectrum: %s"), BaseOf (Entry));
				}
				else
				{
					WebRequestLoad (SDPath);
					Message.Format (T ("Cargando en el Spectrum: %s"), CleanFile);
				}
			}
		}
	}
	else if (strcmp (pPath, "/buscar") == 0)
	{
		char Query[128];
		GetParam (pParams, "q", Query, sizeof Query);
		return SendSearch (Query, pBuffer, pLength);
	}
	else if (strcmp (pPath, "/bajar") == 0)
	{
		char DownPath[HTTP_MAX_PATH + 1];
		GetParam (pParams, "p", DownPath, sizeof DownPath);
		Message = Download (DownPath);
		strcpy (Clean, "descargas");
	}
	else if (strcmp (pPath, "/mkdir") == 0)
	{
		char Name[HTTP_MAX_PATH + 1];
		GetParam (pParams, "n", Name, sizeof Name);
		if (ProtectedFolder (Clean))
		{
			Message = T ("Protegido: aquí no se puede crear nada");
		}
		else if (!WebValidName (Name))
		{
			Message = T ("Nombre no válido");
		}
		else
		{
			CString SDPath;
			SDPath.Format (Clean[0] != '\0' ? "SD:/%s/%s" : "SD:/%s%s", Clean, Name);
			Message.Format (f_mkdir (SDPath) == FR_OK ? T ("Carpeta creada: %s") : T ("No se pudo crear %s"),
					Name);
		}
	}
	else if (strcmp (pPath, "/") != 0 && strcmp (pPath, "/index.html") != 0)
	{
		return HTTPNotFound;
	}

	return SendDirectory (Clean, Message, pBuffer, pLength);
}

static bool ValidCSRF (const char *pParams, const char *pFormData)
{
	char Code[sizeof s_CSRF];
	if (   !GetParam (pParams, "t", Code, sizeof Code)
	    && (pFormData == 0 || !GetParam (pFormData, "t", Code, sizeof Code)))
	{
		return false;
	}
	return s_CSRF[0] != '\0' && strcmp (Code, s_CSRF) == 0;
}

// La última '/' de una ruta (Circle no tiene strrchr)
static const char *LastSlash (const char *pPath)
{
	const char *pLast = 0;
	for (const char *p = pPath; *p != '\0'; p++)
	{
		if (*p == '/')
		{
			pLast = p;
		}
	}
	return pLast;
}

// La carpeta de una ruta ("juegos/a.tap" -> "juegos"; "a.tap" -> "")
static void ParentOf (const char *pPath, char *pOut, unsigned nSize)
{
	size_t nLen = strnlen (pPath, nSize - 1);
	memcpy (pOut, pPath, nLen);
	pOut[nLen] = '\0';
	const char *pSlash = LastSlash (pOut);
	if (pSlash != 0)
	{
		pOut[pSlash - pOut] = '\0';
	}
	else
	{
		pOut[0] = '\0';
	}
}

static const char *BaseOf (const char *pPath)
{
	const char *pSlash = LastSlash (pPath);
	return pSlash != 0 ? pSlash + 1 : pPath;
}

static void SDPathOf (const char *pDir, const char *pName, CString *pOut)
{
	pOut->Format (pDir[0] != '\0' ? "SD:/%s/%s" : "SD:/%s%s", pDir, pName);
}

// Lo que se comprueba antes de quitar algo de su sitio (renombrar o mover)
static const char *CheckSource (const char *pPath)
{
	FILINFO Info;
	CString SDPath;
	SDPath.Format ("SD:/%s", pPath);
	if (pPath[0] == '\0' || f_stat (SDPath, &Info) != FR_OK)
	{
		return T ("No existe: %s");
	}
	if (Protected (pPath))
	{
		return T ("Protegido: %s");
	}
	if (InUse (pPath))
	{
		return T ("En uso: %s (sácalo antes)");
	}
	return 0;
}

// /ren?f=<ruta>&n=<nombre nuevo>: en la misma carpeta
CString CZXWebServer::Rename (const char *pParams)
{
	CString Message;
	char Arg[HTTP_MAX_PATH + 1], Path[HTTP_MAX_PATH + 1], Name[HTTP_MAX_PATH + 1];
	if (   !GetParam (pParams, "f", Arg, sizeof Arg) || !CleanPath (Arg, Path, sizeof Path)
	    || !GetParam (pParams, "n", Name, sizeof Name))
	{
		return CString (T ("Petición no válida"));
	}
	const char *pError = CheckSource (Path);
	if (pError != 0)
	{
		Message.Format (pError, Path);
		return Message;
	}
	if (!WebValidName (Name))
	{
		return CString (T ("Nombre no válido"));
	}
	char Dir[HTTP_MAX_PATH + 1];
	ParentOf (Path, Dir, sizeof Dir);
	CString From, To, NewRel;
	From.Format ("SD:/%s", Path);
	SDPathOf (Dir, Name, &To);
	NewRel.Format (Dir[0] != '\0' ? "%s/%s" : "%s%s", Dir, Name);
	FILINFO Info;
	if (Protected (NewRel))
	{
		Message.Format (T ("Protegido: %s"), Name);
	}
	else if (strcasecmp (BaseOf (Path), Name) != 0 && f_stat (To, &Info) == FR_OK)
	{
		Message.Format (T ("Ya existe %s"), Name);
	}
	else if (f_rename (From, To) == FR_OK)
	{
		Message.Format (T ("Renombrado: %s"), Name);
	}
	else
	{
		Message.Format (T ("No se pudo renombrar %s"), BaseOf (Path));
	}
	return Message;
}

// /mv?f=<ruta>&to=<carpeta>: a otra carpeta de la SD (no se copia: es inmediato)
CString CZXWebServer::Move (const char *pParams)
{
	CString Message;
	char Arg[HTTP_MAX_PATH + 1], Path[HTTP_MAX_PATH + 1], Dest[HTTP_MAX_PATH + 1];
	if (   !GetParam (pParams, "f", Arg, sizeof Arg) || !CleanPath (Arg, Path, sizeof Path))
	{
		return CString (T ("Petición no válida"));
	}
	if (!GetParam (pParams, "to", Arg, sizeof Arg) || !CleanPath (Arg, Dest, sizeof Dest))
	{
		Dest[0] = '\0';		// la raíz
	}
	const char *pError = CheckSource (Path);
	if (pError != 0)
	{
		Message.Format (pError, Path);
		return Message;
	}
	FILINFO Info;
	CString DestSD;
	DestSD.Format ("SD:/%s", Dest);
	if (Dest[0] != '\0' && (f_stat (DestSD, &Info) != FR_OK || !(Info.fattrib & AM_DIR)))
	{
		Message.Format (T ("No existe: %s"), Dest);
		return Message;
	}
	if (ProtectedFolder (Dest))
	{
		return CString (T ("Protegido: aquí no se puede crear nada"));
	}
	if (WebPathIsUnder (Dest, Path))
	{
		return CString (T ("No se puede mover una carpeta dentro de sí misma"));
	}
	const char *pName = BaseOf (Path);
	CString From, To, NewRel;
	From.Format ("SD:/%s", Path);
	SDPathOf (Dest, pName, &To);
	NewRel.Format (Dest[0] != '\0' ? "%s/%s" : "%s%s", Dest, pName);
	if (Protected (NewRel))
	{
		Message.Format (T ("Protegido: %s"), pName);
	}
	else if (f_stat (To, &Info) == FR_OK)
	{
		Message.Format (T ("Ya existe %s"), pName);
	}
	else if (f_rename (From, To) == FR_OK)
	{
		Message.Format (T ("Movido: %s"), pName);
		if (strcmp (s_Cut, Path) == 0)
		{
			s_Cut[0] = '\0';
		}
	}
	else
	{
		Message.Format (T ("No se pudo mover %s"), pName);
	}
	return Message;
}

// /cp?f=<fichero>&to=<carpeta>: una copia en otra carpeta (o en la misma, como
// "nombre (2).ext"); si ya hay uno con ese nombre, también con "(2)". Se copia
// a trozos con un nombre temporal (CFileCopy): la emulación sigue y nunca
// queda un fichero a medias
CString CZXWebServer::Copy (const char *pParams)
{
	CString Message;
	char Arg[HTTP_MAX_PATH + 1], Path[HTTP_MAX_PATH + 1], Dest[HTTP_MAX_PATH + 1];
	if (!GetParam (pParams, "f", Arg, sizeof Arg) || !CleanPath (Arg, Path, sizeof Path) || Path[0] == '\0')
	{
		return CString (T ("Petición no válida"));
	}
	if (!GetParam (pParams, "to", Arg, sizeof Arg) || !CleanPath (Arg, Dest, sizeof Dest))
	{
		Dest[0] = '\0';		// la raíz
	}
	FILINFO Info;
	CString From, DestSD;
	From.Format ("SD:/%s", Path);
	if (f_stat (From, &Info) != FR_OK)
	{
		Message.Format (T ("No existe: %s"), Path);
		return Message;
	}
	if (Info.fattrib & AM_DIR)
	{
		return CString (T ("Las carpetas no se copian (sí se pueden mover)"));
	}
	DestSD.Format ("SD:/%s", Dest);
	if (Dest[0] != '\0' && (f_stat (DestSD, &Info) != FR_OK || !(Info.fattrib & AM_DIR)))
	{
		Message.Format (T ("No existe: %s"), Dest);
		return Message;
	}
	if (ProtectedFolder (Dest))
	{
		return CString (T ("Protegido: aquí no se puede crear nada"));
	}

	// el nombre: el mismo o, si ya hay uno, "nombre (2).ext"
	char Name[HTTP_MAX_PATH + 1];
	strncpy (Name, BaseOf (Path), sizeof Name - 1);
	Name[sizeof Name - 1] = '\0';
	CString To;
	SDPathOf (Dest, Name, &To);
	if (f_stat (To, &Info) == FR_OK)
	{
		char Free[HTTP_MAX_PATH + 1];
		if (!CFileCopy::FreeName (DestSD, Name, Free, sizeof Free))
		{
			Message.Format (T ("Ya existe %s"), Name);
			return Message;
		}
		strcpy (Name, Free);
		SDPathOf (Dest, Name, &To);
	}
	CString NewRel;
	NewRel.Format (Dest[0] != '\0' ? "%s/%s" : "%s%s", Dest, Name);
	if (Protected (NewRel))
	{
		Message.Format (T ("Protegido: %s"), Name);
		return Message;
	}

	static CFileCopy Copy;		// una copia a la vez desde la web
	if (Copy.IsActive ())
	{
		return CString (T ("Ya hay una copia en marcha"));
	}
	const char *pError = Copy.Start (From, To, "~zxweb.tmp", FALSE);
	if (pError != 0)
	{
		Message.Format (T (pError), Name);
		return Message;
	}
	BusyProgress (T ("Red: copiando %s (%u de %u KB)"), Path, 0, Copy.GetTotal ());
	int nResult;
	while ((nResult = Copy.Step (256 * 1024)) == 0)
	{
		if ((Copy.GetDone () & 0xFFFFF) < 256 * 1024)	// cada MB
		{
			BusyProgress (T ("Red: copiando %s (%u de %u KB)"), Path, Copy.GetDone (), Copy.GetTotal ());
		}
		CScheduler::Get ()->Yield ();	// el emulador sigue mientras tanto
	}
	if (nResult < 0)
	{
		Message.Format (T (Copy.GetError ()), Name);
		return Message;
	}
	if (strcmp (s_Cut, Path) == 0)
	{
		s_Cut[0] = '\0';
	}
	Message.Format (T ("Copiado: %s"), Name);
	return Message;
}

// Aviso en pantalla para las operaciones largas con ficheros (desde 32 KB):
// mientras se leen o escriben enteros en la SD, la emulación se para
#define BUSY_MIN_SIZE	(32 * 1024)

static void BusyFile (const char *pFormat, const char *pPath, unsigned nSize)
{
	if (nSize < BUSY_MIN_SIZE)
	{
		return;
	}
	const char *pName = pPath;
	for (const char *p = pPath; *p != '\0'; p++)
	{
		if (*p == '/' || *p == '\\')
		{
			pName = p + 1;
		}
	}
	CString Text;
	Text.Format (pFormat, pName, (nSize + 1023) / 1024);
	WebBusy (Text);
}

// El aviso con lo hecho y el total («Red: guardando x (512 de 5120 KB)»);
// en pantalla, si no cabe, la parte de los KB pasa a una segunda línea
static void BusyProgress (const char *pFormat, const char *pPath, u64 nDone, u64 nTotal)
{
	if (nTotal < BUSY_MIN_SIZE)
	{
		return;
	}
	CString Text;
	Text.Format (pFormat, BaseOf (pPath), (unsigned) ((nDone + 1023) / 1024), (unsigned) ((nTotal + 1023) / 1024));
	WebBusy (Text);
}

void CZXWebServer::SendProgress (const char *pName, u64 nSent, u64 nTotal)
{
	BusyProgress (T ("Red: enviando %s (%u de %u KB)"), pName, nSent, nTotal);
}

THTTPStatus CZXWebServer::SendFile (const char *pRelPath)
{
	CString SDPath;
	SDPath.Format ("SD:/%s", pRelPath);

	FILINFO Info;
	if (f_stat (SDPath, &Info) != FR_OK || (Info.fattrib & AM_DIR))
	{
		return HTTPNotFound;
	}

	BusyProgress (T ("Red: enviando %s (%u de %u KB)"), pRelPath, 0, Info.fsize);
	SendFileLater (SDPath, BaseOf (pRelPath));	// a trozos, después de la cabecera

	return HTTPOK;
}

////////////////////////////////////////////////////////////////////////////////
// Subidas: el formulario multipart llega a trozos (CWebDaemon) y cada fichero
// se escribe mientras llega, en un temporal; solo al terminar bien se pone en
// su sitio, así que si algo falla el que había no se pierde. Con r=<nombre>,
// el primero sustituye a ese fichero (que tiene que existir).

void CZXWebServer::RequestStart (void)
{
	if (m_bUploadOpen)
	{
		m_UploadWriter.End ();
		f_close (&m_UploadFile);
		f_unlink (m_UploadTemp);
		m_bUploadOpen = FALSE;
	}
	m_nUploadSaved = 0;
	m_nUploadParts = 0;
	m_UploadError = "";
	m_nUploadFailed = 0;
	m_UploadFailed = "";
	m_UploadLastDir = "";
	m_nUploadShownMB = 0;
	m_bSpeedUp = FALSE;
	delete [] m_pEdit;
	m_pEdit = 0;
	m_nEdit = 0;
	m_bEditing = FALSE;
	m_bEditSaved = FALSE;
	m_EditCheck = "";
}

boolean CZXWebServer::UploadBegin (const char *pPath, const char *pParams, const char *pFormData,
				   const char *pFileName)
{
	m_nUploadParts++;
	if (strcmp (pPath, "/edsave") == 0)
	{
		return m_nUploadParts == 1 && EditBegin (pParams, pFormData);
	}
	if (strcmp (pPath, "/speedup") == 0)
	{
		// la prueba de velocidad (desde la página del registro): lo que
		// llega se cuenta y se tira, sin la tarjeta
		if (m_nUploadParts > 1 || !WebLog () || !SessionOK (pParams, pFormData))
		{
			return FALSE;
		}
		m_bSpeedUp = TRUE;
		m_NetStats.Begin ("upload speedtest", "speedtest.bin", CTimer::GetClockTicks64 ());
		return TRUE;
	}
	if (strcmp (pPath, "/up") != 0 || m_UploadError.GetLength () > 0)
	{
		return FALSE;			// (tras un error, no se guarda nada más)
	}

	// lo mismo que mira GetContent antes de nada, pero antes de escribir
	if (!SessionOK (pParams, pFormData))
	{
		return FALSE;			// (GetContent dará la página de entrada)
	}
	if (!ValidCSRF (pParams, pFormData))
	{
		m_UploadError = T ("Petición caducada: vuelve a cargar la página");
		return FALSE;
	}
	if (WebMode () == 2)
	{
		m_UploadError = T ("La web está en modo solo lectura");
		return FALSE;
	}

	char Arg[HTTP_MAX_PATH + 1], Dir[HTTP_MAX_PATH + 1];
	GetParam (pParams, "d", Arg, sizeof Arg);
	if (!CleanPath (Arg, Dir, sizeof Dir))
	{
		Dir[0] = '\0';
	}
	char Replace[HTTP_MAX_PATH + 1];
	if (!GetParam (pParams, "r", Replace, sizeof Replace))
	{
		Replace[0] = '\0';
	}
	if (ProtectedFolder (Dir))
	{
		m_UploadError = T ("Protegido: aquí no se puede crear nada");
		return FALSE;
	}

	// con tree=1 (una carpeta, lo pone la página) los nombres llevan su ruta;
	// si no, solo vale el nombre. Lo que falle desde aquí es de este fichero:
	// se apunta y se sigue con los demás
	char Tree[4], Sub[HTTP_MAX_PATH + 1], Base[HTTP_MAX_PATH + 1];
	boolean bTree = Replace[0] == '\0' && GetParam (pParams, "tree", Tree, sizeof Tree) && Tree[0] == '1';
	CString Error;
	if (Replace[0] != '\0' && m_nUploadParts > 1)
	{
		return FALSE;			// al sustituir, solo el primero
	}
	TWebUploadPath Result = WebUploadPath (pFileName, bTree, Sub, sizeof Sub, Base, sizeof Base);
	const char *pBase = Base;
	if (Replace[0] != '\0')
	{
		pBase = Replace;
		Result = WebValidName (pBase) ? WebUploadOK : WebUploadBadName;
	}
	if (Result == WebUploadBadName)
	{
		Error.Format (T ("Nombre no válido: %s"), bTree || *pBase == '\0' ? pFileName : pBase);
		UploadFail (Error);
		return FALSE;
	}
	// (un nombre más largo llega cortado: ReadMultipart)
	if (   Result == WebUploadTooLong || strlen (pFileName) >= HTTP_MAX_PATH
	    || strlen (Dir) + strlen (Sub) + strlen (pBase) + 20 > HTTP_MAX_PATH)
	{
		Error.Format (T ("Ruta demasiado larga: %s"), pFileName);
		UploadFail (Error);
		return FALSE;
	}
	if (Sub[0] != '\0')
	{
		if (!MakeUploadDir (Dir, Sub, &Error))
		{
			UploadFail (Error);
			return FALSE;
		}
		if (Dir[0] != '\0')
		{
			strcat (Dir, "/");
		}
		strcat (Dir, Sub);
	}
	const char *pShown = bTree ? pFileName : pBase;	// en los avisos

	CString Rel;
	m_UploadPath.Format (Dir[0] != '\0' ? "SD:/%s/%s" : "SD:/%s%s", Dir, pBase);
	Rel.Format (Dir[0] != '\0' ? "%s/%s" : "%s%s", Dir, pBase);
	m_UploadTemp.Format ("%s.~subida%u", (const char *) m_UploadPath, GetWorker ());	// (una por trabajador)
	m_UploadName = pShown;
	FILINFO Info;
	m_bUploadExists = f_stat (m_UploadPath, &Info) == FR_OK;
	if (Protected (Rel))
	{
		Error.Format (T ("Protegido: %s"), pShown);
	}
	else if (InUse (Rel))
	{
		Error.Format (T ("En uso: %s (sácalo antes)"), pShown);
	}
	else if (Replace[0] != '\0' && !m_bUploadExists)
	{
		Error.Format (T ("No existe: %s"), pShown);
	}
	else if (m_bUploadExists && (Info.fattrib & AM_DIR))
	{
		Error.Format (T ("Ya existe %s"), pShown);
	}
	else if (f_open (&m_UploadFile, m_UploadTemp, FA_WRITE | FA_CREATE_ALWAYS) != FR_OK)
	{
		Error.Format (T ("No se pudo guardar %s"), pShown);
	}
	if (Error.GetLength () > 0)
	{
		UploadFail (Error);
		return FALSE;
	}
	m_bUploadOpen = TRUE;
	m_UploadWriter.Begin (&m_UploadFile);
	m_NetStats.Begin ("upload", pBase, CTimer::GetClockTicks64 ());
	// (lo que lleva de toda la subida, que puede ser de muchos ficheros)
	m_nUploadShownMB = (unsigned) (GetBodyReceived () >> 20);
	BusyProgress (T ("Red: guardando %s (%u de %u KB)"), pBase, GetBodyReceived (), GetContentLength ());
	return TRUE;
}

// Un fichero que no se ha podido guardar: se dice cuál al final (UploadResult)
#define UPLOAD_MAX_LISTED	40

void CZXWebServer::UploadFail (const char *pMessage)
{
	if (m_nUploadFailed++ < UPLOAD_MAX_LISTED)
	{
		m_UploadFailed.Append ("\n");
		m_UploadFailed.Append (pMessage);
	}
}

// La carpeta pSub (con las de su camino) dentro de pDir, al subir una carpeta:
// las que faltan se crean, y en las que ya están se añade
boolean CZXWebServer::MakeUploadDir (const char *pDir, const char *pSub, CString *pError)
{
	CString Full;
	Full.Format (pDir[0] != '\0' ? "%s/%s" : "%s%s", pDir, pSub);
	if (strcmp (Full, m_UploadLastDir) == 0)
	{
		return TRUE;			// la misma que la del fichero anterior
	}
	char Path[2 * HTTP_MAX_PATH + 8];
	strcpy (Path, "SD:/");
	strncat (Path, Full, sizeof Path - 5);
	char *p = Path + 4 + (pDir[0] != '\0' ? strlen (pDir) + 1 : 0);
	for (;;)
	{
		p = strchr (p, '/');
		if (p != 0)
		{
			*p = '\0';
		}
		if (ProtectedFolder (Path + 4))
		{
			pError->Format (T ("Protegido: %s"), Path + 4);
			return FALSE;
		}
		FILINFO Info;
		if (f_stat (Path, &Info) == FR_OK)
		{
			if (!(Info.fattrib & AM_DIR))
			{
				pError->Format (T ("Ya existe %s"), Path + 4);
				return FALSE;
			}
		}
		else if (f_mkdir (Path) != FR_OK)
		{
			pError->Format (T ("No se pudo crear %s"), Path + 4);
			return FALSE;
		}
		if (p == 0)
		{
			break;
		}
		*p++ = '/';
	}
	m_UploadLastDir = Full;
	return TRUE;
}

// El bloque de la subida, a la SD
boolean CZXWebServer::FlushUpload (void)
{
	if (m_UploadWriter.IsEmpty ())
	{
		return TRUE;
	}
	u64 nT0 = CTimer::GetClockTicks64 ();
	boolean bOK = m_UploadWriter.Flush ();
	m_NetStats.AddSD ((unsigned) (CTimer::GetClockTicks64 () - nT0));
	return bOK;
}

boolean CZXWebServer::UploadData (const u8 *pData, unsigned nLength)
{
	if (m_bSpeedUp)
	{
		m_NetStats.AddBytes (nLength);
		return TRUE;
	}
	if (m_bEditing)
	{
		if (m_nEdit + nLength > EDIT_MAX_SIZE)
		{
			m_UploadError.Format (T ("Demasiado grande para el editor (más de %u KB)"), EDIT_MAX_SIZE / 1024);
			return FALSE;
		}
		memcpy (m_pEdit + m_nEdit, pData, nLength);
		m_nEdit += nLength;
		return TRUE;
	}
	if (!m_bUploadOpen)
	{
		return FALSE;
	}
	for (unsigned nDone = 0; nDone < nLength;)
	{
		nDone += m_UploadWriter.Add (pData + nDone, nLength - nDone);
		if (m_UploadWriter.IsFull ())
		{
			if (!FlushUpload ())
			{
				return FALSE;
			}
			CScheduler::Get ()->Yield ();	// que siga la emulación entre bloque y bloque
		}
	}
	m_NetStats.AddBytes (nLength);
	// (el aviso en pantalla, cada MB de toda la subida)
	if ((unsigned) (GetBodyReceived () >> 20) != m_nUploadShownMB)
	{
		m_nUploadShownMB = (unsigned) (GetBodyReceived () >> 20);
		BusyProgress (T ("Red: guardando %s (%u de %u KB)"), m_UploadName, GetBodyReceived (),
			      GetContentLength ());
	}
	return TRUE;
}

void CZXWebServer::UploadEnd (boolean bComplete)
{
	if (m_bSpeedUp)
	{
		m_bSpeedUp = FALSE;
		NetStatsEnd (bComplete);
		return;
	}
	if (m_bEditing)
	{
		m_bEditing = FALSE;
		EditEnd (bComplete);
		return;
	}
	if (!m_bUploadOpen)
	{
		return;
	}
	m_bUploadOpen = FALSE;
	bComplete = bComplete && FlushUpload ();	// (el último trozo)
	m_UploadWriter.End ();
	u64 nT0 = CTimer::GetClockTicks64 ();
	boolean bOK = f_close (&m_UploadFile) == FR_OK && bComplete;
	if (bOK && m_bUploadExists)
	{
		bOK = f_unlink (m_UploadPath) == FR_OK;
	}
	if (bOK)
	{
		bOK = f_rename (m_UploadTemp, m_UploadPath) == FR_OK;
	}
	m_NetStats.AddSD ((unsigned) (CTimer::GetClockTicks64 () - nT0));	// (cerrar y renombrar)
	NetStatsEnd (bOK);
	if (!bOK)
	{
		f_unlink (m_UploadTemp);
		CString Error;
		Error.Format (T ("No se pudo guardar %s"), (const char *) m_UploadName);
		UploadFail (Error);
		return;
	}
	m_nUploadSaved++;
}

// El mensaje de /up, cuando ya ha llegado todo
CString CZXWebServer::UploadResult (void)
{
	CString Message, Part;
	if (m_nUploadSaved > 0)
	{
		Message.Format (T ("Subidos %u fichero(s)"), m_nUploadSaved);
	}
	if (m_nUploadFailed > 0)
	{
		if (m_nUploadSaved == 0 && m_nUploadFailed == 1)
		{
			Message = (const char *) m_UploadFailed + 1;	// (sin su salto de línea)
		}
		else
		{
			Part.Format (T ("No se han podido guardar %u:"), m_nUploadFailed);
			if (m_nUploadSaved > 0)
			{
				Message.Append (". ");
			}
			Message.Append (Part);
			Message.Append (m_UploadFailed);
		}
		if (m_nUploadFailed > UPLOAD_MAX_LISTED)
		{
			Part.Format (T ("...y %u más"), m_nUploadFailed - UPLOAD_MAX_LISTED);
			Message.Append ("\n");
			Message.Append (Part);
		}
	}
	if (m_UploadError.GetLength () > 0)
	{
		if (Message.GetLength () > 0)
		{
			Message.Append (". ");
		}
		Message.Append (m_UploadError);
	}
	if (Message.GetLength () == 0)
	{
		Message = T ("No se ha recibido ningún fichero");
	}
	return Message;
}

////////////////////////////////////////////////////////////////////////////////
// El editor de textos: /edit?f=<fichero> lo enseña (para editar o solo para
// verlo) y el formulario lo manda a /edsave?f=<fichero> como multipart, con el
// texto en el campo «x», que llega a trozos como un fichero (IsTextUpload):
// así no tiene el límite de los demás campos y vale sin JavaScript. Se guarda
// como estaba el original (codificación y finales de línea: webfiles.cpp), en
// un fichero aparte que luego toma su nombre; lo del sistema deja el de antes
// en <nombre>.bak.

// Lo que se puede hacer con un fichero en el editor: 0 nada, 1 verlo, 2 editarlo
static unsigned EditModeFor (const char *pRel)
{
	if (!WebIsTextName (pRel) || WebEdit () == 0 || WebMode () == 0)
	{
		return 0;
	}
	if (WebMode () == 2 || WebEdit () == 1 || Protected (pRel) || InUse (pRel))
	{
		return 1;
	}
	return 2;
}

// cmdline.txt: una sola línea (la de la raíz)
static bool IsOneLine (const char *pRel)
{
	return strcasecmp (pRel, "cmdline.txt") == 0;
}

// <ruta sin extensión>.bak
static void BackupPathOf (const char *pSDPath, CString *pOut)
{
	const char *pSlash = FindLast (pSDPath, '/');
	const char *pDot = FindLast (pSDPath, '.');
	if (pDot == 0 || (pSlash != 0 && pDot < pSlash))
	{
		pOut->Format ("%s.bak", pSDPath);
	}
	else
	{
		char Base[HTTP_MAX_PATH + 8];		// (CString::Format de Circle no entiende "%.*s")
		unsigned nLen = pDot - pSDPath < (int) sizeof Base - 1 ? pDot - pSDPath : sizeof Base - 1;
		memcpy (Base, pSDPath, nLen);
		Base[nLen] = '\0';
		pOut->Format ("%s.bak", Base);
	}
}

// Lee un fichero de texto entero (como mucho EDIT_MAX_SIZE). Devuelve el error
// ("" si va bien); *ppData con new[] (lo libera quien llama)
static const char *ReadTextFile (const char *pSDPath, u8 **ppData, unsigned *pLength)
{
	*ppData = 0;
	*pLength = 0;
	FILINFO Info;
	if (f_stat (pSDPath, &Info) != FR_OK || (Info.fattrib & AM_DIR))
	{
		return T ("No existe: %s");
	}
	if (Info.fsize > EDIT_MAX_SIZE)
	{
		return T ("Demasiado grande para el editor: %s");
	}
	FIL File;
	if (f_open (&File, pSDPath, FA_READ | FA_OPEN_EXISTING) != FR_OK)
	{
		return T ("No se pudo leer %s");
	}
	unsigned nSize = (unsigned) Info.fsize;
	u8 *pData = new u8[nSize + 1];
	UINT nRead = 0;
	boolean bOK = pData != 0 && f_read (&File, pData, nSize, &nRead) == FR_OK && nRead == nSize;
	f_close (&File);
	if (!bOK)
	{
		delete [] pData;
		return T ("No se pudo leer %s");
	}
	if (WebTextIsBinary (pData, nSize))
	{
		delete [] pData;
		return T ("No parece un fichero de texto: %s");
	}
	*ppData = pData;
	*pLength = nSize;
	return "";
}

boolean CZXWebServer::SessionOK (const char *pParams, const char *pFormData)
{
	if (*WebPassword () == '\0')
	{
		return TRUE;
	}
	char Token[24];
	if (!GetParam (pParams, "k", Token, sizeof Token) && !GetParam (pFormData, "k", Token, sizeof Token))
	{
		Token[0] = '\0';
	}
	return ValidSession (Token);
}

boolean CZXWebServer::IsTextUpload (const char *pPath, const char *pName)
{
	return strcmp (pPath, "/edsave") == 0 && strcmp (pName, "x") == 0;
}

boolean CZXWebServer::EditBegin (const char *pParams, const char *pFormData)
{
	if (!SessionOK (pParams, pFormData))
	{
		return FALSE;			// (GetContent dará la página de entrada)
	}
	if (!ValidCSRF (pParams, pFormData))
	{
		m_UploadError = T ("Petición caducada: vuelve a cargar la página");
		return FALSE;
	}
	char Arg[HTTP_MAX_PATH + 1], Rel[HTTP_MAX_PATH + 1];
	if (!GetParam (pParams, "f", Arg, sizeof Arg) || !CleanPath (Arg, Rel, sizeof Rel) || Rel[0] == '\0')
	{
		return FALSE;
	}
	m_EditRel = Rel;
	if (EditModeFor (Rel) != 2)
	{
		m_UploadError.Format (T ("No se puede guardar %s desde la web"), Rel);
		return FALSE;
	}

	// cómo está escrito el de ahora (así se guarda igual)
	CString SDPath;
	SDPath.Format ("SD:/%s", Rel);
	u8 *pOld;
	unsigned nOld;
	const char *pError = ReadTextFile (SDPath, &pOld, &nOld);
	if (*pError != '\0')
	{
		m_UploadError.Format (pError, Rel);
		return FALSE;
	}
	WebTextDetect (pOld, nOld, &m_EditFormat);
	delete [] pOld;

	m_pEdit = new char[EDIT_MAX_SIZE + 1];
	if (m_pEdit == 0)
	{
		m_UploadError.Format (T ("No se pudo guardar %s"), Rel);
		return FALSE;
	}
	m_nEdit = 0;
	m_bEditing = TRUE;
	return TRUE;
}

void CZXWebServer::EditEnd (boolean bComplete)
{
	const char *pRel = m_EditRel;
	if (!bComplete || m_UploadError.GetLength () > 0)
	{
		if (m_UploadError.GetLength () == 0)
		{
			m_UploadError.Format (T ("No se pudo guardar %s"), pRel);
		}
		return;
	}

	// como estaba el original
	boolean bOneLine = IsOneLine (pRel);
	unsigned nMax = 2 * m_nEdit + 2;
	u8 *pOut = new u8[nMax];
	if (pOut == 0)
	{
		m_UploadError.Format (T ("No se pudo guardar %s"), pRel);
		return;
	}
	unsigned nOut = WebTextFromEditor (m_pEdit, m_nEdit, m_EditFormat, bOneLine, pOut, nMax);

	// a un fichero aparte y luego en su sitio (un corte no deja el fichero a
	// medias); lo del sistema deja el de antes en .bak
	CString SDPath, Temp, Backup;
	SDPath.Format ("SD:/%s", pRel);
	Temp.Format ("%s.~edit%u", (const char *) SDPath, GetWorker ());
	BackupPathOf (SDPath, &Backup);
	boolean bBackup = WebIsSystem (pRel);
	FIL File;
	UINT nWritten = 0;
	boolean bOK = f_open (&File, Temp, FA_WRITE | FA_CREATE_ALWAYS) == FR_OK;
	if (bOK)
	{
		bOK = (nOut == 0 || f_write (&File, pOut, nOut, &nWritten) == FR_OK) && nWritten == nOut;
		bOK = f_close (&File) == FR_OK && bOK;
	}
	if (bOK && bBackup)
	{
		f_unlink (Backup);
		bOK = f_rename (SDPath, Backup) == FR_OK;
	}
	else if (bOK)
	{
		bOK = f_unlink (SDPath) == FR_OK;
	}
	if (bOK)
	{
		if (f_rename (Temp, SDPath) != FR_OK)
		{
			if (bBackup)
			{
				f_rename (Backup, SDPath);	// el de antes, otra vez en su sitio
			}
			bOK = FALSE;
		}
	}
	if (!bOK)
	{
		f_unlink (Temp);
		m_UploadError.Format (T ("No se pudo guardar %s"), pRel);
	}
	else
	{
		m_bEditSaved = TRUE;
		if (bOneLine)
		{
			// las opciones, como al arrancar (un valor mal escrito no da error)
			char *pLine = new char[nOut + 1];
			if (pLine != 0)
			{
				memcpy (pLine, pOut, nOut);
				pLine[nOut] = '\0';
				char Check[160];
				if (CheckOptions (pLine, Check, sizeof Check) > 0)
				{
					m_EditCheck = Check;
				}
				delete [] pLine;
			}
		}
	}
	delete [] pOut;
}

CString CZXWebServer::EditResult (void)
{
	CString Message;
	if (m_UploadError.GetLength () > 0)
	{
		Message = m_UploadError;
	}
	else if (!m_bEditSaved)
	{
		Message = T ("No ha llegado el texto: vuelve a cargar la página");
	}
	else
	{
		Message.Format (T ("Guardado: %s"), (const char *) m_EditRel);
		if (WebIsSystem (m_EditRel))
		{
			Message.Append (". ");
			Message.Append (T ("Se aplica al reiniciar la Pi."));
		}
	}
	return Message;
}

// Escapa para HTML (también las comillas: AddToken no debe ver «href="/» en
// el texto) de una vez, sin copiar la página entera por cada carácter
static void AppendHTMLText (CString *pHtml, const char *pText, unsigned nLength)
{
	char *pOut = new char[6 * nLength + 1];
	if (pOut == 0)
	{
		return;
	}
	unsigned n = 0;
	for (unsigned i = 0; i < nLength; i++)
	{
		const char *pRep = 0;
		switch (pText[i])
		{
		case '<':	pRep = "&lt;";		break;
		case '>':	pRep = "&gt;";		break;
		case '&':	pRep = "&amp;";		break;
		case '"':	pRep = "&quot;";	break;
		default:	pOut[n++] = pText[i];	continue;
		}
		size_t nRep = strlen (pRep);
		memcpy (pOut + n, pRep, nRep);
		n += nRep;
	}
	pOut[n] = '\0';
	pHtml->Append (pOut);
	delete [] pOut;
}

// Lo del editor que no va en las demás páginas
static const char EditStyle[] = R"(<style>
.ed{display:block;background:none;padding:0;margin:0}
.opts{display:flex;flex-wrap:wrap;gap:4px 16px;margin:6px 0;font-size:.9em;color:#c8c8d8}
.opts label{cursor:pointer;white-space:nowrap}.opts input{vertical-align:middle}
.edw{position:relative;background:#0b0c28}
.edw textarea,.edw .bk{display:block;margin:0;box-sizing:border-box;width:100%;padding:8px;border:1px solid #3a3d8a;
font:14px/1.35 ui-monospace,Consolas,monospace;tab-size:8;white-space:pre;overflow-wrap:normal;word-break:normal}
.edw textarea{position:relative;height:60vh;background:transparent;color:#e8e8e8;caret-color:#eeeb46;overflow:auto;resize:vertical}
.edw .bk{position:absolute;left:0;top:0;overflow:hidden;color:transparent;border-color:transparent;pointer-events:none}
.edw.wr textarea,.edw.wr .bk{white-space:pre-wrap;overflow-wrap:anywhere}
.edw.one textarea{height:8em}
.edw .nl,.edw .eof{position:relative}
.edw .nl::after{content:"\21B5";position:absolute;color:#5c6fd0}
.edw .eof::after{content:"\25AA";position:absolute;color:#5c6fd0}
.edw.nom .nl::after,.edw.nom .eof::after{content:none}
.edw.ro{background:#14163f}.edw.ro textarea{border-style:dashed;color:#c8c8d8;caret-color:transparent}
.tag{display:inline-block;background:#3a3d8a;color:#eeeb46;font-size:.6em;padding:1px 7px;margin-left:8px;vertical-align:middle;border-radius:3px}
.warn{background:#5a3a10;color:#ffd27f;padding:6px;margin:8px 0}
.note{background:#1c1f55;color:#c8c8d8;padding:6px;margin:8px 0;font-size:.9em}
.bar{display:flex;flex-wrap:wrap;gap:8px;align-items:center;margin:8px 0}
.bar button,.bar a.btn{font:inherit;padding:6px 14px}
.bar a.btn{display:inline-block;background:#efefef;color:#000;text-decoration:none;border:1px solid #767676;border-radius:3px}
@media(max-width:719px){.edw textarea,.edw .bk{font-size:13px}.edw textarea{height:55vh}
.bar.sk{position:sticky;bottom:0;background:#10123a;padding:8px 0;margin:0;border-top:1px solid #3a3d8a}
.bar.sk button,.bar.sk a.btn{flex:1;text-align:center}.bar.sk .st{flex-basis:100%;text-align:center}}
</style>)";

// Los saltos de línea con un ↵ en una capa debajo del texto (no cambia dónde
// se parten las líneas), el ajuste de línea, Ctrl+S y el aviso de cambios sin
// guardar. Sin JavaScript, el editor funciona igual, sin eso
static const char EditScript[] = R"(<script>(function(){
var w=document.querySelector('.edw');if(!w)return;
var ta=w.querySelector('textarea'),bk=w.querySelector('.bk'),f=ta.form,
owr=document.getElementById('owr'),onl=document.getElementById('onl'),nlw=document.getElementById('nlw'),
one=w.classList.contains('one'),ro=ta.readOnly,orig=ta.value,K='zxed';
function get(k,d){try{var v=localStorage.getItem(K+k);return v==null?d:v=='1'}catch(e){return d}}
function put(k,v){try{localStorage.setItem(K+k,v?'1':'0')}catch(e){}}
function esc(t){return t.replace(/&/g,'&amp;').replace(/</g,'&lt;')}
function sync(){bk.style.width=(ta.clientWidth+2)+'px';bk.style.height=(ta.clientHeight+2)+'px';
bk.scrollTop=ta.scrollTop;bk.scrollLeft=ta.scrollLeft}
function draw(){bk.innerHTML=esc(ta.value).replace(/\n/g,'<span class="nl"></span>\n')+'<span class="eof"></span>\n';
sync();if(nlw)nlw.style.display=ta.value.indexOf('\n')>=0?'':'none'}
owr.checked=get(one?'wr1':'wr0',one);onl.checked=get('nl',true);
w.classList.toggle('wr',owr.checked);w.classList.toggle('nom',!onl.checked);
owr.onchange=function(){w.classList.toggle('wr',owr.checked);put(one?'wr1':'wr0',owr.checked);draw()};
onl.onchange=function(){w.classList.toggle('nom',!onl.checked);put('nl',onl.checked)};
ta.addEventListener('input',draw);ta.addEventListener('scroll',sync);window.addEventListener('resize',draw);
if(window.ResizeObserver)new ResizeObserver(sync).observe(ta);
var saving=false;f.addEventListener('submit',function(){saving=true});
window.addEventListener('beforeunload',function(e){if(!saving&&!ro&&ta.value!=orig){e.preventDefault();e.returnValue=''}});
document.addEventListener('keydown',function(e){if((e.ctrlKey||e.metaKey)&&(e.key=='s'||e.key=='S')){
e.preventDefault();if(!ro){saving=true;f.submit()}}});
draw();})();</script>)";

THTTPStatus CZXWebServer::SendEditor (const char *pRel, const char *pMessage, u8 *pBuffer, unsigned *pLength)
{
	char Dir[HTTP_MAX_PATH + 1];
	ParentOf (pRel, Dir, sizeof Dir);

	unsigned nMode = EditModeFor (pRel);
	if (nMode == 0)
	{
		CString Message;
		Message.Format (T ("No se puede abrir %s en el editor"), pRel);
		return SendDirectory (Dir, Message, pBuffer, pLength);
	}
	CString SDPath;
	SDPath.Format ("SD:/%s", pRel);
	u8 *pData;
	unsigned nSize;
	const char *pError = ReadTextFile (SDPath, &pData, &nSize);
	if (*pError != '\0')
	{
		CString Message;
		Message.Format (pError, pRel);
		return SendDirectory (Dir, Message, pBuffer, pLength);
	}
	TWebTextFormat Format;
	WebTextDetect (pData, nSize, &Format);
	char *pText = new char[2 * nSize + 1];
	if (pText == 0)
	{
		delete [] pData;
		return HTTPInternalServerError;
	}
	unsigned nText = WebTextToEditor (pData, nSize, Format, pText, 2 * nSize + 1);
	delete [] pData;
	boolean bOneLine = IsOneLine (pRel);
	while (bOneLine && nText > 0 && pText[nText - 1] == '\n')
	{
		pText[--nText] = '\0';		// (el salto del final, como estaba, al guardar)
	}
	boolean bEdit = nMode == 2;
	boolean bSystem = WebIsSystem (pRel);

	CString Html, Line, Esc, Enc, DirEnc;
	HTMLEscape (pRel, &Esc);
	URLEncode (pRel, &Enc);
	URLEncode (Dir, &DirEnc);
	Html.Format ("<!DOCTYPE html><html lang=\"%s\"><head><meta charset=\"utf-8\">", CI18n::Get ()->GetLanguage ());
	Html.Append (PageStyle);
	Html.Append (EditStyle);
	Line.Format ("<div class=\"st\"><a href=\"/?d=%s\">&larr; %s</a></div>", (const char *) DirEnc, T ("Ficheros"));
	Html.Append (Line);
	Line.Format ("<h1>%s SD:/%s%s%s%s</h1>", bEdit ? T ("Editar:") : T ("Ver:"), (const char *) Esc,
		     bEdit ? "" : "<span class=\"tag\">", bEdit ? "" : T ("solo ver"), bEdit ? "" : "</span>");
	Html.Append (Line);
	Line.Format ("<div class=\"st\">%u KB &middot; %s &middot; %s</div>", (nSize + 1023) / 1024,
		     Format.bLatin1 ? "Latin-1" : "UTF-8",
		     Format.bCRLF ? T ("finales de línea CRLF (se mantienen)") : T ("finales de línea LF"));
	Html.Append (Line);

	if (pMessage != 0 && *pMessage != '\0')
	{
		HTMLEscape (pMessage, &Esc);
		Line.Format ("<div class=\"msg\">%s</div>", (const char *) Esc);
		Html.Append (Line);
	}
	if (m_EditCheck.GetLength () > 0)
	{
		HTMLEscape (m_EditCheck, &Esc);
		Line.Format ("<div class=\"warn\">%s %s</div>", T ("Comprobación:"), (const char *) Esc);
		Html.Append (Line);
	}
	if (bEdit && bSystem)
	{
		CString Backup;
		BackupPathOf (pRel, &Backup);
		HTMLEscape (Backup, &Esc);
		Line.Format ("<div class=\"warn\">%s ", T ("Es del sistema: si lo cambias mal, la Pi puede no arrancar."));
		Html.Append (Line);
		Line.Format (T ("Al guardar, el de antes queda en %s."), (const char *) Esc);
		Html.Append (Line);
		if (bOneLine)
		{
			Html.Append (" ");
			Html.Append (T ("cmdline.txt tiene que ser una sola línea."));
		}
		Html.Append ("</div>");
	}

	Line.Format ("<div class=\"opts\"><label><input type=\"checkbox\" id=\"owr\"%s> %s</label>"
		     "<label><input type=\"checkbox\" id=\"onl\" checked> %s</label></div>",
		     bOneLine ? " checked" : "", T ("Ajuste de línea"), T ("Ver saltos de línea (↵)"));
	Html.Append (Line);
	Line.Format ("<form class=\"ed\" method=\"post\" enctype=\"multipart/form-data\" action=\"/edsave?f=%s\">"
		     "<div class=\"edw%s%s%s\"><div class=\"bk\"></div>"
		     "<textarea name=\"x\" spellcheck=\"false\" autocapitalize=\"off\" autocomplete=\"off\"%s>\n",
		     (const char *) Enc, bOneLine ? " one" : "", bOneLine ? " wr" : "", bEdit ? "" : " ro",
		     bEdit ? "" : " readonly");
	Html.Append (Line);
	AppendHTMLText (&Html, pText, nText);
	delete [] pText;
	Html.Append ("</textarea></div>");
	if (bEdit)
	{
		if (bOneLine)
		{
			Line.Format ("<div class=\"warn\" id=\"nlw\" style=\"display:none\">%s</div>",
				     T ("Hay saltos de línea (↵): cmdline.txt tiene que ser una sola línea; al guardar pasan a espacios."));
			Html.Append (Line);
		}
		Line.Format ("<div class=\"bar sk\"><button type=\"submit\">%s</button>"
			     "<a class=\"btn\" href=\"/?d=%s\">%s</a><span class=\"st\">%s%s%s</span></div></form>",
			     T ("Guardar"), (const char *) DirEnc, T ("Cancelar"), T ("Ctrl+S guarda"),
			     bSystem ? " &middot; " : "", bSystem ? T ("Se aplica al reiniciar la Pi") : "");
		Html.Append (Line);
	}
	else
	{
		Line.Format ("</form><div class=\"bar sk\"><a class=\"btn\" href=\"/sd/%s\" download>%s</a>"
			     "<a class=\"btn\" href=\"/?d=%s\">%s</a></div>",
			     (const char *) Enc, T ("Descargar"), (const char *) DirEnc, T ("Volver"));
		Html.Append (Line);
		const char *pWhy =   WebMode () == 2 ? T ("Solo se puede ver: la web está en modo solo lectura.")
				   : WebEdit () == 1 ? T ("Solo se puede ver: «Editar textos por web» está en «solo ver» (configuración, página 9 «Servidor web»).")
				   : Protected (pRel) ? T ("Solo se puede ver: es un fichero del sistema y están protegidos («Ficheros del sistema», página 9 de la configuración).")
				   : T ("Solo se puede ver: lo está usando el emulador.");
		Line.Format ("<div class=\"note\">%s", pWhy);
		Html.Append (Line);
		if (bOneLine && WebConfig ())
		{
			Line.Format (" <a href=\"/config\">%s</a>", T ("Sus opciones se cambian en Configuración."));
			Html.Append (Line);
		}
		Html.Append ("</div>");
	}
	Html.Append (EditScript);
	Html.Append ("</body></html>");
	AddToken (&Html);

	unsigned nLen = Html.GetLength ();
	if (nLen > *pLength)
	{
		CString Message;
		Message.Format (T ("Demasiado grande para el editor: %s"), pRel);
		return SendDirectory (Dir, Message, pBuffer, pLength);
	}
	memcpy (pBuffer, (const char *) Html, nLen);
	*pLength = nLen;
	return HTTPOK;
}

////////////////////////////////////////////////////////////////////////////////
// Arriba de las páginas: Ficheros · Configuración · Registro (las que estén
// encendidas), con la de ahora sin enlace

static void AppendNav (CString *pHtml, unsigned nCurrent)	// 0 ficheros, 1 configuración, 2 registro, 3 depurador
{
	if (!WebConfig () && !WebLog () && !WebDebug () && nCurrent == 0)
	{
		return;
	}
	struct { const char *pURL; const char *pName; boolean bOn; } Items[4] =
	{
		{"/", T ("Ficheros"), TRUE},
		{"/config", T ("Configuración"), WebConfig ()},
		{"/log", T ("Registro"), WebLog ()},
		{"/debug", T ("Depurador"), WebDebug ()}
	};
	pHtml->Append ("<div class=\"st\" style=\"margin:4px 0 8px\">");
	boolean bFirst = TRUE;
	for (unsigned i = 0; i < 4; i++)
	{
		if (!Items[i].bOn && i != nCurrent)
		{
			continue;
		}
		CString Item;
		if (i == nCurrent)
		{
			Item.Format ("%s<b style=\"color:#e8e8e8\">%s</b>", bFirst ? "" : " &middot; ", Items[i].pName);
		}
		else
		{
			Item.Format ("%s<a href=\"%s\">%s</a>", bFirst ? "" : " &middot; ", Items[i].pURL, Items[i].pName);
		}
		pHtml->Append (Item);
		bFirst = FALSE;
	}
	pHtml->Append ("</div>");
}

////////////////////////////////////////////////////////////////////////////////
// El depurador (/debug, debugweb=): mirar, puntos de parada y paso a paso. La página pide el estado a
// /dbgdata (JSON de kerneldebug.cpp, con el código alrededor del PC y la pila)
// y trozos de memoria a /dbgdata?mem=<dirección>&n=<bytes>[&bank=<banco>][&plane=<plano>]; lo
// desensambla ella (zdis, en JavaScript). Las órdenes, a /dbgcmd (POST, como
// los demás cambios: no en solo lectura). Los nombres de la ROM del 48K y
// del ZX81, de /dbglabels.js (romlabels.cpp, romlabels81.cpp).

void WebSetDebug (const TWebDebug *pDebug)
{
	s_pDebug = pDebug;
}

static const char DebugStyle[] = R"(<style>
.dbar{display:flex;flex-wrap:wrap;gap:6px 10px;align-items:center;background:#1c1f55;padding:8px;margin:8px 0}
.dbar button{font:inherit;padding:4px 12px}.dbar button:disabled{opacity:.45}
.dbar .stt{margin-left:auto;color:#eeeb46}.dbar .stt.run{color:#36efde}
.dg{display:grid;grid-template-columns:minmax(0,20em) minmax(0,1fr) minmax(0,27em);gap:10px}
.pn{background:#0b0c28;border:1px solid #3a3d8a;padding:8px;font:13px/1.45 ui-monospace,Consolas,monospace;min-width:0}
.pn h3{font:bold 13px sans-serif;color:#eeeb46;margin:0 0 6px;display:flex;gap:8px;align-items:center}
.pn h3 input,.pn h3 select{font:12px ui-monospace,monospace;background:#10123a;color:#e8e8e8;border:1px solid #3a3d8a;padding:1px 4px;width:7em}
.pn h3 select{width:auto}.pn h3 .sp{margin-left:auto;font:12px sans-serif;color:#8a8ca0}
#regs{display:grid;grid-template-columns:auto auto auto auto;gap:0 10px}#regs b{color:#8a8ca0;font-weight:normal}
.ch{color:#ffd27f}
#flags{margin:6px 0}#flags span{display:inline-block;width:1.4em;text-align:center;border:1px solid #2a2c5a;margin-right:2px}
#flags span.on{background:#3a3d8a;color:#fff}
.hint{font:12px sans-serif;color:#8a8ca0}
#dz div,#stk div,#mem div{white-space:pre}#dz div{padding:0 4px}
#dz .g{display:inline-block;width:1.2em;color:#e0453a;cursor:pointer;user-select:none}#dz .g:hover{background:#2a2c5a}
#dz .bpl{background:#3a1820}#dz .pc.bpl{background:#6a2a4a}
#bpl div{display:flex;gap:8px;align-items:center}#bpl .x{margin-left:auto;cursor:pointer;color:#e0453a;padding:0 6px}
#bpa,#rsa{display:flex;flex-wrap:wrap;gap:6px;margin-top:4px}#rsa input,#bpa input{font:12px ui-monospace,monospace;background:#10123a;color:#e8e8e8;border:1px solid #3a3d8a;padding:1px 4px;width:7em}
#bpa button{font:12px sans-serif}.dot{color:#e0453a}
kbd{font:11px ui-monospace,monospace;border:1px solid #3a3d8a;padding:0 3px;color:#c8c8d8}
#dz .pc{background:#3a3d8a;color:#fff}.ad{color:#8a8ca0}.by{color:#6a6c80}.lb,.lbl{color:#36efde}
#stk div{padding:0 4px;overflow:hidden;text-overflow:ellipsis}#stk .top{background:#1c1f55}.why{color:#36efde}.q{color:#8a8ca0}
#dz a,#stk a{color:#7fd6ff;text-decoration:none}
#chain{margin-top:8px;padding-top:6px;border-top:1px solid #2a2c5a;color:#c8c8d8}
.mempn{grid-column:1/-1}.as{color:#c8c8d8}
#wpl div{display:flex;gap:8px;align-items:center}#wpl .x{margin-left:auto;cursor:pointer;color:#e0453a;padding:0 6px}
#wpa{display:flex;gap:6px;margin-top:4px;flex-wrap:wrap}#wpa select,#wpa input,#blk input{font:12px ui-monospace,monospace;background:#10123a;color:#e8e8e8;border:1px solid #3a3d8a;padding:1px 4px}
#wpa input{width:9em}#bpa .cn,#wpa .cn{width:7.5em}#bpa .ev,#wpa .ev{width:3em}#rsa input{width:3.5em}#rsa{font:12px sans-serif;align-items:center}
#trl div{white-space:pre}#rsl div{display:flex;gap:8px;flex-wrap:wrap}#rsl .x{margin-left:auto;cursor:pointer;color:#e0453a;padding:0 6px}.rs{color:#7fd6ff}
.cnd{color:#ffd27f}.cnt{color:#8a8ca0}#trl{max-height:20em;overflow:auto;margin-top:4px}#trl .now{background:#3a3d8a;color:#fff}
#trh{margin-top:12px;padding-top:6px;border-top:1px solid #2a2c5a}#trh label{font:12px sans-serif;color:#c8c8d8;margin-left:auto}#trh input{width:auto}#wpa button,#blk button,.pn h3 button{font:12px sans-serif}.eye{color:#ffd27f}
#dz .hitl{outline:1px dashed #ffd27f}
.ed #regs span[data-r],.ed #flags span,.ed #mem .mb{cursor:pointer}.ed #regs span[data-r]:hover,.ed #mem .mb:hover{background:#2a2c5a}
#regs input,#mem input{font:inherit;width:4.2em;background:#fff;color:#000;border:0;padding:0}#mem input{width:2.4em}
#blk{display:flex;gap:6px;flex-wrap:wrap;align-items:center;margin:0 0 6px;font:12px sans-serif}#blk input{width:6em}
#dbg~* [hidden],#blk[hidden]{display:none!important}
.dg2{display:grid;grid-template-columns:minmax(0,22em) minmax(0,1fr) minmax(0,590px);gap:10px;margin-top:10px}
.scpn{margin-top:10px}.vt{display:flex;flex-wrap:wrap;gap:6px 14px;align-items:center;font:12px sans-serif;margin:0 0 8px;color:#c8c8d8}
.seg{display:inline-flex;border:1px solid #3a3d8a;border-radius:4px;overflow:hidden}
.seg button{font:12px sans-serif;background:#10123a;color:#c8c8d8;border:0;padding:3px 9px;cursor:pointer}
.seg button+button{border-left:1px solid #3a3d8a}.seg button.on{background:#3a3d8a;color:#fff}
.vt label{display:flex;gap:4px;align-items:center}.vw{display:flex;gap:14px;align-items:flex-start;flex-wrap:wrap}
.cvw{position:relative;cursor:crosshair;line-height:0}#scc{image-rendering:pixelated;border:1px solid #3a3d8a}
#sco{position:absolute;left:1px;top:1px;image-rendering:pixelated;pointer-events:none}
#sci{min-width:20em;flex:1}#sci div{white-space:pre-wrap}#sci b{color:#8a8ca0;font-weight:normal;display:inline-block;min-width:7em}
.bm{color:#36efde}.sw{display:inline-block;width:.9em;height:.9em;border:1px solid #666;vertical-align:-1px}
#ayp table,#ptp table{border-collapse:collapse;width:auto}#ayp td,#ayp th,#ptp td,#ptp th{padding:0 6px 0 0;text-align:left;font-weight:normal;white-space:nowrap}
#ayp th,#ptp th{color:#8a8ca0}#ayp .rg span{display:inline-block;width:2.2em}#ayp .rg .sel{background:#3a3d8a;color:#fff}.ay2{margin-top:8px}
.pn h3 label{font:12px sans-serif;color:#c8c8d8}.pn h3 label input{width:auto}#ptw{max-height:24em;overflow:auto}#ptp .wb{cursor:pointer;color:#ffd27f}
#hmc{width:512px;height:512px;image-rendering:pixelated;display:block;background:#000;cursor:crosshair}#hmw{position:relative;display:flex;gap:4px}
#hma{display:flex;flex-direction:column;justify-content:space-between;color:#8a8ca0;font-size:11px;height:512px}#hmi{min-height:1.5em;margin-top:4px}
.lgr{color:#4ce04c}.lgw{color:#ff5050}.lgx{color:#6a8cff}
@media(max-width:899px){.dg2{grid-template-columns:1fr}#hmc{width:100%;height:auto;aspect-ratio:1}#hma{height:auto}}
.syms{font:12px sans-serif;color:#c8c8d8}.sik{font:12px sans-serif;color:#c8c8d8;align-self:center}.sik input{width:auto}.syms .x{cursor:pointer;color:#e0453a;padding:0 4px}
.note{background:#1c1f55;color:#c8c8d8;padding:6px;margin:8px 0;font-size:.9em}
@media(max-width:899px){.dg{grid-template-columns:1fr}.mempn{grid-column:auto}.pn{overflow-x:auto}}
</style>)";

static const char DebugScript[] = R"(<script>
// Desensamblador del Z80: d(m,a) -> [longitud, texto]; m(a) lee un byte
function zdis(m,a){
var h2=function(v){return '$'+('0'+(v&255).toString(16).toUpperCase()).slice(-2)},
h4=function(v){return '$'+('000'+(v&65535).toString(16).toUpperCase()).slice(-4)},
R=['B','C','D','E','H','L','(HL)','A'],RP=['BC','DE','HL','SP'],RP2=['BC','DE','HL','AF'],
CC=['NZ','Z','NC','C','PO','PE','P','M'],ALU=['ADD A,','ADC A,','SUB ','SBC A,','AND ','XOR ','OR ','CP '],
ROT=['RLC','RRC','RL','RR','SLA','SRA','SLL','SRL'],IMM=['0','0','1','2','0','0','1','2'],
BLI=[['LDI','CPI','INI','OUTI'],['LDD','CPD','IND','OUTD'],['LDIR','CPIR','INIR','OTIR'],['LDDR','CPDR','INDR','OTDR']];
var p=0,ix=null,n=0;
function b(){return m((a+n++)&65535)}
function w(){var l=b();return l|(b()<<8)}
var op=b();
if(op==0xDD||op==0xFD){ix=op==0xDD?'IX':'IY';op=b();
 if(op==0xDD||op==0xFD||op==0xED)return [1,'NOP*'];}
var dsp=null;
function idx(){if(dsp===null){var d=b();d=d>127?d-256:d;dsp=d}return '('+ix+(dsp<0?'-'+h2(-dsp):'+'+h2(dsp))+')'}
function r(i){if(!ix)return R[i];if(i==6)return idx();if(i==4)return ix+'h';if(i==5)return ix+'l';return R[i]}
function r0(i){return R[i]}  // sin IX (cuando el otro es (IX+d))
function hl(){return ix?ix:'HL'}
function rp(i){return i==2?hl():RP[i]}
function rp2(i){return i==2?hl():RP2[i]}
if(op==0xCB){
 if(ix){var d=b();d=d>127?d-256:d;dsp=d;var o=b(),x=o>>6,y=(o>>3)&7,z=o&7,t=idx(),s;
  s=x==0?ROT[y]+' '+t:x==1?'BIT '+y+','+t:x==2?'RES '+y+','+t:'SET '+y+','+t;
  if(z!=6&&x!=1)s+=','+R[z];return [n,s]}
 var o=b(),x=o>>6,y=(o>>3)&7,z=o&7;
 return [n,x==0?ROT[y]+' '+R[z]:x==1?'BIT '+y+','+R[z]:x==2?'RES '+y+','+R[z]:'SET '+y+','+R[z]]}
if(op==0xED){var o=b(),x=o>>6,y=(o>>3)&7,z=o&7,q=y&1,pp=y>>1,s=null;
 if(x==1){
  if(z==0)s=y==6?'IN F,(C)':'IN '+R[y]+',(C)';
  else if(z==1)s=y==6?'OUT (C),0':'OUT (C),'+R[y];
  else if(z==2)s=(q?'ADC HL,':'SBC HL,')+RP[pp];
  else if(z==3){var v=w();s=q?'LD '+RP[pp]+',('+h4(v)+')':'LD ('+h4(v)+'),'+RP[pp]}
  else if(z==4)s='NEG';else if(z==5)s=y==1?'RETI':'RETN';else if(z==6)s='IM '+IMM[y];
  else s=['LD I,A','LD R,A','LD A,I','LD A,R','RRD','RLD','NOP*','NOP*'][y]}
 else if(x==2&&z<=3&&y>=4)s=BLI[y-4][z];
 return [n,s||'NOP*']}
var x=op>>6,y=(op>>3)&7,z=op&7,q=y&1,pp=y>>1,s;
if(x==0){
 if(z==0){if(y==0)s='NOP';else if(y==1)s="EX AF,AF'";else{var d=b();d=d>127?d-256:d;var t=h4(a+n+d);
  s=y==2?'DJNZ '+t:y==3?'JR '+t:'JR '+CC[y-4]+','+t}}
 else if(z==1)s=q?'ADD '+hl()+','+rp(pp):'LD '+rp(pp)+','+h4(w());
 else if(z==2){if(pp<2)s=q?'LD A,('+RP[pp]+')':'LD ('+RP[pp]+'),A';
  else{var v=h4(w());s=pp==2?(q?'LD '+hl()+',('+v+')':'LD ('+v+'),'+hl()):(q?'LD A,('+v+')':'LD ('+v+'),A')}}
 else if(z==3)s=(q?'DEC ':'INC ')+rp(pp);
 else if(z==4)s='INC '+r(y);else if(z==5)s='DEC '+r(y);
 else if(z==6){var t=r(y);s='LD '+t+','+h2(b())}
 else s=['RLCA','RRCA','RLA','RRA','DAA','CPL','SCF','CCF'][y]}
else if(x==1){if(op==0x76)s='HALT';
 else if(ix&&(y==6||z==6))s='LD '+(y==6?idx():r0(y))+','+(z==6?idx():r0(z));
 else s='LD '+r(y)+','+r(z)}
else if(x==2)s=ALU[y]+r(z);
else{
 if(z==0)s='RET '+CC[y];
 else if(z==1){if(!q)s='POP '+rp2(pp);else s=['RET','EXX','JP ('+hl()+')','LD SP,'+hl()][pp]}
 else if(z==2)s='JP '+CC[y]+','+h4(w());
 else if(z==3)s=y==0?'JP '+h4(w()):y==2?'OUT ('+h2(b())+'),A':y==3?'IN A,('+h2(b())+')':y==4?'EX (SP),'+hl():y==5?'EX DE,HL':y==6?'DI':'EI';
 else if(z==4)s='CALL '+CC[y]+','+h4(w());
 else if(z==5){if(!q)s='PUSH '+rp2(pp);else s='CALL '+h4(w())}
 else if(z==6)s=ALU[y]+h2(b());
 else s='RST '+h2(y*8)}
return [n,s]}
(function(){
var $=function(i){return document.getElementById(i)},D=$('dbg').dataset,
urlS=$('ds').href,urlL=$('dlab').href,fc=$('dc'),L={},L81={},AL={},ALV=-1,S=null,prev=null,base=null,busy=false,
disAt=null,disMem=null,memAt=0x5C00,memBank=-1,memPlane=-1,lastKey='',editNext=null,SY={a:{},n:{},f:''};
function hx(v,n){return ('000'+v.toString(16).toUpperCase()).slice(-n)}
function esc(t){return String(t).replace(/&/g,'&amp;').replace(/</g,'&lt;')}
function q(u,p){return u+(u.indexOf('?')<0?'?':'&')+p}
function get(u,f){var x=new XMLHttpRequest();x.open('GET',u);x.onload=function(){f(x.status==200?x.responseText:null)};x.onerror=function(){f(null)};x.send()}
function rom(){return S&&(S.zx?S.rom81:S.ace?1:S.rom48)}
function LT(){return S&&S.zx?L81:S&&S.ace?AL:S&&S.sam?{}:L}
function lab(a){if(SY.a[a]!==undefined)return SY.a[a];if(S&&S.zrom8&&Z81V[a])return Z81V[a];var n=LT()[a];if(n===undefined)return '';if(a<0x4000&&!rom())return '';return n}
function near(a){var T=LT();for(var i=a;i>=0&&i>a-0x800;i--){if(SY.a[i]!==undefined)return SY.a[i];if(a<0x4000&&rom()&&T[i]!==undefined)return T[i]}return ''}
function link(a){var n=lab(a);return '<a href="#" data-a="'+a+'">$'+hx(a,4)+'</a>'+(n?' <span class="lb">'+esc(n)+'</span>':'')}
function ops(t){return esc(t).replace(/\$([0-9A-F]{4})/g,function(m,v){return link(parseInt(v,16))})}
// el estado
function load(){if(busy)return;busy=true;get(urlS,function(t){busy=false;if(!t){$('stt').textContent=D.e;return}
 var s=JSON.parse(t);if(s.none){$('main').hidden=true;$('none').hidden=false;return}$('main').hidden=false;$('none').hidden=true;
 var key=s.p+':'+s.f+':'+s.r.PC+':'+s.t+':'+s.why+':'+JSON.stringify([s.bp,s.wp,s.rs,s.tron,s.heat,s.hacc,s.pl,s.ports,s.ay,s.pg,s.si2,s.slow]);if(key==lastKey&&s.p)return;
 if(s.p&&(!S||!S.p||S.f!=s.f||S.r.PC!=s.r.PC))base=prev;
 if(s.p)prev=s;if(!S&&s.ace)memAt=0x3C00;S=s;lastKey=key;show();
 if(s.ace&&s.alv!==ALV){ALV=s.alv;get(q(urlS,'lab=1'),function(t){try{AL=JSON.parse(t||'{}')}catch(e){AL={}}if(S)show()})}})}
function show(){var s=S,r=s.r;
 $('stt').textContent=!s.p?D.rn:s.why==1?D.sbp+' '+hx(r.PC,4):s.why==3?D.sto+' '+hx(r.PC,4):s.why==2?D.sst:s.why==4&&s.hit?hitText(s.hit):s.why==5?D.sln+' '+Math.floor(s.rh/s.lw)+', '+D.cl+' '+(s.rh%s.lw)+' (T '+s.rh+')':s.why==6?D.pir:s.why==7?D.pinr:D.ps;
 document.body.classList.toggle('ed',!!s.p&&D.ro!='1');$('stt').className='stt'+(s.p?'':' run');
 ['run','pause'].forEach(function(i){$(i).hidden=(i=='run')!=!!s.p});
 ['frame','step','over','out'].forEach(function(i){$(i).disabled=!s.p||D.ro=='1'});
 var t=s.t;$('info').textContent=s.m+' · '+D.fr+' '+s.f+' · T '+t+' / '+s.ft+' ('+D.ln+' '+Math.floor(t/s.lw)+', '+D.cl+' '+(t%s.lw)+')'+(s.open?' '+D.mid:'')+' · IM '+s.im+' · '+D.ints+' '+(s.iff1?D.y:D.n)+(s.halt?' · HALT':'')+' · MEMPTR '+hx(s.wz,4)+(s.zrom8?' · '+(s.slow?D.slow:D.fast):'')+(s.tb?' · '+D.tb:'')+(dfx(s)?' · '+D.dfx:'');
 $('sik').checked=!!s.si2;
 bps();wps();rss();trace();ayShow();ports();heatTick(!!s.p);scTick();
 var names=['AF',"AF'",'BC',"BC'",'DE',"DE'",'HL',"HL'",'IX','IY','SP','PC','I','R'],h='';
 names.forEach(function(n){var w=n=='I'||n=='R'?2:4,c=base&&base.r[n]!==r[n]&&s.p?' class="ch"':'';h+='<b>'+n+'</b><span'+c+' data-r="'+n+'">'+hx(r[n],w)+'</span>'});
 $('regs').innerHTML=h;var f=r.AF&255,fl='';
 ['S','Z','5','H','3','P','N','C'].forEach(function(n,i){fl+='<span data-f="'+(128>>i)+'"'+(f&(128>>i)?' class="on"':'')+'>'+n+'</span>'});$('flags').innerHTML=fl;
 var pg='';s.pg.forEach(function(p){pg+=esc(pgLine(p,s))+'<br>'});
 if(s.p7!==undefined)pg+='7FFD = '+hx(s.p7,2)+(s.p1!==undefined?' · 1FFD = '+hx(s.p1,2):'')+(s.pe!==undefined?' · EFF7 = '+hx(s.pe,2):'')+'<br>';
 $('pg').innerHTML=pg;
 var bs=$('bank');if(bs.options.length!=s.nb+1){var o='<option value="-1">'+esc(D.cur)+'</option>';for(var i=0;i<s.nb;i++)o+='<option value="'+i+'">'+D.bk+' '+i+'</option>';bs.innerHTML=o;bs.value=memBank;bs.hidden=!s.nb}
 var ps=$('pln'),np=s.s256?8:0;if(ps.options.length!=np+1){var o='<option value="-1">'+esc(D.zpl)+'</option>';for(var i=0;i<np;i++)o+='<option value="'+i+'">'+esc(D.pla)+' '+i+'</option>';ps.innerHTML=o;if(!np)memPlane=-1;ps.value=memPlane;ps.hidden=!np}
 dis();stack();mem()}
// el desensamblado: desde unos bytes antes del PC, el arranque que cae justo en él
function dis(){var a0,bytes,pc=S.r.PC,at=disAt===null?pc:disAt;
 if(disAt===null){a0=S.ca;bytes=S.cb}else if(disMem&&disMem.a==((at-32)&65535)){a0=disMem.a;bytes=disMem.b}
 else{get(q(urlS,'mem='+((at-32)&65535)+'&n=192'),function(t){if(t){disMem=JSON.parse(t);dis()}});return}
 var m=function(a){var o=(a-a0)&65535;return o*2<bytes.length?parseInt(bytes.substr(o*2,2),16):0},
 n=bytes.length/2,list=null,rel=function(x){return (x-a0)&65535},tgt=rel(at);
 for(var off=0;off<Math.min(48,n)&&!list;off++){var a=(a0+off)&65535,l=[],ok=false;
  while(rel(a)<n-4){if(!ok&&rel(a)>tgt)break;if(a==at)ok=true;var d=zdis(m,a);l.push([a,d]);a=(a+d[0])&65535}
  if(ok)list=l}
 if(!list){list=[];var a=at;for(var k=0;k<30;k++){var d=zdis(m,a);list.push([a,d]);a=(a+d[0])&65535}}
 var i=0;while(i<list.length&&list[i][0]!=at)i++;list=list.slice(Math.max(0,i-12),i+22);
 var h='';list.forEach(function(e){var a=e[0],d=e[1],by='';for(var j=0;j<d[0];j++)by+=hx(m(a+j),2)+' ';
  var n=lab(a),bp=hasBp(a),cl=(a==pc?'pc':'')+(bp?' bpl':'')+(S.why==4&&S.hit&&S.hit[3]==a?' hitl':'');if(n)h+='<div class="lbl">  '+esc(n)+':</div>';
  h+='<div data-l="'+a+'"'+(cl?' class="'+cl.trim()+'"':'')+' title="'+esc(D.dbl)+'"><span class="g" data-g="'+a+'">'+(bp?'●':' ')+'</span><span class="ad">'+hx(a,4)+'</span>  <span class="by">'+(by+'            ').slice(0,12)+'</span> '+ops(d[1])+'</div>'});
 $('dz').innerHTML=h}
// la pila: cada valor y, si lo parece, de qué es la vuelta
function stack(){var h='',chain=[];
 S.st.forEach(function(e,k){var a=e[0],v=e[1],b=e[2],w='',c='q',p=[0,2,4].map(function(i){return parseInt(b.substr(i,2),16)});
  if([0xCD,0xC4,0xCC,0xD4,0xDC,0xE4,0xEC,0xF4,0xFC].indexOf(p[0])>=0){var tg=p[1]|p[2]<<8,cc={196:'NZ,',204:'Z,',212:'NC,',220:'C,',228:'PO,',236:'PE,',244:'P,',252:'M,'}[p[0]]||'',n=lab(tg);
   w=D.rc+' CALL '+cc+hx(tg,4)+(n?' '+n:'');c='why';chain.unshift([(v-3)&65535])}
  else if((p[2]&0xC7)==0xC7){w='¿'+D.rr+' RST '+hx(p[2]&0x38,2)+'h?'}
  h+='<div'+(k==0?' class="top"':'')+'><span class="ad">'+(k==0?'SP→':'   ')+hx(a,4)+'</span>  <a href="#" data-a="'+v+'">'+hx(v,4)+'</a>  <span class="'+c+'">'+esc(w)+'</span></div>'});
 var ch=chain.map(function(x){var n=near(x[0]);return (n?esc(n)+' ':'')+'('+hx(x[0],4)+')'});
 var n=near(S.r.PC);ch.push('<b>'+(n?esc(n)+' ':'')+'('+hx(S.r.PC,4)+')</b>');
 $('stk').innerHTML=h;$('chain').innerHTML='<span class="ad">'+D.ch+':</span> '+ch.join(' → ')}
// la memoria
function memQ(){return (memBank>=0?'&bank='+memBank:'')+(memPlane>=0?'&plane='+memPlane:'')}
function mem(){get(q(urlS,'mem='+memAt+'&n=128'+memQ()),function(t){if(!t)return;var r=JSON.parse(t),h='';
 for(var i=0;i<8;i++){var hb='',as='';for(var j=0;j<16;j++){var v=parseInt(r.b.substr((i*16+j)*2,2),16);hb+='<span class="mb" data-m="'+((r.a+i*16+j)&65535)+'">'+hx(v,2)+'</span> ';as+=v>=32&&v<127?String.fromCharCode(v):'·'}
  h+='<div><span class="ad">'+hx((r.a+i*16)&65535,4)+'</span>  '+hb+' <span class="as">'+esc(as)+'</span></div>'}
 $('mem').innerHTML=h;$('mn').textContent=lab(memAt);
 if(editNext!==null){var e=document.querySelector('#mem .mb[data-m="'+editNext+'"]');editNext=null;if(e)editMem(e)}})}
// el AY: los tres canales (periodo, nota, volumen, tono y ruido), el ruido,
// la envolvente y los 16 registros (el elegido, marcado)
var NOTES=['do','do#','re','re#','mi','fa','fa#','sol','sol#','la','la#','si'],
ENV=['\\___','\\___','\\___','\\___','/___','/___','/___','/___','\\\\\\\\','\\___','\\/\\/','\\‾‾‾','////','/‾‾‾','/\\/\\','/___'];
function note(f){if(!(f>16&&f<20000))return '';var m=Math.round(69+12*Math.log2(f/440));return NOTES[m%12]+(Math.floor(m/12)-1)}
function ayShow(){var b=$('ayp');if(!S.ay){b.innerHTML='<span class="hint">'+esc(D.nay)+'</span>';return}var h='';
 S.ay.forEach(function(c,k){var R=[];for(var i=0;i<16;i++)R.push(parseInt(c[0].substr(i*2,2),16));
  if(S.ay.length>1)h+='<div class="'+(k?'ay2':'')+'"><b>AY '+(k+1)+'</b>'+(S.ayk==k?' <span class="cnt">('+esc(D.act)+')</span>':'')+'</div>';
  h+='<table><tr><th></th><th>'+esc(D.per)+'</th><th>'+esc(D.nt)+'</th><th>'+esc(D.vol)+'</th><th>'+esc(D.ton)+'</th><th>'+esc(D.rui)+'</th></tr>';
  ['A','B','C'].forEach(function(n,i){var p=(R[i*2]|(R[i*2+1]&15)<<8)||1,f=S.ayc/16/p,v=R[8+i];
   h+='<tr><td>'+n+'</td><td>'+hx(p,3)+'</td><td>'+note(f)+' <span class="cnt">'+(f<100?f.toFixed(1):Math.round(f))+' Hz</span></td><td>'+(v&16?'env':v&15)+'</td><td>'+(R[7]>>i&1?'–':'✓')+'</td><td>'+(R[7]>>(i+3)&1?'–':'✓')+'</td></tr>'});
  var ep=R[11]|R[12]<<8;h+='</table><div>'+esc(D.rui)+': '+hx(R[6]&31,2)+' · '+esc(D.env)+': '+hx(ep,4)+' '+esc(ENV[R[13]&15])+(ep?' <span class="cnt">'+(S.ayc/256/ep).toFixed(2)+' Hz</span>':'')+'</div>';
  h+='<div class="rg">';for(var i=0;i<16;i++)h+='<span'+(c[1]==i?' class="sel" title="'+esc(D.sel)+'"':'')+'>'+hx(R[i],2)+'</span>'+(i==7?'<br>':'');h+='</div>'});
 b.innerHTML=h}
// los puertos usados: [puerto, entradas, salidas, último valor, PC, último (4 E / 8 S)]
var DEVS={0x00FE:'ULA',0x001F:'Kempston',0xFFFD:'AY (registro)',0xBFFD:'AY (dato)',0x7FFD:'128K (páginas)',0x1FFD:'+3 (páginas)',0x00FF:'Timex SCLD',0x00F4:'Timex MMU',0x00FB:'ZX Printer',0x00E3:'divMMC',0x00E7:'divMMC (SD)',0x00EB:'divMMC (SD)',0xFADF:'ratón Kempston',0xFBDF:'ratón Kempston',0xFFDF:'ratón Kempston',0xBF3B:'ULAplus',0xFF3B:'ULAplus',0x00DF:'SpecDrum'};
function dev(p,c){if(c)return c.split(',').map(function(x){return D['dv'+x]||x}).join(' + ');if(DEVS[p])return DEVS[p];if(!(p&1))return 'ULA';var l=p&255;if(l==0x1F)return 'Kempston';if(DEVS[l]&&l>=0xE0)return DEVS[l];
 if((p&0xC002)==0xC000)return 'AY (registro)';if((p&0xC002)==0x8000)return 'AY (dato)';if((p&0xF002)==0x1000)return '+3 (páginas)';if((p&0x8002)==0)return '128K (páginas)';return ''}
function ports(){$('ptc').checked=!!S.pl;var b=$('ptw');if(!S.pl&&!S.ports.length){b.innerHTML='<span class="hint">'+esc(D.npl)+'</span>';return}
 var l=S.ports.slice().sort(function(a,b){return a[0]-b[0]}),h='<table><tr><th>'+esc(D.pto)+'</th><th>'+esc(D.ent)+'</th><th>'+esc(D.sal)+'</th><th>'+esc(D.val)+'</th><th>'+esc(D.hpc)+'</th><th>'+esc(D.nor)+'</th><th></th></tr>';
 l.forEach(function(e){var n=lab(e[4]);h+='<tr><td>'+hx(e[0],4)+'</td><td>'+(e[1]||'')+'</td><td>'+(e[2]||'')+'</td><td>'+(e[5]==4?'←':'→')+' '+hx(e[3],2)+'</td><td><a href="#" data-a="'+e[4]+'">'+hx(e[4],4)+'</a>'+(n?' <span class="lb">'+esc(n)+'</span>':'')+'</td><td>'+esc(dev(e[0],e[6]))+'</td><td>'+(D.ro=='1'?'':'<span class="wb" data-pw="'+e[0]+'" title="'+esc(D.wat)+'">◉</span>')+'</td></tr>'});
 b.innerHTML=h+'</table>'+(S.plf?'<div class="hint">'+esc(D.plf)+'</div>':'')}
// el mapa de memoria: cada punto, un byte (256 por fila): verde leído, rojo escrito, azul ejecutado
var heatData=null,heatAt=0;
function heatTick(force){$('hmc').hidden=!S.heat;$('hmo').hidden=!!S.heat;$('hmk').checked=!!S.heat;$('hmq').checked=!!S.hacc;
 if(!S.heat){heatData=null;return}var now=Date.now();if(!force&&now-heatAt<1000)return;if(!force&&S.p&&heatData)return;heatAt=now;
 var x=new XMLHttpRequest();x.open('GET',q(urlS,'heat=1'));x.responseType='arraybuffer';x.onload=function(){if(x.status!=200)return;heatData=new Uint8Array(x.response);heatDraw()};x.send()}
function heatDraw(){var c=$('hmc'),g=c.getContext('2d'),im=g.createImageData(256,256),d=im.data,n=heatData?heatData.length:0;
 for(var i=0;i<65536;i++){var v=i<n?heatData[i]:0,o=i*4;d[o]=v&2?255:(i>>14)&1?18:10;d[o+1]=v&1?220:(i>>14)&1?18:10;d[o+2]=v&16?255:(i>>14)&1?40:30;d[o+3]=255}
 g.putImageData(im,0,0)}
function heatAddr(e){var c=$('hmc'),r=c.getBoundingClientRect(),x=Math.floor((e.clientX-r.left)*256/r.width),y=Math.floor((e.clientY-r.top)*256/r.height);
 return x<0||y<0||x>255||y>255?null:y*256+x}
// la condición, cada cuántas veces y las que lleva (puntos y vigilancias)
function extra(c,e,h){return (c?' <span class="cnd">'+esc(D.si)+' '+esc(c)+'</span>':'')+(e>1?' <span class="cnd">'+esc(D.cada)+' '+e+'</span>':'')+(h?' <span class="cnt">('+h+')</span>':'')}
function extraCmd(c,n){c=$(c).value.trim();n=$(n).value.trim();return (c||n?'|'+c:'')+(n?'|'+(parseInt(n,10)||0):'')}
function clearExtra(c,n){$(c).value='';$(n).value=''}
// el ZX80/ZX81: el PC en la pantalla (por encima de 8000, sin el bit 6: la ULA da NOP; con M1NOT, solo de C000)
function dfx(s){var pc=s.r.PC,b=parseInt(s.cb.substr(48*2,2),16);return s.zx&&pc>=0x8000&&!(b&0x40)&&!(s.m1n&&pc<0xC000)}
// las variables del sistema del ZX81 (las de su manual; con la ROM de 8K)
var Z81V={16384:'ERR_NR',16385:'FLAGS',16386:'ERR_SP',16388:'RAMTOP',16390:'MODE',16391:'PPC',16393:'VERSN',16394:'E_PPC',16396:'D_FILE',
 16398:'DF_CC',16400:'VARS',16402:'DEST',16404:'E_LINE',16406:'CH_ADD',16408:'X_PTR',16410:'STKBOT',16412:'STKEND',16414:'BREG',16415:'MEM',
 16418:'DF_SZ',16419:'S_TOP',16421:'LAST_K',16424:'MARGIN',16425:'NXTLIN',16427:'OLDPPC',16429:'FLAGX',16430:'STRLEN',16432:'T_ADDR',
 16434:'SEED',16436:'FRAMES',16438:'COORDS',16440:'PR_CC',16441:'S_POSN',16443:'CDFLAG',16444:'PRBUFF',16477:'MEMBOT'};
// lo que ve la CPU en cada zona: [desde, bytes, qué, número, solo lectura, pantalla]
function pgLine(p,s){var k=p[2],n=p[3],t,K={none:D.pnone,mfrom:D.pmfr,mfram:D.pmfw,divrom:D.pdvr,divram:D.pdvw,trdos:D.ptr,if1:D.pi1,if2:D.pi2,
 lec:D.plec,dock:D.pdock,exrom:'EXROM',prof:D.pprof,snflash:D.psnf,snram:D.psnr,snw5100:D.psnw,other:D.ov,
 zrom:D.zrom,zromm:D.zromm,zram:D.zram,zramm:D.zramm,zlow:D.zlow,qsudg:D.qsudg,
 arom:D.zrom,ascr:D.ascr,ascrm:D.ascrm,achr:D.achr,achrm:D.achrm,aram:D.zram,aramm:D.zramm,aexp:D.aexp};
 if(k=='ram')t=D.ram+' '+n+(p[5]?' ('+D.scr+')':'');else if(k=='rom')t='ROM'+(s.p7!==undefined||s.p1!==undefined?' '+n:'');
 else{t=K[k]||D.ov;if(k=='divram')t+=', '+D.bk+' '+n+(p[4]?' ('+D.pro+')':'');else if(n>=0&&k!='divrom')t+=' '+(k.slice(0,2)=='sn'?hx(n,2):n)}
 return hx(p[0],4)+' '+t}
// los puntos de parada en lo que tapa la memoria (TDebugBankCode): 1001 mf…
var BKN={1001:'mf',1002:'div',1003:'trdos',1004:'if1',1005:'if2',1006:'snet',1007:'lec',1008:'dock',1009:'exrom'};
function bankName(b){return b>=1000?(BKN[b]||b):b}
// las líneas del cuadro (t-states)
function rss(){var h='',lw=S.lw;S.rs.forEach(function(t,i){h+='<div><span class="rs">▤</span>'+esc(D.ln)+' '+Math.floor(t/lw)+', '+esc(D.cl)+' '+(t%lw)+' <span class="cnt">(T '+t+')</span>'+(D.ro=='1'?'':'<span class="x" data-rs="'+i+'" title="'+esc(D.del)+'">×</span>')+'</div>'});
 $('rsl').innerHTML=h;$('rsp').textContent=D.pap+' '+Math.floor(S.fsb/lw)+', '+D.cl+' '+(S.fsb%lw)}
function rsAdd(){var l=parseInt($('rl').value,10),c=parseInt($('rc').value||'0',10);if(isNaN(l)||isNaN(c)||!S||l<0||c<0||l*S.lw+c>=S.ft){$('rl').select();return}cmd('rs+:'+(l*S.lw+c));$('rl').value='';$('rc').value=''}
// el historial: de dónde viene (la de ahora, la última)
function trace(){$('trc').checked=!!S.tron;var b=$('trl');if(!S.tron){b.innerHTML='<span class="hint">'+esc(D.tro)+'</span>';return}
 if(!S.tr){b.innerHTML='<span class="hint">'+esc(D.trp)+'</span>';return}
 var h='',n=S.tr.length;S.tr.forEach(function(e,i){var a=e[0],bs=e[1],m=function(x){var o=(x-a)&65535;return o<4?parseInt(bs.substr(o*2,2),16):0},d=zdis(m,a),nm=lab(a);
  h+='<div'+(i==n-1?' class="now"':'')+'><span class="ad">'+(i==n-1?'→':' ')+'</span><a href="#" data-a="'+a+'">'+hx(a,4)+'</a>  '+(nm?'<span class="lb">'+esc(nm)+'</span> ':'')+ops(d[1])+'</div>'});
 b.innerHTML=h;b.scrollTop=b.scrollHeight}
// las vigilancias: [qué (1 leer, 2 escribir, 4 entrada, 8 salida), desde, hasta, máscara, condición, cada, veces]
function wpName(w){var k=w[0],a;if(k&3)a=hx(w[1],4)+(w[2]!=w[1]?'-'+hx(w[2],4):'');else a=(w[3]==255?hx(w[1]&255,2):hx(w[1],4)+(w[3]!=65535?'&'+hx(w[3],4):''));
 var n=k&3?lab(w[1]):'';return '<span class="eye">◉</span> '+esc(D['k'+k]||k)+' '+a+(n?' <span class="lb">'+esc(n)+'</span>':'')+extra(w[4],w[5],w[6])}
function wps(){var h='';S.wp.forEach(function(w,i){h+='<div><span>'+wpName(w)+'</span>'+(D.ro=='1'?'':'<span class="x" data-w="'+i+'" title="'+esc(D.del)+'">×</span>')+'</div>'});
 $('wpl').innerHTML=h||'<span class="hint">'+esc(D.nwp)+'</span>'}
function hitText(h){var k=h[0],t=k==1?D.hr:k==2?D.hw:k==4?D.hi:D.ho;return t+' '+hx(h[1],4)+' = '+hx(h[2],2)+' ('+D.hpc+' '+hx(h[3],4)+')'}
function wpAdd(){var k=+$('wpk').value,v=$('wpi').value.trim(),m,s;
 if(k&3){m=v.match(/^(.+?)(?:\s*-\s*(.+))?$/);var a=m?addr(m[1]):null,b=m&&m[2]?addr(m[2]):a;if(a===null||b===null){$('wpi').select();return}s=hx(a,4)+(b!=a?'-'+hx(b,4):'')}
 else{m=v.replace(/^[$#]|^0x/i,'').match(/^([0-9a-f]{1,4})h?(?:&([0-9a-f]{1,4}))?$/i);if(!m){$('wpi').select();return}
  var p=parseInt(m[1],16),mk=m[2]!==undefined?parseInt(m[2],16):(m[1].length<=2?255:65535);s=hx(p,4)+'&'+hx(mk,4)}
 cmd('w+:'+k+':'+s+extraCmd('wpc','wpn'));$('wpi').value='';clearExtra('wpc','wpn')}
// cambiar registros y memoria (en pausa)
function editor(el,val,size,done){var i=document.createElement('input');i.value=val;i.maxLength=size;var o=el.innerHTML;el.innerHTML='';el.appendChild(i);i.focus();i.select();var fin=false;
 i.onkeydown=function(e){e.stopPropagation();if(e.key=='Enter'){e.preventDefault();fin=true;done(i.value.trim())}else if(e.key=='Escape'){fin=true;el.innerHTML=o}};
 i.onblur=function(){if(!fin)el.innerHTML=o};i.onclick=function(e){e.stopPropagation()}}
function editReg(el){var n=el.dataset.r,w=n=='I'||n=='R'?2:4;editor(el,hx(S.r[n],w),w,function(v){if(/^[0-9a-f]+$/i.test(v))cmd('r:'+n+'='+v)})}
function editMem(el){var a=+el.dataset.m;editor(el,el.textContent,64,function(v){v=v.replace(/\s+/g,'');if(/^([0-9a-f]{2})+$/i.test(v)&&v.length<=64){editNext=(a+v.length/2)&65535;cmd('m:'+hx(a,4)+(memBank>=0?':'+memBank:'')+'='+v)}})}
// los símbolos (.sym, .map…): «NOMBRE EQU valor», «NOMBRE = valor», «NOMBRE: valor» o «valor NOMBRE»
function num(t){t=t.trim();var m;if((m=t.match(/^(?:\$|#|0x)([0-9a-f]+)$/i))||(m=t.match(/^([0-9][0-9a-f]*)h$/i)))return parseInt(m[1],16);if(/^[0-9]+$/.test(t))return parseInt(t,10);return null}
function parseSym(txt){var a={},n={},c=0;txt.split(/\r?\n/).forEach(function(l){l=l.replace(/;.*$/,'').trim();if(!l)return;var m,name=null,v=null;
 if((m=l.match(/^([A-Za-z_.@?][\w.@?$]*):?\s+(?:equ|EQU|Equ|defl|DEFL)\s+([^\s,]+)/))||(m=l.match(/^([A-Za-z_.@?][\w.@?$]*):?\s*=\s*([^\s,]+)/))||(m=l.match(/^([A-Za-z_.@?][\w.@?$]*):\s+([^\s,]+)$/))){name=m[1];v=num(m[2])}
 else if((m=l.match(/^([^\s:]+):?\s+([A-Za-z_.@?][\w.@?$]*)$/))&&num(m[1])!==null){name=m[2];v=num(m[1])}
 if(name===null||v===null)return;v&=65535;if(a[v]===undefined)a[v]=name;n[name]=v;n[name.toUpperCase()]=v;c++});return {a:a,n:n,c:c}}
function setSym(f,txt){var r=parseSym(txt);SY={a:r.a,n:r.n,f:f,c:r.c};try{if(f)localStorage.setItem('zxdbg.sym',JSON.stringify({f:f,t:txt}));else localStorage.removeItem('zxdbg.sym')}catch(e){}
 $('syn').innerHTML=f?esc(f)+' ('+r.c+') <span class="x" id="syx" title="'+esc(D.del)+'">×</span>':'';if(S)show()}
// guardar un bloque de memoria
function saveBlk(){var a=addr($('bka').value),l=num('$'+$('bkl').value.trim().replace(/^[$#]|^0x/i,'')),f=$('bkf').value.trim()||'bloque.bin';
 if(a===null||!l||l>65536){$('bkl').select();return}var x=new XMLHttpRequest();x.open('GET',q(urlS,'mem='+a+'&n='+l+'&raw=1'+memQ()));x.responseType='arraybuffer';
 x.onload=function(){if(x.status!=200)return;var u=URL.createObjectURL(new Blob([x.response],{type:'application/octet-stream'})),e=document.createElement('a');e.download=f;e.href=u;document.body.appendChild(e);e.click();e.remove();setTimeout(function(){URL.revokeObjectURL(u)},2000)};x.send()}
// los puntos de parada: [dirección, banco (-1 cualquiera)]
function hasBp(a){return S&&S.bp.some(function(b){return b[0]==a})}
function bpName(b){var n=b[1]>=1000?'':lab(b[0]);return '$'+hx(b[0],4)+(b[1]>=0?':'+bankName(b[1]):'')+(n?' <span class="lb">'+esc(n)+'</span>':'')}
function bps(){var h='';S.bp.forEach(function(b){h+='<div><span class="dot">●</span><span><a href="#" data-a="'+b[0]+'">'+bpName(b)+'</a>'+extra(b[2],b[3],b[4])+'</span>'+(D.ro=='1'?'':'<span class="x" data-b="'+bpKey(b)+'" title="'+esc(D.del)+'">×</span>')+'</div>'});
 $('bpl').innerHTML=h||'<span class="hint">'+esc(D.nbp)+'</span>'}
function bpKey(b){return hx(b[0],4)+(b[1]>=0?':'+bankName(b[1]):'')}
function toggle(a){if(!S)return;var o=S.bp.filter(function(b){return b[0]==a});
 if(o.length)o.forEach(function(b){cmd('bp-:'+bpKey(b))});else cmd('bp+:'+hx(a,4))}
function addr(v){v=v.trim();if(SY.n[v]!==undefined)return SY.n[v];v=v.toUpperCase();if(S&&S.r[v]!==undefined)return S.r[v];if(v=='PC'&&S)return S.r.PC;
 if(SY.n[v]!==undefined)return SY.n[v];var T=LT();if(!S||!S.zx||rom())for(var k in T)if(T[k].toUpperCase()==v)return +k;var n=parseInt(v.replace(/^[$#]|^0X|H$/g,''),16);return isNaN(n)?null:n&65535}
$('ma').onchange=function(){var a=addr(this.value);if(a!==null){memAt=a;this.value=hx(a,4);mem()}};
$('bank').onchange=function(){memBank=+this.value;mem()};
$('pln').onchange=function(){memPlane=+this.value;mem()};
$('da').onchange=function(){var v=this.value.trim().toUpperCase();if(v==''||v=='PC'){disAt=null;this.value='PC'}else{var a=addr(v);if(a!==null){disAt=a;this.value=hx(a,4)}}dis()};
document.addEventListener('click',function(e){var g=e.target.closest('[data-g]');if(g){toggle(+g.dataset.g);return}
 var ed=S&&S.p&&D.ro!='1';
 if(e.target.closest('#syx')){setSym('','');return}
 var wx=e.target.closest('[data-w]');if(wx){cmd('w-:'+wx.dataset.w);return}
 var rx=e.target.closest('[data-rs]');if(rx){cmd('rs-:'+rx.dataset.rs);return}
 var pw=e.target.closest('[data-pw]');if(pw){cmd('w+:12:'+hx(+pw.dataset.pw,4)+'&FFFF');return}
 var rg=e.target.closest('#regs span[data-r]');if(rg&&ed&&!rg.querySelector('input')){editReg(rg);return}
 var fg=e.target.closest('#flags span[data-f]');if(fg&&ed){cmd('r:AF='+hx(S.r.AF^+fg.dataset.f,4));return}
 var mb=e.target.closest('#mem .mb');if(mb&&ed&&memPlane<0&&!mb.querySelector('input')&&!e.shiftKey){editMem(mb);return}
 var x=e.target.closest('[data-b]');if(x){cmd('bp-:'+x.dataset.b);return}
 var t=e.target.closest('a[data-a]');if(!t)return;e.preventDefault();var a=+t.dataset.a;
 if(t.closest('#mem')||e.shiftKey){memAt=a;$('ma').value=hx(a,4);mem()}else{disAt=a;$('da').value=hx(a,4);dis();memAt=a;$('ma').value=hx(a,4);mem()}});
function cmd(c){if(D.ro=='1')return;var f=new FormData(fc);f.append('c',c);var x=new XMLHttpRequest();x.open('POST',fc.action);x.onload=function(){lastKey='';setTimeout(load,c=='frame'?120:30)};x.send(f)}
function go(c){if(c!='pause'){disAt=null;$('da').value='PC'}cmd(c)}
['pause','run','frame','step','over','out'].forEach(function(i){$(i).onclick=function(){go(i)}});
$('dz').addEventListener('dblclick',function(e){var l=e.target.closest('[data-l]');if(!l||e.target.closest('[data-g],a')||!S||!S.p)return;
 window.getSelection&&window.getSelection().removeAllRanges();go('to:'+hx(+l.dataset.l,4))});
function bpAdd(){var v=$('bpi').value.trim(),m=v.match(/^(.+?)(?::(\d+|mf|div|trdos|if1|if2|snet|lec|dock|exrom))?$/i),a=m?addr(m[1]):null;
 if(a===null){$('bpi').select();return}cmd('bp+:'+hx(a,4)+(m[2]!==undefined?':'+m[2]:'')+extraCmd('bpc','bpn'));$('bpi').value='';clearExtra('bpc','bpn')}
$('bpb').onclick=bpAdd;$('rb').onclick=rsAdd;
['bpc','bpn'].forEach(function(i){$(i).onkeydown=function(e){if(e.key=='Enter')bpAdd()}});
['wpc','wpn'].forEach(function(i){$(i).onkeydown=function(e){if(e.key=='Enter')wpAdd()}});
['rl','rc'].forEach(function(i){$(i).onkeydown=function(e){if(e.key=='Enter')rsAdd()}});
$('trc').onchange=function(){cmd('tr:'+(this.checked?1:0))};
$('sik').onchange=function(){cmd('si:'+(this.checked?1:0))};
$('ptc').onchange=function(){cmd('ports:'+(this.checked?1:0))};$('ptx').onclick=function(){cmd('portsclr')};
$('hmk').onchange=function(){cmd('heat:'+(this.checked?1:0))};$('hmq').onchange=function(){cmd('hacc:'+(this.checked?1:0))};$('hmx').onclick=function(){cmd('heatclr')};
$('hmc').onmousemove=function(e){var a=heatAddr(e);if(a===null||!heatData)return;var v=heatData[a],t=[],n=lab(a);
 if(v&1)t.push('<span class="lgr">'+esc(D.k1)+'</span>');if(v&2)t.push('<span class="lgw">'+esc(D.k2)+'</span>');if(v&16)t.push('<span class="lgx">'+esc(D.exe)+'</span>');
 $('hmi').innerHTML=hx(a,4)+(n?' <span class="lb">'+esc(n)+'</span>':'')+': '+(t.length?t.join(', '):esc(D.nada))};
$('hmc').onclick=function(e){var a=heatAddr(e);if(a===null)return;memAt=a;$('ma').value=hx(a,4);mem();if(heatData&&heatData[a]&16){disAt=a;$('da').value=hx(a,4);dis()}};
setInterval(function(){if(S&&S.heat&&!S.p)heatTick(false)},1000);$('wpb').onclick=wpAdd;$('wpi').onkeydown=function(e){if(e.key=='Enter')wpAdd()};
$('wpk').onchange=function(){$('wpi').placeholder=+this.value&3?'5C00 / 4000-5AFF':'FE / 7FFD&8002'};
$('bkt').onclick=function(){var b=$('blk');b.hidden=!b.hidden;if(!b.hidden){$('bka').value=hx(memAt,4)}};$('bks').onclick=saveBlk;
$('syb').onclick=function(){$('syf').click()};
$('syf').onchange=function(){var f=this.files[0];if(!f)return;var rd=new FileReader();rd.onload=function(){setSym(f.name,rd.result)};rd.readAsText(f,'latin1');this.value=''};
try{var sv=JSON.parse(localStorage.getItem('zxdbg.sym')||'null');if(sv)setSym(sv.f,sv.t)}catch(e){}$('bpi').onkeydown=function(e){if(e.key=='Enter')bpAdd()};
// teclas: G seguir, P pausa, S paso, N saltar llamada, U salir, F cuadro, B punto en el PC
document.addEventListener('keydown',function(e){if(e.ctrlKey||e.altKey||e.metaKey||/^(INPUT|SELECT|TEXTAREA)$/.test(e.target.tagName)||!S||D.ro=='1')return;
 var k={g:'run',p:'pause',s:'step',n:'over',u:'out',f:'frame',F5:'run',F10:'over',F11:e.shiftKey?'out':'step'}[e.key.length==1?e.key.toLowerCase():e.key];
 if(e.key.toLowerCase()=='b'){e.preventDefault();toggle(S.r.PC);return}
 if(!k)return;e.preventDefault();if(k=='run'||k=='pause'||S.p)go(k)});
var s=document.createElement('script');s.src=urlL;s.onload=function(){L=window.ZXL||{};L81=window.ZXL81||{};if(S)show()};document.head.appendChild(s);
// el visor de la pantalla: la VRAM (o lo que ha dibujado la ULA) cada vez que para
var SC={w:'mem',m:'a',z:2,ray:1,dim:1,grid:0,brd:0,fl:0,src:'v'},scM=null,scU=null,scKey='',scHov=null,scBusy=0;
(function(){try{var o=JSON.parse(localStorage.getItem('zxdbg.scr')||'{}');for(var k in o)SC[k]=o[k]}catch(e){}})();
function scSave(){try{localStorage.setItem('zxdbg.scr',JSON.stringify(SC))}catch(e){}}
var SCP=[[0,0,0],[0,0,215],[215,0,0],[215,0,215],[0,215,0],[0,215,215],[215,215,0],[215,215,215],
 [0,0,0],[0,0,255],[255,0,0],[255,0,255],[0,255,0],[0,255,255],[255,255,0],[255,255,255]];
function scAd(x,y){return((y&0xC0)<<5)|((y&7)<<8)|((y&0x38)<<2)|(x>>3)}
function getBin(u,f){var x=new XMLHttpRequest();x.open('GET',u);x.responseType='arraybuffer';x.onload=function(){f(x.status==200?new Uint8Array(x.response):null)};x.onerror=function(){f(null)};x.send()}
function scBank(){if(!S)return -1;if(SC.src=='5')return 5;if(SC.src=='7')return 7;if(SC.src=='v'&&S.nb)return S.p7!==undefined&&(S.p7&8)?7:5;return -1}
function scAddr(){if(SC.src=='a'){var v=parseInt($('sca').value,16);return isNaN(v)?0x4000:v&65535}return scBank()>=0?0:0x4000}
function scBeam(){var s=S;if(!s||!s.lw)return null;var l0=Math.floor(s.fsb/s.lw),l=Math.floor(s.t/s.lw);
 return {y:l-l0,x:((s.t%s.lw)-(s.fsb%s.lw))*2,line:l,t:s.t}}
function scTick(){if(S)$('scp').hidden=!!(S.zx||S.ace||S.sam);if(!S||!S.p||S.zx||S.ace||S.sam)return;var key=S.f+':'+S.t+':'+S.r.PC+':'+SC.src+':'+SC.w+':'+$('sca').value+':'+(S.p7||0);
 if(key==scKey||scBusy)return;scKey=key;scBusy=1;var b=scBank();
 getBin(q(urlS,'mem='+scAddr()+'&n=6912&raw=1'+(b>=0?'&bank='+b:'')),function(m){scM=m&&m.length>=6912?m:null;
  if(SC.w!='ula'){scBusy=0;scDraw();return}
  getBin(q(urlS,'scr=1'),function(u){scBusy=0;scU=u&&u.length>8?u:null;scDraw()})})}
function scDraw(){var B=SC.brd?32:0,W=256+2*B,H=192+2*B,cv=$('scc'),ov=$('sco');
 [cv,ov].forEach(function(c){c.width=W;c.height=H;c.style.width=W*SC.z+'px';c.style.height=H*SC.z+'px'});
 var c=cv.getContext('2d'),im=c.createImageData(W,H),d=im.data,bm=scBeam(),M=scM,U=null,uw=0,ux=0,uy=0;
 $('scn').textContent='';
 if(SC.w=='ula'){if(scU){var h=new Uint16Array(scU.buffer,0,4);uw=h[0];ux=h[2];uy=h[3];U=new Uint16Array(scU.buffer,8)}else $('scn').textContent=D.scnu}
 for(var y=0;y<H;y++)for(var x=0;x<W;x++){var o=(y*W+x)*4,sx=x-B,sy=y-B,col=[16,18,58],paper=sx>=0&&sy>=0&&sx<256&&sy<192;
  if(U){var p=U[(sy+uy)*uw+sx+ux];col=[(p>>11)*255/31,((p>>5)&63)*255/63,(p&31)*255/31]}
  else if(!paper&&S&&S.bd!==undefined)col=SCP[S.bd];
  else if(M&&paper){var a=M[6144+(sy>>3)*32+(sx>>3)],bt=(M[scAd(sx,sy)]>>(7-(sx&7)))&1,br=a&64?8:0,ink=(a&7)+br,pap=((a>>3)&7)+br;
   if(SC.fl&&(a&128))bt^=1;
   col=SC.m=='p'?(bt?[232,232,232]:[16,18,58]):SC.m=='tp'?SCP[pap]:SC.m=='ti'?SCP[ink]:SCP[bt?ink:pap]}
  if(SC.dim&&bm&&(sy>bm.y||(sy==bm.y&&sx>=bm.x)))col=[col[0]*.45+9,col[1]*.45+10,col[2]*.45+24];
  if(SC.grid&&paper&&((sx&7)==0||(sy&7)==0))col=[col[0]*.7+38,col[1]*.7+38,col[2]*.7+58];
  d[o]=col[0];d[o+1]=col[1];d[o+2]=col[2];d[o+3]=255}
 c.putImageData(im,0,0);scOver();scInfo()}
// la capa de encima: el rayo y la celda del ratón (sin volver a pintar la imagen)
function scOver(){var B=SC.brd?32:0,ov=$('sco'),c=ov.getContext('2d'),bm=scBeam();c.clearRect(0,0,ov.width,ov.height);
 if(SC.ray&&bm){var y=bm.y+B+.5;c.strokeStyle='#36efde';c.lineWidth=1;c.beginPath();c.moveTo(0,y);c.lineTo(ov.width,y);c.stroke();
  c.fillStyle='#36efde';c.fillRect(bm.x+B-1,y-2.5,3,5)}
 if(scHov){c.strokeStyle='#ffd27f';c.strokeRect(B+(scHov.x&~7)+.5,B+(scHov.y&~7)+.5,7,7)}}
function scInfo(){var bm=scBeam(),h='';
 if(scHov&&scM){var x=scHov.x,y=scHov.y,o=scAd(x,y),oa=6144+(y>>3)*32+(x>>3),base=scAddr(),b=scM[o],a=scM[oa],bit=7-(x&7),
  ink=a&7,pap=(a>>3)&7,br=a&64?8:0,cn=D.scc.split('|'),sw=function(i){return '<span class="sw" style="background:rgb('+SCP[i+br]+')'+'"></span>'},
  bk=scBank(),pa=(bk>=0?0x4000:base)+o,aa=(bk>=0?0x4000:base)+oa,tc=S.fsb+y*S.lw+(x>>3)*4;
  h+='<div><b>'+D.scpx+'</b> '+x+', '+y+' · '+D.scch+' '+(y>>3)+', '+(x>>3)+'</div>'+
   '<div><b>'+D.scby+'</b> '+link(pa&65535)+' = '+hx(b,2)+' '+('0000000'+b.toString(2)).slice(-8)+' (bit '+bit+': '+((b>>bit)&1)+')</div>'+
   '<div><b>'+D.scat+'</b> '+link(aa&65535)+' = '+hx(a,2)+' · '+D.scin+' '+sw(ink)+' '+cn[ink]+', '+D.scpa+' '+sw(pap)+' '+cn[pap]+(br?', '+D.scbr:'')+(a&128?', FLASH':'')+'</div>'+
   '<div><b>'+D.scul+'</b> '+D.ln+' '+Math.floor(tc/S.lw)+', T '+tc+'</div>'}
 if(bm)h+='<div style="margin-top:8px"><b>'+D.scry+'</b> <span class="bm">'+D.ln+' '+bm.line+(bm.y>=0&&bm.y<192?' ('+D.scfp+' '+bm.y+')':bm.y<0?' ('+D.scab+')':' ('+D.scbe+')')+', T '+bm.t+'</span></div>';
 h+='<div class="hint">'+esc(D.sch)+'</div>';$('sci').innerHTML=h}
function scSeg(id,k){document.querySelectorAll('#'+id+' button').forEach(function(b){b.classList.toggle('on',''+SC[k]==b.dataset.v);b.onclick=function(){
 SC[k]=k=='z'?+b.dataset.v:b.dataset.v;scSave();document.querySelectorAll('#'+id+' button').forEach(function(z){z.classList.toggle('on',z==b)});
 if(k=='w'){scKey='';scTick()}scDraw()}})}
scSeg('scw','w');scSeg('scm','m');scSeg('scz','z');
['ray','dim','grid','brd','fl'].forEach(function(k){var e=$('sc'+k);e.checked=!!SC[k];e.onchange=function(){SC[k]=e.checked?1:0;scSave();if(k=='ray')scOver();else scDraw()}});
$('scs').value=SC.src;$('sca').hidden=SC.src!='a';
$('scs').onchange=function(){SC.src=this.value;scSave();$('sca').hidden=SC.src!='a';scKey='';scTick()};
$('sca').onchange=function(){scKey='';scTick()};
$('scc').parentNode.onmousemove=function(e){var r=$('scc').getBoundingClientRect(),B=SC.brd?32:0,x=Math.floor((e.clientX-r.left)/SC.z)-B,y=Math.floor((e.clientY-r.top)/SC.z)-B;
 if(x>=0&&y>=0&&x<256&&y<192&&(!scHov||scHov.x!=x||scHov.y!=y)){scHov={x:x,y:y};scOver();scInfo()}};
$('scc').parentNode.onclick=function(){if(!scHov||!scM)return;var bk=scBank(),o=scAd(scHov.x,scHov.y),a=((bk>=0?0x4000:scAddr())+o)&65535;
 if(bk>=0){memBank=bk;$('bank').value=bk}memAt=a;$('ma').value=hx(a,4);mem()};
load();setInterval(load,700);})();
</script>)";

THTTPStatus CZXWebServer::SendDebug (u8 *pBuffer, unsigned *pLength)
{
	CString Html, Line, T1, T2;
	static const char *Keys[] =
	{
		"e", "ps", "rn", "fr", "ln", "cl", "ints", "y", "n", "ram", "scr", "ov", "cur", "bk", "rc", "rr", "ch",
		"sbp", "sto", "sst", "mid", "dbl", "del", "nbp",
		"k1", "k2", "k3", "k4", "k8", "k12", "nwp", "hr", "hw", "hi", "ho", "hpc",
		"si", "cada", "sln", "pap", "tro", "trp",
		"pnone", "pmfr", "pmfw", "pdvr", "pdvw", "ptr", "pi1", "pi2", "plec", "pdock", "pprof", "psnf", "psnr", "psnw", "pro",
		"nay", "act", "per", "nt", "vol", "ton", "rui", "env", "sel",
		"npl", "pto", "ent", "sal", "val", "nor", "wat", "plf", "exe", "nada",
		"dvula", "dvkemp", "dvkempscorp", "dvmouse", "dvfuller", "dvayr", "dvayd", "dvtay", "dvp7ffd", "dvp1ffd",
		"dvpeff7", "dvcmos", "dvfdc", "dvbetasys", "dvsmuc", "dvgs", "dvlec", "dvmf", "dvrtc", "dvsnet", "dvdivmmc",
		"dvdivide", "dvzxmmc", "dvfdc3", "dvif1", "dvscld", "dvhsr", "dvulaplus", "dvcovox", "dvspecdrum",
		"dvsdrive", "dvattr", "dvturbo", "dvfloat", "dvnone", "dvzxula", "dvnmion", "dvnmioff", "dvvsyncend",
		"dvzxprn", "dvchroma", "dvzonxd", "dvzonxr", "zrom", "zromm", "zram", "zramm", "zlow", "qsudg", "dfx",
		"dvacein", "dvaceout", "ascr", "ascrm", "achr", "achrm", "aexp",
		"slow", "fast", "tb", "zpl", "pla", "dvulaout", "pir", "pinr",
		"scnu", "scc", "scpx", "scch", "scby", "scat", "scin", "scpa", "scbr", "scul", "scry", "scfp", "scab", "scbe", "sch"
	};
	const char *Texts[] =
	{
		T ("Sin respuesta de la Pi"), T ("En pausa"), T ("En marcha"), T ("cuadro"), T ("línea"), T ("columna"),
		T ("interrupciones:"), T ("sí"), T ("no"), T ("RAM"), T ("pantalla"), T ("otra cosa encima (divMMC, Multiface…)"),
		T ("como la ve la CPU"), T ("banco"), T ("vuelta de"), T ("vuelta de"), T ("Llamadas"),
		T ("Parado en el punto"), T ("Parado en"), T ("Un paso"), T ("(cuadro a medias)"),
		T ("Doble clic: seguir hasta aquí"), T ("Quitar"), T ("Ninguno. Clic a la izquierda de una línea del desensamblado para poner uno."),
		T ("lectura"), T ("escritura"), T ("lectura o escritura"), T ("entrada del puerto"), T ("salida al puerto"),
		T ("entrada o salida del puerto"), T ("Ninguna."), T ("Lectura de"), T ("Escritura en"), T ("Entrada del puerto"),
		T ("Salida al puerto"), T ("lo hizo"),
		T ("si"), T ("cada"), T ("Parado en la línea"), T ("el papel empieza en la línea"),
		T ("Apagado: márcalo para ir guardando por dónde pasa el programa."), T ("Se ve en pausa."),
		T ("sin memoria (se lee FF)"), T ("ROM del Multiface"), T ("RAM del Multiface"), T ("ROM de la divMMC (esxDOS)"),
		T ("RAM de la divMMC"), T ("ROM del TR-DOS"), T ("ROM del Interface 1"), T ("cartucho del Interface 2"),
		T ("RAM del LEC, página"), T ("cartucho (Dock)"), T ("ProfROM, página"), T ("flash de la Spectranet, página"),
		T ("RAM de la Spectranet, página"), T ("W5100 de la Spectranet (aquí sale como FF)"), T ("solo lectura"),
		T ("Este modelo no tiene AY (o no está puesto)."), T ("el activo"), T ("periodo"), T ("nota"), T ("vol."),
		T ("tono"), T ("ruido"), T ("envolvente"), T ("el registro elegido"),
		T ("Márcalo para ir apuntando los puertos que usa el programa."), T ("puerto"), T ("entradas"), T ("salidas"),
		T ("último"), T ("qué es"), T ("Vigilar este puerto"), T ("Hay más de 64 puertos distintos: los demás no se apuntan."),
		T ("ejecutado"), T ("nada"),
		T ("ULA (teclado, EAR)"), T ("Kempston"), T ("Kempston del Scorpion (y estado del Beta 128)"),
		T ("ratón Kempston"), T ("Fuller"), T ("AY (registro)"), T ("AY (dato)"), T ("AY del Timex"),
		T ("paginación (7FFD)"), T ("paginación (1FFD)"), T ("Pentagon 1024 (EFF7)"), T ("reloj CMOS (Gluk)"),
		T ("Beta 128 (WD1793)"), T ("Beta 128 (sistema)"), T ("SMUC"), T ("General Sound"), T ("LEC"),
		T ("Multiface"), T ("reloj de esxDOS"), T ("Spectranet"), T ("divMMC"), T ("divIDE"), T ("ZXMMC"),
		T ("disquetera del +3"), T ("Interface 1"), T ("Timex SCLD"), T ("Timex (paginación F4)"), T ("ULAplus"),
		T ("Covox"), T ("SpecDrum"), T ("Soundrive"), T ("atributo que lee la ULA (puerto FF)"),
		T ("turbo del Scorpion"), T ("nada (bus flotante)"), T ("nada"),
		T ("ULA del ZX81 (teclado; empieza la VSYNC)"), T ("ULA del ZX81: NMI encendida (SLOW)"),
		T ("ULA del ZX81: NMI apagada (FAST)"), T ("ULA del ZX81: acaba la VSYNC"), T ("ZX Printer"),
		T ("Chroma 81"), T ("ZON X (AY, dato)"), T ("ZON X (AY, registro)"), T ("ROM"), T ("eco de la ROM"),
		T ("RAM"), T ("eco de la RAM"), T ("RAM baja"), T ("RAM del QS UDG"),
		T ("ejecutando la pantalla (la ULA le da NOP)"),
		T ("Jupiter Ace (teclado y cinta; el altavoz, a 0)"), T ("Jupiter Ace (el altavoz, a 1; MIC)"),
		T ("pantalla (la CPU espera al vídeo)"), T ("pantalla (sin esperar: nieve)"),
		T ("caracteres, solo escritura (la CPU espera al vídeo)"), T ("caracteres, solo escritura (sin esperar)"),
		T ("ampliación de RAM"), T ("SLOW (NMI en cada línea)"),
		T ("FAST"), T ("CPU a 7 MHz (los T, a 3,5 MHz)"), T ("Z80 (sin colores)"), T ("plano"),
		T ("ULA (borde, MIC y altavoz)"),
		T ("En pausa, tras volver de la interrupción"), T ("En pausa: la interrupción no ha vuelto (dos cuadros)"),
		T ("Lo que ha dibujado la ULA solo se ve en pausa, con un Spectrum."),
		T ("negro|azul|rojo|magenta|verde|cian|amarillo|blanco"), T ("Píxel"), T ("carácter: fila y columna"),
		T ("Píxeles"), T ("Atributo"), T ("tinta"), T ("papel"), T ("brillo"), T ("La ULA lo lee"), T ("Rayo"),
		T ("fila del papel"), T ("encima del papel"), T ("debajo del papel"),
		T ("Lo atenuado aún no lo ha dibujado la ULA en este cuadro: lo que escriba ahí el programa se verá en este mismo cuadro; lo de antes de la raya, en el siguiente. En «Lo que ha dibujado la ULA», lo atenuado es del cuadro anterior. Clic: la dirección en la memoria.")
	};
	Html.Format ("<!DOCTYPE html><html lang=\"%s\"><head><meta charset=\"utf-8\">", CI18n::Get ()->GetLanguage ());
	Html.Append (PageStyle);
	Html.Append (DebugStyle);
	Line.Format ("<h1>ZXMetalCircle %s</h1>", ZXCIRCLE_VERSION);
	Html.Append (Line);
	AppendNav (&Html, 3);
	Html.Append ("<div id=\"dbg\"");
	for (unsigned i = 0; i < sizeof Keys / sizeof Keys[0]; i++)
	{
		HTMLEscape (Texts[i], &T1);
		Line.Format (" data-%s=\"%s\"", Keys[i], (const char *) T1);
		Html.Append (Line);
	}
	Line.Format (" data-ro=\"%s\"></div>", WebMode () == 2 ? "1" : "0");
	Html.Append (Line);
	boolean bReadOnly = WebMode () == 2;
	const char *pDis = bReadOnly ? " disabled" : "";
	Line.Format ("<div class=\"dbar\"><button id=\"run\"%s title=\"G\">%s</button><button id=\"pause\"%s title=\"P\">%s</button>"
		     "<button id=\"step\" title=\"S\">%s</button><button id=\"over\" title=\"N\">%s</button>",
		     pDis, T ("Seguir"), pDis, T ("Pausa"), T ("Paso"), T ("Saltar llamada"));
	Html.Append (Line);
	Line.Format ("<button id=\"out\" title=\"U\">%s</button><button id=\"frame\" title=\"F\">%s</button>"
		     "<label class=\"sik\" title=\"%s\"><input type=\"checkbox\" id=\"sik\"%s> %s</label>"
		     "<button id=\"syb\" title=\"%s\">%s</button><span class=\"syms\" id=\"syn\"></span>"
		     "<input type=\"file\" id=\"syf\" accept=\".sym,.map,.lbl,.txt,.def,.equ\" hidden>"
		     "<span class=\"stt\" id=\"stt\"></span></div>", T ("Salir de la rutina"), T ("Avanzar un cuadro"),
		     T ("Si en un paso llega una interrupción (INT o NMI), sigue hasta que vuelve en vez de parar en ella (en el ZX81 en modo SLOW hay una NMI en cada línea). También al pausar y al avanzar un cuadro, que paran justo cuando entra la del cuadro siguiente"),
		     pDis, T ("Paso sin interrupciones"),
		     T ("Fichero de símbolos (.sym, .map…) con los nombres de tu programa; se queda en este navegador"), T ("Símbolos…"));
	Html.Append (Line);
	Line.Format ("<div class=\"note\" id=\"none\" hidden>%s</div><div id=\"main\"><div class=\"st\" id=\"info\"></div>"
		     "<div class=\"dg\">", T ("El depurador no funciona con la ZX81+ del cartucho (sí con el ZX80/ZX81 de la página 1)."));
	Html.Append (Line);
	Line.Format ("<div class=\"pn\"><h3>%s</h3><div id=\"regs\"></div><div id=\"flags\"></div>"
		     "<div class=\"hint\">%s</div><h3 style=\"margin-top:12px\">%s</h3><div id=\"pg\"></div>",
		     T ("Registros"), T ("En amarillo, lo que ha cambiado desde la última parada."), T ("Memoria y paginación"));
	Html.Append (Line);
	Line.Format ("<h3 style=\"margin-top:12px\">%s</h3><div id=\"bpl\"></div>"
		     "<div id=\"bpa\"%s><input id=\"bpi\" placeholder=\"8E08 / C000:4\" title=\"%s\">",
		     T ("Puntos de parada"), bReadOnly ? " hidden" : "",
		     T ("Dirección (o registro, o nombre de la ROM) y, si quieres, :banco (de RAM, o de ROM en 0000-3FFF) o lo que tape la ROM: :mf, :div, :trdos, :if1, :if2, :snet, :lec, :dock, :exrom"));
	Html.Append (Line);
	Line.Format ("<input id=\"bpc\" class=\"cn\" placeholder=\"%s\" title=\"%s\"><input id=\"bpn\" class=\"ev\" placeholder=\"%s\" title=\"%s\">"
		     "<button id=\"bpb\">%s</button></div>",
		     T ("si… (A=05)"), T ("Condición (si quieres): un registro (A, HL, IX…) y, en las vigilancias, V (el valor leído o escrito), con &máscara si hace falta, =, !=, <, >, <= o >= y un número en hexadecimal. Por ejemplo A=05, HL>=4000, V&10=10"),
		     T ("cada"), T ("Parar solo cada tantas veces que se cumpla (vacío: todas)"), T ("Poner"));
	Html.Append (Line);
	Line.Format ("<h3 style=\"margin-top:12px\">%s</h3><div id=\"rsl\"></div><div id=\"rsa\"%s>%s <input id=\"rl\" inputmode=\"numeric\"> %s "
		     "<input id=\"rc\" inputmode=\"numeric\" placeholder=\"0\"><button id=\"rb\">%s</button></div><div class=\"hint\" id=\"rsp\"></div>",
		     T ("Parar en una línea del cuadro"), bReadOnly ? " hidden" : "", T ("línea"), T ("columna"), T ("Poner"));
	Html.Append (Line);
	Line.Format ("<h3 style=\"margin-top:12px\">%s</h3><div id=\"wpl\"></div><div id=\"wpa\"%s><select id=\"wpk\">"
		     "<option value=\"2\">%s</option><option value=\"1\">%s</option><option value=\"3\">%s</option>",
		     T ("Vigilancias"), bReadOnly ? " hidden" : "", T ("escritura"), T ("lectura"), T ("lectura o escritura"));
	Html.Append (Line);
	Line.Format ("<option value=\"8\">%s</option><option value=\"4\">%s</option><option value=\"12\">%s</option></select>"
		     "<input id=\"wpi\" placeholder=\"5C00 / 4000-5AFF\" title=\"%s\">",
		     T ("salida al puerto"), T ("entrada del puerto"), T ("entrada o salida del puerto"),
		     T ("Memoria: una dirección o desde-hasta. Puerto: FE (solo la parte baja), 7FFD (entero) o 7FFD&8002 (con máscara)"));
	Html.Append (Line);
	Line.Format ("<input id=\"wpc\" class=\"cn\" placeholder=\"%s\" title=\"%s\"><input id=\"wpn\" class=\"ev\" placeholder=\"%s\" title=\"%s\">"
		     "<button id=\"wpb\">%s</button></div></div>",
		     T ("si… (V&10=10)"), T ("Condición (si quieres): un registro (A, HL, IX…) y, en las vigilancias, V (el valor leído o escrito), con &máscara si hace falta, =, !=, <, >, <= o >= y un número en hexadecimal. Por ejemplo A=05, HL>=4000, V&10=10"),
		     T ("cada"), T ("Parar solo cada tantas veces que se cumpla (vacío: todas)"), T ("Poner"));
	Html.Append (Line);
	Line.Format ("<div class=\"pn\"><h3>%s <span class=\"sp\"></span><input id=\"da\" value=\"PC\" title=\"%s\"></h3>"
		     "<div id=\"dz\"></div></div>", T ("Desensamblado"), T ("Dirección, registro o nombre de la ROM"));
	Html.Append (Line);
	Line.Format ("<div class=\"pn\"><h3>%s</h3><div id=\"stk\"></div><div id=\"chain\"></div>"
		     "<h3 id=\"trh\">%s <label><input type=\"checkbox\" id=\"trc\"%s> %s</label></h3><div id=\"trl\"></div></div>",
		     T ("Pila"), T ("Historial"), bReadOnly ? " disabled" : "", T ("Guardar"));
	Html.Append (Line);
	Line.Format ("<div class=\"pn mempn\"><h3>%s <input id=\"ma\" value=\"5C00\" title=\"%s\"> <select id=\"bank\"></select> <select id=\"pln\" hidden></select>"
		     "<button id=\"bkt\">%s</button><span class=\"sp\" id=\"mn\"></span></h3>",
		     T ("Memoria"), T ("Dirección, registro o nombre de la ROM"), T ("Guardar bloque…"));
	Html.Append (Line);
	Line.Format ("<div id=\"blk\" hidden>%s <input id=\"bka\"> %s <input id=\"bkl\" value=\"1B00\"> %s "
		     "<input id=\"bkf\" value=\"bloque.bin\" style=\"width:10em\"><button id=\"bks\">%s</button></div>"
		     "<div id=\"mem\"></div></div></div>",
		     T ("desde"), T ("bytes (hex.)"), T ("fichero"), T ("Guardar"));
	Html.Append (Line);
	Line.Format ("<div class=\"dg2\"><div class=\"pn\"><h3>%s</h3><div id=\"ayp\"></div></div>"
		     "<div class=\"pn\"><h3>%s <label><input type=\"checkbox\" id=\"ptc\"%s> %s</label><button id=\"ptx\"%s>%s</button></h3><div id=\"ptw\"></div></div>",
		     T ("Registros del AY"), T ("Puertos usados"), bReadOnly ? " disabled" : "", T ("Apuntar"), bReadOnly ? " disabled" : "", T ("Vaciar"));
	Html.Append (Line);
	Line.Format ("<div class=\"pn\"><h3>%s <label><input type=\"checkbox\" id=\"hmk\"%s> %s</label><label><input type=\"checkbox\" id=\"hmq\"%s> %s</label>"
		     "<button id=\"hmx\"%s>%s</button></h3><div class=\"hint\" id=\"hmo\">%s</div>",
		     T ("Mapa de memoria"), bReadOnly ? " disabled" : "", T ("Recoger"), bReadOnly ? " disabled" : "", T ("Acumular"),
		     bReadOnly ? " disabled" : "", T ("Vaciar"),
		     T ("Márcalo para ver qué bytes lee, escribe o ejecuta el programa en cada cuadro (o, con «Acumular», desde que empiezas)."));
	Html.Append (Line);
	Line.Format ("<div id=\"hmw\"><div id=\"hma\"><span>0000</span><span>4000</span><span>8000</span><span>C000</span><span>FFFF</span></div>"
		     "<canvas id=\"hmc\" width=\"256\" height=\"256\" hidden></canvas></div>"
		     "<div class=\"hint\"><span class=\"lgr\">■</span> %s <span class=\"lgw\">■</span> %s <span class=\"lgx\">■</span> %s · %s</div>"
		     "<div id=\"hmi\"></div></div></div>",
		     T ("lectura"), T ("escritura"), T ("ejecutado"), T ("se mezclan (amarillo: leído y escrito; cian: ejecutado y leído); 256 bytes por fila; clic: a la memoria"));
	Html.Append (Line);
	Line.Format ("<div class=\"pn scpn\" id=\"scp\"><h3>%s <select id=\"scs\"><option value=\"v\">%s</option><option value=\"5\">%s 5</option>"
		     "<option value=\"7\">%s</option><option value=\"a\">%s</option></select><input id=\"sca\" value=\"4000\" hidden>"
		     "<span class=\"sp\">%s</span></h3>",
		     T ("Pantalla"), T ("La que se ve"), T ("banco"), T ("Banco 7 (sombra)"), T ("Desde una dirección…"), T ("se lee cada vez que para"));
	Html.Append (Line);
	Line.Format ("<div class=\"vt\"><span class=\"seg\" id=\"scw\"><button data-v=\"mem\">%s</button><button data-v=\"ula\">%s</button></span>"
		     "<span class=\"seg\" id=\"scm\"><button data-v=\"a\">%s</button><button data-v=\"p\">%s</button><button data-v=\"tp\">%s</button><button data-v=\"ti\">%s</button></span>",
		     T ("Memoria (VRAM)"), T ("Lo que ha dibujado la ULA"), T ("Con atributos"), T ("Solo píxeles"), T ("Solo papel"), T ("Solo tinta"));
	Html.Append (Line);
	Line.Format ("<label><input type=\"checkbox\" id=\"scray\"> %s</label><label><input type=\"checkbox\" id=\"scdim\"> %s</label>"
		     "<label><input type=\"checkbox\" id=\"scgrid\"> %s</label><label><input type=\"checkbox\" id=\"scbrd\"> %s</label>"
		     "<label><input type=\"checkbox\" id=\"scfl\"> %s</label>"
		     "<span class=\"seg\" id=\"scz\"><button data-v=\"1\">1×</button><button data-v=\"2\">2×</button><button data-v=\"3\">3×</button></span></div>"
		     "<div class=\"vw\"><div class=\"cvw\"><canvas id=\"scc\"></canvas><canvas id=\"sco\"></canvas></div><div id=\"sci\"></div></div>"
		     "<div class=\"hint\" id=\"scn\"></div></div>",
		     T ("Rayo"), T ("Atenuar lo que falta"), T ("Rejilla"), T ("Borde"), T ("FLASH cambiado"));
	Html.Append (Line);
	Line.Format ("<div class=\"note\">%s</div></div>",
		     T ("Clic en una dirección: la enseña en el desensamblado y en la memoria (con Mayúsculas, solo en la memoria). Clic a la izquierda de una línea: punto de parada; doble clic en ella: seguir hasta ahí. En pausa, clic en un registro, una bandera o un byte de la memoria para cambiarlo (en la memoria se pueden escribir varios bytes seguidos). Teclas: G seguir, P pausa, S paso, N saltar llamada, U salir de la rutina, F avanzar un cuadro, B punto de parada en el PC (también F5, F10, F11 y Mayúsculas+F11). Los nombres de la ROM del 48K son los de «The Complete Spectrum ROM Disassembly» (Ian Logan y Frank O'Hara)."));
	Html.Append (Line);
	Html.Append ("<a id=\"ds\" href=\"/dbgdata\" hidden></a><a id=\"dlab\" href=\"/dbglabels.js\" hidden></a>"
		     "<form id=\"dc\" method=\"post\" action=\"/dbgcmd\" style=\"display:none\"></form>");
	Html.Append (DebugScript);
	Html.Append ("</body></html>");
	AddToken (&Html);

	unsigned nLen = Html.GetLength ();
	if (nLen > *pLength)
	{
		return HTTPInternalServerError;
	}
	memcpy (pBuffer, (const char *) Html, nLen);
	*pLength = nLen;
	return HTTPOK;
}

// /dbgdata: el estado; ?mem=<dirección>&n=<bytes>[&bank=<banco>][&plane=<plano de Spec256>]: memoria
THTTPStatus CZXWebServer::SendDebugData (const char *pParams, u8 *pBuffer, unsigned *pLength,
					 const char **ppContentType)
{
	*ppContentType = "application/json; charset=utf-8";
	CString Out;
	char Arg[16];
	if (GetParam (pParams, "scr", Arg, sizeof Arg))
	{
		// el visor de la pantalla: lo que ha dibujado la ULA (vacío si no lo tiene)
		*ppContentType = "application/octet-stream";
		*pLength = s_pDebug->pScreen != 0 ? s_pDebug->pScreen (pBuffer, *pLength, s_pDebug->pParam) : 0;
		return HTTPOK;
	}
	if (GetParam (pParams, "lab", Arg, sizeof Arg))
	{
		// los nombres del programa (el Ace: sus palabras), {dirección:"nombre"}
		*pLength = s_pDebug->pLabels != 0 ? s_pDebug->pLabels (pBuffer, *pLength, s_pDebug->pParam) : 0;
		return HTTPOK;
	}
	if (GetParam (pParams, "heat", Arg, sizeof Arg))
	{
		// el mapa de memoria: un byte por dirección (1 leído, 2 escrito, 16
		// ejecutado); vacío si no está puesto
		*ppContentType = "application/octet-stream";
		*pLength = s_pDebug->pHeat != 0 ? s_pDebug->pHeat (pBuffer, *pLength, s_pDebug->pParam) : 0;
		return HTTPOK;
	}
	if (GetParam (pParams, "mem", Arg, sizeof Arg))
	{
		unsigned nAddress = 0, nCount = 128;
		int nBank = -1;
		for (const char *p = Arg; *p >= '0' && *p <= '9'; p++)
		{
			nAddress = nAddress * 10 + (*p - '0');
		}
		if (GetParam (pParams, "n", Arg, sizeof Arg))
		{
			nCount = 0;
			for (const char *p = Arg; *p >= '0' && *p <= '9'; p++)
			{
				nCount = nCount * 10 + (*p - '0');
			}
		}
		if (GetParam (pParams, "bank", Arg, sizeof Arg) && Arg[0] >= '0' && Arg[0] <= '9')
		{
			nBank = 0;
			for (const char *p = Arg; *p >= '0' && *p <= '9'; p++)
			{
				nBank = nBank * 10 + (*p - '0');
			}
		}
		int nPlane = -1;			// (Spec256: un plano de color)
		if (GetParam (pParams, "plane", Arg, sizeof Arg) && Arg[0] >= '0' && Arg[0] <= '7')
		{
			nPlane = Arg[0] - '0';
		}
		nAddress &= 0xFFFF;
		if (GetParam (pParams, "raw", Arg, sizeof Arg))
		{
			// el bloque tal cual (para guardarlo): hasta 64 KB, o el banco
			unsigned nMax = nBank >= 0 ? 0x4000 : 0x10000;
			nCount = nCount > nMax ? nMax : nCount;
			if (nCount > *pLength)
			{
				return HTTPInternalServerError;
			}
			*ppContentType = "application/octet-stream";
			*pLength = s_pDebug->pRead (nAddress, nBank, nPlane, pBuffer, nCount, s_pDebug->pParam);
			return HTTPOK;
		}
		nCount = nCount > 256 ? 256 : nCount;
		u8 Data[256];
		nCount = s_pDebug->pRead (nAddress, nBank, nPlane, Data, nCount, s_pDebug->pParam);
		static const char Digits[] = "0123456789ABCDEF";
		char Hex[2 * 256 + 1];
		for (unsigned i = 0; i < nCount; i++)
		{
			Hex[2 * i] = Digits[Data[i] >> 4];
			Hex[2 * i + 1] = Digits[Data[i] & 15];
		}
		Hex[2 * nCount] = '\0';
		Out.Format ("{\"a\":%u,\"b\":\"%s\"}", nAddress, Hex);
	}
	else if (!s_pDebug->pState (&Out, s_pDebug->pParam))
	{
		Out = "{\"none\":1}";
	}
	unsigned nLen = Out.GetLength ();
	if (nLen > *pLength)
	{
		return HTTPInternalServerError;
	}
	memcpy (pBuffer, (const char *) Out, nLen);
	*pLength = nLen;
	return HTTPOK;
}

// /dbglabels.js: los nombres de la ROM del 48K (y las variables del sistema)
// en window.ZXL y los de la del ZX81 en window.ZXL81
THTTPStatus CZXWebServer::SendDebugLabels (u8 *pBuffer, unsigned *pLength, const char **ppContentType)
{
	*ppContentType = "text/javascript; charset=utf-8";
	unsigned nOut = 0;
	auto Put = [&] (const char *pText)
	{
		size_t n = strlen (pText);
		if (nOut + n < *pLength)
		{
			memcpy (pBuffer + nOut, pText, n);
			nOut += n;
		}
	};
	Put ("window.ZXL={");
	for (unsigned i = 0; i < ROMLabels48Count; i++)
	{
		char Item[48];
		CString Text;
		Text.Format ("%s%u:\"%s\"", i > 0 ? "," : "", ROMLabels48[i].nAddress, ROMLabels48[i].pName);
		strncpy (Item, Text, sizeof Item - 1);
		Item[sizeof Item - 1] = '\0';
		Put (Item);
	}
	Put ("};window.ZXL81={");
	for (unsigned i = 0; i < ROMLabels81Count; i++)
	{
		char Item[48];
		CString Text;
		Text.Format ("%s%u:\"%s\"", i > 0 ? "," : "", ROMLabels81[i].nAddress, ROMLabels81[i].pName);
		strncpy (Item, Text, sizeof Item - 1);
		Item[sizeof Item - 1] = '\0';
		Put (Item);
	}
	Put ("};");
	*pLength = nOut;
	return HTTPOK;
}

////////////////////////////////////////////////////////////////////////////////
// El registro (/log, weblog=): lo del anillo de logring.h. La página pide lo
// nuevo cada segundo a /logdata?from=<posición> (primera línea: la posición
// siguiente y si se ha perdido algo; luego el texto) y lo pinta con los
// colores que pone Circle (\x1b[93m aviso, 95 error, 91 pánico); «Descargar»
// es /logdata?all=1 sin los códigos de color.

static const char LogStyle[] = R"(<style>
.lbar{display:flex;flex-wrap:wrap;gap:6px 12px;align-items:center;background:#1c1f55;padding:8px;margin:8px 0}
.lbar button,.lbar a.btn{font:inherit;padding:4px 12px}
.lbar a.btn{background:#efefef;color:#000;text-decoration:none;border:1px solid #767676;border-radius:3px}
.lbar input[type=search]{flex:1;min-width:8em;max-width:18em;font:inherit;background:#0b0c28;color:#e8e8e8;border:1px solid #3a3d8a;padding:4px}
.lbar label{white-space:nowrap;color:#c8c8d8;font-size:.9em}
#log{background:#0b0c28;border:1px solid #3a3d8a;height:62vh;overflow:auto;margin:0;padding:8px;font:13px/1.35 ui-monospace,Consolas,monospace;white-space:pre}
#log.wr{white-space:pre-wrap;overflow-wrap:anywhere}
#log .lw{color:#ffd27f}#log .le{color:#ff8ad8}#log .lp{color:#ff6b6b;font-weight:bold}#log .tm{color:#6a6c80}
#log .lost{color:#8a8ca0;font-style:italic}
.ls{display:flex;justify-content:space-between;gap:8px;color:#8a8ca0;font-size:.85em;margin-top:4px}
.live{color:#36efde}.live::before{content:"\25CF "}.paused{color:#eeeb46}
@media(max-width:719px){.lbar button,.lbar a.btn{flex:1}#log{height:60vh;font-size:12px}}
</style>)";

static const char LogScript[] = R"(<script>(function(){
var log=document.getElementById('log'),st=document.getElementById('state'),cnt=document.getElementById('cnt'),
flt=document.getElementById('flt'),onlyw=document.getElementById('onlyw'),wr=document.getElementById('wr'),
pb=document.getElementById('pause'),D=st.dataset,url=document.getElementById('lu').href,
from=0,paused=false,busy=false,lines=0,rest='',timer=null;
function esc(t){return t.replace(/&/g,'&amp;').replace(/</g,'&lt;')}
function show(d){var f=flt.value.toLowerCase(),w=onlyw.checked;
d.style.display=(!f||d.textContent.toLowerCase().indexOf(f)>=0)&&(!w||d.className)?'':'none'}
function add(text){var bottom=log.scrollTop+log.clientHeight>=log.scrollHeight-8,frag=document.createDocumentFragment();
text=rest+text;var a=text.split('\n');rest=a.pop();
a.forEach(function(l){l=l.replace(/\r$/,'');var c='';var m=l.match(/\x1b\[(\d+)m/);
if(m)c=m[1]=='93'?'lw':m[1]=='95'?'le':m[1]=='91'?'lp':'';l=l.replace(/\x1b\[\d+m/g,'');
if(!l)return;var d=document.createElement('div');if(c)d.className=c;
var t=l.match(/^((?:[A-Z][a-z]{2} [ \d]\d )?\d\d:\d\d:\d\d\.\d\d )(.*)$/);
d.innerHTML=t?'<span class="tm">'+t[1]+'</span>'+esc(t[2]):esc(l);show(d);frag.appendChild(d);lines++});
log.appendChild(frag);cnt.textContent=lines+' '+D.l;if(bottom)log.scrollTop=log.scrollHeight}
function note(t){var d=document.createElement('div');d.className='lost';d.textContent=t;log.appendChild(d)}
function poll(){if(paused||busy)return;busy=true;var x=new XMLHttpRequest();
x.open('GET',url+(url.indexOf('?')<0?'?':'&')+'from='+from);
x.onload=function(){busy=false;if(x.status!=200){st.className='paused';st.textContent=D.e;return}
var r=x.responseText,i=r.indexOf('\n'),h=r.slice(0,i).split(' ');
if(h[1]=='1')note(D.o);from=+h[0];if(r.length>i+1)add(r.slice(i+1));
if(st.className!='live'){st.className='live';st.textContent=D.v}};
x.onerror=function(){busy=false;st.className='paused';st.textContent=D.e};x.send()}
function refilter(){log.querySelectorAll('div:not(.lost)').forEach(show)}
flt.oninput=refilter;onlyw.onchange=refilter;
try{wr.checked=localStorage.getItem('zxlogwr')=='1'}catch(e){}log.classList.toggle('wr',wr.checked);
wr.onchange=function(){log.classList.toggle('wr',wr.checked);try{localStorage.setItem('zxlogwr',wr.checked?'1':'0')}catch(e){}};
pb.onclick=function(){paused=!paused;pb.textContent=paused?D.s:D.p;st.className=paused?'paused':'live';
st.textContent=paused?D.q:D.v;if(!paused)poll()};
document.getElementById('clr').onclick=function(){log.innerHTML='';lines=0;cnt.textContent='0 '+D.l};
poll();timer=setInterval(poll,1000);})();</script>)";

// La prueba de velocidad (/speeddown y /speedup): el tiempo, desde el
// navegador; los bytes de bajada se cuentan según llegan (sin guardarlos)
static const char SpeedScript[] = R"(<script>(function(){
var o=document.getElementById('spd'),dn=document.getElementById('spdd'),up=document.getElementById('spdu'),N=16;
function done(b,t){var s=(performance.now()-t)/1000;o.textContent=Math.round(b/1024/s)+' KB/s ('+(b>>20)+' MB, '+s.toFixed(1)+' s)';dn.disabled=up.disabled=false}
function fail(){o.textContent=o.dataset.e;dn.disabled=up.disabled=false}
dn.onclick=function(){dn.disabled=up.disabled=true;o.textContent=o.dataset.w;var t=performance.now(),b=0;
fetch(document.getElementById('sdn').href+'&mb='+N).then(function(r){if(!r.ok||!r.body)throw 0;var rd=r.body.getReader();
function pump(){return rd.read().then(function(x){if(x.done){done(b,t);return}b+=x.value.length;return pump()})}return pump()}).catch(fail)};
up.onclick=function(){dn.disabled=up.disabled=true;o.textContent=o.dataset.w;var a=new Uint8Array(1<<20),p=[];
for(var i=0;i<a.length;i++)a[i]=i*7&255;for(var i=0;i<N;i++)p.push(a);var f=new FormData();
f.append('f',new Blob(p),'speedtest.bin');var t=performance.now();
fetch(document.getElementById('sup').href,{method:'POST',body:f}).then(function(r){if(!r.ok)throw 0;done(N<<20,t)}).catch(fail)};
})();</script>)";

THTTPStatus CZXWebServer::SendLog (u8 *pBuffer, unsigned *pLength)
{
	CString Html, Line, Texts[8];
	const char *pTexts[8] =
	{
		T ("líneas"), T ("En directo · se actualiza cada segundo"),
		T ("En pausa (la Pi sigue apuntando; al seguir llega lo que falte)"),
		T ("Sin respuesta de la Pi: se vuelve a intentar"), T ("Pausa"), T ("Seguir"),
		T ("(lo anterior ya no estaba: se guardan los últimos 256 KB)"), ""
	};
	for (unsigned i = 0; i < 7; i++)
	{
		HTMLEscape (pTexts[i], &Texts[i]);
	}
	Html.Format ("<!DOCTYPE html><html lang=\"%s\"><head><meta charset=\"utf-8\">", CI18n::Get ()->GetLanguage ());
	Html.Append (PageStyle);
	Html.Append (LogStyle);
	Line.Format ("<h1>ZXMetalCircle %s</h1>", ZXCIRCLE_VERSION);
	Html.Append (Line);
	AppendNav (&Html, 2);
	Line.Format ("<div class=\"lbar\"><button id=\"pause\">%s</button>"
		     "<a class=\"btn\" href=\"/logdata?all=1\" download=\"registro.txt\">%s</a>"
		     "<button id=\"clr\">%s</button><input type=\"search\" id=\"flt\" placeholder=\"%s\">"
		     "<label><input type=\"checkbox\" id=\"onlyw\"> %s</label>"
		     "<label><input type=\"checkbox\" id=\"wr\"> %s</label></div>",
		     (const char *) Texts[4], T ("Descargar"), T ("Limpiar"), T ("Filtrar (p. ej. web, tape, ukbd)"),
		     T ("Solo avisos y errores"), T ("Ajuste de línea"));
	Html.Append (Line);
	Line.Format ("<pre id=\"log\"><div class=\"lost\">%s</div></pre>",
		     T ("(desde el arranque; se guardan los últimos 256 KB)"));
	Html.Append (Line);
	Line.Format ("<div class=\"ls\"><span id=\"state\" class=\"live\" data-l=\"%s\" data-v=\"%s\" data-q=\"%s\" "
		     "data-e=\"%s\" data-p=\"%s\" data-s=\"%s\" data-o=\"%s\">%s</span><span id=\"cnt\"></span></div>"
		     "<a id=\"lu\" href=\"/logdata\" hidden></a>",
		     (const char *) Texts[0], (const char *) Texts[1], (const char *) Texts[2], (const char *) Texts[3],
		     (const char *) Texts[4], (const char *) Texts[5], (const char *) Texts[6], (const char *) Texts[1]);
	Html.Append (Line);
	// la prueba de velocidad de la red: 16 MB de bajada y de subida, sin la
	// tarjeta (lo que sale aquí es lo del navegador; la línea «net: ...
	// speedtest» del registro, lo que ha visto la Pi)
	Line.Format ("<div class=\"lbar\">%s <button id=\"spdd\">%s</button><button id=\"spdu\">%s</button>"
		     " <span id=\"spd\" data-w=\"%s\" data-e=\"%s\"></span></div>"
		     "<a id=\"sdn\" href=\"/speeddown\" hidden></a><a id=\"sup\" href=\"/speedup\" hidden></a>",
		     T ("Velocidad de la red (sin la tarjeta):"), T ("Bajar 16 MB"), T ("Subir 16 MB"),
		     T ("midiendo..."), T ("no ha ido bien"));
	Html.Append (Line);
	Html.Append (LogScript);
	Html.Append (SpeedScript);
	Html.Append ("</body></html>");
	AddToken (&Html);

	unsigned nLen = Html.GetLength ();
	if (nLen > *pLength)
	{
		return HTTPInternalServerError;
	}
	memcpy (pBuffer, (const char *) Html, nLen);
	*pLength = nLen;
	return HTTPOK;
}

// /logdata?from=N: "<siguiente> <perdido>\n" y lo nuevo; ?all=1: todo, sin colores
THTTPStatus CZXWebServer::SendLogData (const char *pParams, u8 *pBuffer, unsigned *pLength,
				       const char **ppContentType)
{
	*ppContentType = "text/plain; charset=utf-8";
	CLogRing *pRing = LogRing ();
	char Arg[24];
	boolean bAll = GetParam (pParams, "all", Arg, sizeof Arg);
	uint64_t nFrom = 0;
	if (!bAll && GetParam (pParams, "from", Arg, sizeof Arg))
	{
		for (const char *p = Arg; *p >= '0' && *p <= '9'; p++)
		{
			nFrom = nFrom * 10 + (*p - '0');
		}
	}
	if (bAll)
	{
		nFrom = pRing->GetStart ();
	}

	unsigned nHead = bAll ? 0 : 32;
	if (*pLength <= nHead + 1)
	{
		return HTTPInternalServerError;
	}
	uint64_t nNext;
	bool bLost;
	unsigned nMax = *pLength - nHead < LOGRING_SIZE ? *pLength - nHead : LOGRING_SIZE;
	unsigned n = pRing->Read (nFrom, (char *) pBuffer + nHead, nMax, &nNext, &bLost);
	if (bAll)
	{
		// sin los códigos de color
		unsigned nOut = 0;
		for (unsigned i = 0; i < n; i++)
		{
			if (pBuffer[i] == 0x1B && i + 1 < n && pBuffer[i + 1] == '[')
			{
				i += 2;
				while (i < n && pBuffer[i] != 'm')
				{
					i++;
				}
				continue;
			}
			pBuffer[nOut++] = pBuffer[i];
		}
		*pLength = nOut;
		return HTTPOK;
	}
	// "<siguiente> <perdido>\n" (a mano: 64 bits)
	char Digits[24], Head[33];
	unsigned nDigits = 0;
	do
	{
		Digits[nDigits++] = (char) ('0' + nNext % 10);
		nNext /= 10;
	}
	while (nNext > 0);
	unsigned nHeadLen = 0;
	while (nDigits > 0)
	{
		Head[nHeadLen++] = Digits[--nDigits];
	}
	Head[nHeadLen++] = ' ';
	Head[nHeadLen++] = bLost ? '1' : '0';
	Head[nHeadLen++] = '\n';
	memmove (pBuffer + nHeadLen, pBuffer + nHead, n);	// (la cabecera, justo delante)
	memcpy (pBuffer, Head, nHeadLen);
	*pLength = nHeadLen + n;
	return HTTPOK;
}

////////////////////////////////////////////////////////////////////////////////
// La configuración desde la web (/config?p=<página>): las filas salen de la
// tabla de settings.cpp (una opción nueva sale aquí sola), cada una con sus
// valores; al guardar, los cambios los hace el bucle del emulador (ver
// webserver.h), y aquí se espera su respuesta.

static CSettings *s_pSettings = 0;
static CString s_ConfigChanges, s_ConfigResult;
static volatile unsigned s_nConfigAsked = 0;	// petición en curso (número)
static volatile unsigned s_nConfigTaken = 0;	// la que tiene el kernel
static volatile unsigned s_nConfigDone = 0;	// la que ha terminado
#define CONFIG_WAIT_MS		10000			// lo que se espera al kernel

void WebSetSettings (CSettings *pSettings)
{
	s_pSettings = pSettings;
}

static boolean HaveSettings (void)
{
	return s_pSettings != 0;
}

boolean WebConfigTake (CString *pChanges)
{
	if (s_nConfigAsked == s_nConfigTaken)
	{
		return FALSE;
	}
	s_nConfigTaken = s_nConfigAsked;
	*pChanges = s_ConfigChanges;
	return TRUE;
}

void WebConfigDone (const char *pResult)
{
	s_ConfigResult = pResult;
	s_nConfigDone = s_nConfigTaken;
}

// Pide al kernel (y espera): FALSE si no contesta
static boolean ConfigRequest (const char *pChanges, CString *pResult)
{
	if (s_nConfigDone != s_nConfigAsked)
	{
		*pResult = T ("La Pi está con otro cambio de la configuración: inténtalo otra vez.");
		return FALSE;
	}
	s_ConfigChanges = pChanges;
	unsigned nAsk = s_nConfigAsked + 1;
	s_nConfigAsked = nAsk;
	for (unsigned t = 0; t < CONFIG_WAIT_MS / 10 && s_nConfigDone != nAsk; t++)
	{
		CScheduler::Get ()->MsSleep (10);
	}
	if (s_nConfigDone != nAsk)
	{
		s_nConfigTaken = s_nConfigDone = nAsk;	// (se deja: no ha llegado a cogerla)
		*pResult = T ("La Pi no contesta: inténtalo otra vez.");
		return FALSE;
	}
	*pResult = s_ConfigResult;
	return TRUE;
}

// ¿Viene el campo en el formulario, aunque esté vacío? (GetParam no lo
// distingue de que no esté: una IP vacía es «automática»)
static boolean HasField (const char *pForm, const char *pName)
{
	size_t nLen = strlen (pName);
	for (const char *p = pForm; p != 0 && *p != '\0'; )
	{
		if (strncmp (p, pName, nLen) == 0 && p[nLen] == '=')
		{
			return TRUE;
		}
		p = strchr (p, '&');
		p = p != 0 ? p + 1 : 0;
	}
	return FALSE;
}

// Las filas de una página (la 0 con las opciones del modelo elegido detrás)
static boolean OnConfigPage (unsigned nIndex, unsigned nPage, boolean bModel)
{
	const TSettingDef &Def = s_pSettings->GetDef (nIndex);
	if (!CSettings::IsWebRow (nIndex))
	{
		return FALSE;
	}
	return bModel ? Def.nPage == SETTINGS_MODEL_PAGE && nPage == 0 && s_pSettings->IsApplicable (nIndex)
		      : Def.nPage == nPage;
}

CString CZXWebServer::SaveConfig (unsigned nPage, const char *pFormData)
{
	CString Changes, Result;
	for (unsigned bModel = 0; bModel <= 1; bModel++)
	{
		for (unsigned i = 0; i < s_pSettings->GetCount (); i++)
		{
			if (!OnConfigPage (i, nPage, bModel) || CSettings::IsWebLocked (i))
			{
				continue;
			}
			CString Field;
			Field.Format ("o_%s", s_pSettings->GetDef (i).pKey);
			if (!HasField (pFormData, Field))
			{
				continue;		// (deshabilitada o de otro modelo)
			}
			char Value[SETTING_VALUE_LEN];
			GetParam (pFormData, Field, Value, sizeof Value);
			if (strchr (Value, '\n') != 0 || strchr (Value, '\r') != 0)
			{
				continue;
			}
			CString Line;
			Line.Format ("%s=%s\n", s_pSettings->GetDef (i).pKey, Value);
			Changes.Append (Line);
		}
	}
	// «Aplicar y guardar» o «Guardar» (do=save); si no, solo aplicar
	char Do[8];
	if (GetParam (pFormData, "do", Do, sizeof Do) && strcmp (Do, "save") == 0)
	{
		Changes.Append ("!save\n");
	}
	if (Changes.GetLength () == 0)
	{
		return T ("Sin cambios.");
	}
	ConfigRequest (Changes, &Result);
	return Result;
}

// Lo de la configuración que no va en las demás páginas (la de la maqueta)
static const char ConfigStyle[] = R"(<style>
.nav{margin:4px 0 8px}.nav b{color:#e8e8e8}
.secs{position:relative;margin:8px 0}
.secs label.hb{display:flex;align-items:center;gap:10px;padding:8px 10px;background:#3a3d8a;color:#eeeb46;cursor:pointer;user-select:none}
.secs label.hb .ic{font-size:1.3em;line-height:1;color:#e8e8e8}.secs label.hb .fl{margin-left:auto;color:#8a8ca0;font-size:.85em}
.tabs{display:none;flex-direction:column;margin:0;position:absolute;left:0;right:0;top:100%;z-index:6;background:#1c1f55;border:1px solid #3a3d8a}
.tabs a{padding:11px 14px;text-decoration:none;border-bottom:1px solid #2a2c5a}
.tabs a.on{background:#3a3d8a;color:#eeeb46}
.secs .t:checked~.tabs{display:flex}
@media(min-width:720px){.secs label.hb{display:none}.tabs{display:flex;flex-direction:row;flex-wrap:wrap;gap:4px;position:static;border:0;background:none}
.tabs a{padding:5px 9px;background:#1c1f55;border:0}.tabs a.on{background:#3a3d8a}}
form.c{display:block;background:none;padding:0;margin:0}
table.c td.l{width:45%}table.c select,table.c input{width:100%;max-width:22em;box-sizing:border-box;font:inherit;
background:#0b0c28;color:#e8e8e8;border:1px solid #3a3d8a;padding:4px}
table.c select:disabled,table.c input:disabled{opacity:.6}
tr.g td.l{color:#6a6c80}tr.g select,tr.g input{color:#8a8ca0}.r{color:#eeeb46}.lk{color:#8a8ca0;font-size:.85em}
h2{color:#eeeb46;font-size:1.05em;margin:16px 0 4px}
.bar{display:flex;flex-wrap:wrap;gap:8px;align-items:center;margin:10px 0}.bar button{font:inherit;padding:6px 14px}
.note{background:#1c1f55;color:#c8c8d8;padding:6px;margin:8px 0;font-size:.9em}
form.pend{background:#5a3a10;color:#ffd27f;padding:8px;margin:8px 0;display:flex;flex-wrap:wrap;gap:8px;align-items:center}
form.pend span{flex:1;min-width:14em}form.pend button{font:inherit;padding:4px 12px}
.now{background:#1c1f55;border-left:4px solid #36efde;padding:8px;margin:8px 0}.now b{color:#36efde}
</style>)";

// «La Pi» (en la página de Actualización): reiniciar, apagar, imagen segura y
// configuración de fábrica, en tarjetas; cada una pregunta antes en una
// ventana de la página, y lo hace el bucle del emulador (WebPiPoll)
static const char PiStyle[] = R"(<style>
.pi{margin:18px 0 8px}.pi h2{font-size:1em;color:#eeeb46;margin:0 0 4px}.pi .sub{color:#8a8ca0;font-size:.9em;margin:0 0 10px}
.pig{display:grid;grid-template-columns:repeat(2,1fr);gap:10px;max-width:820px}@media(max-width:640px){.pig{grid-template-columns:1fr}}
.pc{display:flex;flex-direction:column;gap:8px;background:#181b4c;border:1px solid #2a2e6e;border-radius:8px;padding:12px 14px}
.pc .t{display:flex;align-items:center;gap:10px;font-weight:600}
.pc .i{width:30px;height:30px;border-radius:50%;display:flex;align-items:center;justify-content:center;background:#23276a;color:#7fd6ff;font-size:16px;flex:none}
.pc p{margin:0;color:#a9abbd;font-size:.88em;line-height:1.35;flex:1}
.pc button,.dlg button{font:inherit;font-size:.92em;padding:6px 14px;border-radius:6px;cursor:pointer;border:1px solid #3a3f8a;background:#23276a;color:#e8e8e8}
.pc button{align-self:flex-start}.pc button:hover,.dlg button:hover{border-color:#7fd6ff}
.pc.main .i{background:#36efde;color:#10123a}.pc.main button,.dlg button.y{background:#36efde;border-color:#36efde;color:#10123a;font-weight:600}
.pc.danger{border-color:#5a2a3a}.pc.danger .i{background:#3a1c2c;color:#ff5a50}
.pc.danger button{background:transparent;border-color:#ff5a50;color:#ff5a50}.pc.danger button:hover{background:#ff5a50;color:#10123a}
.dlg button.y.d{background:#ff5a50;border-color:#ff5a50}
.ov{position:fixed;inset:0;background:rgba(5,6,25,.72);display:flex;align-items:center;justify-content:center;padding:16px}.ov[hidden]{display:none}
.dlg{background:#181b4c;border:1px solid #2a2e6e;border-radius:10px;max-width:420px;width:100%;padding:18px 20px;box-shadow:0 10px 40px rgba(0,0,0,.5)}
.dlg h3{margin:0 0 8px;color:#eeeb46;font-size:1.05em}.dlg p{margin:0 0 16px;color:#a9abbd;font-size:.92em;line-height:1.4}
.dlg .b{display:flex;gap:8px;justify-content:flex-end;flex-wrap:wrap}
.dlg label{display:flex;gap:8px;align-items:center;font-size:.9em;margin:-6px 0 14px}.dlg label[hidden]{display:none}
.off{display:flex;justify-content:center;padding:40px 0}.off .dlg{text-align:center}
.off .ic{width:56px;height:56px;border-radius:50%;background:#36efde;color:#10123a;font-size:28px;display:flex;align-items:center;justify-content:center;margin:0 auto 12px}
</style>)";

static void AppendPiSection (CString *pHtml, boolean bDirty)
{
	struct { const char *pDo; const char *pClass; const char *pIcon; const char *pTitle; const char *pText;
		 const char *pButton; const char *pAsk; const char *pAskText; } Cards[] =
	{
		{"reboot", "", "&#8635;", T ("Reiniciar"), T ("Vuelve a arrancar la Pi."), T ("Reiniciar"),
		 T ("¿Reiniciar la Pi?"), T ("La Pi vuelve a arrancar; esta página volverá a contestar en unos segundos.")},
		{"poweroff", " main", "&#9211;", T ("Apagar"), T ("Guarda lo pendiente y cierra la tarjeta. Después ya puedes desenchufarla."),
		 T ("Apagar la Pi"), T ("¿Apagar la Pi?"),
		 T ("Se guarda lo pendiente y se cierra la tarjeta. Para encenderla otra vez, desenchúfala y vuelve a enchufarla (en la Pi 5 y la 500, con su botón).")},
		{"safe", "", "&#9635;", T ("Imagen segura"),
		 T ("Reinicia con el HDMI a 640x480, sin modos ni compuesto: para cuando la tele no ve nada."),
		 T ("Reiniciar en modo seguro"), T ("¿Reiniciar con la imagen segura?"),
		 T ("Como la R al arrancar: se quitan de config.txt el modo HDMI y lo del compuesto (la copia, en config.rescate).")},
		{"factory", " danger", "&#9888;", T ("Configuración de fábrica"),
		 T ("Pone config.txt y cmdline.txt como vienen. Los tuyos quedan en los .rescate."),
		 T ("Volver a la de fábrica"), T ("¿Volver a la configuración de fábrica?"),
		 T ("Como mayúsculas + R al arrancar: config.txt y cmdline.txt de fábrica; los tuyos, en config.rescate y cmdline.rescate.")},
	};
	CString Line, A, B, C, D;
	pHtml->Append (PiStyle);
	Line.Format ("<section class=\"pi\"><h2>%s</h2><div class=\"sub\">%s</div><div class=\"pig\">",
		     T ("La Pi"), T ("Reiniciar, apagar o recuperar la imagen sin tener que estar delante de la Pi."));
	pHtml->Append (Line);
	for (unsigned i = 0; i < sizeof Cards / sizeof Cards[0]; i++)
	{
		HTMLEscape (Cards[i].pTitle, &A);
		HTMLEscape (Cards[i].pText, &B);
		HTMLEscape (Cards[i].pAsk, &C);
		HTMLEscape (Cards[i].pAskText, &D);
		Line.Format ("<div class=\"pc%s\"><div class=\"t\"><span class=\"i\">%s</span>%s</div><p>%s</p>"
			     "<button type=\"button\" data-do=\"%s\" data-q=\"%s\" data-t=\"%s\" data-s=\"%u\">",
			     Cards[i].pClass, Cards[i].pIcon, (const char *) A, (const char *) B, Cards[i].pDo,
			     (const char *) C, (const char *) D, i < 2 && bDirty ? 1 : 0);
		pHtml->Append (Line);
		HTMLEscape (Cards[i].pButton, &A);
		pHtml->Append (A);
		pHtml->Append ("</button></div>");
	}
	HTMLEscape (T ("Guardar antes los cambios sin guardar"), &A);
	HTMLEscape (T ("Cancelar"), &B);
	Line.Format ("</div></section><div class=\"ov\" id=\"piov\" hidden><form class=\"dlg\" method=\"post\" action=\"/pi\">"
		     "<h3 id=\"piq\"></h3><p id=\"pit\"></p><label id=\"pil\"><input type=\"checkbox\" name=\"save\" value=\"1\" checked> %s</label>"
		     "<input type=\"hidden\" name=\"do\" id=\"pido\"><div class=\"b\"><button type=\"button\" id=\"pino\">%s</button>"
		     "<button type=\"submit\" class=\"y\" id=\"piyes\"></button></div></form></div>",
		     (const char *) A, (const char *) B);
	pHtml->Append (Line);
	pHtml->Append ("<script>(function(){var o=document.getElementById('piov');function $(i){return document.getElementById(i)}"
		       "document.querySelectorAll('.pc button').forEach(function(b){b.onclick=function(){"
		       "$('piq').textContent=b.dataset.q;$('pit').textContent=b.dataset.t;$('pido').value=b.dataset.do;"
		       "$('piyes').textContent=b.textContent;$('piyes').className=b.closest('.danger')?'y d':'y';$('pil').hidden=b.dataset.s!='1';o.hidden=false}});"
		       "$('pino').onclick=function(){o.hidden=true};o.onclick=function(e){if(e.target==o)o.hidden=true};"
		       "document.addEventListener('keydown',function(e){if(e.key=='Escape')o.hidden=true})})();</script>");
}

// POST /pi (do=reboot|poweroff|safe|factory, save=1): lo pide al bucle del
// emulador y contesta ya, antes de que la Pi se reinicie o se pare
THTTPStatus CZXWebServer::SendPi (const char *pFormData, u8 *pBuffer, unsigned *pLength)
{
	char Do[16], Save[4];
	GetParam (pFormData, "do", Do, sizeof Do);
	GetParam (pFormData, "save", Save, sizeof Save);
	int nUpd = s_pSettings->Find ("updboot");
	unsigned nPage = nUpd >= 0 ? s_pSettings->GetDef (nUpd).nPage : 0;
	if (   strcmp (Do, "reboot") != 0 && strcmp (Do, "poweroff") != 0
	    && strcmp (Do, "safe") != 0 && strcmp (Do, "factory") != 0)
	{
		return SendConfig (nPage, "", pBuffer, pLength);
	}
	CString Request, Result;
	Request.Format ("!pi=%s%s", Do, strcmp (Save, "1") == 0 ? ",save" : "");
	if (!ConfigRequest (Request, &Result) || Result.GetLength () > 0)
	{
		return SendConfig (nPage, Result, pBuffer, pLength);
	}

	boolean bOff = strcmp (Do, "poweroff") == 0;
	CString Html, Line, A, B, C;
	Html.Format ("<!DOCTYPE html><html lang=\"%s\"><head><meta charset=\"utf-8\">", CI18n::Get ()->GetLanguage ());
	if (!bOff)
	{
		Html.Append ("<meta http-equiv=\"refresh\" content=\"25;url=/\">");	// (después de arrancar, con contraseña, se vuelve a entrar)
	}
	Html.Append (PageStyle);
	Html.Append (PiStyle);
	Line.Format ("<h1>ZXMetalCircle %s</h1>", ZXCIRCLE_VERSION);
	Html.Append (Line);
	HTMLEscape (bOff ? T ("La Pi está parada") : T ("La Pi se está reiniciando"), &A);
	HTMLEscape (bOff ? T ("Todo está guardado y la tarjeta, cerrada: ya puedes desenchufarla. Para encenderla otra vez, desenchúfala y vuelve a enchufarla (en la Pi 5 y la 500, con su botón de encendido).")
			 : T ("Esta página se vuelve a cargar sola cuando la Pi haya arrancado."), &B);
	HTMLEscape (bOff ? T ("Esta página ya no contesta.") : T ("Si no vuelve, recárgala tú en unos segundos."), &C);
	Line.Format ("<div class=\"off\"><div class=\"dlg\"><div class=\"ic\">%s</div><h3>%s</h3><p>%s</p>"
		     "<p style=\"margin:0;font-size:.82em;color:#8a8ca0\">%s</p></div></div></body></html>",
		     bOff ? "&#9211;" : "&#8635;", (const char *) A, (const char *) B, (const char *) C);
	Html.Append (Line);
	AddToken (&Html);
	unsigned nLen = Html.GetLength ();
	if (nLen > *pLength)
	{
		return HTTPInternalServerError;
	}
	memcpy (pBuffer, (const char *) Html, nLen);
	*pLength = nLen;
	return HTTPOK;
}

THTTPStatus CZXWebServer::SendConfig (unsigned nPage, const char *pMessage, u8 *pBuffer, unsigned *pLength)
{
	unsigned nPages = CSettings::GetPageCount ();
	if (nPage >= nPages)
	{
		nPage = 0;
	}
	boolean bReadOnly = WebMode () == 2;

	CString Html, Line, Esc;
	Html.Format ("<!DOCTYPE html><html lang=\"%s\"><head><meta charset=\"utf-8\">", CI18n::Get ()->GetLanguage ());
	Html.Append (PageStyle);
	Html.Append (ConfigStyle);
	Line.Format ("<h1>ZXMetalCircle %s</h1>", ZXCIRCLE_VERSION);
	Html.Append (Line);
	AppendNav (&Html, 1);

	// las páginas: pestañas, o el menú ☰ en el móvil
	Line.Format ("<div class=\"secs\"><input type=\"checkbox\" id=\"hb\" class=\"t\">"
		     "<label for=\"hb\" class=\"hb\"><span class=\"ic\">&#9776;</span><span>%u %s</span>"
		     "<span class=\"fl\">&#9660;</span></label><div class=\"tabs\">",
		     nPage + 1, T (CSettings::GetPageTitle (nPage)));
	Html.Append (Line);
	for (unsigned i = 0; i < nPages; i++)
	{
		Line.Format ("<a href=\"/config?p=%u\"%s>%u %s</a>", i, i == nPage ? " class=\"on\"" : "", i + 1,
			     T (CSettings::GetPageTitle (i)));
		Html.Append (Line);
	}
	Html.Append ("</div></div>");

	if (pMessage != 0 && *pMessage != '\0')
	{
		HTMLEscape (pMessage, &Esc);
		Line.Format ("<div class=\"msg\">%s</div>", (const char *) Esc);
		Html.Append (Line);
	}

	// cambios aplicados (aquí, en el menú o con las teclas) sin guardar
	if (s_pSettings->IsDirty () && !bReadOnly)
	{
		Line.Format ("<form class=\"pend\" method=\"post\" action=\"/config?p=%u\"><span>%s</span>"
			     "<button type=\"submit\" name=\"do\" value=\"save\">%s</button></form>",
			     nPage, T ("Hay cambios aplicados sin guardar: se pierden al reiniciar la Pi."), T ("Guardar"));
		Html.Append (Line);
	}

	// en «Máquina», la de ahora si no es la de «Modelo al arrancar»
	const char *pRunning = nPage == 0 ? s_pSettings->GetRunningModelName () : 0;
	if (pRunning != 0)
	{
		CString Name, From, Text;
		HTMLEscape (pRunning, &Name);
		HTMLEscape (s_pSettings->GetRunningModelFrom (), &From);
		if (From.GetLength () > 0)
		{
			Text.Format (T ("Ahora va un <b>%s</b>, puesto al cargar <b>%s</b>."), (const char *) Name, (const char *) From);
		}
		else
		{
			Text.Format (T ("Ahora va un <b>%s</b>."), (const char *) Name);
		}
		Line.Format ("<div class=\"now\">%s %s</div>", (const char *) Text,
			     T ("«Modelo al arrancar» es el de cmdline.txt: lo cargado cambia la máquina de ahora, no esta opción."));
		Html.Append (Line);
	}

	Line.Format ("<form class=\"c\" method=\"post\" action=\"/config?p=%u\">", nPage);
	Html.Append (Line);
	boolean bRestart = FALSE, bLocked = FALSE, bEditable = FALSE;
	for (unsigned bModel = 0; bModel <= 1; bModel++)
	{
		boolean bAny = FALSE;
		for (unsigned i = 0; i < s_pSettings->GetCount (); i++)
		{
			if (!OnConfigPage (i, nPage, bModel))
			{
				continue;
			}
			const TSettingDef &Def = s_pSettings->GetDef (i);
			if (!bAny)
			{
				if (bModel)
				{
					int nModel = s_pSettings->Find ("model");
					HTMLEscape (nModel >= 0 ? s_pSettings->GetValueName (nModel) : "", &Esc);
					Line.Format ("<h2>%s: %s</h2>", T ("Opciones del modelo"), (const char *) Esc);
					Html.Append (Line);
				}
				Html.Append ("<table class=\"c\">");
				bAny = TRUE;
			}
			boolean bLock = CSettings::IsWebLocked (i);
			boolean bOff = bReadOnly || bLock;
			bRestart |= !Def.bLive;
			bLocked |= bLock;
			bEditable |= !bOff;
			HTMLEscape (T (Def.pLabel), &Esc);
			Line.Format ("<tr%s><td class=\"l\">%s%s</td><td>", s_pSettings->IsApplicable (i) ? "" : " class=\"g\"",
				     (const char *) Esc, Def.bLive ? "" : " <span class=\"r\">*</span>");
			Html.Append (Line);

			CString Field;
			Field.Format ("o_%s", Def.pKey);
			if (CSettings::IsFile (i))
			{
				// una ruta de la SD (autorun=)
				CString Value;
				HTMLEscape (s_pSettings->GetValue (i), &Value);
				HTMLEscape (T (Def.pNames), &Esc);
				Line.Format ("<input name=\"%s\" value=\"%s\" placeholder=\"%s\" maxlength=\"%u\" "
					     "autocapitalize=\"off\" spellcheck=\"false\"%s>",
					     (const char *) Field, (const char *) Value, (const char *) Esc,
					     SETTING_VALUE_LEN - 9, bOff ? " disabled" : "");
				Html.Append (Line);
			}
			else if (CSettings::IsEditable (i))
			{
				// se escriben: la IP, el servidor de hora (la contraseña, en la Pi)
				CString Value;
				HTMLEscape (CSettings::IsPassword (i) ? s_pSettings->GetValueName (i)
								      : s_pSettings->GetValue (i), &Value);
				HTMLEscape (T (Def.pNames), &Esc);
				Line.Format ("<input name=\"%s\" value=\"%s\" placeholder=\"%s\" maxlength=\"%u\" "
					     "autocapitalize=\"off\" spellcheck=\"false\"%s>",
					     (const char *) Field, (const char *) Value, (const char *) Esc,
					     CSettings::IsHost (i) ? SETTING_HOST_LEN : 15, bOff ? " disabled" : "");
				Html.Append (Line);
			}
			else
			{
				Line.Format ("<select name=\"%s\"%s>", (const char *) Field, bOff ? " disabled" : "");
				Html.Append (Line);
				int nSelected = s_pSettings->GetChoiceSelected (i);
				const char *pGroupOpen = 0;
				unsigned nCount = s_pSettings->GetChoiceCount (i);
				for (unsigned n = 0; n < nCount; n++)
				{
					char Value[SETTING_VALUE_LEN], Name[SETTING_NAME_LEN + 32];
					const char *pGroup;
					boolean bAllowed = s_pSettings->GetChoice (i, n, Value, sizeof Value, Name, sizeof Name, &pGroup);
					if (*pGroup != '\0' && (pGroupOpen == 0 || strcmp (pGroupOpen, pGroup) != 0))
					{
						if (pGroupOpen != 0)
						{
							Html.Append ("</optgroup>");
						}
						HTMLEscape (pGroup, &Esc);
						Line.Format ("<optgroup label=\"%s\">", (const char *) Esc);
						Html.Append (Line);
						pGroupOpen = pGroup;
					}
					CString ValueEsc;
					HTMLEscape (Value, &ValueEsc);
					HTMLEscape (Name, &Esc);
					Line.Format ("<option value=\"%s\"%s%s>%s</option>", (const char *) ValueEsc,
						     (int) n == nSelected ? " selected" : "", bAllowed ? "" : " disabled",
						     (const char *) Esc);
					Html.Append (Line);
				}
				if (pGroupOpen != 0)
				{
					Html.Append ("</optgroup>");
				}
				Html.Append ("</select>");
			}
			if (bLock && !bReadOnly)
			{
				Line.Format (" <span class=\"lk\">%s</span>", T ("(solo en la Pi)"));
				Html.Append (Line);
			}
			Html.Append ("</td></tr>");
		}
		if (bAny)
		{
			Html.Append ("</table>");
		}
	}

	if (bEditable)
	{
		Line.Format ("<div class=\"bar\"><button type=\"submit\" name=\"do\" value=\"apply\">%s</button>"
			     "<button type=\"submit\" name=\"do\" value=\"save\">%s</button><button type=\"reset\">%s</button>"
			     "<span class=\"st\">%s%s</span></div>",
			     T ("Aplicar"), T ("Aplicar y guardar"), T ("Deshacer"),
			     bRestart ? "<span class=\"r\">*</span> " : "", bRestart ? T ("se aplica al reiniciar la Pi") : "");
		Html.Append (Line);
		Line.Format ("<div class=\"st\">%s</div><div class=\"st\">%s</div>",
			     T ("«Aplicar» lo cambia en la Pi ahora, como el menú (se pierde al reiniciar); «Aplicar y guardar», además, lo guarda en cmdline.txt, como G."),
			     T ("En gris: no se usa con lo elegido ahora (se puede cambiar igual)."));
		Html.Append (Line);
	}
	Html.Append ("</form>");
	if (bReadOnly)
	{
		Line.Format ("<div class=\"note\">%s</div>", T ("Solo se puede ver: la web está en modo solo lectura."));
		Html.Append (Line);
	}
	else if (bLocked)
	{
		Line.Format ("<div class=\"note\">%s</div>",
			     T ("Lo de la propia web (si está encendida, su contraseña y lo que deja hacer) solo se cambia en la Pi: así nadie puede abrirla desde la red."));
		Html.Append (Line);
	}
	// «La Pi», en la página de Actualización
	int nUpd = s_pSettings->Find ("updboot");
	if (!bReadOnly && nUpd >= 0 && s_pSettings->GetDef (nUpd).nPage == nPage)
	{
		AppendPiSection (&Html, s_pSettings->IsDirty ());
	}
	// el menú ☰ se cierra al tocar fuera
	Html.Append ("<script>document.addEventListener('click',function(e){if(!e.target.closest('.secs'))"
		     "document.getElementById('hb').checked=false});</script></body></html>");
	AddToken (&Html);

	unsigned nLen = Html.GetLength ();
	if (nLen > *pLength)
	{
		return HTTPInternalServerError;
	}
	memcpy (pBuffer, (const char *) Html, nLen);
	*pLength = nLen;
	return HTTPOK;
}

// La subida con aviso: la página manda el formulario de subir (o lo que se
// arrastra a la zona de debajo, o un «sustituir») ella misma, a la misma
// dirección y con los mismos campos, para ir enseñando cuánto lleva. Sin
// JavaScript, el formulario va como siempre. Los textos, en data-* del aviso
static const char UploadStyle[] = R"(<style>
.up{position:sticky;top:0;z-index:8;background:#1c1f55;border:2px solid #36efde;padding:10px;margin:10px 0}
.up .h{display:flex;align-items:center;gap:8px}.up .h b{color:#eeeb46;flex:1;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.up button{font:inherit;padding:4px 12px}
.up .f{margin:6px 0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.up .bar{height:14px;background:#0b0c28;border:1px solid #3a3d8a}.up .bar i{display:block;height:100%;width:0;background:#36efde}
.up .n{color:#c8c8d8;font-size:.9em;margin-top:6px}
.up.err{border-color:#ff8a5c}.up.err .bar i{background:#ff8a5c}.up .e{color:#ffd27f;margin-top:6px;font-size:.9em}
.drop{border:2px dashed #3a3d8a;padding:10px;text-align:center;color:#8a8ca0;margin:6px 0}
.drop.on{border-color:#36efde;color:#e8e8e8}
@media(max-width:719px){.up{position:fixed;top:auto;bottom:0;left:0;right:0;margin:0;border-width:2px 0 0}}
@media(hover:none){.drop{display:none}}
</style>)";

static const char UploadScript[] = R"(<script>(function(){
var up=document.getElementById('up'),fm=document.getElementById('upf'),dz=document.getElementById('drop');
if(!up||!fm||!window.FormData||!window.XMLHttpRequest)return;
var D=up.dataset,busy=false,title=document.title;
function q(s){return up.querySelector(s)}
function fmt(s,a){return s.replace(/%(\d)/g,function(m,i){return a[i-1]})}
function mb(n){return n<1048576?Math.round(n/1024)+' KB':(n/1048576).toFixed(1).replace('.',',')+' MB'}
window.addEventListener('beforeunload',function(e){if(busy){e.preventDefault();e.returnValue=''}});
function send(form,files,paths){
var list=files||form.f.files,n=list.length;if(!n||busy)return;
var fd=new FormData(form);if(files){fd.delete('f');for(var i=0;i<n;i++)fd.append('f',files[i],paths?paths[i]:files[i].name)}
var sizes=[],tot=0;for(var i=0;i<n;i++){sizes.push(list[i].size);tot+=list[i].size}
var x=new XMLHttpRequest(),t0=Date.now(),sent=0;busy=true;
up.className='up';up.hidden=false;if(getComputedStyle(up).position=='fixed')document.body.style.paddingBottom=(up.offsetHeight+12)+'px';q('b').textContent=D.t;q('.e').textContent='';q('.f').textContent='';
var bt=q('button');bt.textContent=D.c;bt.onclick=function(){x.abort()};
var sb=fm.querySelector('[type=submit]');if(sb)sb.disabled=true;
function done(k){var a=0,c=0;for(var i=0;i<n;i++){a+=sizes[i];if(a<=k)c++}return c}
x.upload.onprogress=function(e){if(!e.lengthComputable)return;
sent=e.total?tot*e.loaded/e.total:0;var a=0,k=0;for(;k<n-1;k++){a+=sizes[k];if(sent<a)break}
var pc=tot?Math.floor(100*sent/tot):100,s=(Date.now()-t0)/1000,v=s>0.5?sent/s:0;
q('.bar i').style.width=(tot?100*sent/tot:100)+'%';
q('.f').textContent=e.loaded>=e.total?D.w:fmt(D.f,[k+1,n,paths?paths[k]:list[k].name]);
q('.n').textContent=fmt(D.n,[mb(sent),mb(tot),pc])+(v?' \u00b7 '+mb(v)+'/s \u00b7 '+fmt(D.r,[Math.ceil((tot-sent)/v)]):'');
document.title=pc+'% \u00b7 '+title};
function fail(head){busy=false;document.title=title;if(sb)sb.disabled=false;up.className='up err';
q('b').textContent=head;q('.f').textContent=fmt(D.g,[done(sent),n]);q('.e').textContent=D.e;
bt.textContent=D.x;bt.onclick=function(){location.reload()}}
x.onload=function(){busy=false;document.open();document.write(x.responseText);document.close()};
x.onerror=function(){fail(D.k)};x.onabort=function(){fail(D.a)};
x.open('POST',form.action+(paths?'&tree=1':''));x.send(fd)}
window.zxSend=send;
// las carpetas: se recorren aquí y cada fichero va con su ruta (tree=1), sin
// los que dejan en ellas Windows y macOS
function junk(s){return /^(\.DS_Store|\._.*|\.AppleDouble|\.Spotlight-V100|\.Trashes|\.fseventsd|\.TemporaryItems|__MACOSX|Thumbs\.db|ehthumbs(_vista)?\.db|desktop\.ini|\$RECYCLE\.BIN|System Volume Information)$/i.test(s)}
function note(h,f){up.className='up err';up.hidden=false;q('b').textContent=h;q('.f').textContent=f||'';q('.n').textContent='';q('.e').textContent='';q('.bar i').style.width='0';
q('button').textContent=D.x;q('button').onclick=function(){up.hidden=true}}
function tree(fs,ps,bad){var a=[],b=[];for(var i=0;i<fs.length;i++)if(!ps[i].split('/').some(junk)){a.push(fs[i]);b.push(ps[i])}
if(bad)alert(fmt(D.u,[bad]));if(!a.length){note(D.v);return}
if(fm.onsubmit&&fm.onsubmit()===false)return;send(fm,a,b)}
function walk(en){var fs=[],ps=[],bad=0,st=en.map(function(e){return[e,e.name]}).reverse();
function next(){if(!st.length){tree(fs,ps,bad);return}
var t=st.pop(),e=t[0],p=t[1];
if(junk(e.name)){setTimeout(next,0);return}
if(e.isFile){e.file(function(f){fs.push(f);ps.push(p);next()},function(){bad++;next()});return}
var r=e.createReader(),sub=[];
function more(){r.readEntries(function(l){if(l.length){for(var i=0;i<l.length;i++)sub.push([l[i],p+'/'+l[i].name]);more();return}
while(sub.length)st.push(sub.pop());next()},function(){bad++;next()})}
more()}
next()}
var ud=document.getElementById('upd'),ui=document.getElementById('updi');
if(ud&&ui&&'webkitdirectory' in ui&&!matchMedia('(hover:none)').matches){ud.hidden=false;ud.onclick=function(){if(!busy)ui.click()};
ui.onchange=function(){var a=[],b=[];for(var i=0;i<ui.files.length;i++){a.push(ui.files[i]);b.push(ui.files[i].webkitRelativePath||ui.files[i].name)}
ui.value='';tree(a,b,0)}}
fm.addEventListener('submit',function(e){if(e.defaultPrevented)return;e.preventDefault();send(fm)});
if(dz){dz.hidden=false;
dz.addEventListener('dragover',function(e){e.preventDefault();dz.className='drop on'});
dz.addEventListener('dragleave',function(){dz.className='drop'});
dz.addEventListener('drop',function(e){e.preventDefault();dz.className='drop';
if(busy)return;
var it=e.dataTransfer.items,en=[],dir=false;
for(var i=0;it&&i<it.length;i++){var w=it[i].webkitGetAsEntry&&it[i].webkitGetAsEntry();if(w){en.push(w);dir=dir||w.isDirectory}}
if(dir){walk(en);return}
var fs=e.dataTransfer.files;if(!fs.length)return;
if(fm.onsubmit&&fm.onsubmit()===false)return;send(fm,fs)})}
})();</script>)";

struct TDirEntry
{
	char Name[256];
	boolean bDir;
	unsigned nSize;
};

static int CompareEntries (const TDirEntry *a, const TDirEntry *b)
{
	if (a->bDir != b->bDir)
	{
		return a->bDir ? -1 : 1;
	}
	return strcasecmp (a->Name, b->Name);
}

// El contenido de un ZIP: los ficheros que se pueden cargar llevan enlace (se
// carga ese, sin preguntar en la pantalla de la Pi); el resto, solo el nombre
#define WEB_ZIP_MAX_SIZE	(32 * 1024 * 1024)		// como los que abre el emulador

THTTPStatus CZXWebServer::SendZip (const char *pDir, const char *pZip, u8 *pBuffer, unsigned *pLength)
{
	CString Html, Line, Esc, Enc, Message;
	Html.Format ("<!DOCTYPE html><html lang=\"%s\"><head><meta charset=\"utf-8\">", CI18n::Get ()->GetLanguage ());
	Html.Append (PageStyle);

	CString DirEnc;
	URLEncode (pDir, &DirEnc);
	CString ZipEnc;
	URLEncode (pZip, &ZipEnc);
	HTMLEscape (pZip, &Esc);
	Line.Format ("<h1>ZXMetalCircle %s</h1><p><a href=\"/?d=%s\">%s</a></p><p><b>%s</b></p>", ZXCIRCLE_VERSION,
		     (const char *) DirEnc, T ("Volver a la carpeta"), (const char *) Esc);
	Html.Append (Line);

	// el ZIP entero a memoria (el directorio central apunta a todo el fichero)
	CString SDPath;
	SDPath.Format ("SD:/%s", pZip);
	FIL File;
	u8 *pData = 0;
	unsigned nSize = 0;
	if (f_open (&File, SDPath, FA_READ | FA_OPEN_EXISTING) == FR_OK)
	{
		nSize = f_size (&File);
		if (nSize > 0 && nSize <= WEB_ZIP_MAX_SIZE)
		{
			BusyFile (T ("Red: leyendo %s (%u KB)"), pZip, nSize);
			pData = new u8[nSize];
			unsigned nRead = 0;
			if (pData != 0 && (f_read (&File, pData, nSize, &nRead) != FR_OK || nRead != nSize))
			{
				delete [] pData;
				pData = 0;
			}
		}
		f_close (&File);
	}

	CZipFile Zip;
	if (pData == 0 || !Zip.Open (pData, nSize))
	{
		Line.Format ("<div class=\"msg\">%s</div>", nSize > WEB_ZIP_MAX_SIZE ? T ("ZIP demasiado grande")
										       : T ("ZIP no válido"));
		Html.Append (Line);
	}
	else
	{
		Html.Append ("<table class=\"f\">");
		unsigned nShown = 0;
		for (unsigned i = 0; i < Zip.GetCount (); i++)
		{
			const char *pName = Zip.GetName (i);
			const char *pBase = Zip.GetBaseName (i);
			if (Zip.IsDirectory (i) || strncmp (pName, "__MACOSX", 8) == 0 || pBase[0] == '.')
			{
				continue;
			}
			HTMLEscape (pName, &Esc);
			CString NameCell;
			if (IsZipLoadable (pBase))
			{
				URLEncode (pName, &Enc);
				NameCell.Format ("<a href=\"/load?d=%s&f=%s&e=%s\">%s</a>", (const char *) DirEnc,
						 (const char *) ZipEnc, (const char *) Enc, (const char *) Esc);
			}
			else
			{
				NameCell = Esc;
			}
			Line.Format ("<tr><td class=\"n\">%s</td><td class=\"s\">%u KB</td></tr>", (const char *) NameCell,
				     (Zip.GetSize (i) + 1023) / 1024);
			Html.Append (Line);
			nShown++;
		}
		Html.Append ("</table>");
		if (nShown == 0)
		{
			Line.Format ("<p class=\"st\">%s</p>", T ("El ZIP está vacío"));
			Html.Append (Line);
		}
	}
	delete [] pData;

	Html.Append ("</body></html>");
	AddToken (&Html);

	unsigned nLen = Html.GetLength ();
	if (nLen > *pLength)
	{
		return HTTPInternalServerError;
	}
	memcpy (pBuffer, (const char *) Html, nLen);
	*pLength = nLen;
	return HTTPOK;
}

THTTPStatus CZXWebServer::SendDirectory (const char *pDir, const char *pMessage,
					 u8 *pBuffer, unsigned *pLength)
{
	// Lee el directorio
	const unsigned nMaxEntries = 2000;
	TDirEntry *pEntries = new TDirEntry[nMaxEntries];
	if (pEntries == 0)
	{
		return HTTPInternalServerError;
	}

	unsigned nEntries = 0;
	CString SDDir;
	SDDir.Format ("SD:/%s", pDir);
	DIR Dir;
	FILINFO Info;
	if (f_opendir (&Dir, SDDir) == FR_OK)
	{
		while (   nEntries < nMaxEntries
		       && f_readdir (&Dir, &Info) == FR_OK && Info.fname[0] != '\0')
		{
			if (Info.fattrib & (AM_HID | AM_SYS))
			{
				continue;
			}
			if (   CExclusions::Get () != 0		// excluir.txt
			    && CExclusions::Get ()->IsExcluded (SDDir, Info.fname, (Info.fattrib & AM_DIR) != 0))
			{
				continue;
			}
			// (un nombre que no cabe: el corto 8.3, que también vale)
			const char *pName =    strlen (Info.fname) < sizeof pEntries[0].Name || Info.altname[0] == '\0'
					    ? Info.fname : Info.altname;
			strncpy (pEntries[nEntries].Name, pName, sizeof pEntries[0].Name - 1);
			pEntries[nEntries].Name[sizeof pEntries[0].Name - 1] = '\0';
			pEntries[nEntries].bDir = (Info.fattrib & AM_DIR) != 0;
			pEntries[nEntries].nSize = Info.fsize;
			nEntries++;
		}
		f_closedir (&Dir);
	}

	// orden: carpetas primero, luego por nombre (inserción: listas pequeñas)
	for (unsigned i = 1; i < nEntries; i++)
	{
		TDirEntry Tmp = pEntries[i];
		unsigned j = i;
		while (j > 0 && CompareEntries (&pEntries[j - 1], &Tmp) > 0)
		{
			pEntries[j] = pEntries[j - 1];
			j--;
		}
		pEntries[j] = Tmp;
	}

	CString Html;
	CString Esc, Enc, Line;

	Html.Format ("<!DOCTYPE html><html lang=\"%s\"><head><meta charset=\"utf-8\">", CI18n::Get ()->GetLanguage ());
	Html.Append (PageStyle);

	Line.Format ("<h1>ZXMetalCircle %s</h1>", ZXCIRCLE_VERSION);
	Html.Append (Line);
	AppendNav (&Html, 0);
	Html.Append ("<div class=\"st\">");
	HTMLEscape (WebGetStatus (), &Esc);
	Html.Append (Esc);
	Html.Append ("</div>");

	Line.Format ("<form action=\"/buscar\">%s "
		     "<input name=\"q\"> <input type=\"submit\" value=\"%s\"></form>",
		     T ("Buscar programas en internet (ZXDB):"), T ("Buscar"));
	Html.Append (Line);

	if (pMessage != 0 && *pMessage != '\0')
	{
		HTMLEscape (pMessage, &Esc);
		Html.Append ("<div class=\"msg\">");
		Html.Append (Esc);
		Html.Append ("</div>");
	}

	// ruta actual con enlaces a cada nivel
	Html.Append ("<p><a href=\"/\">SD:</a>");
	{
		char Partial[HTTP_MAX_PATH + 1];
		unsigned n = 0;
		for (const char *p = pDir; *p != '\0'; p++)
		{
			Partial[n++] = *p;
			if (p[1] == '/' || p[1] == '\0')
			{
				Partial[n] = '\0';
				const char *pLast = FindLast (Partial, '/');
				HTMLEscape (pLast != 0 ? pLast + 1 : Partial, &Esc);
				URLEncode (Partial, &Enc);
				Line.Format (" / <a href=\"/?d=%s\">%s</a>", (const char *) Enc, (const char *) Esc);
				Html.Append (Line);
			}
		}
	}
	Html.Append ("</p>");

	URLEncode (pDir, &Enc);
	CString DirEnc = Enc;
	CString DirEsc;
	HTMLEscape (pDir, &DirEsc);

	boolean bReadOnly = WebMode () == 2;

	// sin protección, en la raíz o en una carpeta del sistema se avisa antes de
	// poner algo (subir o pegar), porque puede sustituir algo del sistema
	CString PutWarn;
	if (!WebProtect () && (pDir[0] == '\0' || WebIsSystemFolder (pDir)))
	{
		CString WarnJS, WarnAttr;
		JSText (T ("Aquí hay ficheros del sistema: si sustituyes alguno por error, la Pi puede no arrancar. ¿Seguro?"),
			&WarnJS);
		HTMLEscape (WarnJS, &WarnAttr);
		PutWarn.Format (" onsubmit=\"return confirm('%s')\"", (const char *) WarnAttr);
	}

	if (s_Cut[0] != '\0' && !bReadOnly)
	{
		CString CutEsc;
		HTMLEscape (s_Cut, &CutEsc);
		Line.Format ("<div class=\"cut\">%s <b>%s</b> "
			     "<form class=\"i\" action=\"%s\"%s><input type=\"hidden\" name=\"d\" value=\"%s\">"
			     "<input type=\"hidden\" name=\"f\" value=\"%s\">"
			     "<input type=\"hidden\" name=\"to\" value=\"%s\"><button>%s</button></form> "
			     "<a href=\"/nocut?d=%s\">%s</a></div>",
			     s_bCutCopy ? T ("Copiando:") : T ("Moviendo:"), (const char *) CutEsc,
			     s_bCutCopy ? "/cp" : "/mv", (const char *) PutWarn, (const char *) DirEsc, (const char *) CutEsc,
			     (const char *) DirEsc, T ("Pegar aquí"), (const char *) DirEnc, T ("Cancelar"));
		Html.Append (Line);
	}
	if (!bReadOnly)
	{
		// el aviso de la subida (lo enseña UploadScript) y sus textos
		Html.Append (UploadStyle);
		CString Title, Texts[13];
		HTMLEscape (pDir, &Esc);
		Title.Format (T ("Subiendo a SD:/%s"), (const char *) Esc);
		const char *pTexts[13] =
		{
			T ("Cancelar"), T ("%1 de %2: %3"), T ("Terminando…"), T ("%1 de %2 (%3 %)"),
			T ("quedan %1 s"), T ("Han llegado enteros %1 de %2."),
			T ("Lo que no llegó entero no queda en la SD. Vuelve a cargar la página para ver lo que se ha guardado."),
			T ("Cerrar"), T ("Subida cortada"), T ("Subida cancelada"), (const char *) Title,
			T ("No se han podido leer %1 ficheros o carpetas: se sube el resto."),
			T ("En la carpeta no hay ningún fichero que subir")
		};
		for (unsigned i = 0; i < 13; i++)
		{
			HTMLEscape (pTexts[i], &Texts[i]);
		}
		Line.Format ("<div class=\"up\" id=\"up\" hidden data-c=\"%s\" data-f=\"%s\" data-w=\"%s\" data-n=\"%s\" "
			     "data-r=\"%s\" data-g=\"%s\" data-e=\"%s\" data-x=\"%s\" data-k=\"%s\" data-a=\"%s\" data-t=\"%s\" data-u=\"%s\" data-v=\"%s\">"
			     "<div class=\"h\"><b></b><button type=\"button\"></button></div><div class=\"f\"></div>"
			     "<div class=\"bar\"><i></i></div><div class=\"n\"></div><div class=\"e\"></div></div>",
			     (const char *) Texts[0], (const char *) Texts[1], (const char *) Texts[2], (const char *) Texts[3],
			     (const char *) Texts[4], (const char *) Texts[5], (const char *) Texts[6], (const char *) Texts[7],
			     (const char *) Texts[8], (const char *) Texts[9], (const char *) Texts[10],
			     (const char *) Texts[11], (const char *) Texts[12]);
		Html.Append (Line);

		Line.Format ("<form id=\"upf\" method=\"post\" enctype=\"multipart/form-data\" action=\"/up?d=%s\"%s>"
			     "%s <input type=\"file\" name=\"f\" multiple> "
			     "<input type=\"submit\" value=\"%s\"> <button type=\"button\" id=\"upd\" hidden>%s</button>"
			     "</form><input type=\"file\" id=\"updi\" webkitdirectory hidden>",
			     (const char *) DirEnc, (const char *) PutWarn,
			     T ("Subir a esta carpeta:"), T ("Subir"), T ("Subir una carpeta..."));
		Html.Append (Line);
		Line.Format ("<div class=\"drop\" id=\"drop\" hidden>%s</div>", T ("o arrastra aquí ficheros o carpetas"));
		Html.Append (Line);
	}

	Html.Append ("<table class=\"f\">");
	if (pDir[0] != '\0')
	{
		char Parent[HTTP_MAX_PATH + 1];
		strncpy (Parent, pDir, sizeof Parent - 1);
		Parent[sizeof Parent - 1] = '\0';
		char *pSlash = (char *) FindLast (Parent, '/');
		if (pSlash != 0)
		{
			*pSlash = '\0';
		}
		else
		{
			Parent[0] = '\0';
		}
		URLEncode (Parent, &Enc);
		Line.Format ("<tr><td><a href=\"/?d=%s\">[..]</a></td><td></td><td></td></tr>",
			     (const char *) Enc);
		Html.Append (Line);
	}

	for (unsigned i = 0; i < nEntries; i++)
	{
		CString Rel;
		Rel.Format (pDir[0] != '\0' ? "%s/%s" : "%s%s", pDir, pEntries[i].Name);
		URLEncode (Rel, &Enc);
		HTMLEscape (pEntries[i].Name, &Esc);
		CString RelEsc;
		HTMLEscape (Rel, &RelEsc);
		boolean bDir = pEntries[i].bDir;

		// el nombre: entra en la carpeta, carga el fichero o, si no se puede cargar, nada
		CString Name;
		if (bDir)
		{
			Name.Format ("<a href=\"/?d=%s\">[%s]</a>", (const char *) Enc, (const char *) Esc);
		}
		else if (HasExtension (pEntries[i].Name, ".zip"))
		{
			Name.Format ("<a href=\"/zip?d=%s&f=%s\">%s</a>", (const char *) DirEnc, (const char *) Enc,
				     (const char *) Esc);
		}
		else if (IsWebLoadable (pEntries[i].Name))
		{
			CString Confirm;
			if (IsHardDisk (pEntries[i].Name))
			{
				CString Ask, AskJS, AskAttr;
				Ask.Format (T ("¿Montar %s como disco duro? Se reinicia el Spectrum."), pEntries[i].Name);
				JSText (Ask, &AskJS);
				HTMLEscape (AskJS, &AskAttr);
				Confirm.Format (" onclick=\"return confirm('%s')\"", (const char *) AskAttr);
			}
			Name.Format ("<a href=\"/load?d=%s&f=%s\"%s>%s</a>", (const char *) DirEnc, (const char *) Enc,
				     (const char *) Confirm, (const char *) Esc);
		}
		else
		{
			Name = Esc;
		}

		// las acciones
		CString Actions;
		if (!bDir)
		{
			Line.Format ("<a href=\"/sd/%s\" download>%s</a>", (const char *) Enc, T ("descargar"));
			Actions.Append (Line);

			// los textos: editarlos, o solo verlos (webedit=ro, solo lectura,
			// protegidos o en uso)
			unsigned nEditMode = EditModeFor (Rel);
			if (nEditMode != 0)
			{
				Line.Format ("<a href=\"/edit?f=%s\">%s</a>", (const char *) Enc,
					     nEditMode == 2 ? T ("editar") : T ("ver"));
				Actions.Append (Line);
			}
		}
		if (bReadOnly)
		{
			// solo descargar
		}
		else if (Protected (Rel))
		{
			Line.Format ("<span class=\"pr\">%s</span>", T ("protegido"));
			Actions.Append (Line);
		}
		else if (InUse (Rel))
		{
			Line.Format ("<span class=\"pr\">%s</span>", T ("en uso"));
			Actions.Append (Line);
		}
		else
		{
			CString Text, TextJS, TextAttr;

			// sin protección, lo del sistema avisa antes de cada operación
			boolean bSystem = WebIsSystem (Rel);
			CString Warn, WarnJS, WarnAttr, WarnPrefix;
			if (bSystem)
			{
				JSText (T ("Es del sistema: si lo cambias mal, la Pi puede no arrancar. ¿Seguro?"), &WarnJS);
				HTMLEscape (WarnJS, &WarnAttr);
				WarnPrefix.Format ("if(!confirm('%s'))return false;", (const char *) WarnAttr);
			}

			// renombrar: se pide el nombre nuevo
			JSText (T ("Nuevo nombre:"), &TextJS);
			HTMLEscape (TextJS, &TextAttr);
			Line.Format ("<form class=\"i\" action=\"/ren\" onsubmit=\"%svar n=prompt('%s',this.n.value);"
				     "if(!n||n==this.n.value)return false;this.n.value=n\">"
				     "<input type=\"hidden\" name=\"d\" value=\"%s\">"
				     "<input type=\"hidden\" name=\"f\" value=\"%s\">"
				     "<input type=\"hidden\" name=\"n\" value=\"%s\"><button>%s</button></form>",
				     (const char *) WarnPrefix, (const char *) TextAttr, (const char *) DirEsc,
				     (const char *) RelEsc, (const char *) Esc, T ("renombrar"));
			Actions.Append (Line);

			// copiar (los ficheros): se marca y se pega una copia en la de destino
			if (!bDir)
			{
				Line.Format ("<a href=\"/cut?d=%s&f=%s&c=1\">%s</a>", (const char *) DirEnc, (const char *) Enc,
					     T ("copiar"));
				Actions.Append (Line);
			}

			// mover: se marca y se pega en la carpeta de destino
			Line.Format ("<a href=\"/cut?d=%s&f=%s\"%s%s%s>%s</a>", (const char *) DirEnc, (const char *) Enc,
				     bSystem ? " onclick=\"return confirm('" : "", (const char *) WarnAttr,
				     bSystem ? "')\"" : "", T ("mover"));
			Actions.Append (Line);

			// sustituir: se elige el fichero nuevo y se confirma
			if (!bDir)
			{
				Text.Format (T ("¿Sustituir %s por el fichero elegido?"), pEntries[i].Name);
				if (bSystem)
				{
					CString Both;
					Both.Format ("%s %s", T ("Es del sistema: si lo cambias mal, la Pi puede no arrancar. ¿Seguro?"),
						     (const char *) Text);
					Text = Both;
				}
				JSText (Text, &TextJS);
				HTMLEscape (TextJS, &TextAttr);
				CString NameEnc;
				URLEncode (pEntries[i].Name, &NameEnc);
				Line.Format ("<form class=\"i\" method=\"post\" enctype=\"multipart/form-data\" "
					     "action=\"/up?d=%s&r=%s\"><input type=\"file\" name=\"f\" style=\"display:none\" "
					     "onchange=\"if(this.files.length&&confirm('%s'))(window.zxSend||function(f){f.submit()})(this.form);"
					     "else this.value=''\">"
					     "<button type=\"button\" onclick=\"this.form.f.click()\">%s</button></form>",
					     (const char *) DirEnc, (const char *) NameEnc, (const char *) TextAttr,
					     T ("sustituir"));
				Actions.Append (Line);
			}

			// borrar (las carpetas, solo si están vacías)
			Text.Format (T ("¿Borrar %s?"), pEntries[i].Name);
			if (bSystem)
			{
				CString Both;
				Both.Format ("%s %s", T ("Es del sistema: si lo cambias mal, la Pi puede no arrancar. ¿Seguro?"),
					     (const char *) Text);
				Text = Both;
			}
			JSText (Text, &TextJS);
			HTMLEscape (TextJS, &TextAttr);
			Line.Format ("<a href=\"/del?d=%s&f=%s\" onclick=\"return confirm('%s')\">%s</a>",
				     (const char *) DirEnc, (const char *) Enc, (const char *) TextAttr, T ("borrar"));
			Actions.Append (Line);
		}

		// el menú de acciones: en el móvil se despliega con el ⋮; en pantallas
		// anchas, el CSS las pone en la fila
		CString Menu;
		if (Actions.GetLength () > 0)
		{
			Menu.Format ("<input type=\"checkbox\" class=\"t\" id=\"m%u\">"
				     "<label class=\"m\" for=\"m%u\" aria-label=\"%s\">&#8942;</label>"
				     "<div class=\"acts\">%s</div>", i, i, T ("Acciones"), (const char *) Actions);
		}
		CString Size;
		if (!bDir)
		{
			Size.Format ("%u KB", (pEntries[i].nSize + 1023) / 1024);
		}
		Line.Format ("<tr><td class=\"n\">%s</td><td class=\"s\">%s</td><td class=\"a\">%s</td></tr>",
			     (const char *) Name, (const char *) Size, (const char *) Menu);
		Html.Append (Line);
	}
	Html.Append ("</table><script>"
		     "document.addEventListener('change',function(e){var t=e.target;"
		     "if(t.className=='t'&&t.checked)document.querySelectorAll('.t').forEach(function(c){"
		     "if(c!=t)c.checked=false})});"
		     "document.addEventListener('click',function(e){if(!e.target.closest('td.a'))"
		     "document.querySelectorAll('.t').forEach(function(c){c.checked=false})});"
		     "</script>");
	if (!bReadOnly)
	{
		Html.Append (UploadScript);
	}

	HTMLEscape (pDir, &Esc);
	if (!bReadOnly)
	{
		Line.Format ("<form action=\"/mkdir\"><input type=\"hidden\" name=\"d\" value=\"%s\">"
			     "%s <input name=\"n\"> <input type=\"submit\" value=\"%s\"></form>",
			     (const char *) Esc, T ("Nueva carpeta:"), T ("Crear"));
		Html.Append (Line);
	}
	const char *pNote = *WebPassword () == '\0' ? T ("Sin contraseña: úsala solo en tu red local.")
						     : T ("Con contraseña, pero sin cifrar: úsala en tu red local.");
	Line.Format ("<p class=\"st\">%s%s</p></body></html>", pNote,
		     bReadOnly ? T (" Modo solo lectura.") : "");
	Html.Append (Line);
	AddToken (&Html);

	delete [] pEntries;

	unsigned nLen = Html.GetLength ();
	if (nLen > *pLength)
	{
		return HTTPInternalServerError;
	}
	memcpy (pBuffer, (const char *) Html, nLen);
	*pLength = nLen;

	return HTTPOK;
}

//------------------------------------------------------------------------------
// Búsqueda y descarga de programas (ZXDB / Spectrum Computing, por HTTPS)

#define DOWNLOAD_WORK_SIZE	(16 * 1024 * 1024)	// lo que llega (el ZIP comprimido o el fichero)
#define DOWNLOAD_MAX_FILE	(16 * 1024 * 1024)	// lo que se guarda (descomprimido); los dos
							// búferes, solo mientras se descarga

// Certificados raíz: SD:/certs/cacert.pem (se cargan la primera vez)
static void EnsureCertificates (void)
{
	static boolean bDone = FALSE;
	if (bDone)
	{
		return;
	}
	bDone = TRUE;

	if (!WebTLSVerify ())
	{
		HTTPSSetRootCerts (0, 0);
		CLogger::Get ()->Write ("web", LogWarning, "HTTPS sin comprobar certificados (tlsverify=0)");
		return;
	}

	FIL File;
	if (f_open (&File, "SD:/certs/cacert.pem", FA_READ | FA_OPEN_EXISTING) != FR_OK)
	{
		CLogger::Get ()->Write ("web", LogWarning, "Falta SD:/certs/cacert.pem: no se comprueban certificados");
		return;
	}
	unsigned nSize = f_size (&File), nRead = 0;
	char *pPEM = new char[nSize + 1];
	if (pPEM != 0 && f_read (&File, pPEM, nSize, &nRead) == FR_OK && nRead == nSize)
	{
		pPEM[nSize] = '\0';
		HTTPSSetRootCerts (pPEM, nSize + 1);
	}
	f_close (&File);
	delete [] pPEM;		// Mbed TLS se queda con su propia copia
}

// Las conexiones HTTPS se hacen en una tarea propia con 128 KB de pila: Mbed
// TLS necesita más de los 32 KB de una tarea normal de Circle. La tarea del
// servidor web espera (cediendo el control) a que termine.
struct TNetJob
{
	boolean bPokes;			// el .pok de un juego (ZXDBFetchPok)
	boolean bSearch;
	boolean bRequestLoad;		// descarga: pedir la carga (la web) o solo devolver SDPath (el menú)
	char Arg[256];
	char SDPath[192];		// descarga: dónde se ha guardado
	TZXInfoResult Results[ZXINFO_MAX_RESULTS];
	int nCount;
	char Error[96];
	char Message[160];
	char Hash[132];			// pokes: la huella del juego ("" = se sabe su ficha)
	char EntryID[12];		// pokes: su ficha de ZXDB ("" = buscarla por la huella)
	int nPokResult;			// pokes: 1 guardado, 0 no lo hay, -1 error
	volatile boolean bDone;
};

static void DoSearch (TNetJob *pJob);
static void DoDownload (TNetJob *pJob);
static void DoPokes (TNetJob *pJob);

class CNetJobTask : public CTask
{
public:
	CNetJobTask (TNetJob *pJob) : CTask (0x20000), m_pJob (pJob) {}
	void Run (void)
	{
		EnsureCertificates ();
		if (m_pJob->bPokes)
		{
			DoPokes (m_pJob);
		}
		else if (m_pJob->bSearch)
		{
			DoSearch (m_pJob);
		}
		else
		{
			DoDownload (m_pJob);
		}
		m_pJob->bDone = TRUE;		// la tarea se borra sola al volver
	}
private:
	TNetJob *m_pJob;
};

static void RunJob (TNetJob *pJob)
{
	pJob->bDone = FALSE;
	new CNetJobTask (pJob);
	while (!pJob->bDone)
	{
		CScheduler::Get ()->MsSleep (20);
	}
}

// Clientes HTTPS de las tareas de red: cada reintento (fallo pasajero, ver
// CHTTPSClient) se ve en pantalla y queda en el registro con su causa
static void OnHTTPRetry (void *pParam, unsigned nAttempt)
{
	CHTTPSClient *pClient = static_cast<CHTTPSClient *> (pParam);
	CLogger::Get ()->Write ("web", LogNotice, "HTTP: retry %u/%u (status %d, %s)", nAttempt, HTTP_ATTEMPTS,
				pClient->GetLastStatus (), pClient->GetError ());
	CString Text;
	Text.Format (T ("Red: reintentando (%u de %u)..."), nAttempt, HTTP_ATTEMPTS);
	WebBusy (Text);
}

// Un fallo definitivo, al registro (lo que ve el usuario es el mensaje)
static void LogHTTPFailure (const char *pWhat, CHTTPSClient *pClient)
{
	CLogger::Get ()->Write ("web", LogWarning, "%s failed after %u attempt(s): status %d, %s", pWhat,
				pClient->GetAttempts (), pClient->GetLastStatus (), pClient->GetError ());
}

static void DoSearch (TNetJob *pJob)
{
	WebBusy (T ("Red: buscando en ZXDB..."));
	u8 *pWork = new u8[DOWNLOAD_WORK_SIZE];
	CCircleTransport Transport;
	CHTTPSClient Client (&Transport);
	Client.SetRetry (OnHTTPRetry, &Client);
	const char *pError = N_("No hay memoria");
	pJob->nCount = pWork != 0
		       ? ZXInfoSearch (&Client, pJob->Arg, pJob->Results, ZXINFO_MAX_RESULTS, pWork,
				       DOWNLOAD_WORK_SIZE, &pError)
		       : -1;
	if (pWork != 0 && pJob->nCount < 0)
	{
		LogHTTPFailure ("ZXDB search", &Client);
	}
	strncpy (pJob->Error, T (pError), sizeof pJob->Error - 1);
	pJob->Error[sizeof pJob->Error - 1] = '\0';
	delete [] pWork;
}

THTTPStatus CZXWebServer::SendSearch (const char *pQuery, u8 *pBuffer, unsigned *pLength)
{

	CString Html, Line, Esc, Enc;
	Html.Format ("<!DOCTYPE html><html lang=\"%s\"><head><meta charset=\"utf-8\">"
	       "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">"
	       "<title>ZXMetalCircle - %s</title><style>", CI18n::Get ()->GetLanguage (), T ("Buscar"));
	Html.Append (
	       "body{font-family:sans-serif;background:#10123a;color:#e8e8e8;margin:0;padding:12px}"
	       "h1{color:#eeeb46;font-size:1.3em}a{color:#7fd6ff}.st{color:#8a8ca0;font-size:.9em}"
	       "table{border-collapse:collapse;width:100%}td{padding:4px 6px;border-bottom:1px solid #2a2c5a}"
	       "form{margin:10px 0;padding:8px;background:#1c1f55}"
	       "</style></head><body>");
	Line.Format ("<h1>%s</h1><p><a href=\"/\">%s</a></p>", T ("Buscar programas"), T ("Volver a la SD"));
	Html.Append (Line);

	HTMLEscape (pQuery, &Esc);
	Line.Format ("<form action=\"/buscar\"><input name=\"q\" value=\"%s\"> "
		     "<input type=\"submit\" value=\"%s\"></form>", (const char *) Esc, T ("Buscar"));
	Html.Append (Line);

	TNetJob *pJob = pQuery[0] != '\0' ? new TNetJob : 0;
	if (pJob != 0)
	{
		pJob->bPokes = FALSE;
		pJob->bSearch = TRUE;
		strncpy (pJob->Arg, pQuery, sizeof pJob->Arg - 1);
		pJob->Arg[sizeof pJob->Arg - 1] = '\0';
		RunJob (pJob);
		int nCount = pJob->nCount;
		const char *pError = pJob->Error;
		const TZXInfoResult *pResults = pJob->Results;

		if (nCount < 0)
		{
			HTMLEscape (pError, &Esc);
			Line.Format (T ("<p>No se pudo buscar: %s</p>"), (const char *) Esc);
			Html.Append (Line);
		}
		else if (nCount == 0)
		{
			Html.Append (T ("<p>No se ha encontrado nada.</p>"));
		}
		else
		{
			Html.Append ("<table>");
			for (int i = 0; i < nCount; i++)
			{
				const TZXInfoResult &R = pResults[i];
				CString Title, Pub, Action;
				HTMLEscape (R.Title, &Title);
				HTMLEscape (R.Publisher, &Pub);
				if (R.Path[0] != '\0' && WebMode () != 2)
				{
					URLEncode (R.Path, &Enc);
					Action.Format ("<a href=\"/bajar?p=%s\">%s (%s)</a>",
						       (const char *) Enc, T ("descargar y cargar"), R.Format);
				}
				else
				{
					Action.Format ("<span class=\"st\">%s</span>", T ("sin fichero"));
				}
				Line.Format ("<tr><td><a href=\"https://spectrumcomputing.co.uk/entry/%s\" target=\"_blank\">%s</a>"
					     "<br><span class=\"st\">%u %s - %s</span></td><td>%s</td></tr>",
					     R.ID, (const char *) Title, R.nYear, (const char *) Pub, R.Machine,
					     (const char *) Action);
				Html.Append (Line);
			}
			Html.Append ("</table>");
		}

		delete pJob;
	}

	Line.Format ("<p class=\"st\">%s</p></body></html>", T ("Datos de ZXDB a través de ZXInfo; ficheros de Spectrum Computing."));
	Html.Append (Line);

	AddToken (&Html);
	unsigned nLen = Html.GetLength ();
	if (nLen > *pLength)
	{
		return HTTPInternalServerError;
	}
	memcpy (pBuffer, (const char *) Html, nLen);
	*pLength = nLen;
	return HTTPOK;
}

CString CZXWebServer::Download (const char *pPath)
{
	CString Message;
	TNetJob *pJob = new TNetJob;
	if (pJob == 0)
	{
		Message = T ("No hay memoria para la descarga");
		return Message;
	}
	pJob->bPokes = FALSE;
	pJob->bSearch = FALSE;
	pJob->bRequestLoad = TRUE;
	strncpy (pJob->Arg, pPath, sizeof pJob->Arg - 1);
	pJob->Arg[sizeof pJob->Arg - 1] = '\0';
	RunJob (pJob);
	Message = pJob->Message;
	delete pJob;
	return Message;
}

// Para el menú de la Pi (navegador de ficheros, F3): las mismas búsqueda y
// descarga que la web, en la misma tarea de red. Esperan a que termine (los
// avisos de «buscando» y «descargando» salen con el aviso de la red)
int ZXDBSearch (const char *pQuery, TZXInfoResult *pResults, unsigned nMaxResults, CString *pError)
{
	TNetJob *pJob = new TNetJob;
	if (pJob == 0)
	{
		*pError = T ("No hay memoria");
		return -1;
	}
	pJob->bPokes = FALSE;
	pJob->bSearch = TRUE;
	strncpy (pJob->Arg, pQuery, sizeof pJob->Arg - 1);
	pJob->Arg[sizeof pJob->Arg - 1] = '\0';
	RunJob (pJob);
	int nCount = pJob->nCount;
	if (nCount > (int) nMaxResults)
	{
		nCount = nMaxResults;
	}
	for (int i = 0; i < nCount; i++)
	{
		pResults[i] = pJob->Results[i];
	}
	*pError = pJob->Error;
	delete pJob;
	return nCount;
}

boolean ZXDBDownload (const char *pPath, CString *pSDPath, CString *pMessage)
{
	TNetJob *pJob = new TNetJob;
	if (pJob == 0)
	{
		*pMessage = T ("No hay memoria para la descarga");
		return FALSE;
	}
	pJob->bPokes = FALSE;
	pJob->bSearch = FALSE;
	pJob->bRequestLoad = FALSE;
	pJob->SDPath[0] = '\0';
	strncpy (pJob->Arg, pPath, sizeof pJob->Arg - 1);
	pJob->Arg[sizeof pJob->Arg - 1] = '\0';
	RunJob (pJob);
	*pMessage = pJob->Message;
	*pSDPath = pJob->SDPath;
	boolean bOK = pJob->SDPath[0] != '\0';
	delete pJob;
	return bOK;
}

// Descarga a SD:/descargas y pide cargarlo en el Spectrum (en la tarea)
static void DoDownload (TNetJob *pJob)
{
	WebBusy (T ("Red: descargando de ZXDB..."));

	const char *pPath = pJob->Arg;
	CString Message;
	u8 *pWork = new u8[DOWNLOAD_WORK_SIZE];
	u8 *pFile = new u8[DOWNLOAD_MAX_FILE];
	if (pWork == 0 || pFile == 0)
	{
		delete [] pWork;
		delete [] pFile;
		Message = T ("No hay memoria para la descarga");
		strncpy (pJob->Message, Message, sizeof pJob->Message - 1);
		pJob->Message[sizeof pJob->Message - 1] = '\0';
		return;
	}

	CCircleTransport Transport;
	CHTTPSClient Client (&Transport);
	Client.SetRetry (OnHTTPRetry, &Client);
	char Name[128];
	const char *pError = "";
	size_t nSize = ZXInfoDownload (&Client, pPath, pFile, DOWNLOAD_MAX_FILE, Name, sizeof Name,
				       pWork, DOWNLOAD_WORK_SIZE, &pError);
	delete [] pWork;

	if (nSize == 0)
	{
		LogHTTPFailure ("ZXDB download", &Client);
		Message.Format (T ("No se pudo descargar: %s"), T (pError));
		delete [] pFile;
		strncpy (pJob->Message, Message, sizeof pJob->Message - 1);
		pJob->Message[sizeof pJob->Message - 1] = '\0';
		return;
	}

	// nombre seguro para FAT
	for (char *p = Name; *p != '\0'; p++)
	{
		if (*p == '/' || *p == '\\' || *p == ':' || *p == '*' || *p == '?' || *p == '"'
		    || *p == '<' || *p == '>' || *p == '|')
		{
			*p = '_';
		}
	}

	f_mkdir ("SD:/descargas");
	CString SDPath;
	SDPath.Format ("SD:/descargas/%s", Name);
	FIL File;
	unsigned nWritten = 0;
	boolean bOK =    f_open (&File, SDPath, FA_WRITE | FA_CREATE_ALWAYS) == FR_OK
		      && f_write (&File, pFile, nSize, &nWritten) == FR_OK && nWritten == nSize;
	f_close (&File);
	delete [] pFile;

	if (!bOK)
	{
		Message.Format (T ("No se pudo guardar %s"), Name);
		strncpy (pJob->Message, Message, sizeof pJob->Message - 1);
		pJob->Message[sizeof pJob->Message - 1] = '\0';
		return;
	}

	strncpy (pJob->SDPath, SDPath, sizeof pJob->SDPath - 1);
	pJob->SDPath[sizeof pJob->SDPath - 1] = '\0';
	if (pJob->bRequestLoad)
	{
		WebRequestLoad (SDPath);
	}
	Message.Format (T ("Descargado y cargando en el Spectrum: %s (%u KB)"), Name, (unsigned) (nSize + 1023) / 1024);
	strncpy (pJob->Message, Message, sizeof pJob->Message - 1);
	pJob->Message[sizeof pJob->Message - 1] = '\0';
}

// Pokes: busca en ZXDB el .pok del juego (por su huella o por su ficha) y lo
// guarda en SD:/pokes/<pSaveName>.pok. Devuelve 1 si lo ha guardado (en
// *pSDPath), 0 si ZXDB no lo tiene y -1 si ha fallado (*pMessage dice por qué)
int ZXDBFetchPok (const char *pHash, const char *pEntryID, const char *pSaveName,
		  CString *pSDPath, CString *pMessage)
{
	TNetJob *pJob = new TNetJob;
	if (pJob == 0)
	{
		*pMessage = T ("No hay memoria");
		return -1;
	}
	pJob->bPokes = TRUE;
	pJob->bSearch = FALSE;
	pJob->bRequestLoad = FALSE;
	pJob->SDPath[0] = '\0';
	pJob->Message[0] = '\0';
	strncpy (pJob->Hash, pHash != 0 ? pHash : "", sizeof pJob->Hash - 1);
	pJob->Hash[sizeof pJob->Hash - 1] = '\0';
	strncpy (pJob->EntryID, pEntryID != 0 ? pEntryID : "", sizeof pJob->EntryID - 1);
	pJob->EntryID[sizeof pJob->EntryID - 1] = '\0';
	strncpy (pJob->Arg, pSaveName != 0 ? pSaveName : "", sizeof pJob->Arg - 1);
	pJob->Arg[sizeof pJob->Arg - 1] = '\0';
	RunJob (pJob);
	*pMessage = pJob->Message;
	*pSDPath = pJob->SDPath;
	int nResult = pJob->nPokResult;
	delete pJob;
	return nResult;
}

static void PokMessage (TNetJob *pJob, const char *pText, int nResult)
{
	strncpy (pJob->Message, pText, sizeof pJob->Message - 1);
	pJob->Message[sizeof pJob->Message - 1] = '\0';
	pJob->nPokResult = nResult;
}

static void DoPokes (TNetJob *pJob)
{
	WebBusy (T ("Red: buscando pokes en ZXDB..."));
	pJob->nPokResult = -1;

	#define POK_WORK_SIZE	(1024 * 1024)		// las fichas tienen muchos datos
	u8 *pWork = new u8[POK_WORK_SIZE];
	if (pWork == 0)
	{
		PokMessage (pJob, T ("No hay memoria"), -1);
		return;
	}

	CCircleTransport Transport;
	CHTTPSClient Client (&Transport);
	Client.SetRetry (OnHTTPRetry, &Client);
	const char *pError = "";
	char Title[64] = "";
	CString Message;

	// 1. la ficha, si no se sabe: por la huella del fichero
	char ID[12];
	strncpy (ID, pJob->EntryID, sizeof ID - 1);
	ID[sizeof ID - 1] = '\0';
	if (ID[0] == '\0')
	{
		int n = ZXInfoFileCheck (&Client, pJob->Hash, ID, sizeof ID, Title, sizeof Title,
					 pWork, POK_WORK_SIZE, &pError);
		if (n <= 0)
		{
			delete [] pWork;
			PokMessage (pJob, n == 0 ? T ("ZXDB no conoce este fichero: busca el juego por su nombre")
						 : T (pError), n);
			return;
		}
	}

	// 2. el .pok de la ficha
	char Path[192];
	char EntryTitle[64];
	int n = ZXInfoPokPath (&Client, ID, Path, sizeof Path, EntryTitle, sizeof EntryTitle,
			       pWork, POK_WORK_SIZE, &pError);
	if (EntryTitle[0] != '\0')
	{
		strcpy (Title, EntryTitle);
	}
	if (n <= 0)
	{
		delete [] pWork;
		if (n == 0)
		{
			Message.Format (T ("ZXDB no tiene pokes de %s"), Title[0] != '\0' ? Title : ID);
			PokMessage (pJob, Message, 0);
		}
		else
		{
			PokMessage (pJob, T (pError), -1);
		}
		return;
	}

	// 3. descargarlo (los .pok de Spectrum Computing van sin comprimir)
	WebBusy (T ("Red: descargando pokes de ZXDB..."));
	#define POK_MAX_SIZE	(64 * 1024)
	u8 *pFile = new u8[POK_MAX_SIZE];
	char Name[128];
	size_t nSize = pFile != 0 ? ZXInfoDownload (&Client, Path, pFile, POK_MAX_SIZE, Name, sizeof Name,
						    pWork, POK_WORK_SIZE, &pError)
				  : 0;
	delete [] pWork;
	if (nSize == 0)
	{
		LogHTTPFailure ("POK download", &Client);
		delete [] pFile;
		Message.Format (T ("No se pudo descargar: %s"), T (pError));
		PokMessage (pJob, Message, -1);
		return;
	}

	// 4. a SD:/pokes, con el nombre del juego (así la próxima vez está)
	char Save[128];
	strncpy (Save, pJob->Arg[0] != '\0' ? pJob->Arg : Name, sizeof Save - 1);
	Save[sizeof Save - 1] = '\0';
	for (char *p = Save; *p != '\0'; p++)
	{
		if (*p == '/' || *p == '\\' || *p == ':' || *p == '*' || *p == '?' || *p == '"'
		    || *p == '<' || *p == '>' || *p == '|')
		{
			*p = '_';
		}
	}
	size_t nSaveLen = strlen (Save);
	if (nSaveLen > 4 && strcasecmp (Save + nSaveLen - 4, ".pok") == 0)
	{
		Save[nSaveLen - 4] = '\0';
	}

	f_mkdir ("SD:/pokes");
	CString SDPath;
	SDPath.Format ("SD:/pokes/%s.pok", Save);
	FIL File;
	unsigned nWritten = 0;
	boolean bOK =    f_open (&File, SDPath, FA_WRITE | FA_CREATE_ALWAYS) == FR_OK
		      && f_write (&File, pFile, nSize, &nWritten) == FR_OK && nWritten == nSize;
	f_close (&File);
	delete [] pFile;
	if (!bOK)
	{
		Message.Format (T ("No se pudo guardar %s"), (const char *) SDPath);
		PokMessage (pJob, Message, -1);
		return;
	}

	strncpy (pJob->SDPath, SDPath, sizeof pJob->SDPath - 1);
	pJob->SDPath[sizeof pJob->SDPath - 1] = '\0';
	Message.Format (T ("Pokes de ZXDB: %s"), Title[0] != '\0' ? Title : Save);
	PokMessage (pJob, Message, 1);
}
