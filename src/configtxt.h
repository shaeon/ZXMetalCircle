//
// configtxt.h - Leer y cambiar una opción de config.txt
//
// config.txt lo lee el firmware de la Raspberry Pi antes de arrancar el
// emulador, así que lo que se cambia aquí se aplica al reiniciar. Vale para
// todos lo de la parte de arriba, antes de la primera sección, y lo de las
// secciones [all]; lo de las demás ([pi4], [pi5]...) es de cada modelo y no
// se toca. Si una opción está más de una vez, el firmware se queda con la
// última.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _zx_configtxt_h
#define _zx_configtxt_h

// El valor de pKey (sin espacios; como mucho nSize - 1 caracteres) que vale
// para todos: el de la última línea de arriba o de [all]; false si no está
// (o está comentada)
bool ConfigTxtGet (const char *pText, const char *pKey, char *pValue, unsigned nSize);

// pText con pKey=pValue: cambia la primera línea de la opción en la parte de
// arriba (el resto del fichero queda igual, con sus finales de línea) o, si
// no está, la añade justo antes de la primera sección (o al final); las
// demás líneas de la opción de arriba y de [all] se quitan. false si no cabe
// en pOut
bool ConfigTxtSet (const char *pText, const char *pKey, const char *pValue, char *pOut, unsigned nOutSize);

// pText sin las líneas de pKey de la parte de arriba y de [all] (todas; las
// comentadas y las de las otras secciones se quedan). false si no cabe en
// pOut
bool ConfigTxtDelete (const char *pText, const char *pKey, char *pOut, unsigned nOutSize);

// «Modo HDMI»: lo que dice pText (0 = no hay config.txt): «safe» con
// hdmi_safe=1; el valor de la opción si hdmi_group y hdmi_mode son de la
// lista (31, 19, 16, 4, 17, 18, 21, 22, 2, 3 de teles; dmt9, dmt16, dmt35 de
// monitores); si no, «auto»
const char *ConfigTxtHDMIMode (const char *pText);

// pText con el modo pMode («auto», sin hdmi_group ni hdmi_mode, o uno de la
// lista) y hdmi_safe=1 si bSafe. false si no cabe en pOut
#define CONFIG_TXT_HDMI_MAX	(16384 + 64)	// lo más grande de pText
bool ConfigTxtSetHDMI (const char *pText, const char *pMode, bool bSafe, char *pOut, unsigned nOutSize);

// «Salida de vídeo»: «hdmi», o el compuesto si pText tiene sdtv_mode (18, 2,
// 16 o 0) con hdmi_ignore_hotplug=1 o enable_tvout=1: «pal», «pali»,
// «ntsc» o «ntsci»
const char *ConfigTxtVideo (const char *pText);

// pText con la salida pVideo: quita sdtv_mode, sdtv_aspect,
// hdmi_ignore_hotplug y enable_tvout y, con compuesto, los vuelve a poner
// (con sdtv_aspect=1); disable_overscan, detrás de ellas (con compuesto,
// =1 si no estaba). Con «hdmi» queda sin nada del compuesto. false si no
// cabe en pOut
bool ConfigTxtSetVideo (const char *pText, const char *pVideo, char *pOut, unsigned nOutSize);

#endif
