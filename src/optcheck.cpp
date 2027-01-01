//
// optcheck.cpp
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "optcheck.h"
#include "i18n.h"
#include "machine.h"
#include <circle/util.h>

struct TOptionDef
{
	const char *pName;
	const char *pValues;	// valores admitidos separados por |; 0 = cualquiera
};

// Opciones del emulador (cmdline.hlp) y de Circle
static const TOptionDef Options[] =
{
	{"model",	0},		// los del registro de modelos (ver FindModel)
	{"tape",	"flash|fast|normal"},
	{"tapeaccel",	"0|1"},
	{"diskaccel",	"0|1"},
	{"joystick",	"none|kempston|fuller|sinclair1|sinclair2|cursor|qaop|timex"},
	{"mousesens",	"10|20|30|40|50|60|70|80|90|100|110|120|130|140|150|160|170|180|190|200"},
	{"joystick2",	"none|kempston|fuller|sinclair1|sinclair2|cursor|qaop|timex"},
	{"pad1",	0},
	{"pad2",	0},
	{"padextra",	"menu|p1|p2"},
	{"cursors",	"both|keys|joystick"},
	{"kbdfire",	"win|rctrl|none|tab"},	// (la de antes)
	{"tabkey",	"ext|fire"},
	{"winkeys",	"fire|ext|none"},
	{"rctrlkey",	"ss|fire|ext"},
	{"altgrkey",	"fire|alt"},
	{"indicators",	"0|1"},
	{"f5",		"nmi|files"},
	{"recreated",	"0|1|auto"},
	{"logifn",	"0|1"},
	{"multiface",	"0|1"},
	{"gpiokbd",	"0|off|1|48|128|plus3|plus2a|+3|+2a"},
	{"resetbtn",	"0|1"},
	{"zx81kbd",	"zx81|128"},
	{"zx81rom",	"3|2|1"},
	{"zx81ram",	"16|1|2|3|4|32|48"},
	{"zx81hz",	"50|60"},
	{"zx81fps",	"smooth|exact"},
	{"zx81vhold",	"fixed|auto"},
	{"zx81tapemsg",	"0|1"},
	{"aceram",	"0|16|32|48"},
	{"acesound",	"speaker|mic|both"},
	{"samram",	"512|256"},
	{"samext",	"0|1|2|3|4"},
	{"samdos",	"0|1"},
	{"samhdd",	0},
	{"samsid",	"6581|8580|0"},
	{"samblue",	"0|1"},
	{"autorun",	0},
	{"kiosk",	"0|1"},
	{"kioskidle",	"0|2|5|10|30"},
	{"zx81save",	"flash|real"},
	{"zx81savesd",	"0|1"},		// (la de la 1.15)
	{"gpioaudio",	"0|1"},
	{"ulaplus",	"0|1"},
	{"snow",	"0|1"},
	{"ulatiming",	"auto|early|late"},
	{"bench",	"0|1|2"},
	{"test512",	"0|1"},
	{"pureblack",	"0|1"},
	{"invesbright",	"0|1"},
	{"spectrumcart", "0|1"},
	{"spec256col",	"0|1"},
	{"spec256mix",	"0|1"},
	{"spec256credit", "0|1"},
	{"aystereo",	"abc|acb|bac|mono"},
	{"tapesound",	"0|1"},
	{"volume",	"0|10|20|30|40|50|60|70|80|90|100"},
	{"beeperfilter", "0|1"},
	{"speaker",	"auto|beeper|tv|off"},
	{"issue",	"2|3"},
	{"ay48",	"0|1"},
	{"pentff",	"0|1"},
	{"covox",	"0|1"},
	{"pentturbo",	"0|1"},
	{"tkmem",	"0|1"},
	{"tkshadow",	"0|1"},
	{"scorpturbo",	"0|1"},
	{"scorpprof",	"0|1"},
	{"smuc",	"0|1"},
	{"gs",		"0|128|512|1024|2048"},
	{"sdmode",	"1|2"},
	{"midi",	"0|usb|gpio14|gpio8"},
	{"gluk",	"0|1"},
	{"turbosound",	0},		// 0, 1 o una lista de modelos (ver ModelMaskFromList)
	{"beta128",	0},
	{"specdrum",	0},
	{"soundrive",	0},
	{"tsfm",	0},		// (igual)
	{"speed",	"1|2|4|10"},
	{"border",	"none|standard|full|huge"},
	{"scanlines",	"0|1"},
	{"intscale",	"0|1"},
	{"refresh",	"0|auto|50|60"},
	{"genlock",	"0|1"},
	{"ntp",		0},
	{"tcpwin",	"10|20|30|44"},
	{"if1",		"auto|0|1"},
	{"rs232",	"0|1"},
	{"zxnet",	"0|1"},
	{"lec",		"0|1"},
	{"savetrap",	"0|1"},
	{"savefmt",	"tap|tzx"},
	{"snapformat",	"z80|sna|szx"},
	{"net",		"auto|wifi|eth|0"},
	{"tz",		0},
	{"dst",		"0|1|on|off|auto|us"},
	{"ip",		0},
	{"mask",	0},
	{"gw",		0},
	{"dns",		0},
	{"tlsverify",	"0|1"},
	{"wifilog",	"0|1|2"},
	{"logsd",	"0|1|2"},
	{"hdd",		0},
	{"p3elang",	"es|en"},
	{"plus2aver",	"41|40|es"},
	{"plus3ver",	"41|40|es"},
	{"tkula",	"50|60|ferranti"},
	{"tkrom",	"v3|v1|v2"},
	{"tkturbo",	"0|1"},
	{"tklang",	"auto|es|en|pt|ca|cs|de|eo|eu|gl|it|nl|no|pl|ro|ru|sv|vl"},
	{"updboot",	"0|1"},
	{"updkeep",	"2|all"},
	{"updconfig",	"keep|new"},
	{"divmmc",	"0|esxdos|divide"},
	{"spectranet",	"0|1"},
	{"lang",	0},
	{"multicore",	"0|1"},
	{"esxdir",	0},
	{"web",		0},
	{"webpass",	0},
	{"webprotect",	0},
	{"webedit",	"1|ro|0"},
	{"webconfig",	"0|1"},
	{"weblog",	"0|1"},
	{"debugweb",	"0|1"},
	{"romsnet",	0},
	{"ear",		"0|gpio|usb"},
	{"earpin",	0},
	{"earinvert",	"0|1"},
	{"rom48",	0},
	{"rom128",	0},
	{"rom128es",	0},
	{"romplus2",	0},
	{"romplus2a",	0},
	{"romplus3",	0},
	{"romplus3e",	0},
	{"rominves",	0},
	{"romtc2048",	0},
	{"romts2068",	0},
	{"romuk2086",	0},
	{"romif1",	0},
	{"romtrdos",	0},
	{"romgluk",	0},
	{"romprof",	0},
	{"romgs",	0},
	{"romesx",	0},
	{"sounddev",	"sndhdmi|sndpwm|sndusb|none"},
	// de Circle
	{"logdev",	0},
	{"loglevel",	0},
	{"width",	0},
	{"height",	0},
	{"keymap",	0},
	{"usbpowerdelay", 0},
	{"usbspeed",	0},
	{"usbboost",	0},
	{"usbignore",	0},
	{"usbsoundchannels", 0},
	{"soundopt",	0},
	{"fast",	0},
	{"socmaxtemp",	0},
	{"gpiofanpin",	0},
	{"touchscreen",	0},
	{"backlight",	0},
};

// model=: un nombre o un alias del registro de modelos, o uno de los otros
// (zx81, zx81plus)
static boolean ModelAllowed (const char *pValue, unsigned nLen)
{
	char Name[16];
	if (nLen >= sizeof Name)
	{
		return FALSE;
	}
	memcpy (Name, pValue, nLen);
	Name[nLen] = '\0';

	return FindModel (Name) != 0 || FindOtherModel (Name) < OtherModelCount;
}

// turbosound=: 0, 1 o modelos del registro separados por comas
static boolean ModelListAllowed (const char *pValue, unsigned nLen)
{
	if (nLen == 1 && (*pValue == '0' || *pValue == '1'))
	{
		return TRUE;
	}
	const char *pEnd = pValue + nLen;
	while (pValue < pEnd)
	{
		const char *p = pValue;
		while (p < pEnd && *p != ',')
		{
			p++;
		}
		char Name[16];
		unsigned nName = p - pValue;
		if (nName >= sizeof Name)
		{
			return FALSE;
		}
		memcpy (Name, pValue, nName);
		Name[nName] = '\0';
		if (FindModel (Name) == 0)
		{
			return FALSE;
		}
		pValue = p < pEnd ? p + 1 : p;
	}
	return TRUE;
}

static boolean ValueAllowed (const char *pValues, const char *pValue, unsigned nLen)
{
	const char *p = pValues;
	while (*p != '\0')
	{
		const char *pEnd = p;
		while (*pEnd != '\0' && *pEnd != '|')
		{
			pEnd++;
		}
		if ((unsigned) (pEnd - p) == nLen && strncasecmp (p, pValue, nLen) == 0)
		{
			return TRUE;
		}
		p = *pEnd == '|' ? pEnd + 1 : pEnd;
	}
	return FALSE;
}

unsigned CheckOptions (const char *pCmdLine, char *pMessage, unsigned nSize, TOptionLogger *pLog)
{
	unsigned nProblems = 0;
	pMessage[0] = '\0';

	const char *p = pCmdLine;
	for (;;)
	{
		while (*p == ' ' || *p == '\t')
		{
			p++;
		}
		if (*p == '\0' || *p == '\r' || *p == '\n')
		{
			// solo cuenta la primera línea, como hace la Raspberry: si hay más
			// texto debajo, esas opciones no se están aplicando
			const char *pRest = p;
			while (*pRest == '\r' || *pRest == '\n' || *pRest == ' ' || *pRest == '\t')
			{
				pRest++;
			}
			if (*pRest != '\0')
			{
				const char *pProblem = T ("cmdline.txt: solo vale la 1.ª línea");
				if (nProblems == 0)
				{
					strncpy (pMessage, pProblem, nSize - 1);
					pMessage[nSize - 1] = '\0';
				}
				nProblems++;
				if (pLog != 0)
				{
					pLog (pProblem);
				}
			}
			break;
		}

		const char *pToken = p;
		p = CmdLineTokenEnd (p);		// (entre comillas, con espacios)
		unsigned nToken = p - pToken;

		const char *pEq = pToken;
		while (pEq < p && *pEq != '=')
		{
			pEq++;
		}
		unsigned nName = pEq - pToken;
		const char *pValue = pEq < p ? pEq + 1 : p;
		unsigned nValue = p - pValue;

		char Problem[128];
		Problem[0] = '\0';

		const TOptionDef *pDef = 0;
		for (unsigned i = 0; i < sizeof Options / sizeof Options[0]; i++)
		{
			if (strlen (Options[i].pName) == nName && strncasecmp (Options[i].pName, pToken, nName) == 0)
			{
				pDef = &Options[i];
				break;
			}
		}

		char Token[48];
		unsigned nCopy = nToken < sizeof Token - 1 ? nToken : sizeof Token - 1;
		memcpy (Token, pToken, nCopy);
		Token[nCopy] = '\0';

		if (pDef == 0)
		{
			strcpy (Problem, T ("opción desconocida: "));
			strncat (Problem, Token, sizeof Problem - strlen (Problem) - 1);
		}
		else if (   (pDef->pValues != 0 && !ValueAllowed (pDef->pValues, pValue, nValue))
			 || (strcmp (pDef->pName, "model") == 0 && !ModelAllowed (pValue, nValue))
			 || (   (   strcmp (pDef->pName, "turbosound") == 0 || strcmp (pDef->pName, "tsfm") == 0
				 || strcmp (pDef->pName, "beta128") == 0)
			     && !ModelListAllowed (pValue, nValue)))
		{
			strcpy (Problem, Token);
			strncat (Problem, T (" no válido"), sizeof Problem - strlen (Problem) - 1);
		}

		if (Problem[0] != '\0')
		{
			if (nProblems == 0)
			{
				strncpy (pMessage, Problem, nSize - 1);
				pMessage[nSize - 1] = '\0';
			}
			nProblems++;
			if (pLog != 0)
			{
				pLog (Problem);
			}
		}
	}

	return nProblems;
}
