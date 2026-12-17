//
// settings.h - Pantallas de configuración (F1 y luego C)
//
// Tabla de las opciones de cmdline.txt que se pueden cambiar desde el
// emulador, agrupadas en páginas. Cada una tiene su lista de valores; las
// marcadas "en vivo" se aplican al momento y las demás al reiniciar. "Guardar"
// escribe los valores en cmdline.txt, conservando el resto de opciones del
// fichero (hdd=, ip=, logdev=...) y dejando una copia en cmdline.bak.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _zx_settings_h
#define _zx_settings_h

#include <circle/types.h>

struct TSettingDef
{
	const char *pKey;		// nombre en cmdline.txt
	const char *pLabel;		// texto en pantalla
	unsigned nPage;
	const char *pValues;		// valores en cmdline.txt, separados por |
	const char *pNames;		// lo que se ve de cada valor (mismo orden)
	const char *pDefault;
	boolean bLive;			// se aplica al momento (si no, al reiniciar)
};

#define SETTINGS_MAX		170
// Página de las opciones propias del modelo elegido (Issue, nieve, ULA y ROM
// del TK...): no es una página más (RePág/AvPág no llegan), se abre con ENTER
// en «Opciones del modelo» de la página 1 y solo enseña las de ese modelo
#define SETTINGS_MODEL_PAGE	100
#define SETTING_NAME_LEN	32
#define SETTING_VALUE_LEN	128	// (rutas de hdd=; las listas de modelos, turbosound=...)
#define SETTING_HOST_LEN	47	// el nombre de ntp= más largo
#define SETTING_PAD_ID		32	// "045e:028e@1-1.3": el modelo y el puerto USB
#define SETTING_MAX_PADS	4

class CSettings
{
public:
	CSettings (void);

	static unsigned GetPageCount (void);
	static const char *GetPageTitle (unsigned nPage);

	unsigned GetCount (void) const;
	const TSettingDef &GetDef (unsigned nIndex) const;
	int Find (const char *pKey) const;

	const char *GetValue (unsigned nIndex) const	{ return m_Value[nIndex]; }
	const char *GetValueName (unsigned nIndex) const;	// texto en pantalla del valor
	// FALSE si la opción no se usa con lo elegido ahora (por ejemplo, el Issue 2/3
	// en un +3): el menú la pinta en gris, pero se puede cambiar igual
	boolean IsApplicable (unsigned nIndex) const;
	// ¿Tiene el modelo elegido opciones propias? (si no, «Opciones del
	// modelo» sale en gris con «sin opciones»)
	boolean HasModelOptions (void) const;
	void StepModel (boolean bBrand, int nDirection);
	// Nombre del modelo elegido (para el título de sus opciones)
	const char *GetModelName (void) const;

	// La máquina que va ahora (la pone el kernel): al cargar un snapshot, un
	// disco duro… puede no ser la de «Modelo al arrancar», que no cambia sola.
	// pFrom: el fichero que la ha puesto ("" si no se sabe)
	void SetRunningModel (const char *pKey, const char *pFrom);
	// Su nombre (el de F7) si no es la de «Modelo al arrancar»; 0 si lo es
	const char *GetRunningModelName (void) const;
	const char *GetRunningModelFrom (void) const	{ return m_RunningFrom; }
	void SetValue (unsigned nIndex, const char *pValue);
	void SetValue (const char *pKey, const char *pValue);
	void Step (unsigned nIndex, int nDirection);		// siguiente o anterior valor

	// Opciones que se escriben (IP): pValues = "*ip"; pNames = lo que se ve
	// cuando están vacías
	static boolean IsEditable (unsigned nIndex);
	static boolean IsPassword (unsigned nIndex);
	static boolean IsHost (unsigned nIndex);		// ntp=: un nombre o una IP
	// Filas de acción (pValues = "*accion", clave con "_"): no tienen valores,
	// se ejecutan con ENTER y nunca se escriben en cmdline.txt. Lo que se ve
	// a la derecha lo pone el kernel con SetActionText.
	static boolean IsAction (unsigned nIndex);
	// Una ruta de la SD (pValues = "*fichero": autorun=); se elige en el
	// navegador y en la Pi ENTER la quita; en la web se escribe
	static boolean IsFile (unsigned nIndex);
	static boolean IsValidPath (const char *p);
	// Opciones que van en config.txt (las lee el firmware al arrancar), no
	// en cmdline.txt: scaling_kernel=. Las lee y las escribe el kernel
	static boolean IsConfigTxt (unsigned nIndex);
	// Filas de mando (pValues = "*pad"): "auto" o el id (vid:pid) de un mando;
	// las flechas pasan por los conectados, que pone el kernel con SetPads
	static boolean IsPad (unsigned nIndex);
	// Filas de cada modelo (pValues = "*models", turbosound=): no o sí para
	// el modelo elegido; el valor es la lista de los que la tienen
	// (ModelMaskFromList)
	static boolean IsPerModel (unsigned nIndex);

	// Lista de valores de una opción (ENTER en las filas de muchos valores):
	// cuántos hay, el nombre en pantalla de cada uno, si se puede elegir
	// (joysticks: no el del otro jugador), cuál está puesto y elegir uno
	static unsigned GetValueCount (unsigned nIndex);
	static boolean GetValueItemName (unsigned nIndex, unsigned nItem, char *pName, unsigned nSize);
	boolean IsValueAllowed (unsigned nIndex, unsigned nItem) const;
	int GetValueItem (unsigned nIndex) const;
	void ChooseValue (unsigned nIndex, unsigned nItem);
	int FindValueItem (unsigned nIndex, const char *pValue) const;	// -1 si no está
	void SetPads (unsigned nCount, const char Ids[][SETTING_PAD_ID], const char Names[][SETTING_NAME_LEN]);
	int FindPad (const char *pValue) const;	// el conectado de un valor de pad1=/pad2=, o -1
	unsigned GetPadCount (void) const			{ return m_nPads; }
	const char *GetPadName (unsigned nPad) const		{ return m_PadName[nPad]; }
	void ChoosePad (unsigned nIndex, int nPad);	// pad1=/pad2=: ese mando conectado (-1 = auto)
	void SetActionText (const char *pKey, const char *pText);
	static boolean IsValidIP (const char *p);
	static boolean IsValidHost (const char *p);

	// Cambia la lista de valores de una opción (los idiomas, al arrancar)
	static void SetValueList (const char *pKey, const char *pValues, const char *pNames);

	// Configuración desde la página web: las filas que salen (ni acciones
	// ni «Marca»: el modelo va en una lista con todos), las que solo se
	// cambian en la Pi (las de la web), y los valores de cada una
	static boolean IsWebRow (unsigned nIndex);
	static boolean IsWebLocked (unsigned nIndex);
	unsigned GetChoiceCount (unsigned nIndex) const;
	// La opción nItem: su valor (el de cmdline.txt), lo que se ve y su grupo
	// (la marca del modelo; "" si no hay). FALSE si ahora no se puede elegir
	// (el joystick del otro jugador, un modelo sin su ROM)
	boolean GetChoice (unsigned nIndex, unsigned nItem, char *pValue, unsigned nValueSize,
			   char *pName, unsigned nNameSize, const char **ppGroup) const;
	int GetChoiceSelected (unsigned nIndex) const;		// -1 si ninguna
	// Pone un valor que llega de la web, comprobado: TRUE si vale (y lo pone)
	boolean SetFromWeb (unsigned nIndex, const char *pValue);
	void SetModelAvailable (unsigned nMask)		{ m_nModelAvailable = nMask; }

	boolean IsDirty (void) const			{ return m_bDirty; }
	void SetMousePresent (boolean bPresent)		{ m_bMousePresent = bPresent; }	// para IsApplicable
	void SetWiFiPresent (boolean bPresent)		{ m_bWiFiPresent = bPresent; }	// ídem
	void SetGPIO26Pins (boolean b26)		{ m_bGPIO26Pins = b26; }	// ídem
	void SetTV (boolean bTV)			{ m_bTV = bTV; }		// compuesto o 576p/480p
	void SetComposite (boolean bComposite)		{ m_bComposite = bComposite; }	// la Pi tiene compuesto
	void ClearDirty (void)				{ m_bDirty = FALSE; }

	// Línea nueva de cmdline.txt a partir de la que hay (pOld): cambia o
	// añade las opciones de la tabla y conserva todo lo demás.
	void Merge (const char *pOld, char *pOut, unsigned nOutSize) const;
	void MergeItem (unsigned nIndex, char *pItem) const;	// clave=valor (con espacios, entre comillas)

private:
	char m_PadId[SETTING_MAX_PADS][SETTING_PAD_ID];	// mandos conectados
	char m_PadName[SETTING_MAX_PADS][SETTING_NAME_LEN];
	unsigned m_nPads;
	boolean m_bMousePresent;
	boolean m_bWiFiPresent;
	boolean m_bGPIO26Pins;		// Pi 1 A/B: sin teclado por GPIO
	boolean m_bTV;			// una tele (CVideo::IsTV): sin scanlines ni escalado entero
	boolean m_bComposite;		// la Pi tiene vídeo compuesto (no la 400, la 5 ni la 500)
	unsigned m_nModelAvailable;	// los modelos con su ROM (bit i: ModelList; luego OtherModelList)
	char m_RunningModel[SETTING_VALUE_LEN];	// la máquina de ahora (SetRunningModel)
	char m_RunningFrom[SETTING_VALUE_LEN];
	char m_Value[SETTINGS_MAX][SETTING_VALUE_LEN];
	boolean m_bDirty;

	unsigned ModelBit (void) const;
	void SetPerModel (unsigned nIndex, boolean bOn);
};

#endif
