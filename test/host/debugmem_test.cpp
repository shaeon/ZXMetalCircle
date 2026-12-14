// Lo que ve el depurador en la memoria (CSpectrum::DebugRegions, DebugRead,
// DebugWrite y DebugBankOf): la parte de arriba del 16K sin memoria, el
// Multiface (8 KB de ROM y 8 KB de RAM) y la divMMC encima de la ROM, leídos
// como la CPU y no como la ROM de debajo.
//
//   g++ $FLAGS -o debugmem_test debugmem_test.cpp $CORE roms_host.S
#include "testutil.h"
#include "debugctl.h"

static const CSpectrum::TDebugRegion *Find (const CSpectrum::TDebugRegion *R, unsigned n, u16 nAddr)
{
	for (unsigned i = 0; i < n; i++)
	{
		if (nAddr >= R[i].nFrom && nAddr < R[i].nFrom + R[i].nSize) return &R[i];
	}
	return 0;
}

static bool Is (u16 nAddr, const char *pKind, int nN = -2)
{
	CSpectrum::TDebugRegion R[16];
	unsigned n = S->DebugRegions (R, 16);
	const CSpectrum::TDebugRegion *p = Find (R, n, nAddr);
	return p != 0 && strcmp (p->pKind, pKind) == 0 && (nN == -2 || p->n == nN);
}

int main (void)
{
	S = new CSpectrum (&kb, &tape);

	// 16K: arriba no hay nada
	S->SetModel (Model16K);
	run (5);
	chk ("16K: 0000 ROM, 4000 RAM 5 (pantalla), 8000 y C000 sin memoria",
	     Is (0x0000, "rom", 0) && Is (0x4000, "ram", 5) && Is (0x8000, "none") && Is (0xC000, "none"));
	S->SetModel (Model48K);
	run (5);
	chk ("48K: 8000 RAM 2, C000 RAM 0", Is (0x8000, "ram", 2) && Is (0xC000, "ram", 0));

	// Multiface
	std::vector<u8> MF = ReadFile (ROMDIR "mf1.rom");
	chk ("mf1.rom", MF.size () == 0x2000);
	if (MF.size () != 0x2000) return 1;
	S->SetMultifaceROM (CodeModel48K, MF.data ());
	S->SetModel (Model48K);
	run (100);
	S->TriggerNMI ();
	for (int i = 0; i < 50 && !S->IsMultifacePaged (); i++) run (1);
	chk ("NMI: el Multiface puesto", S->IsMultifacePaged ());
	chk ("0000 ROM del Multiface, 2000 su RAM", Is (0x0000, "mfrom") && Is (0x2000, "mfram"));
	chk ("el depurador lee la ROM del Multiface", CSpectrum::DebugRead (0x0066, S) == MF[0x0066]);
	chk ("punto de parada 0066:mf", CSpectrum::DebugBankOf (0x0066, S) == DebugBankMF);
	S->Reset ();
	run (5);
	chk ("tras el reset, la ROM", Is (0x0000, "rom", 0) && CSpectrum::DebugBankOf (0x0066, S) == 0);
	S->SetMultifaceEnabled (FALSE);

	// divMMC con CONMEM
	std::vector<u8> ESX = ReadFile (ROMDIR "esxmmc.bin");
	chk ("esxmmc.bin", ESX.size () == 0x2000);
	if (ESX.size () != 0x2000) return 1;
	S->SetDivMMCEnabled (TRUE);
	S->SetDivMMCROM (ESX.data ());
	S->Reset ();
	S->outPort (0x00E3, 0x81);		// CONMEM, banco 1
	chk ("divMMC: 0000 su ROM, 2000 su RAM banco 1", Is (0x0000, "divrom") && Is (0x2000, "divram", 1));
	chk ("el depurador lee la ROM de esxDOS, no la del Spectrum",
	     CSpectrum::DebugRead (0x1FFF, S) == ESX[0x1FFF] && S->m_Mem.Read (0x1FFF) != ESX[0x1FFF]);
	S->DebugWrite (0x2000, -1, 0x5A);
	S->DebugWrite (0x0000, -1, (u8) (ESX[0] ^ 0xFF));
	chk ("escribir desde el depurador: en su RAM sí, en su ROM no",
	     CSpectrum::DebugRead (0x2000, S) == 0x5A && CSpectrum::DebugRead (0x0000, S) == ESX[0]);
	chk ("punto de parada 0000:div", CSpectrum::DebugBankOf (0x0000, S) == DebugBankDiv);
	S->outPort (0x00E3, 0x00);
	chk ("sin CONMEM: otra vez la ROM", Is (0x0000, "rom") && CSpectrum::DebugRead (0x1FFF, S) == S->m_Mem.Read (0x1FFF));

	printf (fails ? "%d fallos\n" : "todo OK\n", fails);
	return fails ? 1 : 0;
}
