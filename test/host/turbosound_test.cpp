// TurboSound (turbosound=), la tarjeta de NedoPC: dos AY en los puertos del
// 128K. Escribir FF en el 0xFFFD elige el primero y FE el segundo; los
// registros (0-15) van al elegido, como en ZEsarUX y el ZX-Uno.
//
//  - Sin la opción, FE y FF van al registro como siempre (un solo AY).
//  - Con ella, cada chip guarda sus registros y se leen por separado; el
//    reset elige el primero y la mezcla suma los dos.
//  - En los modelos con AY en los puertos del 128K (y los 48K con la
//    interfaz AY); no en el TC2068 (su AY va en F5 y F6). Cada modelo lo
//    tiene puesto o no (turbosound=pentagon,128k; 0 ninguno, 1 todos).
//  - .SZX: el segundo AY va en un bloque nuestro, «AY2», con el chip
//    elegido; al cargarlo se pone el TurboSound. Sin él, el segundo a cero.
//
//   (con las mismas FLAGS y CORE que las demás pruebas de la Action)
//   g++ $FLAGS -o turbosound_test turbosound_test.cpp $CORE roms_host.S
#include "testutil.h"
#include "snapshot.h"
#include "settings.h"
#include <string.h>
#include <stdlib.h>

static void AYWrite (u8 nReg, u8 nValue)
{
	S->outPort (0xFFFD, nReg);
	S->outPort (0xBFFD, nValue);
}

static u8 AYRead (u8 nReg)
{
	S->outPort (0xFFFD, nReg);
	return S->inPort (0xFFFD);
}

int main (void)
{
	S = new CSpectrum (&kb, &tape);
	static std::vector<u8> RPent = ReadFile (ROMDIR "pentagon.rom"), RTC2068 = ReadFile (ROMDIR "ts2068.rom");
	S->SetModelROM (ModelPentagon, RPent.data ());
	S->SetModelROM (ModelTC2068, RTC2068.data ());
	S->SetModelROM (ModelPlus3, LoadROM ("plus3", 4));
	S->SetModel (Model128K);
	S->Reset ();
	run (5);

	// sin TurboSound: un solo AY
	chk ("sin TurboSound: un solo AY en la mezcla", !S->HasTurboSound () && S->m_Audio.m_pAY2 == 0);
	S->outPort (0xFFFD, 0xFE);
	S->outPort (0xBFFD, 0x12);
	chk ("sin TurboSound, FE va al registro (el 14) como siempre", S->m_AY.GetRegister (14) == 0x12);

	S->SetTurboSound (true);
	chk ("con TurboSound: el segundo AY en la mezcla", S->HasTurboSound () && S->m_Audio.m_pAY2 == &S->m_AY2);
	chk ("empieza elegido el primero", S->GetTurboSoundChip () == 0);
	AYWrite (0, 0x11);
	S->outPort (0xFFFD, 0xFE);
	chk ("FE elige el segundo", S->GetTurboSoundChip () == 1);
	AYWrite (0, 0x22);
	AYWrite (8, 0x0F);
	chk ("el segundo guarda lo suyo", S->m_AY2.GetRegister (0) == 0x22 && S->m_AY2.GetRegister (8) == 0x0F
					   && S->m_AY.GetRegister (0) == 0x11 && S->m_AY.GetRegister (8) == 0);
	chk ("y se lee por 0xFFFD", AYRead (0) == 0x22);
	S->outPort (0xFFFD, 0xFF);
	chk ("FF vuelve al primero", S->GetTurboSoundChip () == 0 && AYRead (0) == 0x11);
	S->outPort (0xFFFD, 0xFE);
	S->outPort (0xFFFD, 5);
	S->outPort (0xFFFD, 0xFF);
	S->outPort (0xFFFD, 0xFE);
	chk ("elegir el chip no cambia el registro elegido", S->m_AY.GetAddressLatch () == 0
							     && S->m_AY2.GetAddressLatch () == 5);
	S->outPort (0xFFFD, 0xFF);

	// suenan los dos
	S->m_Audio.Reset ();
	S->outPort (0xFFFD, 0xFE);
	AYWrite (7, 0x3E);		// el tono A, sin ruido
	AYWrite (1, 0x01);
	S->m_Audio.AdvanceTo (20000);
	int nMax = 0;
	for (unsigned i = 0; i < S->m_Audio.GetFrameCount () * 2; i++)
		if (abs (S->m_Audio.GetBuffer ()[i]) > nMax) nMax = abs (S->m_Audio.GetBuffer ()[i]);
	chk ("el segundo AY suena", nMax > 1000);

	S->Reset ();
	chk ("el reset elige el primero y borra el segundo", S->GetTurboSoundChip () == 0 && S->m_AY2.GetRegister (0) == 0);

	// cada modelo, el suyo
	S->SetModel (ModelPentagon);
	chk ("puesto solo en el 128K: el Pentagon, sin él", S->GetModel () == ModelPentagon && !S->HasTurboSound ());
	S->SetTurboSound (true);
	chk ("puesto en el Pentagon: con él", S->HasTurboSound ()
	     && S->GetTurboSoundModels () == ((1U << Model128K) | (1U << ModelPentagon)));
	S->SetModel (Model128K);
	S->SetTurboSound (false);
	S->SetModel (ModelPentagon);
	chk ("quitarlo en el 128K no lo quita en el Pentagon", S->HasTurboSound ()
	     && S->GetTurboSoundModels () == (1U << ModelPentagon));

	// la lista de turbosound=
	char List[SETTING_VALUE_LEN];
	ModelListFromMask (ModelMaskFromList ("pentagon,128K,zx81,nada"), List, sizeof List);
	chk ("lista: pentagon,128K -> 128k,pentagon (sin los que no son)", strcmp (List, "128k,pentagon") == 0);
	ModelListFromMask (ModelMaskFromList ("1"), List, sizeof List);
	chk ("lista: 1, todos", strcmp (List, "1") == 0 && (ModelMaskFromList ("1") & (1U << ModelTC2068)) == 0
	     && (ModelMaskFromList ("1") & (1U << Model48K)) != 0);
	ModelListFromMask (ModelMaskFromList ("1") & ~(1U << Model48K), List, sizeof List);
	chk ("lista: todos menos el 48K cabe en la opción", strlen (List) > 0 && strlen (List) < SETTING_VALUE_LEN - 1
	     && strstr (List, "48k,") != List && ModelMaskFromList (List) == (ModelMaskFromList ("1") & ~(1U << Model48K)));
	ModelListFromMask (0, List, sizeof List);
	chk ("lista: ninguno, 0", strcmp (List, "0") == 0 && ModelMaskFromList ("0") == 0);

	// modelos
	S->SetTurboSoundModels (ModelMaskFromList ("1"));
	chk ("Pentagon: con TurboSound", S->GetModel () == ModelPentagon && S->HasTurboSound ());
	S->SetModel (ModelPlus3);
	S->outPort (0xFFFD, 0xFE);
	AYWrite (2, 0x33);
	chk ("+3: con TurboSound; 0xBFFD se lee como 0xFFFD, del elegido",
	     S->HasTurboSound () && S->inPort (0xBFFD) == 0x33 && S->m_AY.GetRegister (2) == 0);
	S->SetModel (Model48K);
	chk ("48K sin la interfaz AY: sin TurboSound", !S->HasTurboSound ());
	S->SetAYInterface (true);
	chk ("48K con la interfaz AY: con TurboSound", S->HasTurboSound ());
	S->SetAYInterface (false);
	S->SetModel (ModelTC2068);
	chk ("TC2068: sin TurboSound (su AY va en F5 y F6)", S->GetModel () == ModelTC2068 && S->HasAY () && !S->HasTurboSound ());

	// .SZX
	static u8 Buffer[SNAPSHOT_MAX_SIZE];
	S->SetModel (Model128K);
	S->Reset ();
	run (5);
	AYWrite (0, 0x44);
	S->outPort (0xFFFD, 0xFE);
	AYWrite (0, 0x55);
	AYWrite (7, 0x38);
	S->outPort (0xFFFD, 3);
	unsigned nSize = S->SaveState (2, Buffer, sizeof Buffer);
	S->SetTurboSoundModels (0);
	S->Reset ();
	const char *pError = S->LoadState (Buffer, nSize, "x.szx");
	chk (".SZX con TurboSound: lo pone en su modelo y vuelven los dos chips",
	     pError == 0 && S->GetTurboSoundModels () == (1U << Model128K) && S->HasTurboSound () && S->GetTurboSoundChip () == 1
	     && S->m_AY.GetRegister (0) == 0x44 && S->m_AY2.GetRegister (0) == 0x55
	     && S->m_AY2.GetRegister (7) == 0x38 && S->m_AY2.GetAddressLatch () == 3);

	// .z80: el segundo no se guarda; vuelve a cero, con el primero elegido
	nSize = S->SaveState (0, Buffer, sizeof Buffer);
	pError = S->LoadState (Buffer, nSize, "x.z80");
	chk (".z80: el primero vuelve, el segundo a cero", pError == 0 && S->m_AY.GetRegister (0) == 0x44
	     && S->m_AY2.GetRegister (0) == 0 && S->GetTurboSoundChip () == 0);

	// sin TurboSound, el .SZX no lleva el bloque
	S->SetTurboSound (false);
	nSize = S->SaveState (2, Buffer, sizeof Buffer);
	bool bAY2 = false;
	for (unsigned i = 0; i + 4 < nSize; i++)
		if (memcmp (Buffer + i, "AY2\0", 4) == 0) bAY2 = true;
	chk ("sin TurboSound: el .SZX sin el bloque AY2", !bAY2);

	printf ("%s\n", fails ? "HAY FALLOS" : "todo bien");
	return fails ? 1 : 0;
}
