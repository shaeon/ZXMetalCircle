# Cambios de ZXMetalCircle

Todos los cambios de cada versión, de la más reciente a la más antigua. Cada versión nueva añade aquí su entrada.

Leyenda: **Nuevo**, **Cambiado**, **Corregido**, **Quitado**. "Probado" dice dónde se ha comprobado: en el PC (el núcleo del emulador), en QEMU (una Pi Zero emulada en 32 bits o una Pi 3 en 64 bits) o en una Pi real.

Las versiones 0.1 a 0.58 se hicieron entre el 10 y el 13 de octubre de 2026; este historial se reconstruyó después a partir de las notas de desarrollo, así que no lleva fecha por versión.

## Sin publicar

- Interno (Timex, paso T0b): **líneas de 512 píxeles** para el modo de 64 columnas de los Timex. La imagen sigue siendo de 384 × 304 (menús, F8 y lo demás no cambian); las líneas de 512 van aparte (`widelines.h`), con una marca por línea, y `CVideo::Render` las usa cuando la imagen está preparada para ellas (`SetWideMode`): sin scanlines, el framebuffer pasa al doble de ancho y de alto (un píxel normal ocupa 2 × 2 y uno de 512, 1 × 2); con aumentos pares, cada píxel de 512 ocupa la mitad; con aumentos impares se usa el fraccionario. El núcleo 1 copia también las líneas marcadas. De paso, el camino ×2 duplica cada píxel con una escritura y las líneas sin scanlines ya no calculan la versión oscura. Para verlo y medirlo sin los Timex: `test512=1` (rayas de prueba arriba del papel) y `bench=1`, que ahora mide también la imagen (normal, preparada y con 96 y 192 líneas de 512). Nada cambia en los modelos que hay.
- Interno (Timex, paso T0a): la memoria va por **trozos de 8 KB** en cada acceso (`CMemory::Read`, `Write`, `IsContendedAddr`, `IsContendedPort`, `MapChunk`), porque los Timex paginan de 8 KB en 8 KB. La paginación de los Spectrum se sigue calculando por páginas de 16 KB, que son dos trozos seguidos. Nada cambia por fuera (43 huellas iguales); `memchunk_test` nuevo. Hay que medirlo con `bench=1`.
- **Cambiado**: **ENTER en «Modelo»** de la configuración va directamente a los modelos de su marca (ESC vuelve a la configuración) y el **0** lleva a las marcas; ENTER en «Marca» abre las marcas, como F7. En F7 y en ese selector, en los modelos, 0 vuelve a las marcas (como ESC en F7), y la línea de abajo lo dice. El **ZX81** pasa a ser el último de Sinclair (F7, 1, 5) en lugar de una línea propia. Guías 05, 06 y 12. Probado en QEMU (Pi 3).
- **Cambiado**: **la ROM de cada modelo pasa a sus opciones** (F1, C, página 1, «Opciones del modelo»), como primera línea, y la página 8 se queda con las de los periféricos (Interface 1, esxDOS y la flash de la Spectranet) y pasa a llamarse **«ROMs de periféricos»**. Así no crece con cada modelo nuevo y todo lo de una máquina está en un sitio. Las opciones de `cmdline.txt` no cambian.
- **Nuevo**: **«Marca»** en la página 1, encima de «Modelo»: la del modelo elegido (Sinclair, Amstrad, Microdigital, Investrónica). Con izquierda y derecha pasa a la siguiente marca con su primer modelo; «Modelo» se mueve solo entre los de su marca (el ZX81, con los de Sinclair). ENTER en cualquiera de las dos abre el selector de F7.
- **Nuevo**: **«Versión de la ROM» del +2A y del +3**: 4.1 inglés, 4.0 inglés o **española** (`plus2aver=`, `plus3ver=`; por defecto la 4.1 en el +2A y la 4.0 en el +3, como hasta ahora). Las ROMs van en `roms/plus3-41.rom`, `plus3-40.rom` y `plus3-es.rom` (la española, de ZEsarUX); si falta la de la versión por defecto se usan `plus2a.rom` y `plus3.rom`, los nombres de antes, así que una SD antigua sigue funcionando.
- **Cambiado**: **«Acelerar disquetes»** pasa de «Cintas y grabación» a las opciones del +3 y del +3e. Con eso todos los modelos tienen opciones propias; solo el ZX81 sale «sin opciones».
- **Cambiado**: si el modelo elegido no arrancó porque le faltaba la ROM, al elegirle en sus opciones una ROM (o una versión) que sí está, se pasa a él. El aviso de una ROM cambiada dice de qué modelo es y, en el +2A y el +3, qué versión («ROM +3: española»).
- **Cambiado**: «Cambios en el navegador», que no cabía, pasa a llamarse «Cambios desde la Pi». `roms/LEEME.txt` ya no dice que F7 se salta los modelos sin ROM (ahora salen con «(falta la ROM)»).
- Pruebas: `modelopts_test` nuevo (marca, modelo y opciones de cada modelo). Guías 05 y 12, `cmdline.hlp`, `roms/LEEME.txt` y README actualizados. Probado en QEMU (Pi 3), también con una SD sin los ficheros nuevos.
- **Nuevo**: **Inves Spectrum+** (Investrónica, 1986), el 48K español hecho con un chip de Texas Instruments (TAHC10) en lugar de la ULA. F7, familia Investrónica, o `model=inves`; su ROM, `roms/inves.rom` (de ZEsarUX; opción «ROM Inves» en la página 8, `rominves=`). Se emula lo que lo distingue, con las medidas de imd.guru y lo que hacen ZEsarUX y pico-spec-inves: sin contención; reloj de 3 546 900 Hz, 228 × 311 t-states, interrupción de 36 t-states 212 antes de la pantalla y el borde de arriba tomado del final del cuadro; RAM debajo de la ROM (se escribe en 0000-3FFF); RAM al encender con FF y 00 alternos; el OUT al puerto 254 con AND de la RAM de la dirección del puerto; altavoz con XOR de MIC; puerto 254 como un Issue 3 y sin bus flotante; Kempston con A5 = 0; FF escrito en I:R en cada interrupción. En sus opciones del modelo, **«Error de brillo»** (`invesbright=1`, apagado por defecto): el píxel azul que sale en una celda negra con brillo a la derecha de una sin brillo, con la regla aproximada de ZEsarUX. Los snapshots se graban como 48K y uno de 48K se carga en el Inves si es el modelo puesto; el bloque 0x33 de los TZX lo reconoce (0x1E).
- **Corregido**: **`model=128kes` en `cmdline.txt` daba «model=128kes no válido» al arrancar** (y la lista de modelos de la configuración no lo tenía): las dos listas eran fijas. Ahora salen del registro de modelos, así que ya no hay que acordarse de ellas al añadir uno.
- **Cambiado**: «Importar a esxDOS» (antes «Importar a esxDOS desde», que no cabía) pasa de «ROMs y carpetas» a «Periféricos», debajo de «divMMC con esxDOS»; así «ROMs y carpetas» se queda en 12 opciones con el Inves. Y en las páginas de la configuración en las que no caben las líneas de estado («* se aplica al reiniciar la Pi», «Hay cambios sin guardar», «No se usa con lo elegido ahora») cada una en su sitio, salen solo las que hay, una tras otra, en lugar de montarse sobre el pie; las páginas de 11 opciones o menos se ven igual que antes.
- Pruebas: `inves_test` nuevo (26 comprobaciones) y tres huellas nuevas del `golden_test` (43, las 40 de antes iguales); el Inves en `models_test`. Guías 05, 06 y 12, `README`, `cmdline.hlp` y `roms/LEEME.txt` (con la procedencia y el CRC32 de las ROMs sacadas de ZEsarUX) actualizados. Probado en QEMU (Pi 3).
- **Cambiado**: **opciones del modelo** en la configuración: en la página 1, bajo «Modelo», la línea **«Opciones del modelo»** («ENTER: 48K») abre una pantalla con las opciones que solo tiene ese modelo, y ESC vuelve. Así la página 1 se queda con lo de todos (idioma, modelo, velocidad, ULAplus) y hay sitio para las de los modelos nuevos. 16K y 48K: teclado Issue 2/3, efecto nieve y negro puro (que estaba en la página 2); 128K, 128K español y +2: efecto nieve; TK90X y TK95: ULA, ROM e idioma de la ROM; +3e: idioma y disco duro al inicio. Los modelos sin opciones (+2A, +3, ZX81) dejan la línea en gris con «sin opciones». No es una página más: RePág y AvPág no llegan; G y R funcionan igual. Las opciones de `cmdline.txt` no cambian. Guías 05, 07 y 11 actualizadas. Probado en QEMU (Pi 3), también en inglés.
- **Cambiado**: **el estado de la ayuda (F1), reorganizado** para que quepan los nombres largos de los modelos nuevos («ZX Spectrum 128K español» no cabía con la velocidad). «Modelo:» va solo, con el nombre entero; «Joystick:» solo con los joysticks (si son dos y no caben, con los nombres cortos «Cursor» y «QAOP»); la velocidad y los cuadros por segundo pasan delante de la carga («Vel. x1  50.02 c/s  Carga: instantánea»); los disquetes (y el disco duro del +3e), los microdrives o el casete real van en una línea propia, que solo sale si los hay (antes iban detrás de la carga y en el +3e no cabían); y el borde y las scanlines pasan a la pantalla Sistema, que es configuración y no estado. Con una cinta y disquetes son diez líneas, las que caben. Comprobado que cabe en los cuatro idiomas con todos los modelos, joysticks y modos de carga. Guía 06 actualizada. Probado en QEMU (Pi 3).
- **Cambiado**: **la hora lleva los segundos** en todas partes (F1, pantalla Sistema, navegador de ficheros y de la cinta), para ver que el emulador sigue vivo. En la pantalla Sistema, «(internet)» pasa a «(NTP)» para que quepa.
- **Nuevo**: **ZX Spectrum 128K español** (Investrónica, 1985), el primer Spectrum 128, hecho para España un año antes que el inglés: mismo hardware y tiempos que el 128K, con sus ROMs (arranca en el BASIC de 128K sin menú, editor de pantalla completa, mensajes en castellano, la Ñ y la peseta, `EDIT`, `RENUM`, `DELETE`...). F7, familia Sinclair («128K ES»), o `model=128kes`; su ROM, `roms/128es.rom` (opción «ROM 128K español» en la página 7, `rom128es=`), sacada de ZEsarUX. Tiene la nieve y la lectura de 0x7FFD del 128K. Los snapshots se graban como 128K (ningún formato lo distingue) y uno de 128K se carga en el español si es el modelo puesto; el bloque 0x33 de los TZX lo reconoce. En F7, si un nombre de modelo no cabe con «(falta la ROM)», sale sin «ZX ». Pruebas: tres huellas nuevas (40) sin cambiar las 37 de antes, y el modelo en `models_test`, `snow_test` y `state_test`. Guía 12, `cmdline.hlp` y `roms/LEEME.txt` actualizados. Probado en QEMU (Pi 3).
- **Corregido**: **G en la configuración decía «No se ha podido guardar cmdline.txt» sin decir por qué** (lo vio un usuario en una Pi 500 arrancando desde un lector USB). Ahora lo dice en pocas palabras: «La tarjeta está protegida», «No se puede escribir en la SD» (casi siempre, el interruptor de bloqueo del adaptador o del lector), «La SD está llena» o el número de error, que se apunta también en el registro. Si `cmdline.txt` es de solo lectura (copiado de un ZIP, marcado en Windows...) se le quita el atributo y se graba, porque es lo que se ha pedido; lo mismo con `cmdline.bak`. Y ya no dice «Guardado» si falla al cerrar el fichero, que es cuando FatFs escribe de verdad. Probado en QEMU (Pi 3) arrancando desde un disco USB sin microSD: normal, con `cmdline.txt` de solo lectura y con el disco protegido contra escritura.
- **Cambiado**: **F7 elige el modelo por familias**, para que quepan los Spectrum que faltan (Inves, 128K español, Timex, Pentagon, Scorpion): primero la familia (Sinclair, Amstrad, Microdigital y el ZX81), con sus modelos al lado en verde («+N» si no caben), y luego el modelo, con el actual marcado y «(falta la ROM)» en rojo en los que no la tienen. Arriba, el modelo de ahora. Con números son dos pulsaciones (F7, 1, 2 es el 48K); una familia de un solo modelo lo elige directamente; ESC en los modelos vuelve a las familias. **ENTER en «Modelo» de la configuración abre lo mismo** (antes, la lista de todos los valores); las flechas siguen pasando de un modelo al siguiente. Sale del registro de modelos, que tiene ahora el nombre corto de cada uno y el de cada familia. Guías 06 y 12 actualizadas. Probado en QEMU (Pi 3).
- **Nuevo**: **registro de la WiFi** para ver dónde se queda cuando no conecta: **«Registro WiFi»** (página 7) o `wifilog=1` en `cmdline.txt`. Desde el siguiente arranque se apunta en `SD:/wifi-diag.txt` (se añade a lo que haya, hasta 4 MB) cada intento de conexión, los cortes con su motivo, la contraseña rechazada y el estado que se ve en F1, con los segundos desde el arranque; con «detallado» (`wifilog=2`), también todo lo que hace wpa_supplicant por dentro. Apunta también lo que dice el chip WiFi: por qué falla un intento de conexión (el controlador de Circle no se lo cuenta a wpa_supplicant, que solo ve «Association request to the driver failed») y cada evento de su firmware con su estado y su motivo (el código que manda el router al desconectar). Para ello `build.sh` engancha los mensajes de wpa_supplicant, el `print` del controlador del chip y sus eventos (`tools/circle/wpa_zxmc_debug.c`); a la consola siguen yendo los mismos. Guías 05 y 10 y `cmdline.hlp` actualizados.
- **Interno**: **primer paso de la capa de máquinas**: `CMachine` (`src/machinebase.h`) es lo que el kernel necesita de cualquier máquina (emular un cuadro, la imagen, el sonido, el reset y la memoria). `CSpectrum` la implementa (marcada `final`, para que sus propias llamadas sigan siendo directas) y el kernel la usa a través de `m_pMachine` en esas 42 llamadas; lo que es solo del Spectrum (cinta, disquete, periféricos...) sigue igual y se separará en los pasos siguientes. Sin cambios para el usuario: las 37 huellas de referencia coinciden.
- **Cambiado**: **«Acelerar disquetes»** (antes «Acelerar discos», página 3) **se puede cambiar con cualquier modelo**: al cargar un .DSK se pasa al +3, así que conviene poder dejarlo puesto antes (sin disquetera no hace nada). Y los textos del disquete del +3 dicen **«disquete»** en vez de «disco», que podía confundirse con el disco duro: las unidades («Disquete A:», «Disquete B:»), F1 («Disq. A:… B:…»), Alt+F y Alt+E, «Disquetes expulsados», «disquete nuevo», «no es un disquete .DSK válido», al grabarlos y al elegirlos (19 textos, también en inglés y portugués). El disco duro del +3e sigue siendo «disco duro». Guías 05 y 06 actualizadas.
- **Compilación**: **la zona del kernel pasa de 4 a 8 MB** (`--kernel-max-size 8` del configure de circle-stdlib), para tener margen con las máquinas nuevas de la reestructuración (el kernel ocupa ahora un 33 %). Solo quita 4 MB al heap. `build.sh` rehace las bibliotecas de Circle si se compilaron con otro tamaño (las compilaciones incrementales de antes no necesitan `LIMPIO=1`), y el aviso de tamaño mira los 8 MB. Guía 01 actualizada.
- **Pruebas**: **pruebas de referencia** (`test/host/golden_test.cpp`), la red de seguridad para la reestructuración en una capa de máquinas. En el 16K, 48K, 128K, +2, +2A, +3, +3e, TK90X (ULA de 50 y 60 Hz y Ferranti) y TK95 se arranca, se pulsan unas teclas y se ejecuta el programa de `bench=1`; además, una cinta a velocidad real y en modo rápido en el 48K, un `SAVE` en el disco del +3 (y el .DSK que queda) y un snapshot con ULAplus. De cada prueba sale una huella de la pantalla, la RAM, el sonido de todos los cuadros, los registros del Z80, los t-states y los puertos de paginación: 37 huellas que tienen que coincidir con `test/host/golden/huellas.txt` (la Action las comprueba en cada subida; `--grabar` las rehace cuando un cambio de la emulación es a propósito). El programa de `bench=1` pasa a `src/benchprog.h` para usarlo en los dos sitios.
- **Nuevo**: **`bench=1`, medir la velocidad de la emulación** al arrancar, para comparar versiones antes y después de la reestructuración en una capa de máquinas. Ejecuta siempre el mismo programa, propio y sin ficheros (copia la ROM a la pantalla, 4.096 OUT al borde, los atributos, el AY, la paginación del 128 y operaciones con IX, sin interrupciones), en el 48K, el 128K y el +3: 50 cuadros para empezar y 500 medidos, a su velocidad normal y viéndose en pantalla (unos 35 s). Solo se cronometra la emulación de cada cuadro (`RunFrame`). Sale abajo («48K 4,1 ms  128K 4,9 ms  +3 5,3 ms») y se añade a `SD:/medida.txt` con la versión, la Pi, 32 o 64 bits, los MHz y la temperatura (media, mínimo y máximo de cada modelo). `cmdline.hlp` actualizado.
- **Corregido**: **las descargas de ZXDB salían casi siempre con «Red: reintentando (2 de 3)...»** y funcionaban al segundo intento. Lo que se recibía de un paquete y no se había leído se guardaba aparte para la siguiente lectura, pero era común a todas las conexiones y solo se vaciaba si el socket nuevo estaba en otra dirección de memoria; el nuevo suele ocupar la misma que el anterior, así que lo que sobraba de la petición anterior (la búsqueda, una redirección o el aviso de cierre de TLS) llegaba al principio de la siguiente y su conexión segura fallaba. Ahora es de cada transporte y se vacía al cerrar la conexión. Venía de antes de los reintentos (sin ellos, esa descarga fallaba a la primera de vez en cuando); los reintentos lo hacían visible. Afecta a ZXDB, los pokes, las actualizaciones y las descargas de la web.
- **Corregido**: **la imagen cambiaba de tamaño un momento** con el borde en «no» o «estándar» al descargar y cargar algo desde el menú (ZXDB): mientras el menú está abierto se usa el borde completo, y el aviso de red («Red: reintentando...») que salía justo después de cerrarlo se pintaba aún con ese borde, con la imagen más pequeña, hasta que el bucle principal volvía al del usuario. Ahora los avisos de red con el menú cerrado vuelven antes al borde elegido.
- **Nuevo**: **la lista de «Red WiFi» busca las redes de alrededor** y las ordena de más a menos señal, con la señal en color (buena, regular, mala), si tiene clave, es abierta o ya está guardada, y la conectada con `*`; debajo, las guardadas que no se ven («sin señal»), «Otra red (oculta)...» y «Buscar otra vez». La conectada lleva la señal que mide el chip en ese momento, como la pantalla Sistema, aunque la búsqueda no la vea. Una red abierta se guarda al elegirla; una con clave pide la contraseña. Con la WiFi en marcha se lo pide a wpa_supplicant (`build.sh` añade tres funciones más a `main_circle.cpp`, y en una compilación incremental cambia las de la versión anterior); si la Pi arrancó por cable o sin red, arranca solo el chip WiFi y busca con él, sin reiniciar. Solo redes de 2,4 GHz. Las listas de elección pueden llevar partes en color. Guía 10 actualizada. Probado en QEMU (Pi 3) con redes de mentira; la búsqueda real, solo en una Pi.
- **Nuevo**: **elegir la red WiFi desde la Pi**, sin tocar la SD: configuración (Alt+F1), página 7 «Red y hora», **«Red WiFi»** (la red de ahora) y **«País WiFi»**. ENTER en «Red WiFi» abre la lista de redes guardadas (la conectada, con `*`) y **«Otra red (escribir su nombre)...»**: se escribe el nombre y la **contraseña, que se ve mientras se escribe** (TAB la oculta; vacía si la red es abierta; para los símbolos, además de los de los nombres de fichero, `* ? / : < > | \`), y después **«Reiniciar ahora»** o **«Más tarde»**. En una red guardada: **Conectar** (pasa a ser la primera), **Cambiar la contraseña** (empieza con la que tiene) u **Olvidar esta red**, con su contraseña arriba. Hasta 8 redes. El país (`country=`, el controlador de la WiFi lo exige) es al principio el del idioma. Todo va a `SD:/wpa_supplicant.conf`, conservando lo escrito a mano y dejando el anterior como `.bak`; nada se hace solo al arrancar. Si «Red» estaba en «cable» o «no», pasa a «automática». Con `net=auto`, la WiFi se usa si hay alguna red guardada (antes bastaba con que existiera el fichero). Las listas de elección pueden llevar ahora una línea de aviso bajo el título. Guías 05 y 10, `cmdline.hlp` y el ejemplo de la SD actualizados. Probado en QEMU (Pi 3): red nueva, contraseña no válida y válida, oculta con TAB, cambiar la contraseña, olvidar, el país y «Red» de «cable» a «automática» guardado al reiniciar; la conexión real, solo en una Pi.
- **Nuevo**: **en qué paso está la WiFi** mientras conecta, en lugar de solo «conectando...»: **buscando** la red (o «tus N redes»), **conectando** a ella, **conectada, esperando IP** o **la red rechaza la contraseña**; en la ayuda (F1), en la pantalla Sistema y en el registro. Lo de la contraseña sale además abajo en cuanto pasa, y si a los dos minutos no ha conectado sale una vez «WiFi sin conectar: mira F1 o reinicia» (José Luis Sánchez vio una Pi 400 que no conectó en media hora y sí al reiniciar). Para saberlo, `build.sh` añade una función a `main_circle.cpp` de wpa_supplicant (`tools/circle/wpa_zxmc_main.cpp`) y otra a `events.c`, llamada cuando falla la contraseña (`tools/circle/wpa_zxmc_events.c`). Sin redes guardadas, la ayuda dice «WiFi sin redes: Alt+F1, pág. 7». Solo se puede probar en una Pi real.
- **Corregido**: **descargas y búsquedas de ZXDB que fallaban a veces a la primera** y funcionaban al repetirlas. Ahora los fallos pasajeros se reintentan solos hasta tres veces en total, esperando 1 y 2 segundos, con «Red: reintentando (2 de 3)...» en pantalla: no poder conectar (DNS o WiFi), un corte, o el servidor ocupado (códigos 429 y 5xx; Spectrum Computing va detrás de Cloudflare). No se reintenta lo que no se arregla repitiendo: el fichero no existe (404), es demasiado grande o el certificado no vale. Vale para todo lo que usa el cliente HTTPS (ZXDB, pokes y actualizaciones). «El servidor no tiene ese fichero» sale ya solo con un 404; con el servidor ocupado, «El servidor de ficheros no responde ahora: prueba más tarde». Cada reintento y cada fallo quedan en el registro con su causa (código HTTP o error). Prueba nueva en la Action (`retry_test`).
- **Cambiado**: las tres opciones del casete real («Casete real», «Invertir casete» y «GPIO del casete») pasan de la página 7 de la configuración a la 6, «Periféricos»; la 7 se llama ahora «Red y hora» y deja sitio para las opciones de la WiFi. Las opciones de `cmdline.txt` no cambian (`ear=`, `earinvert=`, `earpin=`).
- **Corregido**: **registro Q del Z80 tras los prefijos DD y FD**. SCF y CCF ponen los bits 5 y 3 de F a partir de A, F y Q (lo que la instrucción anterior dejó en F); un prefijo DD o FD cuenta como una instrucción que no toca F y deja Q a 0, pero la CPU lo seguía tomando de la instrucción de antes del prefijo, así que un `DD 37` (SCF con prefijo) justo después de, por ejemplo, un CP daba esos dos bits mal. Arreglo de José Luis Sánchez en z80cpp. Prueba nueva en la Action (`z80_q_test`), que falla sin el arreglo.
- **Nuevo**: **pantalla Sistema** (F1 y luego **S**; con el teclado GPIO, la S con la ayuda abierta): el modelo de Pi y su RAM (y la libre), la CPU (MHz y temperatura, en rojo desde 80 °C), los avisos del firmware (**bajo voltaje** en rojo, **CPU frenada** en amarillo), la resolución y la frecuencia de la pantalla, el sonido, la versión y cuándo se compiló, el kernel (32 o 64 bits), Circle y el compilador, la tarjeta (tamaño y libre, o «SD (USB)»), la red con su IP, el nombre de la WiFi y su señal (buena, regular o mala, en dBm), el nombre en la red, la hora y la zona, el tiempo encendida y los teclados, ratones y mandos USB y el teclado GPIO. Para la WiFi, `build.sh` añade dos funciones al controlador de Circle (`tools/circle/ether4330_zxmc.c`). La primera vez que el firmware detecta bajo voltaje sale además un aviso abajo. La barra de la ayuda dice ahora «S Sistema   A Acerca de». Guía 06 actualizada. Probado en QEMU (Pi 3); la WiFi, la temperatura, los avisos y la frecuencia de la pantalla, solo en una Pi real.
- **Nuevo**: **fecha y hora** en la ayuda (F1, línea «Hora:», o «sin hora» mientras la Pi no la tiene), en el navegador de ficheros (a la derecha de la carpeta) y en el de la cinta (F3, segunda fila). Sin hora no se muestra ninguna. En el navegador de ficheros, abajo, el **tamaño y la fecha del fichero elegido** («49 KB   22/11/2026 23:26»), y la posición en la lista (si no cabe en una página) pasa a esa misma línea, a la derecha. Probado en QEMU (Pi 3) con una hora puesta a mano.
- **Nuevo**: **sensibilidad del ratón** (Kempston Mouse) en la configuración, página 4 (Teclado), de 10 % a 200 % en pasos de 10; `mousesens=` en `cmdline.txt`. Con los ratones de muchos DPI el puntero iba tan rápido que costaba manejar los programas; ahora el movimiento se multiplica por ese porcentaje, guardando lo que sobra para que despacio también avance. 100 % (por defecto) es como antes. Se aplica al momento; sale en gris si no hay ratón o si el Kempston es el del joystick. Prueba nueva en la Action (`mouse_sens_test`).
- **Cambiado**: **F8 con la ULAplus en uso** y el formato en .Z80 o .SNA, que no tienen sitio para su paleta (al cargar el snapshot, el juego salía con otros colores): ahora pregunta **Grabar en SZX (con la paleta)**, elegido al entrar, **Grabar en Z80/SNA igualmente** o **No grabar**. «En uso» quiere decir el modo de 64 colores activo o una paleta escrita desde el último reset. Con el formato en .SZX, o sin ULAplus, F8 graba como siempre, sin preguntar. Lo reportó un usuario; probado en QEMU: el .SZX vuelve con su paleta y el .Z80 sin ella.

## 1.12

- **Nuevo**: **efecto nieve del 16K, 48K, 128K y +2**, como en la máquina real. Si el registro I está entre 0x40 y 0x7F, el refresco de la memoria del Z80 choca con la lectura de la pantalla de la ULA: según en qué momento de los 8 t-states de la ULA caiga el final de la lectura de una instrucción, el primer par de bytes (imagen y atributo) se lee de otra fila del mismo bloque de 128 bytes (los 7 bits bajos salen de R: la nieve) o el segundo par repite el primero (el «doble efecto»). Tabla de fases de Weiv (2022), la misma que usa ESPectrum; R, el ya incrementado, como dice Weiv. No cuesta nada: solo se mira en las lecturas de instrucción con I en ese rango. Activado por defecto; `snow=0` o «Efecto nieve» en la configuración lo quitan. También en el **128K y el +2**: con I entre 0x40 y 0x7F (la pantalla que se ve) y con I entre 0xC0 y 0xFF si arriba hay una página lenta (impar): la fila equivocada sale del banco 1 o 3 (con la página 1 o 3) o del 5 o 7 (con la 5 o la 7), según la pantalla que se ve, como en ESPectrum; comprobado con Snow128N de Weiv. Los +2A/+3 y los clónicos no tienen nieve; el cuelgue que la nieve provoca en algunos 128K no se emula. Prueba nueva en la Action (`snow_test`).
- **Nuevo**: **arrancar desde un pincho USB sin tarjeta microSD**. Si no hay microSD, el primer disco USB hace de `SD:`, así que los ajustes, las ROMs, los juegos, `wpa_supplicant.conf` y el firmware de la WiFi se leen del pincho (antes arrancaba, porque el firmware de la Pi sí lee `cmdline.txt` del pincho, pero sin ficheros ni WiFi). Con microSD, todo como antes. Probado en QEMU (Pi 3) con y sin microSD y en una Zero 2 W arrancando desde un pincho. Gracias a Shaf Ali (@shaf) por avisar y probarlo.
- **Nuevo**: **pegar bloques en otra cinta**. Lo marcado con Copiar o Mover en el navegador de la cinta se guarda, así que se puede poner otra cinta y pegarlo en ella con F2 (abajo sale «Para copiar: 2 bloques de JUEGO.TAP»); entre cintas siempre es una copia. Si los formatos son distintos se convierte solo cuando no se pierde nada: de TAP a TZX, cada bloque pasa a ser uno estándar (0x10, 1 s de pausa); de TZX a TAP solo van los estándar, y si hay alguno más (turbo, tonos, CSW, textos...) no se pega nada y avisa «No caben en un TAP». Guía 06 actualizada y más casos en `tape_edit_test`. Probado en QEMU (Pi 3): cabecera y datos de un TAP pegados en un TZX, y un bloque turbo de un TZX rechazado al pegarlo en un TAP.
- **Nuevo**: **editar los bloques de una cinta** desde su navegador (F3). **F2** (modo extendido + 2 en el teclado GPIO) da **Copiar**, **Mover**, **Renombrar la cabecera...** y **Borrar...**; una cabecera y sus datos van juntos, y «Solo la cabecera, sin sus datos...» trabaja con ese bloque solo. Copiar y Mover marcan los bloques («Para copiar: bloques 1-2») y en el destino F2 da **Pegar delante de este** o **detrás de este** (nunca entre una cabecera y sus datos). Renombrar cambia el nombre de la cabecera (10 letras) y su suma de comprobación. Borrar pregunta, con «No» elegido. Los cambios se hacen en memoria (el título lleva `*`) y al salir del navegador con cambios pregunta: **Seguir editando** (elegido), **Guardar en** el mismo fichero (el original se queda como `nombre.tap.bak`), **Guardar como...** o **Descartar los cambios**; se guarda con un nombre temporal hasta el final, así que si falla el fichero sigue como estaba. Solo TAP y TZX sin saltos, bucles ni llamadas (0x23-0x28); ni CSW ni PZX. `filechanges=0` también lo quita. Guías 03 y 06 y `cmdline.hlp` actualizados. Prueba nueva en la Action (`tape_edit_test`). Probado en QEMU (Pi 3): copiar cabecera y datos al final, renombrar, marcar para mover, borrar un bloque, guardar en el mismo (comprobado el fichero, las sumas y el .bak igual al original), guardar como «EDIT (2).TAP» saliendo con ENTER (la cinta queda en el bloque elegido), descartar, y una TZX con un salto, que no se deja editar.
- **Nuevo**: **copiar y mover desde el navegador de ficheros** de la Pi. F2 > **Copiar** (o **Mover**) marca el fichero, que se ve abajo («Para copiar: ...»); en la carpeta de destino, F2 > **Pegar aquí** (u **Olvidar**). Si ya hay uno con ese nombre, pregunta: no copiarlo (elegido al entrar), copiarlo como «nombre (2)» o sustituir el que hay; en su misma carpeta, la copia sale directamente como «nombre (2)». Mover es inmediato (también carpetas); copiar va a trozos, con una barra de progreso y ESC para cancelar, se escribe con un nombre temporal hasta el final (si se cancela o falla, no queda nada a medias), mira antes que quepa y conserva la fecha del original. **La página web tiene ahora «copiar»** junto a «mover», y se pega igual; si ya existe, la copia sale como «nombre (2)», y mientras copia la emulación sigue. Guías 03 y 06 y `cmdline.hlp` actualizados. Prueba nueva `test/host/filecopy` (con el FatFs de Circle; no va en la Action). Probado en QEMU (Pi 3): copiar en la misma carpeta, mover a otra, la pregunta al pegar con «Sustituir», copiar un fichero de 40 MB con la barra y cancelar otro sin dejar el temporal. La copia desde la web no se ha podido probar (QEMU no tiene red).
- **Nuevo**: **renombrar, borrar y crear carpetas desde el navegador de ficheros** de la Pi (Alt+F5, o F1 y ENTER), como en la página web. **F2** (modo extendido + 2 en el teclado GPIO) abre la lista: **Renombrar...**, **Borrar...** y **Nueva carpeta...**. Borrar siempre pregunta, con «No» elegido al entrar, y las carpetas solo se borran vacías. Las mismas comprobaciones que la web: lo del sistema no se toca mientras esté protegido (`webprotect`) y lo que está en uso tampoco. No funciona en TNFS ni al elegir para una unidad. Opción nueva **«Cambios en el navegador»** (página 8, `filechanges=0` para quitarlo). Para escribir los nombres, la línea de texto admite ahora minúsculas, mayúsculas (Mayúsculas o CAPS SHIFT + letra), los símbolos de las teclas del Spectrum (Ctrl o SYMBOL SHIFT: `( ) _ - . , + = ! @ # $ % & ' [ ]`), mover el cursor, Inicio, Fin, BORRAR y SUPR; las demás líneas de texto (pokes, ZXDB, Alt+V) siguen como estaban. Guías 03 y 06 y `cmdline.hlp` actualizados. Probado en QEMU (Pi 3): renombrar con mayúsculas y paréntesis, nombre no válido, crear y borrar una carpeta, «No» al borrar, carpeta protegida.
- **Nuevo**: los **pokes se buscan en ZXDB** cuando el juego no tiene .pok en la SD. Con Alt+C, si hay red, el emulador pregunta a ZXInfo de qué juego es el fichero cargado por su huella (SHA-512, `/v5/filecheck`) o, si se descargó con el buscador de ZXDB del navegador, por su ficha; con la ficha (`/v5/entries`) saca la ruta de su .pok y lo descarga de Spectrum Computing a `pokes/<juego>.pok`, así que la próxima vez ya está, también sin red. Se intenta una vez por juego. Línea nueva en la lista, **Buscar pokes en ZXDB...**: busca por el título, para los ficheros que ZXDB no reconoce, y descarga el .pok del juego elegido. Los pokes vienen siempre de ZXDB: el emulador no lleva ni aloja ninguno. Guía 06 actualizada. Prueba nueva en la Action (`zxinfo_pok_test`): lo que se pide a ZXInfo y cómo se lee la respuesta, con un cliente de mentira. Probado en QEMU (Pi 3) sin red (la línea nueva y el aviso «Sin red»); falta probar la búsqueda real en una Pi con red.
- **Nuevo**: **pokes y trucos**. **Alt+C** (o P en la ayuda de F1) abre la lista de trucos del juego cargado, sacados de su fichero **.POK** (el formato de los pokes de ZXDB y The Tipshop), que se busca solo en la carpeta `pokes` de la SD por el nombre del juego (`pokes/<juego>.pok` o, como en la colección de ZXDB, `pokes/<inicial>/<juego>.pok`); si no está, «Abrir un .pok...» abre el navegador en `pokes`, y un .pok elegido en el navegador también abre la lista. Cada truco se aplica y se quita al momento con su tecla o ENTER (`[x]`), y al quitarlo la memoria vuelve a como estaba (el original del .POK o, si no lo trae, lo que había). Los de valor 256 preguntan el número. Los pokes con banco (128K) van a esa página aunque no esté paginada, con la dirección dentro de la página (en ESPeccy se escriben fuera de ella, uno de los motivos por los que allí fallan algunos). **Alt+O** (o «POKE a mano...» en la lista): un POKE escrito a mano, `35136 0` o en hexadecimal `8940H C9H`, varios seguidos, que se queda en la lista para poder quitarlo. Con el teclado GPIO, modo extendido + SYMBOL SHIFT + C y + O. Al cargar otro juego se vacía. Con un reset, si el juego era un snapshot (o ya no está su cinta, disco o cartucho), ya no hay juego, como al encender; si sigue puesto, sus trucos quedan en la lista sin aplicar. Guías 03 y 06 actualizadas. Prueba nueva en la Action (`pok_test`), que en el PC lee también los 3.683 .pok de la colección de ZXDB sin fallos. Probado en QEMU (Pi 3): .POK encontrado por el nombre de la cinta, trucos puestos y quitados (comprobado con PEEK), valor preguntado, POKE a mano y .pok abierto desde el navegador.
- **Cambiado**: el progreso de la importación a la tarjeta de esxDOS dice solo los ficheros («esxDOS: importando 12 de 40...»): con ficheros pequeños, los MB salían «0 de 0 MB».
- **Cambiado**: **esxDOS 0.9.0** (Papaya Dezign, 18/11/2026) en lugar de la 0.8.9: nombres largos, comandos del sistema en `SYS/BIN`, órdenes nuevas en el BASIC (COPY, MOVE, NEW, FORMAT, OPEN #…), `.df`, `.mount`, `.trkplay`, `.fm`, `.vi` y más, y varios arreglos del manejo de FAT. Al actualizar, la tarjeta `hdd/esxdos.img` se pone al día sola: si su `SYS/ESXDOS.SYS` no es el de esta versión, el emulador copia el sistema (SYS y BIN, sin tocar `SYS/CONFIG`) desde la copia de referencia nueva `roms/esxdos` a `esxdos_i`, y entra en la tarjeta antes de arrancar esxDOS; la ROM 0.9.0 no arranca con el sistema de la 0.8.9. No se hace si se ha elegido otra ROM de esxDOS. El `RTC.SYS` de ZXMetalCircle sirve igual (la 0.9.0 lo carga en otra dirección, y no depende de ella). En `third_party/esxdos` van también, para más adelante, las ROMs de la divIDE y del Timex TC/TS2068 y el manual en inglés.
- **Corregido**: con dos teclados USB a la vez (por ejemplo, el de la Pi 400 y otro enchufado, directamente o por un hub), el informe de uno soltaba las teclas que se tenían pulsadas en el otro. Muchos teclados repiten su estado cada poco aunque no se pulse nada, así que en el que se usaba las teclas se soltaban y volvían solas: los menús iban a saltos al mantener una tecla y en los juegos (Aquaplane, por ejemplo) el movimiento no era continuo. Ahora se juntan las teclas de todos los teclados, y al desenchufar uno solo se sueltan las suyas. Venía desde la 1.00. Lo encontró José Luis Sánchez. Prueba nueva en la Action (`multikbd_test`).

## 1.11

- **Corregido**: en las listas de ROMs de la página 8, la ROM de por defecto salía dos veces (por ejemplo, `plus2a.rom` como primera opción y otra vez en la lista). Ahora sale solo la primera. Un `romplus2a=plus2a.rom` guardado así se lee como la de por defecto. Además, en «ROM de esxDOS» ya no salen las ROMs del Interface 1 ni las del Multiface (que también son de 8 KB), y en «ROM Interface 1», ni las de esxDOS ni las del Multiface. Probado en QEMU (Pi 3).
- **Cambiado**: también salen por orden alfabético «Idioma ROM del TK» (con «automático» primero, y se vuelve a ordenar al cambiar el idioma del menú: en inglés, Basque, Catalan, Czech...), «Disco duro al inicio» («ninguno» primero) e «Importar a esxDOS desde» (`esxdos_i` primero y «no» al final). Probado en QEMU (Pi 3).
- **Cambiado**: en la página 8 de la configuración (ROMs y carpetas), las listas de ROMs salen por orden alfabético, con «la incluida» (o la de por defecto) siempre la primera. Antes salían en el orden en que estaban en la carpeta `roms` de la SD. Probado en QEMU (Pi 3).
- **Nuevo**: «Horario de verano» tiene tres valores: **automático** (el europeo, de finales de marzo a finales de octubre, como el antiguo «sí»), **sí** (siempre una hora más, para zonas con otro calendario) y **no**. En `cmdline.txt`: `dst=1` sigue siendo el automático, así que no cambia nada para quien ya lo tenía; `dst=on`, siempre; `dst=0`, nunca (también valen `auto` y `off`). Se aplica al momento. Guías 05 y 10 actualizadas.
- **Cambiado**: la lista de idiomas (configuración, página 1) sale siempre por orden alfabético del nombre, sin tener en cuenta las tildes: English, Español, Português (BR), Português (PT). Antes salía el español primero y los demás en el orden en que estaban en la carpeta `locales` de la SD. Probado en QEMU (Pi 3).
- **Cambiado**: más opciones de la configuración se aplican al momento, sin reiniciar la Pi (ya no llevan `*`). **Las ROMs** del 16K/48K, 128K, +2, +2A, +3, +3e, Interface 1 y esxDOS, y el idioma del +3e: se carga la nueva y, si el Spectrum la está usando, se reinicia el Spectrum con ella (como ya pasaba con las del TK); si no, se usa al cambiar de modelo o al conectar el periférico. Antes, aunque se cambiara la ROM, al conectar la divMMC o el Interface 1 se seguía cargando la de cmdline.txt hasta reiniciar. También el disco duro al inicio (se monta ya), la zona horaria y el horario de verano, «Comprobar HTTPS» e «Invertir casete». La flash de la Spectranet sigue necesitando reiniciar, porque después de la primera vez la Spectranet usa su copia guardada. Guía 05 actualizada. Probado en QEMU (Pi 3): ROM del 48K cambiada a una del TK90X y el +3e de español a inglés, con el Spectrum reiniciándose con la nueva.
- **Cambiado**: en la configuración, ENTER abre la lista de valores en todas las opciones de más de dos valores (antes, solo en las de más de cuatro). Por ejemplo, en «Idioma» ENTER pasaba al siguiente; ahora sale la lista para elegir. En las de sí/no, ENTER sigue cambiando al otro valor, y las flechas siguen pasando de uno en uno en todas.
- **Nuevo**: en las listas de hasta 36 opciones, cada una se elige con la tecla que sale delante: 1-9, el **0** para la décima y de la **A** a la **Z** para las siguientes. Por ejemplo, el ZX81 con el 0 en la lista de modelos (F7), «Actualización» con el 0 en la lista de páginas de la configuración o «valenciano» con la H en el idioma de la ROM del TK. Antes solo se podía con 1-9 y en las listas de hasta 14. Con Alt pulsada no elige nada. Las listas de más de 36 (por ejemplo, un ZIP con muchos ficheros) siguen solo con los cursores. Probado en QEMU (Pi 3).
- **Nuevo**: en la configuración se cambia de página también con los cursores. Desde la primera opción, arriba sube al título (sale con la barra y `<` `>` a los lados); izquierda y derecha pasan de página como RePág y AvPág (de la última a la primera y al revés) y la barra se queda en el título; ENTER abre la lista de las diez páginas para ir directamente a una (ESC vuelve a la misma); abajo vuelve a la primera opción. Guía 05 actualizada. Probado en QEMU (Pi 3).
- **Cambiado**: la ayuda de F1 queda más clara. Quitadas las líneas de Alt+U y del volumen, que ya están en la lista de todas las teclas (T). Debajo de las teclas, tras una línea en blanco, van en amarillo las de esta pantalla: ENTER (cintas / ficheros), C (configuración), U (unidades) y T (todas las teclas). El estado (de Modelo a Red) va pegado abajo, con una línea libre encima de la barra, que ahora solo lleva «ESC volver» y, a la derecha, «A Acerca del proyecto». En la lista de teclas, el volumen se escribe «Alt+ +» y «Alt+ -», como las demás combinaciones.
- **Cambiado**: Alt+V se llama ahora «Pulsar teclas simultáneas» en la ayuda (F1 y la lista de teclas) y en su ventana, en vez de «Varias teclas a la vez» y «Pulsar varias teclas a la vez».
- **Nuevo**: carga de snapshots **.SP**, el formato del emulador «Spectrum» de Pedro Gimeno y de VgaSpec, desde el navegador, la web, TNFS o un ZIP. Admite los de 16K y 48K y la variante que lleva su propia ROM de 16K delante de la RAM (longitud y dirección 0), que se mete como cartucho del Interface 2 (sale «.SP (ROM)» como nombre del cartucho). Se ignoran los bits del estado que no son de las interrupciones (IM 0 invertido de la versión 0.99e, interrupción pendiente y fase del parpadeo). Respecto a ESPectrum, que también los carga: allí no se admiten los de 16K y la comprobación de la firma no funciona. Grabar con F8 un .SP con ROM no guarda la ROM, igual que con cualquier cartucho. Prueba nueva en la Action (`sp_test`). Probado en el PC.
- **Nuevo**: **ZX81**, con el emulador ZX81+ de Paul Farrow (http://www.fruitcake.plus.com), incluido con su permiso en `roms/zx81.rom` (versión 3.13, la misma que llevan la Next y ESPectrum). Es un cartucho del Interface 2 que solo funciona en el 128K: en F7, la última línea, «ZX81 (emulador de Paul Farrow)», pasa al 128K si hace falta, pone el cartucho y sale el menú de la ROM. Los programas **.P** se cargan desde el navegador, la web o un ZIP: como en ESPectrum, se elige «32K RAM», se escribe `PAUSE 5000` y durante la pausa se copia el programa en 16393 (unos 6 segundos). F11 o elegir un modelo en F7 vuelve al Spectrum. Opción nueva «Teclado del ZX81» (`zx81kbd=`, página 4): el del ZX81 original (por defecto) o el de la ROM, parecido al del 128; Alt+K enseña las teclas del ZX81. Guía 12 y `roms/LEEME.txt` actualizados. Prueba nueva en la Action (`zx81_test`): se escribe un programa, se guarda como .P, se carga en otro Spectrum y RUN lo ejecuta, con los dos teclados.
- **Corregido**: con la Spectranet activada, los snapshots (.z80, .sna, .szx) no funcionaban bien: al cargarlos, el Spectrum se reinicia y la Spectranet se queda paginada para arrancar su firmware, pero el snapshot sigue donde estaba, así que sus llamadas a la ROM caían en la de la Spectranet. Por ejemplo, *Ant Attack* se quedaba en «READY WHEN YOU ARE» sin hacer caso a las teclas, o paraba con «3 Subscript wrong». Ahora la Spectranet se despagina al cargar un snapshot, como el Multiface. Prueba nueva en la Action (`snapshot_snet_test`).
- **Corregido**: las líneas de ayuda de abajo del navegador de ficheros y de la ayuda de teclado (Alt+K) salían en gris; ahora en amarillo, como en las demás pantallas.
- **Corregido**: dos avisos del análisis estático (cppcheck), que nos pasó José Luis Sánchez: el cliente TNFS ya no llama a `memcpy` con un puntero nulo en las peticiones sin datos (desmontar), y el navegador de ficheros comprueba que hay una `/` antes de subir a la carpeta de arriba. Ninguno fallaba en la práctica. El tercer aviso (`pPEM` en `webserver.cpp`) es un falso positivo: se borra la memoria aunque no se haya podido leer el fichero, y eso es correcto.
- **Corregido**: grabar en un cartucho de microdrive que se había cargado de un **.MDR** (SAVE, ERASE, el Multiface…) estropeaba el sector siguiente. El emulador ponía los sectores del .MDR con huecos de solo 10 bytes, pero el Interface 1, al grabar un registro, deja tras la cabecera unos 57 bytes de hueco; el registro nuevo pisaba la cabecera del sector siguiente y ese sector desaparecía (con lo que tuviera). Ahora los .MDR se colocan como los deja FORMAT, en sectores de 792 bytes (como los cartuchos en blanco de JSpeccy). Una vuelta de un cartucho de 254 sectores tarda unos 9,7 s en vez de 7,1. Los .MDV que se grabaron antes a partir de un .MDR conservan los huecos cortos.
- **Corregido**: los cartuchos de microdrive se guardaban siempre como **.MDV**, aunque fueran de Sinclair: al comprobar si cabían en un .MDR, se exigía que los bloques fueran idénticos, y el Interface 1 escribe unos bytes de relleno tras cada bloque (y FORMAT deja un resto al dar la vuelta la cinta) que nunca se leen. Por eso un `juego.mdr` en el que se grababa algo acababa en un `juego.mdv` nuevo, y el `.mdr` se quedaba como estaba. Ahora la comprobación mira solo lo que lee el Interface 1, así que los cartuchos nuevos y los .MDR se guardan como **.MDR** (se pueden abrir en Fuse); el CP/M de LEC y otros formatos propios siguen yendo a .MDV. Si un .MDR de verdad no cabe, sale el aviso «no cabe en .MDR, grabado en …». También se guardaba vacío el registro del sector que pisa FORMAT al dar la vuelta la cinta, que queda algo más lejos de su cabecera. Prueba nueva en la Action (`mdr_format_test`): FORMAT y SAVE desde BASIC, el Multiface One grabando en un cartucho nuevo con format+, y SAVE y ERASE en un .MDR sin perder sectores ni ficheros.
- **Corregido**: el disco de **Vindicators** (+3, Domark) se quedaba en negro en el +3 (y en el +3e acababa reiniciando en modo 48K). Su cargador maneja el controlador de disco directamente: tras un RECALIBRATE pide un SEEK en cuanto ve la pista 0, y repite el SEEK mientras el controlador no dice que ha llegado. Con el controlador emulado, la cabeza se quedaba atrás (en la pista 1 cuando el controlador creía estar en la 5), así que se cargaban datos de otras pistas y el juego arrancaba con la memoria vacía. Tres arreglos en `third_party/mame/upd765.cpp`: un SEEK repetido ya no corta el paso en curso (antes se perdía el paso pero se contaba), el SEEK que llega mientras termina un RECALIBRATE ya en la pista 0 parte del 0, y un SEEK nuevo sustituye a la interrupción pendiente que nadie había consultado. +3DOS hace lo mismo que antes (guardar, CAT y cargar dan el mismo resultado). Prueba nueva en la Action (`seek_test`), que falla con el código de antes; probado también arrancando el disco en el PC hasta la primera fase del juego.
- **ZX81 como modelo de arranque**: «Modelo» (página 1 de la configuración, y `model=zx81` en `cmdline.txt`) tiene ahora ZX81: la Pi arranca directamente en el ZX81 de Paul Farrow (en el 128K). Elegirlo con F7 o salir de él también cambia el modelo de la configuración, como con los demás modelos.
- **Corregido**: `zx81.rom` salía entre las ROMs del 16K/48K (mide 16 KB), y elegida ahí dejaba la pantalla en negro: no es una ROM de Spectrum. Ya no sale, y si ya estaba elegida se usa la ROM incluida.
- **Volumen**: «Volumen» en la página 2 de la configuración (Imagen y sonido), de 0 a 100 % de 10 en 10, y `volume=` en `cmdline.txt`. En marcha, **Alt+ +** y **Alt+ -** lo suben y lo bajan (también con el + y el - del teclado numérico) y **Alt+0** silencia y lo devuelve; sale en la línea del sonido de la ayuda (F1). Va en todas las salidas (HDMI, jack y USB), porque se aplica a las muestras antes de mandarlas; el 100 % es el nivel de siempre. «Oír la carga» pasa a la página 3 (Cintas y grabación), debajo de «Carga de cintas».
- **Ayuda (F1) en dos partes**: la ayuda corta tiene solo las teclas de todos los días (F1 a F12, Pausa, Alt+U y el volumen), una por línea, y debajo el estado como antes. Con **T** se abre la lista de **todas las teclas**, en tres páginas por temas (Cintas y unidades; Máquina y periféricos; Imagen, sonido y otros), una tecla por línea; RePág/AvPág cambian de página y ESC vuelve a la ayuda. Antes todas las teclas iban en la misma pantalla, dos o tres por línea, y ya no cabía ninguna más. La lista sale de la tabla de teclas (`KeyBindings`), que ahora lleva el grupo de cada una. Traducida al inglés y al portugués.
- **Compilación (GitHub Actions)**: las acciones pasan a las primeras versiones que usan Node.js 24 (`actions/checkout@v5`, `actions/upload-artifact@v6`, `softprops/action-gh-release@v3`, `docker/login-action@v4` y `docker/build-push-action@v7`). Así desaparece el aviso de que Node.js 20 está obsoleto; las opciones que usamos siguen igual en las versiones nuevas.
- **Compilación**: `build.sh` ya no recompila todo cada vez: conserva lo compilado de cada modelo y solo recompila lo que ha cambiado (y lo que usa una cabecera tocada). `LIMPIO=1 ./build.sh` compila desde cero. QEMU tiene su propia carpeta, porque compila con otra definición. La Action no cambia.

## 1.10

- **Nuevo**: buscar y descargar programas de ZXDB desde el propio emulador, sin la página web. En el navegador de ficheros, con red, la línea «Buscar en internet (ZXDB)» al principio de la raíz, o F3 desde cualquier carpeta: se escribe el título (ZXInfo lo encuentra aunque sea en mayúsculas y con espacios en lugar de guiones), sale la lista de resultados (título, año, editora y formato) y el elegido se descarga a `descargas` y se carga. La búsqueda y la descarga son las mismas de la web, en la misma tarea de red.
- **Corregido**: las cintas TZX con los bloques obsoletos 0x34 (información de emulación) o 0x40 (instantánea), de las revisiones del formato hasta la 1.13, no se cargaban: esos bloques no siguen la regla de extensión del formato, se medían mal y el resto de la cinta se perdía. Ahora se saltan, también en la carga instantánea. Revisado el reproductor contra la especificación (<https://worldofspectrum.net/TZXformat.html>), que se cita ahora en el README; lo demás ya la seguía. Comparado también con la cinta de JSpeccy: no le falta nada. Prueba nueva en la Action (`tzx_blocks_test`).
- **Compilación**: la Action compila dentro de una imagen Docker con todo el entorno ya instalado (`docker/Dockerfile`, la sube a GHCR la Action «Docker»), en lugar de instalar los paquetes de Ubuntu y descargar el Arm GNU Toolchain en cada ejecución. Ya no falla cuando esos servidores no responden. La misma imagen sirve para compilar en casa (guía 01, «Compilar con Docker»).
- **Corregido**: algunas multicargas no pasaban de la primera parte, como *Shadow of the Beast* (Gremlin). Un bloque sin pausa seguido de una parada (un bloque «parar la cinta», el «parar si es un 48K» en un 48K o una selección), aunque haya bloques informativos en medio, se quedaba sin el flanco final: el último pulso no se cerraba, el cargador no llegaba a leer la suma de comprobación, daba el bloque por fallido y lo volvía a pedir sin hacer caso a los niveles. Ahora se da el flanco final, como al terminar la cinta. Prueba nueva en la Action (`tape_stop_test`).
- **Web**: el campo del buscador de ZXDB y el de «Nueva carpeta» ya no se estiran hasta el final de la línea en el ordenador: crecen como mucho hasta un ancho cómodo, con el botón justo detrás. En el móvil siguen ocupando casi todo el ancho.
- **Corregido**: un aviso largo podía dejar restos («basura») a los lados del siguiente, por ejemplo al pulsar Pausa o abrir el menú mientras se veía: el aviso se pintaba sobre la imagen del Spectrum, y esa imagen es la que se congela como fondo. Ahora se guardan solo las líneas que van a ocupar el aviso y el panel de Alt+D, se pintan, se muestra la imagen y se reponen esas líneas: la imagen del Spectrum queda siempre limpia, y el coste es mínimo (unos 10 KB por cuadro con un aviso a la vista, en lugar de copiar la imagen entera).
- **Corregido**: ULAplus volvía a fallar con los programas que cargan la paleta con `OTIR`, desde el arreglo de los puertos de la 1.09: solo respondían 0xBF3B y 0xFF3B exactos, y `OTIR` va bajando la parte alta del puerto (0xFE3B, 0xFD3B…), así que solo llegaba la primera entrada. Ahora se miran A15, A14 y A7-A0, sin A13-A8, como en el núcleo FPGA ToK'ra de Rodolfo Guerra; los puertos del reloj de esxDOS siguen fuera (A15 = 0). La misma regla para escribir, leer y la contención. `ulaplus_ports_test` comprueba la carga de las 64 entradas.
- **Corregido**: en los TK90X y TK95 con la ULA de Microdigital (50 y 60 Hz), una raya negra abajo a la derecha del borde: con el papel desplazado, esa esquina cae después del final del cuadro, y el cálculo le daba la vuelta al cuadro y no la pintaba nunca. Prueba nueva en la Action (`border_test`): todo el borde se pinta en todos los modelos.
- **Web en el móvil**: cada fila muestra el nombre (cortado con «…» si no cabe), el tamaño y un **⋮** que despliega las acciones; en pantallas anchas siguen en la fila. Los formularios de arriba se ajustan al ancho del móvil. Funciona sin JavaScript; con él, solo queda un menú abierto y un toque fuera lo cierra.
- **Corregido**: el artefacto que deja la Action (el que se descarga desde la pestaña *Actions*) era un zip dentro de otro zip. Ahora se sube la carpeta de la tarjeta, y GitHub la descarga en un solo zip. El paquete de las releases ya estaba bien y no cambia.
- **Corregido**: los puertos de ULAplus (0xBF3B y 0xFF3B) tienen ahora la contención de los de la ULA, aunque sean impares, porque los atiende la propia ULA (aviso de José Luis Sánchez). Un `OUT` a 0xFF3B en la zona contenida tarda como uno a 0xFE, no como uno a cualquier puerto impar. Con ULAplus desactivado no cambia nada. Comprobado en `ulaplus_ports_test`.
- **Web, ZIP**: pulsar el nombre de un ZIP muestra su contenido, y pulsar un fichero de dentro lo carga directamente, sin elegirlo en la pantalla de la Pi (el emulador acepta `SD:/ruta/pack.zip|dentro/juego.tap`). Los ficheros de más de 4 MB, que el servidor web no puede enviar, muestran «más de 4 MB» en lugar de «descargar».
- **Nuevo**: opción «Ficheros del sistema» (`webprotect=`, página 9): con «sin proteger» (`0`) se pueden renombrar, mover, sustituir y borrar desde la web también los ficheros del sistema (por ejemplo, para subir un kernel), pidiendo confirmación en cada operación y al subir o pegar en la raíz o en una carpeta del sistema. Por defecto, «protegidos». Solo se cambia en la Pi, no desde la web; lo que está en uso sigue protegido siempre.
- **Web, gestor de ficheros** (segunda parte): pulsar el nombre de un fichero lo **carga** en el Spectrum, como en el navegador de la Pi (un disco duro pide confirmación, porque reinicia el Spectrum); los que no se pueden cargar salen sin enlace. Cada fila tiene **descargar, renombrar, mover, sustituir y borrar**, también en las carpetas (renombrar, mover y borrar si están vacías). **Mover** es «cortar y pegar»: «mover» lo marca y «Pegar aquí» lo deja en la carpeta en la que estés. Lo protegido y lo que está en uso solo muestran «descargar» y una etiqueta. Guía 10 actualizada.
- **Web, protecciones** (primera parte del nuevo gestor de ficheros): desde la web ya no se puede borrar, sobrescribir, renombrar ni mover lo que usa el emulador (un disco del +3, un microdrive, el disco duro montado, o la cinta si los SAVE van a la SD) ni lo del sistema: los ficheros del arranque de la raíz (kernels, firmware, `config.txt`, `cmdline.txt`…), las carpetas del emulador (`roms`, `saves`, `snaps`… cuyo contenido sí es libre) y todo lo de `overlays`, `firmware`, `certs`, `locales` y `update`. Antes, una subida sobrescribía cualquier fichero, también esos. Las subidas se escriben en un temporal y solo al terminar sustituyen al que había. Todo lo que cambia algo lleva un código de seguridad, para que una página de fuera no pueda hacerlo con un enlace escondido. En el servidor: renombrar (`/ren`), mover (`/mv`), sustituir (subir con `r=`) y borrar carpetas vacías; la página los usará en la parte siguiente. Prueba `webfiles_test` (37 comprobaciones) en la Action.
- **Nuevo**: portugués de Portugal y de Brasil, por separado: `pt.json` (`lang=pt`, «Português (PT)») es el de Portugal, y `pt-BR.json` (`lang=pt-br`, «Português (BR)») el de Brasil, que antes era `pt.json`. **Quien tuviera `lang=pt` pasa a ver el de Portugal**: para el de Brasil, elegir «Português (BR)» en la configuración o poner `lang=pt-br`. El de Portugal está hecho a partir del de Brasil con los términos de Portugal (ficheiro, guardar, comando, rato, ligar, ecrã, saltar, ejectar, «A descarregar…»), tomando como referencia la traducción de RetroArch, y revisado por un hablante nativo de Portugal. Con el idioma automático, la ROM del TK sale en portugués con los dos.
- **Corregido**: el aviso de las 8 unidades ocupadas no cabía en la barra; ahora es "8 unidades ocupadas (Alt+M las vacía)".

## 1.09

- **Corregido**: el buscador de ZXDB de la web no funcionaba: la API v3 de ZXInfo dejó de funcionar (responde con un error 502). Ahora usa la v5, donde el texto va en la ruta (`/v5/search/<texto>`) y la respuesta tiene la misma forma; la descarga desde Spectrum Computing no cambia. El texto se codifica como trozo de ruta (también la `/`). Prueba en vivo `test/host/zxinfo_live.cpp` (necesita red; fuera de la Action): busca y descarga con el mismo código que el emulador.
- **Corregido**: con ULAplus activado (como viene por defecto), al salir del navegador de esxDOS (la NMI) con ESC la pantalla se quedaba en negro. El emulador tomaba como de ULAplus cualquier puerto con A2 = 0, y esxDOS, al salir, escribe en los puertos de su reloj (0x7C3B, 0x7D3B) justo después de apagar ULAplus, lo que lo volvía a encender con la paleta sin preparar; también los de la divMMC (0xE3, 0xEB) podían encenderlo al leer la tarjeta. Ahora ULAplus solo responde a sus puertos, 0xBF3B y 0xFF3B, como en Fuse. Prueba nueva en la Action (`ulaplus_ports_test`), que falla con el código de antes; los programas de ULAplus siguen funcionando.
- **Cambiado**: si el buscador de ZXDB de la web falla porque el servidor de ZXInfo no responde (errores 500 y siguientes), lo dice así: "ZXInfo no responde ahora: prueba más tarde", en lugar de un error genérico.

## 1.08

- **Cambiado**: "Mando del jugador 2" ya no sale en gris cuando el jugador 2 no tiene joystick, igual que la del jugador 1. Hay jugador 2 si tiene joystick o si se le elige un mando concreto; sin joystick, ese mando sirve con un perfil de teclas (juegos de dos jugadores con teclas). Con "automático" y sin joystick, todo sigue como antes: no hay jugador 2.
- **Corregido**: con dos mandos del mismo modelo, en "Mando del jugador" de la página 5 no se podía elegir el segundo (los dos tenían el mismo código). Ahora el segundo lleva su número (`045e:028e#2`), por orden de conexión. Pruebas `padsettings_test` (nueva, en la Action) y `padassign_test`.
- **Nuevo**: alias de los mandos, con la A en "Botones del mando" (`joysticks/VVVV-PPPP/alias.txt`, por modelo): se ve en lugar de "Mando 1 (045E:028E)" en la página 5, al elegir mando, en esa pantalla y en Alt+D; los mandos iguales lo comparten, con su número ("XBOX 2").
- **Cambiado**: "Buscar al arrancar" busca en segundo plano, en una tarea aparte: el Spectrum sigue funcionando mientras se espera a GitHub (antes se quedaba parado unos segundos, a veces en mitad del arranque, con la pantalla a medio hacer), y el resultado se dice cuando llega. "Buscar actualización" en la página 10 sigue esperando, con sus avisos, porque ahí el menú está abierto.
- **Corregido**: el aviso "Ratón conectado (inactivo con joystick Kempston)" no cabía en pantalla; ahora es "Ratón: inactivo con joystick Kempston".
- **Corregido**: con "Buscar al arrancar", se veía que buscaba pero no el resultado si ya se tenía la última versión o si GitHub no respondía (solo avisaba de una versión nueva). Ahora dice siempre el resultado.
- **Cambiado**: por la web se pueden subir hasta 32 MB de una vez (antes 8), como los ZIP que abre el emulador. Las descargas de ZXDB admiten ficheros de hasta 16 MB, tanto lo que llega como lo que se guarda descomprimido; antes el límite real eran 4 MB (lo que llegaba) y 2 MB (lo descomprimido). La memoria solo se usa mientras dura la subida o la descarga.
- **Nuevo**: en la configuración, ENTER en una opción de más de 4 valores (modelo, idioma de la ROM del TK, joysticks de los jugadores, zona horaria, GPIO del casete) abre la lista entera, con el valor puesto marcado; al elegir se vuelve a la configuración con ese valor, aplicado como con las flechas, y ESC vuelve sin cambiarlo. En las de joystick, la lista no ofrece el del otro jugador. Las flechas siguen pasando de uno en uno, y en las opciones de pocos valores ENTER sigue pasando al siguiente.
- **Corregido**: en la pantalla "Botones del mando", al pulsar un botón del mando no se marcaba su fila ni salía cuál era, ni se cerraba la pantalla al desconectar el mando: la comprobación estaba en una parte del bucle principal que no se ejecuta con el menú abierto. Probado en QEMU con una pulsación simulada.
- **Cambiado**: botones del mando por defecto. **Start** abre la configuración (como Alt+F1) y **Select** (Back en los de Xbox) el navegador de ficheros; antes, Start abría la ayuda y Select cambiaba el joystick (ahora, F4 o un botón con la acción `joystick`). En los menús, **L y R** (LB y RB; en los genéricos, los botones 5 y 6) cambian de página, como RePág y AvPág. En los perfiles, acciones nuevas `ayuda` (antes `menu`, que sigue valiendo), `configuracion` y `ficheros`.
- **Nuevo**: para saber qué número o nombre tiene cada botón de un mando (en los genéricos no se ve), **Alt+D** muestra una línea por mando conectado con los botones que se pulsan, a qué jugador va y hacia dónde va el stick, y la pantalla "Botones del mando" dice abajo cuál se ha pulsado ("Has pulsado: Botón 5").
- **Cambiado**: `config.txt` arranca sin la pantalla de colores del firmware (`disable_splash=1`) y sin su espera antes de cargar el emulador (`boot_delay=0`). Trae preparados y comentados los modos HDMI a 50 Hz y 60 Hz (1080p y 720p), `hdmi_safe=1` para cuando no hay imagen, y la lista de filtros de escalado (sigue el 8, píxeles nítidos). Al actualizar desde el emulador, el `config.txt` de cada uno no se toca: el nuevo queda como `config.txt.nuevo`.
- **Nuevo**: joysticks y mandos, en la nueva página 5 de la configuración, "Joysticks y mandos" (las siguientes se renumeran: la de actualización pasa a ser la 10).
  - **Dos jugadores**, cada uno con su joystick (`joystick=` y el nuevo `joystick2=`). Solo se pueden elegir combinaciones que el Spectrum lea a la vez (no el mismo dos veces, ni Cursor con Sinclair 1). Cada puerto o juego de teclas lee al jugador que lo tiene, y la ayuda muestra los dos.
  - **Qué mando es de cada jugador** (`pad1=`, `pad2=`): automático o un mando concreto, guardado por fabricante y modelo. Los mandos de más (`padextra=`) se suman al jugador 1 o al 2, o solo sirven en los menús. La luz de jugador de los mandos que la tienen dice de quién es.
  - **Disparo con el teclado** (`kbdfire=`): por defecto, las dos teclas Windows, y los dos Ctrl son SYMBOL SHIFT; también el Ctrl derecho, como antes, o ninguna.
  - **Perfiles de los botones**, por modelo de mando y tipo de joystick, con varios con nombre por tipo, en `joysticks/VVVV-PPPP/`. Cada botón puede ser disparo, disparo 2, una dirección, cambiar de joystick, la ayuda, la configuración, el navegador de ficheros, una tecla del Spectrum (también con CAPS SHIFT o SYMBOL SHIFT) o una del emulador (F1-F12, Alt+F1, Alt+F5, Enter, Esc…). Sin perfil, el mapeo de siempre.
  - **Pantalla "Botones del mando"** (ENTER en la última fila de la página 5): al pulsar un botón se marca su fila; con las flechas y ENTER se elige su acción; N, R y SUPR crean, renombran y borran perfiles; G guarda y se aplica al momento.
  - Pruebas en la Action: `players_test` (dos jugadores), `padassign_test` (qué mando es de cada jugador) y `padprofile_test` (perfiles; los de por defecto dan lo mismo que el mapeo de antes, botón a botón). Probado en QEMU con un mando simulado; falta probarlo con mandos de verdad.
  - Guía `docs/04_usb_gamepads` rehecha; opciones nuevas en `docs/05_settings` y en la ayuda de `cmdline.txt`.
- **Cambiado**: la línea de texto del menú (Alt+V y el nombre de un perfil) muestra abajo la ayuda de cada pantalla.
- **Cambiado**: la página 4 de la configuración ("Teclado y mandos") se parte en dos: la 4, "Teclado" (F5 / Alt+F5, Recreated ZX, teclado por GPIO), y la 5 nueva, "Joysticks y mandos" (joystick, cursores del PC y disparo con el teclado). Las siguientes se renumeran: periféricos 6, red 7, ROMs 8, servidor web 9 y actualización 10 (el aviso de la ayuda dice "Alt+F1, pág. 10").
- **Nuevo**: opción "Disparo con teclado" (`kbdfire=`): por defecto, **las dos teclas Windows** son el disparo del joystick y **los dos Ctrl son SYMBOL SHIFT**, que es lo que más se pedía; con `rctrl`, el Ctrl derecho es el disparo como antes; con `none`, el teclado no dispara (sigue el 0 del teclado numérico). Como antes, la tecla solo dispara con un joystick elegido y los cursores manejándolo. Pruebas ampliadas en `keyboard_hold_test` (los tres valores, comprobando el bit de disparo del puerto Kempston).
- **Nuevo**: con el teclado real (GPIO o Recreated ZX) se consiguen las teclas del PC que faltaban. En modo extendido, Q y W hacen de F11 y F12 (como en ESPectrum; antes no había forma de quitar el cartucho con F11). Con CAPS SHIFT, en los menús y en modo extendido: 1 y 2 = Inicio y Fin, 3 y 4 = RePág y AvPág (antes no había RePág), 9 = Supr (vaciar una unidad). Escribiendo una IP en la configuración, SYMBOL SHIFT + M da el punto (antes no se podía escribir). La traducción pasa a `CZXKeyboard::TranslateGPIOKey`, con su prueba en la Action (`gpio_keys_test`). Tabla en `docs/03_gpio`.
- **Corregido**: en la página 9, "ENTER: instalar 1.07" no cabía en la columna de los valores (17 caracteres). Ahora dice "instalar la 1.07". Además, en toda la configuración, si el valor de la fila elegida no cabe, se desplaza poco a poco, como los nombres largos del selector y de las listas (probado en QEMU con un disco duro de nombre largo).

## 1.07

- **Nuevo**: carpeta `docs` con las guías de uso, cada una en inglés y en español (`_es`) y numeradas para enlazarlas fácilmente: `01_building` (compilar en Linux y Windows, también con WSL), `02_basic_and_tape` (escribir programas y grabarlos en cinta, con un "Hola, mundo" probado), `03_gpio` (los pines GPIO, antes `GPIO.md` en la raíz y solo en español) y `04_usb_gamepads` (mandos USB). Índice en `docs/README.md`, enlazado desde los dos README. La carpeta va también a la SD, para que funcionen los enlaces del README que lleva.
- **Cambiado**: el README explica qué es el emulador y las guías de uso pasan a `docs`: del README salen las secciones de uso a nueve guías nuevas (`05_settings`, `06_keyboard_and_mouse`, `07_files_and_tapes`, `08_disks`, `09_peripherals`, `10_network`, `11_picture_and_sound`, `12_models_and_roms`, `13_updating`); "Grabar con SAVE" se une a la 02, el teclado y los joysticks por GPIO y el casete real a la 03, y lo que el README decía de compilar y de los mandos USB, al final de la 01 y la 04. El README pasa de unas 1100 líneas a unas 235, con una tabla de las guías. Movido sin perder ninguna línea (comprobado) y con los enlaces corregidos (ninguno roto, también los que van a una sección).
- **Corregido** (actualización): buscar tardaba mucho sin decir nada. Ahora se consulta primero la redirección de `releases/latest` sin seguirla (una sola petición pequeña, sin el límite de la API) y la API queda de respaldo; antes se probaba la API y después se descargaba la página entera de la release (unos 160 KB). Mientras se conecta y se espera a GitHub, el aviso dice qué pasa y cuántos segundos lleva ("Buscando: esperando a GitHub (3 s)..."), y lo mismo en la descarga hasta que llegan datos. Los resultados se ven unos 6 s, y si no había nada que copiar lo dice: "Nada que cambiar: la SD ya tenía la 1.07".
- **Corregido**: con el menú abierto no se veían los avisos (salían al cerrarlo). Ahora se dibujan sobre el menú y su tiempo corre igual.
- **Corregido**: en la página 9, con la barra en una fila de acción, no funcionaban RePág, AvPág, G, R ni ESC.
- **Corregido**: el aviso de "Actualización a medias" al arrancar podía volver a salir vacío si otro mensaje lo tapaba.
- **Nuevo**: actualización desde las releases de GitHub, en la página 9 de la configuración ("Actualización"): buscar, descargar e instalar; volver a instalar un paquete guardado en `update/` (también una versión anterior); buscar al arrancar (`updboot=`, desactivado por defecto); cuántos paquetes se guardan (`updkeep=`) y qué hacer con los ficheros de configuración (`updconfig=`). Se comprueba todo el paquete antes de tocar nada, solo se copian los ficheros que cambian (con otro nombre y renombrando), los kernels al final, y `cmdline.txt`, `config.txt`, `excluir.txt`, `tnfs.txt` y la configuración de esxDOS no se sobrescriben (el nuevo queda como `.nuevo`, o el tuyo como `.bak`). Al terminar, la Pi se reinicia sola; si falla a medias, se ofrece reintentar y al arrancar se avisa (`update/EN_CURSO`). En la ayuda, si hay versión nueva, la última línea lo dice. La versión se consulta con la API de GitHub y, si no responde (límite de 60 consultas por hora), por la redirección de la página de la release. Instalador en `src/updater.cpp`, independiente de la Pi, con su prueba en la Action (`update_test`, 38 comprobaciones, también con el paquete real de la 1.06) y una prueba en vivo contra GitHub (`update_live`, fuera de la Action). Probado en QEMU: instalar desde un paquete guardado, cortar a mitad (aviso al arrancar), reintentar y reiniciar; la SD queda bien (configuración conservada, `.nuevo`, sin restos).
- **Corregido**: el cliente HTTPS no habría podido descargar de GitHub: sus respuestas traen más de 5 KB de cabeceras (el límite era 4 KB; ahora 16 KB), y la dirección firmada del fichero tiene unos 934 caracteres (el límite era 1 KB; ahora 4 KB). Además, progreso de la descarga y dirección final tras las redirecciones.
- **Cambiado**: las listas de elección admiten hasta 512 elementos y se desplazan (cursores, RePág/AvPág, Inicio y Fin), con la posición arriba a la derecha («23/100»); antes había 14 como mucho y los demás no aparecían. Los ZIP se abren con hasta 512 ficheros y 32 MB (antes 64 y 8 MB).
- **Cambiado**: la configuración admite filas de acción (se ejecutan con ENTER); en la fila elegida de una acción no salen las flechas `< >`.

## 1.06

- **Corregido**: al cambiar en la configuración "ROM del TK90X" o "Idioma ROM del TK" no pasaba nada hasta guardar y reiniciar la Pi, así que seguía saliendo la ROM de antes. Ahora se aplican al momento: se cargan las ROM nuevas y, si el modelo es un TK, se reinicia con ellas (si la ROM elegida no está en `roms/`, pasa al 48K con un aviso). Las ROM anteriores se liberan.
- **Corregido**: en la fila elegida de la configuración, cuando el valor es largo el `>` cae en el margen derecho y quedaba más bajo que la barra; ahora la barra llega hasta el borde del panel y lo cubre entero.
- Probado en QEMU: con el TK90X, pasar de la v3 a la v1 y luego a la v2 arranca cada vez con esa ROM sin reiniciar la Pi; la barra cubre el `>` de "conforme o idioma" (portugués) y de "Rodolfo Guerra v3".
- **Cambiado**: en el TK90X y el TK95, los bits 5 y 7 del puerto 254 dan lo que haya en el bus de datos, como en la máquina real (no están conectados): el byte que la ULA está leyendo de la memoria de vídeo, o 1 cuando no lee. Con el diodo de los TK90X brasileños, el bit 7 vale 0. Antes valían siempre 1. Prueba ampliada (`floatbus_test`, en la Action): borde, lectura de un atributo, con y sin diodo. La ROM v1 sigue saliendo en español sin diodo y en portugués con él, con las tres ULA.
- **Corregido**: un disco de 3" de una cara con unas pistas de más (Tomahawk, 45) pasaba a una unidad de 3,5" de 80 pistas y doble cara, y la pantalla de unidades decía "(unidad de 3,5")". Ahora la unidad es de 3,5" solo con dos caras o más de 50 pistas; si no, es de 3" de una cara con las pistas que tenga la imagen (como mínimo 42), así que esas pistas de más siguen siendo accesibles. Probado: diez discos (Tomahawk, el de 720K y ocho con protecciones) dan la misma pantalla que antes; en QEMU, Tomahawk ya no sale como de 3,5" y el de 720K sí.
- **Nuevo**: Alt+F1 abre directamente la configuración; con ESC se vuelve al Spectrum (desde la ayuda, F1 y C, ESC sigue volviendo a la ayuda). En la ayuda, la línea queda "F1/Alt Ayuda, cintas / configuración".
- **Cambiado**: la ROM del TK90X por defecto vuelve a ser la v3 de Rodolfo Guerra, la más compatible, de acuerdo con él. Nueva sección "Microdigital TK90X y TK95" en el README, con las ULA, las ROM, los idiomas y las mejoras de la v3.
- **Corregido**: en las listas de elección (el fichero de un ZIP, el modelo con F7…) los nombres largos se cortaban sin forma de verlos enteros. Ahora el de la opción elegida se desplaza poco a poco, como en el selector de ficheros, y los demás acaban en `>`; el número de la opción se queda fijo. Caben nombres de hasta 96 caracteres (antes se guardaban cortados a 47). Probado en QEMU con un ZIP con un nombre de 73 caracteres.
- **Cambiado**: ROM de los TK, con la ayuda de Rodolfo Guerra, que nos ha pasado las originales de la época. TK90X v1 (por defecto, la más difundida): una sola ROM con español y portugués, que elige al arrancar con el bit 7 del puerto 254; en los TK90X vendidos en Brasil un diodo lo pone a 0 (portugués), y sin él sale en español. TK90X v2 y TK95 (siempre v2): una ROM española y otra brasileña, que solo se diferencian en el byte 0x04BB. Las v2 y TK95 que teníamos eran las de ESPectrum, de Víctor Iborra, en las que Rodolfo Guerra rehabilitó la rutina del diodo para que funcionaran como la v1 (para ahorrar espacio en el ESP32) y se sustituyen por las originales; las brasileñas coinciden con las de MAME. La opción "Idioma ROM del TK" sirve ahora para todas: con las originales, portugués o español; con la v3, sus 17 idiomas.
- **Corregido**: en el TK90X el bit 7 del puerto 254 se ponía siempre a 0, lo que equivalía a tener el diodo: la v1 salía siempre en portugués. Ahora solo con el portugués elegido.
- Probado con PRINT y un error de variable: la v1 contesta "Ejecutado" / "Variable inexistente" sin diodo y "Executado" / "Variavel inexistente" con él; la v2 y el TK95 contestan "Ok" y "Variable inexiste" (española) o "Variavel inexiste" (brasileña), siempre igual.
- **Cambiado**: la zona de memoria reservada para el kernel pasa de 2 a 4 MB (`KERNEL_MAX_SIZE` de Circle, en `build.sh`), para tener margen con los modelos nuevos. Los kernels de la Pi 4 y la Pi 5 ya ocupaban el 96 % de los 2 MB; ahora andan por el 47-48 %. Es una opción prevista por Circle: cambia el mapa de memoria (las pilas, las tablas de páginas y el heap van detrás), así que `build.sh` recompila Circle entero. Probado en QEMU (Pi 3, 64 bits): Circle compilado con el límite nuevo, y el 128K carga una cinta, el +3 un disco y el TK90X arranca.
- **Nuevo**: la ULA de Microdigital de los TK90X y TK95, a 50 Hz (Uruguay, Argentina) y a 60 Hz (Brasil), con sus propios tiempos (de ESPectrum): reloj de unos 3,58 MHz, 228 T-states por línea, 312 o 262 líneas, el papel empieza 96 T-states después del principio de la línea, y su propia contención de E/S. Opción "ULA del TK" (`tkula=50|60|ferranti`, página 1; por defecto 50 Hz); al cambiarla con un TK en marcha, se reinicia con los tiempos nuevos.
- **Cambiado** (por dentro): el vídeo, la contención y el bus flotante ya no tienen escritos a mano los T-states del 48K; salen de la tabla de tiempos de cada modelo, con un campo nuevo (`nPaperCol`, la columna en la que empieza el papel). Es el primer paso para admitir más máquinas parecidas al Spectrum. Comprobado que el 48K, el 128K, el +2 y el +3 quedan idénticos: mismas pantallas, byte a byte, en el arranque, en la carga de Silent Shadow (real e instantánea), en el Timing Test y en tres discos del +3.
- Probado el TK90X con la ULA de Microdigital a 50 y 60 Hz: arranca y carga Silent Shadow (instantánea y real). Pendiente: el Timing Test de Patrik Rak se queda cargando en los TK, también con la ULA Ferranti, así que no es por la ULA nueva.
- **Nuevo**: modelos Microdigital TK90X y TK95 (F7, `model=tk90x` / `model=tk95`), por ahora con la ULA Ferranti: los tiempos del 48K, como los primeros TK90X de exportación a Uruguay y Argentina; en Uruguay se vendieron hasta el final de la producción. La ULA de Microdigital (50 y 60 Hz), con sus propios tiempos, vendrá después. Incluye las ROM del TK90X: las originales v1 y v2 de Microdigital y la v3 de Rodolfo Guerra en 17 idiomas, con su permiso; y la del TK95. Opciones nuevas en la configuración (página 1): "ROM del TK90X" (`tkrom=v3|v1|v2`) e "Idioma ROM del TK" (`tklang=`, "automático" sigue al idioma del menú: español, inglés o portugués). En el TK90X, el bit 7 del puerto 0xFE vale siempre 0, como en la máquina real. Agradecimiento a Rodolfo Guerra en "Acerca de" y en el README.
- Probado: el TK90X arranca con las cinco ROM probadas (v1, v2 y v3 en español, inglés y portugués) y el TK95 con la suya; Silent Shadow carga en el TK90X con la v3 y con la v1, en carga instantánea y real. En QEMU: F7 los muestra, el TK95 arranca, y con `lang=pt` el TK90X usa la v3 en portugués.
- **Nuevo**: menús y página web en portugués (de Brasil), `locales/pt.json`, con los 540 textos. Se elige en la configuración (Idioma: Português) o con `lang=pt`. Pensado para los usuarios de los TK90X y TK95, que vendrán después; así su opción de idioma de la ROM podrá seguir al del menú.
- **Cambiado**: F7 abre una lista con todos los modelos, con el actual marcado, y se elige con los cursores o con 1-9; los que no tienen su ROM salen con "(falta la ROM)" y no se pueden elegir. Alt+F7 pasa al siguiente modelo, como hacía antes F7. Es el primer paso para añadir más máquinas (TK90X, TK95, Timex) sin que el recorrido con F7 se haga largo.
- **Cambiado**: los valores se distinguen de las etiquetas por el color (verde claro, `COLOR_UI_VALUE`). En la configuración, las etiquetas van en blanco y los valores en verde (en gris si la opción no se usa con lo elegido), y en la fila seleccionada el valor va entre `<` y `>`, que es lo que se cambia con las flechas. En la pantalla de unidades, lo montado va en verde y "(vacío)" en gris. En las líneas de estado de la ayuda (F1), los rótulos siguen en cian y los valores van en verde; en los textos se marcan entre `|`, que FAT no admite en nombres de fichero.
- **Nuevo**: opción "Indicadores de unidad" (`indicators=`, página "Imagen y sonido" de la configuración; sí por defecto). Con "no" no se dibujan la D de la disquetera del +3, la H del disco duro, M1-M8 de los Microdrive ni el punto rojo de grabación. El icono del modo extendido del teclado por GPIO sale siempre, porque indica un estado del teclado.
- **Corregido**: en la configuración, "Negro puro (paleta 48K)" no cabía y se juntaba con su valor; ahora es "Negro puro (48K)".
- **Nuevo**: ficheros ZIP. Se cargan directamente desde el selector (F1) o la web. Si el ZIP tiene un solo fichero que se pueda cargar, se carga; si tiene varios, sale una lista para elegir. Las cintas, snapshots y cartuchos se cargan al vuelo, desde memoria. Los discos y Microdrive, que el programa puede escribir, se sacan a la carpeta `tmp` de la tarjeta (se crea si no existe); si ya están, se pregunta si usar el que hay o sobrescribirlo. Lector propio (`zipfile.cpp`) con el descompresor que ya teníamos; admite ZIP sin comprimir y con deflate, hasta 8 MB, y comprueba el CRC. Prueba nueva: `test/host/zip_test.cpp` (también en la Action).
- Probado en QEMU: un ZIP con dos discos y un texto muestra la lista con los dos discos; Tomahawk se saca a `tmp`, pasa al +3 y carga; al volver a elegirlo pregunta si usar el de `tmp` o sobrescribirlo. Un ZIP con una cinta la carga al vuelo (Silent Shadow) sin escribir nada en la tarjeta.
- **Nuevo**: opción "Acelerar discos" (`diskaccel=1`, página de la cinta en la configuración; desactivada por defecto). En el +3 y el +3e, mientras el programa usa la disquetera (accesos al controlador en los últimos 300 ms, o el motor encendido hace menos de 1,5 s, que es lo que espera +3DOS a que coja velocidad), la emulación va tan deprisa como se pueda, como con la cinta en carga rápida. El disco y el controlador siguen en tiempo del Spectrum, así que las protecciones no cambian: solo carga antes. Si se escribe en el teclado, vuelve a la velocidad real (como con la cinta). Sale en gris con los modelos sin disquetera.
- Probado en el PC: con Tomahawk, Dragon Ninja y Coin-Op Hits solo acelera mientras carga y vuelve a la velocidad normal al arrancar el juego. En QEMU, Tomahawk termina la pantalla de carga a los 8 s en vez de a los 12 s; en una Pi 4 o 5 la diferencia es mayor.
- **Cambiado**: el Ctrl derecho solo es el disparo del joystick cuando los cursores manejan el joystick (`cursors=both`, por defecto, o `cursors=joystick`). Sin joystick o con `cursors=keys` es SYMBOL SHIFT, como el izquierdo; así, quien maneja el joystick con un mando puede usar los dos Ctrl como SYMBOL SHIFT. Antes, con cualquier joystick elegido, el Ctrl derecho era siempre el disparo.
- **Nuevo**: bus flotante del +2A/+3, como en el core zxp3 de Kyp (Ricardo). Al leer un puerto de la familia del 0x0FFD (A15-A12 = 0, A1 = 0) sin la paginación bloqueada, se devuelve el último valor que pasó por el bus de datos, con el bit 0 a 1. Ese valor lo dejan la Gate Array al leer la memoria de vídeo (bitmap y atributo, cuatro lecturas de cada ocho T-states en la zona de pantalla) y la CPU al leer o escribir entre 0x4000 y 0x5FFF, y se mantiene entre esos momentos. Los demás puertos sin dueño siguen dando 0xFF. El bus flotante del 48K/128K/+2 no cambia. Prueba nueva: `test/host/plus3/floatbus_test.cpp` (también en la Action).
- Comprobado con el Timing Test v0.3 de Patrik Rak, prueba 0 (NOP con contención): la tabla sale idéntica, celda a celda, a las capturas de referencia de máquinas reales en el 48K, el 128K y el +3. Gracias a Ricardo (Kyp) por las dos sugerencias.

## 1.05

- **Corregido**: MOT (Opera Soft), cara B, volvía a la pantalla de selección; tampoco carga en Fuse ni en Retro Virtual Machine, pero sí en un +3 real y en ESPectrum. En esta imagen el sector 8 de la pista 40 se guardó con 1544 bytes (en la cara A, 1554) y el sector 7, solapado dentro desde su byte 1298, se quedaba 10 bytes corto: la protección compara 255 bytes y fallaban los 9 últimos. Ahora, si los datos de un sector largo (N >= 6) terminan dentro de los datos de otro sector de la misma pista, se completan con el resto de ese sector, que es lo que hay en el disco. Si el otro sector ya está entero dentro, no se toca nada.
- Probado en el PC: la cara B de MOT pasa al juego. Sin cambios en el arranque de quince discos (Coin-Op Hits, Tomahawk, Ghouls'n Ghosts, The Deep, Dragon Ninja, Fernandez Must Die, The Running Man, Robocop, Guillermo Tell, MOT cara A, Corsarios / Mutan Zone y un disco de 720K) ni al pulsar ESPACIO en Corsarios y en la cara A de MOT; pasan las pruebas del controlador y de protecciones.
- **Corregido**: Corsarios / Mutan Zone (2x1) y MOT (Opera Soft, +3) volvían a la pantalla de selección al pulsar ESPACIO. Su protección lee el sector 8 de la pista 40 (N=8, que no cabe en la pista) y busca a 1298 bytes de su comienzo los datos del sector 7, que en el disco original está solapado dentro. Los sectores con error de datos y una sola copia se trataban como débiles desde el byte 256 (regla de MAME), así que esos bytes salían al azar. Ahora esa regla no se aplica a los sectores largos (N >= 6): lo que sigue a sus datos es el resto de la pista, no datos débiles, como en Fuse. (La cara B de MOT necesitaba además el arreglo siguiente.)
- Probado en el PC: Corsarios llega a la pantalla de juego y MOT (cara A) a su presentación. Sin cambios en Coin-Op Hits (las dos imágenes), Tomahawk, Ghouls'n Ghosts, The Deep, Dragon Ninja, Fernandez Must Die, The Running Man, Robocop, Guillermo Tell y un disco de 720K; pasan las pruebas del controlador y de protecciones.
- **Corregido**: Robocop (+3, disco de SPIN Disk Man) dejaba la pantalla con rayas verdes. Su protección lee con N=2 el sector 2 de la pista 0, un sector débil de 512 bytes; la imagen guarda en su cabecera N=0 y 1536 bytes, que son tres copias de 512 (256 bytes de E5 iguales y 256 débiles). Como el uPD765 compara N (igual que en Fuse), no lo encontraba nunca. Ahora, si las copias de un sector con error de datos no empiezan igual con el tamaño de su cabecera pero sí con uno mayor, se toma ese tamaño. Retro Virtual Machine lo carga; Fuse probablemente no.
- **Corregido**: Guillermo Tell (Opera, versión para pistola de luz, disco de CPDRead) se quedaba en la pantalla de carga. Su protección lee el sector 8 de la pista 40 (N=8, 32K, que no cabe en la pista) y espera un error de CRC en los datos; la imagen no guarda datos de ese sector, y sin datos no se escribía la marca de datos, así que el controlador respondía "sin marca de datos". Ahora, si un sector sin datos tiene error de CRC en los datos (ST2 0x20), se escribe su marca de datos y lo que sigue es el resto de la pista, como en el disco real. Fuse lo carga; Retro Virtual Machine se quedaba en la pista 41.
- Probado en el PC: Robocop llega a su menú y Guillermo Tell al juego. Sin cambios (misma pantalla a los 30 s) en Coin-Op Hits (las dos imágenes, y el cambio al disco B en Road Blasters), Tomahawk, Ghouls'n Ghosts, The Deep, Dragon Ninja, Fernandez Must Die, The Running Man y un disco de 720K; pasan las pruebas del controlador y de protecciones.
- **Cambiado**: la pantalla de unidades abierta con Alt+U se cierra con ESC y vuelve al Spectrum; antes iba a la ayuda (F1). Abierta desde la ayuda (U), ESC sigue volviendo a la ayuda.
- **Nuevo**: Alt+F5 abre directamente el navegador de ficheros (como F1 y ENTER). La opción "F5 / Alt+F5" (`f5=`, página "Teclado y mandos" de la configuración: "NMI / ficheros" o "ficheros / NMI") intercambia las dos: con `nmi` (por defecto) F5 hace la NMI y Alt+F5 abre los ficheros; con `files`, al revés. Se aplica al momento y la ayuda (F1) dice en cada caso qué hace cada una.
- **Nuevo**: Alt+V, pulsar varias teclas a la vez. Se escriben las teclas (letras, números y espacio) y, con ENTER, se mantienen pulsadas todas juntas durante 1,5 s. Para trucos como VICTOR en Profanation (vidas infinitas), que muchos teclados USB no registran: el protocolo USB admite como mucho seis teclas a la vez y muchos teclados no detectan ciertas combinaciones. En la ayuda (F1) comparte línea con el diagnóstico del teclado: "Alt+D/V Diagnóstico / varias teclas".
- **Corregido**: cuando el teclado USB manda el aviso de demasiadas teclas a la vez (ErrorRollOver), se mantienen las teclas que ya estaban pulsadas hasta el siguiente informe válido, como dice la norma HID. Antes se soltaban todas y el juego veía de golpe que no había ninguna tecla pulsada. Prueba nueva: `test/host/keyboard_hold_test.cpp` (también en la Action).
- Probado en QEMU: Alt+V con VICTOR pulsa a la vez C, V, R, T, O e I (se ve en el diagnóstico del teclado, Alt+D) y las suelta a los 1,5 s.
- **Corregido**: Astro Marine Corps (Dinamic) en 128K se quedaba en "NO CARGA" al final de la cara 1, en todos los modos de carga. El último bloque de la cinta tiene pausa 0 y la cinta se acababa justo tras su último pulso, sin el flanco que lo cierra: el cargador no terminaba de leer el último bit. En 48K no se notaba porque el juego arranca antes de llegar a los bloques del 128K. Ahora, si el último bloque no tiene pausa, se le da 1 ms con su flanco final, como hacen JSpeccy y Fuse. Encontrado comparando con JSpeccy ejecutado sin pantalla: las dos cargas eran idénticas salvo el último bloque.
- Probado en el PC: Astro Marine Corps carga en 128K y llega al juego; sin cambios (misma pantalla y misma posición de la cinta) en Basil, Batman, Cabal, Forbidden Planet, Hollywood Poker (TAP, TZX y PZX), La Abadía del Crimen, Misifú y la cara 2 de Astro Marine Corps, en 48K y en 128K.
- **Corregido**: juegos durante la carga, como el Master Mind de Astro Marine Corps (Dinamic): al escribir un número salía repetido. En carga instantánea o rápida, o a velocidad x2 o más, mientras la cinta está en marcha el emulador va más deprisa que el Spectrum real, y una pulsación de unas décimas de segundo le duraba al juego varios segundos. Ahora, mientras se escriben teclas para el Spectrum (hasta 3 s después de la última) con la cinta en marcha, se va a la velocidad real; luego vuelve a acelerar. La carga instantánea sigue cargando cada bloque al momento, como JSpeccy. Las teclas de función del emulador (F1-F12) y las de los menús no cuentan, y sin cinta en marcha la velocidad xN no cambia.
- Probado en QEMU con Astro Marine Corps: en carga instantánea, pulsando 5, 3 y 8 escribe "538" (antes "5533"); a x10 en carga normal, F10 no frena la carga.
- **Cambiado**: en las Pi 1 a 4, la imagen se dibuja con triple búfer en lugar de doble. Con dos páginas se cambiaba de página sin esperar al retrazado y, como la pantalla no toma el cambio hasta el siguiente barrido, a veces se dibujaba en la página que todavía se estaba viendo (cortes de imagen). Con tres, la que se dibuja nunca es ni la que se ve ni la que está a punto de verse, sin tener que esperar al retrazado (que pararía la emulación). El trabajo por imagen es el mismo; solo se usa una página más de la memoria de la GPU (unos 230 KB con la imagen normal). Si el firmware no da tres páginas, se usan dos, o una. La Pi 5 sigue con una sola página, porque su firmware no cambia de página. Idea de mejorar los cortes de José Luis Sánchez.
- **Nuevo** (README): cómo forzar la pantalla a 50 Hz en `config.txt` para que el scroll no dé tirones con pantallas de 60 Hz.
- Probado en QEMU (Pi 3, 64 bits): el firmware da las tres páginas ("Framebuffer 400x296, 3 paginas" en el registro) y la imagen y los menús se ven bien. Compila para la Pi 1, la Pi 3 y la Pi 5. Los cortes en sí no se pueden ver en QEMU: falta probarlo en una Pi real.

## 1.04

- **Corregido**: The Running Man (+3, Grandslam, convertido por Emerald Software) se quedaba con la pantalla en negro. Su cargador apaga el motor de la disquetera al cambiar la paginación (escribe 07 y 04 en 0x1FFD) y carga todo el juego sin volver a encenderlo; el disco seguía girando solo 300 ms tras apagar el motor (como Fuse) y la primera lectura se quedaba esperando para siempre. Ahora, con el motor apagado, el disco sigue girando mientras se use el controlador y se para a los 2 s del último acceso (como mínimo, a los 300 ms de siempre). +3DOS apaga el motor cuando ya ha terminado, así que con él no cambia nada.
- Probado en el PC: The Running Man carga ("It's Showtime!" y la introducción); sin cambios en Coin-Op Hits, Tomahawk, Ghouls'n Ghosts, The Deep, Dragon Ninja, Fernandez Must Die y un disco de 720K, ni en las pruebas del controlador y de protecciones.
- **Cambiado**: la SD lleva todos los ficheros DTB del firmware (28, de la Pi 1 a la Pi 5 y los módulos CM), no solo los diez que trae Circle para los modelos que los necesitan. Cada modelo arranca con su descripción de hardware oficial y el firmware deja de avisar de que le falta. Los baja `build.sh` de la misma versión del firmware que usa Circle (1,4 MB en total). Gracias a José Luis Sánchez, que lo propuso y lo ha probado en todas sus Pi, incluida una Pi 1 B+.

## 1.03

- **Cambiado**: la paleta depende del modelo, como en JSpeccy. El 16K y el 48K usan la paleta calculada a partir de los voltajes YUV de la ULA del 48K (la de JSpeccy, como hasta ahora); el 128K, +2, +2A, +3 y +3e, la de siempre (negro puro, 0xC0 y 0xFF; la de Fuse y MAME es casi igual). Antes se usaba la del 48K para todos, y su negro (#060800, que en pantalla queda #000800) no era negro del todo: un usuario lo midió con una capturadora, #000A00 en la Pi frente a #000000 en el Spectrum real.
- **Nuevo**: opción "Negro puro (paleta 48K)" (`pureblack=1`, página "Imagen y sonido" de la configuración): negro #000000 también en la paleta del 16K y el 48K. Se aplica al momento y sale en gris con los demás modelos, que ya lo tienen. Prueba nueva: `test/host/palette_test.cpp`.

## 1.02

- **Cambiado**: el joystick Kempston se decodifica solo por A5 = 0 (con A0 = 1; con A0 = 0 gana la ULA), como el interfaz original y el core zxp3 de Kyp. Gracias a José Luis Sánchez, que lo propuso. Hay juegos españoles que no leen el puerto 0x1F: Las Tres Luces de Glaurung lee el 0xDF (que ya aceptábamos, como JSpeccy y ESPectrum) y Silent Shadow lee el 0xD3 (`IN A,(0D3h)`), con A6 y A7 a 1. Con A5 = A6 = A7 = 0, como Fuse y MAME, a Silent Shadow no le funcionaba el joystick. Prueba nueva: `test/host/kempston_ports_test.cpp`.
- **Nuevo**: compilación en GitHub (`.github/workflows/build.yml`). En cada push a `main`, en los pull requests y a mano: pruebas en el PC, los siete kernels y la SD como zip descargable. Con una etiqueta `vX.YY`, además, un borrador de release con el zip. Probado en un Ubuntu 24.04 con los mismos pasos: las cinco pruebas pasan y `build.sh` compila los siete kernels con el Arm GNU Toolchain 14.2 descargado.
- **Corregido**: la prueba del controlador del +3 (`fdc_test`) grababa su resultado en una carpeta de `/tmp` que solo existía en el entorno de desarrollo; en GitHub fallaba. Ahora graba en la carpeta de trabajo.
- **Nuevo**: `GPIO.md`, con todos los pines GPIO que usa el emulador (teclado 48K/128 y +2A/+3, pulsadores, sonido PWM, casete real, puerto serie), una tabla por pines, y qué se quita o cambia cuando dos opciones comparten un pin. Enlazado desde los README.
- **Cambiado**: en la configuración, "Sonido por GPIO12" sale en gris también con el teclado del +2A/+3 (que usa el GPIO12 como fila) y en las Pi 4, 400 y 5 (donde no se usa). Antes solo se ponía en gris si la salida de sonido no era el jack.

## 1.01

- **Nuevo**: discos de 720K en el +3 (reportado por Ximo). Las dos unidades eran siempre la de 3" del +3 (una cara, ~40 pistas), y +3DOS respondía "disk unsuitable" con los DSK de 720K (80 pistas, dos caras, como los que crea Cronomantic). Ahora cada unidad se adapta al disco que se mete: con dos caras o más de 44 pistas pasa a ser una de 3,5" de 80 pistas y doble cara (+3DOS lo ve en el bit "dos caras" de ST3), y si no, la de 3" de siempre. Alt+F (disco nuevo) pregunta el formato: 180K (3") o 720K (3,5", ya formateado para +3DOS: 702K libres). La pantalla de unidades y el aviso al meter el disco dicen "(unidad de 3,5")".
- Probado en el PC: los dos DSK de 720K de Ximo (CAT, y el Loader arranca los dos; el de 170 pantallas va mostrando imágenes de todo el disco), y un disco de 720K nuevo: SAVE, CAT con 700K libres, guardarlo a fichero, volver a cargarlo y el fichero sigue ahí. En QEMU: Alt+F con la pregunta del formato, y CAT de los dos discos nuevos (702K y 173K libres). Sin cambios en Coin-Op Hits, Tomahawk, Ghouls'n Ghosts, The Deep, Dragon Ninja, Fernandez Must Die ni en las pruebas del controlador y de protecciones.

## 1.00

- **Nuevo**: el Recreated ZX Spectrum por cable USB se reconoce al conectarlo por su VID:PID (`0F39:0404`, TG3 Electronics; dato de José Luis Sánchez) y el modo Recreated se activa sin pulsar nada. `recreated=auto` pasa a ser el valor por defecto (antes `0`: había que activarlo a mano); la detección por tiempos sigue para cuando no se reconoce por el identificador (un adaptador). `recreated=0` lo desactiva (Layer B, QWERTY).
- **Nuevo**: protección de la página web, en una página nueva de la configuración (8/8, "Servidor web"):
  - `web=0` la apaga (no se arranca el servidor; F1 dice "(web apagada)"); `web=ro`, solo lectura (ver, bajar, buscar y cargar; sin subir, borrar, crear carpetas ni descargar de ZXDB, que ni aparecen); `web=1`, completa (por defecto).
  - `webpass=`: contraseña. Como el servidor web de Circle no da acceso a las cabeceras (ni cookies ni Authorization), la página la pide en un formulario y crea una clave de sesión al azar (6 a la vez) que el servidor añade a cada enlace y formulario (a los POST en la acción y a todos como campo oculto). Las claves se pierden al apagar; 5 intentos fallidos bloquean la entrada 30 s. Sin cifrar (HTTP). En la configuración se escribe con letras minúsculas y números y se ve como `********`.
- Probado en el PC: la inserción de la clave en una página de ejemplo (enlaces internos y externos, formulario POST de subida, formulario GET, un `>` dentro de un onclick) y la prueba del Recreated. En QEMU (Pi 3, 64 bits): la página 8 de la configuración y escribir y aceptar la contraseña. Sin probar con red (QEMU no la tiene): la entrada con contraseña, el modo solo lectura y la web apagada; ni el reconocimiento del Recreated por su VID:PID (no tengo uno).
- Agradecimientos (en los README y en F1, A): Víctor Iborra (EremusOne), por ESPectrum (https://github.com/EremusOne/ESPectrum).
- **Corregido**: Hollywood Poker (TZX, con el tono guía "con clics") cargaba en carga real pero no en rápida ni en instantánea: tras el BASIC, su cargador volvía con "0 OK". La aceleración de cargadores, al encontrar el flanco, hacía siempre el RET de la rutina de espera como si fuera la de la ROM; pero el bucle de este cargador no termina en RET (espera los dos flancos de cada bit seguidos, con EXX y DJNZ) y el RET lo devolvía a mitad de bit. Ahora el atajo del RET solo se usa si lo que sigue al bucle es el final exacto de la rutina de la ROM; en cualquier otro bucle se deja que el propio IN vea el nivel tras el flanco y el cargador sigue por su camino. Este TZX solo funciona en 48K (su cargador se copia a 0x5B00, que el 128K usa), también en el Spectrum real.
- Revisión antes de publicar: README (lista de funciones con las novedades, ficheros del código que faltaban, créditos de la trampa de Fuse, de SAMdisk y del formato PZX, cómo actualizar sin perder nada), `third_party/mame/LICENSE` (texto de la licencia BSD-3 del código de MAME), `.gitignore` (las ROMs del Multiface no se suben), y las dos entradas de la 0.86 unidas en una.
- Probado en el PC: Hollywood Poker (TZX) en 48K, carga rápida e instantánea, llega al menú del juego; sin cambios en la cinta turbo de prueba (2.213 y 542 cuadros, como antes), Cabal, Basil, Misifu, La Abadía del Crimen, The Coin-Op, Forbidden Planet (PZX) y Batman (mismos bloques en los mismos cuadros que la 1.00 publicada).

## 0.99

- **Nuevo**: al poner un TZX, si su bloque de información de hardware (0x33) dice que no funciona en el modelo actual, se pregunta si se cambia a uno en el que sí funcione ("Esta cinta no va en el ZX Spectrum 128K: 1 Cambiar al ZX Spectrum 48K / 2 Seguir con el ZX Spectrum 128K"). Se elige con ENTER o con 1/2; ESC sigue igual. El modelo propuesto es el primero que la cinta dice que funciona (48K, 128K, +2, +3, 16K) o, si no dice ninguno, el 48K. Viene bien ahora que el 128K es el modelo por defecto: hay juegos de 48K que en un 128K se reinician o se cuelgan.
- **Nuevo**: carga instantánea también de los bloques 0x11 ("turbo") que tienen los tiempos de la ROM (±15 %, bytes enteros), como hace JSpeccy: hay TZX que guardan así bloques normales (JSpeccy cita Midnight Resistance 128K). Antes iban por pulsos.
- Comparado con Fuse y JSpeccy: los tres reconocemos los mismos bloques TZX (todos los de la norma 1.20) y las mismas formas de cargar (trampa de la ROM, carga rápida, aceleración de cargadores, arranque y parada automáticos, trampa de SAVE).
- Probado en el PC: un TZX con la cabecera en 0x10 y los datos en 0x11 con tiempos estándar carga al instante; sin cambios en la cinta turbo de prueba (sus bloques turbo de verdad siguen por pulsos), Basil y Cabal. En QEMU (Pi 3, 64 bits): con el 128K, ese TZX (con 0x33 "no funciona en 128K") abre la pregunta, y al elegir el 48K cambia de modelo con la cinta puesta.

## 0.98

- **Cambiado**: el Spectrum por defecto es el 128K (`model=128k` en el `cmdline.txt` de la SD, y también si no se pone `model=`). `model=48k` sigue arrancando en el 48K.
- **Corregido**: la SD generada llevaba `tape=fast` en su `cmdline.txt`; ahora lleva `tape=flash` (carga instantánea), que es el valor por defecto.
- **Cambiado**: en el navegador de bloques de la cinta (F3), la línea "P polaridad" va siempre en amarillo, como las demás teclas que se pueden pulsar (antes, en gris cuando la polaridad era normal).

## 0.97

- **Nuevo**: errores de CRC en la cabecera de un sector, como en Fuse y en el uPD765. En el DSK, ST1 = 0x20 sin ST2 = 0x20 quiere decir que el error está en la cabecera (ID) y no en los datos; ahora la cabecera se graba con el CRC mal y el controlador no da por bueno ese sector (ST1 con DE, ST2 sin DD, sin datos). Antes se tomaba siempre como error en los datos (como MAME): el sector se encontraba y se leía, y una protección que esperara no encontrarlo fallaba.
- **Cambiado**: en los sectores débiles con varias copias en la imagen, solo es débil el tramo entre la primera y la última diferencia entre las copias (como `cpc_set_weak_range` de Fuse). Antes era desde la primera diferencia hasta el final del sector, y lo que viene después salía al azar aunque en el disco es fijo (el mismo problema que tenía Dragon Ninja con una sola copia).
- **Nuevo** (prueba): `test/host/plus3/prot_test.cpp` con un DSK hecho a mano (`prot.dsk`): un sector normal, uno con error en la cabecera y uno débil con tres copias que solo difieren en los bytes 100-119.
- Probado en el PC: la prueba nueva, la del controlador, y Coin-Op Hits, Tomahawk, Ghouls'n Ghosts, The Deep y Dragon Ninja como antes.

## 0.96

- **Corregido**: Dragon Ninja (+3, Speedlock) se quedaba con la pantalla en negro. Su protección lee dos veces el sector 2 de la pista 0 (el sector débil) y comprueba que los primeros 128 bytes sean 0xE5 y que los bytes 304-319 salgan iguales. Hacíamos débil todo el sector desde el byte 256 (como MAME), así que esos bytes salían al azar y el cargador se colgaba a propósito. Ahora se reconoce el Speedlock del +3 como lo hace SAMdisk (`IsSpectrumSpeedlockTrack`): pista de 9 sectores de 512 bytes, el segundo con error de datos y "SPEEDLOCK" en el primero (byte 304 o 176). Si la primera mitad del sector débil es constante, solo cambian 32 bytes desde el 336; si no, el sector entero.
- Probado en el PC: Dragon Ninja carga y llega a su menú. Sin cambios en Coin-Op Hits, Tomahawk, Ghouls'n Ghosts, The Deep ni en la prueba del controlador.

## 0.95

- **Cambiado**: la tarjeta de esxDOS es ahora solo la imagen `hdd/esxdos.img`, y la carpeta pasa a ser una carpeta de importación, `esxdos_i`. Lo que se deja en ella se copia a la imagen al conectar la divMMC y en cada reset (F12, F7), respetando las subcarpetas; cada copia se lee otra vez y se compara con el original, y solo entonces se borra de la carpeta. Lo que no se puede importar se queda en la carpeta, con un aviso que dice cuántos y por qué. Un fichero con el mismo nombre que uno de la tarjeta lo sustituye. Si no cabe, se crea una tarjeta mayor (hasta 2 GB) y se pasa a ella lo que había. Se acaba la sincronización en los dos sentidos (la lista de borrados, la copia periódica de la imagen a la carpeta, los conflictos): era la parte más frágil, ocupaba el doble en la SD y paraba la emulación.
- **Nuevo**: aviso de progreso mientras se importa, con ficheros y megas ("esxDOS: importando 12 de 40 (9 de 20 MB)..."), que se pinta al momento aunque la emulación esté parada.
- **Paso desde la 0.94**: si existe la carpeta `esxdos` y no `esxdos_i`, se renombra y su contenido se importa; un `esxdir=esxdos` en `cmdline.txt` se entiende como `esxdos_i`. Se borra la lista vieja `hdd/esxdos.img.sync`.
- La SD de la versión ya no trae `hdd/esxdos.img` (al actualizar copiando encima machacaría la del usuario, que ahora es el único sitio con sus ficheros): trae `esxdos_i` con el sistema de esxDOS, que entra en la tarjeta la primera vez.
- Probado en QEMU (Pi 3, 64 bits): la carpeta `esxdos` vieja se renombra, se importa (sistema y juegos) y queda vacía, y esxDOS lista los juegos con `.ls`; un juego nuevo en una subcarpeta y otra versión de uno que ya estaba (sustituido); y 21 MB con una tarjeta de 16 MB: pasa a una de 32 MB con todo lo que había, los ficheros idénticos al original y el progreso en pantalla. Si se corta a medias, todo sigue en la carpeta (solo se borra lo ya comprobado).
- Pendiente (siguientes pasos): ver, subir, bajar y borrar ficheros de la tarjeta desde la web, y cargar desde ella en el selector (F1).

## 0.94

- **Corregido**: cambiar de modelo (F7) o hacer un reset (F12) parecía congelar el emulador. Cada vez se sincronizaba entera la carpeta `esxdos` con su imagen (montar la imagen, recorrer los dos lados, copiar, reescribir la lista de sincronización), aunque la divMMC no estuviera conectada: bastaba con que existiera la carpeta, que viene en la SD. Y como F7 va pasando de un modelo a otro, se repetía en cada pulsación. En QEMU, con la carpeta casi vacía, cada F7 tardaba 1,6 s; ahora 0,1 s.
  - Sin la divMMC (ni la imagen montada) ya no se sincroniza nada.
  - De la imagen a la carpeta solo se copia si el Spectrum ha escrito en la tarjeta desde la última vez (`CHardDiskImage` cuenta las escrituras).
  - De la carpeta a la imagen solo si la carpeta ha cambiado: una firma rápida (nombres, tamaños y fechas, sin abrir ficheros ni montar la imagen) se compara con la de la última sincronización. La firma solo se da por buena si la carpeta estaba al día, para que lo que llegue a la carpeta mientras tanto (por ejemplo, por la web) se copie en el siguiente reset.
- Probado en QEMU (Pi 3, 64 bits): F7 responde en 0,1 s con y sin divMMC (antes, 1,6 s sin ella).

## 0.93

- **Nuevo (en pruebas)**: WiFi en la Raspberry Pi 5 (y la 500 y la CM5). Circle la soporta con el mismo chip 43455 y un firmware propio (`brcmfmac43455-sdio.raspberrypi,5-model-b.bin/.txt/.clm_blob`); `build.sh` lo descarga ahora (`make firmware5`) y va en la carpeta `firmware` de la SD. Antes el emulador no daba WiFi a la Pi 5 aunque Circle la soporta. Circle avisa (doc/issues.txt) de que en la Pi 5 la conexión puede ser "delicada" con una pantalla HDMI a la vez.
- **Ojo**: con `net=auto` (por defecto), si hay `wpa_supplicant.conf` en la SD, la Pi 5 usa ahora la WiFi en lugar del cable. Para seguir con el cable: `net=eth`.
- Sin probar en una Pi 5 real todavía (QEMU no emula la Pi 5).

## 0.92

- **Cambiado**: los .MDV (formato "MDVT" de JSpeccy, el que usa el CP/M de LEC) se graban con el mismo tamaño de sector que JSpeccy: 792 bytes en los cartuchos en bruto y 587 (con el flag "convertido de MDR" y la longitud de hueco 10) en los que vienen de un .MDR. Antes la cinta se troceaba en "sectores" de hasta 64 KB: JSpeccy los leía bien, pero al volver a grabarlos escribe siempre 792 o 587 por el número de sectores que leyó, y la cabecera dejaba de cuadrar con los datos.
- **Cambiado**: un cartucho que se metió como .MDV se graba siempre como .MDV. Antes, si todos sus sectores eran de Sinclair, se grababa como .MDR y cambiaba la extensión del fichero. Los cartuchos nuevos y los .MDR siguen igual (.MDR si todo son sectores de Sinclair; si no, .MDV).
- Comprobado con el código de JSpeccy (`Microdrive.java`): la cabecera MDVT 1.0, los flags, la compresión zlib y la codificación de los huecos (tramos de 16 bits alternos, empezando por el estado del primer byte) coinciden. Los .MDV ya se leían y grababan desde que se añadió la Interface 1.
- Probado en el PC: un .MDR pasado a .MDV, leído y vuelto a grabar como lo hace JSpeccy (comprimido, sectores de 587) y leído otra vez da exactamente el mismo cartucho; la prueba de microdrives de `test/host` (`mdv_test`) pasa entera. También se ha puesto al día `recreated_test` (ahora hacen falta 3 pares pulsar/soltar para detectar el teclado).

## 0.91

- **Cambiado**: en la configuración (F1, C), las opciones en gris (las que no se usan con lo elegido, como el teclado Issue 2/3 fuera del 16K y el 48K) ya no se pueden elegir ni cambiar: el cursor se las salta al subir y bajar, al cambiar de página y al abrir la configuración, y si se queda encima de una (al cambiar el modelo) no la deja cambiar. Antes solo cambiaban de color y se podían modificar, lo que llevaba a confusión.
- Probado en QEMU (Pi 3, 64 bits): con el +3 elegido, bajar desde "Modelo" va a "Velocidad" (se salta "Teclado") y subir vuelve a "Modelo".

## 0.90

- **Nuevo**: ficheros de cinta .PZX (Perfect ZX Tape, de pzxtools). Se reproducen directamente, pulso a pulso y con el nivel que dice el fichero: PULS (pulsos, también los de duración 0 que solo cambian el nivel), DATA (bits con sus pulsos, nivel inicial y pulso final), PAUS (pausa con su nivel), BRWS (texto), STOP (parar, también "solo en el 48K"). Los bloques DATA con los tiempos de la ROM (con su tono guía delante) se cargan al instante; los demás, por pulsos, con aceleración. Aparecen en el selector, en la pantalla de unidades, en la web, por TNFS y en las descargas de ZXDB, y en el navegador de bloques (F3) con su título, pulsos, cabeceras, pausas y paradas.
- **Nuevo**: invertir la polaridad de la cinta con la tecla P en el navegador de bloques (F3); el estado se ve en el propio navegador. Vale para cualquier formato y vuelve a la normal al poner otra cinta.
- **Por qué**: Forbidden Planet (Design Design) no cargaba. Su cargador es una copia de LD-BYTES que mide los bits por pares de flancos y depende de la polaridad; el TZX no la guarda (la norma dice que empieza en nivel bajo) y en el original el tono guía del bloque principal tiene 8064 pulsos, no 8063, así que los datos empiezan al revés. El cargador desajustaba medio bit, fallaba la suma a los 261 bytes y volvía a empezar sin fin. Spectrum Computing tiene un .PZX "con la polaridad correcta".
- Comprobado también: Hollywood Poker sí cargaba. El cargador ("UNILOADER BY AIS'93") restaura un snapshot que se quedó esperando una tecla en un PAUSE de la ROM: pantalla negra hasta pulsar una, y entonces sale el menú del juego.
- Probado en el PC: Forbidden Planet desde el .PZX (48K, rápida e instantánea) y desde el .TZX con la polaridad invertida llega a su "Hall of Fame". Sin cambios en la cinta de prueba turbo, Cabal, Basil y Misifu. En QEMU (Pi 3, 64 bits): el .PZX se carga desde F1 y el navegador muestra sus bloques; la tecla P cambia la polaridad.

## 0.89

- **Corregido** (de la 0.86): con la divMMC activada (esxDOS) la carga instantánea solo cargaba el primer bloque y el programa se perdía (Misifu Remeow se quedaba en el bloque 2 de 12). Al mover la trampa a 0x0562, como Fuse, coincidió con uno de los puntos en los que la divMMC pagina su memoria sola al leer la instrucción (esxDOS lo usa para sus cintas). La trampa cargaba el bloque y devolvía un RET, pero la divMMC se quedaba paginada y la vuelta por SA/LD-RET ejecutaba código de esxDOS en lugar de la ROM. Ahora, si la trampa carga el bloque, se anula ese paginado automático (la rutina de la ROM ya no se ejecuta). Sin la divMMC no cambia nada.
- Probado en QEMU (Pi 3, 64 bits) con esxDOS: Misifu Remeow carga entero al instante en 48K y 128K, y en 128K arranca el juego. En el PC, sin cambios en Cabal, Basil y Misifu (instantánea, sin divMMC).

## 0.88

- **Corregido**: al descargar un fichero desde F1 con "Internet (TNFS)" el emulador parecía congelado: el aviso "Descargando..." se mandaba a la pantalla con ShowFrame, que con el núcleo 1 ocupado descarta el cuadro, y no se llegaba a ver. Ahora se muestra al momento (como el de la web, esperando a que esté en pantalla), igual que "Conectando con..." y "Leyendo la lista...".
- **Nuevo**: durante la descarga por TNFS se ve cuánto lleva ("Descargando... 24 KB", cada 8 KB). `CTNFSClient::SetProgressHandler`.
- Probado en el PC con un servidor TNFS mínimo: una descarga de 64 KB avisa a los 8, 16... 56 KB y llega idéntica. El aviso en pantalla usa el mismo camino que el de la web (probado en QEMU en la 0.85); con TNFS real, pendiente.

## 0.87

- **Nuevo**: navegador de bloques de la cinta (F3), como el de Fuse (Media, Tape, Browse). Lista lo que hay en la cinta: cabeceras de la ROM ("Programa:", "Bytes:" con nombre, dirección y longitud) y sus datos, bloques turbo, tonos, pulsos, datos puros, grabaciones directas y CSW, pausas, bucles, saltos, selecciones... y destaca en otro color los textos y grupos del TZX ("Level 2") y los "PARAR LA CINTA", que es lo que sirve para orientarse en una multicarga. El ">" marca dónde está la cinta. ENTER la deja parada al principio del bloque elegido (la carga instantánea lee desde ahí; en rápida o real arranca sola cuando el programa la lee). Cursores, RePág/AvPág, Inicio (= rebobinar) y Fin. Sustituye al antiguo "rebobinar" de F3.
  - `CTape::GetBlockInfo` describe cada bloque (sin textos, para que las pruebas del PC sigan compilando sin la parte de idiomas) y `CTape::SeekBlock` coloca la cinta; el menú solo pide las líneas visibles (hay TZX con miles de bloques).
- Probado en el PC: la descripción de los 27 bloques de Basil y los 42 de The Coin-Op. En QEMU (Pi 3, 64 bits): F3 con Basil, bajar a "Level 2" y ENTER; al volver a abrirlo la cinta está en el bloque 9 de 27.

## 0.86

Revisado cómo carga Fuse los TZX (libspectrum, `tape.c`) y comparado con nuestra cinta. Dos diferencias, las dos con Basil the Great Mouse Detective (Gremlin, 48/128K):

- **Corregido**: los bloques de parada de la cinta (0x20 con pausa 0, y 0x2A en el 16K y el 48K) contaban como una parada manual y la cinta ya no arrancaba sola. Las multicargas los ponen entre niveles: en 128K el cargador seguía esperando y la cinta se quedaba en "Bloque 9 de 27". Ahora, como en Fuse ("los bloques de parada siguen permitiendo el arranque automático, porque las multicargas los usan entre niveles"), el cargador puede volver a arrancarla. Al llegar al final de la cinta, no.
- **Corregido**: la polaridad de la señal. En libspectrum, el primer pulso de un bloque que va tras una pausa (o al empezar la cinta) es nivel bajo, y los demás cambian de nivel. En la nuestra ese primer pulso cambiaba desde el nivel bajo de la pausa y salía alto, así que todo el bloque iba invertido. A los cargadores que miran flancos (la ROM y casi todos) les da igual; el de Basil mide cada bit como nivel bajo más nivel alto, juntaba medio bit con medio del siguiente y no cargaba nada (franjas verdes y negras y luego el borde verde). Igual que libspectrum: el bloque CSW sigue el nivel que había y los datos generalizados respetan su polaridad.
- Comprobado sin cambios: una pausa de 0 no cambia el nivel; la pausa de cola es un flanco y luego nivel bajo; 0x2A según el modelo (16K y 48K); al final de la cinta no se arranca sola.
- **Corregido**: Basil the Great Mouse Detective (Gremlin, TZX) no cargaba en carga instantánea: tras la primera parte, el cargador seguía leyendo los bloques de los niveles sin terminar. Su cargador mide cada bit como un ciclo completo (espera a que la señal suba y luego a que baje), así que depende de la polaridad. Tras cargar al instante los bloques de la ROM, la cinta se queda parada y el cargador la arranca solo en el bloque turbo; `CTape::Play` marcaba "primer pulso en nivel bajo" después de generar ese primer pulso, que salía alto, y todo el bloque iba con la polaridad invertida (cada medida juntaba medio bit 0 con medio bit 1). Ahora se marca antes. En carga rápida y real ya funcionaba, porque la cinta llega a ese bloque sonando seguida.
- **Cambiado**: la carga instantánea funciona ahora como en Fuse (`tape_traps.c`): una sola trampa en 0x0562, donde la ROM ya ha hecho DI, ha puesto el borde y ha apilado la vuelta por SA/LD-RET (0x053F); se sale con un RET, así que la vuelta pasa por SA/LD-RET (borde y EI) como en una carga real, o vuelve directamente a quien llamó si se entró a media rutina (Cabal). Los registros quedan como los deja Fuse: A = paridad, F de CP 1 (acarreo = bien), B = 0xB0 o 0x00, C = 0x01, H = paridad, L = último byte, DE e IX avanzados, AF' = 0x0145. Antes la trampa estaba en 0x0556, volvía sin pasar por SA/LD-RET y no tocaba B, C, H, L ni AF'.
- Probado en el PC (primera parte, carga rápida): Basil carga en 48K y 128K hasta "STOP TAPE - ENTER TO START". Sin cambios en Cabal (rápida e instantánea), La Abadía del Crimen, la cinta de prueba turbo (`test/host/accel`, cuatro modos), las Turtles y la multicarga de The Coin-Op.
- Probado en el PC (segunda parte, carga instantánea): Basil en 48K y 128K, carga instantánea y rápida, llega a "STOP TAPE - ENTER TO START" y la cinta se para en el bloque 8. Sin cambios en la cinta de prueba turbo (los cuatro modos), Cabal (instantánea y rápida), La Abadía del Crimen, The Coin-Op (instantánea: elegir jugadores, cargar el nivel A y jugar) ni las otras Turtles.

## 0.85

- **Nuevo**: aviso en pantalla cuando la red para la emulación. La red y la emulación comparten el núcleo 0, y algunas operaciones se hacen de una vez: leer o escribir un fichero entero en la SD desde la web, o buscar y descargar de ZXDB (HTTPS, con el saludo TLS). Antes la imagen se quedaba congelada sin decir nada. Ahora la propia tarea de red pide el aviso y el kernel lo pinta y lo muestra al momento (con el núcleo 1, esperando a que se vea): "Red: enviando juego.tap (512 KB)", "Red: guardando juego.tap (512 KB)" (desde 32 KB), "Red: buscando en ZXDB...", "Red: descargando de ZXDB...". Se queda unos segundos cuando la emulación sigue.
- **Quitado**: el atajo Alt+I (teclado Issue 2/3). Se cambia en la configuración (F1, C, página 1), que lo pone en gris fuera del 16K y el 48K. Con esa línea menos en la ayuda vuelve a caber la línea "Red:" (con la IP de la WiFi) aunque haya una cinta puesta: antes la tapaba la línea "Bloque N de M".
- Probado en QEMU (Pi 3, 64 bits): la ayuda con una cinta puesta muestra la línea de la red; con una operación de red simulada de 3 segundos (en un kernel de prueba) el aviso aparece al empezar y se queda después. Con la WiFi real, pendiente.

## 0.84

- **Corregido**: The Deep (U.S. Gold, +3) volvía al menú del +3 al arrancar. Su código de arranque apaga el motor de la disquetera al cambiar la paginación con 0x1FFD y enseguida pide un sector a +3DOS. En el emulador la unidad pasaba al instante a "no preparada" y la lectura fallaba (ST0 0x48). En una disquetera real el disco sigue girando un momento; Fuse mantiene la unidad preparada 1,5 vueltas (300 ms) tras apagar el motor. Ahora se hace igual (`plus3disk.cpp`): el disco sigue girando 300 ms y, si se vuelve a encender antes, sigue sin esperar a que arranque.
- Probado en el PC: The Deep arranca y llega a su menú y a la tabla de récords. Sin cambios en Coin-Op Hits (Out Run carga), Tomahawk (pide el código), Ghouls'n Ghosts (carga la pantalla), la prueba del controlador y SAVE en un disco en blanco.

## 0.83

- **Corregido**: las multicargas podían quedarse esperando un nivel para siempre (Teenage Mutant Hero Turtles - The Coin-Op, 128K). Tras cargar el bloque principal, el juego se queda en sus menús (jugador, controles, empezar), que leen el teclado miles de veces por cuadro. El emulador lo tomaba por un cargador: en carga rápida la cinta no se paraba y seguía por los bloques de los niveles mientras se elegía en el menú; en instantánea, la arrancaba sola. Al empezar la partida y pedir el nivel A, la cinta ya estaba en otro sitio.
  - Ahora el arranque y la parada automáticos cuentan solo las lecturas del puerto 0xFE "de cargador": el mismo IN que la anterior (mismo PC y puerto) con un contador que ha avanzado una unidad entre las dos (B en la ROM y la mayoría; E en La Abadía del Crimen). Es el bucle que espera un flanco y mide lo que tarda; Fuse los detecta igual. Un menú que espera una tecla repite el IN sin contar nada, y el teclado se lee fila a fila (cambia el puerto). Siguen contando los flancos acelerados.
  - Más de 500 lecturas así por cuadro arrancan la cinta (antes, 1000 lecturas cualesquiera); menos de 20 durante 2 s la paran (antes, menos de 200 cualesquiera y sin seguir los flancos).
- Probado en el PC: The Coin-Op (TAP de 42 bloques) en 128K, carga rápida e instantánea: carga, se elige jugador y controles, la cinta se queda parada en el bloque 10 y, al empezar, carga el nivel A y se juega. Sin cambios en Cabal (rápida e instantánea), La Abadía del Crimen, la cinta de prueba turbo (`test/host/accel`, los cuatro modos) ni las otras Turtles (que no son multicarga; `TTURTLES.TAP` ya no sigue reproduciendo sus dos últimos bloques, que el juego no usa).

## 0.82

- **Nuevo**: en la configuración (F1, C), las opciones que no se usan con lo elegido salen en gris, y al ponerse encima se lee "No se usa con lo elegido ahora". Se pueden cambiar igual. Reglas: teclado Issue 2/3 solo en el 16K y el 48K (sugerencia de José Luis Sánchez; la emulación ya lo ignoraba en los demás); idioma y disco duro del +3e solo en el +3e; aceleración de cargadores sin carga real; formato de SAVE con SAVE a la SD; sonido por GPIO12 con la salida PWM; imagen en el núcleo 1 solo en las Pi 2, 3 y 4; máscara, puerta de enlace y DNS con IP fija; IP, zona horaria, horario de verano y HTTPS con red; inversión y GPIO del casete con casete real; carpeta de esxDOS con la divMMC.
- Comprobado: Tomahawk (+3, Digital Integration) también se quedaba colgado por lo mismo que se corrigió en la 0.81 (una pista sin formatear dejaba la emulación casi parada: en el PC, 9 segundos de parón al poco de arrancar). Con la 0.81 carga y llega a pedir el código de la tarjeta de seguridad.
- Probado en QEMU (Pi 3, 64 bits): con el 48K, el idioma y el disco duro del +3e en gris; al elegir el +3, también el teclado, con el aviso.

## 0.81

- **Corregido**: la emulación se volvía cientos de veces más lenta (parecía colgada) cuando un programa intentaba leer una pista sin formatear del disco del +3. En una pista sin transiciones, el PLL del controlador la recorría entera (unas 12500 vueltas de bucle) en cada bit. Ahora se recuerda que la pista está vacía hasta que cambia algo (cabeza, cara, motor o una escritura). Afectaba a cualquier cargador que mire una pista vacía, por ejemplo para una protección.
- **Corregido** (de la 0.80): al contar el hueco 3 que dice la imagen, las pistas llenas se alargaban sin necesidad y los bytes llegaban hasta un 3 % antes de tiempo, con errores de desbordamiento en algunos cargadores. Ahora se hace como en un disco real: si la pista no cabe en 6250 bytes, primero se acortan los huecos 3, luego el preámbulo (sin IAM), y solo si aun así no cabe se alarga la pista (Coin-Op Hits).
- Probado en el PC: Coin-Op Hits sigue arrancando y Out Run carga; la prueba del controlador (formatear, leer, escribir, guardar y recargar) bien. Ghouls'n Ghosts (U.S. Gold) arranca y carga la pantalla, pero la imagen que hay no trae las pistas 18 a 20 y su cargador se queda reintentando la 18 (ahora sin ralentizar la emulación): hace falta otro volcado.

## 0.80

- **Corregido**: Coin-Op Hits (+3) no cargaba. Sus pistas tienen un sector de 8K con 6305 bytes útiles, grabado con las celdas de bit algo más estrechas, y la imagen EDSK trae tres copias de cada uno (https://simonowen.com/samdisk/sys_plus3/). Tres fallos en `dskimage.cpp`:
  - las copias de un sector se escribían todas seguidas, como un sector de 24K: ahora va una sola;
  - un sector de 8K no cabe en una pista: ahora solo se graba lo que hay realmente en el disco (hasta donde difieren las copias o, si son iguales, como mucho 6352 bytes, con las celdas un 5 % más estrechas) y el resto se lee dando la vuelta, como en el original. Antes la pista salía tan larga que sus celdas quedaban demasiado estrechas para el PLL y no se leía nada;
  - la longitud de la pista no contaba el hueco 3: la pista 0 (10 sectores de 512 bytes con hueco 47) no cabía y se cortaba el último sector. Los discos normales del +3 caben igual que antes.
- **Cambiado**: en los sectores débiles con varias copias en la imagen (Speedlock), va una sola copia en la pista, débil desde el byte en que las copias empiezan a diferir (antes, desde el byte 256 y con todas las copias seguidas).
- **Nuevo**: al volver a abrir el selector (F1, ENTER), el cursor sigue en el último fichero elegido y a la misma altura, en vez de volver al principio.
- **Corregido** (pruebas): las pruebas del +3 de `test/host/plus3` cargan ahora la ROM del +3 (`roms/plus3-0..3.rom`); sin ella el modelo arrancaba como un 128K.
- Probado en el PC: Coin-Op Hits arranca, sale su menú y Out Run carga hasta su menú. La prueba del controlador (formatear, leer, escribir, guardar y recargar un DSK) y SAVE en un disco en blanco del +3 siguen bien. En QEMU (Pi 3, 64 bits): el cursor del selector se queda en el fichero elegido. Sin probar con un disco Speedlock (no hay ninguno aquí).

## 0.79

- **Corregido**: La Abadía del Crimen (Opera Soft, 128K, TZX) no cargaba: se quedaba en un bucle a mitad del segundo bloque turbo. No era su cargador: era la parada automática de la cinta. Ese cargador pasa casi todo el tiempo en bucles de retardo y lee el puerto 0xFE unas 150 veces por cuadro; con menos de 200 durante 2 segundos, el emulador lo tomaba por inactivo y paraba la cinta, y al volver a leer la cinta arrancaba otra vez desde el principio del bloque. Ahora también cuenta si el programa sigue la cinta: si al menos la mitad de los flancos de un cuadro los ve alguna lectura (un cargador lee en cada pulso), no se para. Un programa que solo mira el teclado ve muy pocos, así que la cinta se sigue parando sola cuando acaba la carga.
- Probado en el PC: La Abadía del Crimen carga entera en carga real, rápida e instantánea y arranca la introducción; la cinta se para sola al acabar. Sin cambios en la cinta de prueba (`test/host/accel`, los tres modos con y sin aceleración) ni en Cabal (rápida e instantánea). Su cargador (contador en E, `AND 40h; CP D`) no es de los que acelera Fuse: en carga rápida tarda lo que tarda la cinta, a la velocidad máxima del emulador.

## 0.78

- **Corregido** (Pi 5): sin scanlines la imagen salía pequeña, arriba a la izquierda. El firmware de la Pi 5 no escala el framebuffer a la pantalla, como hacen la Pi 1 a 4. En la Pi 5 el framebuffer va siempre a la resolución de la pantalla y la CPU amplía la imagen: sin scanlines, con un aumento fraccionario (vecino más próximo) que llena la pantalla igual que antes la GPU; con scanlines, sin escala de la GPU (r = aumento total). En los demás modelos no cambia nada.
- Probado en una Pi 5 real (por Carlos, 0.77): una sola imagen; con scanlines, imagen a pantalla completa, 50,02 c/s y 7,9 ms del núcleo 0 con la imagen. La pantalla verde de la 0.76 al activar las scanlines ya no aparece.
- **Cambiado** (publicación en GitHub): `README.md` pasa a ser el README en inglés (portada del repositorio) y el de español pasa a `README_es.md`, que sigue siendo la referencia. Los dos tienen ahora las secciones de asistencia de IA, licencia (con las de terceros y las ROMs) y aviso legal.
- **Quitado**: las ROMs del Multiface (© Romantic Robot) ya no se incluyen ni en el código ni en la SD, porque no hay permiso para distribuirlas (se ha pedido a Romantic Robot). La emulación sigue: basta con poner en `roms/` el volcado de un Multiface propio; sin ellas, F5 hace una NMI normal. `build.sh` las copia a la SD solo si están.
- **Nuevo**: `build.sh` deja en `firmware/LICENCE.txt` de la SD las licencias del firmware WiFi de Broadcom y Cypress, sacadas del mismo commit de firmware-nonfree.
- Probado en el PC: los tamaños calculados para varias pantallas (720p, 1080p, 1200p, 4K, 1024 × 768) y la prueba existente de las scanlines sin cambios.

## 0.77

Primeras pruebas en una Raspberry Pi 5 real (por Carlos, con la 0.76) y sus arreglos:

- **Corregido** (Pi 5): la imagen salía doble, una encima de otra y en pequeño. El firmware de la Pi 5 no hace el cambio de página (`SetVirtualOffset`) y mostraba el framebuffer virtual entero con las dos páginas. En la Pi 5 se usa ahora una sola página; puede verse algún corte de imagen.
- **Corregido** (Pi 5): con el monitor en el HDMI1 (el conector más alejado de la alimentación), el teclado parecía pulsar teclas sin parar. El sonido HDMI de Circle solo funciona por el HDMI0, así que se pasaba al PWM, que en la Pi 5 sale por el GPIO12 y el GPIO13, y el GPIO13 es una columna del teclado por GPIO. En la Pi 5 ya no se usa el PWM si está el teclado por GPIO (`gpiokbd=0` para usarlo). Sonido: por el HDMI0 o una tarjeta USB.
- **Cambiado**: el framebuffer se comprueba al crearlo (tamaño del búfer y paso de línea devueltos por el firmware); si no cuadra no se dibuja en él, y si el de las scanlines no se puede crear se sigue sin scanlines.
- **Corregido** (Pi 5): con las scanlines la pantalla se quedaba verde con líneas y el emulador se congelaba. Con una sola página el framebuffer es la mitad de grande y ahora se comprueba antes de dibujar (confirmado en la Pi 5 con la 0.77).
- Ayuda de `sounddev=` al día en los dos idiomas (HDMI0, PWM en la Pi 5, sonido USB también en la Pi 5).
- Probado: compilación de los siete kernels y QEMU (Pi 3, 64 bits; el cambio de una página solo afecta a la Pi 5). En la Pi 5, pendiente.

## 0.76

- **Nuevo**: aceleración de cargadores, adaptada de Fuse (`tapeaccel=1`, por defecto; también en la configuración, página de cintas, "Acelerar cargadores"). Si el IN que espera cada flanco de la cinta está en un bucle conocido (el de la ROM y sus copias en RAM, Microprose, Alkatraz, Digital Integration, los de búsqueda; como Fuse, no el de Technician Ted), en los datos se adelanta el flanco y se dejan B, C y el acarreo como si el bucle lo hubiera encontrado. El tono guía, los sincronismos y las pausas se emulan normalmente. Solo en carga rápida e instantánea. La cinta sabe ahora si cada pulso es de un bit 0 o de un bit 1 (bloques 0x10 y 0x11).
- **Nuevo**: la carga instantánea también coge la rutina de la ROM cuando se entra a media rutina, en 0x0562, con el flag y el modo LOAD en AF'. Cabal (Ocean, 128K) lo hace con un `CALL 0x0562` desde su cargador; antes cargaba en modo rápido y ahora al momento.
- **Corregido**: con la aceleración, la parada automática de la cinta (pocas lecturas del puerto durante 2 s) paraba la cinta a mitad de un bloque, porque un cargador acelerado lee mucho menos. Los flancos acelerados cuentan ahora como actividad.
- **Nuevo**: prueba en el PC `test/host/accel` (cinta generada con un bloque estándar y uno turbo cargado por una copia reubicada de la rutina de la ROM con otros tiempos; compara byte a byte lo cargado).
- Probado en el PC: Cabal en carga rápida pasa de 31.031 a 12.455 cuadros emulados con el juego funcionando, y en instantánea carga al momento. La cinta de prueba carga sin errores en los tres modos, con y sin aceleración (rápida: de 4.710 a 2.213 cuadros). Pruebas de grabación con SAVE sin cambios. En una Pi real, pendiente.

## 0.75

- **Corregido**: el tiempo del núcleo 0 en Alt+D se disparaba al salir de un menú (más de 200 ms) y tardaba en bajar: el tiempo con el menú abierto contaba como si fuera un cuadro. Era solo la cifra. Ahora la medida empieza de nuevo al volver, igual que la de c/s.
- Probado en QEMU (Pi 3, 64 bits): Alt+D, F1 abierto 10 s y cerrar: antes 20,9 ms un segundo después, ahora 8,6 ms.

## 0.74

- **Corregido**: la medida de c/s (ayuda F1 y Alt+D) salía muy baja después de tener abierto un menú, por ejemplo 0,8 c/s al volver a abrir F1 tras cerrarlo. Con el menú abierto no se emula, pero ese tiempo contaba dentro de la medida como cuadros perdidos. Era solo la cifra: la emulación iba a su velocidad. Ahora la medida empieza de nuevo al volver del menú o de la pausa. Venía de versiones anteriores.
- Probado en QEMU (Pi 3, 64 bits): F1 abierto 12 s, cerrar y volver a abrir: antes 0,84 c/s, ahora 50,16 c/s.

## 0.73

- **Corregido**: la pantalla de unidades abierta desde la ayuda (F1 y U) no mostraba lo montado desde el selector (por ejemplo un disco duro con F1 y ENTER): enseñaba las unidades como estaban la última vez que se abrió con Alt+U. Ahora las dos formas de abrirla las ponen al día. Venía de versiones anteriores, no es de los 64 bits.
- Probado en una Pi real (por Carlos, 0.72): las scanlines ya funcionan en 64 bits; la imagen tarda 12,2 ms con scanlines (antes 44,9) y 0,3 ms sin ellas.
- Probado en QEMU (Pi 3, 64 bits): disco duro montado al arrancar, F1 y U lo muestran.

## 0.72

- **Corregido**: en la 0.71, al activar las scanlines la pantalla se quedaba en negro y la Pi se colgaba. GCC convertía los bucles de copia al framebuffer en escrituras de 128 bits (`str q` en 64 bits, `vst1` en 32) sobre direcciones que no estaban alineadas a 16 bytes, y en la memoria de dispositivo eso es un fallo de alineación (QEMU no lo comprueba, por eso allí funcionaba). Ahora cada escritura al framebuffer es de 64, 32 o 16 bits según la alineación, y se ha comprobado en el código generado por los dos compiladores que no queda ninguna de 128 bits ni de bytes sueltos.
- Probado en QEMU (Pi 3, 64 bits): scanlines con borde completo, estándar y sin borde. En una Pi real, pendiente.

## 0.71

- **Corregido**: en 64 bits la ampliación de la imagen tardaba unas 4 veces más que en 32 (45 ms frente a 12 ms con scanlines y borde completo a 1080p, medido con Alt+D en una Pi real). El framebuffer es memoria de dispositivo, sin caché, y el `memcpy` de Circle en 64 bits copia byte a byte si origen o destino no están alineados a 8 bytes, como pasaba con la posición de la imagen. Ahora la imagen empieza siempre en una posición alineada a 8 bytes y las líneas se copian con una rutina propia que nunca baja de 16 bits.
- **Cambiado**: con scanlines, cada línea se prepara en RAM normal (con caché) y al framebuffer solo se escribe; antes se leían líneas del propio framebuffer para repetirlas y oscurecerlas, que es aún más lento. Mejora también en 32 bits.
- Probado en QEMU (Pi 3, 64 bits, pantalla de 1920 × 1080 simulada): scanlines con borde completo, estándar y sin borde (aumento fraccionario y entero). La medida de tiempos, pendiente en una Pi real.

## 0.70

- **Nuevo**: versión de 64 bits (AArch64) con el mismo código que la de 32 bits. Kernels nuevos: `kernel8.img` (Pi 3 y Zero 2 W), `kernel8-rpi4.img` (Pi 4 y 400) y `kernel_2712.img` (Pi 5 y 500, sin probar).
- **Cambiado**: `config.txt` arranca en 64 bits la Pi 3, Zero 2 W, 4 y 400; la Pi 1, Zero y Pi 2 siguen en 32 bits. Los kernels de 32 bits de la Pi 3 y 4 siguen en la SD como alternativa.
- **Cambiado**: `build.sh` compila por objetivos (`1`, `2`, `3-32`, `4-32`, `3-64`, `4-64`, `5`) con los dos toolchains, y copia a la SD el `armstub8-rpi4.bin` y los ficheros de la Pi 5 (`bcm2712*.dtb`, `overlays/bcm2712d0.dtbo`).
- **Nuevo**: `QEMU=1 ./build.sh` compila kernels de prueba para QEMU (con `ZX_QEMU`) en la carpeta `qemu/`.
- Probado en QEMU (Pi 3, 64 bits): arranque con la imagen en el núcleo 1, teclado USB, ayuda F1, configuración, 48K, +3, esxDOS sobre carpeta (crea y monta la imagen) y el `cmdline.txt` completo. En QEMU (Pi Zero, 32 bits): arranque y ayuda F1 con el toolchain y el Circle nuevos.

## 0.61

- **Nuevo**: en la configuración, las opciones que antes solo se podían escribir en `cmdline.txt`:
  - página 6: IP fija, máscara, puerta de enlace y DNS (se escriben con los números y el punto, y se comprueba que son IPs válidas), comprobar HTTPS y GPIO del casete;
  - página 7, nueva, "ROMs y carpetas": la ROM de cada máquina, del Interface 1, de esxDOS y la flash de la Spectranet (de la carpeta `roms`, solo las del tamaño correcto), y la carpeta de esxDOS.
- Probado en QEMU: escribir una IP y guardarla en `cmdline.txt`, el aviso de IP no válida y la página nueva.

## 0.60

- **Nuevo**: pantalla de unidades (F1 y luego U, o Alt+U): cinta, discos A: y B:, disco duro, cartucho del Interface 2 y microdrives 1 a 8, con el fichero metido en cada una. ENTER monta (el selector solo muestra los ficheros de esa unidad) y SUPR vacía. Por fin se puede meter un disco en la unidad B: desde el selector.
- **Nuevo**: "Disco duro al inicio" en la configuración (página 1), con las imágenes de la carpeta `hdd`; se guarda como `hdd=`.
- Probado en QEMU: montar un disco en B:, vaciarlo, el selector filtrado y la nueva opción.

## 0.59

- **Nuevo**: en la tarjeta de esxDOS sobre carpeta, los borrados se reflejan en los dos lados. Lo que borra el Spectrum desaparece de la carpeta; lo que se borra en la carpeta, de la imagen en el siguiente reset. Se apoya en la lista `hdd/esxdos.img.sync`; sin ella, o con un lado vacío, no se borra nada.
- Probado en QEMU: un fichero borrado en la carpeta desaparece de la imagen al arrancar, y uno borrado con `.rm` desaparece de la carpeta.

## 0.58

- **Quitado**: el menú de periféricos de la ayuda (tecla P). Los periféricos se conectan con Alt+T/X/L o en la página 5 de la configuración.
- **Cambiado**: el pie de la ayuda dice "ENTER cintas  C configuración  A acerca".
- **Documentación**: la guía de uso y pruebas, al día; `README.en.md`, `cmdline-en.hlp` y los `README.txt` en inglés; el README en español, revisado.

## 0.57

- **Nuevo**: modelo del altavoz del beeper tomado de Fuse (ULA, altavoz interno del 48K y televisor). Opción `speaker=auto|beeper|tv|off` ("Altavoz" en la configuración); en automático, el 16K/48K usan el altavoz interno y los demás el televisor.
- **Cambiado**: "Filtro del beeper" pasa a llamarse "Quitar pitido 1 bit".

## 0.56

- **Nuevo**: agradecimiento a Jordi (jbinary.itch.io) en los créditos.

## 0.55

- **Nuevo**: paso bajo de 4.º orden en 6 kHz para el beeper (`beeperfilter=`). Quita el pitido fijo de las rutinas de sonido de 1 bit (la portadora de unos 16 kHz de *We Are Vocoders* baja unos 50 dB).

## 0.54

- **Corregido**: al guardar la configuración (G) se escribían los valores del momento de nueve opciones (modelo, carga de cintas, borde…) en lugar de los del fichero. Ahora solo pasa a la configuración lo que se cambia con las teclas (F4, F6, F7, F9, F10, Alt+B/S/I/T/X/L), y la configuración vuelve a leer `cmdline.txt` al abrirse si no hay cambios pendientes.

## 0.53

- **Corregido**: la salida de sonido elegida (por ejemplo el jack) aparecía siempre como HDMI y se perdía al volver a guardar: Circle se queda la opción `sounddev`. La configuración lee ahora sus valores del propio `cmdline.txt`.

## 0.52

- **Nuevo**: en la Pi 2, 3, 4 y Zero 2 W, la ampliación de la imagen va en el núcleo 1 (`multicore=`, "Imagen en el núcleo 1"). Circle se compila con multinúcleo para esos modelos.
- **Nuevo**: Alt+D muestra el tiempo de cada cuadro en el núcleo 0 y en el núcleo 1.
- **Cambiado**: la carpeta `locales` ya no está en `excluir.txt` (se ve en la web).
- Probado: el reparto entre núcleos en el PC con hilos; falta en una Pi real.

## 0.51

- **Nuevo**: idiomas. Español (dentro del programa) e inglés (`locales/en.json`); `lang=` e "Idioma" en la configuración, con cambio al momento; también la web. Se pueden añadir idiomas copiando el JSON.
- **Nuevo**: fuente con las letras de Europa (acentos, ñ, ç, ¡¿, «», €, ß, ø y las más usadas de Europa central); el español lleva ya tildes, y los nombres de fichero de la SD se ven con sus acentos.
- **Nuevo**: `tools/i18n/actualizar.py`, que mantiene al día las traducciones en cada compilación.

## 0.50

- **Nuevo**: el autor, Shaeon (Carlos Palmero), en los créditos y el README.

## 0.49

- **Nuevo**: pantalla de licencia y créditos (F1 y luego A).

## 0.48

- **Corregido**: la Pi se congelaba al conectar la Spectranet a 127.0.0.1. Las conexiones TCP se hacen ahora sin parar la emulación, con un límite de unos 10 s, y las direcciones locales fallan al momento.
- **Nuevo**: reiniciar la Pi desde la configuración (R), con confirmación y aviso de cambios sin guardar.
- **Nuevo**: `RTC.SYS` propio para esxDOS, que le da la hora de la Pi (NTP).
- **Corregido**: nombres raros en el navegador de esxDOS (letras acentuadas que esxDOS pintaba como palabras del BASIC).

## 0.47

- **Nuevo**: RS232 del Interface 1, por el puerto TCP 2323 de la Pi (o a `saves/rs232.txt`).
- **Nuevo**: red ZX Net del Interface 1, por UDP 5050 entre Pi de la red local (emulación de SpectRusty).
- Probado: los dos en el PC; falta en la Pi.

## 0.46

- **Nuevo**: memoria LEC en los modelos de 128K, desde 48 BASIC.

## 0.45

- **Nuevo**: bloques TZX 0x26/0x27 (llamada a secuencias) y 0x28 (selección, con una lista para elegir qué cargar).

## 0.44

- **Nuevo**: la tarjeta de esxDOS es una carpeta de la SD (`esxdos/`, `esxdir=`); el emulador mantiene la imagen al día en los dos sentidos.
- **Corregido**: el sector de arranque de las imágenes FAT16 que crea el emulador, que colgaba a esxDOS.

## 0.43

- **Nuevo**: configuración desde el emulador (F1 y luego C), en seis páginas, con guardado en `cmdline.txt` (G).

## 0.42

- **Nuevo**: Alt+T y Alt+X conectan y desconectan la Spectranet y la divMMC; menú de periféricos en la ayuda (P, quitado en la 0.58).

## 0.41

- **Nuevo**: tarjeta de red Spectranet, con el firmware oficial ya instalado y su DHCP contestado por el emulador.

## 0.40

- **Nuevo**: `excluir.txt`, para ocultar ficheros y carpetas en el selector y la web.
- **Nuevo**: aviso al arrancar de las opciones mal escritas en `cmdline.txt`.

## 0.39

- **Corregido**: el borde enorme con scanlines se veía mucho más pequeño; ahora usa un aumento fraccionario a resolución nativa en la Pi 2, 3 y 4.

## 0.38

- **Corregido**: el CP/M 3.0 de la imagen "Mar Océana" no arrancaba: la tarjeta SD emulada pasa a ser SDSC o SDHC según el tamaño, con CRC real.
- **Nuevo**: menú de Mar Océana sin las opciones del ZX-Uno y controlador del CP/M para SDHC (experimental).

## 0.37

- **Nuevo**: divMMC con esxDOS 0.8.9, y los puertos de la tarjeta de la divMMC también en el +3e.

## 0.36

- **Corregido**: letras borrosas sin scanlines (`scaling_kernel=8` en `config.txt`) y tamaño de la imagen.

## 0.35

- **Nuevo**: los cursores y RePág/AvPág se repiten al mantenerlos pulsados en los menús.

## 0.34

- **Corregido**: "no arranca el chip WiFi": la WiFi se compilaba con otra versión de una estructura de FatFs.

## 0.33

- **Corregido**: cuelgue al abrir el selector con la red caída.

## 0.32

- **Cambiado**: con el teclado del +3, la entrada de cinta va por el GPIO15.

## 0.31

- **Nuevo**: entrada de cinta desde un casete real, por un GPIO (con un LM393) o por una tarjeta de sonido USB (Pi 4/400), con grabación a TZX (Alt+G).

## 0.30

- **Nuevo**: teclado real del +2A/+2B/+3 por GPIO (13 × 11, `gpiokbd=plus3`).

## 0.29

- **Nuevo**: servidores TNFS en el selector, para recorrer y descargar programas.

## 0.28

- **Cambiado**: solo las ROMs del 48K y del 128K van dentro del emulador; las demás se cargan de la carpeta `roms` de la SD.

## 0.27

- **Nuevo**: Spectrum +3e con disco duro en una tarjeta ZXMMC, y ROMs propias para todas las máquinas.

## 0.26

- **Nuevo**: Spectrum +3 con disquetera y discos `.DSK` (controlador uPD765 de MAME), protecciones incluidas.

## 0.25

- **Nuevo**: red por WiFi o cable, servidor web para gestionar la SD, hora por NTP y descarga de programas de ZXDB por HTTPS.

## 0.24

- **Nuevo**: diagnóstico del teclado (Alt+D).
- **Corregido**: lentitud en algunos casos.

## 0.23

- **Corregido**: los cartuchos de microdrive se grababan cada vez que se paraba el motor y podían atascar la emulación; ahora, tras 2 s parado y como mucho cada 3 s.

## 0.22

- **Corregido**: en el CP/M de LEC, la tecla de borrar del PC borra de forma limpia (en lugar del "rubout" del CP/M).

## 0.21

- **Corregido**: el ritmo del emulador dependía del audio (teclado demasiado sensible).
- **Nuevo**: test de velocidad (`utils/speedtest.tap`).

## 0.20

- **Cambiado**: el proyecto pasa a llamarse ZXMetalCircle.
- **Corregido**: las scanlines (la GPU no estira la imagen como se suponía).

## 0.19

- **Nuevo**: memoria LEC de 528 KB y el CP/M 2.2 de LEC sobre microdrives.

## 0.18

- **Nuevo**: Interface 1 con hasta 8 microdrives (.MDR y .MDV).

## 0.17

- **Nuevo**: grabar snapshots en .SNA y .SZX (`snapformat=`).

## 0.16

- **Nuevo**: tamaño del borde seleccionable (sin borde, estándar, completo, enorme).

## 0.15

- **Nuevo**: cartuchos del Interface 2 (.ROM).

## 0.14

- **Nuevo**: teclado Issue 2/3 y velocidad de emulación x1, x2, x4 y x10.

## 0.13

- **Nuevo**: reparto estéreo del AY (ABC, ACB, BAC, mono) y sonido de la carga.

## 0.12

- **Nuevo**: ULAplus (64 colores).

## 0.11

- **Nuevo**: modelos 16K y +2 gris.

## 0.10

- **Nuevo**: snapshots .Z80, .SNA y .SZX (carga) y .Z80 (grabación, F8).

## 0.9

- **Nuevo**: bloques TZX 0x18 (CSW) y 0x19 (datos generalizados), y grabación con SAVE en la SD.

## 0.8

- **Nuevo**: teclado Recreated ZX Spectrum por USB.

## 0.7

- **Nuevo**: Multiface One, 128 y 3.

## 0.6

- **Nuevo**: ratón Kempston con un ratón USB.

## 0.5

- **Nuevo**: mandos USB (hasta 4), con el esquema de ZXBaremulator.

## 0.4

- **Nuevo**: audio por GPIO12 y botón de NMI por GPIO.

## 0.3

- **Nuevo**: teclado real y dos joysticks Atari por GPIO (montaje de pastbytes).

## 0.2

- **Nuevo**: cintas TZX y teclas de función reorganizadas al estilo de ZXBaremulator.

## 0.1

- Primera versión: ZX Spectrum 48K, 128K y +2A sobre Circle, con la CPU z80cpp y la ULA, la contención y el AY de JSpeccy; cintas TAP, teclado USB, sonido por HDMI y jack, y selector de ficheros (F1). Probada en una Pi Zero emulada con QEMU.
