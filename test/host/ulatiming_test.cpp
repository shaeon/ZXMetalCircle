// ulatiming= (CSpectrum::SetINTTiming): la INT de los 128K y el +2 gris, con el
// primer T del cuadro (tempranos) o 1 T antes (tardíos)
//   g++ $FLAGS -o ulatiming_test ulatiming_test.cpp $CORE roms_host.S
#define private public
#define protected public
#include "spectrum.h"
#undef private
#undef protected
#include <stdio.h>

static CZXKeyboard kb;
static CTape tape;
static CSpectrum *S;
static int s_nBad = 0;

static void chk (const char *pName, bool bOK)
{
	printf ("%s %s\n", bOK ? "ok   " : "FALLO", pName);
	if (!bOK) s_nBad++;
}

// Un NOP que acaba en nEnd (T desde el principio del cuadro), con las INT
// permitidas: ¿la atiende al acabar?
static bool Taken (int nEnd)
{
	S->WriteMemory (0x8000, 0x00);
	S->m_CPU.setHalted (false);
	S->m_CPU.setRegPC (0x8000);
	S->m_CPU.setRegSP (0x9000);
	S->m_CPU.setIFF1 (true);
	S->m_CPU.setIFF2 (true);
	S->m_CPU.setPendingEI (false);
	S->m_nTstates = nEnd - 4;
	S->m_CPU.execute ();
	return S->m_CPU.getRegPC () != 0x8001;
}

// La primera y la última T en que se atiende: -1 es la última del cuadro
static bool Window (int nFirst, int nLast)
{
	int nFrame = S->m_pTiming->nTstatesFrame;
	return    !Taken (nFrame + nFirst - 1) && Taken (nFrame + nFirst)
	       && Taken (nFrame + nLast) && !Taken (nFrame + nLast + 1);
}

int main (void)
{
	S = new CSpectrum (&kb, &tape);
	// (sin ROM no hay +2: un relleno, que aquí no se ejecuta; todo NOP)
	static u8 ROM[0x8000];
	S->SetModelROM (ModelPlus2, ROM);

	S->SetModel (Model128K);
	chk ("128K, automático: temprano (T 0 a 35)", Window (0, 35) && !S->HasLateINT ());
	S->SetModel (ModelPlus2);
	chk ("+2, automático: tardío (T -1 a 34)", Window (-1, 34) && S->HasLateINT ());
	S->SetModel (Model48K);
	chk ("48K: como siempre (T 0 a 31)", Window (0, 31) && !S->HasLateINT ());

	S->SetINTTiming (INTTimingLate);
	chk ("48K con ulatiming=late: no cambia", Window (0, 31));
	S->SetModel (Model128K);
	chk ("128K con ulatiming=late", Window (-1, 34));
	S->SetINTTiming (INTTimingEarly);
	chk ("... y al momento con early", Window (0, 35));
	S->SetModel (ModelPlus2);
	chk ("+2 con ulatiming=early", Window (0, 35));
	S->SetINTTiming (INTTimingAuto);
	chk ("+2, otra vez automático", Window (-1, 34));

	// un cuadro entero, con la INT en su último T: los cuadros siguen seguidos
	unsigned nFrames = S->m_nFrameCount;
	for (unsigned i = 0; i < 100; i++)
	{
		S->RunFrame ();
		S->GetAudio ()->ClearBuffer ();
	}
	chk ("+2: 100 cuadros seguidos", S->m_nFrameCount - nFrames == 100 && S->m_nTstates >= 0 && S->m_nTstates < 40);

	printf (s_nBad == 0 ? "todo OK\n" : "%d fallos\n", s_nBad);
	return s_nBad != 0;
}
