// Reglas de las operaciones con ficheros de la web (src/webfiles.cpp)
#include "webfiles.h"
#include <stdio.h>
#include <string.h>

static int fails = 0;
static void chk (const char *pWhat, bool bOK)
{
	printf ("%s  %s\n", bOK ? "ok   " : "FALLO", pWhat);
	if (!bOK) fails++;
}

int main (void)
{
	// nombres
	chk ("nombre normal", WebValidName ("Manic Miner.tap"));
	chk ("con acentos y paréntesis", WebValidName ("Cañón (1985).tzx"));
	chk ("vacío no", !WebValidName (""));
	chk ("con / no", !WebValidName ("a/b.tap"));
	chk ("con \\ no", !WebValidName ("a\\b.tap"));
	chk ("con : no", !WebValidName ("C:juego.tap"));
	chk (".. no", !WebValidName (".."));
	chk ("acabado en punto no", !WebValidName ("juego."));
	chk ("acabado en espacio no", !WebValidName ("juego "));
	chk ("con * ? < > | \" no", !WebValidName ("a*b") && !WebValidName ("a?b") && !WebValidName ("a<b")
	     && !WebValidName ("a>b") && !WebValidName ("a|b") && !WebValidName ("a\"b"));

	// del sistema: ficheros del arranque
	chk ("kernel8.img", WebIsSystem ("kernel8.img"));
	chk ("SD:/kernel_2712.img", WebIsSystem ("SD:/kernel_2712.img"));
	chk ("config.txt y cmdline.txt", WebIsSystem ("config.txt") && WebIsSystem ("/cmdline.txt"));
	chk ("un .dtb, start4.elf, fixup.dat, bootcode.bin", WebIsSystem ("bcm2711-rpi-4-b.dtb")
	     && WebIsSystem ("start4.elf") && WebIsSystem ("fixup.dat") && WebIsSystem ("bootcode.bin"));
	chk ("cmdline.hlp, LICENCE.broadcom, wpa_supplicant.conf", WebIsSystem ("cmdline.hlp")
	     && WebIsSystem ("LICENCE.broadcom") && WebIsSystem ("wpa_supplicant.conf"));
	chk ("un .img de disco duro en la raíz es libre", !WebIsSystem ("juegos.img"));
	chk ("un juego en la raíz es libre", !WebIsSystem ("manic.tap"));
	chk ("un kernel8.img dentro de una carpeta es libre", !WebIsSystem ("copias/kernel8.img"));

	// carpetas
	chk ("la raíz", WebIsSystem (""));
	chk ("roms (la carpeta)", WebIsSystem ("roms") && WebIsSystem ("SD:/roms/"));
	chk ("una ROM propia dentro de roms es libre", !WebIsSystem ("roms/ZX128_v2EN.rom"));
	chk ("saves, snaps, descargas, joysticks, tmp", WebIsSystem ("saves") && WebIsSystem ("snaps")
	     && WebIsSystem ("descargas") && WebIsSystem ("joysticks") && WebIsSystem ("tmp"));
	chk ("una partida dentro de saves es libre", !WebIsSystem ("saves/juego.z80"));
	chk ("locales y lo que tiene dentro", WebIsSystem ("locales") && WebIsSystem ("locales/pt.json"));
	chk ("update, certs, overlays, firmware: dentro también", WebIsSystem ("update/x.zip")
	     && WebIsSystem ("certs/cacert.pem") && WebIsSystem ("overlays/a/b.dtbo") && WebIsSystem ("firmware/x"));
	chk ("carpeta del usuario libre", !WebIsSystem ("juegos") && !WebIsSystem ("juegos/arcade"));
	chk ("no se distinguen mayúsculas", WebIsSystem ("ROMS") && WebIsSystem ("Locales/en.json")
	     && WebIsSystem ("KERNEL8.IMG"));

	// carpetas donde no se puede poner nada
	chk ("dentro de locales, update... no", WebIsSystemFolder ("locales") && WebIsSystemFolder ("update")
	     && WebIsSystemFolder ("certs/sub"));
	chk ("en roms, saves o una carpeta propia sí", !WebIsSystemFolder ("roms") && !WebIsSystemFolder ("saves")
	     && !WebIsSystemFolder ("juegos") && !WebIsSystemFolder (""));
	chk ("una carpeta que empieza igual no es la misma (localesX)", !WebIsSystemFolder ("localesX"));

	// rutas dentro de otras
	chk ("juegos/a.tap dentro de juegos", WebPathIsUnder ("juegos/a.tap", "juegos"));
	chk ("juegos dentro de juegos", WebPathIsUnder ("SD:/juegos", "juegos/"));
	chk ("juegos2/a.tap no está dentro de juegos", !WebPathIsUnder ("juegos2/a.tap", "juegos"));
	chk ("todo está dentro de la raíz", WebPathIsUnder ("x/y", ""));
	chk ("sin distinguir mayúsculas", WebPathIsUnder ("Juegos/A.TAP", "JUEGOS"));

	char Out[64];
	WebNormalizePath ("SD:/juegos/arcade/", Out, sizeof Out);
	chk ("normalizar: SD:/juegos/arcade/ -> juegos/arcade", strcmp (Out, "juegos/arcade") == 0);
	WebNormalizePath ("hdd\\esxdos.img", Out, sizeof Out);
	chk ("normalizar: hdd\\esxdos.img -> hdd/esxdos.img", strcmp (Out, "hdd/esxdos.img") == 0);

	// el editor de textos
	chk ("editable: .txt .pok .cfg", WebIsTextName ("cmdline.txt") && WebIsTextName ("Manic.POK") && WebIsTextName ("a.cfg"));
	chk ("no editable: .tap .z80 sin extensión", !WebIsTextName ("a.tap") && !WebIsTextName ("a.z80") && !WebIsTextName ("txt"));
	{
		const unsigned char Bin[] = {'a', 0, 'b'};
		chk ("con un 0: binario", WebTextIsBinary (Bin, 3));
		chk ("sin 0: texto", !WebTextIsBinary ((const unsigned char *) "hola", 4));
	}
	auto Detect = [] (const char *pText, TWebTextFormat *pF) { WebTextDetect ((const unsigned char *) pText, strlen (pText), pF); };
	TWebTextFormat F;
	Detect ("a\nb\n", &F);
	chk ("LF, UTF-8, con salto final", !F.bCRLF && !F.bLatin1 && F.bFinalNewline);
	Detect ("a\r\nb", &F);
	chk ("CRLF, sin salto final", F.bCRLF && !F.bFinalNewline);
	Detect ("ca\xc3\xb1" "a", &F);
	chk ("UTF-8 con ñ", !F.bLatin1);
	Detect ("ca\xf1" "a\r\n", &F);
	chk ("Latin-1 con ñ", F.bLatin1 && F.bCRLF);
	Detect ("\xc3", &F);
	chk ("UTF-8 cortado: Latin-1", F.bLatin1);

	// ida y vuelta
	auto RoundTrip = [&] (const char *pFile, const char *pEdited, bool bOneLine, const char *pExpect) -> bool
	{
		TWebTextFormat Fmt;
		WebTextDetect ((const unsigned char *) pFile, strlen (pFile), &Fmt);
		char Ed[256];
		WebTextToEditor ((const unsigned char *) pFile, strlen (pFile), Fmt, Ed, sizeof Ed);
		const char *pIn = pEdited != 0 ? pEdited : Ed;
		unsigned char Out[512];
		unsigned n = WebTextFromEditor (pIn, strlen (pIn), Fmt, bOneLine, Out, sizeof Out);
		bool bOK = n == strlen (pExpect) && memcmp (Out, pExpect, n) == 0;
		if (!bOK)
		{
			printf ("      salió: [%.*s]\n", (int) n, Out);
		}
		return bOK;
	};
	chk ("sin cambios, LF: igual", RoundTrip ("NInfinite\nY\n", 0, false, "NInfinite\nY\n"));
	chk ("sin cambios, CRLF: igual", RoundTrip ("NInf\r\nY\r\n", 0, false, "NInf\r\nY\r\n"));
	chk ("sin cambios, Latin-1: igual", RoundTrip ("Ca\xf1" "\xf3n\r\n", 0, false, "Ca\xf1" "\xf3n\r\n"));
	{
		TWebTextFormat Fmt;
		WebTextDetect ((const unsigned char *) "Ca\xf1", 3, &Fmt);
		char Ed[16];
		WebTextToEditor ((const unsigned char *) "Ca\xf1", 3, Fmt, Ed, sizeof Ed);
		chk ("Latin-1 al editor: UTF-8", strcmp (Ed, "Ca\xc3\xb1") == 0);
	}
	chk ("el navegador manda CRLF, el fichero era LF", RoundTrip ("a\nb\n", "a\r\nb\r\nc\r\n", false, "a\nb\nc\n"));
	chk ("el navegador manda CRLF, el fichero era CRLF", RoundTrip ("a\r\nb", "a\r\nb\r\nc", false, "a\r\nb\r\nc"));
	chk ("Latin-1: lo nuevo con acentos, en Latin-1", RoundTrip ("\xf1\n", "\xc3\xb1 \xc3\xa9\r\n", false, "\xf1 \xe9\n"));
	chk ("Latin-1: lo que no cabe, ?", RoundTrip ("\xf1\n", "\xe2\x82\xac\n", false, "?\n"));
	chk ("cmdline: los saltos, espacios", RoundTrip ("a=1 b=2\n", "a=1\r\nb=2\r\nc=3\r\n", true, "a=1 b=2 c=3\n"));
	chk ("cmdline: sin salto final si no lo tenía", RoundTrip ("a=1", "a=1 b=2  \r\n", true, "a=1 b=2"));
	chk ("vacío", RoundTrip ("", "", false, ""));

	// las subidas: ficheros sueltos y carpetas (con su ruta)
	{
		auto Up = [] (const char *pIn, bool bTree, TWebUploadPath Expect, const char *pSub = "", const char *pName = "")
		{
			char Sub[257], Name[257];
			TWebUploadPath R = WebUploadPath (pIn, bTree, Sub, sizeof Sub, Name, sizeof Name);
			return R == Expect && (R != WebUploadOK || (strcmp (Sub, pSub) == 0 && strcmp (Name, pName) == 0));
		};
		chk ("subir: suelto", Up ("juego.tap", false, WebUploadOK, "", "juego.tap"));
		chk ("subir: suelto con la ruta del PC", Up ("C:\\Users\\x\\juego.tap", false, WebUploadOK, "", "juego.tap"));
		chk ("subir: suelto con barras, solo el nombre", Up ("a/b/juego.tap", false, WebUploadOK, "", "juego.tap"));
		chk ("subir: carpeta", Up ("a/b c/juego.tap", true, WebUploadOK, "a/b c", "juego.tap"));
		chk ("subir: carpeta, un fichero de fuera", Up ("juego.tap", true, WebUploadOK, "", "juego.tap"));
		chk ("subir: carpeta con barras de más", Up ("/a//b/j.tap", true, WebUploadOK, "a/b", "j.tap"));
		chk ("subir: carpeta con ..", Up ("a/../../kernel8.img", true, WebUploadBadName));
		chk ("subir: carpeta con .", Up ("a/./j.tap", true, WebUploadBadName));
		chk ("subir: carpeta con \\", Up ("a\\..\\j.tap", true, WebUploadBadName));
		chk ("subir: carpeta con nombre que FAT no admite", Up ("a:b/j.tap", true, WebUploadBadName));
		chk ("subir: sin nombre", Up ("a/", true, WebUploadBadName));
		char Long[700];
		memset (Long, 'x', sizeof Long);
		Long[150] = Long[300] = Long[450] = '/';
		Long[460] = '\0';
		chk ("subir: ruta demasiado larga", Up (Long, true, WebUploadTooLong));
		Long[150] = 'x';
		chk ("subir: una carpeta demasiado larga", Up (Long, true, WebUploadTooLong));
	}

	printf (fails ? "%d fallos\n" : "todo OK\n", fails);
	return fails ? 1 : 0;
}
