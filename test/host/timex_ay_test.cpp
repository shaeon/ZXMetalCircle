// AY y joysticks del TC2068 (paso T2b, ver guia-timex.md; como Fuse,
// machines/tc2068.c y peripherals/joystick.c):
//
//  - El AY está en F5 (registro) y F6 (datos), con solo el byte bajo; el
//    0xFFFD y el 0xBFFD del 128K no hacen nada.
//  - Al leer: F5 y F6 dan el registro elegido, salvo el 14: F5 da FF y F6 el
//    puerto de E/S (FF si es de entrada) con los joysticks Timex a nivel
//    bajo: A8 el 1, A9 el 2 (arriba 0, abajo 1, izquierda 2, derecha 3,
//    disparo 7).
//  - Tipo de joystick «Timex»: con los dos jugadores en Timex, el 1 va al
//    puerto 1 y el 2 al 2; con uno solo, al 1. Se puede elegir en los dos.
//  - El AY suena (el mezclador lo tiene) y va a la mitad del reloj.
//
//   (con las mismas FLAGS y CORE que las demás pruebas de la Action)
//   g++ $FLAGS -o timex_ay_test timex_ay_test.cpp $CORE roms_host.S
#include "testutil.h"

static void AY (u8 nReg, u8 nValue)
{
	S->outPort (0x00F5, nReg);
	S->outPort (0x00F6, nValue);
}

int main (void)
{
	S = new CSpectrum (&kb, &tape);
	std::vector<u8> ROM = ReadFile (ROMDIR "ts2068.rom");
	if (ROM.size () != 0x6000) { chk ("ts2068.rom", false); return 1; }
	S->SetModelROM (ModelTC2068, ROM.data ());
	S->SetModel (ModelTC2068);
	chk ("el TC2068 tiene AY", MachineTiming[ModelTC2068].bHasAY && !MachineTiming[ModelTC2048].bHasAY);

	// registros
	AY (0, 0x5A);
	AY (8, 0x0F);
	S->outPort (0x00F5, 0);
	chk ("F5/F6: se escribe y se lee el registro 0", S->inPort (0x00F6) == 0x5A && S->inPort (0x00F5) == 0x5A);
	chk ("con cualquier byte alto (0x12F5)", (S->outPort (0x12F5, 8), S->inPort (0x34F6)) == 0x0F);
	S->outPort (0xFFFD, 0);
	S->outPort (0xBFFD, 0x77);
	S->outPort (0x00F5, 0);
	chk ("0xFFFD/0xBFFD no tocan el AY", S->inPort (0x00F5) == 0x5A);

	// registro 14 y joysticks
	kb.SetJoystickMode (JoystickTimex);
	kb.SetJoystickMode2 (JoystickNone);
	kb.SetPadPlayer (0, 0);
	kb.SetPadPlayer (1, 1);
	kb.SetGamePadState (0, JOY_UP | JOY_FIRE);
	AY (7, 0x38);				// E/S de entrada
	S->outPort (0x00F5, 14);
	chk ("R14 en F5: FF", S->inPort (0x01F5) == 0xFF);
	chk ("R14 en F6 sin A8 ni A9: FF", S->inPort (0x00F6) == 0xFF);
	chk ("R14 en F6 con A8: el joystick 1 (arriba y disparo a 0: 0x7E)", S->inPort (0x01F6) == 0x7E);
	chk ("con A9: el 2, nada (FF)", S->inPort (0x02F6) == 0xFF);
	kb.SetGamePadState (0, JOY_LEFT);
	chk ("izquierda: bit 2 (0xFB)", S->inPort (0x01F6) == 0xFB);
	kb.SetGamePadState (0, JOY_RIGHT | JOY_DOWN);
	chk ("derecha y abajo: bits 3 y 1 (0xF5)", S->inPort (0x01F6) == 0xF5);

	kb.SetJoystickMode2 (JoystickTimex);
	chk ("Timex en los dos jugadores: se puede", CZXKeyboard::CanCombine (JoystickTimex, JoystickTimex)
						   && !CZXKeyboard::CanCombine (JoystickKempston, JoystickKempston));
	kb.SetGamePadState (0, JOY_UP);
	kb.SetGamePadState (1, JOY_FIRE);
	chk ("los dos: el jugador 1 en A8 (0xFE) y el 2 en A9 (0x7F)",
	     S->inPort (0x01F6) == 0xFE && S->inPort (0x02F6) == 0x7F);
	chk ("A8 y A9 a la vez: los dos (0x7E)", S->inPort (0x03F6) == 0x7E);
	kb.SetJoystickMode (JoystickKempston);
	chk ("solo el jugador 2 en Timex: va al puerto 1", S->inPort (0x01F6) == 0x7F && S->inPort (0x02F6) == 0xFF);
	kb.SetGamePadState (0, 0);
	kb.SetGamePadState (1, 0);

	AY (7, 0x78);				// E/S de salida
	AY (14, 0xF0);
	kb.SetJoystickMode (JoystickTimex);
	kb.SetJoystickMode2 (JoystickNone);
	kb.SetGamePadState (0, JOY_UP);
	chk ("R14 de salida: lo escrito, con el joystick (0xF0)", S->inPort (0x01F6) == 0xF0);
	chk ("y sin A8: lo escrito (0xF0)", S->inPort (0x00F6) == 0xF0);
	kb.SetGamePadState (0, 0);

	// el AY suena
	AY (7, 0x3E);				// tono A
	AY (0, 0x40); AY (1, 0x00);
	AY (8, 0x0F);
	int nMin = 1 << 30, nMax = -(1 << 30);
	for (int i = 0; i < 2000; i++)
	{
		int L, R;
		S->GetAY ()->Tick (&L, &R);
		if (L < nMin) nMin = L;
		if (L > nMax) nMax = L;
	}
	chk ("el AY suena (el tono A sube y baja)", nMax > nMin);

	printf (fails == 0 ? "todo OK\n" : "%d FALLOS\n", fails);
	return fails != 0;
}
