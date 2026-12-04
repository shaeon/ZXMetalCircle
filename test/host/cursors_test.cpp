// Los cursores del PC y la tecla de disparo (cursors= y kbdfire=):
// - «teclas y joystick» (both) con un joystick que se lee como teclas
//   (Sinclair 1 y 2, Cursor, QAOP): solo joystick, sin CAPS SHIFT + 5-8 (si
//   no, con Sinclair 1 la derecha daba 7 y 8, derecha y abajo, como vio
//   Rodolfo Guerra en su TK90X);
// - «both» con Kempston: las dos cosas, como siempre;
// - kbdfire=tab: TAB dispara cuando los cursores son solo joystick, y las
//   teclas Windows hacen de modo extendido; si no, TAB es el modo extendido y
//   disparan las teclas Windows.
//
//   g++ -O2 -std=c++17 -I. -I$S -o cursors_test cursors_test.cpp $S/zxkeyboard.cpp
#include "zxkeyboard.h"
#include <stdio.h>

static int fails = 0;
static void chk (const char *n, unsigned got, unsigned exp)
{
	if (got != exp) { printf ("FALLO %s: %02X != %02X\n", n, got, exp); fails++; }
	else printf ("ok    %s\n", n);
}

#define K_RIGHT	0x4F
#define K_LEFT	0x50
#define K_TAB	0x2B
#define M_LGUI	0x08

static CZXKeyboard kb;

static void Keys (u8 nMods, u8 nKey)
{
	u8 Raw[6] = {nKey, 0, 0, 0, 0, 0};
	kb.SetPCKeys (nMods, Raw);
}

// filas (activas a 0, 5 bits): FE = CS Z X C V, F7 = 1-5, EF = 0 9 8 7 6, 7F = SP SS M N B
static unsigned Row (u8 nHigh)	{ return ~kb.ReadPort (nHigh) & 0x1F; }

int main ()
{
	kb.SetKbdFire (KbdFireTab);

	// Sinclair 1 con «both»: la derecha es solo el 7, sin CAPS SHIFT ni el 8
	kb.SetJoystickMode (JoystickSinclair1);
	kb.SetCursorMode (CursorBoth);
	chk ("sinclair 1: cursores solo joystick", kb.CursorsAreJoystickOnly (), 1);
	Keys (0, K_RIGHT);
	chk ("sinclair 1, derecha: solo el 7", Row (0xEF), 0x08);
	chk ("sinclair 1, derecha: sin CAPS SHIFT", Row (0xFE), 0x00);

	// Sinclair 2: la izquierda es el 1, sin el 5 (disparo)
	kb.SetJoystickMode (JoystickSinclair2);
	Keys (0, K_LEFT);
	chk ("sinclair 2, izquierda: solo el 1", Row (0xF7), 0x01);

	// TAB dispara (Sinclair 1: el 0) y las teclas Windows son el modo extendido
	kb.SetJoystickMode (JoystickSinclair1);
	Keys (0, K_TAB);
	chk ("sinclair 1, TAB: disparo (el 0)", Row (0xEF), 0x01);
	chk ("sinclair 1, TAB: sin modo extendido", Row (0xFE) | Row (0x7F), 0x00);
	Keys (M_LGUI, 0);
	chk ("sinclair 1, Windows: CAPS SHIFT", Row (0xFE), 0x01);
	chk ("sinclair 1, Windows: SYMBOL SHIFT", Row (0x7F), 0x02);
	chk ("sinclair 1, Windows: sin disparo", Row (0xEF), 0x00);

	// Kempston con «both»: cursor del Spectrum y joystick; TAB es el modo
	// extendido y las teclas Windows disparan, como antes
	kb.SetJoystickMode (JoystickKempston);
	chk ("kempston: cursores no solo joystick", kb.CursorsAreJoystickOnly (), 0);
	Keys (0, K_RIGHT);
	chk ("kempston, derecha: CAPS SHIFT", Row (0xFE), 0x01);
	chk ("kempston, derecha: el 8", Row (0xEF), 0x04);
	chk ("kempston, derecha: joystick", kb.ReadKempston (), JOY_RIGHT);
	Keys (0, K_TAB);
	chk ("kempston, TAB: modo extendido (CS)", Row (0xFE), 0x01);
	chk ("kempston, TAB: modo extendido (SS)", Row (0x7F), 0x02);
	chk ("kempston, TAB: sin disparo", kb.ReadKempston (), 0);
	Keys (M_LGUI, 0);
	chk ("kempston, Windows: disparo", kb.ReadKempston (), JOY_FIRE);

	// Kempston con cursors=joystick: TAB dispara, Windows es el modo extendido
	kb.SetCursorMode (CursorJoystickOnly);
	Keys (0, K_RIGHT);
	chk ("kempston solo joystick, derecha: sin teclas", Row (0xFE) | Row (0xEF), 0x00);
	chk ("kempston solo joystick, derecha: joystick", kb.ReadKempston (), JOY_RIGHT);
	Keys (0, K_TAB);
	chk ("kempston solo joystick, TAB: disparo", kb.ReadKempston (), JOY_FIRE);
	Keys (M_LGUI, 0);
	chk ("kempston solo joystick, Windows: modo extendido", Row (0xFE) | (Row (0x7F) << 8), 0x0201);
	chk ("kempston solo joystick, Windows: sin disparo", kb.ReadKempston (), 0);

	// cursors=keys: solo teclas, TAB modo extendido, nada dispara
	kb.SetCursorMode (CursorKeysOnly);
	Keys (0, K_RIGHT);
	chk ("solo teclas, derecha: CS + 8", Row (0xFE) | (Row (0xEF) << 8), 0x0401);
	chk ("solo teclas, derecha: sin joystick", kb.ReadKempston (), 0);
	Keys (0, K_TAB);
	chk ("solo teclas, TAB: modo extendido", Row (0xFE) | (Row (0x7F) << 8), 0x0201);

	// kbdfire=win (como antes): TAB siempre es el modo extendido
	kb.SetKbdFire (KbdFireWindows);
	kb.SetCursorMode (CursorJoystickOnly);
	Keys (0, K_TAB);
	chk ("win, TAB: modo extendido", Row (0xFE) | (Row (0x7F) << 8), 0x0201);
	chk ("win, TAB: sin disparo", kb.ReadKempston (), 0);
	Keys (M_LGUI, 0);
	chk ("win, Windows: disparo", kb.ReadKempston (), JOY_FIRE);

	// sin joystick: los cursores, teclas
	kb.SetKbdFire (KbdFireTab);
	kb.SetJoystickMode (JoystickNone);
	kb.SetCursorMode (CursorBoth);
	Keys (0, K_RIGHT);
	chk ("sin joystick, derecha: CS + 8", Row (0xFE) | (Row (0xEF) << 8), 0x0401);

	printf (fails ? "%d FALLOS\n" : "todo OK\n", fails);
	return fails != 0;
}
