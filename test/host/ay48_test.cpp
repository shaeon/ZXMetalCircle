// Interfaz AY en los 16K, 48K, 48ES, TK90X y TK95 (ay48=), como el Melodik:
// el AY en los puertos del 128K (0xFFFD elige el registro y lo lee, 0xBFFD
// escribe).
//
//  - Sin la interfaz (por defecto), el 48K no tiene AY: 0xFFFD da el bus.
//  - Con ella, el AY se escribe y se lee, y suena (la mezcla lo usa).
//  - No en el Inves ni en los Timex; el 128K lo lleva siempre.
//  - Snapshots: el .z80 (bit 2 del byte 37) y el .SZX (bloque AY con el bit
//    ZXSTAYF_128AY) lo guardan y, al cargarlos en un 48K, la ponen.
//
//   (con las mismas FLAGS y CORE que las demás pruebas de la Action)
//   g++ $FLAGS -o ay48_test ay48_test.cpp $CORE roms_host.S
#include "testutil.h"
#include "snapshot.h"
#include <string.h>

// Escribe un registro y lo lee por 0xFFFD
static bool AYWorks (u8 nReg, u8 nValue)
{
	S->outPort (0xFFFD, nReg);
	S->outPort (0xBFFD, nValue);
	S->outPort (0xFFFD, nReg);
	return S->inPort (0xFFFD) == nValue;
}

int main (void)
{
	S = new CSpectrum (&kb, &tape);
	// las ROMs de los modelos que se prueban (sin ellas, SetModel pone el 128K)
	static std::vector<u8> R48es = ReadFile (ROMDIR "48es.rom"), RInves = ReadFile (ROMDIR "inves.rom"),
				 RTC2048 = ReadFile (ROMDIR "tc2048.rom"), RTK90X = ReadFile (ROMDIR "tk90x-v3-es.rom"),
				 RTK95 = ReadFile (ROMDIR "tk95-es.rom");
	S->SetModelROM (Model48KEs, R48es.data ());
	S->SetModelROM (ModelInves, RInves.data ());
	S->SetModelROM (ModelTC2048, RTC2048.data ());
	S->SetModelROM (ModelTK90X, RTK90X.data ());
	S->SetModelROM (ModelTK95, RTK95.data ());
	S->SetModel (Model48K);
	S->Reset ();
	run (10);

	chk ("48K sin la interfaz: sin AY", !S->HasAY () && !AYWorks (0, 0x5A));

	S->SetAYInterface (true);
	chk ("con la interfaz: el 48K tiene AY", S->HasAY ());
	chk ("se escribe por 0xBFFD y se lee por 0xFFFD", AYWorks (0, 0x5A) && AYWorks (8, 0x0F));
	chk ("la mezcla usa el AY", S->m_Audio.m_pAY == &S->m_AY);

	// sigue al cambiar de modelo, en los que la admiten
	S->SetModel (Model16K);
	chk ("16K: con AY", S->HasAY () && AYWorks (1, 0x03));
	S->SetModel (Model48KEs);
	chk ("48ES: con AY", S->GetModel () == Model48KEs && S->HasAY ());
	S->SetModel (ModelTK90X);
	chk ("TK90X: con AY", S->GetModel () == ModelTK90X && S->HasAY () && AYWorks (2, 0x11));
	S->SetModel (ModelTK95);
	chk ("TK95: con AY", S->GetModel () == ModelTK95 && S->HasAY ());
	S->SetModel (ModelInves);
	chk ("Inves: sin AY aunque esté puesta", S->GetModel () == ModelInves && !S->HasAY () && S->m_Audio.m_pAY == 0);
	S->SetModel (ModelTC2048);
	chk ("TC2048: sin AY", S->GetModel () == ModelTC2048 && !S->HasAY ());
	S->SetModel (Model128K);
	chk ("128K: con el suyo", S->HasAY () && AYWorks (0, 0x22));

	// se quita sin reset
	S->SetModel (Model48K);
	S->SetAYInterface (false);
	chk ("quitada: sin AY", !S->HasAY () && S->m_Audio.m_pAY == 0);
	S->SetModel (Model128K);
	chk ("el 128K lo sigue teniendo", S->HasAY ());

	// snapshots: .z80 (0) y .SZX (2)
	static u8 Buffer[SNAPSHOT_MAX_SIZE];
	for (unsigned nFormat = 0; nFormat <= 2; nFormat += 2)
	{
		const char *pName = nFormat == 0 ? "x.z80" : "x.szx";
		S->SetModel (Model48K);
		S->SetAYInterface (true);
		S->Reset ();
		run (5);
		AYWorks (0, 0x77);
		S->outPort (0xFFFD, 7);
		S->outPort (0xBFFD, 0x38);
		unsigned nSize = S->SaveState (nFormat, Buffer, sizeof Buffer);
		S->SetAYInterface (false);
		const char *pError = S->LoadState (Buffer, nSize, pName);
		chk (nFormat == 0 ? ".z80 de 48K con AY: la pone y vuelven los registros"
				  : ".SZX de 48K con AY: la pone y vuelven los registros",
		     pError == 0 && S->GetModel () == Model48K && S->GetAYInterface () && S->HasAY ()
		     && S->m_AY.GetRegister (0) == 0x77 && S->m_AY.GetRegister (7) == 0x38);

		S->SetAYInterface (false);
		nSize = S->SaveState (nFormat, Buffer, sizeof Buffer);
		S->LoadState (Buffer, nSize, pName);
		chk (nFormat == 0 ? ".z80 de 48K sin AY: sigue sin" : ".SZX de 48K sin AY: sigue sin",
		     !S->GetAYInterface () && !S->HasAY ());
	}
	// .SZX: el bloque AY lleva el bit 1 en un 48K y no en un 128K
	S->SetModel (Model48K);
	S->SetAYInterface (true);
	unsigned nSize = S->SaveState (2, Buffer, sizeof Buffer);
	int nFlags48 = -1;
	for (unsigned i = 0; i + 9 < nSize; i++)
		if (memcmp (Buffer + i, "AY\0\0", 4) == 0) nFlags48 = Buffer[i + 8];
	S->SetModel (Model128K);
	nSize = S->SaveState (2, Buffer, sizeof Buffer);
	int nFlags128 = -1;
	for (unsigned i = 0; i + 9 < nSize; i++)
		if (memcmp (Buffer + i, "AY\0\0", 4) == 0) nFlags128 = Buffer[i + 8];
	chk (".SZX: bit ZXSTAYF_128AY en el 48K, no en el 128K", nFlags48 == 0x02 && nFlags128 == 0);

	printf ("%s\n", fails ? "HAY FALLOS" : "todo bien");
	return fails ? 1 : 0;
}
