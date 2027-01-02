//
// settings.cpp
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "settings.h"
#include "cmdlinetok.h"
#include "i18n.h"
#include "machine.h"
#include "gsavail.h"
#include <circle/util.h>
#include <stdio.h>
#include <stdlib.h>

static const char *PageTitles[] =
{
	N_("Máquina"),
	N_("Imagen y sonido"),
	N_("Cintas y grabación"),
	N_("Teclado"),
	N_("Joysticks y mandos"),
	N_("Periféricos"),
	N_("Red y hora"),
	N_("ROMs de periféricos"),
	N_("Servidor web"),
	N_("Actualización")
};

// Etiquetas y nombres en español con N_ (): se traducen al dibujarlos. Las
// listas de nombres se traducen enteras ("sí|no" -> "yes|no").
static TSettingDef Settings[] =
{
	// 0 Máquina
	{"lang",	N_("Idioma del emulador"),	0, "es", "Español",					"es",	TRUE},
	{"_marca",	N_("Marca"),		0, "", "",					"",	TRUE},	// (la del modelo; ver Step y StepModel)
	{"model",	N_("Modelo al arrancar"),	0, "", "",	"128k",	TRUE},	// (del registro, ver CSettings)
	{"_modelopts",	N_("Opciones del modelo"), 0, "*accion", "",				"",	TRUE},
	// las opciones del modelo (SETTINGS_MODEL_PAGE) salen en el orden de esta
	// tabla: primero su ROM
	{"rom48",	N_("ROM"),		SETTINGS_MODEL_PAGE, "default", N_("la incluida"),			"default", TRUE},
	{"rom128",	N_("ROM"),		SETTINGS_MODEL_PAGE, "default", N_("la incluida"),			"default", TRUE},
	{"rom48es",	N_("ROM"),		SETTINGS_MODEL_PAGE, "default", "48es.rom",				"default", TRUE},
	{"rom128es",	N_("ROM"),		SETTINGS_MODEL_PAGE, "default", "128es.rom",				"default", TRUE},
	{"romplus2",	N_("ROM"),		SETTINGS_MODEL_PAGE, "default", "plus2.rom",				"default", TRUE},
	{"romplus2a",	N_("ROM"),		SETTINGS_MODEL_PAGE, "default", N_("según la versión"),			"default", TRUE},
	{"romplus3",	N_("ROM"),		SETTINGS_MODEL_PAGE, "default", N_("según la versión"),			"default", TRUE},
	{"romplus3e",	N_("ROM"),		SETTINGS_MODEL_PAGE, "default", N_("según el idioma"),			"default", TRUE},
	{"rominves",	N_("ROM"),		SETTINGS_MODEL_PAGE, "default", "inves.rom",				"default", TRUE},
	{"romtc2048",	N_("ROM"),		SETTINGS_MODEL_PAGE, "default", "tc2048.rom",				"default", TRUE},
	{"romts2068",	N_("ROM"),		SETTINGS_MODEL_PAGE, "default", "ts2068.rom",				"default", TRUE},
	{"romuk2086",	N_("ROM"),		SETTINGS_MODEL_PAGE, "default", "uk2086.rom",				"default", TRUE},
	{"rompentagon",	N_("ROM"),		SETTINGS_MODEL_PAGE, "default", "pentagon.rom",			"default", TRUE},
	{"romscorpion",	N_("ROM"),		SETTINGS_MODEL_PAGE, "default", "scorpion.rom",			"default", TRUE},
	{"spectrumcart", N_("Cartucho Spectrum"), SETTINGS_MODEL_PAGE, "0|1", N_("no|sí"),			"0",	TRUE},
	// Spec256 (con un juego cargado)
	{"spec256col",	N_("Colores"),		SETTINGS_MODEL_PAGE, "0|1", N_("los del juego|originales"),	"0",	TRUE},
	{"spec256mix",	N_("Mezcla de atributos"), SETTINGS_MODEL_PAGE, "1|0", N_("según el juego|ninguna"),	"1",	TRUE},
	{"spec256credit", N_("Créditos del juego"), SETTINGS_MODEL_PAGE, "1|0", N_("sí|no"),			"1",	TRUE},
	{"plus2aver",	N_("Versión de la ROM"), SETTINGS_MODEL_PAGE, "41|40|es", N_("4.1 inglés|4.0 inglés|española"), "41", TRUE},
	{"plus3ver",	N_("Versión de la ROM"), SETTINGS_MODEL_PAGE, "41|40|es", N_("4.1 inglés|4.0 inglés|española"), "40", TRUE},
	// el ZX81 y el ZX80 (zx81machine.h)
	{"zx81rom",	N_("Edición de la ROM"), SETTINGS_MODEL_PAGE, "3|2|1", N_("3.ª (la habitual)|2.ª|1.ª"), "3", TRUE},
	{"zx81ram",	N_("Memoria"),		SETTINGS_MODEL_PAGE, "16|1|2|3|4|32|48", "16K|1K|2K|3K|4K|32K|48K", "16", TRUE},
	{"zx81hz",	N_("Frecuencia (puente)"), SETTINGS_MODEL_PAGE, "50|60", N_("50 Hz (Europa)|60 Hz (América)"), "50", TRUE},
	{"zx81fps",	N_("Cuadros por segundo"), SETTINGS_MODEL_PAGE, "smooth|exact", N_("50/60 justos|los del ZX81"), "smooth", TRUE},
	{"zx81wrx",	N_("Alta resolución WRX"), SETTINGS_MODEL_PAGE, "auto|1|0", N_("automática|sí|no"), "auto", TRUE},
	{"zx81lowram",	N_("RAM en 8K-16K"),	SETTINGS_MODEL_PAGE, "0|1", N_("no|sí"),			"0",	TRUE},
	{"zx81m1not",	N_("M1NOT (código 32-48K)"), SETTINGS_MODEL_PAGE, "0|1", N_("no|sí"),		"0",	TRUE},
	{"zx81chr",	N_("Gráficos"),		SETTINGS_MODEL_PAGE, "none|chr128|qsudg", N_("ninguno|CHR$128|QS UDG"), "none", TRUE},
	{"zx81sound",	N_("Sonido"),		SETTINGS_MODEL_PAGE, "none|zonx|qs", N_("ninguno|ZON X-81|Quicksilva"), "none", TRUE},
	{"zx81tv",	N_("Sonido del televisor"), SETTINGS_MODEL_PAGE, "0|1", N_("no|sí"),			"0",	TRUE},
	{"zx81vhold",	N_("Retención vertical"), SETTINGS_MODEL_PAGE, "fixed|auto", N_("fija|automática"), "auto",	TRUE},
	{"zx81tapemsg",	N_("Avisos de la carga"), SETTINGS_MODEL_PAGE, "0|1", N_("no|sí"),			"0",	TRUE},
	{"zx81printer",	N_("Impresora ZX Printer"), SETTINGS_MODEL_PAGE, "0|1", N_("no|sí"),			"0",	TRUE},
	{"zx81chroma",	N_("Color (Chroma)"),	SETTINGS_MODEL_PAGE, "0|1", N_("no|sí"),			"0",	TRUE},
	{"aceram",	N_("Memoria"),		SETTINGS_MODEL_PAGE, "0|16|32|48", N_("3K|19K (+16K)|35K (+32K)|51K (+48K)"), "0", TRUE},
	{"samram",	N_("Memoria"),		SETTINGS_MODEL_PAGE, "512|256", "512K|256K",			"512",	TRUE},
	{"samext",	N_("RAM externa"),	SETTINGS_MODEL_PAGE, "0|1|2|3|4", N_("no|1 MB|2 MB|3 MB|4 MB"),		"0",	TRUE},
	{"samhdd",	N_("Disco duro Atom Lite"), SETTINGS_MODEL_PAGE, "none", N_("ninguno"),			"none",	TRUE},
	{"samdos",	N_("Discos sin DOS"),	SETTINGS_MODEL_PAGE, "1|0", N_("con MasterDOS|no arrancan"),		"1",	TRUE},
	{"samsid",	N_("Chip SID"),		SETTINGS_MODEL_PAGE, "6581|8580|0", N_("6581|8580|no"),			"6581",	TRUE},
	{"samblue",	N_("Blue Alpha Sampler"), SETTINGS_MODEL_PAGE, "1|0", N_("sí|no"),			"1",	TRUE},
	{"acesound",	N_("Sonido"),		SETTINGS_MODEL_PAGE, "speaker|mic|both", N_("altavoz|cinta (MIC)|los dos"), "speaker", TRUE},
	{"issue",	N_("Teclado"),		SETTINGS_MODEL_PAGE, "3|2", "Issue 3|Issue 2",				"3",	TRUE},
	{"ay48",	N_("Interfaz AY"),	SETTINGS_MODEL_PAGE, "0|1", N_("no|sí (puertos del 128K)"),		"0",	TRUE},
	// (de cada modelo: la lista de los que lo tienen, ver ModelMaskFromList)
	{"turbosound",	N_("TurboSound (2 AY)"), SETTINGS_MODEL_PAGE, "*models", N_("no|sí"),			"0",	TRUE},
	{"tsfm",	N_("TurboSound FM"),	SETTINGS_MODEL_PAGE, "*models", N_("no|sí"),			"0",	TRUE},
	{"beta128",	N_("Beta 128 (TR-DOS)"), SETTINGS_MODEL_PAGE, "*models", N_("no|sí"),			"0",	TRUE},
	{"specdrum",	N_("SpecDrum"),		SETTINGS_MODEL_PAGE, "*models", N_("no|sí"),			"0",	TRUE},
	{"soundrive",	N_("Soundrive"),	SETTINGS_MODEL_PAGE, "*models", N_("no|sí"),			"0",	TRUE},
	{"sdmode",	N_("Puertos del Soundrive"), SETTINGS_MODEL_PAGE, "1|2", N_("0F 1F 4F 5F|F1 F3 F9 FB"),	"1",	TRUE},
	{"speed",	N_("Velocidad"),	0, "1|2|4|10", "x1|x2|x4|x10",				"1",	TRUE},
	{"ulaplus",	N_("ULAplus (64 colores)"), 0, "1|0", N_("sí|no"),			"1",	TRUE},
	// lo que se carga al encender (una ruta de la SD; ver kernelautorun.cpp) y el modo kiosco
	{"autorun",	N_("Cargar al arrancar"),	0, "*fichero", N_("nada (F2 en el navegador)"),	"",	TRUE},
	{"kiosk",	N_("Modo kiosco"),	0, "0|1", N_("no|sí (sin menús)"),			"0",	FALSE},
	{"kioskidle",	N_("Sin jugar, recargar"), 0, "0|2|5|10|30", N_("no|a los 2 min|a los 5 min|a los 10 min|a los 30 min"), "0", TRUE},
	{"snow",	N_("Efecto nieve"), SETTINGS_MODEL_PAGE, "1|0", N_("sí|no"),			"1",	TRUE},
	{"ulatiming",	N_("Tiempos de la ULA"), SETTINGS_MODEL_PAGE, "auto|early|late", N_("automático|tempranos|tardíos"), "auto", TRUE},
	{"p3elang",	N_("Idioma del +3e"),	SETTINGS_MODEL_PAGE, "es|en", N_("español|inglés"),		"es",	TRUE},
	{"tkula",	N_("ULA del TK"),		SETTINGS_MODEL_PAGE, "50|60|ferranti", N_("Microdigital 50Hz|Microdigital 60Hz|Ferranti"), "50", TRUE},
	{"tkrom",	N_("ROM del TK90X"),	SETTINGS_MODEL_PAGE, "v3|v1|v2", N_("Rodolfo Guerra v3|original v1|original v2"), "v3", TRUE},
	{"tkturbo",	N_("Carga turbo v3"),	SETTINGS_MODEL_PAGE, "0|1", N_("no|sí (4000 baudios)"),		"0",	TRUE},
	{"tklang",	N_("Idioma ROM del TK"),	SETTINGS_MODEL_PAGE, "auto|es|en|pt|ca|cs|de|eo|eu|gl|it|nl|no|pl|ro|ru|sv|vl",
					   N_("automático|español|inglés|portugués|catalán|checo|alemán|esperanto|euskera|gallego|italiano|neerlandés|noruego|polaco|rumano|ruso|sueco|valenciano"), "auto", TRUE},
	{"tkmem",	N_("Ampliación de memoria"),	SETTINGS_MODEL_PAGE, "0|1", N_("no|TKMEM-128 (128K)"),	"0",	TRUE},
	{"tkshadow",	N_("Pantalla sombra"),	SETTINGS_MODEL_PAGE, "0|1", N_("no (como la real)|sí (no original)"),	"0",	TRUE},
	{"hdd",		N_("Disco duro al inicio"), SETTINGS_MODEL_PAGE, "none", N_("ninguno"),			"none",	TRUE},
	{"gluk",	N_("Arranque"),		SETTINGS_MODEL_PAGE, "1|0", N_("Gluk (servicio)|menú del Pentagon"),	"1",	TRUE},
	{"pentff",	N_("Puerto FF"),		SETTINGS_MODEL_PAGE, "0|1", N_("FF (de fábrica)|atributos (modificación)"),	"0",	TRUE},
	{"covox",	N_("Covox"),	SETTINGS_MODEL_PAGE, "0|1", N_("no|sí"),			"0",	TRUE},
	{"pentturbo",	N_("Turbo 7 MHz"),		SETTINGS_MODEL_PAGE, "0|1", N_("no|sí (con el EFF7)"),			"0",	TRUE},
	{"scorpturbo",	N_("Turbo+ (7 MHz)"),		SETTINGS_MODEL_PAGE, "0|1", N_("no|sí"),			"0",	TRUE},
	{"scorpprof",	N_("ProfROM"),			SETTINGS_MODEL_PAGE, "0|1", N_("no|sí (profrom.rom)"),		"0",	TRUE},
	{"smuc",	N_("SMUC (disco duro)"),	SETTINGS_MODEL_PAGE, "0|1", N_("no|sí"),			"0",	TRUE},
	{"diskaccel",	N_("Acelerar disquetes"),	SETTINGS_MODEL_PAGE, "0|1", N_("no|sí"),					"0",	TRUE},

	// 1 Imagen y sonido
	{"border",	N_("Borde"),		1, "none|standard|full|huge", N_("sin borde|estándar|completo|enorme"), "full", TRUE},
	{"scanlines",	N_("Scanlines"),	1, "0|1", N_("no|sí"),					"0",	TRUE},
	{"intscale",	N_("Píxeles iguales"),	1, "0|1", N_("no (llenar)|sí (entero)"),		"0",	TRUE},
	// (en config.txt, no en cmdline.txt: ver IsConfigTxt)
	{"scaling_kernel", N_("Escalado de la GPU"), 1, "8|6|3", N_("nítido (8)|suave (6)|muy suave (3)"), "8",	FALSE},
	{"hdmi_mode",	N_("Modo HDMI"),	1, "auto|31|19|16|4|17|18|21|22|2|3|dmt9|dmt16|dmt35",
					   N_("automático|1080p 50 Hz|720p 50 Hz|1080p 60 Hz|720p 60 Hz|576p 50 Hz 4:3|576p 50 Hz 16:9|576i 50 Hz 4:3|576i 50 Hz 16:9|480p 60 Hz 4:3|480p 60 Hz 16:9|800x600 60 Hz|1024x768 60 Hz|1280x1024 60 Hz"), "auto", FALSE},
	// (también en config.txt; con compuesto, el HDMI no se usa)
	{"video",	N_("Salida de vídeo"),	1, "hdmi|pal|pali|ntsc|ntsci",
					   N_("HDMI|PAL 288p|PAL 576i|NTSC 240p|NTSC 480i"), "hdmi", FALSE},
	{"refresh",	N_("Frecuencia pantalla"), 1, "0|auto|50|60", N_("sin cambiar|según la máquina|50 Hz|60 Hz"), "0", TRUE},
	{"genlock",	N_("Frecuencia exacta"), 1, "0|1", N_("no|sí"), "0", TRUE},
	{"pureblack",	N_("Negro puro (48K)"), SETTINGS_MODEL_PAGE, "0|1", N_("no|sí"),			"0",	TRUE},
	{"invesbright",	N_("Error de brillo"), SETTINGS_MODEL_PAGE, "0|1", N_("no|sí (aproximado)"),		"0",	TRUE},
	{"aystereo",	N_("Sonido AY"),	1, "abc|acb|bac|mono", "ABC|ACB|BAC|mono",		"abc",	TRUE},
	{"volume",	N_("Volumen"),		1, "100|90|80|70|60|50|40|30|20|10|0",
					   "100 %|90 %|80 %|70 %|60 %|50 %|40 %|30 %|20 %|10 %|0 %",	"100",	TRUE},
	{"speaker",	N_("Altavoz"),		1, "auto|beeper|tv|off", N_("automático|el del 48K|televisor|sin modelo"), "auto", TRUE},
	{"beeperfilter", N_("Quitar pitido 1 bit"), 1, "1|0", N_("sí|no"),			"1",	TRUE},
	{"sounddev",	N_("Salida de sonido"),	1, "sndhdmi|sndpwm|sndusb|none", N_("HDMI|jack (PWM)|USB|ninguna"), "sndhdmi", FALSE},

	// 2 Cintas y grabación
	{"tape",	N_("Carga de cintas"),	2, "flash|fast|normal", N_("instantánea|rápida|real"), "flash", TRUE},
	{"tapesound",	N_("Oír la carga"),	2, "1|0", N_("sí|no"),					"1",	TRUE},
	{"tapeaccel",	N_("Acelerar cargadores"), 2, "1|0", N_("sí|no"),				"1",	TRUE},
	{"savetrap",	N_("SAVE a la SD"),	2, "1|0", N_("sí|no"),					"1",	TRUE},
	{"savefmt",	N_("Formato de SAVE"),	2, "tap|tzx", "TAP|TZX",				"tap",	TRUE},
	{"zx81save",	N_("Modo del SAVE"),	2, "flash|real", N_("instantáneo|real"),		"flash", TRUE},
	{"snapformat",	N_("Formato de F8"),	2, "z80|sna|szx", "Z80|SNA|SZX",			"z80",	TRUE},
	{"indicators",	N_("Indicadores de unidad"), 2, "1|0", N_("sí|no"),			"1",	TRUE},

	// 3 Teclado y mandos
	{"joystick",	N_("Joystick jugador 1"),	4, "none|kempston|fuller|sinclair1|sinclair2|cursor|qaop|timex",
				   N_("ninguno|Kempston|Fuller|Sinclair 1|Sinclair 2|cursor|QAOP|Timex"), "kempston", TRUE},
	{"joystick2",	N_("Joystick jugador 2"),	4, "none|kempston|fuller|sinclair1|sinclair2|cursor|qaop|timex",
				   N_("ninguno|Kempston|Fuller|Sinclair 1|Sinclair 2|cursor|QAOP|Timex"), "none", TRUE},
	{"pad1",	N_("Mando del jugador 1"),	4, "*pad", N_("automático"),			"auto",	TRUE},
	{"pad2",	N_("Mando del jugador 2"),	4, "*pad", N_("automático"),			"auto",	TRUE},
	{"padextra",	N_("Mandos de más"),		4, "menu|p1|p2", N_("solo menús|jugador 1|jugador 2"), "p1", TRUE},
	{"cursors",	N_("Cursores del PC"),	4, "both|keys|joystick", N_("automático|teclas|joystick"), "both", TRUE},
	// lo que hace cada tecla (disparo, solo con joystick en el teclado; si no,
	// lo suyo); antes era kbdfire=, que al guardar se quita (Merge)
	{"tabkey",	N_("Tecla TAB"),	4, "ext|fire", N_("modo extendido|disparo"),		"ext",	TRUE},
	{"winkeys",	N_("Teclas Windows"),	4, "fire|ext|none", N_("disparo|modo extendido|nada"),	"fire",	TRUE},
	{"rctrlkey",	N_("Ctrl derecho"),	4, "ss|fire|ext", N_("SYMBOL SHIFT|disparo|modo extendido"), "ss", TRUE},
	{"altgrkey",	N_("AltGr"),		4, "fire|alt", N_("disparo|Alt (atajos)"),		"fire",	TRUE},
	{"_padbuttons",	N_("Botones del mando"),	4, "*accion", N_("ENTER: configurar"),	"",	TRUE},
	{"_padtest",	N_("Probar mandos"),		4, "*accion", N_("ENTER: abrir"),		"",	TRUE},
	{"f5",		N_("F5 / Alt+F5"),	3, "nmi|files", N_("NMI / ficheros|ficheros / NMI"),	"nmi",	TRUE},
	{"recreated",	N_("Recreated ZX"),	3, "0|auto|1", N_("no|automático|sí"),			"auto",	TRUE},
	{"logifn",	N_("Teclas F K400 Plus"),	3, "0|1", N_("con Fn|sin Fn"),			"0",	TRUE},
	{"gpiokbd",	N_("Teclado por GPIO"),	3, "48|plus3|0", N_("48K/128|+2A/+3|ninguno"),		"48",	FALSE},
	{"resetbtn",	N_("Pulsador de reset"),	3, "1|0", N_("sí|no"),					"1",	FALSE},
	{"gpioaudio",	N_("Sonido por GPIO12"), 3, "1|0", N_("sí|no"),				"1",	FALSE},
	{"zx81kbd",	N_("Teclado del ZX81"),	3, "zx81|128", N_("el del ZX81|el del 128"),		"zx81",	TRUE},
	{"mousesens",	N_("Sensibilidad ratón"), 3, "10|20|30|40|50|60|70|80|90|100|110|120|130|140|150|160|170|180|190|200",
			"10 %|20 %|30 %|40 %|50 %|60 %|70 %|80 %|90 %|100 %|110 %|120 %|130 %|140 %|150 %|160 %|170 %|180 %|190 %|200 %", "100", TRUE},

	// 4 Periféricos (y el casete real)
	{"spectranet",	N_("Spectranet"),	5, "0|1", N_("no|sí"),					"0",	TRUE},
	{"divmmc",	N_("Interfaz esxDOS"), 5, "0|esxdos|divide", N_("no|divMMC|divIDE"),		"0",	TRUE},
	{"gs",		N_("General Sound"),	5, "0|128|512|1024|2048", N_("no|128 KB|512 KB|1 MB|2 MB"),	"0",	TRUE},
	{"midi",	N_("Salida MIDI"),	5, "0|usb|gpio14|gpio8", N_("no|USB|serie GPIO14|serie GPIO8"),	"0",	FALSE},
	{"esxdir",	N_("Importar a esxDOS"), 5, "esxdos_i|0", N_("esxdos_i|no"),		"esxdos_i", FALSE},
	{"lec",		N_("Memoria LEC"),	5, "0|1", N_("no|sí"),					"0",	TRUE},
	{"if1",		N_("Interface 1"),	5, "auto|0|1", N_("al usarlo|nunca|siempre"),		"auto",	TRUE},
	{"multiface",	N_("Multiface"),	5, "1|0", N_("sí|no"),					"1",	TRUE},
	{"rs232",	N_("RS232 (TCP 2323)"),	5, "1|0", N_("sí|no"),					"1",	FALSE},
	{"zxnet",	N_("Red ZX Net (UDP 5050)"), 5, "1|0", N_("sí|no"),				"1",	FALSE},
	{"ear",		N_("Casete real"),	5, "0|gpio|usb", N_("no|GPIO|USB"),			"0",	FALSE},
	{"earinvert",	N_("Invertir casete"),	5, "0|1", N_("no|sí"),					"0",	TRUE},
	{"earpin",	N_("GPIO del casete"),	5, "auto|2|3|4|5|6|7|8|9|10|11|12|13|14|15|16|17|18|19|20|21|22|23|24|25|26|27",
				   N_("automático|2|3|4|5|6|7|8|9|10|11|12|13|14|15|16|17|18|19|20|21|22|23|24|25|26|27"), "auto", FALSE},

	// 5 Red y hora
	{"net",		N_("Red"),		6, "auto|wifi|eth|0", N_("automática|WiFi|cable|no"),	"auto",	FALSE},
	// la red WiFi y el país, en SD:/wpa_supplicant.conf (lo hace kernelwifi.cpp)
	{"_wifinet",	N_("Red WiFi"),		6, "*accion", N_("ENTER: elegir"),		"",	TRUE},
	{"_wificountry", N_("País WiFi"),	6, "*accion", "",				"",	TRUE},
	// registro de la WiFi en SD:/wifi-diag.txt (para ver dónde se queda)
	{"wifilog",	N_("Registro WiFi"),	6, "0|1|2", N_("no|sí|detallado"),			"0",	FALSE},
	// el registro (el del puerto serie) en SD:/registro.txt, para quien no
	// tiene un adaptador serie; detallado: con las teclas de los teclados USB
	{"logsd",	N_("Registro en la SD"),	6, "0|1|2", N_("no|sí|con las teclas"),			"0",	TRUE},
	// todas las zonas que se usan (las de media hora y de 45 minutos, también)
	{"tz",		N_("Zona horaria"),	6, "-720|-660|-600|-570|-540|-480|-420|-360|-300|-240|-210|-180|-120|-60|0|60|120|180|210|240|270|300|330|345|360|390|420|480|525|540|570|600|630|660|720|765|780|840",
				   "UTC-12|UTC-11|UTC-10|UTC-9:30|UTC-9|UTC-8|UTC-7|UTC-6|UTC-5|UTC-4|UTC-3:30|UTC-3|UTC-2|UTC-1|UTC|UTC+1|UTC+2|UTC+3|UTC+3:30|UTC+4|UTC+4:30|UTC+5|UTC+5:30|UTC+5:45|UTC+6|UTC+6:30|UTC+7|UTC+8|UTC+8:45|UTC+9|UTC+9:30|UTC+10|UTC+10:30|UTC+11|UTC+12|UTC+12:45|UTC+13|UTC+14", "60", TRUE},
	// automático: el europeo (1) o el de EE. UU. y Canadá (us)
	{"dst",		N_("Horario de verano"), 6, "1|us|on|0", N_("Europa|EE. UU./Canadá|siempre|no"),	"1",	TRUE},
	{"ip",		N_("IP fija"),		6, "*ip", N_("no (DHCP)"),				"",	FALSE},
	{"mask",	N_("Máscara de red"),	6, "*ip", "255.255.255.0",				"",	FALSE},
	{"gw",		N_("Puerta de enlace"),	6, "*ip", N_("automática"),			"",	FALSE},
	{"dns",		N_("Servidor DNS"),	6, "*ip", N_("automático"),			"",	FALSE},
	{"ntp",		N_("Servidor de hora"),	6, "*host", N_("automático"),				"",	FALSE},
	{"tlsverify",	N_("Comprobar HTTPS"),	6, "1|0", N_("sí|no"),					"1",	TRUE},

	// 7 ROMs de periféricos (las listas de las ROMs, también las de los
	// modelos, se rellenan al arrancar con lo que hay en roms/ con el tamaño de
	// cada una)
	{"romif1",	N_("ROM Interface 1"),	7, "default", "if1.rom",				"default", TRUE},
	{"romtrdos",	N_("ROM TR-DOS (Pentagon)"), 7, "default", "trdos.rom",				"default", TRUE},
	{"romgluk",	N_("ROM Gluk (Pentagon 512/1024)"), 7, "default", "gluk.rom",			"default", TRUE},
	{"romprof",	N_("ProfROM (Scorpion)"), 7, "default", "profrom.rom",			"default", TRUE},
	{"romgs",	N_("ROM General Sound"), 7, "default", "gs.rom",			"default", TRUE},
	{"romesx",	N_("ROM de esxDOS"),	7, "default", "esxmmc.bin",				"default", TRUE},
	{"romsnet",	N_("Flash Spectranet"),	7, "default", "spectranet.rom",				"default", FALSE},
	{"filechanges",	N_("Cambios desde la Pi"), 7, "1|0", N_("sí (F2)|no"),		"1",	TRUE},
	{"web",		N_("Página web"),	8, "1|ro|0", N_("sí|solo lectura|no"),			"1",	FALSE},
	{"webpass",	N_("Contraseña de la web"),	8, "*pass", N_("sin contraseña"),			"",	FALSE},
	{"webprotect",	N_("Ficheros del sistema"),	8, "1|0", N_("protegidos|sin proteger"),		"1",	TRUE},
	{"webconfig",	N_("Configuración por web"),	8, "1|0", N_("sí|no"),				"1",	TRUE},
	{"webedit",	N_("Editar textos por web"),	8, "1|ro|0", N_("sí|solo ver|no"),			"1",	TRUE},
	{"weblog",	N_("Registro por web"),		8, "0|1", N_("no|sí"),				"0",	TRUE},
	{"debugweb",	N_("Depurador por web"),	8, "0|1", N_("no|sí"),				"0",	TRUE},
	// Actualización (página 10): filas de acción y opciones
	{"_updversion",	N_("Versión instalada"),	9, "*accion", "",				"",	TRUE},
	{"_updcheck",	N_("Buscar actualización"),	9, "*accion", N_("ENTER: buscar"),		"",	TRUE},
	{"_updlocal",	N_("Paquete guardado"),		9, "*accion", N_("ENTER: elegir"),		"",	TRUE},
	{"updboot",	N_("Buscar al arrancar"),	9, "0|1", N_("no|sí"),				"0",	TRUE},
	{"updkeep",	N_("Paquetes guardados"),	9, "2|all", N_("actual y anterior|todos"),	"2",	TRUE},
	{"updconfig",	N_("Config. al actualizar"),	9, "keep|new", N_("conservar la mía|poner la nueva"), "keep", TRUE},
	// la Pi: reiniciar, apagar (con la tarjeta cerrada) y lo de la R al
	// arrancar sin tener que arrancar con ella
	{"_reboot",	N_("Reiniciar la Pi"),		9, "*accion", N_("ENTER: reiniciar"),		"",	TRUE},
	{"_poweroff",	N_("Apagar la Pi"),		9, "*accion", N_("ENTER: apagar"),		"",	TRUE},
	{"_safehdmi",	N_("Imagen segura"),		9, "*accion", N_("ENTER: reiniciar"),		"",	TRUE},
	{"_factory",	N_("Config. de fábrica"),	9, "*accion", N_("ENTER: volver"),	"",	TRUE}
};

#define NUM_SETTINGS	(sizeof Settings / sizeof Settings[0])
static_assert (NUM_SETTINGS <= SETTINGS_MAX, "SETTINGS_MAX se queda corto");

// n-ésimo elemento de una lista "a|b|c" (copiado en pOut)
static boolean GetItem (const char *pList, unsigned n, char *pOut, unsigned nSize)
{
	const char *p = pList;
	for (unsigned i = 0; i < n; i++)
	{
		while (*p != '\0' && *p != '|')
		{
			p++;
		}
		if (*p == '\0')
		{
			return FALSE;
		}
		p++;
	}
	unsigned k = 0;
	while (*p != '\0' && *p != '|' && k < nSize - 1)
	{
		pOut[k++] = *p++;
	}
	pOut[k] = '\0';
	return TRUE;
}

static int IndexOf (const char *pList, const char *pValue)
{
	char Item[SETTING_VALUE_LEN];
	for (unsigned i = 0; GetItem (pList, i, Item, sizeof Item); i++)
	{
		if (strcasecmp (Item, pValue) == 0)
		{
			return i;
		}
	}
	return -1;
}

CSettings::CSettings (void)
:	m_bMousePresent (FALSE),
	m_bWiFiPresent (TRUE),
	m_bGPIO26Pins (FALSE),
	m_bTV (FALSE),
	m_bComposite (TRUE),
	m_nModelAvailable (~0U),
	m_RunningModel {0},
	m_RunningFrom {0},
	m_bDirty (FALSE)
{
	m_nPads = 0;
	for (unsigned i = 0; i < NUM_SETTINGS; i++)
	{
		strcpy (m_Value[i], Settings[i].pDefault);
	}

	// Los valores de «Modelo», del registro de modelos (en el orden de F7)
	// y los otros (la marca ZX80/ZX81) al final
	static char Values[(ModelCount + OtherModelCount) * 10], Names[(ModelCount + OtherModelCount) * 12];
	Values[0] = Names[0] = '\0';
	for (unsigned i = 0; i < ModelCount + OtherModelCount; i++)
	{
		if (i > 0)
		{
			strcat (Values, "|");
			strcat (Names, "|");
		}
		strcat (Values, i < ModelCount ? ModelList[i].pKey : OtherModelList[i - ModelCount].pKey);
		strcat (Names, i < ModelCount ? ModelList[i].pLabel : OtherModelList[i - ModelCount].pLabel);
	}
	SetValueList ("model", Values, Names);
}

unsigned CSettings::GetPageCount (void)
{
	return sizeof PageTitles / sizeof PageTitles[0];
}

const char *CSettings::GetPageTitle (unsigned nPage)
{
	return nPage < GetPageCount () ? T (PageTitles[nPage]) : "";
}

// Valores que se conocen al arrancar (idiomas de SD:/locales)
void CSettings::SetValueList (const char *pKey, const char *pValues, const char *pNames)
{
	for (unsigned n = 0; n < sizeof Settings / sizeof Settings[0]; n++)
	{
		if (strcmp (Settings[n].pKey, pKey) == 0)
		{
			Settings[n].pValues = pValues;
			Settings[n].pNames = pNames;
		}
	}
}

unsigned CSettings::GetCount (void) const
{
	return NUM_SETTINGS;
}

const TSettingDef &CSettings::GetDef (unsigned nIndex) const
{
	return Settings[nIndex];
}

int CSettings::Find (const char *pKey) const
{
	for (unsigned i = 0; i < NUM_SETTINGS; i++)
	{
		if (strcasecmp (Settings[i].pKey, pKey) == 0)
		{
			return i;
		}
	}
	return -1;
}

boolean CSettings::IsEditable (unsigned nIndex)
{
	return    nIndex < NUM_SETTINGS
	       && (strcmp (Settings[nIndex].pValues, "*ip") == 0 || IsPassword (nIndex) || IsHost (nIndex));
}

// Opción con un nombre de servidor o una IP (ntp=)
boolean CSettings::IsHost (unsigned nIndex)
{
	return nIndex < NUM_SETTINGS && strcmp (Settings[nIndex].pValues, "*host") == 0;
}

// Un nombre de servidor (letras minúsculas, números, punto y guion; sin
// punto ni guion al principio o al final de cada parte) o una IP; vacío vale
// (el de fábrica)
boolean CSettings::IsValidHost (const char *p)
{
	size_t nLen = strlen (p);
	if (nLen == 0)
	{
		return TRUE;
	}
	if (nLen > SETTING_HOST_LEN)
	{
		return FALSE;
	}
	char cPrev = '.';
	for (; *p != '\0'; p++)
	{
		char c = *p;
		boolean bAlnum = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
		if (c == '.')
		{
			if (cPrev == '.' || cPrev == '-')
			{
				return FALSE;
			}
		}
		else if (c == '-')
		{
			if (cPrev == '.')
			{
				return FALSE;
			}
		}
		else if (!bAlnum)
		{
			return FALSE;
		}
		cPrev = c;
	}
	return cPrev != '.' && cPrev != '-';
}

// Opción de texto libre (contraseña): letras minúsculas y números
boolean CSettings::IsConfigTxt (unsigned nIndex)
{
	return    nIndex < NUM_SETTINGS
	       && (   strcmp (Settings[nIndex].pKey, "scaling_kernel") == 0
		   || strcmp (Settings[nIndex].pKey, "hdmi_mode") == 0
		   || strcmp (Settings[nIndex].pKey, "video") == 0);
}

// Un fichero de la SD (autorun=): se ve la ruta; en la Pi, ENTER la quita (se
// elige en el navegador, F2); en la web, se escribe
boolean CSettings::IsFile (unsigned nIndex)
{
	return nIndex < NUM_SETTINGS && strcmp (Settings[nIndex].pValues, "*fichero") == 0;
}

// Una ruta para autorun=, desde la raíz de la SD: puede llevar espacios (en
// cmdline.txt va entonces entre comillas: ver MergeItem), pero no comillas
boolean CSettings::IsValidPath (const char *p)
{
	unsigned n = 0;
	for (; *p != '\0'; p++, n++)
	{
		if ((u8) *p < ' ' || *p == '"' || *p == '\\' || *p == '|' || (u8) *p == 0x7F)
		{
			return FALSE;
		}
	}
	return n < SETTING_VALUE_LEN - 8;
}

boolean CSettings::IsAction (unsigned nIndex)
{
	return nIndex < NUM_SETTINGS && strcmp (Settings[nIndex].pValues, "*accion") == 0;
}

void CSettings::SetActionText (const char *pKey, const char *pText)
{
	int n = Find (pKey);
	if (n >= 0 && IsAction (n))
	{
		strncpy (m_Value[n], pText, SETTING_VALUE_LEN - 1);	// sin marcar cambios
		m_Value[n][SETTING_VALUE_LEN - 1] = '\0';
	}
}

boolean CSettings::IsPassword (unsigned nIndex)
{
	return nIndex < NUM_SETTINGS && strcmp (Settings[nIndex].pValues, "*pass") == 0;
}

// a.b.c.d con cada parte de 0 a 255 (o vacío)
boolean CSettings::IsValidIP (const char *p)
{
	if (*p == '\0')
	{
		return TRUE;
	}
	for (unsigned nPart = 0; nPart < 4; nPart++)
	{
		unsigned nValue = 0, nDigits = 0;
		while (*p >= '0' && *p <= '9')
		{
			nValue = nValue * 10 + (*p++ - '0');
			if (++nDigits > 3)
			{
				return FALSE;
			}
		}
		if (nDigits == 0 || nValue > 255)
		{
			return FALSE;
		}
		if (nPart < 3 && *p++ != '.')
		{
			return FALSE;
		}
	}
	return *p == '\0';
}

const char *CSettings::GetValueName (unsigned nIndex) const
{
	static char Name[128];
	if (IsPassword (nIndex) && m_Value[nIndex][0] != '\0')
	{
		return "********";		// la contraseña no se ve en pantalla
	}
	if (IsPad (nIndex))
	{
		if (strcmp (m_Value[nIndex], "auto") == 0 || m_Value[nIndex][0] == '\0')
		{
			return T (Settings[nIndex].pNames);		// automático
		}
		int nPad = FindPad (m_Value[nIndex]);
		if (nPad >= 0)
		{
			return m_PadName[nPad];
		}
		static char Missing[SETTING_VALUE_LEN + 24];	// guardado, pero no conectado
		strcpy (Missing, m_Value[nIndex]);
		strcat (Missing, T (" (no conectado)"));
		return Missing;
	}
	if (nIndex < NUM_SETTINGS && strcmp (Settings[nIndex].pKey, "_marca") == 0)
	{
		// la marca del modelo elegido (los otros, ZX80/ZX81)
		const TModelInfo *pInfo = FindModel (m_Value[Find ("model")]);
		unsigned nOther = FindOtherModel (m_Value[Find ("model")]);
		return T (ModelFamilyName[ModelRowFamily (pInfo != 0 ? ModelRow[pInfo->Model] : ModelCount + nOther)]);
	}
	if (nIndex < NUM_SETTINGS && strcmp (Settings[nIndex].pKey, "_modelopts") == 0)
	{
		// «ENTER: 48K», o «sin opciones» (la ZX81+)
		const TModelInfo *pInfo = FindModel (m_Value[Find ("model")]);
		unsigned nOther = FindOtherModel (m_Value[Find ("model")]);
		if ((pInfo == 0 && nOther >= OtherModelCount) || !HasModelOptions ())
		{
			return T ("sin opciones");
		}
		snprintf (Name, sizeof Name, T ("ENTER: %s"), pInfo != 0 ? pInfo->pLabel : OtherModelList[nOther].pLabel);
		return Name;
	}
	if (IsEditable (nIndex) || IsAction (nIndex) || IsFile (nIndex))
	{
		return m_Value[nIndex][0] != '\0' ? m_Value[nIndex] : T (Settings[nIndex].pNames);
	}
	if (IsPerModel (nIndex))
	{
		GetItem (T (Settings[nIndex].pNames), GetValueItem (nIndex), Name, sizeof Name);
		return Name;
	}
	int n = IndexOf (Settings[nIndex].pValues, m_Value[nIndex]);
	if (n < 0 || !GetItem (T (Settings[nIndex].pNames), n, Name, sizeof Name))
	{
		return m_Value[nIndex];		// un valor que no está en la lista
	}
	return Name;
}

void CSettings::SetValue (unsigned nIndex, const char *pValue)
{
	if (nIndex >= NUM_SETTINGS)
	{
		return;
	}

	// sinónimos de cmdline.txt (+3, 1 para gpiokbd...)
	int n = IndexOf (Settings[nIndex].pValues, pValue);
	if (n < 0)
	{
		if (strcmp (Settings[nIndex].pKey, "model") == 0)
		{
			const TModelInfo *pInfo = FindModel (pValue);	// (+2a, 48K...)
			if (pInfo != 0)
			{
				pValue = pInfo->pKey;
			}
		}
		else if (strcmp (Settings[nIndex].pKey, "gpiokbd") == 0)
		{
			if (strcmp (pValue, "1") == 0 || strcmp (pValue, "128") == 0)		pValue = "48";
			else if (strcasecmp (pValue, "off") == 0)				pValue = "0";
			else if (   strcasecmp (pValue, "plus2a") == 0 || strcasecmp (pValue, "+3") == 0
				 || strcasecmp (pValue, "+2a") == 0)				pValue = "plus3";
		}
		else if (strncmp (Settings[nIndex].pKey, "rom", 3) == 0)
		{
			// la ROM de por defecto con su nombre (romplus2a=plus2a.rom): es la
			// primera de la lista, "default"
			static const char *Defaults[][2] =
			{
				{"rom48es", "48es.rom"}, {"rom128es", "128es.rom"}, {"rominves", "inves.rom"}, {"romtc2048", "tc2048.rom"}, {"romts2068", "ts2068.rom"}, {"romuk2086", "uk2086.rom"}, {"rompentagon", "pentagon.rom"}, {"romscorpion", "scorpion.rom"},
				{"romplus2", "plus2.rom"}, {"romplus2a", "plus2a.rom"}, {"romplus3", "plus3.rom"},
				{"romif1", "if1.rom"}, {"romtrdos", "trdos.rom"}, {"romgluk", "gluk.rom"}, {"romprof", "profrom.rom"}, {"romgs", "gs.rom"}, {"romesx", "esxmmc.bin"}, {"romsnet", "spectranet.rom"},
			};
			for (unsigned i = 0; i < sizeof Defaults / sizeof Defaults[0]; i++)
			{
				if (   strcmp (Settings[nIndex].pKey, Defaults[i][0]) == 0
				    && strcasecmp (pValue, Defaults[i][1]) == 0)
				{
					pValue = "default";
				}
			}
		}
		else if (strcmp (Settings[nIndex].pKey, "net") == 0 && strcasecmp (pValue, "off") == 0)
		{
			pValue = "0";
		}
		else if (strcmp (Settings[nIndex].pKey, "dst") == 0)
		{
			if (strcasecmp (pValue, "auto") == 0)		pValue = "1";	// (1 = automático)
			else if (strcasecmp (pValue, "off") == 0)	pValue = "0";
			else if (strcasecmp (pValue, "on") == 0)	pValue = "on";	// (ON, On...)
			else if (strcasecmp (pValue, "us") == 0)	pValue = "us";
		}
		else if ((strcmp (Settings[nIndex].pKey, "hdd") == 0 || strcmp (Settings[nIndex].pKey, "samhdd") == 0)
			 && (*pValue == '\0' || strcmp (pValue, "0") == 0))
		{
			pValue = "none";
		}
		else if (strncmp (Settings[nIndex].pKey, "rom", 3) == 0 && *pValue == '\0')
		{
			pValue = "default";
		}
	}

	strncpy (m_Value[nIndex], pValue, SETTING_VALUE_LEN - 1);
	m_Value[nIndex][SETTING_VALUE_LEN - 1] = '\0';
}

void CSettings::SetValue (const char *pKey, const char *pValue)
{
	int n = Find (pKey);
	if (n >= 0)
	{
		SetValue (n, pValue);
		m_bDirty = TRUE;
	}
}

// Los joysticks de los dos jugadores que no pueden ir juntos (como
// CZXKeyboard::CanCombine): el mismo dos veces, o Cursor con Sinclair 1
static boolean JoyConflict (const char *a, const char *b)
{
	if (strcmp (a, "none") == 0 || strcmp (b, "none") == 0)
	{
		return FALSE;
	}
	return    strcmp (a, b) == 0
	       || (strcmp (a, "cursor") == 0 && strcmp (b, "sinclair1") == 0)
	       || (strcmp (a, "sinclair1") == 0 && strcmp (b, "cursor") == 0);
}

// Mandos conectados, para las filas "Mando del jugador": su id (vid:pid)
// y lo que se ve
// El mando conectado que corresponde a un valor de pad1= o pad2=: el mismo
// id (modelo y puerto) o, si no, el único conectado de ese modelo (como en
// padassign.cpp); -1 si no hay
int CSettings::FindPad (const char *pValue) const
{
	unsigned nModel = 0;
	while (pValue[nModel] != '\0' && pValue[nModel] != '@' && pValue[nModel] != '#')
	{
		nModel++;
	}
	// (de antes: «vvvv:pppp», el primero de ese modelo, o «#2», el segundo)
	unsigned nNth =   pValue[nModel] == '#' ? atoi (pValue + nModel + 1)
			: (pValue[nModel] == '\0' && strcmp (pValue, "auto") != 0 ? 1 : 0);
	int nOnly = -1;
	unsigned nSame = 0;
	for (unsigned i = 0; i < m_nPads; i++)
	{
		if (   nNth > 0 && strncmp (pValue, m_PadId[i], nModel) == 0
		    && (m_PadId[i][nModel] == '\0' || m_PadId[i][nModel] == '@') && --nNth == 0)
		{
			return i;
		}
		if (strcmp (pValue, m_PadId[i]) == 0)
		{
			return i;
		}
		if (   nModel > 0 && strncmp (pValue, m_PadId[i], nModel) == 0
		    && (m_PadId[i][nModel] == '\0' || m_PadId[i][nModel] == '@'))
		{
			nOnly = i;
			nSame++;
		}
	}
	return nSame == 1 ? nOnly : -1;
}

void CSettings::ChoosePad (unsigned nIndex, int nPad)
{
	if (!IsPad (nIndex))
	{
		return;
	}
	strcpy (m_Value[nIndex], nPad >= 0 && (unsigned) nPad < m_nPads ? m_PadId[nPad] : "auto");
	m_bDirty = TRUE;
}

void CSettings::SetPads (unsigned nCount, const char Ids[][SETTING_PAD_ID], const char Names[][SETTING_NAME_LEN])
{
	m_nPads = nCount < SETTING_MAX_PADS ? nCount : SETTING_MAX_PADS;
	for (unsigned i = 0; i < m_nPads; i++)
	{
		strcpy (m_PadId[i], Ids[i]);
		strcpy (m_PadName[i], Names[i]);
	}
}

boolean CSettings::IsPad (unsigned nIndex)
{
	return nIndex < NUM_SETTINGS && strcmp (Settings[nIndex].pValues, "*pad") == 0;
}

boolean CSettings::IsPerModel (unsigned nIndex)
{
	return nIndex < NUM_SETTINGS && strcmp (Settings[nIndex].pValues, "*models") == 0;
}

// El modelo elegido, en la máscara de las opciones de cada modelo (0 los
// ZX80/ZX81)
unsigned CSettings::ModelBit (void) const
{
	const TModelInfo *pInfo = FindModel (m_Value[Find ("model")]);
	return pInfo != 0 ? 1U << pInfo->Model : 0;
}

// Los modelos que pueden llevarla («1»)
static TModelCan *PerModelCan (unsigned nIndex)
{
	const char *pKey = Settings[nIndex].pKey;
	return   strcmp (pKey, "beta128") == 0 ? ModelCanBeta
	       : strcmp (pKey, "specdrum") == 0 ? ModelCanSpecDrum
	       : strcmp (pKey, "soundrive") == 0 ? ModelCanSoundrive : ModelCanTurboSound;
}

// Pone o quita el modelo elegido en la lista
void CSettings::SetPerModel (unsigned nIndex, boolean bOn)
{
	unsigned nMask = ModelMaskFromList (m_Value[nIndex], PerModelCan (nIndex));
	nMask = bOn ? nMask | ModelBit () : nMask & ~ModelBit ();
	ModelListFromMask (nMask, m_Value[nIndex], SETTING_VALUE_LEN, PerModelCan (nIndex));
	m_bDirty = TRUE;
}

unsigned CSettings::GetValueCount (unsigned nIndex)
{
	if (nIndex >= NUM_SETTINGS || IsEditable (nIndex) || IsAction (nIndex) || IsFile (nIndex) || IsPad (nIndex))
	{
		return 0;
	}
	if (IsPerModel (nIndex))
	{
		return 2;			// no y sí
	}
	char Item[SETTING_VALUE_LEN];
	unsigned n = 0;
	while (GetItem (Settings[nIndex].pValues, n, Item, sizeof Item))
	{
		n++;
	}
	return n;
}

boolean CSettings::GetValueItemName (unsigned nIndex, unsigned nItem, char *pName, unsigned nSize)
{
	return nIndex < NUM_SETTINGS && GetItem (T (Settings[nIndex].pNames), nItem, pName, nSize);
}

boolean CSettings::IsValueAllowed (unsigned nIndex, unsigned nItem) const
{
	if (IsPerModel (nIndex))
	{
		return nItem < 2;
	}
	char Item[SETTING_VALUE_LEN];
	if (nIndex >= NUM_SETTINGS || !GetItem (Settings[nIndex].pValues, nItem, Item, sizeof Item))
	{
		return FALSE;
	}
	const char *pKey = Settings[nIndex].pKey;
	if (strcmp (pKey, "joystick") == 0 || strcmp (pKey, "joystick2") == 0)
	{
		int nOther = Find (strcmp (pKey, "joystick") == 0 ? "joystick2" : "joystick");
		return nOther < 0 || !JoyConflict (Item, m_Value[nOther]);
	}
	return TRUE;
}

int CSettings::GetValueItem (unsigned nIndex) const
{
	if (IsPerModel (nIndex))
	{
		return (ModelMaskFromList (m_Value[nIndex], PerModelCan (nIndex)) & ModelBit ()) != 0 ? 1 : 0;
	}
	return nIndex < NUM_SETTINGS ? IndexOf (Settings[nIndex].pValues, m_Value[nIndex]) : -1;
}

int CSettings::FindValueItem (unsigned nIndex, const char *pValue) const
{
	return nIndex < NUM_SETTINGS ? IndexOf (Settings[nIndex].pValues, pValue) : -1;
}

void CSettings::ChooseValue (unsigned nIndex, unsigned nItem)
{
	if (IsPerModel (nIndex))
	{
		SetPerModel (nIndex, nItem != 0);
		return;
	}
	char Item[SETTING_VALUE_LEN];
	if (nIndex < NUM_SETTINGS && GetItem (Settings[nIndex].pValues, nItem, Item, sizeof Item))
	{
		strcpy (m_Value[nIndex], Item);
		m_bDirty = TRUE;
	}
}

void CSettings::Step (unsigned nIndex, int nDirection)
{
	if (IsPad (nIndex))
	{
		// "auto" y los mandos conectados (sin repetir el mismo modelo)
		int nCur = FindPad (m_Value[nIndex]);	// -1 = auto
		if (strcmp (m_Value[nIndex], "auto") != 0 && nCur < 0)
		{
			nCur = -1;		// uno que no está: se vuelve a auto
		}
		int nCount = m_nPads + 1;
		int n = (nCur + 1 + nCount + (nDirection < 0 ? -1 : 1)) % nCount - 1;
		strcpy (m_Value[nIndex], n < 0 ? "auto" : m_PadId[n]);
		m_bDirty = TRUE;
		return;
	}
	// «Marca»: la siguiente (o la anterior), con su primer modelo; «Modelo»:
	// solo entre los de su marca
	const char *pStepKey = Settings[nIndex].pKey;
	if (strcmp (pStepKey, "_marca") == 0 || strcmp (pStepKey, "model") == 0)
	{
		StepModel (strcmp (pStepKey, "_marca") == 0, nDirection);
		return;
	}
	if (IsEditable (nIndex) || IsAction (nIndex) || IsFile (nIndex))
	{
		return;				// se escriben (ver CMenu)
	}
	if (IsPerModel (nIndex))
	{
		SetPerModel (nIndex, GetValueItem (nIndex) == 0);	// (solo dos valores)
		return;
	}
	const char *pList = Settings[nIndex].pValues;
	unsigned nCount = 1;
	for (const char *p = pList; *p != '\0'; p++)
	{
		if (*p == '|')
		{
			nCount++;
		}
	}

	int n = IndexOf (pList, m_Value[nIndex]);
	if (n < 0)
	{
		n = 0;
	}
	else
	{
		n = (n + nCount + (nDirection < 0 ? -1 : 1)) % nCount;
	}

	GetItem (pList, n, m_Value[nIndex], SETTING_VALUE_LEN);

	// Joysticks de los jugadores: se saltan las combinaciones que no valen
	const char *pKey = Settings[nIndex].pKey;
	if (strcmp (pKey, "joystick") == 0 || strcmp (pKey, "joystick2") == 0)
	{
		int nOther = Find (strcmp (pKey, "joystick") == 0 ? "joystick2" : "joystick");
		for (unsigned i = 0; i < nCount && nOther >= 0 && JoyConflict (m_Value[nIndex], m_Value[nOther]); i++)
		{
			n = (n + nCount + (nDirection < 0 ? -1 : 1)) % nCount;
			GetItem (pList, n, m_Value[nIndex], SETTING_VALUE_LEN);
		}
	}
	m_bDirty = TRUE;
}

// «clave=valor» para cmdline.txt; con espacios (una ruta de autorun=), el
// valor entre comillas
void CSettings::MergeItem (unsigned nIndex, char *pItem) const
{
	strcpy (pItem, Settings[nIndex].pKey);
	strcat (pItem, strchr (m_Value[nIndex], ' ') != 0 ? "=\"" : "=");
	strcat (pItem, m_Value[nIndex]);
	if (strchr (m_Value[nIndex], ' ') != 0)
	{
		strcat (pItem, "\"");
	}
}

void CSettings::Merge (const char *pOld, char *pOut, unsigned nOutSize) const
{
	boolean Done[NUM_SETTINGS];
	for (unsigned i = 0; i < NUM_SETTINGS; i++)
	{
		Done[i] = FALSE;
	}

	unsigned n = 0;
	pOut[0] = '\0';

	// Opciones que ya están en el fichero, en su orden (solo la 1.ª línea)
	const char *p = pOld;
	for (;;)
	{
		while (*p == ' ' || *p == '\t')
		{
			p++;
		}
		if (*p == '\0' || *p == '\r' || *p == '\n')
		{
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

		char Item[160];
		Item[0] = '\0';
		// kbdfire=, la opción de antes: ya está en tabkey=, winkeys=...
		// (LoadSettings), que se escriben si no son las de por defecto
		if (nName == 7 && strncasecmp (pToken, "kbdfire", 7) == 0)
		{
			continue;
		}
		for (unsigned i = 0; i < NUM_SETTINGS; i++)
		{
			if (   strlen (Settings[i].pKey) == nName
			    && strncasecmp (Settings[i].pKey, pToken, nName) == 0)
			{
				if (!Done[i] && !IsConfigTxt (i))	// (las de config.txt, fuera)
				{
					MergeItem (i, Item);
					Done[i] = TRUE;
				}
				nToken = 0;		// (repetida: se quita)
				break;
			}
		}
		if (nToken > 0 && nToken < sizeof Item)
		{
			memcpy (Item, pToken, nToken);
			Item[nToken] = '\0';
		}

		if (Item[0] != '\0' && n + strlen (Item) + 2 < nOutSize)
		{
			if (n > 0)
			{
				pOut[n++] = ' ';
			}
			strcpy (pOut + n, Item);
			n += strlen (Item);
		}
	}

	// Opciones de la tabla que no estaban y no tienen el valor por defecto
	for (unsigned i = 0; i < NUM_SETTINGS; i++)
	{
		if (Done[i] || IsAction (i) || IsConfigTxt (i) || strcasecmp (m_Value[i], Settings[i].pDefault) == 0)
		{
			continue;
		}
		char Item[160];
		MergeItem (i, Item);
		if (n + strlen (Item) + 2 < nOutSize)
		{
			if (n > 0)
			{
				pOut[n++] = ' ';
			}
			strcpy (pOut + n, Item);
			n += strlen (Item);
		}
	}

	if (n + 1 < nOutSize)
	{
		pOut[n++] = '\n';
	}
	pOut[n] = '\0';
}

void CSettings::StepModel (boolean bBrand, int nDirection)
{
	int nModel = Find ("model");
	const TModelInfo *pInfo = FindModel (m_Value[nModel]);
	unsigned nFamily = ModelRowFamily (pInfo != 0 ? ModelRow[pInfo->Model] : ModelCount + FindOtherModel (m_Value[nModel]));

	if (bBrand)
	{
		// el primero de la marca: de los del registro o, si no tiene, de los otros
		nFamily = (nFamily + ModelFamilyCount + (nDirection < 0 ? -1 : 1)) % ModelFamilyCount;
		for (unsigned i = ModelCount + OtherModelCount; i-- > 0; )
		{
			if (ModelRowFamily (i) == nFamily)
			{
				strcpy (m_Value[nModel], i < ModelCount ? ModelList[i].pKey : OtherModelList[i - ModelCount].pKey);
			}
		}
	}
	else
	{
		// los de la marca, en el orden de F7 (los otros, en la suya)
		const char *Keys[ModelCount + OtherModelCount];
		unsigned nCount = 0;
		int nCurrent = -1;
		for (unsigned i = 0; i < ModelCount; i++)
		{
			if ((unsigned) ModelList[i].Family == nFamily)
			{
				if (pInfo == &ModelList[i])
				{
					nCurrent = (int) nCount;
				}
				Keys[nCount++] = ModelList[i].pKey;
			}
		}
		for (unsigned i = 0; i < OtherModelCount; i++)
		{
			if (OtherModelList[i].Family != (TModelFamily) nFamily)
			{
				continue;
			}
			if (strcasecmp (m_Value[nModel], OtherModelList[i].pKey) == 0)
			{
				nCurrent = (int) nCount;
			}
			Keys[nCount++] = OtherModelList[i].pKey;
		}
		int n = nCurrent < 0 ? 0 : (nCurrent + (int) nCount + (nDirection < 0 ? -1 : 1)) % (int) nCount;
		strcpy (m_Value[nModel], Keys[n]);
	}
	m_bDirty = TRUE;
}

boolean CSettings::HasModelOptions (void) const
{
	for (unsigned i = 0; i < NUM_SETTINGS; i++)
	{
		if (Settings[i].nPage == SETTINGS_MODEL_PAGE && IsApplicable (i))
		{
			return TRUE;
		}
	}
	return FALSE;
}

const char *CSettings::GetModelName (void) const
{
	const TModelInfo *pInfo = FindModel (m_Value[Find ("model")]);
	unsigned nOther = FindOtherModel (m_Value[Find ("model")]);
	return pInfo != 0 ? MachineTiming[pInfo->Model].pName : nOther < OtherModelCount ? T (OtherModelList[nOther].pName) : "";
}

void CSettings::SetRunningModel (const char *pKey, const char *pFrom)
{
	snprintf (m_RunningModel, sizeof m_RunningModel, "%s", pKey);
	snprintf (m_RunningFrom, sizeof m_RunningFrom, "%s", pFrom);
}

const char *CSettings::GetRunningModelName (void) const
{
	int nModel = Find ("model");
	if (nModel < 0 || m_RunningModel[0] == '\0' || strcasecmp (m_RunningModel, m_Value[nModel]) == 0)
	{
		return 0;
	}
	const TModelInfo *pInfo = FindModel (m_RunningModel);
	unsigned nOther = FindOtherModel (m_RunningModel);
	if (pInfo != 0 && pInfo == FindModel (m_Value[nModel]))
	{
		return 0;			// (el mismo con otro nombre: alias)
	}
	return pInfo != 0 ? MachineTiming[pInfo->Model].pName : nOther < OtherModelCount ? T (OtherModelList[nOther].pName) : 0;
}

// Reglas de las opciones que solo se usan con un modelo o con otra opción.
// Se mira lo elegido en la propia configuración (aunque no esté guardado).
boolean CSettings::IsApplicable (unsigned nIndex) const
{
	if (nIndex >= GetCount ())
	{
		return TRUE;
	}

	const char *pKey = GetDef (nIndex).pKey;
	auto Is = [this] (const char *pOther, const char *pValue) -> boolean
	{
		int n = Find (pOther);
		return n >= 0 && strcmp (GetValue (n), pValue) == 0;
	};

	// en una tele cada píxel va en 2 x 2 (CVideo::IsTV): sin scanlines ni
	// escalado entero (con scanlines, «Píxeles iguales» quita el aumento
	// fraccionario que usan cuando el entero se queda pequeño)
	if (strcmp (pKey, "scanlines") == 0 || strcmp (pKey, "intscale") == 0)
	{
		return !m_bTV;
	}

	// la salida de vídeo compuesto, en las Pi que la tienen sin Linux (no la
	// 400, la 5 ni la 500); con ella, lo del HDMI no se usa
	if (strcmp (pKey, "video") == 0)
	{
		return m_bComposite;
	}
	if (strcmp (pKey, "hdmi_mode") == 0 || strcmp (pKey, "refresh") == 0 || strcmp (pKey, "genlock") == 0)
	{
		return Is ("video", "hdmi");
	}

	// «Sin jugar, recargar», solo con el modo kiosco
	if (strcmp (pKey, "kioskidle") == 0)
	{
		return Is ("kiosk", "1");
	}

	// el General Sound, de momento solo en la versión de 64 bits
	if (strcmp (pKey, "gs") == 0 || strcmp (pKey, "romgs") == 0)
	{
		return GS_AVAILABLE;
	}
	// lo que tiene el modelo elegido (MODEL_*; nada con los ZX80/ZX81)
	auto ModelIs = [this] (unsigned nFlag) -> boolean
	{
		const TModelInfo *pInfo = FindModel (m_Value[Find ("model")]);
		return pInfo != 0 && (pInfo->nFlags & nFlag) != 0;
	};

	// el ZX81 y el ZX80 (los de verdad, no la ZX81+ en el 128K) no tienen
	// nada del Spectrum: ni sus periféricos, ni la ULAplus, ni el sonido AY
	boolean bZX81 = Is ("model", "zx81") || Is ("model", "zx80") || Is ("model", "zx80-8k");
	// el Jupiter Ace, lo mismo: nada del Spectrum
	boolean bAce = Is ("model", "ace");
	boolean bSAM = Is ("model", "sam");		// (y el SAM Coupé)
	boolean bNotSpectrum = bZX81 || bAce || bSAM;
	if (strcmp (pKey, "samram") == 0 || strcmp (pKey, "samext") == 0
	    || strcmp (pKey, "samdos") == 0 || strcmp (pKey, "samhdd") == 0
	    || strcmp (pKey, "samsid") == 0 || strcmp (pKey, "samblue") == 0)
	{
		return bSAM;
	}
	if (bSAM && strcmp (pKey, "diskaccel") == 0)
	{
		return TRUE;
	}
	// en las cintas del SAM, ni «Acelerar cargadores» ni «Modo del SAVE»
	if (bSAM && (strcmp (pKey, "tapeaccel") == 0 || strcmp (pKey, "zx81save") == 0))
	{
		return FALSE;
	}
	if (strcmp (pKey, "aceram") == 0 || strcmp (pKey, "acesound") == 0)
	{
		return bAce;
	}
	if (strcmp (pKey, "zx81rom") == 0)
	{
		return bZX81 && !Is ("model", "zx80");	// (el ZX80 de 4K, la suya)
	}
	if (strcmp (pKey, "zx81lowram") == 0 || strcmp (pKey, "zx81ram") == 0)	// (el Chroma lleva su memoria)
	{
		return bZX81 && !Is ("zx81chroma", "1") && (strcmp (pKey, "zx81ram") == 0 || !Is ("zx81chr", "chr128"));
	}
	if (strcmp (pKey, "zx81m1not") == 0)		// con 32K o 48K, sin el QS UDG
	{
		return    bZX81 && (Is ("zx81ram", "32") || Is ("zx81ram", "48") || Is ("zx81chroma", "1"))
		       && !Is ("zx81chr", "qsudg");
	}
	if (strcmp (pKey, "zx81wrx") == 0)
	{
		return bZX81 && !Is ("zx81chr", "chr128");
	}
	if (strcmp (pKey, "zx81save") == 0)	// a la SD: al momento o el de la ROM, escuchado
	{
		return bNotSpectrum && !Is ("savetrap", "0");
	}
	if (strncmp (pKey, "zx81", 4) == 0 && strcmp (pKey, "zx81kbd") != 0)
	{
		return bZX81;			// sus opciones
	}
	if (   bNotSpectrum
	    && (   strcmp (pKey, "ulaplus") == 0 || strcmp (pKey, "aystereo") == 0
		|| strcmp (pKey, "spectranet") == 0 || strcmp (pKey, "divmmc") == 0 || strcmp (pKey, "esxdir") == 0
		|| strcmp (pKey, "lec") == 0 || strcmp (pKey, "if1") == 0 || strcmp (pKey, "multiface") == 0
		|| strcmp (pKey, "zx81kbd") == 0))		// (el de la ZX81+)
	{
		return FALSE;
	}
	// el «Error de brillo», en el Inves
	if (strcmp (pKey, "ulaplus") == 0)
	{
		return !ModelIs (MODEL_TIMEX | MODEL_SPEC256);	// los Timex llevan otro chip; Spec256, sus colores
	}
	if (strcmp (pKey, "invesbright") == 0)
	{
		return ModelIs (MODEL_INVES);
	}
	// los periféricos que dependen de la ROM del Spectrum, no con la del 2068
	// (la divMMC, sí: con la esxDOS del TC2068)
	if (   strcmp (pKey, "spectranet") == 0
	    || strcmp (pKey, "lec") == 0 || strcmp (pKey, "if1") == 0 || strcmp (pKey, "multiface") == 0)
	{
		return !ModelIs (MODEL_DOCK) || Is ("spectrumcart", "1");
	}
	if (strcmp (pKey, "spectrumcart") == 0)
	{
		return ModelIs (MODEL_DOCK);
	}
	if (strncmp (pKey, "spec256", 7) == 0)
	{
		return ModelIs (MODEL_SPEC256);
	}
	// los Timex cargan en silencio (el SCLD no mezcla la cinta con el altavoz)
	if (strcmp (pKey, "tapesound") == 0)
	{
		return !ModelIs (MODEL_TIMEX);
	}
	// la ROM de cada modelo, en sus opciones (el 16K usa la del 48K), y la
	// versión de la ROM del +2A y el +3
	for (unsigned i = 0; i < ModelCount; i++)
	{
		const char *pVersionKey = ModelROMVersionOption (ModelList[i].Model);
		if (   (ModelList[i].pROMOption != 0 && strcmp (pKey, ModelList[i].pROMOption) == 0)
		    || (pVersionKey != 0 && strcmp (pKey, pVersionKey) == 0))
		{
			const TModelInfo *pInfo = FindModel (m_Value[Find ("model")]);
			TModel Model = pInfo == 0 ? ModelCount : ModelROMOwner (pInfo->Model);
			return Model == ModelList[i].Model;
		}
	}
	// «Opciones del modelo», si el modelo tiene alguna
	if (strcmp (pKey, "_modelopts") == 0)
	{
		return HasModelOptions ();
	}
	// la sensibilidad del ratón, con un ratón USB que se use como Kempston
	// Mouse (no si el Kempston es el de un joystick)
	if (strcmp (pKey, "mousesens") == 0)
	{
		return m_bMousePresent && (   Is ("model", "sam")	// (el SAM tiene el suyo)
					   || (!Is ("joystick", "kempston") && !Is ("joystick2", "kempston")));
	}
	// el teclado por GPIO no se puede montar en el conector de 26 pines
	// (Pi 1 A y B): sale en gris, en «ninguno»
	if (strcmp (pKey, "gpiokbd") == 0)
	{
		return !m_bGPIO26Pins;
	}
	// la red WiFi y su país, en los modelos con WiFi
	if (strcmp (pKey, "_wifinet") == 0 || strcmp (pKey, "_wificountry") == 0)
	{
		return m_bWiFiPresent;
	}
	// el teclado Issue 2/3 solo cambia algo en el 16K y el 48K
	if (strcmp (pKey, "issue") == 0)
	{
		return ModelIs (MODEL_48K);
	}
	// la interfaz AY: en los 16K, 48K, 48ES, TK90X y TK95 (no en el Inves ni
	// los Timex)
	if (strcmp (pKey, "ay48") == 0)
	{
		return ModelIs (MODEL_48K | MODEL_TK) && !ModelIs (MODEL_SPEC256);	// (el Spec256 ya lo lleva)
	}
	// el efecto nieve, en el 16K, 48K, 128K y +2 (no en los +2A/+3 ni los TK)
	if (strcmp (pKey, "snow") == 0)
	{
		return ModelIs (MODEL_SNOW);
	}
	// la INT temprana o tardía, en los 128K y el +2 gris
	if (strcmp (pKey, "ulatiming") == 0)
	{
		return ModelIs (MODEL_INTTIMING);
	}
	// idioma y disco duro del +3e
	if (strcmp (pKey, "p3elang") == 0 || strcmp (pKey, "hdd") == 0)
	{
		return ModelIs (MODEL_ZXMMC);
	}
	// la aceleración de cargadores no actúa en la carga real
	if (strcmp (pKey, "tapeaccel") == 0)
	{
		return !Is ("tape", "normal");
	}
	// el formato de SAVE solo importa si SAVE va a la SD
	if (strcmp (pKey, "savefmt") == 0 && bNotSpectrum)
	{
		return FALSE;			// (el ZX80/ZX81 graba siempre en .P o .O; el Ace, en su .tap)
	}
	if (strcmp (pKey, "savefmt") == 0)
	{
		return Is ("savetrap", "1");
	}
	// sonido por el GPIO12: solo con la salida PWM, en las Pi 1 a 3 (en la 4 el
	// PWM del jack no llega al conector; en la 5 el PWM ya sale por el GPIO12 y
	// el GPIO13) y sin el teclado del +2A/+3, que usa el GPIO12 como fila. Ver
	// GPIO.md.
	if (strcmp (pKey, "gpioaudio") == 0)
	{
#if RASPPI <= 3
		return Is ("sounddev", "sndpwm") && !Is ("gpiokbd", "plus3");
#else
		return FALSE;
#endif
	}
	// pulsador de reset: con el teclado del +2A/+3 va en el GPIO14, que es de
	// la salida MIDI si midi=gpio14
	if (strcmp (pKey, "resetbtn") == 0)
	{
		return !(Is ("gpiokbd", "plus3") && Is ("midi", "gpio14"));
	}
	// red: con la IP automática (DHCP) no se usan máscara, puerta ni DNS
	if (strcmp (pKey, "mask") == 0 || strcmp (pKey, "gw") == 0 || strcmp (pKey, "dns") == 0)
	{
		return !Is ("ip", "") && !Is ("net", "0");
	}
	if (   strcmp (pKey, "ip") == 0 || strcmp (pKey, "tz") == 0 || strcmp (pKey, "dst") == 0
	    || strcmp (pKey, "tlsverify") == 0)
	{
		return !Is ("net", "0");
	}
	// casete real
	if (strcmp (pKey, "earinvert") == 0)
	{
		return !Is ("ear", "0");
	}
	if (strcmp (pKey, "earpin") == 0)
	{
		return Is ("ear", "gpio");
	}
	// ULA del TK: con el TK90X o el TK95
	if (strcmp (pKey, "tkula") == 0)
	{
		return ModelIs (MODEL_TK);
	}

	// ROM del TK90X: solo con ese modelo; el idioma, solo con la v3
	if (strcmp (pKey, "tkrom") == 0)
	{
		return Is ("model", "tk90x");
	}
	if (strcmp (pKey, "tklang") == 0)
	{
		return ModelIs (MODEL_TK);
	}
	// la carga turbo, con la ROM v3 del TK90X (los tiempos son los suyos)
	if (strcmp (pKey, "tkturbo") == 0)
	{
		return Is ("model", "tk90x") && Is ("tkrom", "v3");
	}
	// MIDI Out, en los que tienen el conector RS232/MIDI (ModelCanMIDI)
	if (strcmp (pKey, "midi") == 0)
	{
		const TModelInfo *pInfo = FindModel (m_Value[Find ("model")]);
		return Is ("model", "sam") || (pInfo != 0 && ModelCanMIDI (pInfo->Model));
	}
	// las tarjetas de sonido de 8 bits, en sus modelos (ModelCanSpecDrum y
	// ModelCanSoundrive); los puertos del Soundrive, con él puesto
	if (strcmp (pKey, "specdrum") == 0 || strcmp (pKey, "soundrive") == 0)
	{
		const TModelInfo *pInfo = bNotSpectrum ? 0 : FindModel (m_Value[Find ("model")]);
		return    pInfo != 0
		       && (strcmp (pKey, "specdrum") == 0 ? ModelCanSpecDrum (pInfo->Model) : ModelCanSoundrive (pInfo->Model));
	}
	if (strcmp (pKey, "sdmode") == 0)
	{
		int nSD = Find ("soundrive");
		return nSD >= 0 && IsApplicable ((unsigned) nSD) && GetValueItem ((unsigned) nSD) == 1;
	}
	// la TKMEM-128, en el TK90X y el TK95
	if (strcmp (pKey, "tkmem") == 0)
	{
		return ModelIs (MODEL_TK);
	}
	// su pantalla sombra (no original), con ella puesta
	if (strcmp (pKey, "tkshadow") == 0)
	{
		int nMem = Find ("tkmem");
		return ModelIs (MODEL_TK) && nMem >= 0 && GetValueItem ((unsigned) nMem) == 1;
	}

	// el puerto FF del Pentagon (la modificación «puerto #FF»)
	// el arranque con la Gluk, en los Pentagon 512 y 1024
	if (strcmp (pKey, "gluk") == 0)
	{
		return ModelIs (MODEL_P512);
	}
	if (strcmp (pKey, "pentff") == 0)
	{
		return ModelIs (MODEL_PENTAGON);
	}
	// el Covox, en los Pentagon (puerto FB) y el Scorpion (DD)
	if (strcmp (pKey, "covox") == 0)
	{
		return ModelIs (MODEL_PENTAGON | MODEL_SCORPION);
	}
	// el turbo del Pentagon 1024 (bit 4 del EFF7)
	// el Turbo+ y la ProfROM del Scorpion
	if (strcmp (pKey, "scorpturbo") == 0 || strcmp (pKey, "scorpprof") == 0 || strcmp (pKey, "smuc") == 0)
	{
		return ModelIs (MODEL_SCORPION);
	}
	if (strcmp (pKey, "pentturbo") == 0)
	{
		return ModelIs (MODEL_P1024);
	}
	// TurboSound: con el AY en los puertos del 128K (el de serie o la
	// interfaz AY); no en los Timex (el del 2068 va en F5 y F6) ni el ZX81
	// TurboSound FM: con la TurboSound puesta en ese modelo
	if (strcmp (pKey, "tsfm") == 0)
	{
#if RASPPI == 1
		// en la Pi 1 y la Zero, con Spec256 no cabe (bench=2: 3,7 ms por
		// cuadro, encima de los 15 del juego con los colores)
		if (ModelIs (MODEL_SPEC256))
		{
			return FALSE;
		}
#endif
		int nTS = Find ("turbosound");
		return nTS >= 0 && IsApplicable ((unsigned) nTS) && GetValueItem ((unsigned) nTS) == 1;
	}
	if (strcmp (pKey, "turbosound") == 0)
	{
		if (bNotSpectrum || FindModel (m_Value[Find ("model")]) == 0 || ModelIs (MODEL_TIMEX | MODEL_INVES))
		{
			return FALSE;
		}
		return !ModelIs (MODEL_48K | MODEL_TK) || ModelIs (MODEL_SPEC256) || Is ("ay48", "1");
	}
	// el Beta 128 en los 48K y 128K (como ESPectrum; el Pentagon lo lleva siempre)
	if (strcmp (pKey, "beta128") == 0)
	{
		const TModelInfo *pInfo = bNotSpectrum ? 0 : FindModel (m_Value[Find ("model")]);
		return pInfo != 0 && ModelCanBeta (pInfo->Model);
	}
	// acelerar disquetes, en los modelos con disquetera (+3, +3e y Pentagon)
	// y con el Beta 128 puesto
	if (strcmp (pKey, "diskaccel") == 0)
	{
		int nBeta = Find ("beta128");
		return    ModelIs (MODEL_DISK | MODEL_PENTAGON | MODEL_SCORPION)	// (el de los rusos: el Beta 128)
		       || (nBeta >= 0 && IsApplicable ((unsigned) nBeta) && GetValueItem ((unsigned) nBeta) == 1);
	}

	// negro puro: solo cambia la paleta del 16K/48K (la de los demás ya lo es)
	if (strcmp (pKey, "pureblack") == 0)
	{
		return ModelIs (MODEL_48K);
	}
	// contraseña de la web: solo con la web y la red
	if (strcmp (pKey, "webpass") == 0 || strcmp (pKey, "webprotect") == 0)
	{
		return !Is ("web", "0") && !Is ("net", "0");
	}
	if (strcmp (pKey, "web") == 0)
	{
		return !Is ("net", "0");
	}
	// editar por la web: con la web completa (en solo lectura, solo se ve)
	// el registro solo se mira: también con la web en solo lectura
	if (strcmp (pKey, "weblog") == 0 || strcmp (pKey, "debugweb") == 0)
	{
		return !Is ("web", "0") && !Is ("net", "0");
	}
	if (strcmp (pKey, "webedit") == 0 || strcmp (pKey, "webconfig") == 0)
	{
		return !Is ("web", "0") && !Is ("web", "ro") && !Is ("net", "0");
	}
	// carpeta de esxDOS: solo con la divMMC
	if (strcmp (pKey, "esxdir") == 0)
	{
		return !Is ("divmmc", "0");
	}

	return TRUE;
}

////////////////////////////////////////////////////////////////////////////////
// Configuración desde la página web

boolean CSettings::IsWebRow (unsigned nIndex)
{
	return    nIndex < NUM_SETTINGS && !IsAction (nIndex)
	       && strcmp (Settings[nIndex].pKey, "_marca") != 0;
}

// Lo de la propia web (y su contraseña): desde ella no se puede quitar la
// protección ni dejarla abierta, solo en la Pi
boolean CSettings::IsWebLocked (unsigned nIndex)
{
	static const char *Keys[] = {"web", "webpass", "webprotect", "webedit", "webconfig", "weblog", "debugweb"};
	for (unsigned i = 0; nIndex < NUM_SETTINGS && i < sizeof Keys / sizeof Keys[0]; i++)
	{
		if (strcmp (Settings[nIndex].pKey, Keys[i]) == 0)
		{
			return TRUE;
		}
	}
	return FALSE;
}

// Los modelos de la lista de la web: los de ModelList y luego los otros, con
// su ROM (o el elegido, aunque no la tenga)
static unsigned WebModelCount (void)
{
	return ModelCount + OtherModelCount;
}

static void WebModel (unsigned nItem, const char **ppKey, const char **ppLabel, unsigned *pFamily)
{
	if (nItem < ModelCount)
	{
		*ppKey = ModelList[nItem].pKey;
		*ppLabel = ModelList[nItem].pLabel;
		*pFamily = (unsigned) ModelList[nItem].Family;
	}
	else
	{
		*ppKey = OtherModelList[nItem - ModelCount].pKey;
		*ppLabel = OtherModelList[nItem - ModelCount].pLabel;
		*pFamily = (unsigned) OtherModelList[nItem - ModelCount].Family;
	}
}

unsigned CSettings::GetChoiceCount (unsigned nIndex) const
{
	if (nIndex >= NUM_SETTINGS || IsEditable (nIndex) || IsFile (nIndex) || !IsWebRow (nIndex))
	{
		return 0;
	}
	if (IsPad (nIndex))
	{
		// automático, los conectados y el guardado si no está
		boolean bMissing = strcmp (m_Value[nIndex], "auto") != 0 && m_Value[nIndex][0] != '\0'
				 && FindPad (m_Value[nIndex]) < 0;
		return 1 + m_nPads + (bMissing ? 1 : 0);
	}
	if (strcmp (Settings[nIndex].pKey, "model") == 0)
	{
		return WebModelCount ();
	}
	unsigned n = GetValueCount (nIndex);
	if (!IsPerModel (nIndex) && GetValueItem (nIndex) < 0 && m_Value[nIndex][0] != '\0')
	{
		n++;				// uno que no está en la lista: se conserva
	}
	return n;
}

boolean CSettings::GetChoice (unsigned nIndex, unsigned nItem, char *pValue, unsigned nValueSize,
			      char *pName, unsigned nNameSize, const char **ppGroup) const
{
	*ppGroup = "";
	pValue[0] = '\0';
	pName[0] = '\0';
	if (nIndex >= NUM_SETTINGS || nItem >= GetChoiceCount (nIndex))
	{
		return FALSE;
	}
	if (IsPad (nIndex))
	{
		if (nItem == 0)
		{
			snprintf (pValue, nValueSize, "auto");
			snprintf (pName, nNameSize, "%s", T (Settings[nIndex].pNames));
		}
		else if (nItem - 1 < m_nPads)
		{
			snprintf (pValue, nValueSize, "%s", m_PadId[nItem - 1]);
			snprintf (pName, nNameSize, "%s", m_PadName[nItem - 1]);
		}
		else
		{
			snprintf (pValue, nValueSize, "%s", m_Value[nIndex]);
			snprintf (pName, nNameSize, "%s%s", m_Value[nIndex], T (" (no conectado)"));
		}
		return TRUE;
	}
	if (strcmp (Settings[nIndex].pKey, "model") == 0)
	{
		const char *pKey, *pLabel;
		unsigned nFamily;
		WebModel (nItem, &pKey, &pLabel, &nFamily);
		snprintf (pValue, nValueSize, "%s", pKey);
		snprintf (pName, nNameSize, "%s", pLabel);
		*ppGroup = T (ModelFamilyName[nFamily]);
		return (m_nModelAvailable & (1U << nItem)) != 0 || (int) nItem == GetChoiceSelected (nIndex);
	}
	if (IsPerModel (nIndex))
	{
		snprintf (pValue, nValueSize, "%u", nItem);
		GetValueItemName (nIndex, nItem, pName, nNameSize);
		return TRUE;
	}
	unsigned nCount = GetValueCount (nIndex);
	if (nItem >= nCount)
	{
		snprintf (pValue, nValueSize, "%s", m_Value[nIndex]);	// (el que no está en la lista)
		snprintf (pName, nNameSize, "%s", m_Value[nIndex]);
		return TRUE;
	}
	GetItem (Settings[nIndex].pValues, nItem, pValue, nValueSize);
	if (!GetValueItemName (nIndex, nItem, pName, nNameSize))
	{
		snprintf (pName, nNameSize, "%s", pValue);
	}
	return IsValueAllowed (nIndex, nItem);
}

int CSettings::GetChoiceSelected (unsigned nIndex) const
{
	if (nIndex >= NUM_SETTINGS)
	{
		return -1;
	}
	if (IsPad (nIndex))
	{
		if (strcmp (m_Value[nIndex], "auto") == 0 || m_Value[nIndex][0] == '\0')
		{
			return 0;
		}
		int nPad = FindPad (m_Value[nIndex]);
		if (nPad >= 0 && strcmp (m_PadId[nPad], m_Value[nIndex]) == 0)
		{
			return 1 + nPad;
		}
		return nPad >= 0 ? 1 + nPad : (int) (1 + m_nPads);	// (el de su modelo, o «no conectado»)
	}
	if (strcmp (Settings[nIndex].pKey, "model") == 0)
	{
		for (unsigned i = 0; i < WebModelCount (); i++)
		{
			const char *pKey, *pLabel;
			unsigned nFamily;
			WebModel (i, &pKey, &pLabel, &nFamily);
			if (strcasecmp (pKey, m_Value[nIndex]) == 0)
			{
				return (int) i;
			}
		}
		return -1;
	}
	int n = GetValueItem (nIndex);
	if (n < 0 && !IsPerModel (nIndex) && m_Value[nIndex][0] != '\0')
	{
		n = (int) GetValueCount (nIndex);		// el que no está en la lista
	}
	return n;
}

boolean CSettings::SetFromWeb (unsigned nIndex, const char *pValue)
{
	if (nIndex >= NUM_SETTINGS || !IsWebRow (nIndex) || IsWebLocked (nIndex))
	{
		return FALSE;
	}
	if (IsFile (nIndex))
	{
		// (sin «SD:/» delante: desde la raíz; sin comillas, si se ponen)
		char Path[SETTING_VALUE_LEN];
		CmdLineUnquote (pValue, strlen (pValue), Path, sizeof Path);
		const char *p = strncasecmp (Path, "SD:/", 4) == 0 ? Path + 4 : *Path == '/' ? Path + 1 : Path;
		if (!IsValidPath (p))
		{
			return FALSE;
		}
		SetValue (nIndex, p);
		m_bDirty = TRUE;
		return TRUE;
	}
	if (IsEditable (nIndex))
	{
		boolean bOK;
		if (IsPassword (nIndex))
		{
			unsigned nLen = strlen (pValue);
			bOK = nLen <= 16;
			for (const char *p = pValue; *p != '\0'; p++)
			{
				bOK &= (*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9');
			}
		}
		else
		{
			bOK = *pValue == '\0' || (IsHost (nIndex) ? IsValidHost (pValue) : IsValidIP (pValue));
		}
		if (bOK)
		{
			SetValue (nIndex, pValue);
			m_bDirty = TRUE;
		}
		return bOK;
	}
	// una de las de su lista (que se pueda elegir ahora), o la que ya tiene
	unsigned nCount = GetChoiceCount (nIndex);
	for (unsigned i = 0; i < nCount; i++)
	{
		char Value[SETTING_VALUE_LEN], Name[SETTING_NAME_LEN + 32];
		const char *pGroup;
		boolean bAllowed = GetChoice (nIndex, i, Value, sizeof Value, Name, sizeof Name, &pGroup);
		if (strcmp (Value, pValue) != 0)
		{
			continue;
		}
		if ((int) i == GetChoiceSelected (nIndex))
		{
			return TRUE;			// (sin cambios)
		}
		if (!bAllowed)
		{
			return FALSE;
		}
		if (IsPerModel (nIndex))
		{
			SetPerModel (nIndex, i != 0);
		}
		else
		{
			SetValue (nIndex, Value);
		}
		m_bDirty = TRUE;
		return TRUE;
	}
	return FALSE;
}
