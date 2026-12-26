//
// webfiles.cpp
//
// ZXMetalCircle, Shaeon (Carlos Palmero). GPLv3.
//
#include "webfiles.h"
#include <string.h>
#include <strings.h>

// Carpetas de la raíz cuyo contenido también es del sistema
static const char *s_SystemTrees[] = {"overlays", "firmware", "certs", "locales", "update"};

// Carpetas de la raíz que usa el emulador: ellas no se tocan, su contenido sí
static const char *s_SystemFolders[] = {"roms", "hdd", "esxdos_i", "cpm", "docs", "utils", "joysticks",
					"saves", "snaps", "descargas", "tmp"};

// Ficheros de la raíz por nombre exacto
static const char *s_RootFiles[] = {"config.txt", "cmdline.txt", "excluir.txt", "tnfs.txt",
				    "bootcode.bin", "LICENSE", "README.md", "README_es.md", "CHANGELOG.md"};

static bool HasExt (const char *pName, const char *pExt)
{
	unsigned nLen = strlen (pName), nExt = strlen (pExt);
	return nLen > nExt && strcasecmp (pName + nLen - nExt, pExt) == 0;
}

static bool StartsWith (const char *pName, const char *pPrefix)
{
	return strncasecmp (pName, pPrefix, strlen (pPrefix)) == 0;
}

void WebNormalizePath (const char *pIn, char *pOut, unsigned nSize)
{
	if (strncasecmp (pIn, "SD:", 3) == 0)
	{
		pIn += 3;
	}
	while (*pIn == '/' || *pIn == '\\')
	{
		pIn++;
	}
	unsigned n = 0;
	for (; *pIn != '\0' && n + 1 < nSize; pIn++)
	{
		pOut[n++] = *pIn == '\\' ? '/' : *pIn;
	}
	while (n > 0 && pOut[n - 1] == '/')
	{
		n--;
	}
	pOut[n] = '\0';
}

bool WebValidName (const char *pName)
{
	if (pName == 0 || *pName == '\0' || strlen (pName) > 200)
	{
		return false;
	}
	if (strcmp (pName, ".") == 0 || strcmp (pName, "..") == 0)
	{
		return false;
	}
	for (const char *p = pName; *p != '\0'; p++)
	{
		if ((unsigned char) *p < 32 || strchr ("/\\:*?\"<>|", *p) != 0)
		{
			return false;
		}
	}
	// FAT no admite un nombre que acabe en punto o espacio, ni que empiece por espacio
	unsigned nLen = strlen (pName);
	return pName[0] != ' ' && pName[nLen - 1] != '.' && pName[nLen - 1] != ' ';
}

bool WebPathIsUnder (const char *pPath, const char *pDir)
{
	char Path[512], Dir[512];
	WebNormalizePath (pPath, Path, sizeof Path);
	WebNormalizePath (pDir, Dir, sizeof Dir);
	if (Dir[0] == '\0')
	{
		return true;			// todo está dentro de la raíz
	}
	unsigned n = strlen (Dir);
	return strncasecmp (Path, Dir, n) == 0 && (Path[n] == '\0' || Path[n] == '/');
}

bool WebIsSystemFolder (const char *pDir)
{
	char Dir[512];
	WebNormalizePath (pDir, Dir, sizeof Dir);
	for (unsigned i = 0; i < sizeof s_SystemTrees / sizeof s_SystemTrees[0]; i++)
	{
		if (WebPathIsUnder (Dir, s_SystemTrees[i]))
		{
			return true;
		}
	}
	return false;
}

bool WebIsSystem (const char *pPath)
{
	char Path[512];
	WebNormalizePath (pPath, Path, sizeof Path);
	if (Path[0] == '\0')
	{
		return true;			// la raíz misma
	}

	// dentro de una carpeta del sistema con contenido protegido
	if (WebIsSystemFolder (Path))
	{
		return true;
	}

	const char *pSlash = strchr (Path, '/');
	if (pSlash != 0)
	{
		return false;			// fuera de la raíz y de esas carpetas: libre
	}

	// en la raíz: las carpetas que usa el emulador...
	for (unsigned i = 0; i < sizeof s_SystemFolders / sizeof s_SystemFolders[0]; i++)
	{
		if (strcasecmp (Path, s_SystemFolders[i]) == 0)
		{
			return true;
		}
	}
	// ...y los ficheros del arranque
	for (unsigned i = 0; i < sizeof s_RootFiles / sizeof s_RootFiles[0]; i++)
	{
		if (strcasecmp (Path, s_RootFiles[i]) == 0)
		{
			return true;
		}
	}
	return    (StartsWith (Path, "kernel") && HasExt (Path, ".img"))
	       || HasExt (Path, ".dtb") || HasExt (Path, ".elf") || HasExt (Path, ".dat")
	       || HasExt (Path, ".bin") || HasExt (Path, ".hlp")
	       || StartsWith (Path, "LICENCE") || StartsWith (Path, "wpa_supplicant.conf");
}

// El editor de textos

bool WebIsTextName (const char *pName)
{
	static const char *Exts[] = {".txt", ".cfg", ".ini", ".conf", ".pok", ".md", ".log", ".csv",
				     ".json", ".xml", ".nfo", ".diz", ".asm", ".htm", ".html", ".sh"};
	for (unsigned i = 0; i < sizeof Exts / sizeof Exts[0]; i++)
	{
		if (HasExt (pName, Exts[i]))
		{
			return true;
		}
	}
	return false;
}

bool WebTextIsBinary (const unsigned char *pData, unsigned nLength)
{
	return memchr (pData, 0, nLength) != 0;
}

// Bytes de la secuencia UTF-8 que empieza en p (0: no es una válida)
static unsigned UTF8Sequence (const unsigned char *p, unsigned nLeft)
{
	unsigned n = p[0] < 0x80 ? 1 : (p[0] & 0xE0) == 0xC0 ? 2 : (p[0] & 0xF0) == 0xE0 ? 3
		   : (p[0] & 0xF8) == 0xF0 ? 4 : 0;
	if (n == 0 || n > nLeft || (n == 2 && p[0] < 0xC2))
	{
		return 0;
	}
	for (unsigned i = 1; i < n; i++)
	{
		if ((p[i] & 0xC0) != 0x80)
		{
			return 0;
		}
	}
	return n;
}

void WebTextDetect (const unsigned char *pData, unsigned nLength, TWebTextFormat *pFormat)
{
	pFormat->bLatin1 = false;
	for (unsigned i = 0; i < nLength; )
	{
		unsigned n = UTF8Sequence (pData + i, nLength - i);
		if (n == 0)
		{
			pFormat->bLatin1 = true;
			break;
		}
		i += n;
	}
	// CRLF si la primera línea acaba así
	const unsigned char *pLF = (const unsigned char *) memchr (pData, '\n', nLength);
	pFormat->bCRLF = pLF != 0 && pLF > pData && pLF[-1] == '\r';
	pFormat->bFinalNewline = nLength > 0 && pData[nLength - 1] == '\n';
}

unsigned WebTextToEditor (const unsigned char *pData, unsigned nLength, const TWebTextFormat &rFormat,
			  char *pOut, unsigned nOutSize)
{
	unsigned nOut = 0;
	for (unsigned i = 0; i < nLength && nOut + 3 <= nOutSize; i++)
	{
		unsigned char c = pData[i];
		if (c == '\r' && i + 1 < nLength && pData[i + 1] == '\n')
		{
			continue;			// (el '\n' va solo)
		}
		if (rFormat.bLatin1 && c >= 0x80)
		{
			pOut[nOut++] = (char) (0xC0 | (c >> 6));
			pOut[nOut++] = (char) (0x80 | (c & 0x3F));
		}
		else
		{
			pOut[nOut++] = (char) c;
		}
	}
	if (nOutSize > 0)
	{
		pOut[nOut < nOutSize ? nOut : nOutSize - 1] = '\0';
	}
	return nOut;
}

unsigned WebTextFromEditor (const char *pText, unsigned nLength, const TWebTextFormat &rFormat,
			    bool bOneLine, unsigned char *pOut, unsigned nOutSize)
{
	const unsigned char *p = (const unsigned char *) pText;
	unsigned nOut = 0;
	auto Put = [&] (unsigned char c) { if (nOut < nOutSize) pOut[nOut++] = c; };
	for (unsigned i = 0; i < nLength; )
	{
		unsigned char c = p[i];
		if (c == '\r')
		{
			// "\r\n" o "\r" solo: un salto de línea
			i += i + 1 < nLength && p[i + 1] == '\n' ? 2 : 1;
			c = '\n';
		}
		else
		{
			i++;
		}
		if (c == '\n')
		{
			if (bOneLine)
			{
				Put (' ');
			}
			else
			{
				if (rFormat.bCRLF)
				{
					Put ('\r');
				}
				Put ('\n');
			}
			continue;
		}
		if (rFormat.bLatin1 && c >= 0x80)
		{
			unsigned n = UTF8Sequence (p + i - 1, nLength - (i - 1));
			unsigned nCode = 0;
			if (n == 2)
			{
				nCode = ((c & 0x1F) << 6) | (p[i] & 0x3F);
			}
			Put (n == 2 && nCode <= 0xFF ? (unsigned char) nCode : '?');
			i += n > 1 ? n - 1 : 0;
			continue;
		}
		Put (c);
	}
	if (bOneLine)
	{
		while (nOut > 0 && pOut[nOut - 1] == ' ')
		{
			nOut--;
		}
		if (rFormat.bFinalNewline)
		{
			if (rFormat.bCRLF)
			{
				Put ('\r');
			}
			Put ('\n');
		}
	}
	return nOut;
}

TWebUploadPath WebUploadPath (const char *pFileName, bool bTree, char *pSub, unsigned nSubSize,
			      char *pName, unsigned nNameSize)
{
	pSub[0] = '\0';
	pName[0] = '\0';
	const char *pBase = pFileName;
	for (const char *p = pFileName; *p != '\0'; p++)
	{
		if (*p == '/' || (!bTree && (*p == '\\' || *p == ':')))
		{
			pBase = p + 1;
		}
	}
	if (bTree && pBase != pFileName)
	{
		// cada carpeta del camino tiene que valer como nombre
		unsigned nLen = 0;
		const char *p = pFileName;
		while (p < pBase)
		{
			char Part[256];
			unsigned n = 0;
			while (*p != '/')
			{
				if (n >= sizeof Part - 1)
				{
					return WebUploadTooLong;
				}
				Part[n++] = *p++;
			}
			Part[n] = '\0';
			p++;
			if (n == 0)
			{
				continue;		// (barra al principio, o dos seguidas)
			}
			if (!WebValidName (Part))
			{
				return WebUploadBadName;
			}
			if (nLen + n + 2 > nSubSize)
			{
				return WebUploadTooLong;
			}
			if (nLen > 0)
			{
				pSub[nLen++] = '/';
			}
			memcpy (pSub + nLen, Part, n + 1);
			nLen += n;
		}
	}
	if (strlen (pBase) >= nNameSize)
	{
		return WebUploadTooLong;
	}
	strcpy (pName, pBase);
	return WebValidName (pName) ? WebUploadOK : WebUploadBadName;
}
