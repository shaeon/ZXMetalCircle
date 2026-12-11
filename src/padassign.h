//
// padassign.h
//
// A qué jugador va cada mando conectado (pad1=, pad2=, padextra=). Sin
// nada de la Pi, para poder probarlo en el PC.
//
#ifndef _zx_padassign_h
#define _zx_padassign_h

#include <circle/types.h>

#define PAD_ASSIGN_MENU	0xFF		// el mando solo sirve en los menús

// Ids: "vvvv:pppp@ruta" de cada hueco, el modelo y el puerto USB (ver
// usbport.h; "vvvv:pppp" si no se sabe el puerto; vale cualquier cosa si no
// hay mando); bConnected: si hay mando en el hueco. pPad1, pPad2: "auto" o
// un mando: "vvvv:pppp@ruta" (ese modelo en ese puerto o, si no está ahí, el
// único conectado de ese modelo), o como antes "vvvv:pppp" (el primero de ese
// modelo) o "vvvv:pppp#n" (el n-ésimo). pExtra: "menu", "p1" o "p2".
// bPlayer2: si hay jugador 2.
// Deja en Players[i] 0 (jugador 1), 1 (jugador 2) o PAD_ASSIGN_MENU.
// - primero se busca el mando de cada jugador que lo tenga elegido en su
//   puerto (el jugador 1 antes), luego los elegidos que no están en el suyo;
//   si el elegido no está, ese jugador no tiene mando;
// - con "auto", el primero conectado que no sea del otro jugador;
// - el jugador 2 solo con bPlayer2;
// - los demás: pExtra ("p2" sin jugador 2 cuenta como "p1").
void AssignPads (unsigned nPads, const char *const Ids[], const boolean bConnected[],
		 const char *pPad1, const char *pPad2, const char *pExtra, boolean bPlayer2,
		 u8 Players[]);

#endif
