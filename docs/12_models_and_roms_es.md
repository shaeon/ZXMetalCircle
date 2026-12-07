# Modelos y ROM

*Guía de ZXMetalCircle. Índice de guías: [docs](README.md). Qué es el emulador: [README](../README_es.md).*

## ZX Spectrum+ español

El Spectrum+ que Investrónica vendía en España desde 1985: el de Sinclair (placa Issue 6A), montado aquí con el teclado español (con la Ñ) y la ROM de 48K traducida, con los mensajes en castellano («PREPARE LA CINTA Y PULSE ENTER», «NEXT SIN FOR»...). Es la misma ROM que el 48 BASIC del 128K español y la del Inves, con el «© 1982 Sinclair Research Ltd» al arrancar. Todo lo demás es un 48K: los mismos tiempos, la contención y la nieve. Se elige con F7 (familia Sinclair, «48ES») o con `model=48kes`; su ROM es `roms/48es.rom`.

- **Snapshots**: se graban como 48K. Uno de 48K se carga en el Spectrum+ español si es el modelo puesto, y si no, en el 48K.
- La memoria LEC funciona como en el 48K. No se emula la Ñ del teclado del PC (tampoco en el 128K español).

## ZX Spectrum 128K español

El primer Spectrum 128 se hizo para España (Investrónica, 1985), un año antes que el inglés. El hardware y sus tiempos son los del 128K inglés; lo que cambia son las ROMs: arranca directamente en el BASIC de 128K, sin el menú del inglés, con editor de pantalla completa, los mensajes en castellano, la Ñ y la peseta, y órdenes propias (`EDIT`, `RENUM`, `DELETE`, `WIDTH`; `SPECTRUM` pasa al BASIC de 48K). Se elige con F7 (familia Sinclair, «128ES») o con `model=128kes`; su ROM es `roms/128es.rom`.

- **Snapshots**: ningún formato distingue el 128K español, así que se graba como 128K. Un snapshot de 128K se carga en el español si es el modelo puesto, y si no, en el 128K inglés.
- **Cintas TZX**: si el bloque de información de hardware (0x33) dice que no funciona en el 128K español, se pregunta si se cambia de modelo, como en los demás.
- No se emula el teclado numérico que traía (tampoco el del inglés). El ZX81 de Paul Farrow pasa al 128K inglés.

## Inves Spectrum+

El Inves Spectrum+ (Investrónica, 1986) es un 48K español hecho sin la ULA de Sinclair: en su lugar lleva un chip propio de Texas Instruments (TAHC10) que hace lo mismo a su manera. Por fuera es un Spectrum+ con la ROM de 48K del 128K español («‹ Sistema preparado ›» en lugar del © de Sinclair). Se elige con F7 (familia Investrónica) o con `model=inves`; su ROM es `roms/inves.rom`.

Lo que se emula, con las medidas con analizador lógico de imd.guru y lo que hacen ZEsarUX y pico-spec-inves:

- **Sin contención**: la CPU nunca espera a la imagen, ni en la memoria ni en los puertos. Los programas que cuentan con la contención para sus efectos de borde o de multicolor se ven desplazados, como en la máquina real.
- **Tiempos de la imagen**: reloj de 3 546 900 Hz, 228 t-states por línea y 311 líneas (70 908 por cuadro, 50,02 por segundo). La interrupción llega 212 t-states antes de la primera lectura de la pantalla y dura 36. Las 59 líneas del borde de arriba son las del final del cuadro anterior: los efectos de borde de esa zona se ven un cuadro antes.
- **64 KB de RAM**: lo que se escribe en 0000-3FFF va a una RAM que hay debajo de la ROM (al leer se ve la ROM). La RAM arranca con FF en las direcciones pares y 00 en las impares.
- **OUT al puerto 254**: el valor que llega es el del OUT con AND del byte de la RAM de la dirección del puerto (por debajo de 0x4000, el de la RAM de debajo de la ROM). Algunos programas cambian así de color el borde sin querer, como en la máquina real.
- **Altavoz**: MIC y altavoz juntos con XOR (los dos a 1 suena como ninguno).
- **Puerto 254 al leer**: como un Issue 3, con los bits 5 y 7 a 1. No hay bus flotante: los puertos que no son de nadie dan FF. El joystick Kempston responde en cualquier puerto con A5 = 0.
- **Interrupciones**: al aceptar cada una, el chip escribe FF en la dirección I:R, con R ya incrementado (en IM 1 y en IM 2). Los programas que ponen I en la ROM no se enteran (va a la RAM de debajo).
- **Error de brillo** (opción «Error de brillo», en las opciones del modelo, o `invesbright=1`; apagado por defecto): en la máquina real, el primer píxel de una celda con tinta o papel negro con brillo, a la derecha de una celda sin brillo, sale azul. Solo lo tenían las versiones de ZEsarUX hasta 2022, y se emula con su regla, que es aproximada.
- **Snapshots**: los formatos no lo distinguen; un snapshot de 48K se carga en el Inves si es el modelo puesto, y si no, en el 48K. Se graban como 48K. En los TZX, el bloque 0x33 lo reconoce (código 0x1E).

## Timex TC2048

El Timex Computer 2048 (Timex de Portugal, 1984) es un 48K con el chip SCLD de Timex en lugar de la ULA y la ROM del 48K. Se elige con F7 (familia Timex) o con `model=tc2048`; su ROM es `roms/tc2048.rom`. Es un 48K con lo que lo distingue: el puerto 254 decodificado entero, sin bus flotante (los puertos libres dan 255), el joystick Kempston de serie (A5 = 0), los tiempos del SCLD (la pantalla empieza 15 t-states antes) y el puerto 255: el bit 6 apaga la interrupción y los bits 0-5 eligen el modo de vídeo. Los modos son la segunda pantalla (en 0x6000), el color extendido (un atributo por cada 8 × 1 píxeles, en 0x6000) y el de **512 × 192 para texto de 64 columnas**, a dos colores que eligen los bits 3-5 y con el borde del color del papel; los programas que cambian de modo a mitad de pantalla se ven con los dos. Las líneas de 512 píxeles se ven a su resolución (con un Timex la imagen se prepara para ellas) y debajo de los menús, a media anchura. No usa ULAplus. Snapshots: los .Z80 y .SZX guardan el modelo y el modo de vídeo (como Fuse: hardware 14 en el .Z80, máquina 8 y el bloque SCLD en el .SZX); el .SNA no puede, así que un programa en otro modo vuelve en el normal. Los snapshots de 48K se cargan en él si es el modelo puesto, y uno del TC2048 sin `tc2048.rom`, en el 48K. Los periféricos del 48K funcionan en él como en el 48K (divMMC, Interface 1, Multiface, memoria LEC, Spectranet, cartuchos del Interface 2); el ratón Kempston funciona si el joystick no es el Kempston, cuyo puerto es el del joystick de serie. El Multiface y esxDOS pintan sus pantallas en el modo normal, así que encima de un programa de 64 columnas se ven revueltas, como en la máquina real.

## Timex TC2068

El Timex Computer 2068 (Timex de Portugal, 1985) tiene el mismo SCLD que el TC2048 (con sus modos de vídeo) y una ROM de 24 KB: 16 KB de HOME, con otro BASIC, y 8 KB de EXROM, con las rutinas de cinta. Se elige con F7 (familia Timex) o con `model=tc2068`; su ROM es `roms/ts2068.rom`, la del TS2068 (no se conoce un volcado de la ROM del TC2068 portugués: Fuse, MAME, ZEsarUX y el core de Kyp usan esta). El puerto 244 cambia cada trozo de 8 KB de la memoria por el cartucho (DOCK) o la EXROM, según el bit 7 del puerto 255. La carga instantánea y rápida de cintas y la grabación instantánea funcionan con su ROM (las trampas están en la EXROM). Tiene un AY en los puertos 245 y 246 (a 1,75 MHz) y dos joysticks que se leen a través de él: se elige «Timex» como joystick (para uno o los dos jugadores). Los **cartuchos .DCK** se cargan desde el navegador, la web o un ZIP como cualquier fichero (con otro modelo, se pasa al TC2068): se hace reset y arranca lo que traiga el cartucho, tanto si sustituye a la ROM (Time Word, el cartucho emulador del Spectrum) como si va en el banco DOCK (Crazy Bugs). F11 lo quita y F1 dice cuál es. Los snapshots se graban como los de Fuse: el .Z80 como hardware 15 (con los puertos 244 y 255) y el .SZX como máquina 9, con el cartucho dentro; con un cartucho puesto, F8 graba siempre en SZX, porque los otros formatos no lo guardan. El Interface 1, el Multiface, la LEC y la Spectranet dependen de la ROM del Spectrum, así que no funcionan con la del 2068: siguen elegidos (en gris en la configuración) y vuelven al pasar a otro modelo. **La divMMC sí funciona** con la ROM del 2068: esxDOS 0.9.0 trae una versión para el TC2068 (de Hugo Pinto, `roms/esxmmc2068.bin`), que se usa en lugar de la normal; con el «Cartucho Spectrum» se usa la normal. Necesita `/SYS/TC2068.KO` en la tarjeta (va con el sistema de esxDOS que se copia a la imagen). El NMI (F5) abre su navegador, como en el Spectrum. Sin ese fichero, la divMMC no está con la ROM del 2068. Con su ROM muchos juegos de Spectrum no cargan, como en la máquina real; los usuarios de entonces usaban un cartucho con la ROM del Spectrum. **«Cartucho Spectrum»**, en sus opciones del modelo (`spectrumcart=1`), es ese cartucho, el que vendía TMX Portugal (lo volcó José Luis Sánchez: es exactamente la ROM del TC2048, así que hace falta `roms/tc2048.rom`): se hace reset y arranca como un Spectrum 48K, con la carga rápida e instantánea de cintas y con el divMMC, el Interface 1, el Multiface, la LEC y la Spectranet otra vez disponibles. Está en la ranura mientras no haya otro cartucho: un .DCK lo sustituye y, al quitarlo con F11, vuelve. Un .DCK con la ROM del Spectrum (como el de TMX) también trae de vuelta los periféricos.

### Timex: la carga sin sonido y el teclado del 2068

**La carga, en silencio.** En el Spectrum se oye la cinta al cargar porque la ULA usa la misma patilla para la entrada de la cinta (EAR) y para el altavoz, y la señal se cuela en el sonido. El SCLD de Timex los tiene separados, y el TC2048, el TC2068 y el TS2068 cargan en silencio. Por fidelidad, el emulador hace lo mismo: en los Timex no se oye la cinta (ni la de un fichero ni la de un casete real) y «Oír la carga» (`tapesound`) sale en gris; vuelve al pasar a otro modelo. La carga se sigue viendo en las rayas del borde.

**El teclado del 2068.** La ROM del 2068 tiene todas las palabras del 48K en las mismas teclas y añade seis, en el sitio de algunos signos (usan sus mismos códigos): en modo extendido con SYMBOL SHIFT, **A** FREE (en lugar de ~), **F** ON ERR ({), **G** SOUND (}), **P** RESET (©) y **S** STICK (|); **DELETE** es el Retroceso (CAPS SHIFT + 0) con el cursor K, al principio de una instrucción (en otro sitio borra, como siempre). Alt+K las muestra con la ROM del 2068 (no con el «Cartucho Spectrum», que es un 48K). El TC2048 tiene el teclado y el BASIC del 48K.

## Timex Sinclair 2068

El Timex Sinclair 2068 (Timex, Estados Unidos, 1983) es el TC2068 para los televisores americanos: la misma máquina, la misma ROM (`roms/ts2068.rom`) y todo lo dicho arriba del TC2068 (DOCK/EXROM, AY, joysticks Timex, cartuchos .DCK, snapshots y el «Cartucho Spectrum»), pero a 60 Hz, con los tiempos de Fuse: reloj de 3,528 MHz, 262 líneas de 224 t-states (60,1 cuadros por segundo) y solo 24 líneas de borde encima del papel y 25 debajo; las líneas que tiene la imagen y no la máquina se pintan del color del borde, como en el TK a 60 Hz. El AY va a 1,764 MHz. Se elige con F7 (familia Timex) o con `model=ts2068`. Snapshots: el .Z80 como hardware 128 y el .SZX como máquina 12, como Fuse. En una pantalla de 50 Hz da algún tirón, como el TK a 60 Hz.

## Unipolbrit Komputer 2086

El Komputer 2086 (Unipolbrit, Polonia, 1986) es el TC2068 hecho en Polonia: PAL a 3,5 MHz, el mismo SCLD, AY, DOCK/EXROM, cartuchos .DCK y «Cartucho Spectrum» (venía con un cartucho emulador del Spectrum). Su ROM es la de Timex con otro mensaje al arrancar («Unipolbrit 2086 - model 1986», «wersja 1.2»), y tiene un solo puerto de joystick Timex: en el sitio del segundo lleva uno de impresora (no se emula), así que el segundo joystick no está. Se elige con F7 (familia Timex) o con `model=uk2086`. Su ROM es `roms/uk2086.rom`, la de MAME (`uk2086_h.rom`, CRC32 5ddc0ca2) con la EXROM del TS2068 detrás; también vale solo la HOME de 16 KB (la EXROM se toma entonces de `ts2068.rom`). Los snapshots se graban como TC2068 (ningún formato tiene el UK2086); en .SZX siempre con su ROM, y cargados en el UK2086 se quedan en él.

## Microdigital TK90X y TK95

Los TK90X y TK95 de Microdigital (Brasil) eran clones del ZX Spectrum 48K. Se eligen con F7 o con `model=tk90x` / `model=tk95`.

- **ULA** (`tkula=`): la de Microdigital a 50 Hz (Uruguay; por defecto), la de Microdigital a 60 Hz (Brasil) o la Ferranti original (los primeros TK90X exportados). Cambian los tiempos de la imagen y el reloj (unos 3,58 MHz en la de Microdigital).
- **ROM del TK90X** (`tkrom=`): la v3 de Rodolfo Guerra (por defecto), o las originales v1 (la más difundida) y v2. El TK95 siempre lleva la v2.
- **Idioma de la ROM** (`tklang=`): «automático» sigue al idioma del menú. Las originales solo tienen español y portugués: la v1 los lleva los dos en la misma ROM y elige al arrancar con un diodo que tenían los TK90X vendidos en Brasil (el emulador lo simula con el portugués); la v2 y el TK95 tienen una ROM para cada idioma. La v3 está en 17 idiomas.
- **Puerto 254**: en los TK, los bits 5 y 7 no están conectados y dan lo que haya en el bus de datos (el byte que la ULA está leyendo de la memoria de vídeo, o 1 cuando no lee); con el diodo de los TK90X brasileños, el bit 7 vale 0. Algunos juegos que leen ese puerto sin enmascarar esos bits no funcionan en un TK real, y tampoco aquí.

**La ROM v3 de Rodolfo Guerra** (2021, no oficial) es el resultado de tres años de trabajo a partir de la v1, la más consistente, incorporando lo que aportaba la v2. Es la ROM más compatible para los TK hasta la fecha, e incluye, entre otras muchas mejoras: carga turbo nativa a 4000 baudios (sin perder la carga normal: la ROM detecta cuál viene en la cinta), un editor BASIC mejorado y una lectura del teclado más rápida. Para ganar espacio cada ROM tiene un solo idioma, y por eso hay una para cada uno de los 17. Todas sus novedades están en los manuales (en español, inglés y portugués) de su página: https://sites.google.com/view/rodolfoguerra . En el emulador, la carga turbo debería funcionar con la carga real de cintas, que reproduce la cinta a su velocidad; con la instantánea o la rápida, de momento solo se acelera la carga normal.

## Pentagon 128

El Pentagon 128 (URSS, 1991) es el clon ruso del Spectrum más extendido: un 128K hecho por aficionados que se copió por todo el país. Se elige con F7 (marca «Pentagon», la 6) o con `model=pentagon`. Lo que lo distingue del 128K de Sinclair, y se emula:

- **Sus tiempos**: 3,5 MHz, 224 T por línea y 320 líneas: 71680 T por cuadro, **48,83 cuadros por segundo** (20480 us; como ESPectrum, el reloj de verdad; Fuse lo pone a 3,584 MHz para que salgan 50). La INT, de 36 T, llega al principio del borrado vertical, 16 líneas antes que en el Spectrum; luego 64 líneas de borde, 192 de papel y 48 de borde abajo (en la imagen, las 8 últimas del borde de abajo, que no existen, salen del color del borde).
- **Sin contención** (la memoria no es lenta), **sin nieve** y **sin bus flotante**: la memoria de vídeo va detrás de un registro, así que los puertos sin dueño dan FF, como en el Pentagon de fábrica.
- **Puerto FF** (opción del modelo «Puerto FF», `pentff=`): muchos Pentagon llevaban la **modificación «puerto #FF»**, un registro que deja leer en el puerto FF el atributo que se está pintando (FF en el borde). Algunos juegos de 48K que se sincronizan así con la imagen la necesitan: el Arkanoid original se cuelga sin ella y el Arkanoid II y el Short Circuit fallan (por eso hay versiones «Pentagon fix»). Por defecto, «FF (de fábrica)»; con «atributos (modificación)» funcionan esos juegos. Los clones y los emuladores no coinciden (Fuse da el bus flotante en el FF, ESPectrum y ZEsarUX en todos los puertos, MiSTer FF), así que se elige. Se cambia sin reset. Con TR-DOS puesto, el puerto FF es del Beta 128.
- **Puerto 7FFD**: como en el 128K, responde con A15 = 0 y A1 = 0 (también un `OUT (#FD),A` con el bit 7 de A a 0), con el bloqueo del bit 5; igual en Fuse, ESPectrum y ZEsarUX.
- La paginación del 128K (7FFD, con el bloqueo del bit 5) y el AY a 1,75 MHz.
- **Su ROM** (`roms/pentagon.rom`, la de MAME, ZEsarUX y ESPectrum): el 128 BASIC con el menú del Pentagon (Tape Loader, 128 BASIC, Calculator, 48 BASIC y TR-DOS) y el 48 BASIC. Su copyright no está claro; la llevan los demás emuladores y la llevamos también (si algún día hay un problema, se quita).
- **Snapshots**: .z80 con el hardware 9 y .SZX con la máquina 7. Uno de 128K cargado con el Pentagon puesto se queda en el Pentagon (la mayoría de los .SNA de 128K rusos son de Pentagon).

### Pentagon 512

El **Pentagon 512** (F7, marca Pentagon, «512», o `model=pentagon512`) es el mismo Pentagon con **512 KB de RAM**: 32 bancos de 16 KB. Los bits 6 y 7 del puerto 7FFD eligen los bancos de encima de los 128 KB (son los bits 3 y 4 del número de banco, como en Fuse); el bit 5 sigue bloqueando el puerto y la pantalla sigue en el banco 5 o el 7. Usa la ROM del Pentagon 128 (la misma opción, `rompentagon=`) y lleva su mismo Beta 128.

- Hay demos y programas que lo necesitan, como **Bad Apple 512**: en el Pentagon 128 los bits 6 y 7 no hacen nada, los datos se pisan unos a otros y sale con la imagen y el sonido rotos, igual que en el aparato. En el 512 se ve bien.
- **Snapshots**: solo en **.SZX** (máquina 13, como Fuse); el .z80 y el .SNA no tienen sitio para los 512 KB, así que F8 graba en .SZX aunque esté elegido otro formato. Uno de 128K o del Pentagon 128 cargado con el 512 puesto se queda en el 512.
- **Arranca con la Gluk** (ver «La ROM de servicio Gluk», más abajo), como los 512 de después de 1996; con «Arranque: menú del Pentagon» en sus opciones, con el menú, como el 128.

### Pentagon 1024

El **Pentagon 1024** (F7, marca Pentagon, «1024», o `model=pentagon1024`) es el Pentagon 1024SL v2.2, con **1 MB de RAM**: 64 bancos de 16 KB. Se emula como Fuse, MiSTer y Xpeccy (donde no coinciden, como MiSTer y Xpeccy):

- **El bit 5 del 7FFD es el bit 5 del banco** (con los bits 6 y 7, como en el 512), así que en el modo de 1 MB **no bloquea** el puerto. El 7FFD se descodifica como el del 128 (sin A14, como MiSTer y Xpeccy; Fuse pide A14), así que un `OUT (#FD)` de un programa del 128 también vale.
- **El puerto EFF7** (se escribe aunque el 7FFD esté bloqueado, como MiSTer y Xpeccy; Fuse no lo deja):
  - **bit 2, modo 128K**: el bit 5 del 7FFD vuelve a bloquear y deja de contar para el banco, como en un 128;
  - **bit 3**: la **RAM 0 en lugar de la ROM** (0000-3FFF, se puede escribir);
  - **bit 0, 16 colores**: la pantalla en las páginas 4 y 5 (o 6 y 7 con la segunda pantalla), cada byte con dos píxeles: tinta y brillo (bits 0-2 y 6) y papel y flash (bits 3-5 y 7), los colores 8-15 con brillo. Los 8 píxeles de una celda salen de la página 4, la 5, la 4 + 0x2000 y la 5 + 0x2000.
  - Con el reset vuelve a 0 (modo de 1 MB, ROM, sin 16 colores).
- **Programas de 128K**: muchos ponen el bit 5 para bloquear la paginación (el 48 BASIC del menú lo hace), y en el modo de 1 MB eso cambia el banco de C000, como en el aparato. Lo normal es que funcionen igual; si alguno falla, que vaya en el Pentagon 128 o el 512.
- **Snapshots**: solo en **.SZX** (máquina 14, como Fuse; el EFF7 va en el sitio del 1FFD, como en Fuse). Uno de 128K o del Pentagon 128 cargado con el 1024 puesto se queda en el 1024, en el modo 128K del EFF7 (el bit 5 bloquea, como en el que lo grabó).
- **Arranca con la Gluk**, como el 512; sus ROMs de BASIC son las del Pentagon 128.
- **Reloj CMOS** (bit 7 del EFF7; como en Xpeccy y Unreal Speccy, 0xDFF7 elige el registro y 0xBFF7 lo lee o lo escribe): el КР512ВИ1, el MC146818 soviético, con 64 bytes. La hora es la de la Pi (la de internet, con la zona horaria de la configuración) más la diferencia que ponga un programa al cambiarla, así que la Gluk muestra la fecha y la hora debajo de su menú. BCD o binario, 24 o 12 horas, el bit SET para cambiar la hora y el aviso de fin de actualización (UF) del registro C una vez por segundo; el día de la semana es un contador propio que empieza con el 1 en lunes, como lo cuenta la Gluk. Sin interrupciones (en el Pentagon no llegan al Z80). Lo que guarda la pila (los 50 bytes de memoria, donde la Gluk guarda su configuración, los registros de control y la diferencia de hora) se graba en `saves/pentagon1024.cmos` unos segundos después de cambiar; sin la hora de internet, el reloj sigue desde la que tenía al grabarlo. Un reloj nuevo lleva el byte 0x11 = AA, que la Gluk lee como «reloj en uso»; su tecla 9 lo cambia a «NO CMOS» y al revés.
- **Turbo a 7 MHz** (bit 4 del EFF7): el 1024SL lleva en la placa un interruptor del turbo, que aquí es la opción del modelo «Turbo 7 MHz» (`pentturbo=`, por defecto no). Con él puesto, el bit 4 del EFF7 a 0 pone el Z80 a 7 MHz y a 1 lo devuelve a 3,5 MHz, como en Xpeccy y Unreal Speccy (que lo deja siempre quitado). Solo va más deprisa la CPU: el cuadro, la pantalla, la interrupción, el AY, el beeper, la cinta y el disco siguen con su tiempo de 3,5 MHz, así que un programa tiene el doble de instrucciones por cuadro. Como el reset pone el EFF7 a 0, con el interruptor puesto todo empieza a 7 MHz hasta que un programa escribe el bit 4 a 1 (la Gluk escribe 0 al leer el reloj); los programas hechos para 3,5 MHz pueden ir demasiado rápido y la carga de cinta a velocidad real falla, como en la máquina. F1 muestra «turbo 7 MHz» junto al modelo.

### La ROM de servicio Gluk

Los Pentagon 512 y 1024 de después de 1996 llevan la **Gluk** («Mr Gluk Reset Service»), un menú al encender: **GLUK BOOT** (lista los ficheros del disco de A: y arranca el que se elija, aunque el disco no tenga `boot`), **trdos**, **48k basic**, **128k menu** y otras utilidades. Se mueve con Mayúsculas + cursores (o CAPS SHIFT + 5-8 en el teclado GPIO) y ENTER.

- **La ROM** es la 6.61 (`roms/gluk.rom`, 16 KB, la de MiSTer y Unreal Speccy Portable). Se puede cambiar por otra en la configuración (ROMs de periféricos, «ROM Gluk») o con `romgluk=`. Sin ella, arrancan con el menú del Pentagon.
- **Cómo se ve**, como en MiSTer, Xpeccy y Unreal Speccy: con TR-DOS puesto (la señal DOS del Beta 128), el bit 4 del 7FFD elige la Gluk (a 0) o TR-DOS (a 1). El reset deja puesta la señal DOS, así que arranca la Gluk; al salir de TR-DOS (fuera de la ROM) vuelven las de siempre.
- **«Arranque»** en las opciones del 512 y del 1024 (`gluk=`): **Gluk (servicio)** (por defecto) o **menú del Pentagon**. Se aplica en el siguiente reset.
- Abrir un .TRD desde el navegador sigue haciendo el reset que entra directamente en TR-DOS y arranca su `boot`.

### Beta 128 y TR-DOS

El Pentagon lleva dentro el **Beta 128**, la controladora de disco de Technology Research con el sistema **TR-DOS**. La mayoría de los programas rusos vienen en discos **.TRD** (la imagen del disco entera) o **.SCL** (los ficheros seguidos, más pequeño).

- **La ROM de TR-DOS** es la 5.04T (`roms/trdos.rom`, la de ZEsarUX). Se puede cambiar por otra de 16 KB en la configuración (ROMs de periféricos, «ROM TR-DOS») o con `romtrdos=`. Sin ella, el Pentagon funciona pero sin disco.
- **Cómo entra**: TR-DOS se pone en lugar de la ROM cuando el programa salta a la zona 3D00-3DFF con el 48 BASIC puesto, y se quita al volver a la RAM (de 4000 en adelante), como en el aparato. Así funcionan la opción **TR-DOS del menú** del Pentagon y los `RANDOMIZE USR 15619: REM : orden` de los programas.
- **Al encender y con el reset normal** (F12) sale el menú del Pentagon, como en la máquina.
- **Abrir un .TRD o .SCL** desde el navegador (F1, ENTER) lo mete en la unidad **A:** y hace un **reset que entra en TR-DOS**, que arranca el programa `boot` del disco (como Fuse). Si el modelo no era el Pentagon, se cambia a él. Desde la pantalla de unidades (Alt+U) se puede meter un disco en cualquiera de las cuatro unidades, **A:** a **D:**, sin reset (C: y D: solo salen con el Pentagon y solo admiten .TRD y .SCL). En TR-DOS se cambia de unidad con `*"C"` y el prompt pasa a `C>`.
- **Para entrar en TR-DOS**, como en la máquina: reset (F12) y **TR-DOS** en el menú del Pentagon (se baja con Mayúsculas + cursor abajo, o CAPS SHIFT + 6 en el teclado GPIO, y ENTER; los cursores solos son del joystick si hay uno con cursores). Deja el prompt `A>` de TR-DOS, desde el que se escriben sus órdenes (LIST para ver el disco, RUN "nombre" para cargar, etc.).
- **Grabar**: lo que TR-DOS escribe en un .TRD se guarda en su fichero de la SD unos segundos después de usar el disco (y al expulsarlo o cambiarlo). Los .SCL son de **solo lectura**, como en ESPectrum. **Alt+F** mete un disco nuevo formateado (80 pistas, dos caras), que al grabar se guarda en `saves/disk_NNN.trd`; **Alt+E** expulsa los discos.
- El controlador es el **WD1793** de ESPectrum (de Juan Carlos González Amestoy y Víctor Iborra, MIT), con sus tiempos reales (pasos de la cabeza de 6 a 30 ms y la vuelta del disco); con «Disco acelerado» (`diskaccel=1`) el emulador va más deprisa mientras se usa el disco, sin cambiar nada para el programa.
- **Snapshots**: si TR-DOS está puesto, se guarda en el .SNA (su byte) y en el .SZX (bloque B128, como Fuse); el .z80 no tiene dónde.

**Todavía no**: el Pentagon 1024 y el Beta 128 en otros modelos.

## Sinclair ZX81 y ZX80

**En marcha** (fases Z1 y Z2 del plan del ZX80/ZX81): el ZX81 y el ZX80 de verdad, como máquinas propias y no dentro de un Spectrum. F7, marca 7 «ZX80/ZX81»: «Sinclair ZX80» (F7, 7, 1, o `model=zx80`), «Sinclair ZX80 (ROM 8K)» (F7, 7, 2, `model=zx80-8k`) y «Sinclair ZX81» (F7, 7, 3, `model=zx81`).

- **El ZX80** (1980) no tiene generador de NMI: solo hay modo FAST, y la pantalla se va mientras calcula, como en el de verdad. Su imagen la hacen unos biestables que mueven la INT y los IN/OUT del puerto FE (se emula como en picozx81). Con su ROM de 4K (`roms/zx80.rom`, la de EightyOne, CRC32 4c7fc597: su BASIC de enteros, con las palabras en otras teclas) o con la de 8K, la del ZX81, que Sinclair vendió para ponérsela («ROM 8K»: el BASIC del ZX81, pero sin SLOW). El ZX81 lleva la ROM de la 3.ª edición (`roms/zx81-ed3.rom`, la de casi todos los ZX81, incluida como en EightyOne, sz81 y ZEsarUX) y 16K de RAM.

- **La imagen la hace la CPU**, como en el de verdad: la ULA le da NOPs al Z80 mientras «ejecuta» la pantalla y saca el dibujo de cada carácter de la ROM, con las sincronías que generan la NMI de cada línea (modo SLOW) y la INT. Se emula ciclo a ciclo, con el televisor que busca las sincronías (lo de picozx81, que viene de sz81 y EightyOne), así que el parpadeo del modo FAST y los trucos de alta resolución salen solos. Mientras calcula en FAST (o el ZX80 al pulsar una tecla) no hay sincronía y la pantalla se queda gris, como en un televisor de tubo. Se ve el área de un televisor, con los 32x24 de siempre donde el papel del Spectrum.
- **Opciones del modelo** (configuración, página 1, «Opciones del modelo»; o en `cmdline.txt`), las mismas para el ZX81 y el ZX80:
  - **Edición de la ROM** (`zx81rom=3|2|1`; no en el ZX80 de 4K): la 3.ª (por defecto, la de casi todos), la 2.ª o la 1.ª (1981, con los fallos de la coma flotante). Vienen las tres (`roms/zx81-ed1.rom`, `-ed2` y `-ed3`).
  - **Memoria** (`zx81ram=`): 16K (por defecto, con la ampliación de RAM), 1K (el de serie), 2K, 3K, 4K, 32K o 48K. Con menos de 16K la RAM se repite hasta 0x7FFF, como en el de verdad; con 32K y 48K hay que bajar RAMTOP a mano, como entonces.
  - **Frecuencia (puente)** (`zx81hz=50|60`): el puente de la placa que lee la ROM (el bit 6 del puerto FE). A 60 Hz (el TS1000 americano) hace 262 líneas en vez de 310 y, en modo SLOW, va más despacio, como el de verdad (tiene menos líneas de margen para calcular).
  - **Cuadros por segundo** (`zx81fps=smooth|exact`): «50/60 justos» (por defecto: un 1,3 % más despacio a 50 Hz, sin tirones) o «los del ZX81» (a sus 3,25 MHz: 50,65 o 59,93 cuadros por segundo, con un salto de vez en cuando en una pantalla de 50 o 60 Hz).
  - **Alta resolución y tarjetas de gráficos** (fase Z4a, como picozx81, sz81 y EightyOne): **alta resolución WRX** (`zx81wrx=auto|1|0`: con el registro I fuera de la ROM, el dibujo de cada carácter sale de la RAM, de I:R; «automática» solo la pone con 2K o menos, como picozx81), **RAM en 8K-16K** (`zx81lowram=1`: RAM en 0x2000-0x3FFF, que usan algunos programas WRX), **M1NOT** (`zx81m1not=1`, con 32K o 48K: se puede ejecutar código en 0x8000-0xBFFF) y **Gráficos** (`zx81chr=`): **CHR$128** (128 caracteres en la RAM baja, con I impar; lleva la RAM baja) o el **QS UDG** de Quicksilva (1K de RAM en 0x8400 que sustituye a los caracteres de la ROM; la tarjeta de verdad tenía un interruptor, aquí se enciende al escribir en ella, como en sz81). La pseudo alta resolución no necesita nada: funciona tal cual. M1NOT solo sale con 32K o 48K y sin el QS UDG; F8 graba la RAM baja y la del QS UDG.
  - **Sonido** (fase Z4b; el ZX81 no tenía: se le ponía un AY en una tarjeta): la **ZON X-81** de Bi-Pak (`zx81sound=zonx`: los puertos 0xBF/0xCF/0xDF eligen el registro y 0x0F/0x1F lo escriben, a 1,625 MHz) o la de **Quicksilva** (`zx81sound=qs`: en la memoria, 0x7FFF elige y 0x7FFE escribe, a 812,5 kHz), en mono como las de verdad. Y el **sonido del televisor** (`zx81tv=1`): la VSYNC se oye por el altavoz del televisor, como en uno de verdad; algunos programas hacen música con ella, y en el uso normal es un zumbido continuo. Estas dos opciones no vuelven a arrancar la máquina.
  - **Impresora ZX Printer** (fase Z5a, `zx81printer=1`; tampoco vuelve a arrancar la máquina): la de chispa de Sinclair, en el puerto FB, con los tiempos de Fuse (que vienen de xz80 de Ian Collier). `LPRINT`, `LLIST`, `COPY` (las 22 líneas de arriba de la pantalla) y los programas que la manejan por su cuenta imprimen puntos, 256 por línea, así que también salen los gráficos. Lo impreso se queda en el «papel» (también tras un reset) hasta que **F11 lo arranca**: se graba como `SD:/printer/print_001.png` (luego 002...) y, si se reconoce texto (los caracteres de la ROM, normales o inversos, como hace Fuse; los gráficos de bloques, con los cuadrantes de Unicode), también como `print_001.txt`. El papel también se arranca solo cuando se acaba (2048 líneas de puntos, 256 de texto) y al volver al Spectrum. Los ficheros se pueden bajar desde la página web. En F1, F11 dice «Arrancar el papel (impresora)».
  - **Color: Chroma 81 / Chroma 80** (fase Z5b, `zx81chroma=1`), el interfaz de Paul Farrow, como lo hace picozx81: los programas lo encienden por el puerto 7FEF (el bit 5 lo enciende, el 4 es el modo y los bits 0-3 el borde). Cada carácter lleva un byte de color (la tinta en la mitad baja y el papel en la alta, con los 16 colores del Spectrum): en el modo 1, del «fichero de atributos» (la dirección donde se ejecuta el carácter, D_FILE + 0x8000), y en el modo 0, por carácter, de la tabla de 0xC000. Lo que no dibuja la CPU sale del color del borde. Trae su memoria: con él, 48K y RAM en 8K-16K (las líneas de Memoria y RAM en 8K-16K no salen). F8 graba su modo (`[COLOUR]`, como EightyOne).
  
  Cada cambio es un cambio en la placa: el ZX81 vuelve a arrancar.
- **Teclado**: el mismo de 40 teclas. El GPIO y el Recreated ZX valen tal cual (SYMBOL SHIFT es el «.» del ZX81). En el USB: Mayúsculas es SHIFT, Enter NEWLINE, Retroceso RUBOUT, los cursores SHIFT + 5-8, Esc BREAK y Ctrl el punto. Los signos del PC (fase Z4c) van al SHIFT de la tecla donde los tiene el ZX81: `,` `;` `:` `+` `-` `*` `/` `<` `>` `?`, la tecla `.` es el punto y `'` da `"` (en el ZX80, `"` y `*` están en otras teclas, y van a ellas). El tabulador y Bloq Mayús no hacen nada (el ZX81 no tiene modo extendido ni CAPS LOCK). El **joystick**: Sinclair, Cursor y QAOP pulsan sus teclas, como en el Spectrum; Kempston, Fuller y Timex, que son puertos que el ZX81 no tiene, van a las teclas de cursor (5-8 y 0, como Cursor), las que usan casi todos los juegos del ZX81 (como en picozx81). Alt+K lo enseña.
- **Programas** (fase Z3): los `.p`, `.81` y `.p81` del ZX81 y los `.o` y `.80` del ZX80, desde el navegador (F1), la web o un ZIP, también desde un Spectrum: se pasa a la máquina que toca (el ZX81, o el ZX80 de 4K para los `.o`; con el ZX80 de la ROM de 8K puesto, un `.p` se queda en él) y el programa se carga al momento, como si se acabara de hacer LOAD (como picozx81). Ese programa queda como la «cinta puesta»: `LOAD ""` lo vuelve a cargar (y `LOAD` en el ZX80, que no tiene nombres). `LOAD "NOMBRE"` busca `nombre.p` en la carpeta de ese programa y en `saves`; `SAVE "NOMBRE"` graba `saves/nombre.p` (el ZX80, `saves/zx80prog.o`, o el nombre de un `REM SAVE "nombre"` del programa, como picozx81). Como en ZXpand y picozx81, `LOAD "fichero;32768"` carga los bytes de un fichero en esa dirección y `SAVE "fichero;32768,100"` graba 100 bytes desde ahí. Con la ZX81+ de Paul Farrow en marcha, un `.p` va a ella, como antes.
- **Carga real** (fase Z3b): con F6 (o «Carga de cintas: real», `tape=normal`), `LOAD` lo hace la ROM leyendo la señal de la cinta, como el de verdad: con sus rayas en la pantalla, su sonido (el del televisor, con «Oír la carga») y su tiempo (unos 25 s por cada KB). La señal se hace del programa como en picozx81 (4 o 9 pulsos de 150 µs por bit), con el nombre pedido delante. Elegir un programa en el navegador pone la cinta: luego `LOAD ""` (o `LOAD` en el ZX80) y NEWLINE. Con la instantánea (o la rápida), como antes. `SAVE` siempre es al instante.
- **Programas que no arrancan solos y listados que se cuelgan** (no son fallos del emulador: el ZX81 de verdad hace lo mismo):
  - Un .P es la memoria del ZX81 tal como se grabó, con sus variables del sistema, y al acabar de cargar la ROM sigue desde donde se grabó (la variable NXTLIN, en 0x4029). Si se grabó desde dentro del programa (por ejemplo, `9000 SAVE "JUEGO": GOTO 10`), arranca solo; si se grabó con un `SAVE` escrito a mano, sale `0/0` y hay que escribir `RUN` (o lo que diga su instrucción, como `RAND USR 16514`). Los cores de MiSTer y MiST, EightyOne, picozx81 y sz81 se portan igual: ninguno añade el `RUN`.
  - Muchos programas guardan su código máquina en una línea `REM` larguísima, a menudo la 0. Al hacer `LIST`, la ROM intenta enseñar esos bytes como si fueran BASIC y con algunos se queda en un bucle sin fin (o llena la pantalla de basura y para con `5/0`). Para listar el resto del programa, `LIST` con un número de línea detrás de la del código (por ejemplo, `LIST 10`).
- **Cintas TZX del ZX81** (bloque 0x19 de datos generalizados, como las de EightyOne y el TZX Vault), con el ZX81 o el ZX80 puesto: se sacan el nombre y el programa y se cargan como un `.p81`, al instante o con la señal.
- **Snapshots** (fase Z3c): F8 graba el estado en `snaps/` como `.z81`, el formato de texto de EightyOne (la CPU, la NMI y la línea de la ULA, la memoria y si va a 60 Hz). Un `.z81` (de aquí o de EightyOne) se carga desde el navegador, la web o un ZIP, también desde un Spectrum: se pasa al ZX81, al ZX80 o al ZX80 con la ROM de 8K, según diga, con la memoria y los Hz que tenga. Las opciones avanzadas de EightyOne (otras ROMs, las placas de alta resolución, el M1NOT) se ignoran.
- **De momento**: sin ficheros WAV. F5 abre el navegador (el ZX81 no tiene NMI de usuario). Lo que es solo del Spectrum (cintas, NMI, AY, cartuchos, pokes, periféricos) avisa «No con el ZX81» y sale en gris en la configuración.

## ZX81+ en el 128K (emulador de Paul Farrow)

El **ZX81+** de Paul Farrow (http://www.fruitcake.plus.com) es un emulador de ZX81 para el Spectrum 128 que cabe en un cartucho del Interface 2. Viene en `roms/zx81.rom` (versión 3.13) con su permiso. Es el mismo que incluyen el ZX Spectrum Next y ESPectrum.

- **Arrancarlo**: F7, marca «ZX80/ZX81», «ZX81+ en el 128K (Paul Farrow)» (F7, 7, 4). El emulador pasa al 128K si hace falta (solo funciona en el 128K y en el +2 gris), pone el cartucho y sale el menú de la ROM: se elige la memoria (1K, 4K, 16K o 32K), la carga de cintas del ZX81 o el menú de copia. Para empezar en él al encender la Pi, se elige ZX81+ en **Modelo** (página 1 de la configuración, o `model=zx81plus`; antes era `model=zx81`, que ahora es el ZX81 de verdad). `zx81.rom` no es una ROM de Spectrum: nunca sale como ROM del 16K/48K.
- **Programas .P**: se cargan como cualquier fichero, desde el navegador (F1) o desde la web, también dentro de un ZIP. Como en ESPectrum, y como explica Paul Farrow para los emuladores, el emulador elige «32K RAM», escribe `PAUSE 5000` y, durante la pausa, copia el programa en la dirección 16393. Tarda unos 6 segundos; después, si el programa no arranca solo, `RUN` (R y ENTER).
- **Volver al Spectrum**: F11 (quitar el cartucho) o F7 y un modelo.
- **Teclado** (`zx81kbd=`, página 4 de la configuración): el del ZX81 original (por defecto) o el de la ROM de Paul Farrow, con los signos y los gráficos movidos para parecerse al del 128. Con el ZX81 en marcha, `PRINT USR 8255` y `PRINT USR 8252` cambian de uno a otro. Alt+K enseña las teclas del PC: Mayúsculas es SHIFT, Enter NEWLINE, Retroceso RUBOUT, los cursores SHIFT + 5-8, Esc BREAK y Ctrl el punto. Los signos del PC (`,`, `-`, `+`...) no sirven: SHIFT + la tecla, como en el ZX81.
- **Límites** (del propio emulador): no funcionan los programas que usan el modo 2 de interrupciones, los que ponen en el registro I un valor entre 64 y 127 ni los que leen el puerto 254 sin quitar los bits de EAR y de 50/60 Hz. La lista de Paul Farrow con los incompatibles, y parches para algunos, está en su página.

## ROMs

Solo las ROMs del **16K/48K y del 128K** van dentro del kernel, para que el emulador arranque siempre. Las demás se cargan al encender desde la carpeta **`roms`** de la SD, donde vienen incluidas:

| Fichero | Tamaño | Máquina o periférico |
| --- | --- | --- |
| `48es.rom` | 16 KB | Spectrum+ español |
| `128es.rom` | 32 KB | 128K español |
| `inves.rom` | 16 KB | Inves Spectrum+ |
| `tc2048.rom` | 16 KB | Timex TC2048 |
| `ts2068.rom` | 24 KB | Timex TC2068 y TS2068 (HOME + EXROM) |
| `uk2086.rom` | 24 KB | Unipolbrit Komputer 2086 (HOME + EXROM) |
| `pentagon.rom` | 32 KB | Pentagon 128 |
| `trdos.rom` | 16 KB | TR-DOS 5.04T del Beta 128 (Pentagon: discos .TRD y .SCL) |
| `gluk.rom` | 16 KB | Gluk 6.61, la ROM de servicio de los Pentagon 512 y 1024 |
| `plus2.rom` | 32 KB | +2 gris |
| `plus3-41.rom`, `plus3-40.rom`, `plus3-es.rom` | 64 KB | +2A y +3 (y discos .DSK): las ROMs 4.1 inglés, 4.0 inglés y española; se elige en «Versión de la ROM» de cada uno (`plus2aver=`, `plus3ver=`) |
| `plus3e-es.rom` / `plus3e-en.rom` | 64 KB | +3e (y disco duro); se elige con `p3elang=` |
| `if1.rom` | 8 KB | Interface 1 (microdrives, CP/M de LEC) |
| `mf1.rom`, `mf128.rom`, `mfplus3.rom` | 8 KB | Multiface One, 128 y 3 (F5); sin ellas, F5 hace una NMI normal |
| `esxmmc.bin` | 8 KB | esxDOS 0.9.0 para la divMMC (`divmmc=esxdos`) |
| `esxide.bin` | 8 KB | esxDOS 0.9.0 para la divIDE (`divmmc=divide`) |
| `esxmmc2068.bin`, `esxide2068.bin` | 8 KB | esxDOS 0.9.0 para el TC2068 (divMMC y divIDE), con la ROM del 2068 |
| `spectranet.rom` | 128 KB | Flash de la Spectranet con el firmware instalado (`spectranet=1`) |
| `zx81-ed3.rom`, `zx81-ed2.rom`, `zx81-ed1.rom` | 8 KB | Sinclair ZX81 (y ZX80 con la ROM de 8K): 3.ª, 2.ª y 1.ª edición |
| `zx80.rom` | 4 KB | Sinclair ZX80 |
| `zx81.rom` | 16 KB | ZX81+ de Paul Farrow, en el 128K (F7 y programas .P) |

**Si falta alguna** (o tiene otro tamaño), lo que la necesita deja de estar disponible y el resto funciona:
- F7 la muestra con «(falta la ROM)» en rojo y no deja elegirla;
- `model=` arranca en 48K;
- el selector y la web avisan al cargar un `.DSK`, una imagen de disco duro o un microdrive;
- los snapshots de esa máquina se cargan en el 128K, con aviso.

Al arrancar aparece "Faltan ROMs: …". Todo está explicado en `roms/LEEME.txt` (`roms/README.txt` en inglés), por si alguien borra una ROM sin querer.

**ROMs propias**: `48.rom` y `128.rom` sustituyen a las incluidas en el kernel, y `plus3e.rom` tiene preferencia sobre las del +3e por idioma. Si falta la ROM de la versión por defecto del +2A o del +3, se usa `plus2a.rom` o `plus3.rom` (los nombres de antes: la 4.1 y la 4.0). La ROM de cada modelo se elige también en sus opciones (F1, C, página 1, «Opciones del modelo»). Con `rom48=`, `rom128=`, `rom128es=`, `romplus2=`, `romplus2a=`, `romplus3=`, `romplus3e=`, `rominves=` y `romif1=` se puede indicar otro fichero de la carpeta (por ejemplo `romplus3e=zxp3.rom`). Las trampas de cinta solo actúan si la ROM tiene las rutinas estándar en su sitio.
