//
// zxkeyboard.h - Traducción de teclado USB (HID) a la matriz del Spectrum y joysticks
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _zx_zxkeyboard_h
#define _zx_zxkeyboard_h

#include "hostinput.h"
#include <circle/types.h>

// Mismo orden que el ciclo del botón Select de ZXBaremulator
enum TJoystickMode
{
	JoystickNone,		// cursores del PC = CAPS SHIFT + 5/6/7/8
	JoystickKempston,	// puertos con A5 = 0, como el 0x1F (disparo 2 = bit 5)
	JoystickFuller,		// puerto 0x7F
	JoystickSinclair1,	// 6-0, disparo 2 = X
	JoystickSinclair2,	// 1-5, disparo 2 = Z
	JoystickCursor,		// 5-8 + 0 (Cursor/AGF/Protek), disparo 2 = 9
	JoystickQAOP,		// Q A O P, disparo SPACE, disparo 2 = M
	JoystickTimex,		// TC2068/TS2068: registro 14 del AY (puertos 1 y 2, A8 y A9)
	JoystickModeCount
};

// Los valores de joystick= y joystick2= (y de las carpetas de los perfiles)
extern const char *const JoystickKeys[JoystickModeCount];

#define PAD_MENU_ONLY	0xFF	// SetPadPlayer: el mando solo sirve en los menús

// Bits del estado de un joystick
#define JOY_RIGHT	0x01
#define JOY_LEFT	0x02
#define JOY_DOWN	0x04
#define JOY_UP		0x08
#define JOY_FIRE	0x10
#define JOY_FIRE2	0x20

#define MAX_GAMEPADS	4

// Qué hacen los cursores del teclado del PC cuando hay un joystick elegido
// (cursors=; Alt+F4 o Mayúsculas+F4 los cambia)
enum TCursorMode
{
	CursorBoth,		// teclas de cursor del Spectrum y joystick a la vez; con
				// un joystick que se lee como teclas (Sinclair, Cursor,
				// QAOP), solo joystick: sus teclas chocarían con las del cursor
	CursorKeysOnly,		// solo CAPS SHIFT + 5/6/7/8
	CursorJoystickOnly,	// solo joystick
	CursorModeCount
};

// Lo que hace cada una de las teclas que se pueden cambiar (tabkey=,
// winkeys=, rctrlkey=, altgrkey=). «Disparo» solo cuando el teclado maneja
// un joystick (hay uno y los cursores no son «teclas»); si no, la tecla hace
// lo suyo: TAB el modo extendido, el Ctrl derecho SYMBOL SHIFT, AltGr el Alt
// de los atajos y las teclas Windows nada
enum TKeyRole
{
	KeyRoleExtended,	// modo extendido (CAPS SHIFT + SYMBOL SHIFT)
	KeyRoleFire,		// disparo del joystick
	KeyRoleSymbolShift,	// SYMBOL SHIFT (solo el Ctrl derecho)
	KeyRoleNone,		// nada (solo las teclas Windows)
	KeyRoleAlt		// el Alt de los atajos del emulador (solo AltGr)
};

enum TRoleKey
{
	RoleKeyTab,		// por defecto, modo extendido
	RoleKeyWindows,		// las dos; por defecto, disparo
	RoleKeyRightCtrl,	// por defecto, SYMBOL SHIFT
	RoleKeyAltGr,		// por defecto, disparo
	RoleKeyCount
};

// La opción de antes (kbdfire=, hasta la 1.14): SetKbdFire pone los papeles
// equivalentes de las cuatro teclas
enum TKbdFire
{
	KbdFireWindows,		// las dos teclas Windows; los dos Ctrl, SYMBOL SHIFT
	KbdFireRightCtrl,	// el Ctrl derecho (como antes de la 1.08)
	KbdFireNone,		// ninguna (sigue el 0 del teclado numérico)
	KbdFireTab		// (por defecto) TAB, cuando los cursores son solo
				// joystick, y las teclas Windows hacen de modo extendido;
				// si no, como KbdFireWindows
};

// El teclado y los joysticks del Spectrum: las teclas del PC (de CHostInput),
// el teclado GPIO y los mandos, en su matriz de 8x5 y en los joysticks
// Kempston, Sinclair, Cursor, Fuller y QAOP; y el ratón Kempston
class CZXKeyboard : public CMachineInput
{
public:
	CZXKeyboard (void);

	// CMachineInput (desde CHostInput, en el contexto del manejador USB)
	void SetPCKeys (u8 nModifiers, const u8 RawKeys[6]) override;
	void ReleasePCKeys (void) override;
	void SetCaptured (boolean bCaptured) override	{ m_bCaptured = bCaptured; }
	void ReleaseAll (void) override;

	// Lectura del puerto del teclado (byte alto de la dirección)
	u8 ReadPort (u8 nHighByte) const;
	u8 ReadKempston (void) const;
	u8 ReadFuller (void) const;
	// Timex: el joystick del puerto nPort (0 = A8, 1 = A9), activo a nivel
	// alto (arriba 0, abajo 1, izquierda 2, derecha 3, disparo 7). Con los
	// dos jugadores en Timex, el 1 va al puerto 1 y el 2 al 2; con uno, al 1
	u8 ReadTimex (unsigned nPort) const;

	// Estado de un mando USB (bits JOY_*); se combina con los cursores del teclado
	void SetGamePadState (unsigned nIndex, u8 nState);
	// Teclas del Spectrum que mantiene pulsadas un mando (su perfil), como la
	// matriz (fila, bit); se suman a las demás mientras el mando juega
	void SetPadKeys (unsigned nIndex, const u8 Matrix[8]);

	// Ratón Kempston (activo si hay ratón y el joystick no es Kempston)
	void SetMousePresent (boolean bPresent);
	boolean IsMouseActive (void) const
		{ return m_bMousePresent && m_JoystickMode != JoystickKempston && m_JoystickMode2 != JoystickKempston; }
	void MouseUpdate (unsigned nButtons, int nDX, int nDY, int nWheel);
	void SetMouseSensitivity (unsigned nPercent);	// 10-200 (100: tal cual)
	u8 ReadMouseButtons (void) const;
	u8 ReadMouseX (void) const	{ return m_nMouseX; }
	u8 ReadMouseY (void) const	{ return m_nMouseY; }
	// El ratón tal cual, para el SAM Coupé: lo recorrido desde el arranque (X a
	// la derecha, Y hacia arriba) y los botones (0 izquierdo, 1 derecho, 2 central)
	boolean IsMousePresent (void) const	{ return m_bMousePresent; }
	int GetMouseTravelX (void) const	{ return (int) m_nMouseTravelX; }
	int GetMouseTravelY (void) const	{ return (int) m_nMouseTravelY; }
	unsigned GetMouseButtons (void) const	{ return m_nMouseButtons; }

	// Lo que marca el joystick del jugador 0 o 1 (bits JOY_*), sea cual sea
	u8 GetPlayerJoystick (unsigned nPlayer) const	{ return GetJoystickState (nPlayer); }

	void SetJoystickMode (TJoystickMode Mode);
	void SetCursorMode (TCursorMode Mode)	{ m_CursorMode = Mode; }
	TCursorMode GetCursorMode (void) const	{ return m_CursorMode; }
	// Los cursores mueven solo el joystick (sin las teclas de cursor): con
	// cursors=joystick, o con «both» y un joystick que se lee como teclas
	boolean CursorsAreJoystickOnly (void) const;
	// AltGr dispara: con joystick, los cursores con él y un disparo elegido
	boolean IsRAltFire (void) const override
		{ return GetEffectiveRole (RoleKeyAltGr) == KeyRoleFire; }
	void SetKbdFire (TKbdFire Fire);	// (kbdfire=, la opción de antes)
	void SetKeyRole (TRoleKey Key, TKeyRole Role)	{ if (Key < RoleKeyCount) m_KeyRole[Key] = Role; }
	TKeyRole GetKeyRole (TRoleKey Key) const	{ return m_KeyRole[Key]; }
	// Lo que hace ahora: «disparo» sin joystick en el teclado, lo suyo
	TKeyRole GetEffectiveRole (TRoleKey Key) const;

	// La tecla de borrar del PC envía cursor izquierda en lugar de DELETE
	// (lo activa el kernel mientras el CP/M de LEC está en marcha)
	void SetBackspaceAsLeft (boolean bOn)	{ m_bBackspaceAsLeft = bOn; }

	// El teclado de la máquina (fase Z4c): el del Spectrum o el del ZX81 o el
	// ZX80, con la misma matriz pero sin SYMBOL SHIFT (en su sitio, el «.»):
	// los signos del PC van con SHIFT, donde los tiene cada uno (el " y el *
	// cambian de tecla del ZX80 al ZX81). Sin puertos de joystick: el
	// Kempston, el Fuller y el Timex van a las teclas de cursor (5-8 y 0),
	// como en picozx81
	enum TKeyLayout { KeyLayoutSpectrum, KeyLayoutZX81, KeyLayoutZX80 };
	void SetKeyLayout (TKeyLayout Layout)	{ m_KeyLayout = Layout; }
	TKeyLayout GetKeyLayout (void) const	{ return m_KeyLayout; }
	TJoystickMode GetJoystickMode (void) const	{ return m_JoystickMode; }

	// Jugador 2: su propio joystick (JoystickNone = no hay jugador 2). Los
	// cursores del teclado son siempre del jugador 1.
	void SetJoystickMode2 (TJoystickMode Mode);
	TJoystickMode GetJoystickMode2 (void) const	{ return m_JoystickMode2; }
	// ¿Pueden ir juntos los joysticks de los dos jugadores? No el mismo dos
	// veces, ni Cursor con Sinclair 1 (comparten las teclas 6, 7, 8 y 0).
	// Con el jugador 2 en "ninguno", siempre.
	static boolean CanCombine (TJoystickMode Mode1, TJoystickMode Mode2);

	// A qué jugador va cada mando: 0 (jugador 1, por defecto), 1 (jugador 2)
	// o PAD_MENU_ONLY (solo los menús: no mueve ningún joystick)
	void SetPadPlayer (unsigned nIndex, u8 nPlayer);
	u8 GetPadPlayer (unsigned nIndex) const	{ return nIndex < MAX_GAMEPADS ? m_PadPlayer[nIndex] : 0; }

	// Teclado real por GPIO: se combina con el USB en ReadPort()
	void SetGPIOMatrix (const u8 Matrix[8]);
	// Teclas que pulsa el propio emulador (la carga de un .P en el ZX81)
	void SetScriptMatrix (const u8 Matrix[8]);

	// Tecla HID equivalente a una tecla de la matriz (0 si no tiene: CS, SS)
	// Teclado real (GPIO, Recreated ZX) en los menús o en modo extendido:
	// la tecla HID de la matriz con CAPS SHIFT pulsado o en modo extendido.
	// CAPS SHIFT + 1-4 = Inicio, Fin, RePág, AvPág; 5-8 = flechas; 9 = Supr;
	// 0 = Retroceso; ESPACIO = ESC. En modo extendido, 1-0 = F1-F10 y
	// Q, W = F11, F12 (como ESPectrum). Lo demás no cambia.
	static u8 TranslateGPIOKey (u8 nHID, boolean bCS, boolean bExtended);
	static u8 MatrixKeyToHID (unsigned nRow, unsigned nBit);

	// Alt+V: pulsar varias teclas a la vez durante unos cuadros
	unsigned HoldKeys (const char *pKeys, unsigned nFrames);
	void TickHeld (void);			// una vez por cuadro emulado
	boolean IsHolding (void) const		{ return m_nHeldFrames != 0; }

	// ¿Hay algo pulsado de verdad? (teclas del PC, del GPIO o de los mandos,
	// y el joystick; no lo que se teclea solo): el modo kiosco, para volver a
	// empezar si nadie juega
	boolean IsAnyInput (void) const;

private:
	u8 GetJoystickState (unsigned nPlayer) const;	// 0 = jugador 1, 1 = jugador 2
	unsigned PlayerWithMode (TJoystickMode Mode) const;	// el jugador con ese joystick, o 2

private:
	volatile u8 m_Matrix[8];
	volatile u8 m_GPIOMatrix[8];
	volatile u8 m_ScriptMatrix[8];
	volatile u8 m_HeldMatrix[8];		// Alt+V: teclas mantenidas
	volatile unsigned m_nHeldFrames;
	volatile u8 m_nKeyJoy;			// joystick desde los cursores del teclado
	volatile u8 m_PadJoy[MAX_GAMEPADS];	// joystick desde los mandos
	volatile u8 m_PadPlayer[MAX_GAMEPADS];	// a qué jugador va cada mando
	volatile u8 m_PadKeys[MAX_GAMEPADS][8];	// teclas del Spectrum de cada mando

	volatile boolean m_bMousePresent;
	volatile u8 m_nMouseX, m_nMouseY;
	volatile u32 m_nMouseTravelX, m_nMouseTravelY;	// (dan la vuelta)
	volatile u8 m_nMouseWheel;
	unsigned m_nMouseSens;			// %
	int m_nMouseRestX, m_nMouseRestY;	// lo que sobró (en centésimas)		// contador de 4 bits (Kempston Mouse Turbo)
	volatile unsigned m_nMouseButtons;
	TKeyLayout m_KeyLayout;
	TJoystickMode m_JoystickMode;
	TJoystickMode m_JoystickMode2;		// jugador 2 (JoystickNone: no hay)
	TCursorMode m_CursorMode;
	TKeyRole m_KeyRole[RoleKeyCount];
	volatile boolean m_bBackspaceAsLeft;
	volatile boolean m_bCaptured;

};

#endif
