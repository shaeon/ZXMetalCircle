//
// menu.h - Navegador de ficheros y pantalla de ayuda
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _zx_menu_h
#define _zx_menu_h

#include "video.h"
#include "zxkeyboard.h"
#include "tnfsbrowser.h"
#include <circle/types.h>
#include "settings.h"
#include "tape.h"

#define MENU_MAX_ENTRIES	2048
#define MENU_NAME_LEN		256
#define MENU_PATH_LEN		512
#define MENU_STATUS_LINES	10
#define MENU_SYSTEM_LINES	27		// pantalla Sistema (S en la ayuda)
#define MENU_HELP_LINES		23
#define MENU_OPTION_LINES	6
#define MENU_CHOICE_ITEMS	512		// las de un ZIP grande
#define MENU_CHOICE_ROWS	14		// las que caben en pantalla
#define MENU_CHOICE_KEYS	36		// con tecla propia: 1-9, 0 y A-Z

// Unidades de la pantalla de unidades
#define UNIT_TAPE		0
#define UNIT_DISK_A		1
#define UNIT_DISK_B		2
#define UNIT_HARDDISK		3
#define UNIT_CARTRIDGE		4
#define UNIT_MICRODRIVE		5	// 5-12: microdrives 1-8
#define UNIT_DISK_C		13	// C: y D: del Beta 128 (solo con el Pentagon;
#define UNIT_DISK_D		14	// en pantalla, detrás de B:)
#define UNIT_COUNT		15
#define IS_UNIT_DISK(n)		((n) == UNIT_DISK_A || (n) == UNIT_DISK_B || (n) == UNIT_DISK_C || (n) == UNIT_DISK_D)
#define UNIT_DISK_INDEX(n)	((n) <= UNIT_DISK_B ? (n) - UNIT_DISK_A : (n) - UNIT_DISK_C + 2)

enum TMenuResult
{
	MenuResultNone,
	MenuResultClose,
	MenuResultFileSelected,
	MenuResultOpenSettings,		// C en la ayuda: el kernel actualiza y abre la configuración
	MenuResultOpenUnits,		// U en la ayuda: el kernel pone al día las unidades y las abre
	MenuResultSetting,		// se ha cambiado una opción (GetChangedSetting ())
	MenuResultSettingAction,	// ENTER en una fila de acción (GetChangedSetting ())
	MenuResultSaveSettings,		// G en la configuración: guardar en cmdline.txt
	MenuResultReboot,		// R en la configuración: reiniciar la Pi (se pide confirmación)
	MenuResultChoice,		// lista de elección: ENTER (GetChoice ())
	MenuResultChoiceCancel,		// lista de elección: ESC
	MenuResultUnitEject,		// SUPR en la pantalla de unidades (GetSelectedUnit ())
	MenuResultTapeSeek,		// ENTER en el navegador de la cinta (GetSelectedTapeBlock ())
	MenuResultTapeInvert,		// P en el navegador de la cinta: invertir la polaridad
	MenuResultTapeOptions,		// F2 en el navegador de la cinta: copiar, mover, borrar...
	MenuResultTapeLeave,		// ESC, F3 o ENTER con la cinta cambiada (IsTapeLeaveSeek)
	MenuResultInput,		// línea de texto: ENTER (GetInput ())
	MenuResultInputCancel,		// línea de texto: ESC
	MenuResultListKey,		// lista de dos columnas: una tecla (GetListKey (), GetListSelected ())
	MenuResultZXDBSearch,		// navegador: buscar en ZXDB (la línea de la raíz o F3)
	MenuResultOpenPokes,		// P en la ayuda: los pokes del juego (Alt+C)
	MenuResultFileOptions,		// F2 en el navegador: renombrar, borrar... (GetBrowserSelection)
	MenuResultOpenSystem,		// S en la ayuda: la pantalla Sistema ya está abierta (el kernel
					// rellena sus líneas con SetSystemLine)
	MenuResultProgressCancel,	// ESC en la barra de progreso (OpenProgress)
	MenuResultCustomClose		// ESC en una pantalla que pinta el kernel (OpenCustom)
};

// Lo de dentro de una pantalla que pinta el kernel (OpenCustom): desde (x, y),
// nCols columnas y nRows filas de texto
typedef void TMenuCustomDraw (TPixel *pScreen, int x, int y, unsigned nCols, unsigned nRows, void *pParam);

class CMenu : public CTNFSListener
{
public:
	CMenu (CVideo *pVideo);
	~CMenu (void);

	boolean OpenBrowser (void);
	boolean OpenBrowserIn (const char *pDir);	// en esa carpeta (si no existe, donde estaba)
	// Lo elegido en el navegador, para F2: la carpeta (siempre) y el nombre
	// (FALSE si es "..", la línea de ZXDB o de TNFS, o no hay nada)
	boolean GetBrowserSelection (char *pDir, unsigned nDirSize, char *pName, unsigned nNameSize,
				     boolean *pIsDir) const;
	// Vuelta al navegador (tras F2) con pSelect elegido y un aviso arriba
	void ReturnToBrowser (const char *pSelect, const char *pMessage);
	// F2 en el navegador (los cambios en la SD: "Cambios en el navegador")
	void SetFileChanges (boolean bAllowed)	{ m_bFileChanges = bAllowed; }
	// Lo marcado para copiar o mover: una línea encima de las de abajo ("" = nada)
	void SetBrowserClip (const char *pText);

	// Barra de progreso (copiar un fichero): título, dos líneas y "ESC cancelar";
	// ESC da MenuResultProgressCancel (la cierra quien la abrió)
	void OpenProgress (const char *pTitle, const char *pLine1, const char *pLine2);
	void SetProgress (u64 nDone, u64 nTotal);
	void OpenHelp (void);			// ayuda general (F1); ENTER abre el selector
	// ayuda del teclado (Alt+K); del ZX81 si está puesto, con las palabras del
	// 2068 con su ROM
	void OpenKeyHelp (boolean bZX81 = FALSE, boolean b2068 = FALSE, boolean bRealZX81 = FALSE);
	void SetSettings (CSettings *pSettings)	{ m_pSettings = pSettings; }
	void OpenSettings (void);		// configuración (C desde la ayuda)
	void OpenSettingsAt (const char *pKey);	// configuración, en la fila de esa opción
	// La configuración en las opciones del modelo puesto (ESPACIO en F7)
	void OpenModelOptions (void);
	// ESPACIO en F7: elegir el modelo y abrir sus opciones (se lee una vez)
	boolean TakeModelEdit (void)		{ boolean b = m_bModelEdit; m_bModelEdit = FALSE; return b; }
	unsigned GetChangedSetting (void) const	{ return m_nChangedSetting; }

	// Pantalla de unidades (U desde la ayuda, Alt+U): cinta, discos A: y B:,
	// disco duro, cartucho del Interface 2 y microdrives 1-8. ENTER abre el
	// selector solo con los ficheros de esa unidad (lo elegido se devuelve con
	// MenuResultFileSelected y TakeUnitTarget () dice la unidad); SUPR la vacía.
	void OpenUnits (void);
	// Navegador de bloques de la cinta (F3), con nSelect elegido (-1: donde
	// está la cinta) y un aviso arriba
	void OpenTape (const CTape *pTape, int nSelect = -1, const char *pMessage = 0);
	unsigned GetSelectedTapeBlock (void) const	{ return m_nTapeSelected; }
	boolean IsTapeLeaveSeek (void) const	{ return m_bTapeLeaveSeek; }	// salir con ENTER
	// Lo marcado para copiar o mover: una línea encima de las de abajo ("" = nada)
	void SetTapeClip (const char *pText);
	// bFromShortcut: abierta con Alt+U (ESC cierra el menú en lugar de volver a la ayuda)
	void SetUnitsFromShortcut (boolean bFromShortcut)	{ m_bUnitsFromShortcut = bFromShortcut; }
	// Alt+F1: ESC en la configuración cierra el menú en lugar de volver a la ayuda
	void SetSettingsFromShortcut (boolean bFromShortcut)	{ m_bSettingsFromShortcut = bFromShortcut; }
	void SetUnitLine (unsigned nUnit, const char *pName);
	unsigned GetSelectedUnit (void) const	{ return m_nUnitSelected; }
	int TakeUnitTarget (void)		{ int n = m_nUnitTarget; m_nUnitTarget = -1; return n; }
	static boolean IsUnitFile (int nUnit, const char *pName);	// de los de esa unidad

	// Lista para elegir una opción (por ejemplo, el bloque 0x28 de una cinta)
	void OpenChoice (const char *pTitle);
	char ChoiceKey (unsigned nItem) const;
	void SetChoiceItem (unsigned nItem, const char *pText);
	unsigned GetChoice (void) const		{ return m_nChoiceSelected; }
	void SetChoiceSelected (unsigned nItem);
	boolean IsEditing (void) const		{ return m_bEditing; }	// escribiendo en un campo
	// Lista solo informativa (el resultado de una actualización): sin la línea
	// de "ENTER: elegir" de abajo
	void SetChoiceInfo (boolean bInfo)	{ m_bChoiceInfo = bInfo; }
	// La lista de «Mando del jugador» abierta (ENTER en pad1= o pad2=): qué
	// opción (-1 = no está abierta). PickPad: un botón pulsado en ese mando
	// conectado (el n de CSettings::FindPad) lo elige, como con ENTER (después,
	// el kernel aplica la opción: GetChangedSetting)
	int GetPadChoiceSetting (void) const;
	void PickPad (unsigned nPad);
	// Una línea de aviso debajo del título ("" = ninguna); OpenChoice la quita
	void SetChoiceNote (const char *pNote);
	// Las opciones llevan partes de color, como DrawMarked (|verde|, ~amarillo~,
	// ^rojo^); en la elegida no. OpenChoice lo quita.
	void SetChoiceMarked (void)		{ m_bChoiceMarked = TRUE; }

	// Elegir el modelo en dos niveles (F7 y ENTER en "Modelo" de la
	// configuración): primero las familias del registro (machine.h), con sus
	// modelos en una línea ("+N" si no caben); luego los modelos de la
	// familia (una familia de un solo modelo se elige directamente). ESC en
	// los modelos vuelve a las familias. nCurrent: fila del registro
	// (ModelCount + n: OtherModelList, la marca ZX80/ZX81). Al elegir:
	// MenuResultChoice con GetChoice () = la fila; desde la configuración
	// (nSettingIndex >= 0) cambia ese valor y da MenuResultSetting.
	void OpenModelChoice (const char *pTitle, unsigned nCurrent, int nSettingIndex = -1,
			      boolean bModels = FALSE);
	// Bit i: el modelo de la fila i tiene ROM (ModelCount + n: los otros)
	void SetModelAvailable (u32 nMask)	{ m_nModelAvailable = nMask; }

	// Línea de texto (letras, números y espacio): título y dos líneas de
	// explicación; ENTER da MenuResultInput y ESC MenuResultInputCancel
	// pFooter: la línea de abajo (0 = la de Alt+V: "ENTER pulsar...")
	void OpenInput (const char *pTitle, const char *pHelp1, const char *pHelp2, const char *pFooter = 0);
	const char *GetInput (void) const	{ return m_InputBuf; }
	// Línea de texto libre (nombres de fichero): minúsculas, mayúsculas con
	// Mayúsculas o CAPS SHIFT, símbolos con Ctrl o SYMBOL SHIFT (como en el
	// Spectrum: SS+8 '(', SS+0 '_', SS+J '-', SS+M '.'...), cursores, Inicio,
	// Fin, retroceso y SUPR. Empieza con pInitial (UTF-8, como en la SD) y el
	// cursor en nCursor (en bytes, al principio de una letra). Mismos resultados que OpenInput.
	// nMax: lo más largo (0 = lo que quepa)
	void OpenText (const char *pTitle, const char *pHelp1, const char *pHelp2, const char *pFooter,
		       const char *pInitial, unsigned nCursor, unsigned nMax = 0);
	boolean IsTyping (void) const		{ return m_Mode == ModeInput && m_bInputText; }
	// Tras OpenText: es una contraseña. Valen también los símbolos que no
	// pueden ir en un nombre de fichero (SYMBOL SHIFT + B * C ? V / Z : R < T >
	// y, en modo extendido, S | D \) y TAB la oculta o la vuelve a mostrar
	void SetTextPassword (void)		{ m_bInputPassword = TRUE; m_bInputHidden = FALSE; }

	// Lista de dos columnas (nombre y valor), como la configuración: la lleva
	// quien la abre. El menú mueve la selección (cursores, RePág, AvPág,
	// Inicio, Fin) y devuelve MenuResultListKey con ← → ENTER ESC SUPR y las
	// letras; la tecla, en GetListKey (HID).
	void OpenList (const char *pTitle, const char *pHelp1, const char *pHelp2);
	void SetListRow (unsigned nRow, const char *pLabel, const char *pValue);
	void SetListCount (unsigned nCount);
	void SetListTitle (const char *pTitle);
	void SetListNote (const char *pNote);		// una línea encima de la ayuda
	unsigned GetListSelected (void) const		{ return m_nListSelected; }
	void SetListSelected (unsigned nRow);
	u8 GetListKey (void) const			{ return m_nListKey; }
	boolean IsListOpen (void) const			{ return m_Mode == ModeList; }

	// Pantalla que pinta el kernel en cada cuadro (como «Probar mandos»): el
	// menú pone el marco, el título y la línea de abajo. ESC, ENTER o el
	// retroceso dan MenuResultCustomClose; F1 cierra el menú
	void OpenCustom (const char *pTitle, const char *pFooter, TMenuCustomDraw *pDraw, void *pParam);
	boolean IsCustomOpen (void) const		{ return m_Mode == ModeCustom; }
	void Close (void)		{ m_Mode = ModeClosed; }
	boolean IsOpen (void) const	{ return m_Mode != ModeClosed; }

	TMenuResult HandleKey (const TKeyEvent &rEvent);
	void Draw (TPixel *pScreen);

	const char *GetSelectedPath (void) const	{ return m_SelectedPath; }

	// Servidores TNFS (entrada "Internet (TNFS)" en la raíz de la SD)
	void SetRemoteSource (CRemoteSource *pRemote)	{ m_pRemote = pRemote; }
	void OnEntry (const char *pName, boolean bDir) override;	// CTNFSListener

	// Líneas de estado que se muestran en la ayuda (modelo, joystick, cinta...)
	void SetStatusLine (unsigned nLine, const char *pText);
	// Texto con partes marcadas: |valor| en verde, ~aviso~ en amarillo y ^alerta^ en rojo
	void DrawMarked (TPixel *pScreen, int x, int y, const char *pText,
			 u8 nLabel, u8 nValue, u8 nBack, unsigned nMaxCols);

	// Pantalla Sistema (S en la ayuda): líneas del kernel con las mismas marcas
	// que DrawMarked; las que empiezan por # son títulos
	void SetSystemLine (unsigned nLine, const char *pText);
	boolean IsSystemOpen (void) const		{ return m_Mode == ModeSystem; }

	// Fecha y hora actuales ("25/11/2026 15:32"); FALSE si la Pi aún no tiene hora
	static boolean FormatNow (char *pBuffer, unsigned nSize);

	// Líneas de la ayuda general (teclas de función), generadas por el kernel
	void SetHelpLine (unsigned nLine, const char *pText);
	// La ayuda ofrece el reset a TR-DOS (R): con el Pentagon y su Beta 128
	// Unidades C: y D: en la pantalla de unidades (Beta 128 del Pentagon)
	void SetFourDrives (boolean bOn)	{ m_bFourDrives = bOn; }
	void SetSAMDrives (boolean bOn)		{ m_bSAMDrives = bOn; }	// los disquetes, 1 y 2, y el disco duro

	// Lista de todas las teclas (T en la ayuda), por páginas, generada por el
	// kernel: AddKeyListLine (0, título) es el título de un grupo y ("", "")
	// una línea en blanco
	void ClearKeyList (void);
	void AddKeyListPage (const char *pTitle);
	void AddKeyListLine (const char *pKey, const char *pText);

private:
	boolean ReadDirectory (void);
	boolean ReadRemoteDirectory (void);
	boolean IsRemote (void) const;
	void SortEntries (void);
	void EnterSelected (TMenuResult *pResult);
	void GoParent (void);
	void JumpToLetter (char chLetter);
	void EnsureVisible (void);
	unsigned ScrollOffset (unsigned nExtra);

private:
	CVideo *m_pVideo;

	enum TMode { ModeClosed, ModeBrowser, ModeHelp, ModeKeyHelp, ModeSettings, ModeChoice, ModeUnits,
		     ModeAbout, ModeTape, ModeInput, ModeList, ModeKeyList, ModeProgress,
		     ModeSystem, ModeCustom };
	char m_CustomTitle[128];
	char m_CustomFooter[128];
	TMenuCustomDraw *m_pCustomDraw;
	void *m_pCustomParam;
	unsigned SettingsOnPage (unsigned *pIndex, unsigned nMax) const;
	void FixSettingsRow (void);
	TMode m_Mode;
	boolean m_bKeyHelpZX81;		// Alt+K con el ZX81 puesto
	boolean m_bKeyHelp2068;		// Alt+K con la ROM del TC2068/TS2068
	boolean m_bKeyHelpRealZX81;	// Alt+K con el ZX81 de verdad

	struct TEntry
	{
		char Name[MENU_NAME_LEN];
		boolean bDir;
		boolean bRemoteRoot;	// "Internet (TNFS)" en la raíz de la SD
		boolean bZXDB;		// "Buscar en internet (ZXDB)", también en la raíz
		u32 nSize;		// tamaño en bytes (ficheros de la SD)
		u16 nDate, nTime;	// fecha y hora de FatFs (0 = no se sabe)
	};
	CRemoteSource *m_pRemote;

	TEntry *m_pEntries;
	u16 m_Order[MENU_MAX_ENTRIES];
	unsigned m_nEntries;
	unsigned m_nSelected;
	unsigned m_nTop;
	unsigned m_nScrollTick;		// desplazamiento de nombres largos
	unsigned m_nScrollSelected;
	unsigned m_nScrollChoice;	// opción elegida en la lista (para su desplazamiento)
	unsigned m_nScrollSetting;	// fila elegida en la configuración (ídem)
	// ENTER en una opción de muchos valores: su lista (ver HandleKey)
	#define SETTING_LIST_MIN	2	// con más valores que estos (las de sí/no, ENTER las cambia)
	boolean m_bSettingChoice;
	boolean m_bPadChoice;			// esa lista es la de «Mando del jugador» (pad1=, pad2=)

	// el selector de modelo (OpenModelChoice)
	void ModelFamilies (int nSelect = -1);	// nSelect: la marca con la barra (-1: la del modelo)
	void ModelFamily (unsigned nFamily);
	unsigned ModelFamilyRows (unsigned nFamily, unsigned *pRows);
	TMenuResult ModelChosen (int nRow);
	boolean m_bModelChoice;
	int m_nModelFamily;			// -1: las familias
	boolean m_bModelDirect;			// abierto en los modelos de una marca: ESC sale
	boolean m_bModelEdit;			// ESPACIO: elegir y editar (TakeModelEdit)
	unsigned m_nModelCurrent;
	int m_nModelSetting;			// -1: F7
	u32 m_nModelAvailable;
	char m_ModelTitle[120];
	unsigned m_ModelRow[MENU_CHOICE_ITEMS > 32 ? 32 : MENU_CHOICE_ITEMS];	// opción -> fila
	boolean m_bSettingsTitle;	// la barra en el título: las flechas cambian de página
	boolean m_bSettingsPageChoice;	// ENTER en el título: la lista de páginas
	unsigned m_nSettingChoiceIndex;
	unsigned m_nSettingChoiceItems;
	u16 m_SettingChoiceItem[MENU_CHOICE_ITEMS];	// opción de la lista -> valor

	char m_CurrentDir[MENU_PATH_LEN];
	char m_SelectedPath[MENU_PATH_LEN];
	char m_Error[128];

	char m_Status[MENU_STATUS_LINES][128];		// con los valores entre |
	char m_System[MENU_SYSTEM_LINES][128];		// pantalla Sistema
	static boolean FormatFileInfo (const TEntry *pEntry, char *pBuffer, unsigned nSize);
	char m_Help[MENU_HELP_LINES][96];
	#define MENU_KEYLIST_PAGES	4
	#define MENU_KEYLIST_LINES	28
	char m_KeyListTitle[MENU_KEYLIST_PAGES][96];
	char m_KeyListKey[MENU_KEYLIST_PAGES][MENU_KEYLIST_LINES][32];	// \x01: título de grupo
	char m_KeyListText[MENU_KEYLIST_PAGES][MENU_KEYLIST_LINES][96];
	unsigned m_nKeyListLines[MENU_KEYLIST_PAGES];
	unsigned m_nKeyListPages;
	unsigned m_nKeyListPage;
	CSettings *m_pSettings;
	unsigned m_nSettingsPage;
	unsigned m_nSettingsRow;
	unsigned m_nModelOptionsRow;	// la fila de «Opciones del modelo» (para volver a ella)
	unsigned m_nChangedSetting;
	char m_ChoiceTitle[96];
	#define MENU_LIST_MAX	40
	#define MENU_LIST_ROWS	13		// las que caben
	char m_ListTitle[128];
	char m_ListHelp[2][96];
	char m_ListNote[96];
	char m_ListLabel[MENU_LIST_MAX][48];
	char m_ListValue[MENU_LIST_MAX][96];
	unsigned m_nListCount;
	unsigned m_nListSelected;
	unsigned m_nListTop;
	u8 m_nListKey;
	char m_InputTitle[96];
	boolean m_bUnitsFromShortcut;	// unidades abiertas con Alt+U
	boolean m_bFourDrives;		// C: y D: en la pantalla de unidades
	boolean m_bSAMDrives;		// el SAM Coupé: los disquetes 1 y 2 y el disco duro
	// Las unidades en el orden de la pantalla (C: y D: tras B:, si están)
	unsigned UnitOrder (unsigned *pOrder) const;
	boolean m_bSettingsFromShortcut;	// configuración abierta con Alt+F1
	char m_InputHelp[2][96];
	char m_InputFooter[96];
	char m_InputBuf[MENU_NAME_LEN];	// lo escrito en la línea de texto
	unsigned m_nInputMax;		// lo más que cabe (19 en OpenInput)
	boolean m_bInputText;		// OpenText: texto libre con cursor
	boolean m_bInputPassword;	// SetTextPassword: más símbolos y TAB
	boolean m_bInputHidden;		// la contraseña, con asteriscos
	unsigned m_nInputCursor;
	boolean m_bFileChanges;		// F2 en el navegador
	char m_BrowserClip[64];		// "Para copiar: juegos/x.tzx"
	u64 m_nProgressDone;
	u64 m_nProgressTotal;
	char m_PendingSelect[MENU_NAME_LEN];	// ReturnToBrowser: el que se elige al volver
	char m_Choice[MENU_CHOICE_ITEMS][100];	// nombres de ZIP de hasta 96
	unsigned m_nChoices;
	unsigned m_nChoiceSelected;
	unsigned m_nChoiceTop;			// la primera que se ve (listas largas)
	boolean m_bChoiceInfo;
	char m_ChoiceNote[96];
	boolean m_bChoiceMarked;
	unsigned ChoiceRows (void) const	{ return m_ChoiceNote[0] != '\0' ? MENU_CHOICE_ROWS - 1 : MENU_CHOICE_ROWS; }
	unsigned m_nAboutTop;		// primera línea visible de los créditos
	char m_UnitName[UNIT_COUNT][MENU_PATH_LEN];
	unsigned m_nUnitSelected;
	int m_nUnitTarget;		// unidad para la que se ha abierto el selector (-1 = ninguna)
	const CTape *m_pTape;		// navegador de la cinta
	unsigned m_nTapeSelected;
	unsigned m_nTapeTop;
	boolean m_bTapeLeaveSeek;
	char m_TapeClip[64];		// "Marcados: bloques 3-4"
	char m_TapeMessage[128];		// aviso arriba (tras una edición)
	boolean m_bEditing;		// escribiendo una opción (IP) de la configuración
	boolean m_bEditBad;		// lo escrito no es una IP válida
	char m_EditBuf[SETTING_HOST_LEN + 1];
};

#endif
