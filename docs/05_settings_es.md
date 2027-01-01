# Configuración

*Guía de ZXMetalCircle. Índice de guías: [docs](README.md). Qué es el emulador: [README](../README_es.md).*

## Opciones de `cmdline.txt`

En la SD, el fichero `cmdline.hlp` (`cmdline-en.hlp` en inglés) explica todas las opciones con sus valores posibles. Casi todas se pueden cambiar también desde la configuración del emulador (F1, C).

Todas las opciones van en una sola línea:

| Opción | Valores | Por defecto |
| --- | --- | --- |
| `model=` | `16k`, `48k`, `128k`, `plus2`, `plus2a`, `plus3`, `plus3e`, `tk90x`, `tk95`, `zx80`, `zx80-8k` (Sinclair ZX80, con su ROM de 4K o con la de 8K), `zx81` (Sinclair ZX81), `zx81plus` (la ZX81+ de Paul Farrow, en el 128K), `ace` (Jupiter Ace; su ROM no viene: guía 12), `sam` (SAM Coupé: guía 12) | `128k` |
| `autorun=` | Un fichero de la SD que se carga al encender (la ruta desde la raíz; con espacios, entre comillas); ver «Cargar algo al encender y modo kiosco» | (nada) |
| `kiosk=` | `1`: modo kiosco (sin menús; ver abajo), `0` | `0` |
| `kioskidle=` | Con el kiosco, minutos sin tocar nada para volver a cargar el autorun: `0` (no), `2`, `5`, `10`, `30` | `0` |
| `tkula=` | ULA del TK90X y el TK95: `50` (Microdigital a 50 Hz: Uruguay), `60` (Microdigital a 60 Hz: Brasil) o `ferranti` (los primeros de exportación; los tiempos del 48K) | `50` |
| `tkrom=` | ROM del TK90X: `v3` (la de Rodolfo Guerra, la más compatible), `v1` (original, la más difundida) o `v2` (original; el TK95 siempre la lleva). Se aplica al momento: con un TK, se reinicia con la ROM nueva | `v3` |
| `tkturbo=` | `1` (con el TK90X y la ROM v3: los bloques estándar de las cintas suenan con los tiempos turbo de la v3, unos 4000 baudios, y cargan unas 2,6 veces más deprisa en carga rápida o real; la v1 y la v2 no los leen), `0` (los tiempos de siempre) | `0` |
| `tklang=` | Idioma de la ROM del TK90X y del TK95: `auto` (el del menú), `es`, `en`, `pt`, `ca`, `cs`, `de`, `eo`, `eu`, `gl`, `it`, `nl`, `no`, `pl`, `ro`, `ru`, `sv`, `vl`. Las originales solo tienen español y portugués (los demás idiomas usan el español): la v1 elige con el diodo de los TK90X brasileños (el bit 7 del puerto 254 a 0 da el portugués) y la v2 y el TK95 con su ROM española o brasileña. La v3 tiene los 17. Se aplica al momento | `auto` |
| `updboot=` | `1`: buscar una versión nueva la primera vez que hay red. Se cambia también en la página 10 de la configuración | `0` |
| `updkeep=` | Paquetes que se dejan en `update/`: `2` (el instalado y el anterior) o `all` | `2` |
| `updconfig=` | Al actualizar, los ficheros de configuración: `keep` (se conservan; el nuevo queda como `.nuevo`) o `new` (se pone el nuevo; el tuyo queda como `.bak`) | `keep` |
| `tape=` | `flash` (instantánea), `fast` (rápida), `normal` (real). Con la instantánea, si la cinta lleva bloques de un cargador propio (turbo, tonos, pulsos...), toda la cinta se carga por pulsos, como con la rápida | `flash` |
| `tapeaccel=` | `1` (acelerar cargadores conocidos), `0` | `1` |
| `diskaccel=` | `1` (+3, +3e, TR-DOS y SAM Coupé: emulación acelerada mientras se usa la disquetera; las protecciones no cambian; en el menú, «Acelerar disquetes», en sus opciones), `0` | `0` |
| `plus2aver=`, `plus3ver=` | versión de la ROM del +2A y del +3: `41` (4.1 inglés), `40` (4.0 inglés), `es` (española); se usa `roms/plus3-41.rom`, `plus3-40.rom` o `plus3-es.rom` | `41` en el +2A, `40` en el +3 |
| `joystick=` | `none`, `kempston`, `fuller`, `sinclair1`, `sinclair2`, `cursor`, `qaop`, `timex` | `kempston` |
| `sounddev=` | `sndhdmi`, `sndpwm`, `sndusb` (Pi 4/400), `none` | `sndhdmi` |
| `speaker=` | `auto`, `beeper`, `tv`, `off` (modelo del altavoz del beeper) | `auto` |
| `beeperfilter=` | `1` (quita el pitido de 1 bit), `0` | `1` |
| `recreated=` | `0` (nunca), `auto` (por cable USB se reconoce al conectarlo; si no, detección automática), `1` (todos los teclados USB son Recreated) | `auto` |
| `logifn=` | `1`: en el teclado Logitech K400 Plus (con su receptor Unifying), F1-F12 sin pulsar Fn (las funciones multimedia pasan a ir con Fn), como la opción de Logitech Options; el teclado lo olvida al dormirse; el emulador le pide al receptor sus avisos de conexión y se lo vuelve a mandar cuando el teclado despierta y enlaza (y con la primera tecla tras 3 segundos sin ninguna), y lo repite si el teclado contesta con un error. El número de aparato sale de ese aviso (hasta entonces, el primero emparejado). En el menú, «Teclas F K400 Plus» | `0` |
| `logsd=` | Registro en la SD (página 7, al momento): `1` añade el registro (lo mismo que sale por el puerto serie con `logdev=ttyS1`) a `SD:/registro.txt` una vez por segundo, hasta 4 MB por arranque; `2` además apunta cada informe de los teclados USB (modificadores y teclas) y todo lo que llega del receptor Logitech. Para mandar el registro sin adaptador serie | `0` |
| `cursors=` | `both` («automático»: con un joystick, solo joystick, y Mayúsculas + cursor es la tecla de cursor del Spectrum; en el ZX81 y el ZX80 con Kempston, Fuller o Timex, las dos cosas; en el SAM Coupé, teclas), `keys` (solo teclas), `joystick` (solo joystick). Alt+F4 los cambia | `both` |
| `tabkey=` | TAB: `ext` (modo extendido) o `fire` (disparo, con joystick en el teclado) | `ext` |
| `winkeys=` | Teclas Windows: `fire`, `ext` o `none` (nada) | `fire` |
| `rctrlkey=` | Ctrl derecho: `ss` (SYMBOL SHIFT), `fire` o `ext` | `ss` |
| `altgrkey=` | AltGr: `fire` o `alt` (el Alt de los atajos) | `fire` |
| `joystick2=` | Joystick del jugador 2: los mismos valores que `joystick=`; no puede ser el del jugador 1, ni Cursor con Sinclair 1 | `none` |
| `pad1=` | Mando del jugador 1: `auto` (por orden de conexión) o un mando concreto, por su modelo y su puerto USB (`fabricante:modelo@puerto`, por ejemplo `045e:028e@1-1.3`; ver la guía 04) | `auto` |
| `pad2=` | Mando del jugador 2, igual | `auto` |
| `padextra=` | Los demás mandos: `p1` o `p2` (se suman a ese jugador) o `menu` (solo sirven en los menús) | `p1` |
| `f5=` | `nmi` (F5 = NMI, Alt+F5 = ficheros), `files` (F5 = ficheros, Alt+F5 = NMI) | `nmi` |
| `aystereo=` | `abc`, `acb`, `bac`, `mono` | `abc` |
| `tapesound=` | `1` (se oye la carga), `0` (silencio) | `1` |
| `volume=` | de `0` a `100`, de 10 en 10 (también Alt+ + / Alt+ -; Alt+0 silencia) | `100` |
| `border=` | `none`, `standard`, `full`, `huge` | `full` |
| `scanlines=` | `1` (activadas), `0` | `0` |
| `intscale=` | `1` (píxeles iguales: aumento entero, con marco; también con scanlines), `0` (llenar la pantalla) | `0` (el `cmdline.txt` de fábrica lleva `1`) |
| `pureblack=` | `1` (negro puro también en la paleta del 16K/48K), `0` | `0` |
| `indicators=` | `1` (la D, la H, M1-M8 y el punto de grabación arriba de la imagen), `0` (sin ellos; el icono del modo extendido del teclado sigue saliendo) | `1` |
| `multicore=` | `1` (ampliación de la imagen en el núcleo 1, Pi 2/3/4), `0` | `1` |
| `issue=` | `3` (Issue 3), `2` (Issue 2, solo afecta al 16K/48K) | `3` |
| `covox=` | `0` o `1`: el Covox de los Pentagon y el Scorpion, un DAC de 8 bits en el puerto FB (en el Scorpion, el DD) que suena con el AY. En la configuración, «Covox» en las opciones del modelo | `0` |
| `pentturbo=` | `0` o `1`: el interruptor del turbo de la placa del Pentagon 1024; con `1`, el bit 4 del puerto EFF7 a 0 pone la CPU a 7 MHz (el cuadro, la pantalla y el sonido siguen a 3,5 MHz). En la configuración, «Turbo 7 MHz» en las opciones del modelo | `0` |
| `scorpturbo=` | `0` o `1`: el Turbo+ del Scorpion ZS-256: leer el puerto 7FFD pone la CPU a 7 MHz y leer el 1FFD la vuelve a 3,5 MHz. En la configuración, «Turbo+ (7 MHz)» en las opciones del modelo | `0` |
| `scorpprof=` | `0` o `1`: el Scorpion con la ProfROM 4.01 (`roms/profrom.rom`, otra con `romprof=`). En la configuración, «ProfROM» en las opciones del modelo | `0` |
| `smuc=` | `0` o `1`: la SMUC del Scorpion: el disco duro montado por IDE, su reloj y su EEPROM, en los puertos de TR-DOS. En la configuración, «SMUC (disco duro)» en las opciones del modelo | `0` |
| `pentff=` | `0` (Pentagon: el puerto FF da FF, como el de fábrica), `1` (con la modificación «puerto #FF»: da el atributo que se pinta; para el Arkanoid original y otros juegos que lo leen) | `0` |
| `gluk=` | `1` (los Pentagon 512 y 1024 arrancan con la ROM de servicio Gluk, `roms/gluk.rom`), `0` (con el menú del Pentagon). Otra ROM Gluk: `romgluk=` | `1` |
| `ay48=` | `1` (interfaz AY en los 16K, 48K, 48ES, TK90X y TK95, en los puertos del 128K: 0xFFFD y 0xBFFD, como el Melodik; la música de 128K de los juegos de 48K que la tienen), `0` | `0` |
| `tkmem=` | `1` (TKMEM-128 en el TK90X y el TK95: 128 KB por el puerto 7FFD, ver [12_models_and_roms_es.md](12_models_and_roms_es.md)), `0` | `0` |
| `tkshadow=` | `1` (con la TKMEM-128, el bit 3 del 7FFD pone en pantalla el banco 7 como en el 128K: **no lo hace la placa real**, para juegos como La abadía del crimen), `0` (como la real) | `0` |
| `turbosound=` | los modelos que llevan TurboSound, separados por comas (`pentagon,128k`; los nombres de `model=`), `1` (todos los que pueden) o `0` (ninguno). TurboSound: un segundo AY en los puertos del 128K, que se elige escribiendo FE en 0xFFFD, y el primero otra vez con FF; música de seis canales. En los modelos con AY en esos puertos y en los 48K con la interfaz AY; en la configuración, «TurboSound (2 AY)» en las opciones de cada modelo | `0` |
| `beta128=` | los modelos que llevan el **Beta 128** (TR-DOS, discos .TRD y .SCL), con los mismos nombres que `turbosound=`, `1` (todos los que pueden: 16K, 48K, 48ES, TK90X, TK95, 128K, 128ES y +2) o `0`. Como en ESPectrum; el Pentagon lo lleva siempre. En la configuración, «Beta 128 (TR-DOS)» en las opciones de cada modelo | `0` |
| `tsfm=` | los modelos cuyo TurboSound es el **TurboSound FM** (dos YM2203: cada uno añade tres canales FM a su AY), con los mismos nombres que `turbosound=`, `1` o `0`. Solo cuenta en los modelos que llevan TurboSound; en la configuración, «TurboSound FM» en las opciones de cada modelo. Gasta CPU: en una Pi Zero o una Pi 1 puede no dar abasto | `0` |
| `speed=` | `1`, `2`, `4`, `10` | `1` |
| `ulaplus=` | `1` (ULAplus disponible), `0` (desactivado) | `1` |
| `snow=` | `1` (efecto nieve del 16K, 48K, 128K y +2, como la máquina real), `0` (sin nieve) | `1` |
| `ulatiming=` | `auto` (128K, tempranos; +2 gris, tardíos), `early` (tempranos), `late` (tardíos): cuándo llega la interrupción en el 128K y el +2 | `auto` |
| `lang=` | `es` (español), `en` (inglés), `pt` (portugués de Portugal), `pt-br` (portugués de Brasil), `ru` (ruso) o cualquier otro idioma de `locales/` | `es` |
| `net=` | `auto` (WiFi si hay alguna red guardada en `wpa_supplicant.conf`, si no cable), `wifi`, `eth`, `0` | `auto` |
| `tz=` | diferencia horaria en minutos (60 = España peninsular, 0 = Canarias, -360 = Dallas o Chicago, -300 = Nueva York); en el menú, todas las zonas que se usan, de UTC-12 a UTC+14, también las de media hora y de 45 minutos | `60` |
| `dst=` | `1` (automático, el horario de verano europeo: del último domingo de marzo al último de octubre), `us` (automático, el de EE. UU. y Canadá: del segundo domingo de marzo al primero de noviembre, a las 2:00 de allí), `on` (siempre, una hora más) o `0` (nunca) | `1` |
| `ip=`, `mask=`, `gw=`, `dns=` | IP fija (si no se pone `ip=`, se usa DHCP) | — |
| `ntp=` | servidor de hora: un nombre o una IP (p. ej. el de tu router o tu red) | `pool.ntp.org` |
| `tcpwin=` | La ventana de recepción de TCP en segmentos de 1460 bytes: `10` (la de Circle), `20`, `30` o `44` (64 KB, la más grande). Con la mayor, las subidas por la web van algo más deprisa (ver «Medir la velocidad» en la guía 10); al reiniciar | `44` |
| `lec=` | `1` (memoria LEC conectada; en los 128K se usa desde 48 BASIC), `0` | `0` |
| `if1=` | `auto` (se conecta al insertar un microdrive), `1` (siempre), `0` (nunca) | `auto` |
| `rs232=`, `zxnet=` | `1`, `0` (RS232 y ZX Net del Interface 1) | `1` |
| `divmmc=` | `0`, `esxdos` (divMMC), `divide` (divIDE: el mismo disco por IDE, ROM `roms/esxide.bin`) | `0` |
| `esxdir=` | carpeta desde la que se importa a la tarjeta de esxDOS, `0` para ninguna | `esxdos_i` |
| `spectranet=` | `1`, `0` | `0` |
| `gs=` | `0`, `128`, `512`, `1024`, `2048`: el General Sound con esa memoria en KB, en cualquier modelo (solo en la versión de 64 bits). Su ROM, `roms/gs.rom`; otra con `romgs=`. En la configuración, «General Sound» en «Periféricos» | `0` |
| `midi=` | `usb`, `gpio14` o `gpio8` (Pi 4 y 5): la salida MIDI del 128K, +2, +2A, +3, +3e y SAM Coupé (ver [11_picture_and_sound_es.md](11_picture_and_sound_es.md)); «Salida MIDI» en «Periféricos»; al reiniciar la Pi | `0` |
| `soundrive=` | los modelos que llevan el **Soundrive 1.05**, con los mismos nombres que `turbosound=`, `1` (todos los que pueden: los Pentagon y el Scorpion) o `0`. En la configuración, «Soundrive» en las opciones de cada modelo | `0` |
| `sdmode=` | `1` (puertos 0F, 1F, 4F y 5F) o `2` (F1, F3, F9 y FB): el interruptor del Soundrive. En las opciones del modelo, «Puertos del Soundrive» | `1` |
| `specdrum=` | los modelos que llevan el **SpecDrum** de Cheetah (un DAC de 8 bits en el puerto DF), con los mismos nombres que `turbosound=`, `1` (todos los que pueden: los de Sinclair y el TC2048) o `0`. En la configuración, «SpecDrum» en las opciones de cada modelo | `0` |
| `savefmt=` | `tap`, `tzx` (formato de las grabaciones con SAVE) | `tap` |
| `snapformat=` | `z80`, `sna`, `szx` (formato de F8) | `z80` |
| `savetrap=` | `1` (SAVE graba en `saves/` de la SD), `0` (desactivado; en el ZX80/ZX81 y el Jupiter Ace, el SAVE lo hace la ROM (en el ZX80/ZX81, con sus rayas) y no se guarda: ver la guía 12) | `1` |
| `zx81save=` | ZX80/ZX81 y Jupiter Ace, con `savetrap=1`: `flash` (el SAVE, a la SD al momento), `real` (el de la ROM, con sus rayas y su sonido y lo que tardaba, escuchado y guardado igual en `saves/`). `zx81savesd=1` de la 1.15 (con `savetrap=0`) lo sigue guardando | `flash` |
| `multiface=` | `1` (activo si está su ROM en la SD), `0` (desactivado) | `1` |
| `gpioaudio=` | `1` (con `sounddev=sndpwm`, el audio sale también por GPIO12, en mono), `0` | `1` |
| `gpiokbd=` | `48`, `plus3` (tipo de teclado por GPIO), `0` (ninguno) | `48` (`0` en las Pi 1 A y B, de 26 pines) |
| `zx81rom=`, `zx81ram=`, `zx81hz=`, `zx81fps=`, `zx81wrx=`, `zx81lowram=`, `zx81m1not=`, `zx81chr=`, `zx81sound=`, `zx81tv=`, `zx81vhold=`, `zx81tapemsg=`, `zx81printer=`, `zx81chroma=` | Opciones del ZX81 y del ZX80 (ver la guía 12): edición de la ROM (`3`, `2`, `1`), memoria (`16`, `1`, `2`, `3`, `4`, `32`, `48`), puente de 50/60 Hz (`50`, `60`), ritmo (`smooth`, `exact`), WRX (`auto`, `1`, `0`), RAM en 8K-16K (`0`, `1`), M1NOT (`0`, `1`) tarjeta de gráficos (`none`, `chr128`, `qsudg`), tarjeta de sonido (`none`, `zonx`, `qs`) sonido del televisor (`0`, `1`) retención vertical (`auto`, `fixed`), avisos de la carga real (`0`, `1`) impresora ZX Printer (`0`, `1`) y Chroma (`0`, `1`) | `3`, `16`, `50`, `smooth`, `auto`, `0`, `0`, `none`, `none`, `0`, `auto`, `0` (`1` en el de fábrica), `0`, `0` |
| `aceram=` | Memoria del Jupiter Ace (guía 12): `0` (3K, la de serie), `16` (19K), `32` (35K) o `48` (51K) | `0` |
| `samram=` | Memoria del SAM Coupé (guía 12): `512` o `256` (KB) | `512` |
| `samext=` | RAM externa del SAM Coupé (guía 12): `0` (no) o de `1` a `4` (MB) | `0` |
| `samhdd=` | SAM Coupé (guía 12): la imagen del Atom Lite, su disco duro, desde la raíz de la SD (`hdd/sam.hdf`), o `none` | `none` |
| `samsid=` | SAM Coupé (guía 12): el chip SID, `6581`, `8580` o `0` (ninguno) | `6581` |
| `samblue=` | SAM Coupé (guía 12): el Blue Alpha Sampler, `1` o `0` | `1` |
| `samdos=` | SAM Coupé (guía 12): los discos que no llevan DOS arrancan con MasterDOS (`1`) o dan «No DOS», como en la máquina de verdad (`0`) | `1` |
| `acesound=` | Lo que se oye en el Jupiter Ace: `speaker` (su altavoz, como el de verdad), `mic` (la salida de la cinta: lo que grabaría un casete) o `both` (los dos) | `speaker` |
| `zx81kbd=` | `zx81` (teclado del ZX81 original), `128` (el de la ROM de Paul Farrow, parecido al del 128) | `zx81` |
| `mousesens=` | Sensibilidad del ratón USB (Kempston Mouse, o el del SAM Coupé), de `10` a `200` en pasos de 10 (%): `100` es el movimiento tal cual; menos, más lento | `100` |
| `logdev=` | `ttyS1` (mensajes por el puerto serie) | |

Si falla el dispositivo de sonido elegido, el emulador prueba automáticamente el otro.

## Idiomas

El emulador está en **español** (el idioma principal, que va dentro del programa), **inglés**, **portugués** (de Brasil y de Portugal) y **ruso**. Se elige con `lang=en` en `cmdline.txt` o en «Idioma del emulador», en la página 1 de la configuración (F1, C), donde el cambio se ve al momento y se guarda con G. Es el idioma de los menús del emulador; el de la ROM del TK90X y del TK95 va aparte, en sus opciones del modelo (`tklang=`). También cambia la página web.

- Las traducciones están en la carpeta `locales/` de la SD (se ve en la web para poder bajarlas y subirlas): un fichero por idioma, `en.json`, con el texto en español como clave y su traducción como valor. Si falta una traducción (o está vacía, `""`), se ve el español.
- `es.json` es solo de referencia: la lista completa de textos, para quien quiera traducir a otro idioma. Para añadir uno, copia `en.json` a, por ejemplo, `fr.json`, cambia `"_idioma"` por `"Français"` y traduce los valores: el emulador lo encuentra solo y aparece en la configuración.
- Los menús tienen las letras de Europa: acentos, diéresis, ñ, ç, ¡¿, «», €, æ, ø, ß, las más usadas de Europa central (č, š, ž, ł, ő…) y el **cirílico** del ruso (А-Я, а-я, Ё, ё): las que son iguales que una latina salen de la ROM y las demás están dibujadas al estilo de la ROM.
- **Ruso**: es una primera traducción hecha con ayuda de una IA; si hablas ruso y ves algo raro, cambia `ru.json` y mándanoslo. Con el menú en ruso, el TK90X con la ROM v3 y `tklang=auto` arranca con su ROM rusa, y el país de la WiFi, si no se ha elegido, es Rusia. Los nombres de fichero con letras rusas (o de cualquier idioma) se ven bien en el navegador de ficheros y en la web; al copiarlos a esxDOS se pasan a letras latinas (Ёлка → Elka).
- La documentación está en español e inglés: `README_es.md` / `README.md`, `cmdline.hlp` / `cmdline-en.hlp` y los `LEEME.txt` / `README.txt`. El registro (`logdev=`) sigue en español.

**Mantener las traducciones al día** (para quien programa): todo texto que se vea en pantalla se escribe en español dentro de `T ("…")`, o de `N_ ("…")` en las tablas (y se traduce con `T ()` al usarlo). `build.sh` ejecuta `tools/i18n/actualizar.py`, que:
- rehace `locales/es.json`;
- añade a los demás idiomas los textos nuevos, sin traducir;
- guarda como `"_huerfano|texto"` los que ya no se usan (por si el español solo ha cambiado un poco);
- avisa de lo que falta y de las traducciones cuyos `%u`, `%s`… no coinciden con el español. Solo avisa: la compilación sigue.

## Configuración desde el emulador

Desde la ayuda (F1), la tecla **C** abre la configuración: diez páginas con las opciones de `cmdline.txt` que se pueden cambiar sin tocar el fichero. Las opciones que no se usan con lo elegido salen en gris, y el cursor se las salta: no se pueden cambiar hasta que vuelvan a tener sentido (por ejemplo, al elegir otro modelo): por ejemplo, el teclado Issue 2/3 fuera del 16K y el 48K, el idioma y el disco duro del +3e en los demás modelos, el formato de SAVE sin SAVE a la SD, o la máscara, la puerta de enlace y el DNS con la IP automática.

| Página | Opciones |
| --- | --- |
| 1 Máquina | idioma, **marca**, modelo, **opciones del modelo** (ver abajo), velocidad, ULAplus |
| 2 Imagen y sonido | borde, scanlines, píxeles iguales, escalado de la GPU* y modo HDMI* (en `config.txt`, ver [11_picture_and_sound_es.md](11_picture_and_sound_es.md)), frecuencia de la pantalla (50/60 Hz al vuelo), frecuencia exacta, sonido AY, volumen, altavoz, quitar pitido 1 bit, salida de sonido*, sonido por GPIO12* |
| 3 Cintas y grabación | modo de carga, oír la carga, SAVE a la SD, formato de SAVE, modo del SAVE (ZX80/ZX81 y Ace), formato de F8, indicadores de unidad |
| 4 Teclado | F5 / Alt+F5, Recreated ZX, teclado por GPIO*, teclado del ZX81, sensibilidad del ratón (en gris si no hay ratón o, salvo en el SAM Coupé, el Kempston es del joystick) |
| 5 Joysticks y mandos | joystick de los jugadores 1 y 2, mando de cada jugador, mandos de más, cursores del PC, disparo con el teclado, botones del mando, probar mandos (ver [04_usb_gamepads_es.md](04_usb_gamepads_es.md)) |
| 6 Periféricos | Spectranet, interfaz esxDOS (divMMC o divIDE), importar a esxDOS*, memoria LEC, Interface 1, Multiface, RS232*, ZX Net*, casete real*, invertir casete*, GPIO del casete* |
| 7 Red y hora | red*, red WiFi y país WiFi (se guardan en `wpa_supplicant.conf` y se usan al reiniciar, ver [10_network_es.md](10_network_es.md)), zona horaria*, horario de verano*, IP fija*, máscara*, puerta de enlace*, DNS*, servidor de hora*, comprobar HTTPS*, registro WiFi* |
| 8 ROMs de periféricos | ROM del Interface 1*, de TR-DOS* (Beta 128), Gluk* (Pentagon 512 y 1024), de esxDOS* y flash de la Spectranet* (las de la carpeta `roms` con el tamaño correcto), cambios desde la Pi (F2 en el navegador de ficheros) |
| 9 Servidor web | página web* (sí, solo lectura o no) y su contraseña*, ficheros del sistema (protegidos o no), configuración por web (sí o no), editar textos por web (sí, solo ver o no), registro por web (no o sí) y depurador por web (no o sí) |
| 10 Actualización | buscar e instalar, paquete guardado, buscar al arrancar, paquetes guardados, configuración al actualizar; reiniciar y apagar la Pi, imagen segura y configuración de fábrica |

- **La máquina de ahora y «Modelo al arrancar»** (página 1): «Modelo al arrancar» es el de `cmdline.txt` (`model=`); si lo cambias, también cambia la máquina de ahora. Al cargar un snapshot, un disco duro o un cartucho de otro modelo cambia la máquina de ahora, pero no esa opción (para no guardarla sin querer): entonces, debajo del título sale «Ahora: 48K (de manic.z80)» y abajo dos líneas que lo explican. F7 sí cambia las dos.
- **Marca y modelo** (página 1): «Marca» es la del modelo elegido (Sinclair, Amstrad, Microdigital, Investrónica, Timex, Pentagon, ZX80/ZX81). Con izquierda y derecha, en «Marca» se pasa a la siguiente marca con su primer modelo, y en «Modelo» se pasa de un modelo a otro de la misma marca. ENTER en «Marca» abre el mismo selector que F7, con las marcas y sus modelos; ENTER en «Modelo» va directamente a los modelos de su marca, y ahí el 0 lleva a las marcas (ESC vuelve a la configuración).
- **Opciones del modelo** (página 1): ENTER abre una pantalla con las opciones que solo tiene el modelo elegido en «Modelo» (el título dice cuál), y ESC vuelve a la página 1. En la línea sale «ENTER: 48K», o «sin opciones» en gris en el ZX81. RePág y AvPág no llegan a esta pantalla, que no es una página más; G y R funcionan igual. La primera línea es la **ROM** del modelo (las de la carpeta `roms` con el tamaño correcto). Las opciones de `cmdline.txt` no cambian de nombre:
  - **16K y 48K**: ROM (la misma para los dos), teclado Issue 2/3, interfaz AY, TurboSound y TurboSound FM (con la interfaz AY), Beta 128, efecto nieve y negro puro;
  - **Spectrum+ español (48ES)**: ROM, interfaz AY, TurboSound y TurboSound FM (con la interfaz AY), Beta 128 y efecto nieve;
  - **128K, 128K español y +2**: ROM, TurboSound (y TurboSound FM), Beta 128 y efecto nieve;
  - **+2A**: ROM, versión de la ROM (4.1 inglés, 4.0 inglés o española) y TurboSound (y TurboSound FM);
  - **+3**: ROM, versión de la ROM, TurboSound (y TurboSound FM) y acelerar disquetes;
  - **Pentagon 128, 512 y 1024**: ROM, TurboSound (y TurboSound FM), arranque (la Gluk; solo el 512 y el 1024), puerto FF, Covox, turbo 7 MHz (solo el 1024) y acelerar disquetes (el Beta 128);
  - **+3e**: ROM, TurboSound (y TurboSound FM), idioma del +3e, disco duro al inicio y acelerar disquetes;
  - **TK90X y TK95**: ULA del TK, ROM del TK90X, idioma de su ROM, interfaz AY, TurboSound y TurboSound FM (con la interfaz AY) y Beta 128;
  - **Inves**: ROM y error de brillo.
- Si el modelo elegido no arrancó porque le faltaba la ROM, al elegirle una que sí está en sus opciones (o una versión que sí está) se pasa a él.
- Cursores arriba y abajo para elegir; **izquierda y derecha** (o ENTER) para cambiar el valor; **RePág y AvPág** (o Tab) para cambiar de página.
- También con los cursores: desde la primera opción, **arriba** sube al título; ahí **izquierda y derecha** cambian de página (la barra se queda en el título), **ENTER** abre la lista de las páginas para ir directamente a una y **abajo** vuelve a las opciones.
- **En las opciones de más de dos valores** (idioma, modelo, borde, carga de cintas, joysticks, zona horaria...), **ENTER abre la lista entera**, con el valor puesto marcado: se elige con los cursores (o con la tecla que sale delante: 1-9, 0 para la décima y de la A a la Z para las siguientes, en las listas de hasta 36) y ENTER, y se vuelve a la configuración; ESC vuelve sin cambiarlo. Las flechas siguen pasando de uno en uno. En las de dos valores (sí/no), ENTER cambia al otro.
- **Las direcciones IP se escriben**: ENTER en "IP fija", "Máscara de red", "Puerta de enlace" o "Servidor DNS" y se teclean los números y los puntos (también con el teclado numérico); Retroceso borra, SUPR la deja vacía (automática, con DHCP), ENTER acepta si es una IP válida y ESC la deja como estaba. «Servidor de hora» se escribe igual, también con letras y el guion (SYMBOL SHIFT + J en el teclado GPIO): un nombre o una IP; SUPR la deja en «automático» (`pool.ntp.org`).
- En las listas de ROMs y de discos duros solo salen los ficheros sin espacios en el nombre (`cmdline.txt` separa las opciones con espacios).
- Los cambios se aplican **al momento**, salvo los marcados con `*`, que necesitan reiniciar la Pi.
- **Las ROMs** (16K/48K, 128K, 128K español, +2, +2A, +3, +3e, Inves, Interface 1 y esxDOS), la versión de la ROM del +2A y del +3 y el idioma del +3e también se aplican al momento: se carga la nueva y, si el Spectrum está usando esa (el modelo en marcha, o el Interface 1 o la divMMC conectados), se reinicia el Spectrum con ella; si no, se usará al cambiar a ese modelo o al conectar el periférico. Igual el disco duro al inicio (se monta ya), la zona horaria, el horario de verano, «Comprobar HTTPS» e «Invertir casete». La flash de la Spectranet sigue necesitando reiniciar la Pi: solo se usa la primera vez, y después la Spectranet usa su copia guardada (`spectranet.flash`).
- **G** guarda los valores en `cmdline.txt`. Conserva el resto de opciones del fichero (`hdd=`, `ip=`, `logdev=`…) y su orden, cambia las que ya estaban y añade las que no tienen su valor por defecto. Antes deja una copia en `cmdline.bak`.
- **R** reinicia la Raspberry Pi. Pide confirmación ("No" es la opción marcada) y, si hay cambios sin guardar, ofrece guardarlos antes. Antes de reiniciar se guarda todo lo pendiente: discos del +3, cartuchos de microdrive, la flash de la Spectranet, lo grabado por esxDOS y la salida del RS232.
- La configuración muestra lo que hay en `cmdline.txt` (se vuelve a leer al abrirla si no hay cambios pendientes, por si se ha cambiado desde la web), más lo que se cambie con las teclas: F4, F6, F7, F9, F10, Alt+B, Alt+S y los periféricos (Alt+T/X/L). Así G también sirve para guardar esos cambios. Lo que cambia solo, como el modelo al cargar un snapshot de 128K, no pasa a la configuración, para no guardarlo sin querer. Si hay algo sin guardar, se avisa en la pantalla.

## Cargar algo al encender y modo kiosco

- **Cargar al arrancar** (`autorun=`, página 1): un fichero de la SD (la ruta desde la raíz: `autorun=juegos/manic.z80`; si tiene espacios, entre comillas: `autorun="juegos/Manic Miner.tap"`) que se carga solo al encender, a los 2 segundos, como si se eligiera en el navegador. Se elige en el navegador: **F2** sobre el fichero, «Cargar al arrancar»; se guarda ya en `cmdline.txt` (con las comillas si hacen falta) si no había otros cambios. **Para quitarlo**: F2 sobre ese mismo fichero, «No cargarlo al arrancar», o F2 sobre cualquier otro, «No cargar nada al arrancar»; en la configuración, ENTER o SUPR en «Cargar al arrancar»; en la web, dejarlo vacío.
  - Un **snapshot** o un **programa** (`.z80`, `.sna`, `.szx`, `.p`, `.ace`, `.z81`, `.256`…): se carga tal cual, con su modelo.
  - Una **cinta del Spectrum** (`.tap`, `.tzx`, `.pzx`, `.csw`, `.wav`): se pone, se hace un reset y se teclea sola la carga: `LOAD ""` en los de 48K (también los Timex, TK e Inves); ENTER en el menú de los 128K, +2, +2A, +3 y +3e (el cargador es el primero); en el 128K español, que no tiene menú, una tecla y `load ""` en su editor. En los Pentagon y el Scorpion solo se pone (su menú es otro). Va con «Carga de cintas» como esté (instantánea, rápida o real).
  - Una **cinta del Jupiter Ace**: «load nombre», el de su primera cabecera (si es de bytes, solo se pone).
  - Si el fichero no está, se avisa y se arranca como siempre. **Manteniendo la K** al encender (cuando se va a cargar, a los 2 segundos), no se carga.
- **Modo kiosco** (`kiosk=1`, página 1, al reiniciar): para dejar el emulador en una exposición o un mueble. Sin menús ni teclas del emulador: solo quedan **reset** (F12, Alt+R o el pulsador; vuelve a cargar lo de «Cargar al arrancar», o un reset si no hay nada), **pausa** y el **volumen**. La web queda en solo lectura, sin la configuración ni el depurador, y no salen avisos en la pantalla.
  - **Salir**: mantener la **K 2 segundos** en los primeros segundos tras encender lo quita hasta reiniciar (y, si aún no se ha cargado, tampoco carga nada); o quitar `kiosk=1` de `cmdline.txt` en el PC. Mayúsculas + R al encender (la configuración de fábrica) también lo quita.
  - **Sin jugar, recargar** (`kioskidle=`, 2, 5, 10 o 30 minutos; solo con el kiosco: sin él sale en gris): si nadie toca el teclado, los mandos ni el joystick en ese tiempo, vuelve a cargar lo de «Cargar al arrancar», para que quede listo para el siguiente.

## Ocultar ficheros: excluir.txt

`excluir.txt`, en la raíz de la SD, dice qué ficheros y carpetas **no se muestran** en el selector (F1) ni en la web. Viene preparado para ocultar lo que necesita la Raspberry para arrancar: `bootcode.bin`, `start*.elf`, `fixup*.dat`, los `kernel*.img` (que si no aparecerían en el selector como imágenes de disco duro), `armstub*.bin`, los `*.dtb`, y las carpetas `firmware` y `certs`.

Formato, una entrada por línea (lo que va tras `#` se ignora):
- Si termina en **`/` o `\`**, es una **carpeta**; si no, un fichero.
- Si **empieza** por `/` o `\`, es una ruta desde la raíz de la SD (puede tener varias carpetas: `/juegos/viejos/`); si no, vale para ese nombre en cualquier carpeta.
- Se admiten los comodines `*` y `?`, y no distingue mayúsculas.

El fichero se vuelve a leer cada vez que se abre el selector, así que los cambios (también los hechos desde la web) se aplican sin reiniciar.

## Opciones mal escritas en cmdline.txt

Un valor mal escrito en `cmdline.txt` (por ejemplo `sounddev=sndpwn`) no da error: el emulador usa el valor por defecto. Al arrancar, ZXMetalCircle comprueba el fichero y avisa en pantalla durante unos 10 segundos ("sounddev=sndpwn no valido"; con "(+N)" si hay más problemas). También avisa de las opciones que no existen y de si `cmdline.txt` tiene más de una línea (la Raspberry solo lee la primera). Todos los problemas se escriben en el registro (`logdev=ttyS1`).
