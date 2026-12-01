// Unipolbrit Komputer 2086 (paso T4, ver guia-timex.md): el TC2068 polaco,
// con su ROM (la de Timex con otro mensaje al arrancar) y un solo puerto de
// joystick (en el sitio del 2 lleva el de impresora). Su ROM no viene con el
// emulador: la prueba usa la del TS2068 con otro mensaje.
//
//  - Mismos tiempos que el TC2068 (PAL, 3,5 MHz) y todo lo suyo.
//  - El joystick Timex 2 (A9) no está.
//  - Snapshots: se graba como TC2068 (.Z80 hardware 15, .SZX máquina 9) y,
//    en el .SZX, siempre con su ROM; cargado en el UK2086, se queda en él;
//    en el TC2068, su ROM entra como cartucho de HOME.
//
//   (con las mismas FLAGS y CORE que las demás pruebas de la Action)
//   g++ $FLAGS -o uk2086_test uk2086_test.cpp $CORE roms_host.S
#include "testutil.h"
#include "snapshot.h"

static u8 Buffer[SNAPSHOT_MAX_SIZE];

int main (void)
{
	std::vector<u8> TS = ReadFile (ROMDIR "ts2068.rom");
	if (TS.size () != 0x6000) { chk ("ts2068.rom", false); return 1; }
	std::vector<u8> UK = TS;
	const char *pMsg = "UNIPOLBRIT";		// (otro mensaje: en el © de Timex)
	unsigned nCopy = 0;
	for (unsigned i = 0; i + 5 < 0x4000; i++)
	{
		if (memcmp (&UK[i], "Time", 4) == 0)
		{
			memcpy (&UK[i], pMsg, 4);
			nCopy = i;
			break;
		}
	}
	if (nCopy == 0) { chk ("el mensaje en la ROM", false); return 1; }

	S = new CSpectrum (&kb, &tape);
	S->SetModelROM (ModelTC2068, TS.data ());
	chk ("sin su ROM no está", !S->IsModelAvailable (ModelUK2086));
	S->SetModelROM (ModelUK2086, UK.data ());
	S->SetModel (ModelUK2086);
	chk ("con su ROM, sí: UK2086 a 3,5 MHz, 50 Hz",
	     S->GetModel () == ModelUK2086 && S->GetClockFreq () == 3500000 && S->peek8 (nCopy) == 'U');
	run (180);
	chk ("arranca (en su ROM)", S->m_CPU.getRegPC () < 0x4000);
	chk ("sin sonido de carga, como los Timex", !S->GetAudio ()->IsTapeSoundModel ());

	// un joystick
	kb.SetJoystickMode (JoystickTimex);
	kb.SetJoystickMode2 (JoystickTimex);
	kb.SetPadPlayer (0, 0);
	kb.SetPadPlayer (1, 1);
	kb.SetGamePadState (0, JOY_UP);
	kb.SetGamePadState (1, JOY_FIRE);
	S->outPort (0x00F5, 7);
	S->outPort (0x00F6, 0x38);
	S->outPort (0x00F5, 14);
	chk ("el joystick 1 (A8), sí", S->inPort (0x01F6) == 0xFE);
	chk ("el 2 (A9), no: no tiene ese puerto", S->inPort (0x02F6) == 0xFF);
	kb.SetGamePadState (0, 0);
	kb.SetGamePadState (1, 0);
	kb.SetJoystickMode (JoystickKempston);
	kb.SetJoystickMode2 (JoystickNone);

	// snapshots
	S->poke8 (0x6000, 0x86);
	unsigned nSize = S->SaveState (0, Buffer, sizeof Buffer);
	chk (".Z80: como el TC2068 (hardware 15)", nSize > 0 && Buffer[34] == 15);
	CSpectrum *T = new CSpectrum (&kb, &tape);
	T->SetModelROM (ModelTC2068, TS.data ());
	T->SetModelROM (ModelUK2086, UK.data ());
	T->SetModel (ModelUK2086);
	chk (".Z80 cargado en el UK2086: se queda en él",
	     T->LoadState (Buffer, nSize, "t.z80") == 0 && T->GetModel () == ModelUK2086 && T->peek8 (0x6000) == 0x86);
	nSize = S->SaveState (2, Buffer, sizeof Buffer);
	bool bROM = false;
	for (unsigned i = 8; i + 4 < nSize; i++) bROM = bROM || memcmp (Buffer + i, "ROM\0", 4) == 0;
	chk (".SZX: máquina 9 (TC2068), con su ROM", nSize > 0 && Buffer[6] == 9 && bROM);
	chk (".SZX cargado en el UK2086: en él, sin cartucho",
	     T->LoadState (Buffer, nSize, "t.szx") == 0 && T->GetModel () == ModelUK2086
	     && !T->HasDockContents () && T->peek8 (nCopy) == 'U');
	T->SetModel (Model48K);
	chk (".SZX cargado en otro: el TC2068, con su ROM como cartucho de HOME",
	     T->LoadState (Buffer, nSize, "t.szx") == 0 && T->GetModel () == ModelTC2068
	     && T->IsDockInserted () && T->peek8 (nCopy) == 'U' && T->peek8 (0x6000) == 0x86);

	printf (fails == 0 ? "todo OK\n" : "%d FALLOS\n", fails);
	return fails != 0;
}
