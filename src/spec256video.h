//
// spec256video.h - La imagen de Spec256: los 8 planos de la pantalla dan el
// índice de cada píxel en una paleta de 256 colores
//
// Las reglas, las del core de MiSTer de Alberto Conde (video_spec256.vhd),
// que son las de EmuZWin y las de Spec256 de DOS:
//
//  - EmuZWin: el FF deja ver el píxel del Spectrum (el del Z80 con su
//    atributo); con fondo, el 0 (y el FF con BkOverFF, salvo con tinta 7)
//    deja ver el fondo donde no es 0; los nUp índices de arriba y los nDown
//    de abajo se mezclan a medias con la tinta del atributo (o el papel).
//  - DOS: el 0 deja ver el fondo; C0-FF toman la tinta del atributo
//    (C0 | tinta << 3 | índice & 7); sin mezclas.
//  - Los dos: con AttrHide, las celdas con tinta = papel, como en el Spectrum.
//
// Se dibuja al final del cuadro, encima de la imagen de la ULA (que ya tiene
// el borde y los píxeles del Spectrum que se dejan ver). Cada celda de 8
// píxeles se recuerda: si no cambia (planos, atributo, byte del Z80 y
// parpadeo), se copia la del cuadro anterior.
//
// ZXMetalCircle
//
#ifndef _spec256video_h
#define _spec256video_h

#include "palette.h"
#include "spec256file.h"

class CSpec256Video
{
public:
	CSpec256Video (void);
	~CSpec256Video (void);

	// Los colores del juego (paleta, mezcla, fondo, renderizado)
	void SetGame (const TSpec256Game *pGame);

	// «Mezcla de atributos»: según el juego (TRUE) o ninguna
	void SetMix (bool bMix);

	// El fondo que se ve (el de las reglas del juego; uno de más: ninguno)
	void SelectBackground (unsigned nBackground);
	unsigned GetBackground (void) const	{ return m_nSelected; }

	// Dibuja el papel (256 x 192) en pScreen (la imagen entera, con el borde,
	// de nWidth píxeles por línea; el papel empieza en x0, y0). pPlanes: los
	// planos desde 0x4000; pScreenRAM: la pantalla del Z80 (6912 bytes);
	// bFlash: la fase del parpadeo
	void Render (TPixel *pScreen, unsigned nWidth, unsigned x0, unsigned y0,
		     const uint64_t *pPlanes, const uint8_t *pScreenRAM, bool bFlash);

	// Lo que se recuerda de las celdas, otra vez desde cero
	void Invalidate (void)		{ m_nValid = 0; }

	// Los 8 índices de los píxeles de una dirección (el 0, el de la izquierda)
	static void Indices (uint64_t nPlanes, uint8_t *pIndex);

private:
	TPixel Pixel (uint8_t nIndex, uint8_t nAttr, bool bFlashOn, unsigned nBG, TPixel nULA, bool *pPass) const;

private:
	TPixel m_Palette[256];
	TPixel m_Mixed[2][8][256];	// [brillo][tinta o papel][índice]
	bool m_bMix;
	bool m_bDOS, m_bAttrHide, m_bBkOverFF, m_bBrightInMix, m_bMixPaper;
	bool m_bPaper00InkFF;		// (Karabas Go) el 0, el papel; el FF, la tinta
	TPixel m_Spectrum[2][8];	// [brillo][color], para m_bPaper00InkFF
	unsigned m_nUpFrom, m_nDown;	// se mezclan los >= m_nUpFrom y los < m_nDown
	bool m_bBackground;		// el fondo elegido
	uint8_t *m_pBackgrounds;	// los del juego (nBackgrounds x 256 x 192)
	unsigned m_nBackgrounds;
	unsigned m_nSelected;

	// las celdas del cuadro anterior
	unsigned m_nValid;		// 0: nada; 1: todo
	struct TCell
	{
		uint64_t nPlanes;
		uint32_t nKey;		// atributo, parpadeo y byte del Z80
		uint8_t nPass;		// los píxeles que son los del Spectrum
	};
	TCell m_Cell[6144];
	TPixel m_Out[6144][8];
};

#endif
