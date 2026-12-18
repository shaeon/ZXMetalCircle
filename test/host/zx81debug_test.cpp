// El depurador de la web en el ZX81 de verdad (CZX81Machine como
// CDebugTarget, con la ROM de la 3.ª edición):
//
//  - Un punto de parada en la ROM (KEYBOARD, 02BB) para con el cuadro a
//    medias, y al seguir el cuadro acaba donde iba.
//  - En modo SLOW hay una NMI en cada línea: el «paso sin interrupciones»
//    nunca para en 0066 ni en la pantalla; sin él, alguna vez sí.
//  - Las zonas de la memoria (ROM, su eco, la RAM y su eco con 16K) y los
//    puertos con su nombre (la ULA en FE, la NMI en FD/FE).
//  - Lo que ve la CPU: DebugPeek/DebugPoke como ReadMemory/WriteMemory.
//
//   (con las mismas FLAGS y CORE que las demás pruebas de la Action, y
//   zx81machine.cpp)
//   g++ $FLAGS -o zx81debug_test zx81debug_test.cpp $CORE $S/zx81machine.cpp $S/zx8xtapeout.cpp $S/zxprinter.cpp roms_host.S
#include "testutil.h"
#include "zx81machine.h"
#include "debugctl.h"
#include <string>

static CZX81Machine *Z;
static CDebugControl D;

static uint16_t PC (void) { return Z->DebugCPU ()->getRegPC (); }
static uint16_t SP (void) { return Z->DebugCPU ()->getRegSP (); }

static void zrun (int n)
{
	for (int i = 0; i < n; i++)
	{
		Z->RunFrame ();
		Z->GetAudio ()->ClearBuffer ();
	}
}

// Un paso (o lo que sea) hasta que para; FALSE si acabó el cuadro sin parar
static boolean Go (CDebugControl::TMode Mode, uint16_t nTarget = 0)
{
	D.Start (Mode, PC (), SP (), nTarget, CDebugTarget::Peek, static_cast<CDebugTarget *> (Z));
	Z->RunFrame ();
	Z->GetAudio ()->ClearBuffer ();
	return Z->DebugIsFrameOpen ();
}

int main (void)
{
	std::vector<u8> ROM = ReadFile (ROMDIR "zx81-ed3.rom");
	if (ROM.size () != 0x2000) { chk ("zx81-ed3.rom", false); return 1; }
	Z = new CZX81Machine (&kb);
	Z->SetROM (ROM.data ());
	Z->SetRAMSize (16);
	Z->Reset ();
	zrun (150);				// hasta el cursor K, en SLOW
	chk ("arranca en SLOW (CDFLAG)", (Z->DebugPeek (0x403B) & 0x80) != 0);

	Z->DebugAttach (&D);
	unsigned nFrames = Z->DebugFrameCount ();
	zrun (2);
	chk ("cuenta los cuadros", Z->DebugFrameCount () == nFrames + 2);

	// un punto de parada en KEYBOARD (02BB): una vez por cuadro
	D.AddBreak (0x02BB, -1);
	boolean bStop = FALSE;
	for (int i = 0; i < 3 && !bStop; i++)
	{
		zrun (1);
		bStop = Z->DebugIsFrameOpen ();
	}
	chk ("para en 02BB con el cuadro a medias", bStop && PC () == 0x02BB);
	int nT = Z->DebugTstate ();
	chk ("a mitad de cuadro", nT > 0 && nT < (int) Z->DebugFrameTstates ());
	D.ClearBreaks ();
	D.Stop ();
	nFrames = Z->DebugFrameCount ();
	zrun (1);				// sigue: acaba el cuadro
	chk ("al seguir, el cuadro acaba", !Z->DebugIsFrameOpen () && Z->DebugFrameCount () == nFrames + 1);

	// paso a paso desde KEYBOARD, sin interrupciones: nunca en la NMI ni en la pantalla
	D.AddBreak (0x02BB, -1);
	for (int i = 0; i < 3 && !(Z->DebugIsFrameOpen () && PC () == 0x02BB); i++)
	{
		zrun (1);
	}
	D.ClearBreaks ();
	chk ("otra vez en 02BB", PC () == 0x02BB && Z->DebugIsFrameOpen ());
	D.SetSkipInterrupts (true);
	unsigned nBad = 0, nSteps = 0;
	for (int i = 0; i < 400; i++)
	{
		uint16_t nPC0 = PC (), nSP0 = SP ();
		if (!Go (CDebugControl::ModeStep))
		{
			if (nSteps < 400 && i < 20) printf ("  paso %d desde %04X: acabó el cuadro\n", i, nPC0);
			continue;			// (se acabó el cuadro entre medias)
		}
		nSteps++;
		if (PC () == 0x0066 || PC () >= 0x4000)
		{
			if (nBad < 5) printf ("  paso %d desde %04X (%02X) SP0 %04X: PC %04X SP %04X [SP]=%04X T %d\n", i, nPC0, Z->DebugPeek (nPC0), nSP0, PC (), SP (), Z->DebugPeek (SP ()) | Z->DebugPeek (SP () + 1) << 8, Z->DebugTstate ());
			nBad++;
		}
	}
	chk ("sin interrupciones: 400 pasos, ninguno en la NMI ni en la pantalla", nSteps > 300 && nBad == 0);

	// sin saltar las interrupciones, la NMI de cada línea sale enseguida
	D.SetSkipInterrupts (false);
	boolean bNMI = FALSE;
	for (int i = 0; i < 2000 && !bNMI; i++)
	{
		if (Go (CDebugControl::ModeStep) && PC () == 0x0066)
		{
			bNMI = TRUE;
		}
	}
	chk ("con interrupciones, para en la NMI (0066)", bNMI);
	D.SetSkipInterrupts (true);
	D.Stop ();
	zrun (3);

	// las zonas, con 16K: ROM, su eco, la RAM, eco de la ROM, eco de la RAM
	TDebugRegion R[64];
	unsigned n = Z->DebugRegions (R, 64);
	std::string Kinds;
	for (unsigned i = 0; i < n; i++)
	{
		char Buf[32];
		snprintf (Buf, sizeof Buf, "%04X:%s ", R[i].nFrom, R[i].pKind);
		Kinds += Buf;
	}
	printf ("  zonas: %s\n", Kinds.c_str ());
	chk ("zonas con 16K",
	     Kinds == "0000:zrom 2000:zromm 4000:zram 8000:zromm A000:zromm C000:zramm "
	     || Kinds == "0000:zrom 2000:zromm 4000:zram 8000:zromm C000:zramm ");

	// lo que ve la CPU
	Z->DebugPoke (0x4100, -1, 0x5A);
	chk ("DebugPoke/DebugPeek y el eco de la RAM", Z->DebugPeek (0x4100) == 0x5A && Z->DebugPeek (0xC100) == 0x5A);
	Z->DebugPoke (0x0010, -1, 0x00);
	chk ("la ROM no se escribe", Z->DebugPeek (0x0010) == ROM[0x10]);

	// los puertos que usa, con su nombre
	D.SetPortLog (true);
	Z->DebugWatch (&D);
	zrun (2);
	boolean bULA = FALSE;
	for (unsigned i = 0; i < D.GetPortCount (); i++)
	{
		const CDebugControl::TPortEntry &E = D.GetPort (i);
		printf ("  puerto %04X %s\n", E.nPort, E.pName != 0 ? E.pName : "-");
		if ((E.nPort & 1) == 0 && E.nIn > 0 && E.pName != 0 && strcmp (E.pName, "zxula") == 0)
		{
			bULA = TRUE;
		}
	}
	chk ("la ULA del ZX81 sale con su nombre", bULA);
	Z->DebugWatch (0);
	D.SetPortLog (false);

	// lo propio de la máquina para la página
	char Buf[256];
	Z->DebugJSON (Buf, sizeof Buf);
	printf ("  %s\n", Buf);
	chk ("JSON: ZX81, ROM de 8K, SLOW", strstr (Buf, "\"zx\":81") != 0 && strstr (Buf, "\"zrom8\":1") != 0
					      && strstr (Buf, "\"slow\":1") != 0);

	printf (fails ? "%d fallos\n" : "todo OK\n", fails);
	return fails ? 1 : 0;
}
