//
// pi5plane.h
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// Pi 5: cambio de página con el HVS, sin cortes de imagen.
//
// El firmware de la Pi 5 no cambia de página (SetVirtualOffset no hace nada:
// muestra el framebuffer virtual entero), así que allí se dibujaba en la misma
// página que se veía y salía un corte donde se cruzaban el dibujo y el
// barrido. Con la frecuencia exacta el corte se quedaba casi quieto y se veía
// como una raya.
//
// Aquí se le quita la imagen al firmware: el HVS enseña una lista nuestra
// (src/kms/pi5/hvs, de BMC64) con la página que toca del mismo framebuffer
// del firmware (tres páginas, como en la Pi 1-4). La lista nueva se toma al
// empezar el barrido siguiente, así que nunca se ve una página a medias.
//
// Si algo no cuadra (sin pantalla, el firmware no enseña nuestro framebuffer,
// el HVS no toma la lista), CVideo vuelve a una sola página como antes.
//

#ifndef _pi5plane_h
#define _pi5plane_h

#include <circle/types.h>

#if RASPPI >= 5

#include <circle/bcmframebuffer.h>
#include <circle/spinlock.h>
#include "kms/pi5/hvs.h"

#define PI5PLANE_PAGES	3

class CPi5Plane
{
public:
	static CPi5Plane *Get (void);

	// El HVS (enganchado la primera vez), o 0 si no hay puerto HDMI en marcha
	kms::Hvs *GetHvs (void);

	// Después de crear el framebuffer y nPages páginas de nWidth x nHeight
	// (ya limpias), con el paso del framebuffer: el HVS pasa a enseñar la
	// página 0. Las páginas son las del framebuffer (ppPages = 0) o propias
	// en la memoria (ppPages, solo si el HVS lee la memoria en la dirección
	// del ARM). FALSE si no se puede (el firmware sigue con su framebuffer).
	boolean Take (CBcmFrameBuffer *pFrameBuffer, unsigned nWidth, unsigned nHeight,
		      unsigned nPages, u8 *const *ppPages);

	// Antes de borrar el framebuffer: la imagen vuelve a la lista del firmware
	void Release (void);

	boolean IsTaken (void) const	{ return m_bTaken; }

	// Para la pantalla de prueba (F1 › Sistema, H): por qué no se tomó la
	// imagen ("" si se tomó), cambios de página dados y cuántos sustituyeron
	// a uno que aún esperaba
	const char *GetError (void) const	{ return m_Error; }
	unsigned GetFlips (void) const		{ return m_nFlips; }
	unsigned GetReplaced (void) const	{ return m_nReplaced; }

	// Enseña la página nPage desde el barrido siguiente. Devuelve la página en
	// la que dibujar ahora: ni la que se ve ni la que espera para verse.
	unsigned Flip (unsigned nPage);

	// Escalado por el HVS: la imagen de nSrcWidth x nSrcHeight de arriba a la
	// izquierda de cada página se amplía a nWidth x nHeight en x, y (nítido:
	// el píxel más cercano; si no, filtrado). nSrcWidth = 0: sin escalar,
	// como el firmware. Se aplica ya; FALSE si no se escala (el HVS no puede)
	boolean SetScale (unsigned nSrcWidth, unsigned nSrcHeight,
			  int x, int y, unsigned nWidth, unsigned nHeight, boolean bNearest);
	boolean IsScaled (void) const	{ return m_bScaled; }

	// Durante un cambio de modo (src/kms/pi5/modeset, con el canal parado):
	// nuestra lista si la imagen es nuestra, si no la del firmware
	void Reinstall (void);

private:
	CPi5Plane (void);

	boolean ShowNext (unsigned nPage);
	boolean ShowPage (unsigned nPage, boolean bReplace);
	unsigned FreePage (void) const;

private:
	kms::Hvs m_Hvs;
	boolean m_bTried;
	boolean m_bAttached;
	boolean m_bTaken;

	u64 m_nAddress[PI5PLANE_PAGES];	// cada página como la ve el HVS
	unsigned m_nPitch;
	unsigned m_nWidth;
	unsigned m_nHeight;
	unsigned m_nPages;
	u32 m_nFormat;

	unsigned m_nShown;		// la página que se ve
	int m_nPending;			// la que espera al barrido siguiente (-1: ninguna)
	unsigned m_nPendingFrame;	// el contador de barridos al darla
	unsigned m_nPendingTicks;

	boolean m_bScaled;
	unsigned m_nSrcWidth;
	unsigned m_nSrcHeight;
	int m_nDstX;
	int m_nDstY;
	unsigned m_nDstWidth;
	unsigned m_nDstHeight;
	boolean m_bNearest;

	char m_Error[40];
	unsigned m_nFlips;
	unsigned m_nReplaced;

	CSpinLock m_Lock;		// Flip (núcleo de la imagen) frente a Reinstall
};

#endif

#endif
