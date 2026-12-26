//
// webfiles.h
//
// Reglas de las operaciones con ficheros de la página web: nombres válidos,
// qué es del sistema (no se toca desde la web) y rutas dentro de otras.
// Sin dependencias de Circle (se prueba en el PC: test/host/webfiles_test.cpp).
//
// ZXMetalCircle, Shaeon (Carlos Palmero). GPLv3.
//
#ifndef _webfiles_h
#define _webfiles_h

// Las rutas son relativas a la raíz de la SD, con '/' y sin '/' al principio
// ("juegos/manic.tap"); "SD:/..." y "/..." también valen (se quitan).

// Un nombre de fichero o carpeta (sin ruta) que se puede usar
bool WebValidName (const char *pName);
// El nombre con que llega un fichero subido, separado en su carpeta (pSub, sin
// barras a los lados; "" si no hay) y su nombre. Sin bTree (ficheros sueltos),
// solo cuenta lo de detrás de la última barra: hay navegadores que mandan la
// ruta del PC. Con bTree (una carpeta), la ruta es relativa y se conserva.
// WebUploadBadName: una parte no vale en FAT (o es «..»); WebUploadTooLong: no cabe
enum TWebUploadPath
{
	WebUploadOK,
	WebUploadBadName,
	WebUploadTooLong
};
TWebUploadPath WebUploadPath (const char *pFileName, bool bTree, char *pSub, unsigned nSubSize,
			      char *pName, unsigned nNameSize);

// Del sistema: no se puede renombrar, mover, borrar ni sustituir. Los ficheros
// del arranque de la raíz, las carpetas que usa el emulador y, en algunas de
// ellas (overlays, firmware, certs, locales, update), todo lo que tienen dentro
bool WebIsSystem (const char *pPath);

// Una carpeta en la que no se puede poner nada (subir, mover o renombrar dentro)
bool WebIsSystemFolder (const char *pDir);

// pPath es pDir o está dentro de ella (sin distinguir mayúsculas)
bool WebPathIsUnder (const char *pPath, const char *pDir);

// Quita "SD:", "/" del principio y "/" del final; pOut debe tener nSize bytes
void WebNormalizePath (const char *pIn, char *pOut, unsigned nSize);

// El editor de textos de la web

// Un fichero que se puede abrir en el editor, por su extensión (.txt, .pok...)
bool WebIsTextName (const char *pName);

// Cómo está escrito un fichero: lo que el editor mantiene al guardarlo
struct TWebTextFormat
{
	bool bLatin1;		// no es UTF-8 válido: Latin-1 (los .pok antiguos)
	bool bCRLF;		// finales de línea de Windows
	bool bFinalNewline;	// acaba en un salto de línea
};

// Con un byte 0, no es texto (no se abre en el editor)
bool WebTextIsBinary (const unsigned char *pData, unsigned nLength);
void WebTextDetect (const unsigned char *pData, unsigned nLength, TWebTextFormat *pFormat);

// El fichero, para el editor: en UTF-8 y con '\n' (sin '\r'). pOut necesita
// 2 * nLength + 1 bytes. Devuelve los bytes escritos (sin el 0 del final)
unsigned WebTextToEditor (const unsigned char *pData, unsigned nLength, const TWebTextFormat &rFormat,
			  char *pOut, unsigned nOutSize);

// Lo del editor (UTF-8; el navegador manda "\r\n"), para escribirlo como
// estaba el original: con sus finales de línea y en Latin-1 si lo era (lo que
// no cabe en Latin-1, '?'). bOneLine (cmdline.txt): todo en una línea, los
// saltos pasan a espacios (sin espacios al final) y el salto del final como
// en el original. pOut necesita 2 * nLength + 2 bytes. Devuelve los bytes
unsigned WebTextFromEditor (const char *pText, unsigned nLength, const TWebTextFormat &rFormat,
			    bool bOneLine, unsigned char *pOut, unsigned nOutSize);

#endif
