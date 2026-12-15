//
// zipfile.h - Lector de ficheros ZIP (solo lectura)
//
// Lee el directorio central de un ZIP que ya está en memoria y extrae sus
// entradas: sin comprimir (método 0) o con deflate (método 8, el de casi
// todos), comprobando el CRC-32. No admite ZIP cifrados ni ZIP64.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _zx_zipfile_h
#define _zx_zipfile_h

#include <circle/types.h>

#define ZIP_MAX_ENTRIES		512
#define ZIP_NAME_LEN		192

class CZipFile
{
public:
	// nMaxEntries: cuántas entradas se leen como mucho (el paquete de la SD
	// de una actualización tiene unas 200)
	CZipFile (unsigned nMaxEntries = ZIP_MAX_ENTRIES);
	~CZipFile (void);

	// Lee el directorio central; pData debe seguir existiendo mientras se usa
	boolean Open (const u8 *pData, unsigned nSize);

	unsigned GetCount (void) const		{ return m_nEntries; }
	const char *GetName (unsigned nEntry) const;	// con la ruta dentro del ZIP
	const char *GetBaseName (unsigned nEntry) const; // sin la ruta
	unsigned GetSize (unsigned nEntry) const;	// tamaño descomprimido
	u32 GetCRC (unsigned nEntry) const;		// CRC-32 del contenido
	boolean IsDirectory (unsigned nEntry) const;

	// Extrae una entrada; devuelve los bytes o -1 (error, CRC, no cabe...)
	int Extract (unsigned nEntry, u8 *pDest, unsigned nDestSize) const;

	static u32 CRC32 (const u8 *pData, unsigned nLength);

	// Nombre de una entrada en UTF-8 (bUTF8: bit 11; si no, página 437)
	static void NameToUTF8 (const u8 *pName, unsigned nLen, boolean bUTF8, char *pOut, unsigned nSize);

private:
	struct TEntry
	{
		char Name[ZIP_NAME_LEN];
		u16 nMethod;
		u16 nFlags;
		u32 nCRC;
		u32 nCompressed;
		u32 nSize;
		u32 nLocalOffset;
	};

	const u8 *m_pData;
	unsigned m_nSize;
	TEntry *m_Entry;
	unsigned m_nMaxEntries;
	unsigned m_nEntries;
};

#endif
