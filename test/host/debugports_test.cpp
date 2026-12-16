// El nombre de los puertos en el depurador («Puertos usados»): una entrada
// la da uno solo; una salida puede ir a varios a la vez. En el 128K, un OUT
// a 0x7FFC cambia el borde (A0 = 0) y la paginación (A15 = 0, A1 = 0): lo
// hace scroll17 (José Luis Sánchez). El 0x1F es del Kempston, no del MF.
//
//   (con las mismas FLAGS y CORE que las demás pruebas de la Action)
//   g++ $FLAGS -o debugports_test debugports_test.cpp $CORE roms_host.S
#include "testutil.h"

static bool Is (const char *p, const char *q) { return p != 0 && strcmp (p, q) == 0; }

int main (void)
{
	S = new CSpectrum (&kb, &tape);

	S->SetModel (Model48K);
	run (10);
	chk ("48K: IN 0xFE, ULA (teclado, EAR)", Is (S->PortDevice (0x00FE, TRUE, 0), "ula"));
	chk ("48K: OUT 0xFE, ULA (borde)", Is (S->PortDevice (0x00FE, FALSE, 0), "ulaout"));
	chk ("48K: OUT 0x7FFC, solo la ULA (no hay paginación)", Is (S->PortDevice (0x7FFC, FALSE, 0), "ulaout"));

	S->SetModel (Model128K);
	run (10);
	chk ("128K: OUT 0x7FFD, paginación", Is (S->PortDevice (0x7FFD, FALSE, 0), "p7ffd"));
	chk ("128K: OUT 0x7FFC, borde y paginación", Is (S->PortDevice (0x7FFC, FALSE, 0), "ulaout,p7ffd"));
	const char *p1 = S->PortDevice (0x7FFC, FALSE, 0);
	S->PortDevice (0x3FFC, FALSE, 0);
	chk ("128K: la combinación se queda (el depurador guarda el puntero)",
	     Is (p1, "ulaout,p7ffd") && p1 == S->PortDevice (0x7FFC, FALSE, 0));
	chk ("128K: OUT 0x3FFC, borde y paginación (A15 = 0, A1 = 0)", Is (S->PortDevice (0x3FFC, FALSE, 0), "ulaout,p7ffd"));
	chk ("128K: IN 0x7FFC, la ULA", Is (S->PortDevice (0x7FFC, TRUE, 0), "ula"));
	chk ("128K: OUT 0xFFFD, AY (registro)", Is (S->PortDevice (0xFFFD, FALSE, 0), "ayr"));
	chk ("128K: OUT 0xBFFD, AY (dato)", Is (S->PortDevice (0xBFFD, FALSE, 0), "ayd"));
	chk ("128K: OUT 0x00FE, solo la ULA (A1 = 1)", Is (S->PortDevice (0x00FE, FALSE, 0), "ulaout"));
	chk ("128K: OUT 0x00FC, ULA y paginación", Is (S->PortDevice (0x00FC, FALSE, 0), "ulaout,p7ffd"));

	printf (fails == 0 ? "todo OK\n" : "%d FALLOS\n", fails);
	return fails != 0;
}
