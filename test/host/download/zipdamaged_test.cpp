//
// zipdamaged_test.cpp - ZipExtract (src/download/zxinfo.cpp) y CZipFile
// (src/zipfile.cpp) con zips cortados o dañados: nunca pueden leer fuera del
// zip. Con -fsanitize=address, un fallo aborta la prueba. En 32 bits (-m32),
// además, las posiciones enormes dan la vuelta al sumar.
//
// Cómo se compila: .github/workflows/build.yml
//
#include "zxinfo.h"
#include "zipfile.h"
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

int CHTTPSClient::Get (const char *, unsigned char *, size_t, size_t *) { return -1; }	// aquí no hay red

static std::string LE (unsigned long n, int nBytes)
{
	std::string s;
	while (nBytes--) { s += (char) n; n >>= 8; }
	return s;
}

// zip de un solo fichero, guardado sin comprimir
static std::string Stored (const std::string &rName, const std::string &rData, size_t nDeclared, size_t nDeclaredName)
{
	std::string z = "PK\x03\x04" + LE (20, 2) + LE (0, 12) + LE (rData.size (), 4) + LE (nDeclared, 4)
		      + LE (rName.size (), 2) + LE (0, 2) + rName + rData;
	size_t nDir = z.size ();
	std::string d = "PK\x01\x02" + LE (20, 2) + LE (20, 2) + LE (0, 12) + LE (rData.size (), 4) + LE (nDeclared, 4)
		      + LE (nDeclaredName, 2) + LE (0, 16) + rName;
	size_t nDirSize = d.size ();
	return z + d + "PK\x05\x06" + LE (0, 4) + LE (1, 2) + LE (1, 2) + LE (nDirSize, 4) + LE (nDir, 4) + LE (0, 2);
}

static size_t Extract (const std::string &rZip, unsigned char *pOut, size_t nOut, char *pName, size_t nName)
{
	std::vector<unsigned char> v (rZip.begin (), rZip.end ());	// memoria justa: ASan ve lo que se pase
	v.shrink_to_fit ();

	CZipFile Zip (16);			// el otro lector, con el mismo zip
	if (Zip.Open (v.data (), v.size ()))
	{
		for (unsigned i = 0; i < Zip.GetCount (); i++)
		{
			Zip.Extract (i, pOut, nOut);
		}
	}

	return ZipExtract (v.data (), v.size (), pOut, nOut, pName, nName);
}

int main (void)
{
	static unsigned char Out[65536];
	char Name[64];
	int nBad = 0;
	const std::string Data = "\x03\x01" "tape";

	std::string Good = Stored ("dir/juego.tap", Data, Data.size (), 13);
	if (Extract (Good, Out, sizeof Out, Name, sizeof Name) != Data.size () || strcmp (Name, "juego.tap") != 0
	    || memcmp (Out, Data.data (), Data.size ()) != 0)
	{
		printf ("FALLO: el zip bueno\n");
		nBad++;
	}

	// dice que mide más de lo que hay guardado
	if (Extract (Stored ("juego.tap", Data, 60000, 9), Out, sizeof Out, Name, sizeof Name) != 0)
	{
		printf ("FALLO: tamaño falso\n");
		nBad++;
	}

	// dice que el nombre es más largo que el zip
	if (Extract (Stored ("juego.tap", Data, Data.size (), 60000), Out, sizeof Out, Name, sizeof Name) != 0)
	{
		printf ("FALLO: nombre falso\n");
		nBad++;
	}

	for (size_t i = 0; i < Good.size (); i++)
	{
		std::string d = Good;
		d[i] = (char) 0xFF;
		Extract (d, Out, sizeof Out, Name, sizeof Name);
		if (i > 0) Extract (Good.substr (0, i), Out, sizeof Out, Name, sizeof Name);
	}

	// cada campo de 4 bytes, enorme (dónde empieza el fichero o el directorio,
	// cuánto mide...)
	for (size_t i = 0; i + 4 <= Good.size (); i++)
	{
		for (unsigned long n = 0xFFFFFFFF; n > 0xFFFFFFFF - 64; n--)
		{
			std::string d = Good;
			d.replace (i, 4, LE (n, 4));
			Extract (d, Out, sizeof Out, Name, sizeof Name);
			size_t nMethod = Good.find ("PK\x01\x02") + 10;	// y comprimido
			if (i > nMethod + 1 || i + 4 <= nMethod) d[nMethod] = 8;
			Extract (d, Out, sizeof Out, Name, sizeof Name);
		}
	}

	printf (nBad ? "zipdamaged: %d fallos\n" : "zipdamaged: bien\n", nBad);
	return nBad != 0;
}
