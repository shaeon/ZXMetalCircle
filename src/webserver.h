//
// webserver.h - Servidor web de ZXMetalCircle
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _zx_webserver_h
#define _zx_webserver_h

#include "blockwriter.h"
#include "webdaemon.h"
#include "webfiles.h"
#include <fatfs/ff.h>
#include <circle/string.h>
#include <circle/types.h>

// Enlace con el resto del emulador (los implementa network.cpp)
const char *WebGetStatus (void);		// estado del emulador para la página
void WebRequestLoad (const char *pPath);	// pide cargar un fichero en el Spectrum
boolean WebTLSVerify (void);			// comprobar certificados (tlsverify=1)
unsigned WebMode (void);			// 1 = completo, 2 = solo lectura
const char *WebPassword (void);		// "" = sin contraseña
bool WebProtect (void);			// lo del sistema, protegido (webprotect=1)
unsigned WebEdit (void);			// editar textos: 0 = no, 1 = solo ver, 2 = sí (webedit=)
bool WebConfig (void);				// configuración desde la web (webconfig=)
bool WebLog (void);				// el registro en la web (weblog=)
bool WebDebug (void);				// el depurador en la web (debugweb=)

// El depurador (debugweb=): lo que da el kernel (kerneldebug.cpp). pState: el
// estado en JSON (FALSE: no es un Spectrum); pRead: memoria como la ve la CPU
// (nBank < 0) o de un banco de RAM, la del Z80 (nPlane < 0) o un plano de
// color de Spectrum (0-7); pCommand: "pause", "run", "frame"
struct TWebDebug
{
	boolean (*pState) (CString *pJSON, void *pParam);
	unsigned (*pRead) (unsigned nAddress, int nBank, int nPlane, u8 *pBuffer, unsigned nCount, void *pParam);
	void (*pCommand) (const char *pCommand, void *pParam);
	unsigned (*pHeat) (u8 *pBuffer, unsigned nSize, void *pParam);	// el mapa de memoria
	unsigned (*pScreen) (u8 *pBuffer, unsigned nSize, void *pParam);	// lo que ha dibujado la ULA (CDebugTarget::DebugScreen)
	unsigned (*pLabels) (u8 *pBuffer, unsigned nSize, void *pParam);	// los nombres del programa (CDebugTarget::DebugLabels)
	void *pParam;
};
void WebSetDebug (const TWebDebug *pDebug);

// Configuración desde la web: la página enseña la del emulador (la registra
// el kernel con WebSetSettings) y los cambios los hace el bucle del emulador,
// no la página (WebConfigTake / WebConfigDone, en cada vuelta): así se
// aplican como desde el menú, entre cuadro y cuadro. pChanges: líneas
// "clave=valor"; "" = solo volver a leer cmdline.txt (si no hay cambios
// pendientes en la Pi), antes de enseñarla
class CSettings;
void WebSetSettings (CSettings *pSettings);
boolean WebConfigTake (CString *pChanges);
void WebConfigDone (const char *pResult);
void WebBusy (const char *pText);		// aviso en pantalla: red en uso (operación larga)

// Lo registra el kernel: si el emulador usa esa ruta (un disco, un microdrive,
// el disco duro, la cinta en la que se graba) o algo dentro de ella
typedef bool (*TWebInUse) (const char *pPath, void *pParam);
void WebSetInUseCheck (TWebInUse pFunc, void *pParam);

// Servidor web: navegador de la SD con subida, descarga, borrado y carga
// (sobre CWebDaemon, nuestro: los ficheros van a trozos, sin límite de tamaño)
class CZXWebServer : public CWebDaemon
{
public:
	void SendProgress (const char *pName, u64 nSent, u64 nTotal);
	CZXWebServer (CNetSubSystem *pNetSubSystem, CZXWebServer *pListener = 0, unsigned nWorker = 0);

	THTTPStatus GetContent (const char *pPath, const char *pParams, const char *pFormData,
				u8 *pBuffer, unsigned *pLength, const char **ppContentType) override;

	void WriteAccessLog (const CIPAddress &rRemoteIP, THTTPRequestMethod RequestMethod,
			     const char *pRequestURI, THTTPStatus Status, unsigned nContentLength) override;

protected:
	CWebDaemon *CreateWorker (unsigned nWorker) override;
	void RequestStart (void) override;
	boolean UploadBegin (const char *pPath, const char *pParams, const char *pFormData,
			     const char *pFileName) override;
	boolean UploadData (const u8 *pData, unsigned nLength) override;
	void UploadEnd (boolean bComplete) override;
	boolean IsTextUpload (const char *pPath, const char *pName) override;

private:
	THTTPStatus SendFile (const char *pSDPath);
	THTTPStatus SendDirectory (const char *pDir, const char *pMessage,
				   u8 *pBuffer, unsigned *pLength);
	CString UploadResult (void);
	CString Rename (const char *pParams);
	CString Move (const char *pParams);
	CString Copy (const char *pParams);
	THTTPStatus SendSearch (const char *pQuery, u8 *pBuffer, unsigned *pLength);
	THTTPStatus SendZip (const char *pDir, const char *pZip, u8 *pBuffer, unsigned *pLength);
	CString Download (const char *pPath);
	THTTPStatus SendLogin (const char *pMessage, u8 *pBuffer, unsigned *pLength);
	boolean SessionOK (const char *pParams, const char *pFormData);
	// el editor de textos (/edit para verlo, /edsave para guardarlo)
	THTTPStatus SendEditor (const char *pRel, const char *pMessage, u8 *pBuffer, unsigned *pLength);
	boolean EditBegin (const char *pParams, const char *pFormData);
	void EditEnd (boolean bComplete);
	CString EditResult (void);
	// la configuración (/config)
	THTTPStatus SendPi (const char *pFormData, u8 *pBuffer, unsigned *pLength);
	THTTPStatus SendConfig (unsigned nPage, const char *pMessage, u8 *pBuffer, unsigned *pLength);
	// el registro (/log y /logdata)
	THTTPStatus SendLog (u8 *pBuffer, unsigned *pLength);
	THTTPStatus SendLogData (const char *pParams, u8 *pBuffer, unsigned *pLength, const char **ppContentType);
	// el depurador (/debug, /dbgdata, /dbgcmd, /dbglabels.js)
	THTTPStatus SendDebug (u8 *pBuffer, unsigned *pLength);
	THTTPStatus SendDebugData (const char *pParams, u8 *pBuffer, unsigned *pLength, const char **ppContentType);
	THTTPStatus SendDebugLabels (u8 *pBuffer, unsigned *pLength, const char **ppContentType);
	CString SaveConfig (unsigned nPage, const char *pFormData);
	void AddToken (CString *pHtml);		// la clave de sesión en enlaces y formularios
	CNetSubSystem *m_pNet;
	char m_Token[24];			// clave de esta petición ("" = sin contraseña)

	// la subida en curso (un fichero cada vez) y cómo va la petición
	FIL m_UploadFile;
	CBlockWriter m_UploadWriter;		// a la SD, en bloques de 64 KB
	boolean FlushUpload (void);
	boolean m_bUploadOpen;
	CString m_UploadTemp, m_UploadPath, m_UploadName;
	boolean m_bUploadExists;
	unsigned m_nUploadSaved;
	unsigned m_nUploadParts;		// partes con fichero (para «sustituir»: solo la primera)
	CString m_UploadError;			// lo que para toda la subida ("" = nada)
	unsigned m_nUploadFailed;		// los que no se han podido guardar, y cuáles
	CString m_UploadFailed;			// (una línea cada uno, los primeros)
	CString m_UploadLastDir;		// la última carpeta comprobada (al subir carpetas)
	unsigned m_nUploadShownMB;		// el aviso en pantalla: lo que lleva
	void UploadFail (const char *pMessage);
	boolean MakeUploadDir (const char *pDir, const char *pSub, CString *pError);
	boolean m_bSpeedUp;			// la prueba de velocidad (/speedup): se cuenta y se tira

	// lo que llega del editor (todo en memoria: los textos son pequeños)
	char *m_pEdit;
	unsigned m_nEdit;
	boolean m_bEditing;			// llegando
	boolean m_bEditSaved;			// guardado bien
	CString m_EditRel;			// el fichero (relativo a la SD)
	CString m_EditCheck;			// el aviso de la comprobación de cmdline.txt
	TWebTextFormat m_EditFormat;		// cómo estaba escrito (así se guarda)
};

// ZXDB desde el menú de la Pi (ver webserver.cpp): esperan a que termine
#include "download/zxinfo.h"
int ZXDBSearch (const char *pQuery, TZXInfoResult *pResults, unsigned nMaxResults, CString *pError);
boolean ZXDBDownload (const char *pPath, CString *pSDPath, CString *pMessage);
// El .pok de un juego, por su huella (SHA-512 en hexadecimal) o su ficha, a
// SD:/pokes/<pSaveName>.pok: 1 guardado, 0 ZXDB no lo tiene, -1 error
int ZXDBFetchPok (const char *pHash, const char *pEntryID, const char *pSaveName,
		  CString *pSDPath, CString *pMessage);

#endif
