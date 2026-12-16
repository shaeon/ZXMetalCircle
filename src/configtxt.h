//
// configtxt.h - Leer y cambiar una opción de config.txt
//
// config.txt lo lee el firmware de la Raspberry Pi antes de arrancar el
// emulador, así que lo que se cambia aquí se aplica al reiniciar. Solo se
// mira la parte de arriba, antes de la primera sección ([pi4], [all]...):
// lo de las secciones es de cada modelo y no se toca.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _zx_configtxt_h
#define _zx_configtxt_h

// El valor de pKey (sin espacios; como mucho nSize - 1 caracteres) en la
// parte de arriba de pText; false si no está (o está comentada)
bool ConfigTxtGet (const char *pText, const char *pKey, char *pValue, unsigned nSize);

// pText con pKey=pValue: cambia la primera línea de la opción en la parte de
// arriba (el resto del fichero queda igual, con sus finales de línea) o, si
// no está, la añade justo antes de la primera sección (o al final). false si
// no cabe en pOut
bool ConfigTxtSet (const char *pText, const char *pKey, const char *pValue, char *pOut, unsigned nOutSize);

// pText sin las líneas de pKey de la parte de arriba (todas; las comentadas
// y las de las secciones se quedan). false si no cabe en pOut
bool ConfigTxtDelete (const char *pText, const char *pKey, char *pOut, unsigned nOutSize);

// «Modo HDMI»: lo que dice pText (0 = no hay config.txt): «safe» con
// hdmi_safe=1; el valor de la opción si hdmi_group y hdmi_mode son de la
// lista (31, 19, 16, 4, 17, 18, 2, 3 de teles; dmt9, dmt16, dmt35 de
// monitores); si no, «auto»
const char *ConfigTxtHDMIMode (const char *pText);

// pText con el modo pMode («auto», sin hdmi_group ni hdmi_mode, o uno de la
// lista) y hdmi_safe=1 si bSafe. false si no cabe en pOut
#define CONFIG_TXT_HDMI_MAX	(16384 + 64)	// lo más grande de pText
bool ConfigTxtSetHDMI (const char *pText, const char *pMode, bool bSafe, char *pOut, unsigned nOutSize);

#endif
