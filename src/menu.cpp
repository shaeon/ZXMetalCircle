//
// menu.cpp
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "menu.h"
#include "filetypes.h"
#include "machine.h"		// el registro de modelos (OpenModelChoice)
#include "network.h"		// CNetworkManager::IsNetRunning (la búsqueda en ZXDB)
#include <circle/string.h>
#include "exclusions.h"
#include "version.h"
#include "i18n.h"
#include <fatfs/ff.h>
#include <circle/util.h>
#include <circle/timer.h>
#include <circle/time.h>

#define ROOT_DIR	"SD:/"

// Geometría del panel (en caracteres de 8x8)
#define PANEL_X		1
#define PANEL_Y		1
#define PANEL_COLS	42
#define NOW_COLS	19		// "dd/mm/aaaa hh:mm:ss" (FormatNow)
#define PANEL_ROWS	35
#define LIST_ROW	4
#define LIST_LINES	26	// y una línea libre antes de las de abajo
#define TAPE_LIST_LINES	(PANEL_ROWS - 10)	// filas de bloques en el navegador de la cinta
#define TEXT_COLS	(PANEL_COLS - 2)

static char ToLower (char ch)
{
	return (ch >= 'A' && ch <= 'Z') ? ch - 'A' + 'a' : ch;
}

CMenu::CMenu (CVideo *pVideo)
:	m_pVideo (pVideo),
	m_pCustomDraw (0),
	m_pCustomParam (0),
	m_Mode (ModeClosed),
	m_bKeyHelpZX81 (FALSE),
	m_bKeyHelp2068 (FALSE),
	m_bKeyHelpRealZX81 (FALSE),
	m_pEntries (new TEntry[MENU_MAX_ENTRIES]),
	m_nEntries (0),
	m_nSelected (0),
	m_nTop (0),
	m_nScrollTick (0),
	m_nScrollSelected (0),
	m_nScrollChoice (0),
	m_nScrollSetting (0)
{
	m_pSettings = 0;
	m_nSettingsPage = 0;
	m_nSettingsRow = 0;
	m_nModelOptionsRow = 0;
	m_nChangedSetting = 0;
	m_nChoices = 0;
	m_nChoiceTop = 0;
	m_bChoiceInfo = FALSE;
	m_ChoiceNote[0] = '\0';
	m_bChoiceMarked = FALSE;
	m_nListCount = 0;
	m_nListSelected = 0;
	m_nListTop = 0;
	m_nListKey = 0;
	m_bSettingChoice = FALSE;
	m_bPadChoice = FALSE;
	m_bSettingsTitle = FALSE;
	m_bModelChoice = FALSE;
	m_nModelFamily = -1;
	m_bModelDirect = FALSE;
	m_bModelEdit = FALSE;
	m_nModelCurrent = 0;
	m_nModelSetting = -1;
	m_nModelAvailable = ~0U;
	m_ModelTitle[0] = '\0';
	m_bSettingsPageChoice = FALSE;
	m_nSettingChoiceIndex = 0;
	m_nSettingChoiceItems = 0;
	m_InputFooter[0] = '\0';
	m_ListTitle[0] = m_ListNote[0] = '\0';
	m_ListHelp[0][0] = m_ListHelp[1][0] = '\0';
	m_nChoiceSelected = 0;
	m_ChoiceTitle[0] = '\0';
	m_InputTitle[0] = m_InputHelp[0][0] = m_InputHelp[1][0] = m_InputBuf[0] = '\0';
	m_nInputMax = 19;
	m_bInputText = FALSE;
	m_bInputPassword = m_bInputHidden = FALSE;
	m_nInputCursor = 0;
	m_bFileChanges = TRUE;
	m_PendingSelect[0] = '\0';
	m_BrowserClip[0] = '\0';
	m_nProgressDone = m_nProgressTotal = 0;
	m_bUnitsFromShortcut = FALSE;
	m_bFourDrives = FALSE;
	m_bSAMDrives = FALSE;
	m_bSettingsFromShortcut = FALSE;
	m_nAboutTop = 0;
	m_nKeyListPages = 0;
	m_nKeyListPage = 0;
	m_nUnitSelected = 0;
	m_nUnitTarget = -1;
	m_pTape = 0;
	m_nTapeSelected = 0;
	m_nTapeTop = 0;
	m_bTapeLeaveSeek = FALSE;
	m_TapeClip[0] = m_TapeMessage[0] = '\0';
	m_bEditing = FALSE;
	m_bEditBad = FALSE;
	m_EditBuf[0] = '\0';
	memset (m_UnitName, 0, sizeof m_UnitName);
	m_pRemote = 0;
	strcpy (m_CurrentDir, ROOT_DIR);
	m_SelectedPath[0] = '\0';
	m_Error[0] = '\0';
	memset (m_Status, 0, sizeof m_Status);
	memset (m_System, 0, sizeof m_System);
	memset (m_Help, 0, sizeof m_Help);
}

CMenu::~CMenu (void)
{
	delete [] m_pEntries;
	m_pEntries = 0;
}

// Texto con los valores entre '|' (FAT no lo admite en nombres de fichero,
// así que no puede venir de una cinta o un disco): fuera, nLabel; dentro,
// nValue. Las líneas de estado de la ayuda.
void CMenu::DrawMarked (TPixel *pScreen, int x, int y, const char *pText,
			u8 nLabel, u8 nValue, u8 nBack, unsigned nMaxCols)
{
	char Part[128];
	unsigned nCol = 0;
	char chOpen = '\0';		// marca abierta: | valor, ~ aviso, ^ alerta
	const char *p = pText;
	while (*p != '\0' && nCol < nMaxCols)
	{
		unsigned n = 0;
		while (   p[n] != '\0' && p[n] != '|' && p[n] != '~' && p[n] != '^'
		       && n < sizeof Part - 1)
		{
			Part[n] = p[n];
			n++;
		}
		Part[n] = '\0';
		if (n > 0)
		{
			u8 nColor = chOpen == '|' ? nValue
				  : chOpen == '~' ? COLOR_UI_TITLE
				  : chOpen == '^' ? COLOR_UI_ALERT : nLabel;
			m_pVideo->DrawText (pScreen, x + nCol * 8, y, Part, nColor, nBack, nMaxCols - nCol);
			nCol += UTF8Length (Part);
		}
		p += n;
		if (*p == '|' || *p == '~' || *p == '^')
		{
			chOpen = chOpen == *p ? '\0' : *p;
			p++;
		}
	}
}

void CMenu::SetSystemLine (unsigned nLine, const char *pText)
{
	if (nLine < MENU_SYSTEM_LINES)
	{
		size_t nLen = strnlen (pText, sizeof m_System[nLine] - 1);
		memcpy (m_System[nLine], pText, nLen);
		m_System[nLine][nLen] = '\0';
	}
}

boolean CMenu::FormatNow (char *pBuffer, unsigned nSize)
{
	CTime Time;
	Time.Set (CTimer::Get ()->GetLocalTime ());
	if (Time.GetYear () < 2024)		// la Pi aún no tiene hora (sin NTP)
	{
		return FALSE;
	}
	CString Text;
	Text.Format ("%02u/%02u/%04u %02u:%02u:%02u", Time.GetMonthDay (), Time.GetMonth (), Time.GetYear (),
		     Time.GetHours (), Time.GetMinutes (), Time.GetSeconds ());
	size_t nLen = strnlen (Text, nSize - 1);
	memcpy (pBuffer, (const char *) Text, nLen);
	pBuffer[nLen] = '\0';
	return TRUE;
}

// "48 KB   23/11/2026 18:02" de un fichero de la SD (FALSE si es una carpeta o no
// se sabe nada de él)
boolean CMenu::FormatFileInfo (const TEntry *pEntry, char *pBuffer, unsigned nSize)
{
	if (pEntry->bDir || (pEntry->nSize == 0 && pEntry->nDate == 0))
	{
		return FALSE;
	}

	CString Text;
	if (pEntry->nSize < 1024)
	{
		Text.Format (T ("%u bytes"), pEntry->nSize);
	}
	else if (pEntry->nSize < 1024 * 1024)
	{
		Text.Format ("%u KB", (pEntry->nSize + 1023) / 1024);
	}
	else
	{
		unsigned nTenths = (unsigned) (((u64) pEntry->nSize * 10 + 512 * 1024) / (1024 * 1024));
		Text.Format ("%u,%u MB", nTenths / 10, nTenths % 10);
	}

	if (pEntry->nDate != 0)
	{
		CString Date;
		Date.Format ("   %02u/%02u/%04u %02u:%02u", pEntry->nDate & 0x1F, (pEntry->nDate >> 5) & 0x0F,
			     (pEntry->nDate >> 9) + 1980, pEntry->nTime >> 11, (pEntry->nTime >> 5) & 0x3F);
		Text.Append (Date);
	}

	size_t nLen = strnlen (Text, nSize - 1);
	memcpy (pBuffer, (const char *) Text, nLen);
	pBuffer[nLen] = '\0';
	return TRUE;
}

void CMenu::SetStatusLine (unsigned nLine, const char *pText)
{
	if (nLine < MENU_STATUS_LINES)
	{
		strncpy (m_Status[nLine], pText, sizeof m_Status[nLine] - 1);
		m_Status[nLine][sizeof m_Status[nLine] - 1] = '\0';
	}
}

// Licencia y créditos (A desde la ayuda)
static const char *AboutLines[] =
{
	N_("Emulador de ZX Spectrum para Raspberry"),
	N_("Pi, sin sistema operativo (bare metal)."),
	"",
	"(c) 2026 Shaeon (Carlos Palmero)",
	"",
	N_("LICENCIA"),
	N_("Es software libre: puedes redistribuirlo"),
	N_("y modificarlo según la Licencia Pública"),
	N_("General de GNU (GPL), versión 3 o"),
	N_("posterior. Se distribuye SIN NINGUNA"),
	N_("GARANTÍA. Texto completo en el fichero"),
	N_("LICENSE y en www.gnu.org/licenses"),
	"",
	N_("AGRADECIMIENTOS"),
	N_("A José Luis Sánchez, por JSpeccy y por"),
	N_("ZXBaremulator, que inspiraron este"),
	N_("proyecto, y por z80cpp, la CPU Z80 que"),
	N_("usa. La ULA, la contención, la"),
	N_("paginación y el AY vienen de JSpeccy."),
	"",
	N_("A René Stange, por la librería Circle,"),
	N_("sobre la que está hecho todo."),
	"",
	N_("Al grupo de RetroWiki, por su ayuda y"),
	N_("por mantener viva la comunidad."),
	"",
	N_("A Jordi (jbinary.itch.io), por sus"),
	N_("consejos sobre el Spectrum."),
	"",
	N_("A Víctor Iborra (EremusOne), por"),
	N_("ESPectrum, el emulador de Spectrum para"),
	N_("ESP32: github.com/EremusOne/ESPectrum"),
	"",
	N_("A Rodolfo Guerra, por las ROM v3 del"),
	N_("TK90X en 17 idiomas y su ayuda con los"),
	N_("TK: sites.google.com/view/rodolfoguerra"),
	"",
	N_("CRÉDITOS"),
	N_("Fuse (P. Kendall, G. Szász y otros):"),
	N_("  Spectranet y RS232 del Interface 1."),
	N_("SpectRusty (Rafal Michalski): ZX Net."),
	N_("MAME (Olivier Galibert): uPD765 del +3."),
	N_("picozx81 (Ian Jordan), sz81 y"),
	N_("  EightyOne: la ULA del ZX81."),
	N_("Pedro Gimeno: el bus del Ace en modo"),
	N_("  2 y jtap2sptap.py (CC0)."),
	N_("SimCoupe (Simon Owen y otros): el SAM"),
	N_("  Coupé. Su ROM, del Dr. Andy Wright;"),
	N_("  la del Atom Lite, de Edwin Blink."),
	N_("reSID (Dag Lem): el SID del SAM."),
	N_("BMC64 (R. Rossi) y BMA800XL (aminch):"),
	N_("  modo HDMI al vuelo en la Pi 5."),
	N_("Spectranet: firmware (c) Dylan Smith."),
	N_("esxDOS (c) Papaya Dezign (uso no"),
	N_("  comercial)."),
	"+3e (c) Garry Lancaster.",
	N_("zxp3 de Kyp y MiST: tarjeta SD."),
	N_("ROMs del Spectrum (c) Amstrad, que"),
	N_("  permite usarlas en emuladores."),
	N_("ROMs del Multiface (c) Romantic Robot."),
	N_("FatFs (ChaN), Mbed TLS, jsmn, ZXInfo y"),
	"  Spectrum Computing (ZXDB).",
	"",
	N_("Más detalles en el README."),
};

#define ABOUT_LINES	(sizeof AboutLines / sizeof AboutLines[0])
#define ABOUT_VISIBLE	(PANEL_ROWS - 7)

void CMenu::OpenTape (const CTape *pTape, int nSelect, const char *pMessage)
{
	m_pTape = pTape;
	unsigned nCount = pTape->GetBlockCount ();
	unsigned nBlock = nSelect >= 0 ? (unsigned) nSelect : pTape->GetBlock ();
	m_nTapeSelected = nBlock < nCount ? nBlock : (nCount > 0 ? nCount - 1 : 0);
	m_nTapeTop = m_nTapeSelected > TAPE_LIST_LINES / 2 ? m_nTapeSelected - TAPE_LIST_LINES / 2 : 0;
	m_bTapeLeaveSeek = FALSE;
	strncpy (m_TapeMessage, pMessage != 0 ? pMessage : "", sizeof m_TapeMessage - 1);
	m_TapeMessage[sizeof m_TapeMessage - 1] = '\0';
	m_Mode = ModeTape;
}

void CMenu::SetTapeClip (const char *pText)
{
	strncpy (m_TapeClip, pText != 0 ? pText : "", sizeof m_TapeClip - 1);
	m_TapeClip[sizeof m_TapeClip - 1] = '\0';
}

// Una línea del navegador de la cinta: número y lo que hay en el bloque
static void FormatTapeBlock (const CTape *pTape, unsigned nBlock, CString *pLine, boolean *pHighlight)
{
	CTape::TBlockInfo Info;
	*pHighlight = FALSE;
	if (!pTape->GetBlockInfo (nBlock, &Info))
	{
		*pLine = "";
		return;
	}

	CString Text;
	switch (Info.Kind)
	{
	case CTape::BlockProgram:	Text.Format (T ("Programa: %s"), Info.Text);			break;
	case CTape::BlockNumArray:	Text.Format (T ("Matriz numérica: %s"), Info.Text);		break;
	case CTape::BlockCharArray:	Text.Format (T ("Matriz de caracteres: %s"), Info.Text);	break;
	case CTape::BlockBytes:		Text.Format (T ("Bytes: %s %u,%u"), Info.Text, Info.nStart, Info.nLength);	break;
	case CTape::BlockScreen:	Text.Format (T ("Pantalla: %s"), Info.Text);			break;
	case CTape::BlockData:
		if (Info.nFlag == 0xFF)	Text.Format (T ("  datos (%u bytes)"), Info.nLength);
		else			Text.Format (T ("  datos, flag %02X (%u bytes)"), Info.nFlag, Info.nLength);
		break;
	case CTape::BlockTurbo:		Text.Format (T ("Turbo (%u bytes)"), Info.nLength);		break;
	case CTape::BlockTone:		Text.Format (T ("Tono (%u pulsos)"), Info.nLength);		break;
	case CTape::BlockPulses:	Text.Format (T ("Pulsos (%u)"), Info.nLength);			break;
	case CTape::BlockPureData:	Text.Format (T ("Datos puros (%u bytes)"), Info.nLength);	break;
	case CTape::BlockDirect:	Text = T ("Grabación directa");				break;
	case CTape::BlockCSW:		Text = T ("Grabación CSW");					break;
	case CTape::BlockGDB:		Text = T ("Datos generalizados");				break;
	case CTape::BlockPause:		Text.Format (T ("Pausa (%u ms)"), Info.nLength);		break;
	case CTape::BlockStop:		Text = T ("PARAR LA CINTA");	*pHighlight = TRUE;		break;
	case CTape::BlockGroup:		Text.Format ("== %s ==", Info.Text);	*pHighlight = TRUE;	break;
	case CTape::BlockGroupEnd:	Text = "==";							break;
	case CTape::BlockJump:		Text.Format (T ("Saltar %d bloques"), Info.nJump);		break;
	case CTape::BlockLoop:		Text.Format (T ("Repetir %u veces"), Info.nLength);		break;
	case CTape::BlockLoopEnd:	Text = T ("Fin de la repetición");				break;
	case CTape::BlockCall:		Text = T ("Secuencia de llamadas");				break;
	case CTape::BlockReturn:	Text = T ("Volver");						break;
	case CTape::BlockSelect:	Text.Format (T ("Elegir (%u opciones)"), Info.nLength);	*pHighlight = TRUE;	break;
	case CTape::BlockStop48K:	// lo que va a pasar con el modelo de ahora
		*pHighlight = pTape->Is48K ();
		Text = pTape->Is48K () ? T ("PARAR LA CINTA (48K)") : T ("Parada de 48K: sigue");
		break;
	case CTape::BlockLevel:		Text = T ("Nivel de la señal");				break;
	case CTape::BlockText:		Text.Format ("\"%s\"", Info.Text);	*pHighlight = TRUE;	break;
	case CTape::BlockArchive:	Text.Format (T ("Información: %s"), Info.Text);		break;
	case CTape::BlockHardware:	Text = T ("Información del hardware");			break;
	case CTape::BlockCustom:	Text.Format (T ("Información: %s"), Info.Text);		break;
	case CTape::BlockGlue:		Text = T ("(unión de ficheros)");				break;
	default:			Text.Format (T ("Bloque %02X desconocido"), Info.nLength);	break;
	}

	pLine->Format ("%3u %s", nBlock + 1, (const char *) Text);
}

unsigned CMenu::UnitOrder (unsigned *pOrder) const
{
	unsigned n = 0;
	if (m_bSAMDrives)
	{
		pOrder[n++] = UNIT_TAPE;
		pOrder[n++] = UNIT_DISK_A;
		pOrder[n++] = UNIT_DISK_B;
		pOrder[n++] = UNIT_HARDDISK;	// el Atom Lite
		return n;
	}
	for (unsigned i = 0; i < UNIT_DISK_C; i++)
	{
		pOrder[n++] = i;
		if (i == UNIT_DISK_B && m_bFourDrives)
		{
			pOrder[n++] = UNIT_DISK_C;
			pOrder[n++] = UNIT_DISK_D;
		}
	}
	return n;
}

void CMenu::OpenUnits (void)
{
	m_nUnitTarget = -1;
	m_Mode = ModeUnits;
}

void CMenu::SetUnitLine (unsigned nUnit, const char *pName)
{
	if (nUnit < UNIT_COUNT)
	{
		strncpy (m_UnitName[nUnit], pName != 0 ? pName : "", MENU_PATH_LEN - 1);
		m_UnitName[nUnit][MENU_PATH_LEN - 1] = '\0';
	}
}

// Tecla de cada opción de una lista de hasta 36: 1-9, 0 para la décima y de
// la A a la Z para las siguientes (0 si no tiene: en las más largas, ninguna)
char CMenu::ChoiceKey (unsigned nItem) const
{
	if (m_nChoices > MENU_CHOICE_KEYS || nItem >= MENU_CHOICE_KEYS)
	{
		return 0;
	}
	return nItem < 9 ? '1' + nItem : nItem == 9 ? '0' : 'A' + nItem - 10;
}

////////////////////////////////////////////////////////////////////////////////
// El selector de modelo (ver menu.h)

// Ancho de la línea de modelos de una familia (lo que queda tras el número y
// el nombre de la familia)
#define MODEL_LINE_WIDTH	24

void CMenu::OpenModelChoice (const char *pTitle, unsigned nCurrent, int nSettingIndex, boolean bModels)
{
	strncpy (m_ModelTitle, pTitle, sizeof m_ModelTitle - 1);
	m_ModelTitle[sizeof m_ModelTitle - 1] = '\0';
	m_nModelCurrent = nCurrent;
	m_nModelSetting = nSettingIndex;
	m_bModelChoice = TRUE;
	m_bModelDirect = bModels;
	if (bModels)
	{
		// «Modelo» en la configuración: directamente los de su marca (0: las
		// marcas)
		ModelFamily (ModelRowFamily (nCurrent));
	}
	else
	{
		ModelFamilies ();
	}
}

// Las filas del registro de los modelos de una marca, en el orden de F7; los
// que no son un Spectrum (la marca ZX80/ZX81 y el Ace) son ModelCount + n,
// detrás de los de su marca
unsigned CMenu::ModelFamilyRows (unsigned nFamily, unsigned *pRows)
{
	unsigned n = 0;
	for (unsigned i = 0; i < ModelCount; i++)
	{
		if (ModelList[i].Family == (TModelFamily) nFamily)
		{
			pRows[n++] = i;
		}
	}
	for (unsigned i = 0; i < OtherModelCount; i++)
	{
		if (OtherModelList[i].Family == (TModelFamily) nFamily)
		{
			pRows[n++] = ModelCount + i;
		}
	}
	return n;
}

static const char *ModelName (unsigned nRow)
{
	return nRow < ModelCount ? MachineTiming[ModelList[nRow].Model].pName
				 : T (OtherModelList[nRow - ModelCount].pName);
}

// Las familias, con sus modelos en verde; la barra, en nSelect (la marca de
// la que se vuelve con ESC o con 0) o, si es -1, en la del modelo puesto.
// Antes, al volver de una marca con ESC, la barra saltaba a la del modelo
// puesto (lo vio Rodolfo Guerra)
void CMenu::ModelFamilies (int nSelect)
{
	m_bModelEdit = FALSE;
	m_nModelFamily = -1;
	OpenChoice (m_ModelTitle);
	SetChoiceMarked ();
	CString Note;
	Note.Format (T ("Ahora: %s"), ModelName (m_nModelCurrent));
	SetChoiceNote (Note);

	unsigned nItem = 0;
	for (unsigned f = 0; f < ModelFamilyCount; f++)
	{
		// sus modelos: los que quepan y "+N" con los que faltan
		unsigned Rows[ModelCount + OtherModelCount];
		unsigned nModels = ModelFamilyRows (f, Rows);
		if (nModels == 0)
		{
			continue;
		}

		CString List;
		unsigned nShown = 0;
		for (unsigned j = 0; j < nModels; j++)
		{
			const char *pLabel = Rows[j] < ModelCount ? ModelList[Rows[j]].pLabel
								  : OtherModelList[Rows[j] - ModelCount].pLabel;
			unsigned nRest = nModels - nShown - 1;
			unsigned nNeed =   List.GetLength () + (nShown > 0 ? 1 : 0) + strlen (pLabel)
					 + (nRest > 0 ? 3 + (nRest > 9) : 0);
			if (nNeed > MODEL_LINE_WIDTH)
			{
				break;
			}
			if (nShown > 0)
			{
				List.Append (" ");
			}
			List.Append (pLabel);
			nShown++;
		}

		// el nombre a 13 caracteres, no bytes («Investrónica» lleva una ó de
		// dos; el Format de Circle no tiene %*s)
		CString Item (T (ModelFamilyName[f]));
		for (unsigned n = UTF8Length (T (ModelFamilyName[f])); n < 13; n++)
		{
			Item.Append (" ");
		}
		CString Models;
		if (nShown < nModels)
		{
			Models.Format (" |%s| ~+%u~", (const char *) List, nModels - nShown);
		}
		else
		{
			Models.Format (" |%s|", (const char *) List);
		}
		Item.Append (Models);
		m_ModelRow[nItem] = f;
		if (  nSelect >= 0
		    ? f == (unsigned) nSelect
		    : ModelRowFamily (m_nModelCurrent) == f)
		{
			SetChoiceItem (nItem, Item);
			SetChoiceSelected (nItem);
		}
		else
		{
			SetChoiceItem (nItem, Item);
		}
		nItem++;
	}
}

// Los modelos de una familia, con el actual marcado y "(falta la ROM)" en rojo
void CMenu::ModelFamily (unsigned nFamily)
{
	m_nModelFamily = (int) nFamily;
	CString Title;
	Title.Format ("%s > %s", m_ModelTitle, T (ModelFamilyName[nFamily]));
	OpenChoice (Title);
	SetChoiceMarked ();

	unsigned Rows[ModelCount + OtherModelCount];
	unsigned nRows = ModelFamilyRows (nFamily, Rows);
	for (unsigned nItem = 0; nItem < nRows; nItem++)
	{
		unsigned i = Rows[nItem];
		const char *pName = ModelName (i);
		if (!(m_nModelAvailable & (1U << i)))
		{
			// si no cabe con el aviso (38 letras tras el número), sin "ZX "
			const char *pMissing = T ("(falta la ROM)");
			if (   UTF8Length (pName) + 1 + UTF8Length (pMissing) > 38
			    && strncmp (pName, "ZX ", 3) == 0)
			{
				pName += 3;
			}
			CString Item (pName);
			Item.Append (" ^");
			Item.Append (pMissing);
			Item.Append ("^");
			SetChoiceItem (nItem, Item);
		}
		else
		{
			SetChoiceItem (nItem, pName);
		}
		m_ModelRow[nItem] = i;
		if (i == m_nModelCurrent)
		{
			SetChoiceSelected (nItem);
		}
	}
}

// Fin del selector: nRow = fila del registro (ModelCount + n: los otros) o -1 (ESC)
TMenuResult CMenu::ModelChosen (int nRow)
{
	m_bModelChoice = FALSE;
	m_nModelFamily = -1;
	m_bModelDirect = FALSE;

	if (m_nModelSetting >= 0)			// desde la configuración
	{
		m_Mode = ModeSettings;
		if (nRow < 0)
		{
			return MenuResultNone;
		}
		int nItem = m_pSettings->FindValueItem ((unsigned) m_nModelSetting,
							nRow < (int) ModelCount ? ModelList[nRow].pKey
										: OtherModelList[nRow - ModelCount].pKey);
		if (nItem < 0)
		{
			return MenuResultNone;
		}
		m_nChangedSetting = (unsigned) m_nModelSetting;
		m_pSettings->ChooseValue ((unsigned) m_nModelSetting, (unsigned) nItem);
		return MenuResultSetting;
	}

	if (nRow < 0)
	{
		return MenuResultChoiceCancel;
	}
	m_nChoiceSelected = (unsigned) nRow;		// F7: GetChoice () da la fila
	return MenuResultChoice;
}

int CMenu::GetPadChoiceSetting (void) const
{
	return m_bPadChoice && m_bSettingChoice && m_Mode == ModeChoice ? (int) m_nSettingChoiceIndex : -1;
}

void CMenu::PickPad (unsigned nPad)
{
	if (GetPadChoiceSetting () < 0)
	{
		return;
	}
	m_bSettingChoice = FALSE;
	m_bPadChoice = FALSE;
	m_Mode = ModeSettings;
	m_nChangedSetting = m_nSettingChoiceIndex;
	m_pSettings->ChoosePad (m_nSettingChoiceIndex, (int) nPad);
}

void CMenu::OpenChoice (const char *pTitle)
{
	m_bPadChoice = FALSE;			// (ENTER en «Mando del jugador» lo pone después)
	m_nScrollTick = 0;			// el nombre elegido, desde el principio
	m_nScrollChoice = 0;
	strncpy (m_ChoiceTitle, pTitle, sizeof m_ChoiceTitle - 1);
	m_ChoiceTitle[sizeof m_ChoiceTitle - 1] = '\0';
	m_nChoices = 0;
	m_nChoiceSelected = 0;
	m_nChoiceTop = 0;
	m_bChoiceInfo = FALSE;
	m_ChoiceNote[0] = '\0';
	m_bChoiceMarked = FALSE;
	m_Mode = ModeChoice;
}

void CMenu::SetChoiceNote (const char *pNote)
{
	strncpy (m_ChoiceNote, pNote != 0 ? pNote : "", sizeof m_ChoiceNote - 1);
	m_ChoiceNote[sizeof m_ChoiceNote - 1] = '\0';
}

void CMenu::OpenInput (const char *pTitle, const char *pHelp1, const char *pHelp2, const char *pFooter)
{
	strncpy (m_InputFooter, pFooter != 0 ? pFooter : "", sizeof m_InputFooter - 1);
	m_InputFooter[sizeof m_InputFooter - 1] = '\0';
	strncpy (m_InputTitle, pTitle, sizeof m_InputTitle - 1);
	m_InputTitle[sizeof m_InputTitle - 1] = '\0';
	strncpy (m_InputHelp[0], pHelp1 != 0 ? pHelp1 : "", sizeof m_InputHelp[0] - 1);
	m_InputHelp[0][sizeof m_InputHelp[0] - 1] = '\0';
	strncpy (m_InputHelp[1], pHelp2 != 0 ? pHelp2 : "", sizeof m_InputHelp[1] - 1);
	m_InputHelp[1][sizeof m_InputHelp[1] - 1] = '\0';
	m_InputBuf[0] = '\0';
	m_nInputMax = 19;		// como siempre: títulos de ZXDB, pokes, teclas...
	m_bInputText = FALSE;
	m_bInputPassword = m_bInputHidden = FALSE;
	m_Mode = ModeInput;
}

void CMenu::OpenText (const char *pTitle, const char *pHelp1, const char *pHelp2, const char *pFooter,
		      const char *pInitial, unsigned nCursor, unsigned nMax)
{
	OpenInput (pTitle, pHelp1, pHelp2, pFooter);
	m_bInputText = TRUE;
	m_nInputMax = nMax > 0 && nMax < sizeof m_InputBuf ? nMax : sizeof m_InputBuf - 1;
	strncpy (m_InputBuf, pInitial != 0 ? pInitial : "", sizeof m_InputBuf - 1);
	m_InputBuf[sizeof m_InputBuf - 1] = '\0';
	unsigned nLen = strlen (m_InputBuf);
	m_nInputCursor = nCursor <= nLen ? nCursor : nLen;
}

// La letra de antes y la de después en un texto UTF-8 (posiciones en bytes)
static unsigned PrevChar (const char *pText, unsigned nPos)
{
	while (nPos > 0)
	{
		nPos--;
		if (((u8) pText[nPos] & 0xC0) != 0x80)
		{
			break;
		}
	}
	return nPos;
}

static unsigned NextChar (const char *pText, unsigned nPos)
{
	if (pText[nPos] == '\0')
	{
		return nPos;
	}
	nPos++;
	while (((u8) pText[nPos] & 0xC0) == 0x80)
	{
		nPos++;
	}
	return nPos;
}

// La letra o el símbolo de una tecla en la línea de texto libre (0 si no es
// para escribir). Con Ctrl o SYMBOL SHIFT, los símbolos de las teclas del
// Spectrum que valen en un nombre de fichero
static char TextChar (u8 nKey, boolean bShift, boolean bSymbol, boolean bPassword)
{
	if (bSymbol && bPassword)
	{
		// los que no valen en un nombre de fichero, pero sí en una contraseña
		static const struct { u8 nKey; char c; } Extra[] =
		{
			{0x05, '*'}, {0x06, '?'}, {0x19, '/'}, {0x1D, ':'}, {0x15, '<'}, {0x17, '>'},	// B C V Z R T
			{0x16, '|'}, {0x07, '\\'}							// S D (modo extendido)
		};
		for (unsigned i = 0; i < sizeof Extra / sizeof Extra[0]; i++)
		{
			if (Extra[i].nKey == nKey)
			{
				return Extra[i].c;
			}
		}
	}
	if (bSymbol)
	{
		static const struct { u8 nKey; char c; } Symbols[] =
		{
			{0x1E, '!'}, {0x1F, '@'}, {0x20, '#'}, {0x21, '$'}, {0x22, '%'},	// 1-5
			{0x23, '&'}, {0x24, '\''}, {0x25, '('}, {0x26, ')'}, {0x27, '_'},	// 6-0
			{0x0D, '-'}, {0x10, '.'}, {0x11, ','}, {0x0E, '+'}, {0x0F, '='},	// J M N K L
			{0x12, ';'}, {0x1C, '['}, {0x18, ']'}, {0x0B, '^'},		// O Y U H
			{0x04, '~'}, {0x09, '{'}, {0x0A, '}'}				// A F G (modo extendido en el 48K)
		};
		for (unsigned i = 0; i < sizeof Symbols / sizeof Symbols[0]; i++)
		{
			if (Symbols[i].nKey == nKey)
			{
				return Symbols[i].c;
			}
		}
		return 0;
	}
	if (nKey >= 0x04 && nKey <= 0x1D)
	{
		return (bShift ? 'A' : 'a') + (nKey - 0x04);
	}
	if (nKey >= 0x1E && nKey <= 0x26)	return '1' + (nKey - 0x1E);
	if (nKey == 0x27)			return '0';
	if (nKey >= 0x59 && nKey <= 0x61)	return '1' + (nKey - 0x59);	// teclado numérico
	if (nKey == 0x62)			return '0';
	if (nKey == HID_KEY_SPACE)		return ' ';
	if (nKey == 0x37 || nKey == 0x63)	return '.';			// punto (y el del teclado numérico)
	if (nKey == 0x2D || nKey == 0x56)	return bShift ? '_' : '-';	// el - de la tecla de al lado del 0 y el numérico
	return 0;
}

static void Copy (char *pDest, const char *pSrc, unsigned nSize)
{
	strncpy (pDest, pSrc != 0 ? pSrc : "", nSize - 1);
	pDest[nSize - 1] = '\0';
}

void CMenu::OpenCustom (const char *pTitle, const char *pFooter, TMenuCustomDraw *pDraw, void *pParam)
{
	strncpy (m_CustomTitle, pTitle, sizeof m_CustomTitle - 1);
	m_CustomTitle[sizeof m_CustomTitle - 1] = '\0';
	strncpy (m_CustomFooter, pFooter, sizeof m_CustomFooter - 1);
	m_CustomFooter[sizeof m_CustomFooter - 1] = '\0';
	m_pCustomDraw = pDraw;
	m_pCustomParam = pParam;
	m_Mode = ModeCustom;
}

void CMenu::OpenList (const char *pTitle, const char *pHelp1, const char *pHelp2)
{
	Copy (m_ListTitle, pTitle, sizeof m_ListTitle);
	Copy (m_ListHelp[0], pHelp1, sizeof m_ListHelp[0]);
	Copy (m_ListHelp[1], pHelp2, sizeof m_ListHelp[1]);
	m_ListNote[0] = '\0';
	m_nListCount = 0;
	m_nListSelected = 0;
	m_nListTop = 0;
	m_nListKey = 0;
	m_Mode = ModeList;
}

void CMenu::SetListTitle (const char *pTitle)	{ Copy (m_ListTitle, pTitle, sizeof m_ListTitle); }
void CMenu::SetListNote (const char *pNote)	{ Copy (m_ListNote, pNote, sizeof m_ListNote); }

void CMenu::SetListRow (unsigned nRow, const char *pLabel, const char *pValue)
{
	if (nRow < MENU_LIST_MAX)
	{
		Copy (m_ListLabel[nRow], pLabel, sizeof m_ListLabel[nRow]);
		Copy (m_ListValue[nRow], pValue, sizeof m_ListValue[nRow]);
	}
}

void CMenu::SetListCount (unsigned nCount)
{
	m_nListCount = nCount < MENU_LIST_MAX ? nCount : MENU_LIST_MAX;
	if (m_nListSelected >= m_nListCount && m_nListCount > 0)
	{
		SetListSelected (m_nListCount - 1);
	}
}

void CMenu::SetListSelected (unsigned nRow)
{
	if (nRow >= m_nListCount)
	{
		return;
	}
	m_nListSelected = nRow;
	if (nRow < m_nListTop)
	{
		m_nListTop = nRow;
	}
	else if (nRow >= m_nListTop + MENU_LIST_ROWS)
	{
		m_nListTop = nRow - MENU_LIST_ROWS + 1;
	}
}

// Elige una opción y mueve la ventana para que se vea (listas largas)
void CMenu::SetChoiceSelected (unsigned nItem)
{
	if (nItem >= m_nChoices)
	{
		return;
	}
	m_nChoiceSelected = nItem;
	if (nItem < m_nChoiceTop)
	{
		m_nChoiceTop = nItem;
	}
	else if (nItem >= m_nChoiceTop + ChoiceRows ())
	{
		m_nChoiceTop = nItem - ChoiceRows () + 1;
	}
}

void CMenu::SetChoiceItem (unsigned nItem, const char *pText)
{
	if (nItem < MENU_CHOICE_ITEMS)
	{
		strncpy (m_Choice[nItem], pText, sizeof m_Choice[nItem] - 1);
		m_Choice[nItem][sizeof m_Choice[nItem] - 1] = '\0';
		if (nItem >= m_nChoices)
		{
			m_nChoices = nItem + 1;
		}
	}
}

void CMenu::OpenSettings (void)
{
	m_bEditing = FALSE;
	m_bSettingsTitle = FALSE;
	if (m_nSettingsPage == SETTINGS_MODEL_PAGE)
	{
		m_nSettingsPage = 0;		// se cerró en las opciones del modelo
		m_nSettingsRow = m_nModelOptionsRow;
	}
	if (m_pSettings != 0)
	{
		m_Mode = ModeSettings;
		FixSettingsRow ();
	}
}

// La configuración en la página y la fila de una opción
void CMenu::OpenSettingsAt (const char *pKey)
{
	OpenSettings ();
	if (m_pSettings == 0)
	{
		return;
	}
	int nIndex = m_pSettings->Find (pKey);
	if (nIndex < 0)
	{
		return;
	}
	m_nSettingsPage = m_pSettings->GetDef (nIndex).nPage;
	m_nSettingsRow = 0;
	unsigned Index[SETTINGS_MAX];
	unsigned nRows = SettingsOnPage (Index, SETTINGS_MAX);
	for (unsigned i = 0; i < nRows; i++)
	{
		if (Index[i] == (unsigned) nIndex)
		{
			m_nSettingsRow = i;
		}
	}
	FixSettingsRow ();
}

// ESPACIO en F7, con el modelo ya puesto: la configuración, en las opciones
// del modelo (como ENTER en «Opciones del modelo»); ESC vuelve a «Máquina»,
// en esa fila
void CMenu::OpenModelOptions (void)
{
	OpenSettings ();
	if (m_pSettings == 0)
	{
		return;
	}
	m_nSettingsPage = 0;
	unsigned Index[SETTINGS_MAX];
	unsigned nRows = SettingsOnPage (Index, SETTINGS_MAX);
	for (unsigned i = 0; i < nRows; i++)
	{
		if (strcmp (m_pSettings->GetDef (Index[i]).pKey, "_modelopts") == 0)
		{
			m_nModelOptionsRow = i;
			m_nSettingsPage = SETTINGS_MODEL_PAGE;
			m_nSettingsRow = 0;
			FixSettingsRow ();
			return;
		}
	}
}

// Si el cursor está en una opción que no se usa (en gris), pasa a la siguiente
// que sí (o a la anterior, si no hay más abajo)
void CMenu::FixSettingsRow (void)
{
	unsigned Index[SETTINGS_MAX];
	unsigned nRows = SettingsOnPage (Index, SETTINGS_MAX);
	if (m_nSettingsRow >= nRows)
	{
		m_nSettingsRow = nRows > 0 ? nRows - 1 : 0;
	}
	if (nRows == 0 || m_pSettings->IsApplicable (Index[m_nSettingsRow]))
	{
		return;
	}
	for (unsigned i = m_nSettingsRow + 1; i < nRows; i++)
	{
		if (m_pSettings->IsApplicable (Index[i]))
		{
			m_nSettingsRow = i;
			return;
		}
	}
	for (unsigned i = m_nSettingsRow; i > 0; i--)
	{
		if (m_pSettings->IsApplicable (Index[i - 1]))
		{
			m_nSettingsRow = i - 1;
			return;
		}
	}
}

// índices (en la tabla de opciones) de las de la página actual
unsigned CMenu::SettingsOnPage (unsigned *pIndex, unsigned nMax) const
{
	unsigned n = 0;
	for (unsigned i = 0; i < m_pSettings->GetCount () && n < nMax; i++)
	{
		if (   m_pSettings->GetDef (i).nPage == m_nSettingsPage
		    && (m_nSettingsPage != SETTINGS_MODEL_PAGE || m_pSettings->IsApplicable (i)))
		{
			pIndex[n++] = i;	// (en la del modelo, solo las del modelo elegido)
		}
	}
	return n;
}

void CMenu::SetHelpLine (unsigned nLine, const char *pText)
{
	if (nLine < MENU_HELP_LINES)
	{
		strncpy (m_Help[nLine], pText, sizeof m_Help[nLine] - 1);
		m_Help[nLine][sizeof m_Help[nLine] - 1] = '\0';
	}
}

boolean CMenu::OpenBrowser (void)
{
	// se vuelve a leer excluir.txt por si ha cambiado (por ejemplo, desde la web)
	if (CExclusions::Get () != 0)
	{
		CExclusions::Get ()->Load ();
	}

	m_Mode = ModeBrowser;
	m_Error[0] = '\0';

	// Se recuerda dónde estaba el cursor (el fichero elegido la última vez y
	// su fila en pantalla) para volver a dejarlo ahí, y no al principio
	char LastName[MENU_NAME_LEN] = "";
	unsigned nLastRow = 0;
	if (m_nEntries > 0 && m_nSelected < m_nEntries)
	{
		const char *pName = m_pEntries[m_Order[m_nSelected]].Name;
		size_t nLen = strnlen (pName, sizeof LastName - 1);
		memcpy (LastName, pName, nLen);
		LastName[nLen] = '\0';
		nLastRow = m_nSelected >= m_nTop ? m_nSelected - m_nTop : 0;
	}
	if (m_PendingSelect[0] != '\0')	// ReturnToBrowser: otro nombre (renombrado, nuevo)
	{
		strcpy (LastName, m_PendingSelect);
		m_PendingSelect[0] = '\0';
	}

	boolean bOK = ReadDirectory ();
	if (bOK)
	{
		for (unsigned i = 0; LastName[0] != '\0' && i < m_nEntries; i++)
		{
			if (strcmp (m_pEntries[m_Order[i]].Name, LastName) == 0)
			{
				m_nSelected = i;
				m_nTop = i >= nLastRow ? i - nLastRow : 0;
				EnsureVisible ();
				break;
			}
		}
	}
	else
	{
		// si el directorio ya no existe, se vuelve a la raíz
		strcpy (m_CurrentDir, ROOT_DIR);
		if (!ReadDirectory ())
		{
			strcpy (m_Error, T ("No se puede leer la tarjeta SD"));
			return FALSE;
		}
	}

	return TRUE;
}

boolean CMenu::OpenBrowserIn (const char *pDir)
{
	DIR Directory;
	if (f_opendir (&Directory, pDir) == FR_OK)
	{
		f_closedir (&Directory);
		strncpy (m_CurrentDir, pDir, sizeof m_CurrentDir - 1);
		m_CurrentDir[sizeof m_CurrentDir - 1] = '\0';
		m_nEntries = 0;			// sin recordar la fila de otra carpeta
		m_nSelected = 0;
		m_nTop = 0;
	}
	m_nUnitTarget = -1;
	return OpenBrowser ();
}

boolean CMenu::GetBrowserSelection (char *pDir, unsigned nDirSize, char *pName, unsigned nNameSize,
				    boolean *pIsDir) const
{
	strncpy (pDir, m_CurrentDir, nDirSize - 1);
	pDir[nDirSize - 1] = '\0';
	pName[0] = '\0';
	*pIsDir = FALSE;
	if (IsRemote () || m_nEntries == 0 || m_nSelected >= m_nEntries)
	{
		return FALSE;
	}
	const TEntry *pEntry = &m_pEntries[m_Order[m_nSelected]];
	if (pEntry->bRemoteRoot || pEntry->bZXDB || strcmp (pEntry->Name, "..") == 0)
	{
		return FALSE;
	}
	strncpy (pName, pEntry->Name, nNameSize - 1);
	pName[nNameSize - 1] = '\0';
	*pIsDir = pEntry->bDir;
	return TRUE;
}

void CMenu::SetBrowserClip (const char *pText)
{
	strncpy (m_BrowserClip, pText != 0 ? pText : "", sizeof m_BrowserClip - 1);
	m_BrowserClip[sizeof m_BrowserClip - 1] = '\0';
}

void CMenu::OpenProgress (const char *pTitle, const char *pLine1, const char *pLine2)
{
	strncpy (m_InputTitle, pTitle, sizeof m_InputTitle - 1);
	m_InputTitle[sizeof m_InputTitle - 1] = '\0';
	strncpy (m_InputHelp[0], pLine1 != 0 ? pLine1 : "", sizeof m_InputHelp[0] - 1);
	m_InputHelp[0][sizeof m_InputHelp[0] - 1] = '\0';
	strncpy (m_InputHelp[1], pLine2 != 0 ? pLine2 : "", sizeof m_InputHelp[1] - 1);
	m_InputHelp[1][sizeof m_InputHelp[1] - 1] = '\0';
	m_nProgressDone = 0;
	m_nProgressTotal = 0;
	m_Mode = ModeProgress;
}

void CMenu::SetProgress (u64 nDone, u64 nTotal)
{
	m_nProgressDone = nDone;
	m_nProgressTotal = nTotal;
}

void CMenu::ReturnToBrowser (const char *pSelect, const char *pMessage)
{
	if (pSelect != 0 && pSelect[0] != '\0')
	{
		strncpy (m_PendingSelect, pSelect, sizeof m_PendingSelect - 1);
		m_PendingSelect[sizeof m_PendingSelect - 1] = '\0';
	}
	m_nUnitTarget = -1;
	OpenBrowser ();
	if (pMessage != 0 && pMessage[0] != '\0')
	{
		strncpy (m_Error, pMessage, sizeof m_Error - 1);
		m_Error[sizeof m_Error - 1] = '\0';
	}
}

void CMenu::ClearKeyList (void)
{
	m_nKeyListPages = 0;
}

void CMenu::AddKeyListPage (const char *pTitle)
{
	if (m_nKeyListPages < MENU_KEYLIST_PAGES)
	{
		strncpy (m_KeyListTitle[m_nKeyListPages], pTitle, sizeof m_KeyListTitle[0] - 1);
		m_KeyListTitle[m_nKeyListPages][sizeof m_KeyListTitle[0] - 1] = '\0';
		m_nKeyListLines[m_nKeyListPages] = 0;
		m_nKeyListPages++;
	}
}

void CMenu::AddKeyListLine (const char *pKey, const char *pText)
{
	if (m_nKeyListPages == 0)
	{
		return;
	}
	unsigned nPage = m_nKeyListPages - 1;
	unsigned n = m_nKeyListLines[nPage];
	if (n >= MENU_KEYLIST_LINES)
	{
		return;
	}
	if (pKey == 0)
	{
		strcpy (m_KeyListKey[nPage][n], "\x01");		// título de grupo
	}
	else
	{
		strncpy (m_KeyListKey[nPage][n], pKey, sizeof m_KeyListKey[0][0] - 1);
		m_KeyListKey[nPage][n][sizeof m_KeyListKey[0][0] - 1] = '\0';
	}
	strncpy (m_KeyListText[nPage][n], pText, sizeof m_KeyListText[0][0] - 1);
	m_KeyListText[nPage][n][sizeof m_KeyListText[0][0] - 1] = '\0';
	m_nKeyListLines[nPage] = n + 1;
}

void CMenu::OpenHelp (void)
{
	m_Mode = ModeHelp;
	m_bUnitsFromShortcut = FALSE;		// desde la ayuda, ESC vuelve a ella
	m_bSettingsFromShortcut = FALSE;
}

void CMenu::OpenKeyHelp (boolean bZX81, boolean b2068, boolean bRealZX81)
{
	m_Mode = ModeKeyHelp;
	m_bKeyHelpRealZX81 = bRealZX81;
	m_bKeyHelpZX81 = bZX81 && !bRealZX81;
	m_bKeyHelp2068 = b2068 && !bZX81 && !bRealZX81;
}

#define NET_ROOT	"NET:"

boolean CMenu::IsRemote (void) const
{
	return strncmp (m_CurrentDir, NET_ROOT, 4) == 0;
}

// Extensiones de cada unidad (pantalla de unidades)
boolean CMenu::IsUnitFile (int nUnit, const char *pName)
{
	TFileKind Kind =   nUnit == UNIT_TAPE ? FileTape
			 : IS_UNIT_DISK (nUnit) ? FileDisk
			 : nUnit == UNIT_HARDDISK ? FileHardDisk
			 : nUnit == UNIT_CARTRIDGE ? FileCartridge : FileMicrodrive;
	return GetFileKind (pName) == Kind;
}

// En el selector de una unidad: los suyos y los ZIP (dentro se eligen los de
// la unidad)
static boolean IsUnitName (int nUnit, const char *pName)
{
	return CMenu::IsUnitFile (nUnit, pName) || GetFileKind (pName) == FileZip;
}

void CMenu::OnEntry (const char *pName, boolean bDir)
{
	if (m_nEntries >= MENU_MAX_ENTRIES || pName[0] == '.')
	{
		return;
	}
	if (!bDir && !(m_nUnitTarget >= 0 ? IsUnitName (m_nUnitTarget, pName) : IsBrowserFile (pName)))
	{
		return;
	}

	TEntry *pEntry = &m_pEntries[m_nEntries++];
	strncpy (pEntry->Name, pName, MENU_NAME_LEN - 1);
	pEntry->Name[MENU_NAME_LEN - 1] = '\0';
	pEntry->bDir = bDir;
	pEntry->bRemoteRoot = FALSE;
	pEntry->bZXDB = FALSE;
	pEntry->nSize = 0;
	pEntry->nDate = pEntry->nTime = 0;
}

// "NET:" = lista de servidores; "NET:servidor/ruta" = carpeta remota
boolean CMenu::ReadRemoteDirectory (void)
{
	if (m_pRemote == 0 || !m_pRemote->IsAvailable ())
	{
		strcpy (m_Error, T ("Sin red"));
		return FALSE;
	}

	strcpy (m_pEntries[0].Name, "..");
	m_pEntries[0].bDir = TRUE;
	m_pEntries[0].bRemoteRoot = FALSE;
	m_pEntries[0].bZXDB = FALSE;
	m_pEntries[0].nSize = 0;
	m_pEntries[0].nDate = m_pEntries[0].nTime = 0;
	m_nEntries = 1;

	if (strcmp (m_CurrentDir, NET_ROOT) == 0)
	{
		for (unsigned i = 0; i < m_pRemote->GetServerCount () && m_nEntries < MENU_MAX_ENTRIES; i++)
		{
			OnEntry (m_pRemote->GetServer (i), TRUE);
		}
		SortEntries ();
		return TRUE;
	}

	char Host[64];
	const char *pHost = m_CurrentDir + 4;
	const char *pPath = strchr (pHost, '/');
	unsigned nHostLen = pPath != 0 ? (unsigned) (pPath - pHost) : strlen (pHost);
	if (nHostLen >= sizeof Host)
	{
		return FALSE;
	}
	memcpy (Host, pHost, nHostLen);
	Host[nHostLen] = '\0';

	if (!m_pRemote->List (Host, pPath != 0 ? pPath : "/", this))
	{
		strncpy (m_Error, T (m_pRemote->GetError ()), sizeof m_Error - 1);
		m_Error[sizeof m_Error - 1] = '\0';
		return FALSE;
	}

	SortEntries ();
	return TRUE;
}

boolean CMenu::ReadDirectory (void)
{
	m_nEntries = 0;
	m_nSelected = 0;
	m_nTop = 0;

	if (IsRemote ())
	{
		return ReadRemoteDirectory ();
	}

	DIR Directory;
	if (f_opendir (&Directory, m_CurrentDir) != FR_OK)
	{
		return FALSE;
	}

	if (strcmp (m_CurrentDir, ROOT_DIR) != 0)
	{
		strcpy (m_pEntries[0].Name, "..");
		m_pEntries[0].bDir = TRUE;
		m_pEntries[0].bRemoteRoot = FALSE;
		m_pEntries[0].bZXDB = FALSE;
	m_pEntries[0].nSize = 0;
	m_pEntries[0].nDate = m_pEntries[0].nTime = 0;
		m_nEntries = 1;
	}

	FILINFO FileInfo;
	while (   m_nEntries < MENU_MAX_ENTRIES
	       && f_readdir (&Directory, &FileInfo) == FR_OK
	       && FileInfo.fname[0] != '\0')
	{
		if (   (FileInfo.fattrib & (AM_HID | AM_SYS))
		    || FileInfo.fname[0] == '.')
		{
			continue;
		}

		boolean bDir = (FileInfo.fattrib & AM_DIR) != 0;

		// excluir.txt: ficheros y carpetas que no se muestran
		if (   CExclusions::Get () != 0
		    && CExclusions::Get ()->IsExcluded (m_CurrentDir, FileInfo.fname, bDir))
		{
			continue;
		}
		if (   !bDir
		    && !(m_nUnitTarget >= 0 ? IsUnitName (m_nUnitTarget, FileInfo.fname)
					    : IsBrowserFile (FileInfo.fname)))
		{
			continue;
		}

		// (un nombre que no cabe, más de 255 bytes: unas 127 letras rusas;
		// el corto 8.3, que también abre el fichero)
		TEntry *pEntry = &m_pEntries[m_nEntries++];
		const char *pName = strlen (FileInfo.fname) < MENU_NAME_LEN || FileInfo.altname[0] == '\0'
				  ? FileInfo.fname : FileInfo.altname;
		strncpy (pEntry->Name, pName, MENU_NAME_LEN - 1);
		pEntry->Name[MENU_NAME_LEN - 1] = '\0';
		pEntry->bDir = bDir;
		pEntry->bRemoteRoot = FALSE;
		pEntry->bZXDB = FALSE;
		pEntry->nSize = (u32) FileInfo.fsize;
		pEntry->nDate = FileInfo.fdate;
		pEntry->nTime = FileInfo.ftime;
	}

	f_closedir (&Directory);

	// raíz de la SD con red: entrada para los servidores TNFS
	boolean bRemote =    m_nUnitTarget < 0 && strcmp (m_CurrentDir, ROOT_DIR) == 0 && m_pRemote != 0
			  && m_pRemote->IsAvailable () && m_nEntries < MENU_MAX_ENTRIES;
	if (bRemote)
	{
		TEntry *pEntry = &m_pEntries[m_nEntries++];
		strcpy (pEntry->Name, "Internet (TNFS)");
		pEntry->bDir = TRUE;
		pEntry->bRemoteRoot = TRUE;
		pEntry->bZXDB = FALSE;
		pEntry->nSize = 0;
		pEntry->nDate = pEntry->nTime = 0;
	}
	boolean bZXDB =    m_nUnitTarget < 0 && strcmp (m_CurrentDir, ROOT_DIR) == 0
			 && CNetworkManager::IsNetRunning () && m_nEntries < MENU_MAX_ENTRIES;
	if (bZXDB)
	{
		TEntry *pEntry = &m_pEntries[m_nEntries++];
		strncpy (pEntry->Name, T ("Buscar en internet (ZXDB)"), MENU_NAME_LEN - 1);
		pEntry->Name[MENU_NAME_LEN - 1] = '\0';
		pEntry->bDir = TRUE;
		pEntry->bRemoteRoot = FALSE;
		pEntry->bZXDB = TRUE;
		pEntry->nSize = 0;
		pEntry->nDate = pEntry->nTime = 0;
	}

	SortEntries ();

	// las entradas de internet van las primeras: TNFS y la búsqueda en ZXDB
	for (unsigned nPass = 0; nPass < 2; nPass++)
	{
		if (!(nPass == 0 ? bZXDB : bRemote))
		{
			continue;
		}
		for (unsigned i = 0; i < m_nEntries; i++)
		{
			const TEntry &E = m_pEntries[m_Order[i]];
			if (nPass == 0 ? E.bZXDB : E.bRemoteRoot)
			{
				u16 nIndex = m_Order[i];
				for (unsigned j = i; j > 0; j--)
				{
					m_Order[j] = m_Order[j - 1];
				}
				m_Order[0] = nIndex;
				break;
			}
		}
	}

	return TRUE;
}

void CMenu::SortEntries (void)
{
	for (unsigned i = 0; i < m_nEntries; i++)
	{
		m_Order[i] = i;
	}

	// Directorios primero, luego orden alfabético sin distinguir mayúsculas.
	// Ordenación Shell (no hay qsort sin librería C).
	for (unsigned nGap = m_nEntries / 2; nGap > 0; nGap /= 2)
	{
		for (unsigned i = nGap; i < m_nEntries; i++)
		{
			u16 nTemp = m_Order[i];
			const TEntry *pTemp = &m_pEntries[nTemp];

			unsigned j = i;
			while (j >= nGap)
			{
				const TEntry *pPrev = &m_pEntries[m_Order[j - nGap]];

				boolean bGreater;
				if (pPrev->bDir != pTemp->bDir)
				{
					bGreater = !pPrev->bDir;
				}
				else if (strcmp (pTemp->Name, "..") == 0)
				{
					bGreater = TRUE;
				}
				else if (strcmp (pPrev->Name, "..") == 0)
				{
					bGreater = FALSE;
				}
				else
				{
					bGreater = strcasecmp (pPrev->Name, pTemp->Name) > 0;
				}

				if (!bGreater)
				{
					break;
				}

				m_Order[j] = m_Order[j - nGap];
				j -= nGap;
			}

			m_Order[j] = nTemp;
		}
	}
}

void CMenu::EnsureVisible (void)
{
	if (m_nSelected < m_nTop)
	{
		m_nTop = m_nSelected;
	}
	else if (m_nSelected >= m_nTop + LIST_LINES)
	{
		m_nTop = m_nSelected - LIST_LINES + 1;
	}
}

void CMenu::GoParent (void)
{
	if (strcmp (m_CurrentDir, ROOT_DIR) == 0)
	{
		return;
	}

	// "NET:" -> raíz de la SD; "NET:servidor" -> "NET:"
	if (IsRemote () && strchr (m_CurrentDir + 4, '/') == 0)
	{
		boolean bServerList = strcmp (m_CurrentDir, NET_ROOT) == 0;
		char OldName[MENU_NAME_LEN];
		strncpy (OldName, bServerList ? "Internet (TNFS)" : m_CurrentDir + 4, sizeof OldName - 1);
		OldName[sizeof OldName - 1] = '\0';
		strcpy (m_CurrentDir, bServerList ? ROOT_DIR : NET_ROOT);
		ReadDirectory ();
		for (unsigned i = 0; i < m_nEntries; i++)
		{
			if (strcmp (m_pEntries[m_Order[i]].Name, OldName) == 0)
			{
				m_nSelected = i;
				EnsureVisible ();
				break;
			}
		}
		return;
	}

	// "SD:/juegos/arcade" -> "SD:/juegos"
	char *pSlash = 0;
	for (char *p = m_CurrentDir; *p != '\0'; p++)
	{
		if (*p == '/')
		{
			pSlash = p;
		}
	}

	if (pSlash == 0)		// (no pasa: siempre hay una '/'; por si acaso, a la raíz)
	{
		strcpy (m_CurrentDir, ROOT_DIR);
		ReadDirectory ();
		return;
	}

	char OldName[MENU_NAME_LEN];
	strncpy (OldName, pSlash + 1, sizeof OldName - 1);
	OldName[sizeof OldName - 1] = '\0';

	if (!IsRemote () && pSlash == m_CurrentDir + strlen (ROOT_DIR) - 1)
	{
		strcpy (m_CurrentDir, ROOT_DIR);
	}
	else
	{
		*pSlash = '\0';
	}

	ReadDirectory ();

	// selecciona el directorio del que venimos
	for (unsigned i = 0; i < m_nEntries; i++)
	{
		if (strcmp (m_pEntries[m_Order[i]].Name, OldName) == 0)
		{
			m_nSelected = i;
			EnsureVisible ();
			break;
		}
	}
}

void CMenu::EnterSelected (TMenuResult *pResult)
{
	if (m_nEntries == 0)
	{
		return;
	}

	const TEntry *pEntry = &m_pEntries[m_Order[m_nSelected]];

	if (pEntry->bZXDB)
	{
		*pResult = MenuResultZXDBSearch;	// el kernel pide el título
		return;
	}

	if (pEntry->bDir)
	{
		if (strcmp (pEntry->Name, "..") == 0)
		{
			GoParent ();
			return;
		}

		if (pEntry->bRemoteRoot)
		{
			strcpy (m_CurrentDir, NET_ROOT);
			if (!ReadDirectory ())
			{
				strcpy (m_CurrentDir, ROOT_DIR);
				char Error[sizeof m_Error];
				strcpy (Error, m_Error);
				ReadDirectory ();
				strcpy (m_Error, Error);
			}
			return;
		}

		if (strlen (m_CurrentDir) + strlen (pEntry->Name) + 2 >= MENU_PATH_LEN)
		{
			return;
		}

		if (strcmp (m_CurrentDir, ROOT_DIR) != 0 && strcmp (m_CurrentDir, NET_ROOT) != 0)
		{
			strcat (m_CurrentDir, "/");
		}
		strcat (m_CurrentDir, pEntry->Name);

		m_Error[0] = '\0';
		if (!ReadDirectory ())
		{
			char Error[sizeof m_Error];
			strcpy (Error, m_Error);
			GoParent ();
			strcpy (m_Error, Error);	// se muestra el error de la carpeta remota
		}
		return;
	}

	strcpy (m_SelectedPath, m_CurrentDir);
	if (strcmp (m_CurrentDir, ROOT_DIR) != 0 && strcmp (m_CurrentDir, NET_ROOT) != 0)
	{
		strcat (m_SelectedPath, "/");
	}
	strncat (m_SelectedPath, pEntry->Name, MENU_PATH_LEN - strlen (m_SelectedPath) - 1);

	*pResult = MenuResultFileSelected;
}

void CMenu::JumpToLetter (char chLetter)
{
	if (m_nEntries == 0)
	{
		return;
	}

	// Busca la siguiente entrada que empiece por esa letra (circular)
	for (unsigned n = 1; n <= m_nEntries; n++)
	{
		unsigned i = (m_nSelected + n) % m_nEntries;
		if (ToLower (m_pEntries[m_Order[i]].Name[0]) == chLetter)
		{
			m_nSelected = i;
			EnsureVisible ();
			return;
		}
	}
}

TMenuResult CMenu::HandleKey (const TKeyEvent &rEvent)
{
	if (m_Mode == ModeBrowser)
	{
		m_Error[0] = '\0';	// el error se ve hasta la siguiente tecla
	}

	TMenuResult Result = MenuResultNone;
	u8 nKey = rEvent.nKey;

	if (m_Mode == ModeHelp)
	{
		if (nKey == HID_KEY_ENTER || nKey == 0x58)
		{
			OpenBrowser ();		// selector de cintas
		}
		else if (nKey == 0x06)		// C: configuración
		{
			Result = MenuResultOpenSettings;
		}
		else if (nKey == 0x04)		// A: licencia y créditos
		{
			m_nAboutTop = 0;
			m_Mode = ModeAbout;
		}
		else if (nKey == 0x16)		// S: sistema (las líneas las rellena el kernel)
		{
			m_Mode = ModeSystem;
			Result = MenuResultOpenSystem;
		}
		else if (nKey == 0x18)		// U: unidades (las líneas las rellena el kernel)
		{
			Result = MenuResultOpenUnits;
		}
		else if (nKey == 0x13)		// P: pokes del juego
		{
			Result = MenuResultOpenPokes;
		}
		else if (nKey == 0x17 && m_nKeyListPages > 0)	// T: todas las teclas
		{
			m_nKeyListPage = 0;
			m_Mode = ModeKeyList;
		}
		else if (nKey == HID_KEY_ESC || nKey == HID_KEY_F1 || nKey == HID_KEY_SPACE)
		{
			m_Mode = ModeClosed;
			Result = MenuResultClose;
		}
		return Result;
	}

	if (m_Mode == ModeUnits)
	{
		unsigned Order[UNIT_COUNT];
		unsigned nUnits = UnitOrder (Order);
		unsigned nPos = 0;
		while (nPos + 1 < nUnits && Order[nPos] != m_nUnitSelected)
		{
			nPos++;
		}
		if (Order[nPos] != m_nUnitSelected)
		{
			m_nUnitSelected = Order[0];		// (C: o D: ya no están)
			nPos = 0;
		}
		if (nKey == HID_KEY_UP && nPos > 0)
		{
			m_nUnitSelected = Order[nPos - 1];
		}
		else if (nKey == HID_KEY_DOWN && nPos + 1 < nUnits)
		{
			m_nUnitSelected = Order[nPos + 1];
		}
		else if (nKey == HID_KEY_ENTER || nKey == 0x58 || nKey == HID_KEY_RIGHT)
		{
			m_nUnitTarget = (int) m_nUnitSelected;	// selector solo con esos ficheros
			OpenBrowser ();
		}
		else if (nKey == 0x4C || nKey == HID_KEY_BACKSPACE)	// SUPR o retroceso: vaciar
		{
			Result = MenuResultUnitEject;
		}
		else if (nKey == HID_KEY_ESC && !m_bUnitsFromShortcut)
		{
			m_Mode = ModeHelp;			// abiertas desde la ayuda (U)
		}
		else if (nKey == HID_KEY_ESC || nKey == HID_KEY_F1)
		{
			m_Mode = ModeClosed;			// con Alt+U, ESC cierra
			Result = MenuResultClose;
		}
		return Result;
	}

	if (m_Mode == ModeTape)
	{
		unsigned nCount = m_pTape != 0 ? m_pTape->GetBlockCount () : 0;
		if (nCount == 0)
		{
			m_Mode = ModeClosed;
			return MenuResultClose;
		}
		switch (nKey)
		{
		case HID_KEY_UP:	if (m_nTapeSelected > 0) m_nTapeSelected--;			break;
		case HID_KEY_DOWN:	if (m_nTapeSelected + 1 < nCount) m_nTapeSelected++;		break;
		case 0x4B:		m_nTapeSelected = m_nTapeSelected > TAPE_LIST_LINES ? m_nTapeSelected - TAPE_LIST_LINES : 0;	break;	// RePág
		case 0x4E:		m_nTapeSelected = m_nTapeSelected + TAPE_LIST_LINES < nCount ? m_nTapeSelected + TAPE_LIST_LINES : nCount - 1;	break;	// AvPág
		case HID_KEY_HOME:	m_nTapeSelected = 0;							break;
		case HID_KEY_END:	m_nTapeSelected = nCount - 1;						break;
		case HID_KEY_ENTER:
		case 0x58:		// ENTER del teclado numérico
			m_TapeMessage[0] = '\0';
			if (m_pTape->IsModified ())
			{
				m_bTapeLeaveSeek = TRUE;	// antes, qué hacer con los cambios
				return MenuResultTapeLeave;
			}
			m_Mode = ModeClosed;
			return MenuResultTapeSeek;
		case 0x13:		// P: invertir la polaridad (el menú sigue abierto)
			return MenuResultTapeInvert;
		case HID_KEY_F1 + 1:	// F2: copiar, mover, borrar... (lo abre el kernel)
			m_TapeMessage[0] = '\0';
			if (m_bFileChanges)
			{
				return MenuResultTapeOptions;
			}
			break;
		case HID_KEY_ESC:
		case HID_KEY_F1 + 2:	// F3 otra vez: cerrar
			m_TapeMessage[0] = '\0';
			if (m_pTape->IsModified ())
			{
				m_bTapeLeaveSeek = FALSE;
				return MenuResultTapeLeave;
			}
			m_Mode = ModeClosed;
			return MenuResultClose;
		default:
			break;
		}
		if (m_nTapeSelected < m_nTapeTop)
		{
			m_nTapeTop = m_nTapeSelected;
		}
		else if (m_nTapeSelected >= m_nTapeTop + TAPE_LIST_LINES)
		{
			m_nTapeTop = m_nTapeSelected - TAPE_LIST_LINES + 1;
		}
		return Result;
	}

	if (m_Mode == ModeCustom)
	{
		if (nKey == HID_KEY_ESC || nKey == HID_KEY_BACKSPACE || nKey == HID_KEY_ENTER || nKey == 0x58)
		{
			Result = MenuResultCustomClose;
		}
		else if (nKey == HID_KEY_F1)
		{
			m_Mode = ModeClosed;
			Result = MenuResultClose;
		}
		return Result;
	}

	if (m_Mode == ModeSystem)
	{
		if (nKey == HID_KEY_ESC || nKey == HID_KEY_BACKSPACE || nKey == HID_KEY_ENTER || nKey == 0x58)
		{
			m_Mode = ModeHelp;
		}
		else if (nKey == HID_KEY_F1)
		{
			m_Mode = ModeClosed;
			Result = MenuResultClose;
		}
		return Result;
	}

	if (m_Mode == ModeAbout)
	{
		unsigned nMaxTop = ABOUT_LINES > ABOUT_VISIBLE ? ABOUT_LINES - ABOUT_VISIBLE : 0;
		if (nKey == HID_KEY_UP && m_nAboutTop > 0)
		{
			m_nAboutTop--;
		}
		else if (nKey == HID_KEY_DOWN && m_nAboutTop < nMaxTop)
		{
			m_nAboutTop++;
		}
		else if (nKey == 0x4B)				// RePág
		{
			m_nAboutTop = m_nAboutTop > ABOUT_VISIBLE ? m_nAboutTop - ABOUT_VISIBLE : 0;
		}
		else if (nKey == 0x4E)				// AvPág
		{
			m_nAboutTop = m_nAboutTop + ABOUT_VISIBLE < nMaxTop ? m_nAboutTop + ABOUT_VISIBLE : nMaxTop;
		}
		else if (nKey == HID_KEY_ESC || nKey == HID_KEY_BACKSPACE || nKey == HID_KEY_ENTER)
		{
			m_Mode = ModeHelp;
		}
		else if (nKey == HID_KEY_F1)
		{
			m_Mode = ModeClosed;
			Result = MenuResultClose;
		}
		return Result;
	}

	if (m_Mode == ModeProgress)
	{
		if (nKey == HID_KEY_ESC)
		{
			Result = MenuResultProgressCancel;	// se cierra al cancelarlo
		}
		return Result;
	}

	if (m_Mode == ModeInput && m_bInputText)
	{
		unsigned nLen = strlen (m_InputBuf);
		boolean bShift = (rEvent.nModifiers & (HID_MOD_LSHIFT | HID_MOD_RSHIFT)) != 0;
		boolean bSymbol = (rEvent.nModifiers & (HID_MOD_LCTRL | HID_MOD_RCTRL)) != 0;
		char c = TextChar (nKey, bShift, bSymbol, m_bInputPassword);
		if (c != 0)
		{
			if (nLen < m_nInputMax)
			{
				memmove (m_InputBuf + m_nInputCursor + 1, m_InputBuf + m_nInputCursor,
					 nLen - m_nInputCursor + 1);
				m_InputBuf[m_nInputCursor++] = c;
			}
		}
		else switch (nKey)
		{
		// (el texto va en UTF-8: el cursor salta letras enteras, no bytes)
		case HID_KEY_LEFT:	m_nInputCursor = PrevChar (m_InputBuf, m_nInputCursor);	break;
		case HID_KEY_RIGHT:	m_nInputCursor = NextChar (m_InputBuf, m_nInputCursor);	break;
		case HID_KEY_HOME:	m_nInputCursor = 0;				break;
		case HID_KEY_END:	m_nInputCursor = nLen;				break;

		case 0x2B:			// TAB: ocultar o mostrar la contraseña
			if (m_bInputPassword)
			{
				m_bInputHidden = !m_bInputHidden;
			}
			break;

		case HID_KEY_BACKSPACE:		// la letra de antes del cursor
			if (m_nInputCursor > 0)
			{
				unsigned nPrev = PrevChar (m_InputBuf, m_nInputCursor);
				memmove (m_InputBuf + nPrev, m_InputBuf + m_nInputCursor,
					 nLen - m_nInputCursor + 1);
				m_nInputCursor = nPrev;
			}
			break;

		case 0x4C:			// SUPR: la letra del cursor
			if (m_nInputCursor < nLen)
			{
				unsigned nNext = NextChar (m_InputBuf, m_nInputCursor);
				memmove (m_InputBuf + m_nInputCursor, m_InputBuf + nNext,
					 nLen - nNext + 1);
			}
			break;

		case HID_KEY_ENTER:
		case 0x58:
			m_Mode = ModeClosed;
			Result = MenuResultInput;
			break;

		case HID_KEY_ESC:
		case HID_KEY_F1:
			m_Mode = ModeClosed;
			Result = MenuResultInputCancel;
			break;

		default:
			break;
		}
		return Result;
	}

	if (m_Mode == ModeInput)
	{
		unsigned nLen = strlen (m_InputBuf);
		char c = '\0';
		if (nKey >= 0x04 && nKey <= 0x1D)
		{
			c = 'A' + (nKey - 0x04);
		}
		else if (nKey >= 0x1E && nKey <= 0x26)
		{
			c = '1' + (nKey - 0x1E);
		}
		else if (nKey == 0x27)
		{
			c = '0';
		}
		else if (nKey == HID_KEY_SPACE)
		{
			c = ' ';
		}

		if (c != '\0')
		{
			if (nLen < m_nInputMax)
			{
				m_InputBuf[nLen] = c;
				m_InputBuf[nLen + 1] = '\0';
			}
		}
		else if (nKey == HID_KEY_BACKSPACE && nLen > 0)
		{
			m_InputBuf[nLen - 1] = '\0';
		}
		else if (nKey == HID_KEY_ENTER || nKey == 0x58)
		{
			m_Mode = ModeClosed;
			Result = MenuResultInput;
		}
		else if (nKey == HID_KEY_ESC || nKey == HID_KEY_F1)
		{
			m_Mode = ModeClosed;
			Result = MenuResultInputCancel;
		}
		return Result;
	}

	if (m_Mode == ModeList)
	{
		if (nKey == HID_KEY_UP && m_nListSelected > 0)
		{
			SetListSelected (m_nListSelected - 1);
		}
		else if (nKey == HID_KEY_DOWN && m_nListSelected + 1 < m_nListCount)
		{
			SetListSelected (m_nListSelected + 1);
		}
		else if (nKey == 0x4B && m_nListCount > 0)	// RePág
		{
			SetListSelected (m_nListSelected > MENU_LIST_ROWS ? m_nListSelected - MENU_LIST_ROWS : 0);
		}
		else if (nKey == 0x4E && m_nListCount > 0)	// AvPág
		{
			unsigned n = m_nListSelected + MENU_LIST_ROWS;
			SetListSelected (n < m_nListCount ? n : m_nListCount - 1);
		}
		else if (nKey == 0x4A && m_nListCount > 0)	// Inicio
		{
			SetListSelected (0);
		}
		else if (nKey == 0x4D && m_nListCount > 0)	// Fin
		{
			SetListSelected (m_nListCount - 1);
		}
		else if (   nKey == HID_KEY_LEFT || nKey == HID_KEY_RIGHT || nKey == HID_KEY_ENTER || nKey == 0x58
			 || nKey == HID_KEY_ESC || nKey == HID_KEY_BACKSPACE || nKey == 0x4C
			 || (nKey >= 0x04 && nKey <= 0x1D))		// letras
		{
			m_nListKey = nKey == 0x58 ? HID_KEY_ENTER : (nKey == HID_KEY_BACKSPACE ? HID_KEY_ESC : nKey);
			return MenuResultListKey;
		}
		return MenuResultNone;
	}

	if (m_Mode == ModeChoice)
	{
		if (nKey == HID_KEY_UP && m_nChoiceSelected > 0)
		{
			SetChoiceSelected (m_nChoiceSelected - 1);
		}
		else if (nKey == HID_KEY_DOWN && m_nChoiceSelected + 1 < m_nChoices)
		{
			SetChoiceSelected (m_nChoiceSelected + 1);
		}
		else if (nKey == 0x4B && m_nChoices > 0)		// RePág
		{
			SetChoiceSelected (m_nChoiceSelected > ChoiceRows () ? m_nChoiceSelected - ChoiceRows () : 0);
		}
		else if (nKey == 0x4E && m_nChoices > 0)		// AvPág
		{
			unsigned n = m_nChoiceSelected + ChoiceRows ();
			SetChoiceSelected (n < m_nChoices ? n : m_nChoices - 1);
		}
		else if (nKey == 0x4A && m_nChoices > 0)		// Inicio
		{
			SetChoiceSelected (0);
		}
		else if (nKey == 0x4D && m_nChoices > 0)		// Fin
		{
			SetChoiceSelected (m_nChoices - 1);
		}
		else if (m_bModelChoice && m_nModelFamily >= 0 && nKey == 0x27)
		{
			m_bModelDirect = FALSE;			// 0 en los modelos: las marcas
			ModelFamilies (m_nModelFamily);
			return MenuResultNone;
		}
		else if (m_bModelChoice && m_nModelSetting < 0 && nKey == 0x2C && m_nChoices > 0)
		{
			// ESPACIO en F7: elegir el modelo y abrir sus opciones (al estilo
			// del x128; lo propuso Rodolfo Guerra)
			m_bModelEdit = TRUE;
			m_Mode = ModeClosed;
			Result = MenuResultChoice;
		}
		else if (   ((nKey >= 0x1E && nKey <= 0x27) || (nKey >= 0x04 && nKey <= 0x1D))
			 && m_nChoices <= MENU_CHOICE_KEYS && (rEvent.nModifiers & (HID_MOD_LALT | HID_MOD_RALT)) == 0
			 && (nKey >= 0x1E ? nKey - 0x1E : 10 + nKey - 0x04) < (int) m_nChoices)
		{
			// 1-9, 0 (la décima) y A-Z (de la 11 a la 36): elegir directamente,
			// en las listas de hasta 36
			m_nChoiceSelected = nKey >= 0x1E ? nKey - 0x1E : 10 + nKey - 0x04;
			m_Mode = ModeClosed;
			Result = MenuResultChoice;
		}
		else if (nKey == HID_KEY_ENTER || nKey == 0x58)
		{
			m_Mode = ModeClosed;
			Result = MenuResultChoice;
		}
		else if (nKey == HID_KEY_ESC || nKey == HID_KEY_F1)
		{
			m_Mode = ModeClosed;
			Result = MenuResultChoiceCancel;
		}

		// El selector de modelo: familias, sus modelos y vuelta atrás
		if (m_bModelChoice && (Result == MenuResultChoice || Result == MenuResultChoiceCancel))
		{
			if (m_nModelFamily >= 0)			// en una familia
			{
				if (Result == MenuResultChoiceCancel)
				{
					if (m_bModelDirect)
					{
						return ModelChosen (-1);	// abierto aquí: ESC sale
					}
					ModelFamilies (m_nModelFamily);	// ESC: a las familias, en esta
					return MenuResultNone;
				}
				return ModelChosen ((int) m_ModelRow[m_nChoiceSelected]);
			}

			if (Result == MenuResultChoiceCancel)
			{
				return ModelChosen (-1);
			}
			unsigned nFamily = m_ModelRow[m_nChoiceSelected];
			unsigned Rows[ModelCount + OtherModelCount];
			if (ModelFamilyRows (nFamily, Rows) == 1)
			{
				return ModelChosen ((int) Rows[0]);	// un solo modelo: ya está
			}
			m_bModelEdit = FALSE;			// ESPACIO en una marca: se entra
			ModelFamily (nFamily);
			return MenuResultNone;
		}

		// La lista de páginas (ENTER en el título de la configuración): se
		// vuelve a la configuración, en la página elegida y con la barra en el
		// título; con ESC, en la misma página
		if (m_bSettingsPageChoice && (Result == MenuResultChoice || Result == MenuResultChoiceCancel))
		{
			m_bSettingsPageChoice = FALSE;
			m_Mode = ModeSettings;
			if (Result == MenuResultChoice && m_nChoiceSelected < CSettings::GetPageCount ())
			{
				m_nSettingsPage = m_nChoiceSelected;
				m_nSettingsRow = 0;
				FixSettingsRow ();
			}
			return MenuResultNone;
		}

		// La lista de valores de una opción (ENTER en la configuración): se
		// vuelve a la configuración, con el valor elegido como con las flechas
		if (m_bSettingChoice && (Result == MenuResultChoice || Result == MenuResultChoiceCancel))
		{
			m_bSettingChoice = FALSE;
			m_Mode = ModeSettings;
			boolean bPad = m_bPadChoice;
			m_bPadChoice = FALSE;
			if (Result == MenuResultChoice && m_nChoiceSelected < m_nSettingChoiceItems)
			{
				m_nChangedSetting = m_nSettingChoiceIndex;
				if (bPad)
				{
					// 0: automático; luego los mandos conectados
					m_pSettings->ChoosePad (m_nSettingChoiceIndex, (int) m_nChoiceSelected - 1);
				}
				else
				{
					m_pSettings->ChooseValue (m_nSettingChoiceIndex, m_SettingChoiceItem[m_nChoiceSelected]);
				}
				return MenuResultSetting;
			}
			return MenuResultNone;
		}
		return Result;
	}

	if (m_Mode == ModeSettings)
	{
		unsigned Index[SETTINGS_MAX];
		unsigned nRows = SettingsOnPage (Index, SETTINGS_MAX);
		unsigned nPages = CSettings::GetPageCount ();

		// escribiendo una IP: números, punto, retroceso, SUPR (vaciar),
		// ENTER (aceptar si es válida) y ESC (dejarla como estaba)
		if (m_bEditing)
		{
			unsigned nLen = strlen (m_EditBuf);
			boolean bPass = CSettings::IsPassword (Index[m_nSettingsRow]);
			boolean bHost = CSettings::IsHost (Index[m_nSettingsRow]);
			unsigned nMax = bHost ? SETTING_HOST_LEN : bPass ? 16 : 15;
			char c = 0;
			if ((bPass || bHost) && nKey >= 0x04 && nKey <= 0x1D)	c = 'a' + nKey - 0x04;	// letras
			else if (nKey >= 0x1E && nKey <= 0x26)	c = '1' + nKey - 0x1E;
			else if (nKey == 0x27)			c = '0';
			else if (nKey >= 0x59 && nKey <= 0x61)	c = '1' + nKey - 0x59;	// teclado numérico
			else if (nKey == 0x62)			c = '0';
			else if ((nKey == 0x37 || nKey == 0x63) && !bPass)	c = '.';
			else if (bHost && (nKey == 0x2D || nKey == 0x38 || nKey == 0x56))
				c = '-';		// (- en EE. UU., en España y en el numérico)

			m_bEditBad = FALSE;
			if (c != 0 && nLen < nMax)
			{
				m_EditBuf[nLen] = c;
				m_EditBuf[nLen + 1] = '\0';
			}
			else if (nKey == HID_KEY_BACKSPACE && nLen > 0)
			{
				m_EditBuf[nLen - 1] = '\0';
			}
			else if (nKey == 0x4C)			// SUPR: vacía (automática)
			{
				m_EditBuf[0] = '\0';
			}
			else if (nKey == HID_KEY_ENTER || nKey == 0x58)
			{
				if (bPass || (bHost ? CSettings::IsValidHost (m_EditBuf) : CSettings::IsValidIP (m_EditBuf)))
				{
					m_bEditing = FALSE;
					m_nChangedSetting = Index[m_nSettingsRow];
					m_pSettings->SetValue (m_pSettings->GetDef (m_nChangedSetting).pKey, m_EditBuf);
					Result = MenuResultSetting;
				}
				else
				{
					m_bEditBad = TRUE;
				}
			}
			else if (nKey == HID_KEY_ESC)
			{
				m_bEditing = FALSE;
			}
			return Result;
		}

		// La barra en el título: izquierda y derecha cambian de página (como
		// RePág y AvPág) y se queda en el título; abajo vuelve a las opciones y
		// ENTER abre la lista de páginas. Las demás teclas, como siempre.
		if (m_bSettingsTitle)
		{
			if (nKey == HID_KEY_RIGHT || nKey == HID_KEY_LEFT)
			{
				m_nSettingsPage = (m_nSettingsPage + (nKey == HID_KEY_RIGHT ? 1 : nPages - 1)) % nPages;
				m_nSettingsRow = 0;
				FixSettingsRow ();
				return Result;
			}
			if (nKey == HID_KEY_DOWN)
			{
				m_bSettingsTitle = FALSE;
				m_nSettingsRow = 0;
				FixSettingsRow ();	// la primera que se pueda elegir
				return Result;
			}
			if (nKey == HID_KEY_UP)
			{
				return Result;
			}
			if (nKey == HID_KEY_ENTER || nKey == 0x58)
			{
				OpenChoice (T ("Configuración: páginas"));
				for (unsigned i = 0; i < nPages; i++)
				{
					SetChoiceItem (i, CSettings::GetPageTitle (i));
				}
				SetChoiceSelected (m_nSettingsPage);
				m_bSettingsPageChoice = TRUE;
				return Result;
			}
			if (nKey == 0x4E || nKey == HID_KEY_TAB || nKey == 0x4B)
			{
				m_bSettingsTitle = FALSE;	// RePág y AvPág: a la primera opción
			}
		}

		// Las opciones que no se usan con lo elegido (en gris) no se pueden
		// elegir ni cambiar: el cursor se las salta
		boolean bApplies =    m_nSettingsRow < nRows
				   && m_pSettings->IsApplicable (Index[m_nSettingsRow]);

		if (nKey == HID_KEY_UP)
		{
			boolean bMoved = FALSE;
			for (unsigned i = m_nSettingsRow; i > 0; i--)
			{
				if (m_pSettings->IsApplicable (Index[i - 1]))
				{
					m_nSettingsRow = i - 1;
					bMoved = TRUE;
					break;
				}
			}
			if (!bMoved && m_nSettingsPage != SETTINGS_MODEL_PAGE)
			{
				m_bSettingsTitle = TRUE;	// desde la primera opción, al título
			}
		}
		else if (nKey == HID_KEY_DOWN)
		{
			for (unsigned i = m_nSettingsRow + 1; i < nRows; i++)
			{
				if (m_pSettings->IsApplicable (Index[i]))
				{
					m_nSettingsRow = i;
					break;
				}
			}
		}
		else if (   (nKey == HID_KEY_ENTER || nKey == 0x58) && m_nSettingsRow < nRows
			 && strcmp (m_pSettings->GetDef (Index[m_nSettingsRow]).pKey, "_modelopts") == 0)
		{
			// las opciones propias del modelo elegido, en su pantalla
			if (bApplies)
			{
				m_nModelOptionsRow = m_nSettingsRow;
				m_nSettingsPage = SETTINGS_MODEL_PAGE;
				m_nSettingsRow = 0;
			}
		}
		else if (m_nSettingsPage == SETTINGS_MODEL_PAGE && (nKey == HID_KEY_ESC || nKey == HID_KEY_BACKSPACE))
		{
			m_nSettingsPage = 0;		// de vuelta a «Máquina», en su fila
			m_nSettingsRow = m_nModelOptionsRow;
		}
		else if (   m_nSettingsPage == SETTINGS_MODEL_PAGE
			 && (nKey == 0x4E || nKey == HID_KEY_TAB || nKey == 0x4B))
		{
			// RePág/AvPág: no es una página más
		}
		else if (   (nKey == HID_KEY_ENTER || nKey == 0x58 || (nKey == 0x4C && CSettings::IsFile (Index[m_nSettingsRow])))
			 && (CSettings::IsAction (Index[m_nSettingsRow]) || CSettings::IsFile (Index[m_nSettingsRow])))
		{
			m_nChangedSetting = Index[m_nSettingsRow];	// fila de acción (o un fichero: ENTER o SUPR): la hace el kernel
			Result = MenuResultSettingAction;
		}
		else if (   (nKey == HID_KEY_LEFT || nKey == HID_KEY_RIGHT)
			 && (CSettings::IsAction (Index[m_nSettingsRow]) || CSettings::IsFile (Index[m_nSettingsRow])))
		{
			// las flechas no hacen nada en una fila de acción (el resto de
			// teclas, RePág, AvPág, G, R, ESC..., siguen más abajo)
		}
		else if (   (nKey == HID_KEY_RIGHT || nKey == HID_KEY_ENTER || nKey == 0x58)
			 && bApplies && CSettings::IsEditable (Index[m_nSettingsRow]))
		{
			// opción que se escribe: se empieza con lo que tiene
			strncpy (m_EditBuf, m_pSettings->GetValue (Index[m_nSettingsRow]), sizeof m_EditBuf - 1);
			m_EditBuf[sizeof m_EditBuf - 1] = '\0';
			m_bEditing = TRUE;
			m_bEditBad = FALSE;
		}
		else if (   (nKey == HID_KEY_ENTER || nKey == 0x58) && bApplies
			 && (   strcmp (m_pSettings->GetDef (Index[m_nSettingsRow]).pKey, "model") == 0
			     || strcmp (m_pSettings->GetDef (Index[m_nSettingsRow]).pKey, "_marca") == 0))
		{
			// la marca: el mismo selector que F7 (marcas y modelos); el
			// modelo: directamente los de su marca (con 0, las marcas)
			boolean bModels = strcmp (m_pSettings->GetDef (Index[m_nSettingsRow]).pKey, "model") == 0;
			unsigned nIndex = (unsigned) m_pSettings->Find ("model");
			const char *pValue = m_pSettings->GetValue (nIndex);
			const TModelInfo *pInfo = FindModel (pValue);
			unsigned nOther = FindOtherModel (pValue);
			unsigned nCurrent = pInfo != 0 ? ModelRow[pInfo->Model]
						       : ModelCount + (nOther < OtherModelCount ? nOther : 0);
			OpenModelChoice (T (m_pSettings->GetDef (nIndex).pLabel), nCurrent, (int) nIndex, bModels);
		}
		else if ((nKey == HID_KEY_ENTER || nKey == 0x58) && bApplies && CSettings::IsPad (Index[m_nSettingsRow]))
		{
			// «Mando del jugador»: la lista de los conectados (con su puerto)
			// y, mientras está abierta, un botón de un mando lo elige (PickPad)
			unsigned nIndex = Index[m_nSettingsRow];
			m_nSettingChoiceIndex = nIndex;
			OpenChoice (T (m_pSettings->GetDef (nIndex).pLabel));
			SetChoiceNote (m_pSettings->GetPadCount () > 0 ? T ("O pulsa un botón del mando que quieras")
								      : T ("No hay ningún mando conectado"));
			SetChoiceItem (0, T (m_pSettings->GetDef (nIndex).pNames));	// automático
			m_nSettingChoiceItems = 1;
			for (unsigned i = 0; i < m_pSettings->GetPadCount () && m_nSettingChoiceItems < MENU_CHOICE_ITEMS; i++)
			{
				SetChoiceItem (m_nSettingChoiceItems++, m_pSettings->GetPadName (i));
			}
			const char *pValue = m_pSettings->GetValue (nIndex);
			int nPad = strcmp (pValue, "auto") == 0 ? -1 : m_pSettings->FindPad (pValue);
			SetChoiceSelected (nPad + 1 < (int) m_nSettingChoiceItems ? nPad + 1 : 0);
			m_bSettingChoice = TRUE;
			m_bPadChoice = TRUE;
		}
		else if (   (nKey == HID_KEY_ENTER || nKey == 0x58) && bApplies
			 && CSettings::GetValueCount (Index[m_nSettingsRow]) > SETTING_LIST_MIN)
		{
			// Muchos valores (modelo, idioma de la ROM del TK, joysticks...):
			// ENTER abre la lista entera, con el valor puesto marcado
			unsigned nIndex = Index[m_nSettingsRow];
			m_nSettingChoiceIndex = nIndex;
			m_nSettingChoiceItems = 0;
			OpenChoice (T (m_pSettings->GetDef (nIndex).pLabel));
			int nCurrent = m_pSettings->GetValueItem (nIndex);
			unsigned nCount = CSettings::GetValueCount (nIndex);
			for (unsigned i = 0; i < nCount && m_nSettingChoiceItems < MENU_CHOICE_ITEMS; i++)
			{
				char Name[SETTING_NAME_LEN];
				if (!m_pSettings->IsValueAllowed (nIndex, i) || !CSettings::GetValueItemName (nIndex, i, Name, sizeof Name))
				{
					continue;		// joysticks: no el del otro jugador
				}
				m_SettingChoiceItem[m_nSettingChoiceItems] = i;
				SetChoiceItem (m_nSettingChoiceItems++, Name);
			}
			if (nCurrent >= 0)			// el valor puesto, marcado
			{
				for (unsigned j = 0; j < m_nSettingChoiceItems; j++)
				{
					if ((int) m_SettingChoiceItem[j] == nCurrent)
					{
						SetChoiceSelected (j);
					}
				}
			}
			m_bSettingChoice = TRUE;
		}
		else if (   (nKey == HID_KEY_LEFT || nKey == HID_KEY_RIGHT || nKey == HID_KEY_ENTER || nKey == 0x58)
			 && bApplies && !CSettings::IsEditable (Index[m_nSettingsRow]))
		{
			m_nChangedSetting = Index[m_nSettingsRow];
			m_pSettings->Step (m_nChangedSetting, nKey == HID_KEY_LEFT ? -1 : 1);
			if (strcmp (m_pSettings->GetDef (m_nChangedSetting).pKey, "_marca") == 0)
			{
				m_nChangedSetting = (unsigned) m_pSettings->Find ("model");	// cambia el modelo
			}
			Result = MenuResultSetting;
		}
		else if (nKey == 0x4E || nKey == HID_KEY_TAB)		// AvPág o Tab: página siguiente
		{
			m_nSettingsPage = (m_nSettingsPage + 1) % nPages;
			m_nSettingsRow = 0;
		}
		else if (nKey == 0x4B)					// RePág: página anterior
		{
			m_nSettingsPage = (m_nSettingsPage + nPages - 1) % nPages;
			m_nSettingsRow = 0;
		}
		else if (nKey == 0x0A)					// G: guardar
		{
			Result = MenuResultSaveSettings;
		}
		else if (nKey == 0x15)					// R: reiniciar la Pi
		{
			Result = MenuResultReboot;
		}
		else if ((nKey == HID_KEY_ESC || nKey == HID_KEY_BACKSPACE) && !m_bSettingsFromShortcut)
		{
			m_Mode = ModeHelp;			// abierta desde la ayuda (C)
		}
		else if (nKey == HID_KEY_ESC || nKey == HID_KEY_BACKSPACE || nKey == HID_KEY_F1)
		{
			m_Mode = ModeClosed;			// con Alt+F1, ESC cierra
			Result = MenuResultClose;
		}
		if (m_Mode == ModeSettings)
		{
			FixSettingsRow ();	// al cambiar de página o de modelo
		}
		return Result;
	}

	if (m_Mode == ModeKeyList)
	{
		if (   (nKey == 0x4E || nKey == HID_KEY_RIGHT || nKey == HID_KEY_DOWN)	// AvPág
		    && m_nKeyListPage + 1 < m_nKeyListPages)
		{
			m_nKeyListPage++;
		}
		else if (   (nKey == 0x4B || nKey == HID_KEY_LEFT || nKey == HID_KEY_UP)	// RePág
			 && m_nKeyListPage > 0)
		{
			m_nKeyListPage--;
		}
		else if (nKey == HID_KEY_ESC || nKey == 0x17)	// ESC o T: a la ayuda
		{
			m_Mode = ModeHelp;
		}
		else if (nKey == HID_KEY_F1)
		{
			m_Mode = ModeClosed;
			Result = MenuResultClose;
		}
		return Result;
	}

	if (m_Mode == ModeKeyHelp)
	{
		if (   nKey == HID_KEY_ESC || nKey == HID_KEY_ENTER
		    || nKey == HID_KEY_SPACE || nKey == 0x0E)	// K
		{
			m_Mode = ModeClosed;
			Result = MenuResultClose;
		}
		return Result;
	}

	switch (nKey)
	{
	case HID_KEY_ESC:
	case HID_KEY_F1:
		if (m_nUnitTarget >= 0 && nKey == HID_KEY_ESC)
		{
			m_nUnitTarget = -1;		// vuelta a la pantalla de unidades
			m_Mode = ModeUnits;
			break;
		}
		m_nUnitTarget = -1;
		m_Mode = ModeClosed;
		Result = MenuResultClose;
		break;

	case HID_KEY_UP:
		if (m_nSelected > 0) m_nSelected--;
		break;

	case HID_KEY_DOWN:
		if (m_nSelected + 1 < m_nEntries) m_nSelected++;
		break;

	case HID_KEY_PAGEUP:
	case HID_KEY_LEFT:
		m_nSelected = m_nSelected > LIST_LINES ? m_nSelected - LIST_LINES : 0;
		break;

	case HID_KEY_PAGEDOWN:
	case HID_KEY_RIGHT:
		m_nSelected += LIST_LINES;
		if (m_nSelected >= m_nEntries)
		{
			m_nSelected = m_nEntries > 0 ? m_nEntries - 1 : 0;
		}
		break;

	case HID_KEY_HOME:
		m_nSelected = 0;
		break;

	case HID_KEY_END:
		m_nSelected = m_nEntries > 0 ? m_nEntries - 1 : 0;
		break;

	case HID_KEY_ENTER:
	case 0x58:
		EnterSelected (&Result);
		if (Result == MenuResultFileSelected)
		{
			m_Mode = ModeClosed;
		}
		break;

	case HID_KEY_BACKSPACE:
		GoParent ();
		break;

	case HID_KEY_F1 + 1:		// F2: renombrar, borrar... (no al elegir para una unidad)
		if (m_nUnitTarget < 0 && m_bFileChanges && !IsRemote ())
		{
			Result = MenuResultFileOptions;
		}
		break;

	case HID_KEY_F1 + 2:		// F3: buscar en ZXDB (con red, no al elegir para una unidad)
		if (m_nUnitTarget < 0 && CNetworkManager::IsNetRunning ())
		{
			Result = MenuResultZXDBSearch;
		}
		break;

	default:
		if (nKey >= 0x04 && nKey <= 0x1D)
		{
			JumpToLetter ('a' + nKey - 0x04);
		}
		else if (nKey >= 0x1E && nKey <= 0x27)
		{
			JumpToLetter (nKey == 0x27 ? '0' : '1' + nKey - 0x1E);
		}
		break;
	}

	EnsureVisible ();

	return Result;
}

// Desplazamiento del nombre largo seleccionado: pausa al principio, avanza un
// carácter cada 5 cuadros, pausa al final y vuelve a empezar
unsigned CMenu::ScrollOffset (unsigned nExtra)
{
	const unsigned nPauseStart = 40, nStep = 5, nPauseEnd = 60;
	unsigned nCycle = nPauseStart + nExtra * nStep + nPauseEnd;
	unsigned t = m_nScrollTick % nCycle;

	if (t < nPauseStart)
	{
		return 0;
	}
	t -= nPauseStart;
	if (t < nExtra * nStep)
	{
		return t / nStep;
	}
	return nExtra;
}

void CMenu::Draw (TPixel *pScreen)
{
	if (m_nSelected != m_nScrollSelected)
	{
		m_nScrollSelected = m_nSelected;
		m_nScrollTick = 0;
	}
	if (m_Mode == ModeList && m_nListSelected != m_nScrollSetting)
	{
		m_nScrollSetting = m_nListSelected;
		m_nScrollTick = 0;
	}
	if (m_Mode == ModeSettings && m_nSettingsRow != m_nScrollSetting)
	{
		m_nScrollSetting = m_nSettingsRow;	// configuración: otra fila, desde el principio
		m_nScrollTick = 0;
	}
	if (m_Mode == ModeChoice && m_nChoiceSelected != m_nScrollChoice)
	{
		m_nScrollChoice = m_nChoiceSelected;	// lista: otra opción, otra vez desde el principio
		m_nScrollTick = 0;
	}
	m_nScrollTick++;

	if (m_Mode == ModeClosed)
	{
		return;
	}

	// panel centrado en la imagen (cabe en los bordes "completo" y "enorme")
	const int x0 = (SCREEN_WIDTH - PANEL_COLS * 8) / 2;
	const int y0 = (SCREEN_HEIGHT - PANEL_ROWS * 8) / 2;

	m_pVideo->FillRect (pScreen, x0 - 2, y0 - 2, PANEL_COLS * 8 + 4, PANEL_ROWS * 8 + 4, COLOR_UI_TEXT);
	m_pVideo->FillRect (pScreen, x0, y0, PANEL_COLS * 8, PANEL_ROWS * 8, COLOR_UI_PANEL);

	const int tx = x0 + 8;
	#define ROW_Y(n)	(y0 + (n) * 8)

	if (m_Mode == ModeHelp)
	{
		CString HelpTitle;
		HelpTitle.Format ("ZXMetalCircle %s - %s", ZXCIRCLE_VERSION, T ("Ayuda"));
		m_pVideo->DrawText (pScreen, tx, ROW_Y (1), HelpTitle, COLOR_UI_TITLE, COLOR_UI_PANEL);

		unsigned nRow = 3;
		for (unsigned i = 0; i < MENU_HELP_LINES; i++)
		{
			if (m_Help[i][0] != '\0')
			{
				m_pVideo->DrawText (pScreen, tx, ROW_Y (nRow++), m_Help[i],
						    COLOR_UI_TEXT, COLOR_UI_PANEL, TEXT_COLS);
			}
		}

		// las teclas de esta pantalla, en amarillo y separadas por una fila
		static const struct { const char *pKey; const char *pText; } MenuKeys[] =
		{
			{"ENTER", N_("Cintas / ficheros")},
			{"C",     N_("Configuración")},
			{"U",     N_("Unidades")},
			{"P",     N_("Pokes y trucos")},
			{"T",     N_("Todas las teclas...")},
		};
		nRow++;
		for (unsigned i = 0; i < sizeof MenuKeys / sizeof MenuKeys[0]; i++)
		{
			CString Line;
			Line.Format ("%-7s %s", MenuKeys[i].pKey, T (MenuKeys[i].pText));
			m_pVideo->DrawText (pScreen, tx, ROW_Y (nRow++), Line,
					    COLOR_UI_TITLE, COLOR_UI_PANEL, TEXT_COLS);
		}

		// el estado, pegado abajo con una fila libre encima de la barra
		unsigned nStatusLines = 0;
		for (unsigned i = 0; i < MENU_STATUS_LINES; i++)
		{
			if (m_Status[i][0] != '\0')
			{
				nStatusLines++;
			}
		}
		unsigned nStatusRow = PANEL_ROWS - 3 - nStatusLines;
		nRow = nStatusRow > nRow ? nStatusRow : nRow + 1;
		for (unsigned i = 0; i < MENU_STATUS_LINES; i++)
		{
			if (m_Status[i][0] != '\0')
			{
				DrawMarked (pScreen, tx, ROW_Y (nRow++), m_Status[i],
					    COLOR_UI_HILITE, COLOR_UI_VALUE, COLOR_UI_PANEL, TEXT_COLS);
			}
		}

		// ESC a la izquierda y A a la derecha
		m_pVideo->DrawText (pScreen, tx, ROW_Y (PANEL_ROWS - 2), T ("ESC volver"),
				    COLOR_UI_TITLE, COLOR_UI_PANEL, TEXT_COLS);
		const char *pAbout = T ("S Sistema   A Acerca de");
		unsigned nAboutCols = UTF8Length (pAbout);
		if (nAboutCols > TEXT_COLS)
		{
			nAboutCols = TEXT_COLS;
		}
		m_pVideo->DrawText (pScreen, tx + (TEXT_COLS - nAboutCols) * 8, ROW_Y (PANEL_ROWS - 2), pAbout,
				    COLOR_UI_TITLE, COLOR_UI_PANEL, nAboutCols);
		return;
	}

	if (m_Mode == ModeKeyList)
	{
		unsigned nPage = m_nKeyListPage < m_nKeyListPages ? m_nKeyListPage : 0;
		CString Title;
		Title.Format (T ("Teclas %u/%u: %s"), nPage + 1, m_nKeyListPages, m_KeyListTitle[nPage]);
		m_pVideo->DrawText (pScreen, tx, ROW_Y (1), Title, COLOR_UI_TITLE, COLOR_UI_PANEL, TEXT_COLS);

		const unsigned nKeyCols = 12;
		for (unsigned i = 0; i < m_nKeyListLines[nPage] && 3 + i < PANEL_ROWS - 3; i++)
		{
			int y = ROW_Y (3 + i);
			if (m_KeyListKey[nPage][i][0] == '\x01')
			{
				m_pVideo->DrawText (pScreen, tx, y, m_KeyListText[nPage][i], COLOR_UI_DIR, COLOR_UI_PANEL, TEXT_COLS);
			}
			else
			{
				m_pVideo->DrawText (pScreen, tx, y, m_KeyListKey[nPage][i], COLOR_UI_VALUE, COLOR_UI_PANEL, nKeyCols - 1);
				m_pVideo->DrawText (pScreen, tx + nKeyCols * 8, y, m_KeyListText[nPage][i],
						    COLOR_UI_TEXT, COLOR_UI_PANEL, TEXT_COLS - nKeyCols);
			}
		}

		m_pVideo->DrawText (pScreen, tx, ROW_Y (PANEL_ROWS - 2), T ("RePág/AvPág página    ESC volver"),
				    COLOR_UI_TITLE, COLOR_UI_PANEL, TEXT_COLS);
		return;
	}

	if (m_Mode == ModeUnits)
	{
		static const char *Labels[UNIT_MICRODRIVE] =
			{N_("Cinta"), N_("Disquete A:"), N_("Disquete B:"), N_("Disco duro"), N_("Cartucho IF2")};
		m_pVideo->DrawText (pScreen, tx, ROW_Y (1), T ("Unidades"), COLOR_UI_TITLE, COLOR_UI_PANEL, TEXT_COLS);
		unsigned Order[UNIT_COUNT];
		unsigned nUnits = UnitOrder (Order);
		if (   (m_nUnitSelected >= UNIT_DISK_C && !m_bFourDrives)
		    || (m_bSAMDrives && m_nUnitSelected > UNIT_HARDDISK))
		{
			m_nUnitSelected = Order[0];
		}
		for (unsigned nPos = 0; nPos < nUnits; nPos++)
		{
			unsigned i = Order[nPos];
			CString Label;
			if (m_bSAMDrives && IS_UNIT_DISK (i))
			{
				Label = i == UNIT_DISK_A ? T ("Disquete 1:") : T ("Disquete 2:");
			}
			else if (i == UNIT_DISK_C || i == UNIT_DISK_D)
			{
				Label = i == UNIT_DISK_C ? T ("Disquete C:") : T ("Disquete D:");
			}
			else if (i < UNIT_MICRODRIVE)
			{
				Label = T (Labels[i]);
			}
			else
			{
				Label.Format (T ("Microdrive %u"), i - UNIT_MICRODRIVE + 1);
			}
			// nombre sin la carpeta, en UTF-8 (como en la SD)
			const char *pName = m_UnitName[i];
			for (const char *p = m_UnitName[i]; *p != '\0'; p++)
			{
				if (*p == '/')
				{
					pName = p + 1;
				}
			}
			char Name[MENU_PATH_LEN];
			boolean bEmpty = *pName == '\0';
			if (bEmpty)
			{
				strcpy (Name, i == UNIT_TAPE ? T ("(vacía)") : T ("(vacío)"));
			}
			else
			{
				SDNameToUTF8 (pName, Name, sizeof Name);
			}

			CString Line (Label);

			unsigned nRow = 3 + nPos + (i >= UNIT_MICRODRIVE && i < UNIT_DISK_C ? 1 : 0);
			boolean bSel = i == m_nUnitSelected;
			if (bSel)
			{
				m_pVideo->FillRect (pScreen, tx - 2, ROW_Y (nRow) - 1, TEXT_COLS * 8 + 4, 10, COLOR_UI_HILITE);
			}
			// unidad en blanco; lo montado en verde y "(vacío)" en gris
			m_pVideo->DrawText (pScreen, tx, ROW_Y (nRow), Line,
					    bSel ? COLOR_UI_PANEL : COLOR_UI_TEXT,
					    bSel ? COLOR_UI_HILITE : COLOR_UI_PANEL, 14);
			m_pVideo->DrawText (pScreen, tx + 14 * 8, ROW_Y (nRow), Name,
					    bSel ? COLOR_UI_PANEL : (bEmpty ? COLOR_UI_DIM : COLOR_UI_VALUE),
					    bSel ? COLOR_UI_HILITE : COLOR_UI_PANEL, TEXT_COLS - 14);
		}
		m_pVideo->DrawText (pScreen, tx, ROW_Y (PANEL_ROWS - 4), T ("Lo montado aquí vale para esta sesión."),
				    COLOR_UI_DIM, COLOR_UI_PANEL, TEXT_COLS);
		m_pVideo->DrawText (pScreen, tx, ROW_Y (PANEL_ROWS - 2), T ("ENTER montar  SUPR vaciar  ESC volver"),
				    COLOR_UI_TITLE, COLOR_UI_PANEL, TEXT_COLS);
		return;
	}

	if (m_Mode == ModeTape && m_pTape != 0)
	{
		char Name[MENU_PATH_LEN];
		SDNameToUTF8 (m_pTape->GetName (), Name, sizeof Name);
		CString Title;
		Title.Format (T ("Cinta: %s"), Name);
		if (m_pTape->IsModified ())
		{
			Title.Append (" *");		// cambios sin guardar
		}
		m_pVideo->DrawText (pScreen, tx, ROW_Y (1), Title, COLOR_UI_TITLE, COLOR_UI_PANEL, TEXT_COLS);
		char Now[20];
		if (m_TapeMessage[0] == '\0' && FormatNow (Now, sizeof Now))	// fecha y hora a la derecha
		{
			m_pVideo->DrawText (pScreen, tx + (TEXT_COLS - NOW_COLS) * 8, ROW_Y (2), Now,
					    COLOR_UI_VALUE, COLOR_UI_PANEL, NOW_COLS);
		}
		if (m_TapeMessage[0] != '\0')
		{
			m_pVideo->DrawText (pScreen, tx, ROW_Y (2), m_TapeMessage, COLOR_UI_HILITE, COLOR_UI_PANEL, TEXT_COLS);
		}

		unsigned nCount = m_pTape->GetBlockCount ();
		unsigned nCurrent = m_pTape->GetBlock ();
		for (unsigned i = 0; i < TAPE_LIST_LINES && m_nTapeTop + i < nCount; i++)
		{
			unsigned nBlock = m_nTapeTop + i;
			CString Line;
			boolean bHighlight;
			FormatTapeBlock (m_pTape, nBlock, &Line, &bHighlight);

			// ">" marca dónde está la cinta ahora
			CString Row;
			Row.Format ("%c%s", nBlock == nCurrent ? '>' : ' ', (const char *) Line);

			unsigned nRow = 3 + i;
			boolean bSel = nBlock == m_nTapeSelected;
			if (bSel)
			{
				m_pVideo->FillRect (pScreen, tx - 2, ROW_Y (nRow) - 1, TEXT_COLS * 8 + 4, 10, COLOR_UI_HILITE);
			}
			m_pVideo->DrawText (pScreen, tx, ROW_Y (nRow), Row,
					    bSel ? COLOR_UI_PANEL : (bHighlight ? COLOR_UI_TITLE : COLOR_UI_TEXT),
					    bSel ? COLOR_UI_HILITE : COLOR_UI_PANEL, TEXT_COLS);
		}

		CString Where;
		if (nCurrent < nCount)
		{
			Where.Format (T ("La cinta está en el bloque %u de %u"), nCurrent + 1, nCount);
		}
		else
		{
			Where.Format (T ("La cinta está al final (%u bloques)"), nCount);
		}
		if (m_TapeClip[0] != '\0')
		{
			m_pVideo->DrawText (pScreen, tx, ROW_Y (PANEL_ROWS - 6), m_TapeClip, COLOR_UI_HILITE,
					    COLOR_UI_PANEL, TEXT_COLS);
		}
		m_pVideo->DrawText (pScreen, tx, ROW_Y (PANEL_ROWS - 5), Where, COLOR_UI_DIM, COLOR_UI_PANEL, TEXT_COLS);
		m_pVideo->DrawText (pScreen, tx, ROW_Y (PANEL_ROWS - 4),
				    m_pTape->IsInverted () ? T ("P polaridad: INVERTIDA") : T ("P polaridad: normal"),
				    COLOR_UI_TITLE, COLOR_UI_PANEL, TEXT_COLS);	// tecla que se puede pulsar
		if (m_bFileChanges)
		{
			m_pVideo->DrawText (pScreen, tx, ROW_Y (PANEL_ROWS - 3),
					    m_TapeClip[0] != '\0' ? T ("F2: pegar delante o detrás...")
								 : T ("F2: copiar, mover, borrar, renombrar"),
					    COLOR_UI_TITLE, COLOR_UI_PANEL, TEXT_COLS);
		}
		m_pVideo->DrawText (pScreen, tx, ROW_Y (PANEL_ROWS - 2), T ("ENTER poner aquí  Inicio/Fin  ESC volver"),
				    COLOR_UI_TITLE, COLOR_UI_PANEL, TEXT_COLS);
		return;
	}

	if (m_Mode == ModeCustom)
	{
		m_pVideo->DrawText (pScreen, tx, ROW_Y (1), m_CustomTitle, COLOR_UI_TITLE, COLOR_UI_PANEL, TEXT_COLS);
		if (m_pCustomDraw != 0)
		{
			(*m_pCustomDraw) (pScreen, tx, ROW_Y (3), TEXT_COLS, PANEL_ROWS - 6, m_pCustomParam);
		}
		m_pVideo->DrawText (pScreen, tx, ROW_Y (PANEL_ROWS - 2), m_CustomFooter,
				    COLOR_UI_TITLE, COLOR_UI_PANEL, TEXT_COLS);
		return;
	}

	if (m_Mode == ModeSystem)
	{
		CString Title;
		Title.Format ("ZXMetalCircle %s - %s", ZXCIRCLE_VERSION, T ("Sistema"));
		m_pVideo->DrawText (pScreen, tx, ROW_Y (1), Title, COLOR_UI_TITLE, COLOR_UI_PANEL, TEXT_COLS);
		for (unsigned i = 0; i < MENU_SYSTEM_LINES && 3 + i < PANEL_ROWS - 3; i++)
		{
			if (m_System[i][0] == '#')		// título de un grupo
			{
				m_pVideo->DrawText (pScreen, tx, ROW_Y (3 + i), m_System[i] + 1,
						    COLOR_UI_TITLE, COLOR_UI_PANEL, TEXT_COLS);
			}
			else if (m_System[i][0] != '\0')
			{
				DrawMarked (pScreen, tx, ROW_Y (3 + i), m_System[i],
					    COLOR_UI_TEXT, COLOR_UI_VALUE, COLOR_UI_PANEL, TEXT_COLS);
			}
		}
		m_pVideo->DrawText (pScreen, tx, ROW_Y (PANEL_ROWS - 2), T ("ESC volver   H prueba 50/60 Hz"),
				    COLOR_UI_TITLE, COLOR_UI_PANEL, TEXT_COLS);
		return;
	}

	if (m_Mode == ModeAbout)
	{
		CString Title;
		Title.Format ("ZXMetalCircle %s", ZXCIRCLE_VERSION);
		m_pVideo->DrawText (pScreen, tx, ROW_Y (1), Title, COLOR_UI_TITLE, COLOR_UI_PANEL, TEXT_COLS);
		for (unsigned i = 0; i < ABOUT_VISIBLE && m_nAboutTop + i < ABOUT_LINES; i++)
		{
			const char *pLine = T (AboutLines[m_nAboutTop + i]);
			boolean bHeading = pLine[0] != '\0';	// títulos: todo en mayúsculas
			for (const u8 *p = (const u8 *) pLine; *p != '\0'; p++)
			{
				if (   (*p >= 'a' && *p <= 'z')
				    || (*p == 0xC3 && p[1] >= 0x9F)			// ß à-ÿ
				    || (*p == 0xD0 && p[1] >= 0xB0)			// а-п
				    || (*p == 0xD1 && p[1] >= 0x80 && p[1] <= 0x9F))	// р-я ё
				{
					bHeading = FALSE;
				}
			}
			m_pVideo->DrawText (pScreen, tx, ROW_Y (3 + i), pLine,
					    bHeading ? COLOR_UI_TITLE : COLOR_UI_TEXT, COLOR_UI_PANEL, TEXT_COLS);
		}
		CString Pos;
		Pos.Format ("%u-%u/%u", m_nAboutTop + 1,
			    m_nAboutTop + ABOUT_VISIBLE < ABOUT_LINES ? m_nAboutTop + ABOUT_VISIBLE : (unsigned) ABOUT_LINES,
			    (unsigned) ABOUT_LINES);
		m_pVideo->DrawText (pScreen, tx + (TEXT_COLS - 9) * 8, ROW_Y (1), Pos, COLOR_UI_TEXT, COLOR_UI_PANEL, 9);
		m_pVideo->DrawText (pScreen, tx, ROW_Y (PANEL_ROWS - 2), T ("Cursores y RePág/AvPág   ESC volver"),
				    COLOR_UI_TITLE, COLOR_UI_PANEL, TEXT_COLS);
		return;
	}

	if (m_Mode == ModeProgress)
	{
		m_pVideo->DrawText (pScreen, tx, ROW_Y (1), m_InputTitle, COLOR_UI_TITLE, COLOR_UI_PANEL, TEXT_COLS);
		m_pVideo->DrawText (pScreen, tx, ROW_Y (3), m_InputHelp[0], COLOR_UI_DIM, COLOR_UI_PANEL, TEXT_COLS);
		m_pVideo->DrawText (pScreen, tx, ROW_Y (4), m_InputHelp[1], COLOR_UI_DIM, COLOR_UI_PANEL, TEXT_COLS);

		// la barra y el tanto por ciento
		unsigned nPercent = m_nProgressTotal > 0 ? (unsigned) (m_nProgressDone * 100 / m_nProgressTotal) : 0;
		const unsigned nBarWidth = (TEXT_COLS - 6) * 8;
		m_pVideo->FillRect (pScreen, tx, ROW_Y (6), nBarWidth, 8, COLOR_UI_DIM);
		m_pVideo->FillRect (pScreen, tx, ROW_Y (6), nBarWidth * nPercent / 100, 8, COLOR_UI_HILITE);
		CString Text;
		Text.Format ("%3u %%", nPercent);
		m_pVideo->DrawText (pScreen, tx + nBarWidth + 8, ROW_Y (6), Text, COLOR_UI_VALUE, COLOR_UI_PANEL, 5);

		// cuánto lleva: en KB hasta 10 MB, luego en MB
		if (m_nProgressTotal >= 10 * 1024 * 1024)
		{
			Text.Format (T ("%u de %u MB"), (unsigned) (m_nProgressDone >> 20), (unsigned) (m_nProgressTotal >> 20));
		}
		else
		{
			Text.Format (T ("%u de %u KB"), (unsigned) (m_nProgressDone >> 10), (unsigned) ((m_nProgressTotal + 1023) >> 10));
		}
		m_pVideo->DrawText (pScreen, tx, ROW_Y (7), Text, COLOR_UI_TEXT, COLOR_UI_PANEL, TEXT_COLS);
		m_pVideo->DrawText (pScreen, tx, ROW_Y (9), T ("Si se cancela o falla, no queda"), COLOR_UI_DIM, COLOR_UI_PANEL, TEXT_COLS);
		m_pVideo->DrawText (pScreen, tx, ROW_Y (10), T ("ningún fichero a medias."), COLOR_UI_DIM, COLOR_UI_PANEL, TEXT_COLS);
		m_pVideo->DrawText (pScreen, tx, ROW_Y (PANEL_ROWS - 2), T ("ESC cancelar"), COLOR_UI_TITLE, COLOR_UI_PANEL, TEXT_COLS);
		return;
	}

	if (m_Mode == ModeInput)
	{
		m_pVideo->DrawText (pScreen, tx, ROW_Y (1), m_InputTitle, COLOR_UI_TITLE, COLOR_UI_PANEL, TEXT_COLS);
		m_pVideo->FillRect (pScreen, tx - 2, ROW_Y (4) - 1, TEXT_COLS * 8 + 4, 10, COLOR_UI_HILITE);
		if (m_bInputText)
		{
			// texto libre: se ve el trozo donde está el cursor (subrayado);
			// va en UTF-8, así que se cuentan letras, no bytes
			const unsigned nCols = TEXT_COLS - 3;
			unsigned nCursorChar = 0;
			for (unsigned i = 0; i < m_nInputCursor; i = NextChar (m_InputBuf, i))
			{
				nCursorChar++;
			}
			unsigned nFirst = nCursorChar >= nCols ? nCursorChar - nCols + 1 : 0;
			char UTF8[TEXT_COLS * 4 + 8] = "> ";
			unsigned n = 2, nChar = 0;
			for (unsigned i = 0; m_InputBuf[i] != '\0' && nChar < nFirst + nCols; nChar++)
			{
				unsigned nNext = NextChar (m_InputBuf, i);
				if (nChar >= nFirst && n + (nNext - i) < sizeof UTF8)
				{
					if (m_bInputHidden)
					{
						UTF8[n++] = '*';
					}
					else
					{
						memcpy (UTF8 + n, m_InputBuf + i, nNext - i);
						n += nNext - i;
					}
				}
				i = nNext;
			}
			UTF8[n] = '\0';
			m_pVideo->DrawText (pScreen, tx, ROW_Y (4), UTF8, COLOR_UI_PANEL, COLOR_UI_HILITE, TEXT_COLS);
			if (nFirst > 0)
			{
				m_pVideo->DrawText (pScreen, tx, ROW_Y (4), "<", COLOR_UI_PANEL, COLOR_UI_HILITE, 1);
			}
			m_pVideo->FillRect (pScreen, tx + (2 + nCursorChar - nFirst) * 8, ROW_Y (4) + 7, 8, 2,
					    COLOR_UI_PANEL);
		}
		else
		{
			CString Line;
			Line.Format ("> %s_", m_InputBuf);
			m_pVideo->DrawText (pScreen, tx, ROW_Y (4), Line, COLOR_UI_PANEL, COLOR_UI_HILITE, TEXT_COLS);
		}
		m_pVideo->DrawText (pScreen, tx, ROW_Y (7), m_InputHelp[0], COLOR_UI_TEXT, COLOR_UI_PANEL, TEXT_COLS);
		m_pVideo->DrawText (pScreen, tx, ROW_Y (8), m_InputHelp[1], COLOR_UI_TEXT, COLOR_UI_PANEL, TEXT_COLS);
		m_pVideo->DrawText (pScreen, tx, ROW_Y (PANEL_ROWS - 2), m_InputFooter[0] != '\0' ? m_InputFooter : T ("ENTER pulsar  BORRAR corregir  ESC salir"),
				    COLOR_UI_TITLE, COLOR_UI_PANEL, TEXT_COLS);
		return;
	}

	if (m_Mode == ModeList)
	{
		m_pVideo->DrawText (pScreen, tx, ROW_Y (1), m_ListTitle, COLOR_UI_TITLE, COLOR_UI_PANEL, TEXT_COLS);
		for (unsigned i = m_nListTop; i < m_nListCount && i < m_nListTop + MENU_LIST_ROWS; i++)
		{
			boolean bSel = i == m_nListSelected;
			int y = ROW_Y (3 + 2 * (i - m_nListTop));
			if (bSel)
			{
				m_pVideo->FillRect (pScreen, tx - 2, y - 1, TEXT_COLS * 8 + 4, 10, COLOR_UI_HILITE);
			}
			u8 nBack = bSel ? COLOR_UI_HILITE : COLOR_UI_PANEL;
			m_pVideo->DrawText (pScreen, tx, y, m_ListLabel[i], bSel ? COLOR_UI_PANEL : COLOR_UI_TEXT, nBack, 18);
			// el valor de la fila elegida, si no cabe, se desplaza
			const char *pValue = m_ListValue[i];
			unsigned nLen = UTF8Length (pValue);
			const unsigned nCols = TEXT_COLS - 19;
			if (bSel && nLen > nCols)
			{
				unsigned nSkip = ScrollOffset (nLen - nCols);
				while (nSkip > 0 && *pValue != '\0')
				{
					pValue++;
					while ((*pValue & 0xC0) == 0x80)
					{
						pValue++;
					}
					nSkip--;
				}
			}
			m_pVideo->DrawText (pScreen, tx + 19 * 8, y, pValue, bSel ? COLOR_UI_PANEL : COLOR_UI_VALUE, nBack, nCols);
		}
		if (m_nListCount > MENU_LIST_ROWS)		// dónde se está
		{
			CString Pos;
			Pos.Format ("%u/%u", m_nListSelected + 1, m_nListCount);
			m_pVideo->DrawText (pScreen, tx + (TEXT_COLS - Pos.GetLength ()) * 8, ROW_Y (PANEL_ROWS - 6), Pos,
					    COLOR_UI_DIM, COLOR_UI_PANEL, TEXT_COLS);
		}
		m_pVideo->DrawText (pScreen, tx, ROW_Y (PANEL_ROWS - 6), m_ListNote, COLOR_UI_VALUE, COLOR_UI_PANEL, TEXT_COLS - 7);
		m_pVideo->DrawText (pScreen, tx, ROW_Y (PANEL_ROWS - 4), m_ListHelp[0], COLOR_UI_TITLE, COLOR_UI_PANEL, TEXT_COLS);
		m_pVideo->DrawText (pScreen, tx, ROW_Y (PANEL_ROWS - 2), m_ListHelp[1], COLOR_UI_TITLE, COLOR_UI_PANEL, TEXT_COLS);
		return;
	}

	if (m_Mode == ModeChoice)
	{
		boolean bLong = m_nChoices > ChoiceRows ();
		const unsigned nFirstRow = m_ChoiceNote[0] != '\0' ? 5 : 3;	// con aviso, debajo de él
		m_pVideo->DrawText (pScreen, tx, ROW_Y (3), m_ChoiceNote, COLOR_UI_VALUE, COLOR_UI_PANEL, TEXT_COLS);
		CString Pos;
		if (bLong)
		{
			Pos.Format ("%u/%u", m_nChoiceSelected + 1, m_nChoices);	// dónde se está
		}
		unsigned nPosCols = bLong ? Pos.GetLength () + 1 : 0;
		m_pVideo->DrawText (pScreen, tx, ROW_Y (1), m_ChoiceTitle, COLOR_UI_TITLE, COLOR_UI_PANEL,
				    TEXT_COLS - nPosCols);
		if (bLong)
		{
			m_pVideo->DrawText (pScreen, tx + (TEXT_COLS - nPosCols + 1) * 8, ROW_Y (1), Pos,
					    COLOR_UI_VALUE, COLOR_UI_PANEL, nPosCols);
		}
		const unsigned nNameCols = TEXT_COLS - 2;	// tras el número y el espacio
		for (unsigned i = m_nChoiceTop; i < m_nChoices && i < m_nChoiceTop + ChoiceRows (); i++)
		{
			boolean bSel = i == m_nChoiceSelected;
			u8 nInk = bSel ? COLOR_UI_PANEL : COLOR_UI_TEXT;
			u8 nPaper = bSel ? COLOR_UI_HILITE : COLOR_UI_PANEL;
			int y = ROW_Y (nFirstRow + 2 * (i - m_nChoiceTop));
			if (bSel)
			{
				m_pVideo->FillRect (pScreen, tx - 2, y - 1, TEXT_COLS * 8 + 4, 10, COLOR_UI_HILITE);
			}

			// su tecla (1-9, 0, A-Z); en las listas de más de 36, ninguna
			char Number[4] = {ChoiceKey (i), ' ', '\0', '\0'};
			if (Number[0] == 0)
			{
				Number[0] = ' ';
			}
			m_pVideo->DrawText (pScreen, tx, y, Number, nInk, nPaper, 2);

			// Con partes de color: las demás, con DrawMarked; la elegida, sin las marcas
			char Plain[sizeof m_Choice[i]];
			const char *pName = m_Choice[i];
			if (m_bChoiceMarked)
			{
				if (!bSel)
				{
					DrawMarked (pScreen, tx + 2 * 8, y, pName, nInk, COLOR_UI_VALUE, nPaper, nNameCols);
					continue;
				}
				unsigned n = 0;
				for (const char *p = pName; *p != '\0'; p++)
				{
					if (*p != '|' && *p != '~' && *p != '^')
					{
						Plain[n++] = *p;
					}
				}
				Plain[n] = '\0';
				pName = Plain;
			}

			// Si el nombre no cabe, el de la opción elegida se desplaza poco a
			// poco (como en el selector de ficheros) y los demás acaban en '>'
			unsigned nLen = UTF8Length (pName);
			if (nLen > nNameCols)
			{
				if (bSel)
				{
					unsigned nSkip = ScrollOffset (nLen - nNameCols);
					while (nSkip > 0 && *pName != '\0')
					{
						pName++;
						while ((*pName & 0xC0) == 0x80)	// sin partir un carácter UTF-8
						{
							pName++;
						}
						nSkip--;
					}
				}
				else
				{
					m_pVideo->DrawText (pScreen, tx + (TEXT_COLS - 1) * 8, y, ">", nInk, nPaper, 1);
				}
			}
			m_pVideo->DrawText (pScreen, tx + 2 * 8, y, pName, nInk, nPaper,
					    bSel || nLen <= nNameCols ? nNameCols : nNameCols - 1);
		}
		if (!m_bChoiceInfo)
		{
			m_pVideo->DrawText (pScreen, tx, ROW_Y (PANEL_ROWS - 2),
					      m_bModelChoice && m_nModelFamily >= 0 && m_nModelSetting < 0
					    ? T ("1-9 elegir  ESPACIO opciones  0 marcas")
					    : m_bModelChoice && m_nModelFamily >= 0 ? T ("1-9: elegir  0: otra marca  ESC: volver")
					    : m_nChoices > MENU_CHOICE_KEYS ? T ("ENTER: elegir  RePág/AvPág  ESC: seguir")
					    : m_nChoices > ChoiceRows () ? T ("0-9 A-Z ENTER  RePág/AvPág  ESC: seguir")
					    : m_nChoices > 10 ? T ("ENTER, 0-9, A-Z: elegir   ESC: seguir")
					    : m_nChoices == 10 ? T ("ENTER o 0-9: elegir   ESC: seguir")
							       : T ("ENTER o 1-9: elegir   ESC: seguir"),
					    COLOR_UI_TITLE, COLOR_UI_PANEL, TEXT_COLS);
		}
		return;
	}

	if (m_Mode == ModeSettings)
	{
		CString Title;
		if (m_nSettingsPage == SETTINGS_MODEL_PAGE)
		{
			Title.Format (T ("Opciones del %s"), m_pSettings->GetModelName ());
		}
		else
		{
			Title.Format (T ("Configuración %u/%u: %s"), m_nSettingsPage + 1, CSettings::GetPageCount (),
				      CSettings::GetPageTitle (m_nSettingsPage));
		}
		if (m_bSettingsTitle && !m_bEditing)
		{
			// la barra en el título, de borde a borde, con < y > en los
			// márgenes (el título ya ocupa casi toda la fila)
			m_pVideo->FillRect (pScreen, x0, ROW_Y (1) - 1, PANEL_COLS * 8, 10, COLOR_UI_HILITE);
			m_pVideo->DrawText (pScreen, x0, ROW_Y (1), "<", COLOR_UI_PANEL, COLOR_UI_HILITE, 1);
			m_pVideo->DrawText (pScreen, tx, ROW_Y (1), Title, COLOR_UI_PANEL, COLOR_UI_HILITE, TEXT_COLS);
			m_pVideo->DrawText (pScreen, tx + TEXT_COLS * 8, ROW_Y (1), ">", COLOR_UI_PANEL, COLOR_UI_HILITE, 1);
		}
		else
		{
			m_pVideo->DrawText (pScreen, tx, ROW_Y (1), Title, COLOR_UI_TITLE, COLOR_UI_PANEL, TEXT_COLS);
		}

		// en «Máquina», la de ahora si no es la de «Modelo al arrancar» (al
		// cargar un snapshot, un disco duro… cambia la máquina, no la opción)
		const char *pRunning = m_nSettingsPage == 0 ? m_pSettings->GetRunningModelName () : 0;
		if (pRunning != 0)
		{
			CString Now;
			const char *pFrom = m_pSettings->GetRunningModelFrom ();
			if (*pFrom != '\0')
			{
				Now.Format (T ("Ahora: %s (de %s)"), pRunning, pFrom);
			}
			else
			{
				Now.Format (T ("Ahora: %s"), pRunning);
			}
			// bajo el título (con 2 píxeles más, el fondo de la primera fila
			// tapaba su parte de abajo); si no cabe, se desplaza poco a poco,
			// como los valores largos
			const char *pNow = Now;
			unsigned nNowLen = UTF8Length (Now);
			if (nNowLen > TEXT_COLS)
			{
				unsigned nSkip = ScrollOffset (nNowLen - TEXT_COLS);
				while (nSkip > 0 && *pNow != '\0')
				{
					pNow++;
					while ((*pNow & 0xC0) == 0x80)	// sin partir un carácter UTF-8
					{
						pNow++;
					}
					nSkip--;
				}
			}
			m_pVideo->DrawText (pScreen, tx, ROW_Y (2), pNow, COLOR_UI_TITLE, COLOR_UI_PANEL, TEXT_COLS);
		}

		// (con «Ahora», la lista una fila más abajo, para que no se toquen)
		const unsigned nFirst = pRunning != 0 ? 4 : 3;
		unsigned Index[SETTINGS_MAX];
		unsigned nRows = SettingsOnPage (Index, SETTINGS_MAX);
		boolean bRestart = FALSE;
		boolean bSelApplies = TRUE;
		for (unsigned i = 0; i < nRows; i++)
		{
			const TSettingDef &Def = m_pSettings->GetDef (Index[i]);
			// etiqueta rellenada a 21 caracteres (no bytes: puede llevar acentos)
			const char *pLabel = T (Def.pLabel);
			CString Line;
			Line.Format ("%c%s", Def.bLive ? ' ' : '*', pLabel);
			CString Value;
			if (m_bEditing && i == m_nSettingsRow)
			{
				// escribiendo: lo escrito y el cursor (si no cabe, el final)
				size_t nLen = strlen (m_EditBuf);
				Value = m_EditBuf + (nLen > 15 ? nLen - 15 : 0);
				Value.Append ("_");
			}
			else
			{
				Value = m_pSettings->GetValueName (Index[i]);
			}
			bRestart |= !Def.bLive;
			boolean bSel = i == m_nSettingsRow && !m_bSettingsTitle;
			// en gris lo que no se usa con lo elegido (se puede cambiar igual)
			boolean bApplies = m_pSettings->IsApplicable (Index[i]);
			if (bSel)
			{
				// si el '>' del valor cae en la columna 40 (el margen derecho),
				// la barra llega hasta el borde del panel para cubrirlo entero
				unsigned nWidth = TEXT_COLS * 8 + 4;
				if (!m_bEditing && 23 + UTF8Length (Value) >= TEXT_COLS)
				{
					nWidth = TEXT_COLS * 8 + 10;
				}
				m_pVideo->FillRect (pScreen, tx - 2, ROW_Y (nFirst + 2 * i) - 1, nWidth, 10, COLOR_UI_HILITE);
				bSelApplies = bApplies;
			}
			// etiqueta en blanco y valor en verde (en gris si no se usa); en la
			// fila elegida, el valor entre < y > (se cambia con las flechas)
			u8 nBack = bSel ? COLOR_UI_HILITE : COLOR_UI_PANEL;
			m_pVideo->DrawText (pScreen, tx, ROW_Y (nFirst + 2 * i), Line,
					    bSel ? COLOR_UI_PANEL : (bApplies ? COLOR_UI_TEXT : COLOR_UI_DIM), nBack, 22);
			// si el valor de la fila elegida no cabe, se desplaza poco a poco
			// (como los nombres largos del selector y de las listas)
			const char *pValue = Value;
			unsigned nValueLen = UTF8Length (Value);
			if (bSel && !m_bEditing && nValueLen > TEXT_COLS - 23)
			{
				unsigned nSkip = ScrollOffset (nValueLen - (TEXT_COLS - 23));
				while (nSkip > 0 && *pValue != '\0')
				{
					pValue++;
					while ((*pValue & 0xC0) == 0x80)	// sin partir un carácter UTF-8
					{
						pValue++;
					}
					nSkip--;
				}
			}
			m_pVideo->DrawText (pScreen, tx + 23 * 8, ROW_Y (nFirst + 2 * i), pValue,
					    bSel ? COLOR_UI_PANEL : (bApplies ? COLOR_UI_VALUE : COLOR_UI_DIM), nBack, TEXT_COLS - 23);
			if (bSel && !m_bEditing && !CSettings::IsAction (Index[i]))	// las acciones no se cambian con las flechas
			{
				unsigned nEnd = 23 + UTF8Length (Value);
				m_pVideo->DrawText (pScreen, tx + 22 * 8, ROW_Y (nFirst + 2 * i), "<", COLOR_UI_PANEL, nBack, 1);
				if (nEnd <= TEXT_COLS)
				{
					m_pVideo->DrawText (pScreen, tx + nEnd * 8, ROW_Y (nFirst + 2 * i), ">", COLOR_UI_PANEL, nBack, 1);
				}
			}
		}

		// Las líneas de estado, cada una en su sitio (cada dos filas desde la
		// segunda libre); si no caben así, solo las que salen, cada dos filas
		// tras una libre; y si tampoco, repartidas entre la lista y el pie (o
		// la ayuda de lo que se escribe) con el mismo hueco encima, entre
		// ellas y debajo, al píxel (las que no quepan sin pisarse, fuera)
		struct { boolean bShow; const char *pText; u32 nColor; } Status[] =
		{
			{bRestart,				T ("* se aplica al reiniciar la Pi"),	COLOR_UI_TEXT},
			{m_pSettings->IsDirty (),		T ("Hay cambios sin guardar (G)"),	COLOR_UI_HILITE},
			{!bSelApplies && !m_bEditing,		T ("No se usa con lo elegido ahora"),	COLOR_UI_DIM},
			{pRunning != 0 && !m_bEditing,		T ("Lo cargado cambia la máquina de ahora,"), COLOR_UI_DIM},
			{pRunning != 0 && !m_bEditing,		T ("no «Modelo al arrancar» (cmdline.txt)."), COLOR_UI_DIM}
		};
		const unsigned nStatus = sizeof Status / sizeof Status[0];
		unsigned nShown = 0;
		for (unsigned i = 0; i < nStatus; i++)
		{
			nShown += Status[i].bShow ? 1 : 0;
		}
		unsigned nFoot = m_bEditing ? PANEL_ROWS - 6 : PANEL_ROWS - 4;	// la primera fila del pie
		unsigned nLast = nFoot - 2;			// (con una libre antes del pie)
		unsigned nFree = nFirst + 2 * nRows;		// (la lista acaba en nFirst - 2 + 2 * nRows)
		int y = ROW_Y (nFree + 1);
		int nStep = 16;
		boolean bFixed = nFree + 1 + 2 * (nStatus - 1) <= nLast;	// cada una en su sitio
		unsigned nFit = nStatus;
		if (!bFixed && nShown > 0)
		{
			if (nFree + 2 * (nShown - 1) <= nLast)
			{
				y = ROW_Y (nFree);		// cada dos filas, tras una libre
			}
			else
			{
				// entre el final de la lista y el pie, con huecos iguales
				int nTop = ROW_Y (nFirst - 1 + 2 * nRows), nBottom = ROW_Y (nFoot);
				nFit = nShown;
				while (nFit > 0 && (int) (8 * nFit) > nBottom - nTop)
				{
					nFit--;
				}
				int nGap = nFit > 0 ? (nBottom - nTop - 8 * (int) nFit) / (int) (nFit + 1) : 0;
				y = nTop + nGap;
				nStep = 8 + nGap;
			}
		}
		for (unsigned i = 0, nDrawn = 0; i < nStatus; i++)
		{
			if (bFixed || Status[i].bShow)		// si no, seguidas: sin huecos
			{
				if (Status[i].bShow && nDrawn < nFit && (bFixed || y + 8 <= (int) ROW_Y (nFoot)))
				{
					m_pVideo->DrawText (pScreen, tx, y, Status[i].pText,
							    Status[i].nColor, COLOR_UI_PANEL, TEXT_COLS);
					nDrawn++;
				}
				y += nStep;
			}
		}

		if (m_bEditing)
		{
			boolean bPass = m_nSettingsRow < nRows && CSettings::IsPassword (Index[m_nSettingsRow]);
			boolean bHost = m_nSettingsRow < nRows && CSettings::IsHost (Index[m_nSettingsRow]);
			m_pVideo->DrawText (pScreen, tx, ROW_Y (PANEL_ROWS - 6),
					    bPass ? T ("Letras y números; SUPR la quita")
					    : bHost ? (m_bEditBad ? T ("No vale (p. ej. ntp.lan o 192.168.1.1)")
								  : T ("Nombre o IP; SUPR deja pool.ntp.org"))
					    : m_bEditBad ? T ("No es una IP válida (p. ej. 192.168.1.50)")
							 : T ("Números y punto; SUPR deja automática"),
					    m_bEditBad ? COLOR_UI_TITLE : COLOR_UI_DIM, COLOR_UI_PANEL, TEXT_COLS);
			m_pVideo->DrawText (pScreen, tx, ROW_Y (PANEL_ROWS - 4), T ("ENTER aceptar   ESC dejarla como estaba"),
					    COLOR_UI_TITLE, COLOR_UI_PANEL, TEXT_COLS);
		}
		else
		m_pVideo->DrawText (pScreen, tx, ROW_Y (PANEL_ROWS - 4),
				    m_bSettingsTitle ? T ("<- -> página   ENTER lista de páginas")
				    : m_nSettingsPage == SETTINGS_MODEL_PAGE ? T ("<- -> cambiar   ESC volver a Máquina")
						     : T ("<- -> cambiar   RePág/AvPág página"),
				    COLOR_UI_TITLE, COLOR_UI_PANEL, TEXT_COLS);
		m_pVideo->DrawText (pScreen, tx, ROW_Y (PANEL_ROWS - 2), T ("G guardar  R reiniciar la Pi  ESC volver"),
				    COLOR_UI_TITLE, COLOR_UI_PANEL, TEXT_COLS);
		return;
	}

	if (m_Mode == ModeKeyHelp)
	{
		static const char *KeyHelpLines[] =
		{
			N_("Teclado del PC     Spectrum"),
			"",
			N_("Mayúsculas         CAPS SHIFT"),
			"Ctrl               SYMBOL SHIFT",
			"Tab                EXTENDED MODE",
			"Esc                BREAK",
			N_("Retroceso          DELETE"),
			N_("Bloq Mayús         CAPS LOCK"),
			N_("Cursores           CAPS SHIFT + 5-8"),
			N_(", . - + ' < >      SYMBOL SHIFT + tecla"),
			N_("Teclado numérico   números y + - * / ."),
			"",
			N_("Con joystick activo, los cursores"),
			N_("son a la vez CS+5-8 y joystick"),
			N_("Windows / 0 num. disparo (página 5)"),
			"",
			N_("Teclado real (GPIO) o Recreated ZX:"),
			N_("botón o CS+SS+ENTER = modo extendido"),
			"(1-0 = F1-F10, SYMBOL SHIFT = Alt)",
			N_("Botón NMI: GPIO16 (pin 36)"),
			"",
			N_("Mando USB: Select cambia de joystick,"),
			N_("Start abre la ayuda"),
			N_("Ratón USB = ratón Kempston (si el"),
			N_("joystick no es Kempston)"),
		};

		// Con el ZX81 puesto (emulador de Paul Farrow): sus teclas
		static const char *ZX81HelpLines[] =
		{
			N_("Teclado del PC     ZX81"),
			"",
			N_("Mayúsculas         SHIFT"),
			"Enter              NEWLINE",
			N_("Retroceso          RUBOUT"),
			N_("Cursores           SHIFT + 5-8"),
			N_("Esc o Espacio      BREAK"),
			N_("Ctrl               . (punto)"),
			"",
			N_("Las palabras y los signos van en las"),
			N_("teclas del ZX81 (signos: SHIFT+tecla);"),
			N_("los signos del PC (, - +...) no valen"),
			"",
			N_("Distribución: la del ZX81 o la del 128"),
			N_("(configuración, página 4)"),
			N_("PRINT USR 8255: la del ZX81"),
			N_("PRINT USR 8252: la del 128"),
			"",
			N_("Volver al Spectrum: F11 (quitar el"),
			N_("cartucho) o F7 (elegir un modelo)"),
			"",
			N_("Emulador ZX81+ (C) Paul Farrow"),
			"www.fruitcake.plus.com",
		};

		// Con el ZX81 de verdad: su teclado
		static const char *RealZX81Lines[] =
		{
			N_("Teclado del PC     ZX81 y ZX80"),
			"",
			N_("Mayúsculas         SHIFT"),
			"Enter              NEWLINE",
			N_("Retroceso          RUBOUT (SHIFT+0)"),
			N_("Cursores           SHIFT + 5-8"),
			N_("Esc                BREAK (SPACE)"),
			N_("Ctrl               . (punto)"),
			"",
			N_("Las palabras, en sus teclas, como en"),
			N_("el ZX81 (K = LIST, P = PRINT...);"),
			N_("signos: SHIFT + tecla, o los del PC"),
			N_("(, ; : + - * / < > ? y ' como \")"),
			N_("funciones: FUNCTION (SHIFT+NEWLINE)"),
			N_("y la tecla; gráficos: SHIFT+9"),
			N_("Joystick Kempston, Fuller o Timex:"),
			N_("a las teclas 5-8 y 0 (como Cursor)"),
			"",
			N_("Teclado real (GPIO) o Recreated ZX:"),
			N_("el mismo de 40 teclas; SYMBOL SHIFT"),
			N_("es el . del ZX81"),
			"",
			N_("ZX80 de 4K: otras palabras en otras"),
			N_("teclas (las de su teclado), sin"),
			N_("FUNCTION ni GRAPHICS"),
			"",
			N_("Volver al Spectrum: F7 (elegir un"),
			N_("modelo)"),
		};

		// Con la ROM del TC2068/TS2068: sus seis palabras nuevas (las demás,
		// en las mismas teclas que el 48K). Van en los códigos de los signos
		// que sustituyen (~ | { } ©) y DELETE en el del Retroceso (0x0C)
		static const char *Timex2068Lines[] =
		{
			N_("Palabras del 2068: modo extendido"),
			N_("+ SYMBOL SHIFT + A FREE, F ON ERR,"),
			N_("G SOUND, P RESET, S STICK; DELETE:"),
			N_("Retroceso con el cursor K"),
			"",
		};
		const unsigned n2068 = sizeof Timex2068Lines / sizeof Timex2068Lines[0];
		const unsigned nInsert = 12;		// detrás de las teclas del PC
		const char *Lines2068[sizeof KeyHelpLines / sizeof KeyHelpLines[0] + n2068];
		const char **ppLines = m_bKeyHelpZX81 ? ZX81HelpLines : KeyHelpLines;
		unsigned nLines = m_bKeyHelpZX81 ? sizeof ZX81HelpLines / sizeof ZX81HelpLines[0]
						 : sizeof KeyHelpLines / sizeof KeyHelpLines[0];
		if (m_bKeyHelpRealZX81)
		{
			ppLines = RealZX81Lines;
			nLines = sizeof RealZX81Lines / sizeof RealZX81Lines[0];
		}
		if (m_bKeyHelp2068)
		{
			unsigned n = 0;
			for (unsigned i = 0; i < nLines; i++)
			{
				if (i == nInsert)
				{
					for (unsigned j = 0; j < n2068; j++)
					{
						Lines2068[n++] = Timex2068Lines[j];
					}
				}
				Lines2068[n++] = i == 0 ? N_("Teclado del PC     TC2068/TS2068") : KeyHelpLines[i];
			}
			ppLines = Lines2068;
			nLines = n;
		}

		m_pVideo->DrawText (pScreen, tx, ROW_Y (1),
				    m_bKeyHelpZX81 || m_bKeyHelpRealZX81 ? T ("ZXMetalCircle - Teclado del ZX81")
									 : T ("ZXMetalCircle - Ayuda de teclado"),
				    COLOR_UI_TITLE, COLOR_UI_PANEL);

		unsigned nRow = 3;
		for (unsigned i = 0; i < nLines; i++)
		{
			m_pVideo->DrawText (pScreen, tx, ROW_Y (nRow++), T (ppLines[i]),
					    i == 0 ? COLOR_UI_HILITE : COLOR_UI_TEXT, COLOR_UI_PANEL, TEXT_COLS);
		}

		m_pVideo->DrawText (pScreen, tx, ROW_Y (PANEL_ROWS - 2), T ("ESC/ENTER: volver"),
				    COLOR_UI_TITLE, COLOR_UI_PANEL);
		return;
	}

	// Navegador
	if (m_nUnitTarget >= 0)
	{
		static const char *Titles[UNIT_MICRODRIVE + 1] =
			{N_("Elige una cinta"), N_("Elige un disquete para A:"), N_("Elige un disquete para B:"),
			 N_("Elige una imagen de disco duro"), N_("Elige un cartucho del IF2"),
			 N_("Elige un cartucho de microdrive")};
		unsigned n = m_nUnitTarget < UNIT_MICRODRIVE ? m_nUnitTarget : UNIT_MICRODRIVE;
		const char *pTitle =   m_bSAMDrives && IS_UNIT_DISK (m_nUnitTarget) ? (  m_nUnitTarget == UNIT_DISK_A ? T ("Elige un disquete para el 1:")
								       : T ("Elige un disquete para el 2:"))
				     : m_nUnitTarget == UNIT_DISK_C ? T ("Elige un disquete para C:")
				     : m_nUnitTarget == UNIT_DISK_D ? T ("Elige un disquete para D:") : T (Titles[n]);
		m_pVideo->DrawText (pScreen, tx, ROW_Y (1), pTitle, COLOR_UI_TITLE, COLOR_UI_PANEL, TEXT_COLS);
	}
	else
	{
		m_pVideo->DrawText (pScreen, tx, ROW_Y (1), T ("ZXMetalCircle - Cintas y snapshots"),
				    COLOR_UI_TITLE, COLOR_UI_PANEL);
	}

	// Fecha y hora a la derecha de la ruta, si la Pi ya la tiene (no con un
	// mensaje, que va en lugar de la ruta y necesita toda la fila)
	char Now[20];
	unsigned nDirCols = TEXT_COLS;
	if (m_Error[0] == '\0' && FormatNow (Now, sizeof Now))
	{
		nDirCols = TEXT_COLS - NOW_COLS - 1;
		m_pVideo->DrawText (pScreen, tx + (TEXT_COLS - NOW_COLS) * 8, ROW_Y (2), Now,
				    COLOR_UI_VALUE, COLOR_UI_PANEL, NOW_COLS);
	}

	// Ruta actual (se recorta por la izquierda si es larga)
	const char *pDir = m_CurrentDir;
	size_t nDirLen = strlen (pDir);
	if (nDirLen > nDirCols)
	{
		pDir += nDirLen - nDirCols;
	}
	// los errores (de la SD o de un servidor TNFS) se muestran en lugar de la ruta
	if (m_Error[0] != '\0')
	{
		m_pVideo->DrawText (pScreen, tx, ROW_Y (2), m_Error, COLOR_UI_TITLE, COLOR_UI_PANEL, TEXT_COLS);
	}
	else
	{
		char DirUTF8[MENU_PATH_LEN * 2];
		SDNameToUTF8 (pDir, DirUTF8, sizeof DirUTF8);
		m_pVideo->DrawText (pScreen, tx, ROW_Y (2), DirUTF8, COLOR_UI_DIM, COLOR_UI_PANEL, nDirCols);
	}

	if (m_nEntries == 0)
	{
		m_pVideo->DrawText (pScreen, tx, ROW_Y (LIST_ROW), T ("(no hay ficheros que cargar)"),
				    COLOR_UI_DIM, COLOR_UI_PANEL);
	}

	for (unsigned nLine = 0; nLine < LIST_LINES; nLine++)
	{
		unsigned i = m_nTop + nLine;
		if (i >= m_nEntries)
		{
			break;
		}

		const TEntry *pEntry = &m_pEntries[m_Order[i]];
		boolean bSelected = i == m_nSelected;

		u8 nPaper = bSelected ? COLOR_UI_HILITE : COLOR_UI_PANEL;
		u8 nInk = bSelected ? COLOR_UI_HILITE_TEXT : (pEntry->bDir ? COLOR_UI_DIR : COLOR_UI_TEXT);

		// Texto de la entrada; los directorios van entre corchetes
		char Full[MENU_NAME_LEN + 3];
		unsigned nFull = 0;
		if (pEntry->bDir)
		{
			Full[nFull++] = '[';
		}
		for (const char *p = pEntry->Name; *p != '\0'; p++)
		{
			Full[nFull++] = *p;
		}
		if (pEntry->bDir)
		{
			Full[nFull++] = ']';
		}
		Full[nFull] = '\0';

		// los nombres de la SD (y los de internet) vienen en UTF-8: se cuentan
		// letras, no bytes
		// (los de internet, tal cual: si alguno viene en Latin-1, DrawText lo
		// pinta como tal)
		char Valid[MENU_NAME_LEN + 3];
		if (strncmp (m_CurrentDir, NET_ROOT, 4) != 0)
		{
			SDNameToUTF8 (Full, Valid, sizeof Valid);
		}
		else
		{
			strcpy (Valid, Full);
		}
		unsigned nChars = UTF8Length (Valid);

		// Si no cabe, la entrada seleccionada se desplaza poco a poco
		const char *pFrom = Valid;
		if (bSelected && nChars > TEXT_COLS)
		{
			for (unsigned nSkip = ScrollOffset (nChars - TEXT_COLS); nSkip > 0 && *pFrom != '\0'; nSkip--)
			{
				pFrom++;
				while (((u8) *pFrom & 0xC0) == 0x80)	// sin partir una letra
				{
					pFrom++;
				}
			}
		}

		char UTF8[TEXT_COLS * 4 + 1];
		unsigned n = 0, nCol = 0;
		for (const char *p = pFrom; *p != '\0' && nCol < TEXT_COLS; nCol++)
		{
			if (!bSelected && nChars > TEXT_COLS && nCol == TEXT_COLS - 1)
			{
				UTF8[n++] = '>';	// indica que el nombre sigue
				nCol++;
				break;
			}
			do
			{
				UTF8[n++] = *p++;
			}
			while (((u8) *p & 0xC0) == 0x80);
		}
		while (nCol < TEXT_COLS)
		{
			UTF8[n++] = ' ';	// rellena para que la barra ocupe todo el ancho
			nCol++;
		}
		UTF8[n] = '\0';
		m_pVideo->DrawText (pScreen, tx, ROW_Y (LIST_ROW + nLine), UTF8, nInk, nPaper);
	}

	// Barra de posición (abajo, a la derecha de la línea de datos del fichero)
	unsigned nPosCols = 0;
	if (m_nEntries > LIST_LINES)
	{
		char Pos[16];
		unsigned nPos = m_nSelected + 1;
		unsigned nLen = 0;
		char Digits[8];
		unsigned nDigits = 0;
		do { Digits[nDigits++] = '0' + nPos % 10; nPos /= 10; } while (nPos > 0);
		while (nDigits > 0) Pos[nLen++] = Digits[--nDigits];
		Pos[nLen++] = '/';
		nPos = m_nEntries;
		do { Digits[nDigits++] = '0' + nPos % 10; nPos /= 10; } while (nPos > 0);
		while (nDigits > 0) Pos[nLen++] = Digits[--nDigits];
		Pos[nLen] = '\0';

		m_pVideo->DrawText (pScreen, tx + (TEXT_COLS - nLen) * 8, ROW_Y (PANEL_ROWS - 5), Pos,
				    COLOR_UI_DIM, COLOR_UI_PANEL);
		nPosCols = nLen + 1;
	}

	// con F2 (no al elegir para una unidad ni en TNFS), una línea más
	boolean bF2 = m_nUnitTarget < 0 && m_bFileChanges && !IsRemote ();
	m_pVideo->DrawText (pScreen, tx, ROW_Y (PANEL_ROWS - (bF2 ? 4 : 3)), T ("ENTER cargar  ESC salir  BORRAR subir"),
			    COLOR_UI_TITLE, COLOR_UI_PANEL, TEXT_COLS);
	if (bF2)
	{
		boolean bClip = m_BrowserClip[0] != '\0';
		m_pVideo->DrawText (pScreen, tx, ROW_Y (PANEL_ROWS - 2),
				    bClip ? T ("F2: pegar aquí, renombrar, borrar...") : T ("F2: copiar, mover, renombrar, borrar..."),
				    COLOR_UI_TITLE, COLOR_UI_PANEL, TEXT_COLS);
		if (bClip)
		{
			m_pVideo->DrawText (pScreen, tx, ROW_Y (PANEL_ROWS - 5), m_BrowserClip, COLOR_UI_HILITE,
					    COLOR_UI_PANEL, TEXT_COLS - nPosCols);
		}
	}
	// tamaño, fecha y hora del fichero seleccionado (en lugar de lo que se va a copiar)
	if ((!bF2 || m_BrowserClip[0] == '\0') && m_nSelected < m_nEntries)
	{
		char Info[64];
		if (FormatFileInfo (&m_pEntries[m_Order[m_nSelected]], Info, sizeof Info))
		{
			m_pVideo->DrawText (pScreen, tx, ROW_Y (PANEL_ROWS - 5), Info, COLOR_UI_DIM,
					    COLOR_UI_PANEL, TEXT_COLS - nPosCols);
		}
	}
	// con red, la tecla de la búsqueda en ZXDB (F3)
	boolean bZXDBKey = m_nUnitTarget < 0 && CNetworkManager::IsNetRunning ();
	m_pVideo->DrawText (pScreen, tx, ROW_Y (PANEL_ROWS - (bF2 ? 3 : 2)),
			    bZXDBKey ? T ("Letra: saltar  RePág/AvPág  F3: ZXDB") : T ("Letra: saltar  RePág/AvPág: páginas"),
			    COLOR_UI_TITLE, COLOR_UI_PANEL, TEXT_COLS);
}
