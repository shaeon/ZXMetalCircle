//
// video.h - Salida de vídeo (framebuffer de la GPU, triple búfer), tamaño de
//           borde, scanlines y utilidades de dibujo
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _zx_video_h
#define _zx_video_h

#include "machine.h"
#include "palette.h"
#include "widelines.h"
#include <circle/bcmframebuffer.h>
#include <circle/types.h>

// Colores adicionales para la interfaz (después de los 16 del Spectrum)
#define COLOR_UI_PANEL		16
#define COLOR_UI_TEXT		17
#define COLOR_UI_HILITE		18
#define COLOR_UI_HILITE_TEXT	19
#define COLOR_UI_TITLE		20
#define COLOR_UI_DIM		21
#define COLOR_UI_DIR		22
#define COLOR_UI_VALUE		23		// valores (configuración, unidades, estado)
#define COLOR_UI_ALERT		24		// avisos graves (bajo voltaje, temperatura...)
#define COLOR_COUNT		25

// Tamaños de borde (los de JSpeccy)
enum TBorderSize
{
	BorderNone,		// 256 x 192
	BorderStandard,		// 320 x 240
	BorderFull,		// 352 x 296
	BorderHuge,		// 384 x 304
	BorderSizeCount
};

#include "videolayout.h"

struct TVisibleRect
{
	int x, y;		// esquina dentro de la imagen generada
	int nWidth, nHeight;
};

class CVideo
{
public:
	CVideo (void);
	~CVideo (void);

	// nDisplayWidth/Height: el tamaño de la pantalla si se sabe (tras cambiar
	// de modo, el del modo nuevo); 0: el que dice el firmware
	boolean Initialize (TBorderSize Border = BorderFull, boolean bScanlines = FALSE,
			    unsigned nDisplayWidth = 0, unsigned nDisplayHeight = 0);

	// Cambia el tamaño del borde y/o las scanlines (recrea el framebuffer)
	boolean SetMode (TBorderSize Border, boolean bScanlines);
	TBorderSize GetBorderSize (void) const	{ return m_Border; }
	boolean GetScanlines (void) const	{ return m_bScanlines; }
	boolean ScanlinesAvailable (void) const;	// la pantalla tiene resolución suficiente
	const TVisibleRect &GetVisibleRect (void) const	{ return m_Visible; }
	unsigned GetDisplayWidth (void) const	{ return m_nDisplayWidth; }	// la pantalla (HDMI)
	unsigned GetDisplayHeight (void) const	{ return m_nDisplayHeight; }
	unsigned MeasureRefresh (void);		// su frecuencia en Hz (0 = no se sabe); tarda ~0,1 s
	// En milésimas de Hz, contando nFrames cuadros (0 si no se puede); para
	// «Frecuencia exacta» (con 30 cuadros, unos 0,6 s, el error es de ~2 ppm)
	unsigned MeasureRefreshMilli (unsigned nFrames);
	static const char *GetBorderName (TBorderSize Border);

	// Muestra la parte visible de la imagen (cambio de página en el siguiente
	// refresco). pWide: las líneas de 512 (ver widelines.h), o 0
	void Present (const TPixel *pScreen, const TWideLines *pWide = 0);	// Render + Flip
	void Render (const TPixel *pScreen, const TWideLines *pWide = 0);	// a la página oculta
	void Flip (void);				// muestra esa página

	// Imagen preparada para las líneas de 512 (los Timex): cada píxel normal
	// ocupa al menos 2 columnas del framebuffer, y con aumentos impares se
	// usa el fraccionario (recrea el framebuffer)
	boolean SetWideMode (boolean bWide);
	boolean IsWideMode (void) const		{ return m_bWideMode; }
	unsigned GetPages (void) const		{ return m_nPages; }
	// Pi 5: la imagen la amplía el HVS (sin scanlines ni líneas de 512) en
	// vez de la CPU; bSmooth = filtrada (scaling_kernel 6 o 3), si no, nítida.
	// SetSmooth: TRUE si cambia (se aplica con el SetMode siguiente)
	boolean IsHvsScaled (void) const;
	boolean SetSmooth (boolean bSmooth);
	// Escalado entero sin scanlines (todos los píxeles iguales, con marco):
	// TRUE si cambia (se aplica con el SetMode siguiente)
	boolean SetIntegerScale (boolean bInteger);
	boolean GetIntegerScale (void) const	{ return m_bIntegerScale; }
	// Tele (compuesto, 576p/480p): cada píxel en 2 x 2, sin scanlines ni
	// escalado entero, y lo que no cabe del borde se recorta
	boolean IsTV (void) const		{ return IsTVFrame (m_nDisplayWidth, m_nDisplayHeight); }
	// Con un menú abierto en una tele NTSC (240 líneas) el menú, que es de
	// 296, no cabe en 2 x 2: se amplía como antes (se aplica con SetMode)
	void SetMenuMode (boolean bMenu)	{ m_bMenuMode = bMenu; }
	// Para la medida (bench=1): el framebuffer y cada cuánto se repite un
	// píxel (0 = aumento fraccionario)
	unsigned GetFBWidth (void) const	{ return m_nFBWidth; }
	unsigned GetFBHeight (void) const	{ return m_nFBHeight; }
	unsigned GetRepeat (void) const		{ return m_nRepeat; }

	// Utilidades de dibujo sobre una imagen SCREEN_WIDTH x SCREEN_HEIGHT.
	// Los colores son índices: 0-15 del Spectrum y COLOR_UI_* de la interfaz.
	// Fuente de la ROM (32-127) más las letras de Europa (ver BuildExtFont)
	void SetFont (const u8 *pFont)		{ m_pFont = pFont; BuildExtFont (); }
	void FillRect (TPixel *pScreen, int x, int y, int w, int h, u8 nColor);
	void DrawChar (TPixel *pScreen, int x, int y, char chChar, u8 nInk, u8 nPaper);
	void DrawText (TPixel *pScreen, int x, int y, const char *pText, u8 nInk, u8 nPaper,
		       int nMaxChars = 1000);

private:
	boolean CreateFrameBuffer (void);
	boolean AllocFrameBuffer (unsigned nMaxPages);
	void ClearPages (void);
#if RASPPI >= 5
	void SetupHvsScale (void);
	boolean AllocOwnPages (void);
	void FreeOwnPages (void);
#endif

private:
	CBcmFrameBuffer *m_pFrameBuffer;
	unsigned m_nDisplayWidth, m_nDisplayHeight;

	TBorderSize m_Border;
	boolean m_bScanlines;
	TVisibleRect m_Visible;

	unsigned m_nFBWidth, m_nFBHeight;	// tamaño de cada página del framebuffer
	unsigned m_nOffsetX, m_nOffsetY;	// dónde empieza la imagen dentro de la página
	unsigned m_nRepeat;			// líneas de framebuffer por línea de imagen
						// (0 = aumento fraccionario)
	unsigned m_nOutWidth, m_nOutHeight;	// tamaño de la imagen con aumento fraccionario
	u16 *m_pXMap;				// columna de origen de cada columna de salida
	u16 *m_pYMap;				// línea de origen de cada línea de salida
	u8 *m_pYDim;				// 1 = última línea de su línea de origen (oscura)
	TPixel *m_pRowBuf;			// línea ya ampliada (en RAM normal, con caché)
	TPixel *m_pDimBuf;			// la misma línea a la mitad de brillo
	boolean m_bWideMode;			// ver SetWideMode
	u16 *m_pXMap2;				// como m_pXMap, sobre una línea de 512 (al doble)
	TPixel *m_pWideLine;			// una línea de 512 con su borde al doble
	unsigned m_nPage;
	unsigned	m_nPages;		// páginas del framebuffer (3, o menos si el firmware no las da)
#define VIDEO_MAX_PAGES	3
	u8 *m_pPageBase[VIDEO_MAX_PAGES];	// el principio de cada página
	unsigned m_nPagePitch;
#if RASPPI >= 5
	// Pi 5: si el firmware no da más de una página, tres propias en la
	// memoria (con caché: se limpia tras dibujar), que el HVS lee igual
	boolean m_bOwnPages;
	void *m_pOwnBlock[VIDEO_MAX_PAGES];
	boolean m_bHvsScale;			// la amplía el HVS: se copia 1:1 arriba a la izquierda
#endif
	boolean m_bSmooth;
	boolean m_bIntegerScale;
	boolean m_bMenuMode;

	u16 m_Palette[256];
	const u8 *m_pFont;

	// Letras acentuadas y signos (Latin-1 y parte de Latin Extended-A),
	// hechos a partir de las letras de la ROM, y el cirílico del ruso
	void BuildExtFont (void);
	const u8 *GetGlyph (unsigned nCode) const;
	void DrawGlyph (TPixel *pScreen, int x, int y, const u8 *pGlyph, u8 nInk, u8 nPaper);
	enum { EXT_GLYPHS = 255 };
	u16 m_ExtCode[EXT_GLYPHS];
	u8 m_ExtGlyph[EXT_GLYPHS][8];
	u8 m_CyrIndex[0x60];		// 0400-045F: el glifo (0xFF: ninguno)
	unsigned m_nExtGlyphs;
};

#endif
