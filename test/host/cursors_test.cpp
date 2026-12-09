// Los cursores del PC y la tecla de disparo (cursors= y kbdfire=):
// - «teclas y joystick» (both) con un joystick que se lee como teclas
//   (Sinclair 1 y 2, Cursor, QAOP): solo joystick, sin CAPS SHIFT + 5-8 (si
//   no, con Sinclair 1 la derecha daba 7 y 8, derecha y abajo, como vio
//   Rodolfo Guerra en su TK90X);
// - «both» con Kempston, Fuller y Timex: también solo joystick, como
//   ESPectrum (hasta la 1.14, las dos cosas); en el ZX81 y el ZX80, las dos;
// - Mayúsculas + cursor, con los cursores solo joystick: la tecla de cursor
//   del Spectrum, sin el joystick (como ESPectrum);
// - el teclado numérico, con un joystick, es el joystick (8 4 6 2, el 5
//   abajo y las diagonales); sin joystick, los números;
// - AltGr también dispara (y entonces no es el Alt de los atajos);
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
#define M_RCTRL	0x10
#define M_LSHIFT 0x02
#define M_RALT	0x40
#define KP(n)	((n) == 0 ? 0x62 : 0x58 + (n))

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

	// Kempston con «both»: solo joystick, como ESPectrum; TAB dispara y las
	// teclas Windows son el modo extendido
	kb.SetJoystickMode (JoystickKempston);
	chk ("kempston: cursores solo joystick", kb.CursorsAreJoystickOnly (), 1);
	Keys (0, K_RIGHT);
	chk ("kempston, derecha: sin CAPS SHIFT", Row (0xFE), 0x00);
	chk ("kempston, derecha: sin el 8", Row (0xEF), 0x00);
	chk ("kempston, derecha: joystick", kb.ReadKempston (), JOY_RIGHT);
	Keys (0, K_TAB);
	chk ("kempston, TAB: disparo", kb.ReadKempston (), JOY_FIRE);
	chk ("kempston, TAB: sin modo extendido", Row (0xFE) | Row (0x7F), 0x00);
	kb.SetJoystickMode (JoystickFuller);
	chk ("fuller: cursores solo joystick", kb.CursorsAreJoystickOnly (), 1);
	kb.SetJoystickMode (JoystickTimex);
	chk ("timex: cursores solo joystick", kb.CursorsAreJoystickOnly (), 1);
	kb.SetJoystickMode (JoystickKempston);

	// Mayúsculas + cursor: la tecla de cursor del Spectrum, sin el joystick
	Keys (M_LSHIFT, K_RIGHT);
	chk ("kempston, Mayúsculas + derecha: CS + 8", Row (0xFE) | (Row (0xEF) << 8), 0x0401);
	chk ("kempston, Mayúsculas + derecha: sin joystick", kb.ReadKempston (), 0);
	kb.SetJoystickMode (JoystickSinclair1);
	Keys (M_LSHIFT, K_RIGHT);
	chk ("sinclair 1, Mayúsculas + derecha: CS + 8 (no el 7)", Row (0xFE) | (Row (0xEF) << 8), 0x0401);
	kb.SetJoystickMode (JoystickKempston);

	// el teclado numérico: el joystick
	Keys (0, KP (8));
	chk ("kempston, 8 numérico: arriba", kb.ReadKempston (), JOY_UP);
	chk ("kempston, 8 numérico: sin el 8", Row (0xEF), 0x00);
	Keys (0, KP (5));
	chk ("kempston, 5 numérico: abajo", kb.ReadKempston (), JOY_DOWN);
	Keys (0, KP (9));
	chk ("kempston, 9 numérico: arriba y derecha", kb.ReadKempston (), JOY_UP | JOY_RIGHT);
	Keys (0, KP (0));
	chk ("kempston, 0 numérico: disparo", kb.ReadKempston (), JOY_FIRE);
	kb.SetJoystickMode (JoystickSinclair1);
	Keys (0, KP (4));
	chk ("sinclair 1, 4 numérico: izquierda (el 6)", Row (0xEF), 0x10);

	// AltGr: disparo (y no es el Alt de los atajos)
	kb.SetJoystickMode (JoystickKempston);
	chk ("kempston: AltGr dispara", kb.IsRAltFire (), 1);
	Keys (M_RALT, K_RIGHT);
	chk ("kempston, AltGr + derecha: disparo y derecha", kb.ReadKempston (), JOY_FIRE | JOY_RIGHT);

	// en el ZX81, «both» con Kempston sigue siendo las dos cosas
	kb.SetKeyLayout (CZXKeyboard::KeyLayoutZX81);
	chk ("zx81, kempston: cursores también teclas", kb.CursorsAreJoystickOnly (), 0);
	kb.SetKeyLayout (CZXKeyboard::KeyLayoutSpectrum);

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

	// cursors=keys: solo teclas, TAB modo extendido, nada dispara (salvo el
	// teclado numérico, que sigue siendo el joystick)
	kb.SetCursorMode (CursorKeysOnly);
	chk ("solo teclas: AltGr no dispara", kb.IsRAltFire (), 0);
	Keys (0, KP (6));
	chk ("solo teclas, 6 numérico: joystick", kb.ReadKempston (), JOY_RIGHT);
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
	Keys (0, KP (7));
	chk ("sin joystick, 7 numérico: el 7", Row (0xEF), 0x08);
	chk ("sin joystick: AltGr no dispara", kb.IsRAltFire (), 0);

	// los papeles de las teclas (tabkey=, winkeys=, rctrlkey=, altgrkey=):
	// por defecto (como el teclado nuevo), TAB modo extendido, Windows y
	// AltGr disparo y el Ctrl derecho SYMBOL SHIFT
	CZXKeyboard *pNew = new CZXKeyboard;
	chk ("por defecto: TAB modo extendido", pNew->GetKeyRole (RoleKeyTab), KeyRoleExtended);
	chk ("por defecto: Windows disparo", pNew->GetKeyRole (RoleKeyWindows), KeyRoleFire);
	chk ("por defecto: Ctrl derecho SYMBOL SHIFT", pNew->GetKeyRole (RoleKeyRightCtrl), KeyRoleSymbolShift);
	chk ("por defecto: AltGr disparo", pNew->GetKeyRole (RoleKeyAltGr), KeyRoleFire);
	delete pNew;

	kb.SetKbdFire (KbdFireWindows);
	kb.SetJoystickMode (JoystickKempston);
	kb.SetCursorMode (CursorBoth);
	kb.SetKeyRole (RoleKeyTab, KeyRoleFire);
	Keys (0, K_TAB);
	chk ("TAB disparo: dispara", kb.ReadKempston (), JOY_FIRE);
	chk ("TAB disparo: sin modo extendido", Row (0xFE) | Row (0x7F), 0x00);
	kb.SetKeyRole (RoleKeyWindows, KeyRoleExtended);
	Keys (M_LGUI, 0);
	chk ("Windows modo extendido", Row (0xFE) | (Row (0x7F) << 8), 0x0201);
	chk ("Windows modo extendido: sin disparo", kb.ReadKempston (), 0);
	kb.SetKeyRole (RoleKeyWindows, KeyRoleNone);
	Keys (M_LGUI, 0);
	chk ("Windows nada", Row (0xFE) | Row (0x7F) | kb.ReadKempston (), 0);
	kb.SetKeyRole (RoleKeyRightCtrl, KeyRoleFire);
	Keys (M_RCTRL, 0);
	chk ("Ctrl derecho disparo", kb.ReadKempston (), JOY_FIRE);
	chk ("Ctrl derecho disparo: sin SYMBOL SHIFT", Row (0x7F), 0x00);
	kb.SetKeyRole (RoleKeyRightCtrl, KeyRoleExtended);
	Keys (M_RCTRL, 0);
	chk ("Ctrl derecho modo extendido", Row (0xFE) | (Row (0x7F) << 8), 0x0201);
	kb.SetKeyRole (RoleKeyAltGr, KeyRoleAlt);
	chk ("AltGr Alt: no dispara", kb.IsRAltFire (), 0);

	// «disparo» sin joystick en el teclado: cada tecla, lo suyo
	kb.SetKeyRole (RoleKeyRightCtrl, KeyRoleFire);
	kb.SetKeyRole (RoleKeyWindows, KeyRoleFire);
	kb.SetKeyRole (RoleKeyAltGr, KeyRoleFire);
	kb.SetCursorMode (CursorKeysOnly);
	Keys (0, K_TAB);
	chk ("cursores teclas, TAB disparo: modo extendido", Row (0xFE) | (Row (0x7F) << 8), 0x0201);
	Keys (M_RCTRL, 0);
	chk ("cursores teclas, Ctrl derecho disparo: SYMBOL SHIFT", Row (0x7F), 0x02);
	Keys (M_LGUI, 0);
	chk ("cursores teclas, Windows disparo: nada", Row (0xFE) | Row (0x7F) | kb.ReadKempston (), 0);
	chk ("cursores teclas, AltGr disparo: Alt", kb.IsRAltFire (), 0);
	kb.SetCursorMode (CursorBoth);
	kb.SetJoystickMode (JoystickNone);
	Keys (0, K_TAB);
	chk ("sin joystick, TAB disparo: modo extendido", Row (0xFE) | (Row (0x7F) << 8), 0x0201);

	// kbdfire= de antes: los papeles equivalentes
	kb.SetKbdFire (KbdFireRightCtrl);
	chk ("kbdfire=rctrl: Ctrl derecho disparo, Windows nada, TAB modo extendido",
	     kb.GetKeyRole (RoleKeyRightCtrl) == KeyRoleFire && kb.GetKeyRole (RoleKeyWindows) == KeyRoleNone
	     && kb.GetKeyRole (RoleKeyTab) == KeyRoleExtended, 1);
	kb.SetKbdFire (KbdFireNone);
	chk ("kbdfire=none: AltGr Alt, Windows nada", kb.GetKeyRole (RoleKeyAltGr) == KeyRoleAlt
	     && kb.GetKeyRole (RoleKeyWindows) == KeyRoleNone, 1);
	kb.SetKbdFire (KbdFireTab);
	chk ("kbdfire=tab: TAB disparo, Windows modo extendido", kb.GetKeyRole (RoleKeyTab) == KeyRoleFire
	     && kb.GetKeyRole (RoleKeyWindows) == KeyRoleExtended, 1);

	printf (fails ? "%d FALLOS\n" : "todo OK\n", fails);
	return fails != 0;
}
