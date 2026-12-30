//
// rawfloppy.h - Un disquete de doble densidad, con sus pistas en bruto
//
// Cada pista son los bytes que pasan por la cabeza en una vuelta (6250 a 250
// kbit/s y 300 rpm), con sus huecos, marcas, cabeceras y CRC, y un bit por
// byte que dice si es una marca (A1 o C2 sin su bit de reloj). Así el
// controlador (wd1772.h) lee, graba y formatea como el de verdad, sin saber de
// qué fichero ha salido el disco.
//
// Ficheros: .MGT (800K: 80 pistas, 2 caras, 10 sectores de 512; con las caras
// alternas; también con 9 sectores, los del PC), .SAD y .DSK (el de CPCEMU,
// normal y extendido, o un .MGT con ese nombre). Y el .SBT, que no es un
// disco sino un programa suelto que arranca solo: se mete en uno.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _zx_rawfloppy_h
#define _zx_rawfloppy_h

#include <circle/types.h>

#define RAWFLOPPY_CYLS		86		// hasta donde llega la cabeza
#define RAWFLOPPY_TRACK		6250		// bytes de una pista normal

class CRawFloppy
{
public:
	CRawFloppy (void);
	~CRawFloppy (void);

	// 0, o el error (N_)
	const char *Load (const u8 *pData, unsigned nSize);
	// 800K formateados y a cero: el directorio de SAMDOS y MasterDOS, vacío
	boolean LoadBlank (void);
	// Uno así con un fichero de código desde la pista 4, sector 1, que es de
	// donde arranca el SAM: un DOS o, con bRun, un programa suelto (.SBT), que
	// los DOS también arrancan solos. Protegido contra escritura con bRun
	boolean LoadCode (const u8 *pCode, unsigned nSize, const char *pName, boolean bRun);

	// Una pista: 0 si está sin formatear. nByte da el byte y si es una marca
	unsigned GetLength (unsigned nCyl, unsigned nSide) const;
	u8 ReadByte (unsigned nCyl, unsigned nSide, unsigned nPos, boolean *pMark) const;
	void WriteByte (unsigned nCyl, unsigned nSide, unsigned nPos, u8 nByte, boolean bMark);

	boolean IsWriteProtected (void) const		{ return m_bProtected; }
	boolean IsModified (void) const			{ return m_bModified; }
	void ClearModified (void)			{ m_bModified = FALSE; }

	// Para grabarlo: en su formato si aún cabe en él (mismas pistas y
	// sectores, sin nada raro); si no, en un .DSK extendido. GetSaveExt da la
	// extensión que le toca ("" = la que tenía). 0 bytes: no cabe en el búfer
	unsigned Save (u8 *pBuffer, unsigned nSize, const char **ppExt) const;

	static u16 CRC (u16 nCRC, u8 nByte);		// el del disco (CCITT)

private:
	struct TTrack
	{
		u8 *pData;		// los bytes, y detrás los bits de las marcas
		unsigned nLength;
	};
	struct TSector			// lo que hay en una pista
	{
		u8 ID[4];		// pista, cara, sector y tamaño
		boolean bIDError, bNoData, bDataError, bDeleted;
		unsigned nPos;		// dónde empiezan los datos
		unsigned nSize;		// los que hay de verdad
	};
	struct TWriter;

	void Clear (void);
	boolean AllocTrack (unsigned nCyl, unsigned nSide, unsigned nLength);
	TTrack &Track (unsigned nCyl, unsigned nSide)			{ return m_Track[nCyl * 2 + nSide]; }
	const TTrack &Track (unsigned nCyl, unsigned nSide) const	{ return m_Track[nCyl * 2 + nSide]; }
	// Hace una pista con los sectores (pData, los datos de cada uno)
	boolean BuildTrack (unsigned nCyl, unsigned nSide, const TSector *pSectors, const u8 *const *ppData, unsigned nCount);
	boolean BuildRegular (const u8 *pData);			// las pistas de un .MGT o un .SAD
	const char *LoadDSK (const u8 *pData, unsigned nSize);
	unsigned FindSectors (unsigned nCyl, unsigned nSide, TSector *pSectors, unsigned nMax) const;
	unsigned SaveRegular (u8 *pBuffer, unsigned nSize) const;	// 0 si ya no lo es
	unsigned SaveDSK (u8 *pBuffer, unsigned nSize) const;
	unsigned RegularOffset (unsigned nCyl, unsigned nSide) const;	// el principio de una pista
	void CopyOut (unsigned nCyl, unsigned nSide, unsigned nPos, u8 *pTo, unsigned nCount) const;

	enum TFormat { FormatMGT, FormatSAD, FormatDSK };

	TTrack m_Track[RAWFLOPPY_CYLS * 2];
	boolean m_bModified;
	boolean m_bProtected;
	TFormat m_Format;
	unsigned m_nCyls, m_nSides, m_nSectors, m_nSizeCode;	// (del .MGT y el .SAD)
};

#endif
