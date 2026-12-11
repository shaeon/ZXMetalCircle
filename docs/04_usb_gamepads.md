# Joysticks and USB gamepads

*ZXMetalCircle guide. Index of guides: [docs](README.md). What the emulator is: [README](../README.md).*

How to play with USB gamepads and with the keyboard: the two players, which gamepad belongs to whom, and what each button does. Everything is on **page 5 of the settings, "Joysticks and pads"** (Alt+F1 and PgDn), and **"Test gamepads"**, on its last row, shows what each gamepad does.

## Supported gamepads

- **With their known mapping**: PS3, PS4 DualShock, Xbox 360, Xbox One, Switch Pro and 8BitDo.
- **Generic HID gamepads**, including Mayflash adapters in DirectInput mode.
- **Up to 4 at a time**, plugged and unplugged while running.

## The players

Each player has their own **emulated joystick**:

| Row on page 5 | Option | What it is |
| --- | --- | --- |
| Player 1 joystick | `joystick=` | none, Kempston (default), Fuller, Sinclair 1, Sinclair 2, Cursor, QAOP or Timex (the TC2068's, through its AY). F4 changes it on the fly |
| Player 2 joystick | `joystick2=` | the same, or none (default: no player 2) |

The Spectrum can only read two joysticks at once if they do not overlap, so **the same one cannot be chosen for both, nor Cursor with Sinclair 1** (they share keys 6, 7, 8 and 0). Combinations that do not work are skipped when choosing. The most common ones:

| Player 1 | Player 2 |
| --- | --- |
| Kempston | Sinclair 1, Sinclair 2, Cursor, Fuller or QAOP |
| Timex | Timex too: player 1 goes to the TC2068's joystick 1 and player 2 to its joystick 2 (with only one player on Timex, it is joystick 1) |
| Sinclair 1 | Sinclair 2 (the classic for 128K two-player games) |

## Which gamepad belongs to each player

| Row on page 5 | Option | Values |
| --- | --- | --- |
| Player 1 gamepad | `pad1=` | automatic (the first one connected) or a specific gamepad |
| Player 2 gamepad | `pad2=` | automatic (the next one, if player 2 has a joystick) or a specific gamepad |
| Extra gamepads | `padextra=` | they join player 1 (default) or player 2, or are for the menus only |

- **There is a player 2 if they have a joystick or a specific gamepad is chosen for them.** Without a joystick, their gamepad works with a key profile: for example, for a two-player game played with keys (player 1 with Q, A, O, P and player 2 with 6, 7, 8, 9), give player 2's gamepad a profile with those keys. With "automatic" and no joystick there is no player 2, and the extra gamepads go with player 1, as always.
- **A specific gamepad** is stored by vendor and product (`045e:028e` is an Xbox 360 controller). The arrows go through the connected gamepads; if the chosen one is not there, its code is shown with "(not connected)".
- **The easiest way to choose a player's gamepad**: ENTER on "Player 1 gamepad" (or 2) opens the list of connected gamepads, and while it is open **just press a button on the gamepad you want**: that one is chosen, in the port it is in. It can also be chosen in the list with the cursors and ENTER (or its number), and ← → on the row steps through them, as always.
- **Each gamepad is remembered by its model and its USB port**: the list shows, for example, "XBOX, port 1-1.3", and `pad1=045e:028e@1-1.3` is saved. The port is the path from the Pi (the controller's port and, for each hub, the port on it), so it does not change on restart or when the gamepads are plugged in another order. **With two identical gamepads**, each player keeps theirs by the port it is in. If the chosen gamepad is in another port and is the only one of its model connected, it is used anyway; if there are two of that model and neither is in its port, there is no telling which one it is and the player has no gamepad until you choose it again. "Test gamepads" and the log ("Gamepad 1 attached (045e:028e at USB port 1-1.3 …)") show each gamepad's port. Older values (`045e:028e`, `045e:028e#2`) still work, by connection order.
- **An alias** (for example "XBOX") is set with **A** on the "Gamepad buttons" screen and is shown instead of "Gamepad 1 (045E:028E)" on page 5, in the list to choose a gamepad, on that screen and in Alt+D. It is stored per model, in `joysticks/VVVV-PPPP/alias.txt`, so identical gamepads share it (in the list to choose a gamepad, each with its port). Leaving it empty removes it.
- **On gamepads with player lights** (PS3, PS4...), the light shows which player it belongs to: 1 or 2, and off if it is for the menus only.
- **F4** changes player 1's joystick. A button with the `joystick` action (see the profiles) changes the joystick of the player its gamepad belongs to.
- **Without changing anything**, everything works as always: a single player, and all gamepads are theirs.

## The keyboard

- **The cursor keys** belong to player 1 (`cursors=`: keys, joystick or both).
- **The fire and EXTENDED MODE keys**, each with its own option on page 5 of the settings: **Tab** (`tabkey=`: EXTENDED MODE, default, or fire), **the Windows keys** (`winkeys=`: fire, default, EXTENDED MODE or nothing), **the right Ctrl** (`rctrlkey=`: SYMBOL SHIFT, default, fire or EXTENDED MODE) and **AltGr** (`altgrkey=`: fire, default, or Alt for the shortcuts). A key set to "fire" only fires when the keyboard drives a joystick (there is one and the cursor keys are not "keys"); otherwise it does its own thing: Tab EXTENDED MODE, the right Ctrl SYMBOL SHIFT, AltGr Alt and the Windows keys nothing. The left Ctrl is always SYMBOL SHIFT. With a joystick, the numeric keypad is the joystick (8 4 6 2, 5 down, the diagonals) and its 0 fires. **Alt+F4** switches the cursor keys between joystick and keys, and **Shift + cursor key** gives the Spectrum's cursor key. (Up to 1.14 it was a single option, `kbdfire=`: it is still read and, on saving, becomes the new ones.)

## What each button does: the profiles

**By default**, each gamepad does what it always did:

| Gamepad button | Kempston | Fuller | Sinclair 1 | Sinclair 2 | Cursor | QAOP |
| --- | --- | --- | --- | --- | --- | --- |
| D-pad and left stick | directions | directions | 6-9 | 1-5 | 5-8 | Q A O P |
| **A / Cross, Y / Triangle, L1, R1** | fire | fire | fire (0) | fire (5) | fire (0) | SPACE |
| **B / Circle, X / Square, L2, R2** | fire 2 | fire | X | Z | 9 | M |

- **Start** opens the settings (like Alt+F1) and **Select** (Back on Xbox controllers) the file browser.
- **In the menus**, the D-pad moves, fire acts as ENTER, fire 2 as ESC, and **L and R** (LB and RB on Xbox controllers) change page, like PgUp and PgDn.
- **On generic gamepads**, where it is not known which button is which: buttons 1, 4, 5 and 6 are fire; 2, 3, 7 and 8, fire 2; 9, Select (files), and 10, Start (settings). In the menus, 5 and 6 change page.

### Which button is which

On generic gamepads the buttons only have numbers, and you cannot tell which is which. To find out:

- **"Test gamepads"** (below), with all the buttons in view.
- **Alt+D** (diagnostics) shows one line per gamepad: its code, which player it belongs to (`J1`, `J2` or `menu`), **the buttons being pressed**, with the same name or number as in the profiles, and where the stick points. For example: `1 045E:028E J1: LB A stick ↑<`.
- **On the "Gamepad buttons" screen**, pressing a button highlights its row, and the bottom line says **"You pressed: Button 5"**.

**With a profile**, each button does whatever you want. Each gamepad model has its own profiles, **one per joystick type**, and can have **several named ones** for the same type (for example, one per game).

### The "Gamepad buttons" screen

It opens with **ENTER on the "Gamepad buttons" row of page 5** (the last but one). If several gamepads are connected, it first asks which one. It edits the profile for the joystick type of that gamepad's player.

- **The first row is the profile**: "default" or a named one. ← → go through the saved ones. **N** creates a new one (copying the one shown), **R** renames it and **DEL** deletes it. **A** sets the gamepad's alias.
- **The other rows, one button each.** Pressing a button on the gamepad highlights its row and the bottom line says which one it is ("You pressed: Button 5"). While the screen is open, that gamepad's buttons do nothing else.
  - **← →**: none, fire, fire 2, up, down, left, right, joystick, help, settings or files.
  - **ENTER**: a Spectrum key, CAPS SHIFT + key, SYMBOL SHIFT + key, or an emulator key (F1 to F12, Alt+F1 to Alt+F12, Enter, Esc, Tab, Pause, PgUp, PgDn, Home, End, Delete and the cursor keys).
  - **DEL**: the button does nothing.
- **G** saves the profile, makes it the active one and applies it straight away.
- **ESC** exits. If there are unsaved changes, it asks.

Spectrum keys stay pressed while the button is held; emulator keys are sent once when it is pressed. The stick (and the "hat" of generic gamepads) always moves the joystick.

### Testing the gamepads

**ENTER on the last row of page 5, "Test gamepads"**, opens a screen with six lines for each USB gamepad connected (also the ones plugged in while it is open):

- **Its name** (the alias or "Gamepad N (VVVV:PPPP)") and, below, whether it is **generic**, **which player it belongs to** and **with which joystick** (or "menus only").
- **A cross with the directions and both fire buttons**, lit as they reach the joystick: the stick, the d-pad (or the "hat" of generic ones) and the buttons, already through the gamepad's profile. If a button does not light the fire, its profile gives it something else.
- **Its buttons**, lit while pressed, with the same name or number as in the profiles: on known gamepads A, B, X, Y, LB, RB, LT, RT, Select, Start, L3, R3 and Guide (and Plus, Minus or Touchpad, when pressed); on generic ones 1 to 12 (and the rest, when pressed).

At the bottom, **what the Spectrum gets from each player**: the port value with a Kempston (`port 1F = 18` is up and fire), a Fuller (`port 7F`) or the Timex (AY register 14), or the keys with Sinclair, Cursor or QAOP (`keys 9 0`). That is what a game would read, so if something goes wrong, a photo of this screen tells where: in the gamepad (the button does not light), in the profile (the button lights but the cross does not) or in the chosen joystick.

While it is open, **the gamepads' buttons are only shown**: they neither play nor move the menu. You leave with **ESC** (USB or GPIO keyboard) or, with the gamepad alone, **holding any button for 3 seconds**.

### The profile files

They are saved on the SD card, in the `joysticks` folder, one folder per gamepad model (`vendor-product`):

```
joysticks/045e-028e/              Xbox 360 controller
    kempston.txt                  the default Kempston profile
    kempston-SHOOTER.txt          another Kempston profile
    sinclair2.txt
    activo.txt                    kempston = SHOOTER
```

- **`<type>.txt`** is the default profile for that joystick type (`none`, `kempston`, `fuller`, `sinclair1`, `sinclair2`, `cursor`, `qaop` or `timex`). If it does not exist, the gamepad does what the table above says.
- **`<type>-<name>.txt`** is a named profile, and **`activo.txt`** says which one is used for each type.

They are text files that can be written by hand or copied to another card. One line per button; whatever is not mentioned stays as by default. The file format uses Spanish words, and also accepts English ones:

```
nombre = SHOOTER
A = fire
B = fire 2
X = key H
Y = key SS+P
LB = pc F5
RB = pc Alt+F1
L3 = pc Enter
R3 = key CS+SPACE
Select = files
Start = settings
```

| Buttons | Names |
| --- | --- |
| Known gamepads | A, B, X, Y, LB, RB, LT, RT, Select, Start, L3, R3, Guia (or Guide, Home), Arriba/Up, Abajo/Down, Izquierda/Left, Derecha/Right, Plus, Minus, Touchpad (also Cross, Circle, Square, Triangle, L1, R1, L2, R2...) |
| Generic gamepads | 1 to 32 |

| Action | What it does |
| --- | --- |
| `none` (`ninguno`) | nothing |
| `fire`, `fire 2` (`disparo`, `disparo 2`) | the joystick's fire buttons |
| `up`, `down`, `left`, `right` | the joystick's directions |
| `joystick` | change joystick (like F4) |
| `help` (`ayuda`) | the help (F1); `menu` also works |
| `settings` (`configuracion`) | the settings (Alt+F1; what Start does) |
| `files` (`ficheros`) | the file browser (what Select does) |
| `key <K>` (`tecla <K>`) | a Spectrum key: A-Z, 0-9, ENTER, SPACE (ESPACIO), CS or SS; with `CS+` or `SS+` in front, together with CAPS SHIFT or SYMBOL SHIFT (`key CS+SPACE` is BREAK) |
| `pc <K>` | an emulator key: F1-F12, Enter, Esc, Tab, Backspace, Space, Pause, PgUp, PgDn, Home, End, Delete, the cursor keys, letters and digits; with `Alt+`, `Ctrl+` or `Shift+` in front |

When the emulator saves a profile, it writes it in Spanish (`disparo`, `tecla`...). If a profile has lines that cannot be understood, the rest are applied and a warning appears: "Profile with errors".

## If a gamepad misbehaves

- **First, "Test gamepads"** (above): it shows whether the buttons arrive, what the profile makes of them and what the Spectrum sees. A photo of that screen is the most useful thing when asking for help.
- **If it is not on the list**, USB has not seen it: try another port or cable, and no hub. A gamepad that Circle does not know shows up as generic and works anyway (with a profile to set its buttons as you like).
- **Power**: several gamepads together draw a lot when plugged in; with a weak power supply the Pi reboots or USB drops out. Use a good one (2.5 A on the Pi 3, the official one on the 4 and 5).
- **Known problem on the Pi 1, Zero, 2 and 3**: the USB of these boards can lose data when the CPU is very busy, and on a Pi 3 with a hub, keyboard and mouse USB stopped responding after a few hours until unplugged ([Circle #756](https://github.com/rsta2/circle/issues/756)). Since version 1.14 the emulator runs USB on the FIQ (`USE_USB_FIQ`), which avoids it: in the test it ran for 24 hours in a row without a single error. If it still stops responding, unplugging the gamepad and plugging it back in brings it back; if it happens to you, tell us the board, the gamepad and how long it had been on. The Pi 4, 400, 5 and 500 have a different USB and do not have this problem.
