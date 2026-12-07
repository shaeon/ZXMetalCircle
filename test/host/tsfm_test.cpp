// TurboSound FM (tsfm=): los dos YM2203 de NedoPC. Los SSG siguen siendo los
// dos AY de la TurboSound; el FM, ymfm. En 0xFFFD, 11111<fm><stat><sel>: sel
// elige el chip (1 el primero), stat a 0 hace que 0xFFFD dé el estado del
// FM, fm a 1 para el FM. Los registros 0x10-0xFF son del FM.
//
//  - Con el reset: el primero, el registro del SSG y el FM parado.
//  - Una nota FM suena (y no con el FM parado); los registros del FM no
//    tocan los del AY.
//  - Solo con la TurboSound puesta en el modelo; sin la FM, 0xF8-0xFD son
//    registros, como siempre.
//  - .SZX: los registros del FM en un bloque nuestro, «TSFM».
//
//   (con las mismas FLAGS y CORE que las demás pruebas de la Action)
//   g++ $FLAGS -o tsfm_test tsfm_test.cpp $CORE roms_host.S
#include "testutil.h"
#include "snapshot.h"
#include <stdlib.h>

static void W (u8 nReg, u8 nValue)
{
	S->outPort (0xFFFD, nReg);
	S->outPort (0xBFFD, nValue);
}

// Una nota en el canal 1: algoritmo 7 (los 4 operadores suenan), ataque al
// máximo, volumen al máximo y la nota pulsada
static void Note (void)
{
	W (0xB0, 0x07);
	for (u8 nOp = 0; nOp < 16; nOp += 4)
	{
		W (0x30 + nOp, 0x01);		// DT/MUL
		W (0x40 + nOp, 0x00);		// TL: volumen al máximo
		W (0x50 + nOp, 0x1F);		// AR
		W (0x60 + nOp, 0x00);		// DR
		W (0x70 + nOp, 0x00);		// SR
		W (0x80 + nOp, 0x0F);		// SL/RR
	}
	W (0xA4, 0x22);				// bloque 4
	W (0xA0, 0x69);				// unos 440 Hz
	W (0x28, 0xF0);				// los 4 operadores del canal 1
}

static int Peak (void)
{
	S->m_Audio.ClearBuffer ();
	S->m_Audio.AdvanceTo (S->m_nTstates + 20000);
	S->m_nTstates += 20000;
	int nMax = 0;
	for (unsigned i = 0; i < S->m_Audio.GetFrameCount () * 2; i++)
		if (abs (S->m_Audio.GetBuffer ()[i]) > nMax) nMax = abs (S->m_Audio.GetBuffer ()[i]);
	return nMax;
}

int main (void)
{
	S = new CSpectrum (&kb, &tape);
	static std::vector<u8> RPent = ReadFile (ROMDIR "pentagon.rom");
	S->SetModelROM (ModelPentagon, RPent.data ());
	S->SetModel (ModelPentagon);
	S->SetTurboSoundModels (1U << ModelPentagon);
	S->SetTSFMModels (1U << ModelPentagon);
	S->Reset ();
	chk ("con la TurboSound puesta: la FM", S->HasTurboSound () && S->HasTSFM ());
	chk ("reset: el primero, el registro del SSG y el FM parado",
	     S->GetTurboSoundChip () == 0 && !S->m_bFMStatus && S->GetTSFMChips ()->IsBlocked ());

	// el AY sigue: un registro del SSG y leerlo
	W (0x00, 0x5A);
	S->outPort (0xFFFD, 0x00);
	chk ("el SSG, como un AY", S->inPort (0xFFFD) == 0x5A && S->m_AY.GetRegister (0) == 0x5A);

	// con el FM parado, la nota no suena
	S->m_nTstates = 0;
	S->m_Audio.Reset ();
	Note ();
	int nBlocked = Peak ();
	chk ("los registros del FM no tocan los del AY", S->m_AY.GetRegister (8) == 0 && S->m_AY.GetRegister (0) == 0x5A);

	// 11111 0 0 1: el FM en marcha, el estado, el primero
	S->outPort (0xFFFD, 0xF9);
	chk ("0xF9: el primero, el estado del FM y el FM en marcha",
	     S->GetTurboSoundChip () == 0 && S->m_bFMStatus && !S->GetTSFMChips ()->IsBlocked ());
	chk ("0xFFFD da el estado (sin ocupado)", (S->inPort (0xFFFD) & 0x80) == 0);
	Note ();
	int nOn = Peak ();
	chk ("la nota FM suena (y parada, no)", nBlocked < 50 && nOn > 1000);

	// el segundo chip
	S->outPort (0xFFFD, 0xFA);			// 11111 0 1 0: el segundo, registro del SSG
	chk ("0xFA: el segundo y el registro del SSG", S->GetTurboSoundChip () == 1 && !S->m_bFMStatus);
	W (0xB0, 0x03);
	chk ("cada chip, sus registros", S->GetTSFMChips ()->GetRegisters (1)[0xB0] == 0x03
	     && S->GetTSFMChips ()->GetRegisters (0)[0xB0] == 0x07);

	// .SZX
	static u8 Buffer[SNAPSHOT_MAX_SIZE];
	S->outPort (0xFFFD, 0xF9);
	unsigned nSize = S->SaveState (2, Buffer, sizeof Buffer);
	bool bChunk = false;
	for (unsigned i = 0; i + 4 < nSize; i++)
		if (memcmp (Buffer + i, "TSFM", 4) == 0) bChunk = true;
	S->SetTSFMModels (0);
	S->Reset ();
	const char *pError = S->LoadState (Buffer, nSize, "x.szx");
	chk (".SZX: el bloque TSFM; al cargarlo, la FM con sus registros y el estado",
	     bChunk && pError == 0 && S->HasTSFM () && S->GetTSFMModels () == (1U << ModelPentagon)
	     && S->GetTSFMChips ()->GetRegisters (0)[0xB0] == 0x07 && S->GetTSFMChips ()->GetRegisters (1)[0xB0] == 0x03
	     && S->m_bFMStatus && !S->GetTSFMChips ()->IsBlocked ());

	// sin la FM: 0xF8-0xFD son registros, como en la TurboSound
	S->SetTSFMModels (0);
	S->Reset ();
	chk ("sin la FM, solo la TurboSound", S->HasTurboSound () && !S->HasTSFM ());
	S->outPort (0xFFFD, 0xF9);
	chk ("0xF9, un registro (el 9) como siempre", S->m_AY.GetAddressLatch () == 9 && S->GetTurboSoundChip () == 0);

	// sin la TurboSound no hay FM aunque esté puesta
	S->SetTSFMModels (1U << ModelPentagon);
	S->SetTurboSoundModels (0);
	chk ("sin la TurboSound, tampoco la FM", !S->HasTurboSound () && !S->HasTSFM ());

	printf ("%s\n", fails ? "HAY FALLOS" : "todo bien");
	return fails ? 1 : 0;
}
