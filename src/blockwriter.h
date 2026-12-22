//
// blockwriter.h
//
// Escribir en la SD a bloques grandes lo que llega a trocitos (la red da
// segmentos de 1460 bytes): cada f_write suelto son varias órdenes a la
// tarjeta (el sector a medias, los enteros...) y a la tarjeta le cuesta casi
// lo mismo una orden de 1 KB que una de 64. El fichero tiene que estar por
// el principio (así los bloques caen en sectores enteros).
//
#ifndef _blockwriter_h
#define _blockwriter_h

#include <fatfs/ff.h>
#include <circle/types.h>
#include <circle/util.h>

#define BLOCKWRITER_SIZE	(64 * 1024)

class CBlockWriter
{
public:
	CBlockWriter (void) : m_pFile (0), m_pBuffer (0), m_nUsed (0) {}
	~CBlockWriter (void) { End (); }

	void Begin (FIL *pFile)
	{
		m_pFile = pFile;
		m_nUsed = 0;
		if (m_pBuffer == 0)
		{
			m_pBuffer = new u8[BLOCKWRITER_SIZE];
		}
	}

	// Coge lo que cabe en el bloque y dice cuánto; con IsFull, Flush
	unsigned Add (const u8 *pData, unsigned nLength)
	{
		unsigned n = BLOCKWRITER_SIZE - m_nUsed;
		if (n > nLength)
		{
			n = nLength;
		}
		memcpy (m_pBuffer + m_nUsed, pData, n);
		m_nUsed += n;
		return n;
	}

	boolean IsFull (void) const	{ return m_nUsed == BLOCKWRITER_SIZE; }
	boolean IsEmpty (void) const	{ return m_nUsed == 0; }

	// Escribe lo que haya (al final, el último trozo). FALSE: error o sin sitio
	boolean Flush (void)
	{
		unsigned nSize = m_nUsed;
		m_nUsed = 0;
		UINT nWritten = 0;
		return    nSize == 0
		       || (f_write (m_pFile, m_pBuffer, nSize, &nWritten) == FR_OK && nWritten == nSize);
	}

	// Suelta la memoria (lo que quede sin escribir se pierde)
	void End (void)
	{
		delete [] m_pBuffer;
		m_pBuffer = 0;
		m_nUsed = 0;
	}

private:
	FIL *m_pFile;
	u8 *m_pBuffer;
	unsigned m_nUsed;
};

#endif
