# ZXMetalCircle

[*Read in English*](README.md)

Este README en español es la referencia. Historial de cambios: [`CHANGELOG.md`](CHANGELOG.md). **Guías de uso** (compilar, programar y grabar en cinta, pines GPIO, mandos USB…): carpeta [`docs`](docs/README.md).

(El proyecto se llamó al principio ZXCircle: los ficheros y el código conservan ese nombre.)

Emulador bare-metal de ZX Spectrum (del 16K al +3e) para Raspberry Pi, escrito en C++ sobre la librería [Circle](https://github.com/rsta2/circle) de Rene Stange.

No necesita Linux: la Pi arranca directamente en el emulador desde la tarjeta SD.

Autor: **Shaeon (Carlos Palmero)**, © 2026.

## Agradecimientos

- A **José Luis Sánchez**, por **JSpeccy** y **ZXBaremulator**, que inspiraron este proyecto, y por **z80cpp**, la CPU Z80 que usa.
- A **Rene Stange**, por la librería **Circle**, sobre la que está hecho todo el emulador.
- Al grupo de **RetroWiki** (https://www.retrowiki.es), por su ayuda y por mantener viva la comunidad.
- A **Jordi** (https://jbinary.itch.io), por sus consejos sobre el Spectrum.
- A **Víctor Iborra (EremusOne)**, por **ESPectrum** (https://github.com/EremusOne/ESPectrum), el emulador de Spectrum para ESP32.
- A **Rodolfo Guerra**, por las ROM v3 del TK90X en 17 idiomas, que incluimos con su permiso, y por su ayuda con los TK90X y TK95 (https://sites.google.com/view/rodolfoguerra).
- A **Paul Farrow** (http://www.fruitcake.plus.com), por su emulador de ZX81 para el Spectrum 128 (ZX81+), que incluimos con su permiso.

La licencia y los créditos también se ven en el propio emulador: F1 y luego **A**.

## Créditos y procedencia del código

- **Red ZX Net del Interface 1**: traducción de la de SpectRusty (© 2020-2022 Rafal Michalski, LGPL 3 o posterior). **RS232**: basado en el de Fuse (Gergely Szász, GPL 2 o posterior).

- **Modelo del altavoz del beeper**: de Fuse (Fredrick Meunier: `ula_filter.c`, `speaker_filter.c`, `tv_filter.c`, GPL 2 o posterior).
- **Aceleración de cargadores**: adaptada de Fuse (Philip Kendall y otros: `loader.c`, `loader_detector.c`, GPL 2 o posterior).
- **Carga instantánea y cintas**: la trampa de LD-BYTES y los registros que deja siguen a Fuse (`tape_traps.c`); la polaridad de los bloques TZX, a libspectrum, y el formato TZX, a su especificación (<https://worldofspectrum.net/TZXformat.html>); el formato PZX, a la especificación de pzxtools (Patrik Rak).
- **Discos con protección**: la zona débil del Speedlock del +3 sigue a SAMdisk (Simon Owen, MIT, `IsSpectrumSpeedlockTrack`); los errores de CRC en la cabecera y el tramo débil de los sectores con varias copias, a Fuse (`disk.c`).

- **Spectranet** © Dylan Smith (https://spectrum.alioth.net), firmware con licencia MIT; la emulación de la tarjeta se basa en la de Fuse (Philip Kendall y otros, GPL v2 o posterior).

- **esxDOS 0.9.0** © 2005-2026 Papaya Dezign (https://esxdos.org): ROM y ficheros del sistema, sin modificar, para uso no comercial.

- **Mbed TLS** 3.6 (Apache-2.0), **jsmn** (MIT, Serge Zaitsev), **ZXInfo API** (api.zxinfo.dk) y **Spectrum Computing** (ZXDB). Lista de certificados raíz de **Mozilla** (MPL-2.0).

- **ROMs del Multiface** © Romantic Robot UK Ltd (`roms/mf1.rom`, `mf128.rom`, `mfplus3.rom`).
- **ZX81 y ZX80**: la ULA (la imagen que hace la CPU, la NMI con sus estados de espera y el televisor que busca las sincronías) es la de picozx81 (Ian Jordan, https://github.com/ikjordan/picozx81, GPL 2 o posterior), que viene de sz81/z81 (Russell Marks y otros) y de EightyOne (Michael D. Wynne y otros); pasada a z80cpp. Las ROMs del ZX81 (1.ª, 2.ª y 3.ª edición) y la del ZX80 (© Sinclair Research, escritas por Nine Tiles) se incluyen como en esos emuladores.
- **ZX81+** © Paul Farrow (http://www.fruitcake.plus.com): emulador de ZX81 para el Spectrum 128 como cartucho del Interface 2, versión 3.13 (`roms/zx81.rom`), sin modificar, incluido con su permiso; la forma de cargar los .P sigue a ESPectrum.

- **ROMs del +3e** de Garry Lancaster (https://worldofspectrum.org/zxplus3e/), versión 1.43 para ZXMMC; distribución gratuita con permiso de Amstrad.
- **zxp3** de Kyp (https://github.com/Kyp069/zxp3) y **MiST** (`sd_card.v`): referencia para la ZXMMC y la tarjeta SD.

- **MAME** (https://github.com/mamedev/mame): controlador uPD765 y PLL de disquete (BSD-3-Clause, Olivier Galibert); la lectura de .DSK y la generación de pistas MFM siguen su código. Texto de la licencia en `third_party/mame/LICENSE`.
- **WD1793** (el controlador del Beta 128 del Pentagon, `src/wd1793.cpp`): el de ESPectrum, © 2017 Juan Carlos González Amestoy, adaptado a ESPectrum por Víctor Iborra (MIT); aquí, con los discos en memoria. La paginación de TR-DOS sigue a Fuse.

- **ymfm** (https://github.com/aaronsgiles/ymfm): la parte FM del YM2203 para el TurboSound FM (BSD-3-Clause, Aaron Giles), en `third_party/ymfm` con el texto de su licencia.
- **reSID** (de Dag Lem, GPL 2 o posterior; la copia de https://github.com/simonowen/resid): el SID del SAM Coupé, en `third_party/resid`, sin modificar.
- **Cambio de modo HDMI en la Pi 5**: `src/kms` de BMC64 (Randy Rossi, https://github.com/randyrossi/bmc64), escrito por aminch para BMA800XL (GPL 3); también para cambiar de página. Pequeños añadidos marcados en los ficheros (el formato de píxel del firmware, `Hvs::Replace`).
- **CPU Z80**: [z80cpp](https://github.com/jsanchezv/z80cpp) de José Luis Sánchez (GPL 3), en `third_party/z80cpp`, de su rama develop (diciembre de 2026: la descodificación nueva de los prefijos y las trampas por dirección), con la ejecución en una plantilla para ahorrarse las llamadas virtuales, idea de José Hernández (https://github.com/doraemoncito/z80cpp).
- **ULA, contención, bus flotante, paginación y AY-3-8912**: portados a C++ desde [JSpeccy](https://github.com/jsanchezv/JSpeccy), de José Luis Sánchez.
- **ROMs**: las de JSpeccy (Spectrum e Interface 1); las del Spectrum+ español, el 128K español, el +2A/+3 español, el Inves Spectrum+ y el Pentagon 128 y el TR-DOS 5.04T, las de ZEsarUX (César Hernández; la del Pentagon, también en MAME y ESPectrum, y la de TR-DOS tienen un copyright poco claro); la ROM de servicio Gluk 6.61 de los Pentagon 512 y 1024 (Mr Gluk), la de Unreal Speccy Portable y MiSTer (en la misma situación); la 2.95 del Scorpion ZS-256, la de ZEsarUX, y la ProfROM 4.01 del Scorpion (MOA), la de Unreal Speccy (en la misma situación); la ROM 1.05a del General Sound (Stinger, 1997, con los arreglos de 2007), la de ZEsarUX (en la misma situación). Amstrad permite distribuir las ROMs del Spectrum para su uso en emuladores.
- **Jupiter Ace**: el byte del bus en el modo 2 de interrupción (las dos RAM de vídeo, con OR) y la lectura a medias de la RAM de caracteres siguen lo que averiguó Pedro Gimeno (Retrocomputing Stack Exchange, pregunta 20350); `tools/jtap2sptap.py` es suyo (CC0, dominio público), limpio.
- **SAM Coupé**: los tiempos y el comportamiento del ASIC siguen a [SimCoupe](https://github.com/simonowen/simcoupe), de Simon Owen, Dave Laundon y Allan Skillman (GPL 2 o posterior). Su chip de sonido, el SAA1099, se comporta según [SAASound](https://github.com/stripwax/SAASound), de Dave Hooper y Simon Owen. Su ROM 3.0, del Dr. Andy Wright, que deja distribuirla, es la del repositorio [samrom](https://github.com/simonowen/samrom) (GPL 2, con su código fuente). También es suyo MasterDOS 2.3, y [permite distribuirlo](https://www.worldofsam.org/copyrights/andy-wright). La ROM del Atom Lite (AL BOOT 2.2) y el B-DOS son de Edwin Blink, que [deja distribuir](https://www.worldofsam.org/copyrights/edwin-blink) su software.
- **Circle**: Rene Stange (GPL 3). El arreglo de Circle para el DHCP con un checksum UDP mal puesto viene de **MetalNext**, de David Crespo (GPL 3).

## Asistencia de IA y recursos

Partes de este emulador se han desarrollado con la ayuda de Claude (Anthropic), usado para código, pruebas, depuración y documentación. El acceso a Claude lo ha proporcionado Advanced Computer Trading, S.L. (actsl.com), que también autoriza la publicación de este trabajo bajo la licencia indicada abajo. Todas las decisiones de diseño, la integración, las pruebas en hardware real y la revisión final las ha hecho el autor, Shaeon (Carlos Palmero).

## Licencia

Copyright (C) 2026 Shaeon (Carlos Palmero).

Este programa es software libre: puede redistribuirse y/o modificarse bajo los términos de la **Licencia Pública General de GNU** publicada por la Free Software Foundation, ya sea la **versión 3** de la Licencia o (a su elección) cualquier versión posterior. Ver [LICENSE](LICENSE).

Hace falta la versión 3 porque la librería Circle y z80cpp tienen licencia GPL v3. El código de terceros conserva sus avisos de copyright y sus licencias, todas compatibles con la GPL v3: Fuse (GPL v2 o posterior), SpectRusty (LGPL v3 o posterior), uPD765 y PLL de disquete de MAME (BSD-3-Clause), ymfm (BSD-3-Clause), reSID (GPL v2 o posterior), Mbed TLS (Apache-2.0), jsmn (MIT), firmware de la Spectranet (MIT).

Las ROMs y los ficheros de sistema que acompañan al emulador no están cubiertos por la GPL y son de sus respectivos dueños: las ROMs de Sinclair y Amstrad se distribuyen con permiso de Amstrad para su uso en emuladores; las del +3e, con permiso de Garry Lancaster; el emulador de ZX81 de Paul Farrow, con su permiso, mientras el emulador no se venda; esxDOS (Papaya Dezign), para uso no comercial; el CP/M del LEC de Jiří Lamač, gratuito sin ánimo de lucro y citando al autor. El firmware de la Raspberry Pi y el de la WiFi los descarga `build.sh` y conservan sus licencias (`LICENCE.broadcom` y los ficheros de `firmware/`).

## Aviso legal

Este proyecto se ofrece **"tal cual", sin garantía de ningún tipo**, expresa o implícita, incluidas, entre otras, las garantías de comerciabilidad y de idoneidad para un fin determinado. En ningún caso los autores o colaboradores serán responsables de ninguna reclamación, daño u otra responsabilidad derivada del uso de este software, del hardware en que funciona o de cualquier equipo conectado (incluido lo que se conecte a los pines GPIO). Úsalo bajo tu propia responsabilidad.

ZX Spectrum y Sinclair son marcas de sus respectivos propietarios; Raspberry Pi es una marca de Raspberry Pi Ltd. Este proyecto no está afiliado a ellos ni cuenta con su respaldo.

## Estado (versión 1.17)

Hecho:

- Modelos 16K, 48K, Spectrum+ español, 128K, 128K español, +2 (gris), +2A, +3 y +3e con las temporizaciones de JSpeccy.
- Inves Spectrum+ de Investrónica: sin contención, con los tiempos de su imagen (medidos con analizador lógico por imd.guru), RAM debajo de la ROM, el OUT al puerto 254 con AND de la memoria y las demás rarezas de su chip TAHC10 (ver la guía 12).
- Spec256 (en F7, «Otros»): juegos de 48K y de 128K a 256 colores sin choque de atributos, con el `.256` de Alberto Conde, el paquete clásico de Spec256 y EmuZWin (`.GFX` + `.SNA` + `.CFG` + `.B00`…) o el `.ezx` de EmuZWin, con sus fondos y su mezcla de colores; F8 los graba en un `.256` (ver la guía 12; los juegos no vienen con el emulador).
- Jupiter Ace (en F7, «Otros»): su propia máquina, con Forth, de 3K a 51K, sus cintas `.tap` y `.tzx` (al instante o de verdad), SAVE a la SD y sus snapshots `.ace`. Su ROM no viene con el emulador: está en <https://jupiter-ace.co.uk/roms.html> («ACE ROM 8K») y se copia con el nombre `roms/jupiterace.rom` (ver la guía 12).
- SAM Coupé (en F7, «Otros»): su propia máquina, con 256K o 512K (y hasta 4 MB de externa), los cuatro modos de pantalla (también el de 512 x 192), sus 128 colores y su BASIC. Con sus disquetes (`.mgt`, `.sad` y `.dsk`), también para grabar y formatear, los programas `.sbt`, su disco duro (Atom Lite), su sonido (SAA1099) en estéreo, el SID y el Blue Alpha Sampler, el ratón, los dos joysticks, la salida MIDI, sus cintas (también SAVE a la SD) y sus snapshots `.ssn` (ver la guía 12).
- Timex TC2048, TC2068, Timex Sinclair 2068 y Unipolbrit Komputer 2086: los modos de vídeo del SCLD (segunda pantalla, color de 8×1 y alta resolución de 512 puntos), el AY y los joysticks Timex del 2068, cartuchos .DCK (DOCK, EXROM y HOME), snapshots con su modo de vídeo, carga en silencio como los de verdad y el teclado propio del 2068 (ver la guía 12).
- Pentagon 128, 512 y 1024, el clon ruso más extendido: sus tiempos (71680 T, 48,83 cuadros por segundo), sin contención, el puerto FF de fábrica o con la modificación «puerto #FF», 512 KB en el 512 y 1 MB con el puerto EFF7, 16 colores, el reloj CMOS y el turbo a 7 MHz en el 1024, Covox, su ROM con el menú del Pentagon y su **Beta 128 con TR-DOS** (también en los 48K y 128K, como en ESPectrum): discos .TRD y .SCL que arrancan al abrirlos y grabación en el disco (ver la guía 12).
- Scorpion ZS-256, el otro gran clon ruso (en F7, con los Pentagon en «Rusos»): 256 KB con el puerto 1FFD, su ROM de 64 KB con el monitor de servicio y su Beta 128 dentro con su propia TR-DOS, el botón MAGIC (F5) con el monitor de servicio, Covox en el DD, sin contención; y, si se quiere, el Turbo+ (7 MHz), la ProfROM 4.01 y la interfaz de disco duro SMUC.
- Microdigital TK90X y TK95, los clones brasileños del 48K, con las ROM v3 de Rodolfo Guerra en 17 idiomas; y, si se quiere, la ampliación de memoria TKMEM-128 (8 bancos de 16 KB por el puerto 7FFD, sin la ROM del 128) y una interfaz AY en los puertos del 128K (también en el 16K, el 48K y el Spectrum+ español), para que suene la música de 128K de los juegos de 48K que la llevan (ver la guía 12).
- Contención de memoria y de E/S, bus flotante y lectura de 0x7FFD en el 128K (inglés y español).
- Borde completo y pantalla redibujados según el t-state, de modo que funcionan los efectos multicolor y del borde.
- ULAplus: modo de 64 colores, incluidos los cambios de paleta en mitad del cuadro.
- **Efecto nieve** en el 16K, 48K, 128K (inglés y español) y +2 gris, como en la máquina real (tabla de fases de Weiv): con el registro I en memoria lenta, el refresco del Z80 estorba la lectura de la pantalla de la ULA. `snow=0` lo quita.
- Tamaño de borde seleccionable (sin borde, estándar, completo, enorme) y scanlines.
- Beeper y AY-3-8912 a 48 kHz, por HDMI o por el jack de 3,5 mm (PWM). El AY tiene reparto estéreo seleccionable (ABC, ACB, BAC o mono), y el TurboSound (dos AY, seis canales), el TurboSound FM (dos YM2203, doce canales) y, en la versión de 64 bits, el General Sound (su propio Z80 a 12 MHz, módulos MOD, hasta 2 MB) son opcionales. El beeper pasa por un modelo del altavoz tomado de Fuse.
- Tarjetas de sonido digital, cada una en los modelos que la tuvieron: Covox (Pentagon y Scorpion), Soundrive 1.05 (cuatro DAC de 8 bits en estéreo, Pentagon y Scorpion) y el SpecDrum de Cheetah (modelos de Sinclair y TC2048).
- MIDI Out del 128K, 128K español, +2, +2A, +3 y +3e (`PLAY "Y..."` y los programas que lo usan) y del SAM Coupé, a un aparato USB MIDI o al puerto serie del GPIO a 31250 baudios (ver las guías 03 y 11).
- Sonido de la carga: la señal de la cinta se oye por el altavoz, como en el Spectrum real.
- Teclado Issue 2 o Issue 3 y velocidad de emulación x1, x2, x4 o x10.
- Cintas TAP, TZX, PZX y CSW con tres modos de carga:
  - **instantánea**: trampa en LD-BYTES de la ROM, como Fuse: en 0x0562 (sirve igual si se entra por 0x0556 o directamente a media rutina, como el cargador de Cabal de Ocean). Deja los registros como la ROM (los mismos que `tape_traps.c` de Fuse) y vuelve por SA/LD-RET, que restaura el borde y activa las interrupciones;
  - **rápida**: carga real por pulsos a máxima velocidad, viéndose las franjas;
  - **real**: carga por pulsos a velocidad normal.
- **Modelo**: si un TZX dice en su bloque de información de hardware (0x33) que no funciona en el modelo actual, al ponerlo se pregunta si se cambia a uno en el que sí funcione (por ejemplo, del 128K al 48K).
- **Bloques "turbo" con los tiempos de la ROM**: se cargan también al instante, como en JSpeccy.
- **Navegador de bloques (F3)**: lista lo que hay en la cinta, como el de Fuse: las cabeceras de la ROM ("Programa:", "Bytes:" con su nombre, dirección y longitud) y sus datos, los bloques turbo, tonos, pulsos y pausas, y en otro color lo que ayuda a orientarse en una multicarga: los textos y grupos del TZX ("Level 2") y los "PARAR LA CINTA". El ">" marca dónde está la cinta. ENTER la deja parada al principio del bloque elegido: la carga instantánea lee desde ahí, y en rápida o real arranca sola cuando el programa la lee. Inicio y Fin van al primero y al último.
- **TZX como en Fuse (libspectrum)**: el primer pulso de un bloque que va tras una pausa, o al empezar la cinta, es nivel bajo (importa a los cargadores que miden cada bit como nivel bajo más alto, como el de Basil the Great Mouse Detective); una pausa de 0 no cambia el nivel; los bloques de parada (0x20 con pausa 0, y 0x2A en el 16K y el 48K) paran la cinta, pero el cargador puede volver a arrancarla, porque las multicargas los usan entre niveles; al llegar al final, no.
- **Aceleración de cargadores** (`tapeaccel=1`, por defecto), adaptada de Fuse (`loader.c` y `loader_detector.c`, de Philip Kendall, GPL 2 o posterior): en la carga rápida y en los bloques que la instantánea no puede coger, si el bucle que espera cada flanco de la cinta es uno conocido (el de la ROM y sus copias en RAM, Microprose, Alkatraz, Digital Integration, los de búsqueda), en los datos se adelanta el flanco y se dejan los registros como si el bucle lo hubiera encontrado. El tono guía y los sincronismos se emulan normalmente. Vale también para muchos turbos. Con Cabal (Ocean, 128K) en carga rápida, los cuadros emulados bajan de 31.031 a 12.455; con una cinta de prueba con un bloque estándar y uno turbo, de 4.710 a 2.213, sin ningún byte mal (`test/host/accel`).
- Arranque y parada automáticos de la cinta.
- TZX:
  - bloques de señal: 0x10 (estándar), 0x11 (turbo), 0x12 (tono), 0x13 (pulsos), 0x14 (datos puros), 0x15 (grabación directa), 0x18 (CSW, sin comprimir o Z-RLE) y 0x19 (datos generalizados);
  - bloques de control: 0x20 (pausa/parada), 0x23 (salto), 0x24/0x25 (bucles), 0x26/0x27 (llamada a secuencias y vuelta), 0x28 (selección), 0x2A (parar si 48K), 0x2B (nivel) y los informativos;
  - con un bloque **0x28** (cintas con varias partes o versiones), la cinta se para y sale una lista para elegir qué cargar: cursores y ENTER, o el número de la opción; ESC sigue con el bloque siguiente;
  - los bloques no estándar se cargan siempre por pulsos, aunque esté elegida la carga instantánea;
  - un bloque sin pausa seguido de una parada, o al final de la cinta, termina con su flanco final y 1 ms, para que el cargador pueda leer el último bit (*Shadow of the Beast*, *Astro Marine Corps*);
  - los bloques obsoletos 0x34 (información de emulación) y 0x40 (instantánea), de las revisiones del formato hasta la 1.13, se reconocen y se saltan;
  - especificación del formato (revisión 1.20): <https://worldofspectrum.net/TZXformat.html>.
- Ficheros .CSW sueltos (versiones 1 y 2, RLE y Z-RLE).
- Ficheros .PZX (Perfect ZX Tape): pulsos (PULS), datos con su nivel inicial (DATA), pausas (PAUS), textos (BRWS) y paradas (STOP). Guardan la polaridad real de la señal, que el TZX no guarda: hay cargadores que la necesitan (Forbidden Planet). Los bloques de datos con los tiempos de la ROM se cargan también al instante.
- **Polaridad**: en el navegador de bloques (F3), la tecla **P** invierte la señal de la cinta. Sirve para los TZX que la tienen al revés (con el de Forbidden Planet, el cargador desajusta medio bit y no termina nunca). Vuelve a la normal al poner otra cinta.
- **Editar los bloques de una cinta**: en el navegador de bloques (F3), F2 copia, mueve, borra y renombra bloques (una cabecera va con sus datos), también a otra cinta (TAP y TZX se convierten solo si no se pierde nada). Los cambios quedan en memoria hasta guardar; al guardar en el mismo fichero, el original queda como `.bak`. No en TZX con saltos o bucles, CSW ni PZX.
- Cartuchos del Interface 2 (.ROM).
- **Sinclair ZX81 y ZX80** (ROM de 4K y de 8K), emulados de verdad (no sobre un Spectrum), con la ULA de picozx81 (F7, marca ZX80/ZX81; ver la guía 12):
  - las tres ediciones de la ROM del ZX81, de 1K a 48K de RAM, 50 o 60 Hz;
  - programas .P, .81, .P81, .O y .80 desde el navegador, la web o un ZIP, con carga instantánea o real, y SAVE a la SD;
  - snapshots .Z81 (el formato de EightyOne) con F8;
  - alta resolución (WRX, LowRAM, CHR$128, UDG de Quicksilva) y color con el Chroma 81 / Chroma 80 de Paul Farrow;
  - sonido: tarjetas ZON X-81 y Quicksilva, o el sonido de la tele por el VSYNC;
  - impresora ZX Printer: F11 arranca el papel y lo graba como PNG y como texto;
  - los signos del teclado USB se escriben como en el ZX81 y el ZX80, y la pantalla se queda gris en modo FAST, como en un televisor.
- ZX81+, el emulador de ZX81 de Paul Farrow (en el 128K): F7, o cargando un programa .P desde el navegador o la web.
- Interface 1 con hasta 8 microdrives (cartuchos .MDR y .MDV, lectura y escritura), RS232 y red ZX Net.
- Ampliación de memoria LEC de 528 KB (48K, y en los 128K desde 48 BASIC), con la que funciona el CP/M 2.2 de LEC sobre microdrives (incluido en `cpm/`).
- Grabación con SAVE: los bloques que graba la ROM van a ficheros .TAP en la carpeta `saves` de la SD.
- Snapshots: carga de .Z80 (versiones 1, 2 y 3), .SNA (48K y 128K), .SZX y .SP; grabación en .Z80 v3, .SNA o .SZX con F8.
- Grabación de la señal de cinta (salida MIC) con Alt+W, para programas con rutinas de grabación propias.
- Spectrum +3 con disquetera: discos .DSK (normales y extendidos, con protecciones: sectores débiles, Speedlock, pistas largas, errores de CRC) y discos de 720K (la unidad pasa sola a ser de 3,5"), con el controlador uPD765 de MAME.
- Spectrum +3e (ROMs de Garry Lancaster) con disco duro en una tarjeta ZXMMC: imágenes .VHD, .IMG, .RAW y .HDF.
- divMMC con esxDOS 0.9.0: su tarjeta es una imagen (`hdd/esxdos.img`) y lo que se deja en la carpeta `esxdos_i` se copia a ella; puertos divMMC en el +3e; en el TC2068 con su ROM, la versión de esxDOS para el TC2068. O una divIDE (`divmmc=divide`) con el mismo disco como maestro IDE.
- Tarjeta de red Spectranet, con el firmware oficial.
- ROMs propias para cualquier máquina (carpeta `roms` de la SD). Se incluye OpenSE BASIC 3.2.1, una ROM libre, como ROM alternativa del 16K y el 48K, y ZX48k_HSP de ruijtunes, la del 48K con rutinas más rápidas y exactas (CC BY-NC 4.0: sin venderla; ver `roms/LEEME.txt`).
- Red por WiFi o cable: servidor web para gestionar la SD desde el navegador, con la configuración del emulador y un editor de textos (`cmdline.txt`, `.pok`…) (se puede apagar, dejar en solo lectura o proteger con contraseña), hora por NTP y búsqueda y descarga de programas de ZXDB por HTTPS, desde la web o desde el navegador de ficheros del propio emulador (F3).
- Configuración desde el emulador (F1, C), con guardado en `cmdline.txt` y reinicio de la Pi. F7 elige el modelo por marcas (Sinclair, Amstrad, Investrónica, Timex, Microdigital...) y cada modelo tiene sus opciones (entre ellas, su ROM).
- Red WiFi elegida desde la propia Pi (configuración, página 7), con la lista de las redes de alrededor por intensidad de la señal y el paso de la conexión en pantalla.
- Pantalla Sistema (F1, S): modelo de Pi y RAM, CPU y temperatura (con los avisos de bajo voltaje y CPU frenada), pantalla, sonido, versión y tarjeta. La hora lleva ahora los segundos en todas partes.
- Menús y página web en español, inglés, portugués y ruso (se pueden añadir más idiomas sin recompilar).
- En las Pi de 4 núcleos, la máquina emulada va en un núcleo, la ampliación de la imagen en otro, y la red, la tarjeta, el USB y el sonido en otro.
- El filtro de escalado de la GPU se elige en la configuración: nítido, suave o muy suave (`scaling_kernel` en `config.txt`).
- Navegador de ficheros de la SD con directorios y salto por letra; al volver a abrirlo, el cursor sigue en el último fichero elegido. Con F2: renombrar, borrar, crear carpetas, copiar y mover (con barra de progreso), con las mismas protecciones que la web (`filechanges=0` lo quita).
- **Pokes y trucos**: Alt+C lista los pokes del juego desde un .POK (en `pokes/`, o descargado de ZXDB si hay red) y Alt+O mete un POKE a mano.
- **Arrancar desde un pincho USB sin tarjeta microSD**: el primer disco USB hace de `SD:`. También vale un lector de tarjetas, con la tarjeta en cualquier ranura (se usa la primera que tiene tarjeta), y mientras se busca se avisa en la pantalla.
- Teclado USB con conexión en caliente. En el Logitech K400 Plus, F1-F12 pueden ir sin la tecla Fn (configuración, página 4).
- Entrada de cinta desde un casete real, por un GPIO (con un comparador) o por una tarjeta de sonido USB (Pi 4/400), con grabación a .TZX (Alt+G).
- Teclado real de Spectrum y dos joysticks Atari por GPIO, con el montaje de pastbytes para ZXBaremulator: teclados de 48K, Spectrum+, 128 y +2 gris (8 × 5) o del +2A/+2B/+3 (13 × 11), elegido con `gpiokbd=` (ver más abajo).
- Joysticks Kempston, Fuller, Sinclair 1/2, Cursor/AGF/Protek y QAOPSpaceM, manejados con mandos USB o con los cursores del teclado. El Kempston se decodifica solo por A5, como el interfaz original, así que funciona también con los juegos que no leen el puerto 0x1F (Las Tres Luces de Glaurung, Silent Shadow).
- Mandos USB con conexión en caliente (hasta 4):
  - con mapeo conocido: PS3, PS4 DualShock, Xbox 360, Xbox One, Switch Pro y 8BitDo;
  - mandos HID genéricos, incluidos los adaptadores Mayflash en modo DirectInput;
  - pantalla «Probar mandos» (configuración, página 5), para ver cada botón tal como le llega al Spectrum.
- Ratón Kempston (con rueda, como el Kempston Mouse Turbo) usando un ratón USB.
- Teclado Recreated ZX Spectrum por USB en la capa de juego (Layer A): por cable se reconoce al conectarlo (VID:PID) y, si no, con detección automática.
- Multiface One (48K), Multiface 128 (128K) y Multiface 3 (+2A). Se activa con F5 o con el botón de NMI por GPIO.
- **Aviso**: F5 hace la NMI, que atienden el Multiface, la divMMC (el navegador de esxDOS) o la Spectranet. Si no hay ninguno conectado (por ejemplo, con el Multiface desactivado), F5 abre el navegador de ficheros del emulador: en la máquina real, una NMI sin nada que la atienda resetea el 48K (su ROM salta a 0) y no hace nada en el 128K. Hasta la 1.13 se mandaba igual y el 48K se reseteaba.
- **Depurador en la página web** (`debugweb=1`): pausa, pasos (con «Paso sin interrupciones»), puntos de parada y vigilancias con condiciones y contador, desensamblado con los nombres de las rutinas de la ROM, memoria, pila, registros del AY, los puertos usados y lo que contesta cada uno, y el visor de la pantalla; también en el ZX80/ZX81. Y el **registro** en la web (`weblog=1`) o en la SD (`logsd=1`).
- **Imagen**: salida HDMI o **vídeo compuesto** (PAL o NTSC) por el jack de cuatro polos; «Modo HDMI» con 1080p, 720p, 576p y 480p a 50 o 60 Hz; la pantalla a 50 o 60 Hz al vuelo, con «Frecuencia exacta» para que vaya a la par que el Spectrum; «Píxeles iguales» (aumento entero con marco negro); y, si la imagen no se ve, la **R** dos segundos al arrancar la recupera.
- **Cargar algo al encender** (un snapshot o una cinta, que se carga tecleando la carga) y **modo kiosco**, sin menús, que vuelve a cargarlo tras unos minutos sin jugar (configuración, página 1; ver la guía 5).
- **Reiniciar y apagar la Pi** desde la configuración (página 10) y desde la web, y un **pulsador de reset** por GPIO.
- Opciones en `cmdline.txt`.

**RS232** (`FORMAT "t";9600`, `OPEN #4;"t"`, `PRINT #4`, `INPUT #4`, y `OPEN #3;"t"` para que `LPRINT` y `LLIST` salgan por él):
- La Pi hace de terminal en el **puerto TCP 2323**: conéctate desde el PC con `telnet IP-de-la-Pi 2323`, `nc IP 2323` o PuTTY en modo "Raw". Lo que manda el Spectrum sale ahí y lo que escribes le llega.
- Si no hay nadie conectado, la salida se añade a `saves/rs232.txt` en la SD: así `LLIST` con `OPEN #3;"t"` "imprime" el listado en un fichero.
- Se emula como en Fuse: la ROM del IF1 manda y lee los bits uno a uno por el puerto 0xF7, y los bytes se rehacen contando los accesos, sin depender de la velocidad elegida. El IF1 ve siempre un terminal listo (DTR).

**Red ZX Net** (`FORMAT "n";1`, `SAVE *"n";2`, `LOAD *"n";1`, `OPEN #4;"n";2`…):
- Las Pi con ZXMetalCircle de la misma red local forman una red de Spectrum: los paquetes van por **UDP en el puerto 5050**, por difusión.
- La emulación es la de SpectRusty (Rafal Michalski, LGPL 3), traducida a C++: reconoce por los tiempos de los accesos al puerto 0xF7 cada byte de los paquetes (cabecera de 8 bytes y hasta 255 de datos) y los manda enteros; el formato UDP es el suyo, así que también debería entenderse con SpectRusty.
- `rs232=0` y `zxnet=0` los desactivan (también en la configuración, página de periféricos). Hace falta el Interface 1 conectado (`if1=1`).

**Probado en el PC**: un programa con `FORMAT "t";9600`, `OPEN #4;"t"`, `PRINT #4;"HOLA RS232"` e `INPUT #4;a$` manda "HOLA RS232" + CR + LF y recibe "ZX OK"; y dos Spectrum emulados unidos en memoria se pasan un programa con `SAVE *"n";2` en la estación 1 y `LOAD *"n";1` en la 2. Falta probar el TCP y el UDP en la Pi.

## Compilar

Cómo preparar el compilador en Linux o Windows y generar la SD: [docs/01_building_es.md](docs/01_building_es.md).

## 32 y 64 bits

El mismo código se compila en 32 bits (AArch32) y en 64 bits (AArch64). `config.txt` elige el kernel de cada modelo:

- **Pi 1, Zero y Pi 2**: 32 bits.
- **Pi 3, Zero 2 W, 4 y 400**: 64 bits. Los kernels de 32 bits también van en la SD: para usarlos, en la sección `[pi3]`, `[pi02]` o `[pi4]` de `config.txt` se pone `arm_64bit=0` y el kernel de 32 bits (las líneas están explicadas en el propio fichero).
- **Pi 5 y 500**: 64 bits (Circle no admite 32 bits en ellas). Diferencias con las demás:
  - **Páginas cambiadas por el HVS**: el firmware de la Pi 5 no cambia de página (`SetVirtualOffset`) y mostraba todas, una encima de otra y en pequeño. El emulador enseña él mismo la página que toca con el HVS (el controlador de la pantalla), con código de BMC64 (`src/kms`), así que hay triple búfer como en las Pi 1 a 4. Si no se puede, se usa una sola página y puede verse algún corte de imagen.
  - **El HVS amplía la imagen**: la GPU de la Pi 5 no escala el framebuffer como en las demás, así que el emulador deja la imagen a su tamaño y el HVS la amplía a la pantalla, nítida o filtrada según «Escalado de la GPU». Con scanlines, la CPU dibuja las líneas (la normal y la oscura) al ancho del Spectrum y el HVS amplía solo en horizontal; las líneas de 512 píxeles de los Timex las amplía la CPU.
  - **Sonido por el HDMI0** (el conector junto a la alimentación): el sonido HDMI de Circle no funciona por el HDMI1. Sin jack, el PWM sale por el GPIO12 y el GPIO13, que son líneas del teclado por GPIO, así que solo se usa con `gpiokbd=0` (antes, por el HDMI1, el PWM hacía que el teclado pareciera pulsar teclas solo).
  - Sin varios núcleos todavía: la imagen se amplía en el núcleo 0.

**Imagen sin cortes**: en las Pi 1 a 4 la imagen se dibuja con triple búfer (tres páginas que se turnan), así que nunca se dibuja en la página que se está viendo ni en la que está a punto de verse, y no se ven cortes a velocidad normal. A velocidad x2 o más puede verse alguno. En la Pi 5 las páginas las cambia el HVS (ver arriba).

**Scroll suave**: el Spectrum da 50 imágenes por segundo y muchas pantallas van a 60 Hz, así que unas imágenes duran más que otras y el scroll da tirones. De fábrica, «Frecuencia pantalla» pone la pantalla a la frecuencia de la máquina (`refresh=auto`) y «Frecuencia exacta» la ajusta del todo (`genlock=1`). Si la pantalla no lo admite, se elige otro modo en «Modo HDMI», con F1, C, página 2 (por ejemplo, 1080p o 720p a 50 Hz), sin editar `config.txt`.

Para el Spectrum no hay diferencia de funciones entre las dos versiones. En 64 bits el código ocupa algo más y el compilador tiene más registros con los que optimizar el Z80; para comparar la velocidad está `bench=1` en `cmdline.txt`, que mide lo que tarda en emularse cada cuadro en el 48K, el 128K, el +3 y el TC2048 (con la 1.13, en una Pi 3B de 64 bits: 3,8 ms el 48K y 4,4 ms el 128K y el +3, de los 20 ms de un cuadro) y lo guarda en `SD:/medida.txt`.

**Probar en QEMU**: `QEMU=1 ./build.sh "1 3-64"` deja en `qemu/` kernels compilados con `ZX_QEMU` (sin sonido, porque QEMU no emula el HDMI ni el PWM y Circle se cuelga al intentarlo, y con IP fija para la red de usuario de QEMU). La Pi Zero se prueba en 32 bits (`qemu-system-arm -M raspi0 -bios qemu/kernel.img`, sin opciones) y la Pi 3 en 64 bits (`qemu-system-aarch64 -M raspi3b -kernel qemu/kernel8.img`, con las opciones de `cmdline.txt` en `-append`). Esos kernels no van a la SD.

- **Probado**: en QEMU (Pi Zero de 32 bits y Pi 3 de 64 bits) y en Raspberry Pi reales: Pi 1 (también la de 26 pines), Pi 3, Pi 4, Pi 5 y 500.

## Instalar

1. Formatea una tarjeta SD en FAT32.
2. Copia en ella todo el contenido de `sdcard/` (o del `ZXMetalCircle-x.xx-sd.zip` de la publicación).
3. Copia también tus ficheros `.TAP`, organizados en carpetas como quieras.
4. Conecta un teclado USB y una pantalla HDMI, y enciende la Pi.

**Para actualizar** a una versión nueva, copia el contenido de `sdcard/` encima del de tu SD. Se sustituyen los kernels, `config.txt`, `cmdline.txt` y las ayudas, y no se tocan tus juegos, `saves/`, `snaps/`, `descargas/` ni la tarjeta de esxDOS (`hdd/esxdos.img`, que las versiones nuevas no traen). Si tienes cambios propios en `cmdline.txt` (o en la WiFi), guárdalos antes y vuelve a ponerlos.

## Guías de uso

Todo lo que explica cómo usar el emulador está en la carpeta [`docs`](docs/README.md), en español y en inglés:

| # | Guía | Contenido |
| --- | --- | --- |
| 01 | [Compilar](docs/01_building_es.md) | compilar en Linux y Windows (WSL), probar en QEMU |
| 02 | [Programar y grabar en cinta](docs/02_basic_and_tape_es.md) | escribir programas en BASIC, `SAVE` a la SD, cargarlos |
| 03 | [Pines GPIO](docs/03_gpio_es.md) | pines, teclado real y joysticks por GPIO, casete real |
| 04 | [Joysticks y mandos USB](docs/04_usb_gamepads_es.md) | dos jugadores, qué mando es de cada uno, perfiles de los botones |
| 05 | [Configuración](docs/05_settings_es.md) | opciones de `cmdline.txt`, la configuración (F1, C), idiomas, `excluir.txt` |
| 06 | [Teclado y ratón](docs/06_keyboard_and_mouse_es.md) | teclas, teclas simultáneas, diagnóstico, Recreated ZX, ratón Kempston |
| 07 | [Ficheros y cintas](docs/07_files_and_tapes_es.md) | unidades, ficheros ZIP, snapshots, cartuchos del Interface 2 |
| 08 | [Discos](docs/08_disks_es.md) | +3 y discos .DSK, +3e y disco duro, divMMC y divIDE con esxDOS |
| 09 | [Periféricos](docs/09_peripherals_es.md) | Spectranet, Interface 1 y Microdrives, LEC y CP/M, Multiface, ULAplus |
| 10 | [Red](docs/10_network_es.md) | WiFi, servidor web y hora, buscar y descargar programas, TNFS |
| 11 | [Imagen y sonido](docs/11_picture_and_sound_es.md) | borde y scanlines, sonido, Issue 2/3 y velocidad, varios núcleos |
| 12 | [Modelos y ROM](docs/12_models_and_roms_es.md) | Spectrum+ y 128K español, Inves, Timex, TK90X y TK95, Pentagon, Scorpion, ZX81 y ZX80, las ROM |
| 13 | [Actualizar el emulador](docs/13_updating_es.md) | la actualización desde GitHub (página 10 de la configuración) |
| 14 | [Los snapshots del SAM Coupé](docs/14_sam_snapshot_es.md) | cómo se usan y el formato `.ssn` por dentro |

## Estructura

```
Arranque y kernel
src/main.cpp         punto de entrada (crea el kernel y lo pone en marcha)
src/kernel.*         arranque, bucle principal, sincronización con el audio, teclas de función
src/kernel*.cpp      el resto del kernel por temas: cinta, ficheros, pokes, mandos (y «Probar
                     mandos»), ZX81, Spectrum, sistema, WiFi, actualización, modo HDMI,
                     frecuencia de la pantalla, registro en la SD, K400 Plus y bench=1
src/factory.S        config.txt y cmdline.txt de fábrica (recuperación con Mayúsculas+R)
src/version.h        versión del emulador

Máquinas
src/machine.h        modelos y sus temporizaciones; machinebase.h: lo que el kernel ve de una máquina
src/spectrum.*       el Spectrum: une memoria, ULA, puertos y periféricos
src/zxmemory.*       RAM, ROMs y paginación
src/ula.*            ULA (y Gate Array del +2A/+3, ULA de los TK): imagen, contención, bus flotante
src/pagers.*         periféricos que paginan memoria
src/timexdock.*      cartuchos .DCK de los Timex
src/cmos.*           reloj CMOS del Pentagon 1024
src/zx81.*           ZX81+ de Paul Farrow (el ZX81 en un 128K)
src/zx81machine.*    ZX81 y ZX80 de verdad (ULA de picozx81)
src/samcoupe.*       SAM Coupé (según SimCoupe)
src/samstate.cpp     sus snapshots (.ssn)
src/samtape.cpp      sus cintas
src/deflate.*        compresor zlib
src/saa1099.*        chip de sonido SAA1099 del SAM (según SAASound)
src/wd1772.*         controlador de disquetes WD1772
src/rawfloppy.*      disquetes en bruto (.MGT, .SAD y .DSK)
src/zxprinter.*      ZX Printer
src/palette.h        colores del Spectrum y de ULAplus (RGB565)
src/roms.S           ROMs embebidas

Sonido
src/ay8912.*         AY-3-8912 (y los dos de la TurboSound)
src/tsfm.*           TurboSound FM (dos YM2203, con ymfm)
src/gsound.*         General Sound (su propio Z80 a 12 MHz); gsavail.h: en qué versiones va
src/audiomixer.*     muestras (beeper, AY, DAC) por t-states y modelo del altavoz
src/midiout.*        MIDI Out del 128K (USB o serie)

Cintas y ficheros
src/tape.*           cinta TAP/TZX/PZX/CSW (pulsos, carga instantánea y bloques)
src/tapedeck.*       lo que hace el Spectrum con la cinta (trampas, acelerador, arranque y parada)
src/snapshot.*       snapshots .Z80/.SNA/.SZX/.SP
src/filetypes.*      qué es cada extensión (para el navegador, la web y los ZIP)
src/inflate.*        descompresor zlib (bloques CSW Z-RLE y páginas de .SZX)
src/zipfile.*        lector de ficheros ZIP (directorio central, deflate y CRC)
src/pokfile.*        pokes de los ficheros .POK y escritos a mano
src/filecopy.*       copias a trozos, sin parar el emulador
src/exclusions.*     ficheros y carpetas que no se muestran (SD:/excluir.txt)

Discos
src/plus3disk.*      disquetera del +3 (envoltorio del código de MAME)
src/beta128.*        Beta 128 con TR-DOS; wd1793.*: su controlador (el de ESPectrum)
src/divmmc.*         divMMC y divIDE
src/ata.*            disco IDE (divIDE y SMUC)
src/smuc.*           SMUC del Scorpion
src/sdcard.*         tarjeta SD en modo SPI (ZXMMC del +3e y divMMC)
src/harddisk.*       imagen de disco duro en un fichero (VHD, IMG, HDF) con fast seek
src/esxfolder.*      tarjeta de esxDOS (imagen) e importación desde la carpeta esxdos_i

Red y periféricos
src/interface1.*     Interface 1, microdrives (.MDR y .MDV) y RS232
src/zxnet.*          red ZX Net del Interface 1 (de SpectRusty)
src/if1link.*        RS232 (TCP 2323) y ZX Net (UDP 5050) por la red de la Pi
src/spectranet.*     Spectranet (flash, W5100); snetcircle.*: sus sockets con Circle
src/network.*        red: WiFi/cable, NTP, horario de verano, mDNS
src/wificonfig.*     redes WiFi guardadas (fichero de wpa_supplicant)
src/webdaemon.*      servidor HTTP propio, a trozos y con 4 trabajadores
src/webserver.*      la página web para gestionar la SD y el editor de textos; webfiles.*: sus reglas con los ficheros y los textos
src/tnfs.*           cliente TNFS (lectura); tnfsbrowser.*: servidores TNFS en el navegador
src/download/        cliente HTTPS y búsqueda en ZXDB; circleglue.* une Mbed TLS con Circle
src/updater.*        actualización desde una release de GitHub; updatefs.*: sus ficheros en la SD

Teclados, mandos y casete
src/hostinput.*      junta los teclados USB y reparte lo que llega
src/zxkeyboard.*     teclado USB -> matriz del Spectrum y joysticks
src/recreated.*      teclado Recreated ZX Spectrum (capa de juego, por VID:PID o detección)
src/gpiokeyboard.*   teclado real, joysticks y pulsadores por GPIO
src/padassign.*      qué mando va a cada jugador; padprofile.*: qué hace cada botón
src/usbport.*        el puerto USB de cada aparato ("1-1.3")
src/earinput.*       entrada EAR de un casete real; earsource.*: GPIO con comparador o tarjeta USB

Imagen y pantalla
src/video.*          framebuffer con triple búfer y dibujo de texto (UTF-8, letras europeas)
src/videolayout.h    tamaño del framebuffer para las scanlines; widelines.h: líneas de 512 de los Timex
src/cores.h          quién hace qué en cada núcleo; cpucore.h: la máquina, en el 2 (Pi 2 a 5)
src/videocore.*      ampliación de la imagen en el núcleo 1 (Pi 2/3/4)
src/displaymode.*    modo HDMI y reloj de píxel al vuelo (Pi 1-4 por el firmware, Pi 5 con src/kms)
src/displaychoose.*  qué modo pedir para ir a 50 o a 60 Hz, y el EDID
src/pi5plane.*       páginas y ampliación de la imagen por el HVS en la Pi 5
src/kms/             HVS y modos de la Pi 5 (de BMC64)
src/configtxt.*      cambios en config.txt

Menús y configuración
src/menu.*           navegador de ficheros, ayuda, configuración y créditos
src/settings.*       pantallas de configuración (F1, C) y guardado en cmdline.txt
src/optcheck.*       comprueba cmdline.txt y avisa de opciones o valores desconocidos
src/i18n.*           idiomas (locales/*.json)

Bibliotecas, herramientas y pruebas
third_party/z80cpp/  el Z80 de José Luis Sánchez
third_party/mame/    uPD765 y PLL de MAME, capa de compatibilidad, imágenes .DSK
third_party/ymfm/    ymfm (FM del YM2203, TurboSound FM)
third_party/resid/   reSID (el SID del SAM Coupé)
third_party/mbedtls/ Mbed TLS 3.6 (zxmc_config.h: configuración reducida)
tools/i18n/          actualizar.py: mantiene al día las traducciones
tools/circle/        parches que build.sh aplica a Circle
tools/jtap2sptap.py  .tap del Jupiter Ace al formato del Spectrum y al revés (Pedro Gimeno, CC0)
test/host/           pruebas en el PC (las que pasa GitHub Actions)
```
