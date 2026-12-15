//
// spec256video.cpp - La imagen de Spec256 (ver spec256video.h)
//
// ZXMetalCircle
//
#include "spec256video.h"
#include <string.h>

CSpec256Video::CSpec256Video (void)
:	m_bMix (true),
	m_bDOS (false),
	m_bAttrHide (false),
	m_bBkOverFF (false),
	m_bBrightInMix (false),
	m_bMixPaper (false),
	m_bPaper00InkFF (false),
	m_nUpFrom (256 - 64),
	m_nDown (0),
	m_bBackground (false),
	m_pBackgrounds (0),
	m_nBackgrounds (0),
	m_nSelected (0),
	m_nValid (0)
{
	memset (m_Palette, 0, sizeof m_Palette);
	memset (m_Mixed, 0, sizeof m_Mixed);
}

CSpec256Video::~CSpec256Video (void)
{
	delete [] m_pBackgrounds;
}

void CSpec256Video::SetGame (const TSpec256Game *pGame)
{
	const uint8_t (*pPal)[3] = pGame->bPalette ? pGame->Palette : Spec256Palette;
	for (unsigned i = 0; i < 256; i++)
	{
		u32 nRGB = (pPal[i][0] << 16) | (pPal[i][1] << 8) | pPal[i][2];
		m_Palette[i] = RGB565 (nRGB);
		// la media con el color del atributo: 0xBF, o 0xFF con brillo
		for (unsigned b = 0; b < 2; b++)
		{
			unsigned nLevel = b ? 0xFF : 0xBF;
			for (unsigned c = 0; c < 8; c++)
			{
				unsigned r = (pPal[i][0] + ((c & 2) ? nLevel : 0)) / 2;
				unsigned g = (pPal[i][1] + ((c & 4) ? nLevel : 0)) / 2;
				unsigned bl = (pPal[i][2] + ((c & 1) ? nLevel : 0)) / 2;
				m_Mixed[b][c][i] = RGB565 ((r << 16) | (g << 8) | bl);
			}
		}
	}
	for (unsigned b = 0; b < 2; b++)
	{
		unsigned nLevel = b ? 0xFF : 0xD7;
		for (unsigned c = 0; c < 8; c++)
		{
			m_Spectrum[b][c] = RGB565 (((c & 2) ? nLevel << 16 : 0) | ((c & 4) ? nLevel << 8 : 0) | ((c & 1) ? nLevel : 0));
		}
	}
	m_bPaper00InkFF = pGame->bPaper00InkFF;
	m_bDOS = pGame->bDOS;
	m_bAttrHide = pGame->bAttrHide;
	m_bBkOverFF = pGame->bBkOverFF;
	m_bBrightInMix = pGame->bBrightInMix;
	// (el core de Alberto mezcla con el papel si UpMixPaper, arriba y abajo)
	m_bMixPaper = pGame->bUpMixPaper;
	m_nUpFrom = 256 - pGame->nUp;
	m_nDown = pGame->nDown;
	delete [] m_pBackgrounds;
	m_pBackgrounds = 0;
	m_nBackgrounds = 0;
	if (pGame->bBackground && pGame->nBackgrounds > 0)
	{
		m_pBackgrounds = new uint8_t[pGame->nBackgrounds * SPEC256_BG_PIXELS];
		if (m_pBackgrounds != 0)
		{
			m_nBackgrounds = pGame->nBackgrounds;
			memcpy (m_pBackgrounds, pGame->Background, m_nBackgrounds * SPEC256_BG_PIXELS);
		}
	}
	m_nSelected = 0;
	m_bBackground = m_nBackgrounds > 0;
	m_nValid = 0;
}

void CSpec256Video::SelectBackground (unsigned nBackground)
{
	if (nBackground != m_nSelected)
	{
		m_nSelected = nBackground;
		m_bBackground = nBackground < m_nBackgrounds;
		m_nValid = 0;
	}
}

void CSpec256Video::SetMix (bool bMix)
{
	m_bMix = bMix;
	m_nValid = 0;
}

// Los planos son 8 filas de 8 bits (el byte p, el plano p); traspuestos, el
// byte j tiene en el bit p el bit j del plano p: el índice del píxel 7 - j
void CSpec256Video::Indices (uint64_t x, uint8_t *pIndex)
{
	uint64_t t;
	t = (x ^ (x >> 7)) & 0x00AA00AA00AA00AAULL;
	x = x ^ t ^ (t << 7);
	t = (x ^ (x >> 14)) & 0x0000CCCC0000CCCCULL;
	x = x ^ t ^ (t << 14);
	t = (x ^ (x >> 28)) & 0x00000000F0F0F0F0ULL;
	x = x ^ t ^ (t << 28);
	for (unsigned k = 0; k < 8; k++)
	{
		pIndex[k] = (uint8_t) (x >> ((7 - k) * 8));
	}
}

// Un píxel: nBG, el índice del fondo (sin fondo, 0); nULA, el del Spectrum
// (*pPass, si es ese: no se recuerda, porque la ULA lo pinta en el cuadro
// siguiente si el juego lo escribe después de que pase el haz)
TPixel CSpec256Video::Pixel (uint8_t i, uint8_t nAttr, bool bFlashOn, unsigned nBG, TPixel nULA, bool *pPass) const
{
	unsigned nInk = nAttr & 0x07;
	unsigned nPaper = (nAttr >> 3) & 0x07;
	*pPass = false;
	if (m_bAttrHide && nInk == nPaper)
	{
		*pPass = true;
		return nULA;
	}
	if (m_bDOS)
	{
		if (i == 0 && m_bBackground)
		{
			return m_Palette[nBG];
		}
		if (i >= 0xC0 && m_bMix)
		{
			return m_Palette[0xC0 | (nInk << 3) | (i & 7)];
		}
		return m_Palette[i];
	}
	if (m_bPaper00InkFF && (i == 0 || i == 0xFF))
	{
		// el .256 de Karabas Go (las reglas de ZX-Poly): el 0, el papel; el
		// FF, la tinta (con el parpadeo)
		bool bInk = (i == 0xFF) != bFlashOn;
		return m_Spectrum[(nAttr >> 6) & 1][bInk ? nInk : nPaper];
	}
	bool bBG = nBG != 0 && (i == 0 || (i == 0xFF && m_bBkOverFF && nInk != 7));
	if (bBG)
	{
		return m_Palette[nBG];
	}
	if (i == 0xFF)
	{
		*pPass = true;
		return nULA;
	}
	if (m_bMix && (i >= m_nUpFrom || i < m_nDown))
	{
		unsigned nBright = m_bBrightInMix && (nAttr & 0x40) ? 1 : 0;
		return m_Mixed[nBright][m_bMixPaper ? nPaper : nInk][i];
	}
	return m_Palette[i];
}

void CSpec256Video::Render (TPixel *pScreen, unsigned nWidth, unsigned x0, unsigned y0,
			    const uint64_t *pPlanes, const uint8_t *pScreenRAM, bool bFlash)
{
	for (unsigned y = 0; y < 192; y++)
	{
		unsigned nRow = ((y & 0xC0) << 5) | ((y & 0x07) << 8) | ((y & 0x38) << 2);
		const uint8_t *pAttrRow = pScreenRAM + 0x1800 + (y >> 3) * 32;
		TPixel *pLine = pScreen + (y0 + y) * nWidth + x0;
		const uint8_t *pBG = m_bBackground ? m_pBackgrounds + m_nSelected * SPEC256_BG_PIXELS + y * 256 : 0;
		for (unsigned c = 0; c < 32; c++)
		{
			unsigned nAddr = nRow | c;
			uint8_t nAttr = pAttrRow[c];
			uint32_t nKey = nAttr | (pScreenRAM[nAddr] << 8) | ((bFlash && (nAttr & 0x80)) ? 0x10000 : 0);
			uint64_t nPlanes = pPlanes[nAddr];
			TCell &Cell = m_Cell[nAddr];
			TPixel *pOut = pLine + c * 8;
			if (m_nValid && Cell.nPlanes == nPlanes && Cell.nKey == nKey)
			{
				// (los del Spectrum, los de ahora)
				for (unsigned k = 0; k < 8; k++)
				{
					if (!(Cell.nPass & (1 << k)))
					{
						pOut[k] = m_Out[nAddr][k];
					}
				}
				continue;
			}
			uint8_t Index[8];
			Indices (nPlanes, Index);
			uint8_t nPass = 0;
			for (unsigned k = 0; k < 8; k++)
			{
				unsigned nBG = m_bBackground ? pBG[c * 8 + k] : 0;
				bool bPass;
				pOut[k] = Pixel (Index[k], nAttr, bFlash && (nAttr & 0x80), nBG, pOut[k], &bPass);
				nPass |= bPass ? 1 << k : 0;
			}
			memcpy (m_Out[nAddr], pOut, sizeof m_Out[nAddr]);
			Cell.nPlanes = nPlanes;
			Cell.nKey = nKey;
			Cell.nPass = nPass;
		}
	}
	m_nValid = 1;
}
