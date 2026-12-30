//
// cpucore_test.cpp - La máquina en su propio núcleo (src/cpucore.h)
//
// Los núcleos son hilos: el principal hace de núcleo 0 y otro, de 2. Muchos
// cuadros con peticiones al 0 en medio: cada una se hace una vez, en el 0 y
// con la máquina esperando, y los datos van y vuelven enteros. Compilado con
// -fsanitize=thread (a mano), además, sin carreras.
//
//   g++ -O2 -std=c++17 -DCPUCORE_TEST -pthread -I../../src
//       -o cpucore_test cpucore_test.cpp
//
#include "cpucore.h"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>

static thread_local unsigned s_nCore = 0;
unsigned CPUCoreThis (void)	{ return s_nCore; }
void CPUCoreSleep (void)	{ std::this_thread::yield (); }
void CPUCoreWake (void)		{}

static int s_nFail = 0;
static void chk (const char *pName, bool bOK)
{
	printf ("%s: %s\n", bOK ? "OK" : "FALLO", pName);
	if (!bOK) s_nFail = 1;
}

// La máquina de prueba: sin atómicos a propósito (los avisos la protegen)
struct TMachine
{
	unsigned nFrames, nOnCPU, nServed, nServedOn0, nBad;
	unsigned char Sector[512];
	unsigned nLastSector;
	bool bWaiting;			// (la máquina, parada en su petición)
};

static void ReadSector (TMachine *pM, unsigned nSector, unsigned char *pBuffer)
{
	pM->nServed++;
	pM->nServedOn0 += CPUCoreThis () == 0;
	pM->nBad += !pM->bWaiting;
	pM->nLastSector = nSector;
	memset (pBuffer, nSector & 0xFF, 512);
}

static void Frame (void *pParam)
{
	TMachine *pM = (TMachine *) pParam;
	pM->nOnCPU += CPUCoreThis () == CPU_CORE;
	for (unsigned i = 0; i < pM->nFrames % 4; i++)
	{
		unsigned char Buffer[512];
		unsigned nSector = pM->nFrames * 4 + i;
		bool bOK = false;
		pM->bWaiting = true;
		OnCore0 ([&] { ReadSector (pM, nSector, Buffer); bOK = true; });
		pM->bWaiting = false;
		pM->nBad += !bOK || Buffer[0] != (nSector & 0xFF) || Buffer[511] != (nSector & 0xFF)
			    || pM->nLastSector != nSector;
		memcpy (pM->Sector, Buffer, 512);
	}
	pM->nFrames++;
}

int main ()
{
	static TMachine M;
	memset (&M, 0, sizeof M);

	// desde el núcleo 0, en el momento
	bool bDone = false;
	OnCore0 ([&] { bDone = true; });
	chk ("OnCore0 desde el 0, en el momento", bDone && !CCPUCore::Serve () && CCPUCore::IsDone ());

	std::thread ([] { s_nCore = CPU_CORE; CCPUCore::Loop (); }).detach ();

	const unsigned nFrames = 40000;
	unsigned nWant = 0, nOutOfOrder = 0;
	for (unsigned n = 0; n < nFrames; n++)
	{
		nWant += n % 4;
		CCPUCore::Start (Frame, &M);
		while (!CCPUCore::IsDone ())
		{
			if (!CCPUCore::Serve ())
			{
				std::this_thread::yield ();
			}
		}
		nOutOfOrder += M.nFrames != n + 1;	// (acabado: la máquina es del 0)
	}
	chk ("todos los cuadros, uno a uno", M.nFrames == nFrames && nOutOfOrder == 0);
	chk ("en el núcleo 2", M.nOnCPU == nFrames);
	chk ("cada petición, una vez y en el 0", M.nServed == nWant && M.nServedOn0 == nWant);
	chk ("con la máquina esperando y los datos enteros", M.nBad == 0);

	printf (s_nFail ? "HAY FALLOS\n" : "todo OK\n");
	fflush (stdout);
	_Exit (s_nFail);
}
