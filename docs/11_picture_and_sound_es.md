# Imagen y sonido

*Guía de ZXMetalCircle. Índice de guías: [docs](README.md). Qué es el emulador: [README](../README_es.md).*

## Sonido del beeper

El beeper (y el sonido de la carga) pasa por un modelo del altavoz tomado de **Fuse** (de Fredrick Meunier: `sound/ula_filter.c`, `speaker_filter.c` y `tv_filter.c`), seguido de un filtro contra el pitido de las rutinas de 1 bit. El AY no pasa por ellos.

1. **La ULA**: un paso bajo asimétrico (sube con 36,5 µs y baja con 68,9 µs), ajustado en Fuse escuchando grabaciones de máquinas reales.
2. **El altavoz**, según la opción `speaker=` ("Altavoz" en la configuración, página 2, al momento):
   - `auto` (por defecto, como Fuse): el 16K y el 48K suenan por su **altavoz interno**, y el 128K, +2 y +3 por el **televisor**. Cambia solo al cambiar de máquina;
   - `beeper`: el altavoz interno del 48K, que no da graves (paso alto de 750 Hz); suena más fino, como el real;
   - `tv`: un televisor (100 Hz – 10 kHz);
   - `off`: sin modelo (solo se quita la componente continua): el sonido de la 0.55.
3. **Quitar el pitido de 1 bit** (`beeperfilter=1`, "Quitar pitido 1 bit"): un paso bajo de 4.º orden en 6 kHz. Muchas rutinas de voz o de varios canales usan una portadora de 10–20 kHz que en la máquina real no se oye; el modelo de Fuse solo la baja unos 13 dB, así que se mantiene este filtro: con la demo *We Are Vocoders*, la portadora (unos 16 kHz) baja unos 50 dB y lo que se oye por debajo de 4 kHz queda igual.

Cada modelo lleva su compensación de volumen (el del 48K quita los graves y sonaría más bajo).

## Varios núcleos (Pi 2, 3, 4, 5 y Zero 2 W)

En los modelos de 4 núcleos, cada uno hace lo suyo:

| Núcleo | Qué hace |
|---|---|
| 0 | El emulador: menús, teclado y mandos USB, red y web, tarjeta SD, sonido |
| 1 | La **ampliación de la imagen** a la pantalla (el aumento, las scanlines, el borde enorme). En la Pi 5 la hace su hardware de vídeo (HVS) y este núcleo queda libre |
| 2 | La **máquina emulada**: el Z80, la ULA, el AY y los periféricos |
| 3 | Libre |

Así, el núcleo 0 queda casi entero para la red y la tarjeta: las copias por la web, las descargas, esxDOS o la Spectranet ya no tienen que esperar a que acabe de emularse cada cuadro. En la Pi 1 y la Zero, de un solo núcleo, todo va en el mismo, como siempre.

- El núcleo 0 encarga cada cuadro al 2 y, mientras, atiende a la red. Si la máquina necesita a mitad del cuadro algo que solo puede hacer el 0 (un sector de la tarjeta de esxDOS o del disco duro, un socket de la Spectranet, la ZX Net, un SAVE), se lo pide y espera. Los menús, las cargas y los snapshots van siempre entre dos cuadros.
- El núcleo 0 entrega cada cuadro terminado y el 1 lo amplía en la página oculta de la pantalla; el cambio de página lo hace el 0 en cuanto el 1 termina. Si el 1 aún está con el anterior, ese cuadro no se muestra (como cuando la emulación va con retraso). La imagen puede llegar hasta un cuadro (20 ms) más tarde. Los cambios de borde o scanlines paran un momento al núcleo 1.
- **Alt+D** muestra cuánto tarda cada cuadro (de los 20 ms que dura): **N0**, el núcleo 0 sin contar lo que da a la red; **CPU**, la máquina, en el 2; e **Imagen**, la ampliación, en el 1. En la Pi 1 y la Zero, el tiempo del núcleo 0 con todo incluido.
- `multicore=0` en `cmdline.txt` deja la ampliación de la imagen en el núcleo 0 (al reiniciar). La máquina va siempre en el 2.
- Por dentro: `src/cores.h` (quién hace qué), `src/cpucore.h` (la máquina), `src/videocore.h/.cpp` (la imagen) y Circle compilado con `ARM_ALLOW_MULTI_CORE`.

## Test de velocidad

En `utils/speedtest.tap` de la SD hay un programa para comprobar que el emulador va a la velocidad correcta (el fuente está en `tools/speedtest`):

- **Mide los t-states de un cuadro**: 69888 en 48K, 70908 en 128K/+2/+2A, con un margen de ±2.
- **Muestra el tiempo transcurrido según el propio Spectrum** (cuadros × duración exacta del cuadro). Cada segundo suena un clic y cambia el borde. Compáralo con un cronómetro: tras 10 minutos no debe haber más de 1 segundo de diferencia.
- SPACE vuelve a medir.
- Se carga en 48K, 128K, +2 y +2A con `LOAD ""` o el Tape Loader. No funciona en el 16K, porque el código va en 32768.

La ayuda (F1) muestra también la velocidad real que mide el emulador, en cuadros por segundo: debe marcar 50,08 en el 48K y 50,02 en el 128K.

## Efecto nieve

En el 16K, 48K, 128K y +2 gris, si un programa deja el registro I apuntando a memoria lenta (entre 0x40 y 0x7F; en el 128K y el +2 también entre 0xC0 y 0xFF con una página impar arriba), el refresco de memoria del Z80 choca con la lectura de la pantalla de la ULA y salen "copos" en la imagen, como en la máquina real. Se emula con la tabla de fases de Weiv (la misma que ESPectrum). Los +2A/+3 y los clónicos no tienen nieve. `snow=0` (o «Efecto nieve» en la configuración, página 1, «Opciones del modelo») lo quita. El cuelgue que la nieve provoca en algunos 128K reales no se emula.

## Tiempos de la ULA del 128K y el +2

Hubo 128K y +2 con dos tiempos distintos. En los «tempranos», la interrupción llega con el primer ciclo del cuadro; en los «tardíos», un ciclo antes, y por eso todo lo que hace la ULA parece ir un ciclo más tarde. Por los resultados publicados de máquinas reales, el 128K suele ser temprano y el +2 gris, tardío, y así los emula ZXMetalCircle. «Tiempos de la ULA», en «Opciones del modelo» de la configuración, o `ulatiming=` (`auto`, `early` o `late`), lo cambia. Solo lo notan los programas que miden ciclos exactos: en «OUTI Time», de Mark Woodmass, el +2 dice «Late», y los «Timing Tests - 128K» de Richard y Tim Butler los pasa todos el +2, mientras que el 128K falla los mismos cinco que los de verdad (el 4, el 17, el 18, el 26 y el 33).

## Imagen: borde y scanlines

**Tamaños de borde** (los mismos que JSpeccy):

| Borde | Imagen |
| --- | --- |
| Sin borde | 256 × 192 |
| Estándar | 320 × 240 |
| Completo | 352 × 296 (por defecto) |
| Enorme | 384 × 304 |

- El emulador genera siempre la imagen con el borde enorme y muestra la parte elegida. Cuanto menos borde, más grande se ve la pantalla del Spectrum.
- Con un borde pequeño, los menús amplían la imagen al borde completo mientras están abiertos.
- **Píxeles iguales** (página 2, `intscale=1`): sin scanlines, la imagen se amplía hasta llenar la pantalla y casi nunca es un aumento entero (el borde completo es ×2,43 a 720p y ×3,65 a 1080p), así que unos píxeles salen de 2 filas o columnas y otros de 3. Con «sí» se usa el mayor aumento entero que cabe (×2 a 720p y ×3 a 1080p con el borde completo; ×4 a 1080p con el estándar) y todos los píxeles salen iguales, con un marco negro alrededor. Con scanlines, el aumento ya es entero salvo cuando se queda por debajo del 90 % de la pantalla (ver abajo); con «Píxeles iguales» también entonces se usa el entero. Viene en «sí» en el `cmdline.txt` de fábrica; si falta la línea (un `cmdline.txt` de antes), es «no», como hasta ahora.
- **La GPU solo amplía ×2 o ×4**: guarda el factor de escala con un bit menos (1/3 queda en 0x5554) y con ×3 sale alguna columna de más; además estira cada eje por su cuenta, así que solo se usa si el framebuffer divide la pantalla exacto. El resto del aumento lo hace la CPU (por ejemplo ×6 = 3 en la CPU × 2 en la GPU).

**Scanlines**:
- La GPU de la Raspberry escala la imagen conservando su proporción. Por eso el framebuffer tiene siempre la misma proporción que la pantalla, y cada píxel del Spectrum ocupa r × r píxeles (r = 2 o 3).
- De cada grupo de r líneas, la última va a la mitad de brillo. La GPU aplica después una escala entera, así que todas las scanlines salen iguales.
- El emulador elige r y la escala para que la imagen sea lo más grande posible. Por ejemplo, con el borde completo:

  | Pantalla | Imagen visible |
  | --- | --- |
  | 1920×1080 | 1056×888 |
  | 1920×1200 o 1600×1200 | 1408×1184 |
  | 4K | 2112×1776 |

  El cálculo está en `src/videolayout.h` y se comprueba con `test/host/scanlines_layout_test.cpp`.
- **Tamaño con scanlines**: se usa el mayor aumento entero que cabe (por ejemplo, x5 con el borde estándar a 1200 líneas, que llena la pantalla). En la Pi 2, 3 y 4, si ese aumento deja la imagen por debajo del 90 % del tamaño sin scanlines, se usa un **aumento fraccionario a resolución nativa**: cada línea del Spectrum ocupa 3 o 4 líneas de pantalla (o 4 o 5, según el caso) y la última se oscurece. A esas resoluciones la diferencia entre líneas apenas se nota, y la imagen ocupa lo mismo que sin scanlines.
  - Ejemplos: el borde enorme a 1200 líneas pasa de x3 (76 %) a x3,95 (99 %); a 1080 líneas, todos los bordes llenan la pantalla.
  - En la Pi 1 y la Zero, con menos potencia, se mantienen los aumentos enteros con un framebuffer pequeño.
- **Nitidez**: `config.txt` lleva `scaling_kernel=8`, que hace que la GPU amplíe con el método del vecino más próximo. Sin esa línea, la GPU suaviza la imagen al ampliarla y, sin scanlines, las letras se ven borrosas. Se cambia desde la configuración (página 2, «Escalado de la GPU»): **nítido (8)**, el vecino más próximo; **suave (6)**, el de la GPU sin la línea; y **muy suave (3)**, sinc sin lóbulos laterales, que se parece más a un televisor. Con «Modo HDMI» (abajo), va a `config.txt` y no a `cmdline.txt`: la GPU lo lee antes de arrancar el emulador, así que se aplica al reiniciar la Pi, y al guardar se pregunta si reiniciar ya. El emulador cambia solo esa línea (la primera fuera de las secciones `[pi3]`, etc.; si no está, la añade antes de ellas) y deja el fichero anterior en `config.bak`. Al arrancar, un valor que no sea 8, 6 o 3 se muestra como el más parecido. **En la Pi 5** la imagen la amplía el HVS (el controlador de la pantalla) en vez del procesador (con scanlines, solo en horizontal: las líneas las pone el procesador; con las líneas de 512 del Timex, todo el procesador): con 8, nítida (el píxel más cercano); con 6 o 3, filtrada. Allí se aplica al momento al guardar. F1 › Sistema › H dice quién amplía («Escalado: HVS, nítido», «HVS, filtrado» o «CPU»).
- Si la pantalla es demasiado pequeña, el emulador avisa y no las activa. Escribir más píxeles por cuadro cuesta algo de CPU; en una Pi Zero puede notarse.
- **Modo HDMI** (configuración, página 2): **automático** (el que pide la tele, sin `hdmi_group`/`hdmi_mode`); de teles (`hdmi_group=1`), **1080p 50 Hz**, **720p 50 Hz**, **1080p 60 Hz**, **720p 60 Hz** (`hdmi_mode=31`, `19`, `16` o `4`), **576p 50 Hz** y **480p 60 Hz** en 4:3 (`17` y `2`) y en 16:9 (`18` y `3`), **576i 50 Hz** entrelazado en 4:3 y 16:9 (`21` y `22`, para teles y capturadoras que lo prefieren); y de monitores de PC (`hdmi_group=2`), **800x600**, **1024x768** y **1280x1024** a 60 Hz (`hdmi_mode=9`, `16` y `35`), para monitores 4:3 que no admiten 576p. A 50 Hz los cuadros del Spectrum coinciden con los de la pantalla, y algunas capturadoras o pantallas solo van bien con uno de ellos. Con 576p o 480p se pasa solo al modo tele (cada píxel en 2 × 2, ver «Vídeo compuesto»); con «Frecuencia pantalla» según la máquina, 576p 50 Hz y 480p 60 Hz se cambian entre sí al vuelo (si la pantalla tiene los dos), y en un monitor de PC se prueba un modo a medida a 50 Hz. Al guardar se escribe `config.txt` (el de antes queda en `config.hdmi`) y se pregunta si reiniciar. En él queda una sola línea `hdmi_group` y una `hdmi_mode`: se quitan las repetidas de arriba y las de las secciones `[all]` (el firmware se queda con la última, así que con dos el modo nuevo podía no valer); las de otras secciones (`[pi4]`…) no se tocan. Si falta `disable_overscan=1` (el de fábrica) y no hay un `overscan_…` puesto a mano ni `disable_overscan=0`, se añade: sin él, en los modos de tele el firmware deja un marco negro (32 píxeles en 576p/576i/480p, 48 en 720p y 1080p) y la imagen ya no va píxel a píxel. Una línea mal escrita (por ejemplo `hmi_mode=16`) el firmware no la entiende y no hace nada: se puede borrar a mano. En el arranque siguiente, una **cuenta atrás de 15 segundos** pregunta si se ve bien: cualquier tecla (USB, GPIO o un mando) se queda con el modo nuevo; si no se pulsa nada, porque no se ve, vuelve el `config.txt` de antes y la Pi se reinicia. Al arrancar, un `hdmi_group`/`hdmi_mode` que no está en la lista sale como «automático», y `hdmi_safe=1` también (al guardar se quita, con la cuenta atrás). Sin probar en la Pi 5, cuyo firmware puede no hacer caso de estas líneas.
- **Frecuencia de la pantalla** (configuración, página 2, `refresh=` en `cmdline.txt`): cambia la pantalla entre 50 y 60 Hz **al vuelo**, sin reiniciar y con el mismo tamaño. **sin cambiar** (`0`, si falta la línea) deja el modo del arranque; **según la máquina** (`auto`) pone 60 Hz con las máquinas de 60 (TS2068, TK con la ULA de 60, ZX81 NTSC...) y 50 Hz con las demás (también el Pentagon); **50 Hz** y **60 Hz** la dejan fija. El `cmdline.txt` de fábrica lleva `refresh=auto`; uno de antes, sin la línea, sigue igual que estaba. Se aplica al momento y otra vez cada vez que cambia la máquina (F7, un snapshot de otro modelo, la ULA del TK). En una tele se pide el modo CEA del mismo tamaño (1080p 16↔31, 720p 4↔19, 576p/480p...), si la tele lo tiene en su EDID; en un monitor, un modo a medida (`hdmi_cvt`) si el rango de refresco de su EDID lo admite. Si no se puede, la pantalla se queda como está y el registro dice por qué (líneas `refresh:`). El sonido HDMI se arranca de nuevo tras cada cambio. En las Pi 1 a 4, con el servicio de TV del firmware (VCHIQ). En la Pi 5, cuyo firmware no lo tiene, el emulador retemporiza el HDMI él mismo con el código de BMC64 (de aminch, de BMA800XL): solo entre 720p y 1080p a 50 y a 60 Hz (CEA 4↔19 y 16↔31), con la misma imagen. Nunca tras arrancar con `hdmi_safe=1` (la recuperación con la R).
- **Frecuencia exacta** (configuración, página 2, `genlock=`; «sí» en el `cmdline.txt` de fábrica, «no» si falta la línea): con la pantalla a 50 o a 60 Hz, retoca el reloj de píxel para que la pantalla vaya a la frecuencia **exacta** de la máquina: 50,08 Hz el 48K, 50,02 el 128K, 48,83 el Pentagon, 60,11 el TS2068... Así cada cuadro del Spectrum es un cuadro de la pantalla, sin saltos ni cuadros repetidos (el scroll, totalmente suave). Se mide la pantalla y, si el retoque cabe (Pi 1 a 3: ±3 %; Pi 4: −3 % a +0,5 %), se va hasta él a pasos pequeños para que la pantalla no pierda la señal; si no cabe (por ejemplo, un 48K con la pantalla a 60 Hz), no se toca y el registro lo dice. El sonido HDMI sigue al reloj, así que suena a su ritmo justo. Va bien con «Frecuencia pantalla» en «según la máquina». F1 › Sistema enseña la frecuencia con centésimas. Algunas teles o capturadoras pueden no aguantar una frecuencia que no sea la normal: si la imagen se va, apágala. F1 › Sistema, **H**: pantalla de prueba con el modo, la frecuencia medida, la de la máquina y el EDID; 5 / 6 para 50 / 60 Hz, O / P para mover el reloj de píxel ±0,1 % (hasta ±5 %, sin los topes de la opción), 0 para dejarlo como estaba.
- **¿No se ve nada? Recuperación al arrancar**: con la **R** pulsada (teclado USB o GPIO) dos segundos mientras arranca la Pi, se quitan `hdmi_group`, `hdmi_mode` y lo del vídeo compuesto de `config.txt` y se pone `hdmi_safe=1` (por HDMI) (640×480, que casi todas las pantallas muestran); el fichero de antes queda en `config.rescate`. Con **mayúsculas + R** (CAPS SHIFT + R en el teclado GPIO), además `config.txt` y `cmdline.txt` vuelven a los de fábrica (copias en `config.rescate` y `cmdline.rescate`), también en modo seguro. El LED de actividad parpadea (3 o 6 veces) y la Pi se reinicia; después, una pantalla cuenta lo que se ha hecho y ENTER abre la configuración en «Modo HDMI». La R solo se mira en los primeros segundos tras arrancar.

## Vídeo compuesto (televisor de tubo)

Por la salida de vídeo compuesto (el jack de 3,5 mm de cuatro polos, TRRS, en las Pi que lo tienen) el firmware da siempre una pantalla de **720 × 576 en PAL** o **720 × 480 en NTSC**, también en los modos progresivos, que sacan una fila de cada dos (288 o 240 líneas). Con ese tamaño de pantalla (y también con HDMI a 576p o 480p) el emulador pasa solo a un **modo tele**:

- Framebuffer del tamaño justo de la pantalla, que la GPU no escala, con cada píxel del Spectrum en 2 × 2. En progresivo sale una línea de tele por cada línea del Spectrum, sin perder ni repetir ninguna; en entrelazado salen las dos filas, una en cada campo.
- Caben 360 × 288 en PAL y 360 × 240 en NTSC: del borde completo se recortan 4 líneas arriba y 4 abajo (PAL); en NTSC queda el borde estándar.
- Sin scanlines ni «Píxeles iguales» (salen en gris): la tele ya dibuja las suyas.
- En NTSC, los menús (que son de 296 líneas) no caben en 240: mientras hay uno abierto se amplían como antes.

Se elige en la configuración, página 2, **«Salida de vídeo»** (al reiniciar): **HDMI**, **PAL 288p**, **PAL 576i**, **NTSC 240p** o **NTSC 480i** (los dos «i», entrelazados). No está en la Pi 400, la 5 ni la 500, que no sacan compuesto sin Linux. Con compuesto, «Modo HDMI», «Frecuencia pantalla» y «Frecuencia exacta» salen en gris y no actúan (el PAL o NTSC lo fija el firmware al arrancar), y la prueba de 50/60 Hz de Sistema no se abre.

Al guardar, la pregunta de reiniciar ofrece también **«Sonido por el jack y reiniciar»** (el mismo jack lleva el sonido: «Salida de sonido» pasa a jack (PWM)). Al arrancar con la salida nueva sale la misma cuenta atrás de 15 s que con «Modo HDMI», que se ve en la tele: con cualquier tecla se queda; sin tocar nada, vuelve la salida de antes y la Pi se reinicia. La **R** al arrancar (ver «¿No se ve nada?» más arriba) quita también todo lo del compuesto y vuelve al HDMI a 640x480.

Lo que se escribe en `config.txt` (antes de las secciones `[pi…]`):

```
sdtv_mode=18           # PAL 288p; 2 PAL 576i, 16 NTSC 240p, 0 NTSC 480i
sdtv_aspect=1          # 4:3
hdmi_ignore_hotplug=1  # Pi 0-3: por el compuesto aunque haya un HDMI enchufado
enable_tvout=1         # Pi 4: lo necesita (y apaga el HDMI); en las demás ya es así
disable_overscan=1     # después de las líneas sdtv_ (si no, no hace efecto)
```

Al volver a **HDMI** se quitan `sdtv_mode`, `sdtv_aspect`, `hdmi_ignore_hotplug` y `enable_tvout` (solo los de arriba, no los de las secciones), y `disable_overscan` se queda como estaba. Un `sdtv_mode` puesto a mano sin `hdmi_ignore_hotplug` ni `enable_tvout` (compuesto solo si no hay HDMI enchufado) sale como HDMI en el menú y no se toca mientras no se cambie la opción.

## Sonido

- **AY en estéreo**: los tres canales se reparten entre los dos altavoces y el canal central se oye por ambos lados a mitad de volumen. Los repartos posibles son:
  - **ABC** (por defecto, el más habitual);
  - **ACB**;
  - **BAC**;
  - **mono**.

  Se elige con `aystereo=` o se cambia en marcha con F9. Con la salida por GPIO12 el sonido es siempre mono.
- **TurboSound** («TurboSound (2 AY)» en las opciones de cada modelo, o `turbosound=` con la lista de los modelos que lo llevan, como `turbosound=pentagon,128k`; `1` para todos): la tarjeta de NedoPC, muy usada en los Pentagon y que también se vendía para el 128K. Añade un segundo AY en los mismos puertos: escribir FE en 0xFFFD elige el segundo chip, y FF otra vez el primero; los registros (0 a 15) van luego al chip elegido. Las músicas PT3 de dos chips (Vortex Tracker, NSID_Emu) y muchas demos rusas suenan con seis canales; un programa que no lo conoce nunca escribe FE ni FF como registro, así que sigue sonando por el primero. Los dos chips usan el reparto de F9 y se suman. Cada modelo lo lleva puesto o no, como la tarjeta de verdad, así que el Pentagon puede tenerlo y el 128K no. Se le puede poner a todos los modelos con AY en los puertos del 128K (128K, +2, +2A, +3, +3e, Pentagon) y en los 48K con la interfaz AY; no en el Timex 2068, cuyo AY va en otros puertos. F1 muestra «AY ×2». Los snapshots .SZX guardan el segundo chip en un bloque propio («AY2»; los demás emuladores se lo saltan) y al cargarlos le ponen el TurboSound a su modelo; los .Z80 y .SNA no pueden guardarlo y el segundo chip empieza a cero.
- **TurboSound FM** («TurboSound FM» en las opciones de cada modelo, o `tsfm=` con la lista de modelos; solo con el TurboSound puesto): la tarjeta posterior de NedoPC, con dos Yamaha YM2203 en lugar de dos AY. Cada YM2203 lleva dentro un AY (el SSG, que emula el mismo AY de siempre) y tres canales FM de cuatro operadores, así que las músicas TFM (TFM Music Maker, los reproductores PT3 + FM) tienen doce canales. Byte de control escrito en 0xFFFD: `11111FSC`, donde C elige el chip (1 el primero, como en el TurboSound), S = 0 hace que leer 0xFFFD dé el estado del FM en lugar del registro del AY y F = 1 apaga el FM; el reset deja el primer chip, lectura del AY y el FM apagado, así que un programa que no lo conoce solo oye los AY. Los registros 0 a 15 van al AY; del 0x10 en adelante, al FM. El núcleo FM es [ymfm](https://github.com/aaronsgiles/ymfm) (Aaron Giles, BSD-3-Clause), el que usa MAME, con el reloj del AY; un portador FM al máximo suena más o menos como un canal del AY, y va al centro (el YM2203 es mono). No se emulan los temporizadores del FM ni el indicador de ocupado (los reproductores no los usan). Gasta CPU: con seis canales FM sonando, emular un cuadro tarda un 70 % más en el PC, así que en una Pi Zero o una Pi 1 puede no dar abasto. F1 muestra «TS FM». Los snapshots .SZX guardan los registros del FM en un bloque propio («TSFM»), detrás del «AY2».
- **Sonido de la carga**: como en el Spectrum real, la señal de la cinta llega al altavoz y se oyen el tono guía y los datos. Solo se oye en la carga a velocidad real: en la rápida el emulador va a toda velocidad y se silencia, y en la instantánea no hay señal. Se desactiva con `tapesound=0`.

- **General Sound** («General Sound» en «Periféricos», o `gs=` con la memoria: `128`, `512`, `1024` o `2048`; por defecto no): la tarjeta de X-Trade (1997), con su propio **Z80 a 12 MHz**, su ROM (`roms/gs.rom`, la 1.05a de ZEsarUX; otra con `romgs=`) y cuatro canales de 8 bits con volumen; toca módulos MOD y efectos que le manda el programa (muchos juegos y demos rusos). Va en **cualquier modelo**, como una tarjeta del bus: puertos 0xBB (órdenes y estado) y 0xB3 (datos), y 0x33 con el bit 7 la reinicia. La memoria: 128 KB la de fábrica, 512 KB con el módulo de X-Trade (la más común) y 1 o 2 MB como la ZX Multisound; su firmware la cuenta al arrancar, y con 2 MB tarda unos 8 segundos en estar lista. Los canales 1 y 2 van a la izquierda y el 3 y el 4 a la derecha. Gasta CPU (su Z80 hace unas tres veces y media el trabajo del Spectrum; en el PC, un cuadro tarda algo más del doble), así que **de momento solo está en la versión de 64 bits** (Pi 3, 4 y 5); en las demás la opción no sale. No va en los snapshots.
- **Soundrive** («Soundrive» en las opciones de cada modelo —F7, el modelo, ESPACIO—, con «Puertos del Soundrive» para el modo; o `soundrive=` con la lista de modelos y `sdmode=1` o `2`; por defecto no): la tarjeta rusa de cuatro DAC de 8 bits, como cuatro Covox, en estéreo: los canales A y B van a la izquierda y el C y el D a la derecha. Se usaba para música de samples y en demos. Era una tarjeta para los clones rusos, así que va en los **Pentagon y el Scorpion** (en los de Sinclair, Velesoft cuenta que solo algunos puertos sirven, porque los del AY y el 7FFD no están decodificados del todo); si hace falta, se añaden más modelos. En los demás no sale la opción. Es la 1.05, con sus dos modos (en la tarjeta, un interruptor): el **modo 1** usa los puertos de la Soundrive original, **0F, 1F, 4F y 5F** (A, B, C y D; la tarjeta mira A0 = 1 y A5 = 0, y A4 y A6 eligen el DAC), y el **modo 2**, los **F1, F3, F9 y FB** (mira A0 = 1 y A2 = 0, y A1 y A3 eligen el DAC). En el modo 2, el FB es también el del Covox del Pentagon: si están los dos puestos, suenan los dos. Como en la tarjeta, mira pocas líneas, así que otros puertos le escriben también (en el modo 1, el DD del Covox del Scorpion; en el modo 2, el E3 de la divMMC o el B3 del General Sound). Los puertos solo se escriben (el 1F del Kempston y del Beta 128 se leen, no chocan; con TR-DOS puesta, el 1F es del Beta). El reset no borra los DAC. En los .SZX va en un bloque nuestro, `SDRV`.
- **SpecDrum** («SpecDrum» en las opciones de cada modelo, o `specdrum=` con la lista de modelos; por defecto no): la caja de ritmos de Cheetah, un DAC de 8 bits (un ZN428) en el **puerto DF**, solo de escritura, que suena a los dos lados. La usaba su propio programa de ritmos, con sus juegos de sonidos en cinta. Se enchufaba en los Spectrum de Sinclair, así que va en los **de Sinclair (16K a +3e) y el TC2048**, como Fuse; si hace falta, se añaden más modelos. En los demás no sale la opción. Como Fuse, solo se mira la parte baja del puerto; no choca con el ratón Kempston, que lee el DF. En el modo 1 del Soundrive, el DF también es su canal D. El reset no borra el DAC. En los .SZX va en el bloque `DRUM`, el de Fuse.

## MIDI Out del 128K

El 128K, el 128K español, el +2, el +2A, el +3 y el +3e tienen un conector RS232/MIDI que manda MIDI (solo de salida). La señal es el bit 2 del puerto de E/S del AY (el registro 14) y la ROM y los programas mandan cada byte por programa, bit a bit, a 31250 baudios (8N1). Lo usa el `PLAY` del BASIC 128 con la orden `Y` (el canal MIDI: `PLAY "Y1cde"` toca en el AY y manda las notas al canal 1), y programas como el ZX MIDI Player.

El emulador mira esa línea con su t-state exacto, saca los bytes como un receptor serie y los manda fuera de la Pi. Se elige en «Salida MIDI» de «Periféricos» (o `midi=`; por defecto no), solo en esos modelos y en el SAM Coupé (en los demás sale en gris), y se aplica al reiniciar la Pi:

- **USB** (`midi=usb`): al primer aparato USB MIDI que se enchufe, un sintetizador o un interfaz USB-MIDI (se puede enchufar con el emulador en marcha). Se mandan los mensajes enteros (con el «running status» completado).
- **Serie por el GPIO14** (`midi=gpio14`, pin 8; en todas las Pi): el puerto serie a 31250 baudios. Sin registro por el puerto serie, que usa ese pin.
- **Serie por el GPIO8** (`midi=gpio8`, pin 24; solo en la Pi 4 y la 5, que tienen más puertos serie): deja el GPIO14 para el registro. No con el teclado del +3, que usa el GPIO8.

Para la salida serie hace falta un conector MIDI (DIN de 5 patillas, hembra) y dos resistencias, como pide la especificación MIDI para 3,3 V: del pin del GPIO, una de **10 Ω** a la patilla **5** del DIN; de **3,3 V** (pin 1 o 17), una de **33 Ω** a la patilla **4**; y la patilla **2** a masa. La tabla de los GPIO está en [03_gpio_es.md](03_gpio_es.md).

El **SAM Coupé** tiene un MIDI de verdad, por su propio puerto (FD): cada byte tarda 320 µs y avisa con una interrupción al acabar. Lo que manda sale por el mismo sitio.

## Issue 2/3 y velocidad

- **Issue 2/3**:
  - en los 16K/48K de placa Issue 2, el bit EAR que se lee del puerto 0xFE se activa tanto con el bit EAR (4) como con el MIC (3) del último OUT. En las Issue 3 y posteriores, solo con el EAR;
  - algunos programas antiguos, escritos para placas Issue 2, solo leen bien el teclado en ese modo;
  - por defecto es Issue 3. Se cambia con `issue=2` o en la configuración (F1, C, página 1, «Opciones del modelo»), y solo afecta a los modelos 16K y 48K;
  - los snapshots .Z80 guardan y recuperan este ajuste.
- **Velocidad**:
  - F10 alterna entre x1, x2, x4 y x10;
  - a más de x1 se emulan varios cuadros por cada cuadro de la pantalla y el sonido se silencia;
  - x10 equivale a un Z80 a 35 MHz. Que se alcance depende de la Raspberry: en las Pi 3/4 debería sobrar potencia, y en una Zero quizá no llegue.
