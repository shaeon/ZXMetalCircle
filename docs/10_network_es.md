# Red

*Guía de ZXMetalCircle. Índice de guías: [docs](README.md). Qué es el emulador: [README](../README_es.md).*

## Red: WiFi, servidor web y hora

**Modelos**: WiFi en la Raspberry Pi 3, 3B+, 3A+, 4, 400, Zero W y Zero 2 W, y **en pruebas en la Pi 5 y la 500** (Circle avisa de que en la Pi 5 la WiFi puede ser inestable con una pantalla HDMI a la vez; su firmware, `brcmfmac43455-sdio.raspberrypi,5-model-b.*`, va también en `firmware`). Las Pi con conector de red (1B, 2B, 3B, 4, 5) también pueden usar cable, igual que un adaptador USB de red compatible con Circle. Con `net=auto` se usa la WiFi si hay alguna red guardada en `wpa_supplicant.conf`; para forzar el cable, `net=eth`.

**Configurar la WiFi desde la Pi**: Alt+F1 (o F1 y luego C), página 7 «Red y hora», y ENTER en **«Red WiFi»**:
1. La Pi busca las redes de alrededor (unos segundos) y salen **de más a menos señal**: el nombre, la señal (**buena** en verde, **regular** en amarillo, **mala** en rojo) y si tiene **clave**, es **abierta** o ya está **guardada**; la conectada lleva `*`. Debajo, las guardadas que no se ven («sin señal»), **«Otra red (oculta)...»** para escribir el nombre de una red oculta (tal cual: las mayúsculas cuentan) y **«Buscar otra vez»**. Busca también si la Pi arrancó por cable o sin red: entonces arranca solo el chip WiFi para buscar. Solo salen las redes de 2,4 GHz.
2. Elige una red nueva y escribe su **contraseña** (si es abierta, se guarda directamente) (de 8 a 63 caracteres; vacía si la red es abierta). Se ve mientras se escribe, para comprobar que está bien; **TAB** la oculta o la vuelve a mostrar. Mayúsculas con Mayúsculas o CAPS SHIFT; símbolos con Ctrl o SYMBOL SHIFT, como en el Spectrum: además de los de los nombres de fichero, `* ? / : < >` (SS + B, C, V, Z, R, T) y, en modo extendido, `| \` (S, D).
3. **«Guardada. Para conectar, reiniciar»**: **Reiniciar ahora** o **Más tarde**. La red recién guardada es la primera, la de más prioridad. Si «Red» estaba en «cable» o «no», pasa a «automática» (y se guarda al reiniciar).

Con una red guardada, ENTER da **Conectar** (pasa a ser la primera y pregunta si reiniciar), **Cambiar la contraseña** (empieza con la que tiene, para corregirla) y **Olvidar esta red**; arriba se ve su contraseña. Caben 8 redes. **«País WiFi»** (debajo) dice en qué país se usa, porque cambia los canales permitidos: al principio, el del idioma (España para el español). Nada de esto se hace solo: hay que abrirlo desde el menú. El firmware del chip WiFi ya va en la carpeta `firmware` de la SD.

**A mano**: también se puede escribir `wpa_supplicant.conf` en la SD (hay un ejemplo, `wpa_supplicant.conf.ejemplo`). Solo valen redes de 2,4 GHz con WPA/WPA2. La Pi conserva lo que haya escrito a mano que no entienda (comentarios, `proto=`, `bssid=`...) y, al guardar, deja el anterior como `wpa_supplicant.conf.bak`. Si el fichero tiene un error (una red sin cerrar, por ejemplo), no lo toca y lo dice.

Al arrancar, la conexión se hace en segundo plano y la ayuda (F1, línea "Red:") dice en qué paso está: **buscando** la red, **conectando** a ella, **conectada, esperando IP** o que la red **rechaza la contraseña** (esto, además, sale abajo en cuanto pasa). Cuando está lista, aparece un mensaje con la dirección, por ejemplo `WiFi http://192.168.1.50`. Si a los dos minutos no ha conectado, sale una vez el aviso «Sin WiFi aún: sigue probando o reinicia»: sigue intentándolo solo, y si no lo consigue, reiniciar la Pi suele arreglarlo. La línea de F1 se pone al día también con la ayuda abierta.

**Si no conecta**: pon **«Registro WiFi»** (página 7) en «sí», o `wifilog=1` en `cmdline.txt`, y reinicia. Desde ese arranque se va apuntando en `SD:/wifi-diag.txt` (se añade a lo que haya) cada intento de conexión, los cortes con su motivo, si la red rechaza la contraseña, lo que dice el chip WiFi (por qué falla un intento y los avisos de su firmware) y el estado que se ve en F1, cada línea con los segundos desde el arranque. Con «detallado» (`wifilog=2`) se apunta también todo lo que hace wpa_supplicant por dentro (qué redes ve en cada búsqueda y por qué elige o descarta cada una), y en cada búsqueda del chip, cuántos resultados ha tenido. El fichero no pasa de 4 MB; cuando acabes, vuelve a ponerlo en «no».

**Operaciones largas**: la red y la emulación comparten el núcleo 0, así que mientras se lee o se escribe un fichero grande (desde 32 KB) por la web, o se busca o descarga de ZXDB (HTTPS), la emulación se para un momento. Durante ese rato se ve un aviso abajo, por ejemplo "Red: enviando juego.tap (512 KB)" o "Red: descargando de ZXDB...".

**Servidor web**: abre esa dirección en el navegador del PC o del móvil. Desde ahí puedes:
- recorrer las carpetas de la SD;
- **cargar** un fichero en el Spectrum **pulsando su nombre**: hace lo mismo que elegirlo en el navegador de ficheros de la Pi (cinta, snapshot, cartucho, microdrive, disco del +3 o disco duro). Los ficheros que el emulador no sabe cargar salen sin enlace. Con un disco duro (`.hdf`, `.img`, `.vhd`, `.raw`) se pide confirmación, porque montarlo reinicia el Spectrum;
- **ver el contenido de un ZIP** pulsando su nombre, y **cargar** el fichero de dentro que quieras pulsando el suyo (sin tener que elegirlo en la pantalla de la Pi). Los discos y microdrives de un ZIP se sacan a `tmp`, como desde la Pi; si ya estaba ahí, se pregunta en la pantalla de la Pi si usar el que hay o sobrescribirlo;
- **descargar** cualquier fichero, sea del tamaño que sea (por ejemplo tus partidas, snapshots, cartuchos de microdrive o una imagen de disco duro): se manda a trozos según se lee de la tarjeta;
- **subir** varios ficheros a la vez a la carpeta en la que estés, sin límite de tamaño (el de FAT32: 4 GB por fichero). Cada fichero se escribe en la tarjeta según llega, con otro nombre, y solo al llegar entero toma el suyo: si se corta, no queda a medias. Mientras sube, un recuadro dice por qué fichero va, cuánto lleva del total, a qué velocidad y cuánto queda (también en el título de la pestaña), con un botón para cancelar; en el móvil va pegado abajo. Los ficheros también se pueden **arrastrar** a la zona de debajo del botón. En la Pi, abajo, sale «Red: guardando…» con lo que lleva. Sin JavaScript, la subida va como siempre, sin el recuadro;
- **renombrar** ficheros y carpetas;
- **mover** ficheros y carpetas: «mover» lo marca, vas a la carpeta de destino y pulsas «Pegar aquí» (o «Cancelar»). Es inmediato, porque no se copia: solo cambia de carpeta;
- **sustituir** un fichero por otro que eliges en tu ordenador (pide confirmación);
- **borrar** ficheros y carpetas vacías (pide confirmación) y **crear carpetas**;
- **editar** los ficheros de texto (`.txt`, `.pok`, `.cfg`, `.ini`, `.md`…, de hasta 256 KB) en la propia página: ver más abajo.

En el móvil, las acciones de cada fila salen al pulsar **⋮** (un toque fuera cierra el menú); en el ordenador, directamente en la fila.

**Lo que no se puede tocar desde la web** (no se puede renombrar, mover, sustituir ni borrar):
- **Lo que está usando el emulador**: un disco del +3 o un microdrive puesto, el disco duro montado (por defecto, `hdd/esxdos.img`) y la cinta puesta si los SAVE van a la SD. Sale como «en uso»: sácalo primero.
- **Lo del sistema**, que sale como «protegido»: los ficheros del arranque de la raíz (kernels, firmware, `config.txt`, `cmdline.txt`…), las carpetas que usa el emulador (`roms`, `saves`, `snaps`, `descargas`, `joysticks`, `hdd`…, aunque su contenido sí se puede tocar, por ejemplo para añadir tus ROMs o borrar partidas) y todo lo de `overlays`, `firmware`, `certs`, `locales` y `update`. Si necesitas cambiar algo de eso desde la web (por ejemplo, subir un kernel), pon **«Ficheros del sistema» en «sin proteger»** en la página 9 de la configuración (o `webprotect=0`): entonces se puede, pero cada operación sobre algo del sistema pide confirmación. Esa opción solo se cambia en la propia Pi, no desde la web. Lo que está en uso sigue protegido siempre.

**El depurador.** Con **«Depurador por web»** en «sí» (página 9, `debugweb=`; de fábrica «no», al momento, solo en la Pi), arriba sale «Depurador» (solo con los Spectrum). Arriba, «Pausa» y «Seguir» (lo mismo que la tecla Pausa en la Pi), y en pausa «Paso» (una instrucción), «Saltar llamada» (como «Paso», pero un CALL, RST, DJNZ, LDIR y demás repetidas o HALT se hacen enteros y para en la instrucción de después), «Salir de la rutina» (hasta el RET que vuelve de la rutina en la que está) y «Avanzar un cuadro» (hasta el final del cuadro y vuelve a parar); al lado, el modelo, el cuadro, el t-state con su línea y columna de la pantalla, el modo de interrupción y MEMPTR. Debajo:
- **Registros**, también los alternativos, y las banderas una a una; en amarillo, lo que ha cambiado desde la última parada. **Memoria y paginación**: qué hay en cada trozo de 16 KB (ROM, banco de RAM, la pantalla, o divMMC y demás encima) y, en los 128K y +3, el 7FFD y el 1FFD.
- **Desensamblado** alrededor del PC (resaltado), con los nombres de las rutinas de la ROM del 48K (los de «The Complete Spectrum ROM Disassembly» de Ian Logan y Frank O'Hara, también con la ROM de BASIC del 128K y del +3) y de las variables del sistema. En el cuadro se puede poner una dirección, un registro o un nombre (`KEY-INPUT`); `PC` vuelve a seguir al PC.
- **Pila**: los últimos 16 valores desde SP; los que son la vuelta de un CALL lo dicen (con el nombre de la rutina), los que podrían ser la de un RST salen con interrogaciones y los demás (los PUSH), tal cual. Debajo, la cadena de llamadas.
- **Memoria** en hexadecimal y texto, desde una dirección, un registro o un nombre; en los 128K, también de un banco de RAM.
- **Lo que ve la CPU**: el desensamblado, la memoria, la pila y el historial enseñan lo que lee el Z80, también con la divMMC, la Spectranet o el Multiface encima de la ROM (leerlo desde aquí no pagina la divMMC ni toca la Spectranet; el W5100 de la Spectranet sale como FF). En «Memoria y paginación», cada zona dice qué hay, en trozos de 8 KB (o de 4 KB con la Spectranet) cuando no es lo mismo: RAM n (pantalla), ROM n, sin memoria (la parte de arriba del 16K, se lee FF), ROM y RAM del Multiface, ROM de la divMMC y su RAM con el banco (y si es de solo lectura), ROM del TR-DOS, del Interface 1, cartucho del Interface 2, LEC, Dock y EXROM de los Timex, ProfROM y las páginas de la Spectranet. Los nombres de la ROM del 48K solo salen cuando lo que se ve es esa ROM.
- **Puntos de parada** (hasta 16): un clic a la izquierda de una línea del desensamblado pone o quita uno (sale un ● rojo); también se escriben abajo, con una dirección, un registro o un nombre de la ROM y, si quieres, `:banco` para que pare solo con ese banco puesto (`C000:4`: el banco 4 de RAM; en 0000-3FFF es el número de ROM) o con lo que tape la ROM: `:mf` (Multiface), `:div` (divMMC), `:trdos`, `:if1`, `:if2`, `:snet`, `:lec`, `:dock`, `:exrom` (`0066:mf`: solo con el Multiface puesto). Al llegar a uno, la máquina se para justo antes de esa instrucción, aunque sea a mitad de un cuadro, y arriba dice «Parado en el punto …». Un doble clic en una línea es «seguir hasta aquí».
- **Vigilancias** (hasta 8): paran cuando el programa lee o escribe en la memoria (una dirección o `desde-hasta`, también con nombres) o usa un puerto, de entrada, de salida o los dos (`FE`: solo la parte baja; `7FFD`: entero; `7FFD&8002`: los bits de la máscara). Para justo después de la instrucción que lo hizo; arriba dice qué ha pasado («Escritura en 5C08 = 42 (lo hizo 10B5)») y en el desensamblado esa instrucción sale recuadrada. Leer cuenta las lecturas de datos, no el código que se ejecuta (para eso están los puntos de parada).
- **Condiciones y contador**: en un punto de parada o una vigilancia se puede poner una condición (un registro, `A`, `HL`, `IX`…, o en las vigilancias `V`, el valor leído o escrito; con `&máscara` si hace falta; `=`, `!=`, `<`, `>`, `<=` o `>=`; y un número en hexadecimal: `A=05`, `HL>=4000`, `V&10=10`) y «cada» cuántas veces parar (`10`: la décima vez, la vigésima…). En la lista sale cuántas veces se ha cumplido. Volver a poner el mismo punto cambia su condición.
- **Parar en una línea del cuadro** (hasta 4): una línea y una columna (en t-states, como las de arriba); para antes de la primera instrucción que empieza en ese momento o justo después, en cada cuadro. Debajo dice en qué línea empieza el papel con ese modelo (la 64 en el 48K). Sirve para efectos de borde y raster: ver qué hace el programa mientras la ULA dibuja esa línea.
- **Historial** (debajo de la pila): con «Guardar» marcado, apunta las últimas 256 instrucciones por las que pasa el programa (sin repetir la misma seguida: HALT, LDIR…) y, en pausa, las enseña con la de ahora al final. Sirve para ver de dónde viene cuando llega a un sitio raro por un JP o un JR, que no dejan nada en la pila. Mientras está marcado, el depurador mira cada instrucción (algo más lento).
- **Registros del AY** (debajo de la memoria): de cada canal, el periodo, la nota (`la4` = 440 Hz) y su frecuencia, el volumen (o «env») y si suenan el tono y el ruido; el periodo del ruido, la envolvente (periodo, forma y frecuencia) y los 16 registros, con el elegido marcado. Con TurboSound, los dos chips y cuál es el activo.
- **Puertos usados**: con «Apuntar» marcado, cada puerto distinto que el programa lee o escribe (hasta 64): cuántas entradas y salidas, el último valor, la instrucción que lo usó la última vez y qué suele haber en ese puerto (ULA, Kempston, AY, paginación, divMMC…; es lo normal en un Spectrum, no lo que tenga puesto el emulador). El ◉ pone una vigilancia en ese puerto. «Vaciar» empieza de nuevo. Sirve, por ejemplo, para saber dónde lee el juego el joystick y por qué puerto.
- **Mapa de memoria**: con «Recoger» marcado, una imagen de los 64 KB (un punto por byte, 256 por fila) con lo que el programa ha leído (verde), escrito (rojo) o ejecutado (azul) en el último cuadro; con «Acumular», desde que se marcó (o desde «Vaciar»). Al pasar el ratón dice la dirección, su nombre y qué se ha hecho; un clic la enseña en la memoria (y en el desensamblado si es código). Leer incluye los bytes de las instrucciones que no son el código de operación.
- **Cambiar** en pausa: un clic en un registro para escribir otro valor, en una bandera para cambiarla, o en un byte de la memoria (se pueden escribir varios seguidos, `3E 05 C9`; al terminar sigue en el siguiente). Se escribe como lo haría el Z80: en la ROM no cambia nada.
- **Símbolos…**: un fichero con los nombres de tu programa (`.sym`, `.map`…: `NOMBRE EQU valor`, `NOMBRE = valor`, `NOMBRE: valor` o `valor NOMBRE`, como los de sjasmplus, pasmo o z88dk). Los nombres salen en el desensamblado, la pila y la memoria y se pueden escribir en los cuadros; mandan sobre los de la ROM. Se queda en el navegador para la próxima vez; la × lo quita.
- **Guardar bloque…** en la memoria: desde una dirección y cuántos bytes (en hexadecimal, hasta 64 KB; con un banco elegido, de ese banco) a un fichero en tu ordenador.
- Un clic en una dirección la enseña en el desensamblado y en la memoria (con Mayúsculas, solo en la memoria).
- Teclas (fuera de los cuadros de texto): **G** seguir, **P** pausa, **S** paso, **N** saltar llamada, **U** salir de la rutina, **F** avanzar un cuadro, **B** punto de parada en el PC; también F5, F10, F11 y Mayúsculas+F11 como en otros depuradores.
Parada a mitad de cuadro, la pantalla de la Pi enseña el último cuadro entero y no suena. Con la web en solo lectura se mira (y se guardan bloques), pero no se para, ni se avanza, ni se ponen puntos o vigilancias, ni se cambia nada. Al poner «Depurador por web» en «no» se quitan los puntos de parada, las vigilancias y las líneas, y se apagan el historial, los puertos usados y el mapa de memoria.

**El registro.** Con **«Registro por web»** en «sí» (página 9 de la configuración, `weblog=`; de fábrica «no», al momento, solo en la Pi), arriba sale «Registro»: lo que el emulador va apuntando (lo mismo que sale por el puerto serie o va a `registro.txt` con `logsd=`), desde el arranque y en directo, cada segundo; baja solo salvo que hayas subido a leer algo. Los avisos salen en amarillo y los errores en rosa. «Pausa» la deja quieta (la Pi sigue apuntando; al seguir llega lo que falte), el cuadro de texto filtra (`web`, `tape`, `ukbd`…), «Solo avisos y errores», «Ajuste de línea», «Limpiar» (solo la página) y «Descargar» (todo lo guardado, como `registro.txt`, sin colores). Se guardan los últimos 256 KB: si se ha perdido algo, una línea gris lo dice. Va con la misma contraseña que lo demás y también con la web en solo lectura. Puede llevar la IP, el nombre de la red WiFi o los ficheros que cargas, nunca contraseñas.

**La configuración.** «Configuración», arriba en la página de ficheros, tiene las mismas páginas que F1, C (en el móvil, en un menú ☰), con cada opción en una lista o, la IP y el servidor de hora, para escribirla. «Opciones del modelo» va al final de «Máquina», con las del modelo elegido, y el modelo se elige en una sola lista con todos (agrupados por marca; los que no tienen su ROM, sin poder elegirse). En gris, como en la Pi, lo que no se usa con lo elegido; con `*`, lo que se aplica al reiniciar. «Aplicar» hace los cambios como desde el menú (cada uno al momento, si se puede), sin guardarlos: se pierden al reiniciar la Pi. «Aplicar y guardar», además, los guarda en `cmdline.txt` (y en `config.txt` el escalado de la GPU y el modo HDMI), como G; el de antes queda en `cmdline.bak`. Mientras haya cambios aplicados sin guardar (hechos en la web, en el menú o con las teclas), arriba sale un aviso con «Guardar». En «Máquina», si la máquina de ahora no es la de «Modelo al arrancar» (por haber cargado un snapshot, un disco duro…), se dice cuál va y qué fichero la ha puesto.
- Si en la Pi está abierta la configuración con cambios sin guardar, no se cambia nada y se avisa: hay que guardarlos o descartarlos antes. Antes de enseñarla, si en la Pi no hay cambios pendientes, se vuelve a leer `cmdline.txt` (por si se ha cambiado con el editor). Los cambios hechos con las teclas (F4, F6…) que aún no se hayan guardado se guardan también, como con G.
- Lo de la propia web (página web, contraseña, ficheros del sistema, configuración y edición por web) sale pero no se puede cambiar desde ella: solo en la Pi, para que nadie pueda abrirla desde la red. Con `web=ro` se ve, pero no se cambia nada.
- **«Configuración por web»** (página 9, `webconfig=`): «sí» (de fábrica) o «no» (sin el enlace ni la página). Al momento, solo en la Pi.
- Una opción nueva del emulador sale aquí sola: la página se hace con la misma tabla que la configuración de la Pi.

**El editor de textos.** «editar», en las acciones de un fichero de texto, lo abre en la página. «Guardar» (o Ctrl+S) lo escribe como estaba: en la misma codificación (UTF-8, o Latin-1 en los `.pok` antiguos; lo que no cabe en Latin-1 queda como `?`) y con los mismos finales de línea (los de Windows, CRLF, se mantienen). «Ajuste de línea» parte en la pantalla las líneas largas (al guardar no cambia nada) y «Ver saltos de línea» marca cada salto con un ↵ y el final del fichero con un ▪, para saber si has metido un ENTER; el navegador recuerda cómo las dejas. Si sales con cambios sin guardar, el navegador avisa.
- `cmdline.txt` es una sola línea: se ve partida para que quepa, y si escribes un salto de línea se avisa y al guardar pasa a espacio. Al guardarlo se comprueban sus opciones, como al arrancar, y se avisa de las que no conoce (por ejemplo, «scanline=1»). Se aplica al reiniciar la Pi.
- Lo del sistema (`cmdline.txt`, `config.txt`…) solo se puede editar con «Ficheros del sistema» en «sin proteger»; si no, se abre para verlo. Al guardarlo, el de antes queda como `.bak` (`cmdline.bak`, `config.bak`): si la Pi no arranca, se puede volver a él desde un ordenador.
- **«Editar textos por web»** (página 9 de la configuración, `webedit=`): «sí» (de fábrica), «solo ver» (sale «ver» en vez de «editar», y el texto no se puede cambiar) o «no» (ni lo uno ni lo otro). Se cambia al momento, solo en la propia Pi. Con `web=ro` solo se ve.
- Para guardar no hace falta JavaScript; los ↵, el ajuste de línea y Ctrl+S sí lo usan.

Las subidas se escriben primero en un fichero temporal, y solo al terminar sustituyen al que había: si algo falla a mitad, no se pierde el original. Y todo lo que cambia algo lleva un código de seguridad que solo conoce la propia página, para que una página de fuera no pueda hacerlo con un enlace escondido: si alguna vez sale «Petición caducada», vuelve a cargar la página (pasa, por ejemplo, tras reiniciar la Pi).

Además, se anuncia en la red local (mDNS) como servicio web "ZXMetalCircle".

**Proteger la página** (F1, C, página 9, o en `cmdline.txt`):
- `web=0` la apaga del todo (ni siquiera se arranca el servidor); en F1 la línea de la red dice "(web apagada)".
- `web=ro` la deja en **solo lectura**: se puede ver la SD, bajar ficheros, buscar en ZXDB y mandar cargar un juego, pero no subir, borrar, renombrar, mover, sustituir, crear carpetas ni descargar de ZXDB a la SD (esas opciones ni aparecen).
- `webpass=` pone una **contraseña** (en la configuración se escribe con letras minúsculas y números, y se ve como `********`). La página la pide una vez y entonces crea una clave de sesión al azar que va en los enlaces y formularios (el servidor web de Circle no da acceso a cookies ni a la contraseña del navegador). Las claves se pierden al apagar la Pi; tras 5 intentos fallidos hay que esperar 30 s. Va sin cifrar (HTTP): protege de curiosos de tu red, no de alguien que la espíe.

**Hora**: se toma por NTP de `pool.ntp.org`, o del servidor que se ponga en `ntp=` (configuración, página 7, «Servidor de hora»; «automático» es `pool.ntp.org`): un nombre o una IP, por ejemplo el router o un servidor de hora de tu propia red. Se aplica al reiniciar; el registro dice cuál se usa («NTP server: ...»). Los ficheros que grabes (SAVE, snapshots, microdrives) llevan fecha y hora reales. La zona se ajusta con `tz=` y el horario de verano europeo se aplica solo (`dst=1`, «automático»); con `dst=on` («sí») siempre se suma una hora y con `dst=0` («no»), nunca.

**Zero W**: tiene un solo núcleo, así que la WiFi le quita tiempo a la emulación. Al conectar (el cifrado WPA es costoso) y mientras subes o bajas ficheros puede haber cortes breves de imagen o sonido; el Spectrum no se retrasa, porque el emulador salta cuadros si hace falta. En reposo no se nota. Al arrancar con WiFi en una Zero W aparece un aviso.

## Buscar y descargar programas (HTTPS)

En la página web del emulador hay un buscador: escribes un título y busca en **ZXDB**, la base de datos de Spectrum Computing, a través de la API de ZXInfo.
- Solo salen programas de Spectrum: ni ZX81, ni SAM Coupé, etc.
- Para cada uno se elige el mejor fichero disponible, por este orden: TZX, TAP, Z80, SNA, SZX, DSK, CSW…
- Con "**descargar y cargar**", el emulador lo baja de spectrumcomputing.co.uk, lo descomprime si viene en ZIP, lo guarda en la carpeta **`descargas`** de la SD y lo carga en el Spectrum. Si hace falta, cambia de modelo, por ejemplo al +3 para un `.DSK`.

**También desde el propio emulador**, sin la página web: en el navegador de ficheros (F1 y ENTER), con red, la línea **«Buscar en internet (ZXDB)»** aparece al principio de la raíz de la SD, y **F3** lleva directo a ella desde cualquier carpeta.
1. Escribe el título, o una parte, con letras, números y espacios: no hacen falta guiones ni puntos (para *R-Type* basta con `R TYPE`).
2. Sale una lista con los resultados: título, año, editora y el formato del fichero. Los que no tienen fichero en ZXDB lo indican.
3. Al elegir uno, se descarga y se carga, igual que con «descargar y cargar» en la web, y queda en la carpeta `descargas` para la próxima vez. ESC en la lista hace otra búsqueda; ESC al escribir vuelve al navegador.

**Cómo funciona**:
- `src/download/httpsclient.cpp` es un cliente HTTP/1.1 con redirecciones y respuestas "chunked".
- **Mbed TLS 3.6** (`third_party/mbedtls`, licencia Apache-2.0) cifra la conexión con TLS 1.2. Su configuración está en `zxmc_config.h`: ECDHE/RSA, AES-GCM, ChaCha20.
- `src/download/zxinfo.cpp` interpreta el JSON con **jsmn** (MIT) y descomprime los ZIP con el descompresor propio del emulador.
- Las conexiones se hacen en una tarea de Circle con 128 KB de pila, así que el Spectrum sigue funcionando mientras tanto.

**Certificados**: el certificado del servidor se comprueba con la lista de autoridades raíz de Mozilla, en `certs/cacert.pem` de la SD. No se comprueba la fecha de caducidad, porque Mbed TLS se ha compilado sin reloj. Con `tlsverify=0` no se comprueba nada; úsalo solo si falla por un certificado y te fías de la red.

**Probado**: en el PC, con los mismos ficheros y sockets normales, la búsqueda y la descarga funcionan contra los servidores reales (Manic Miner, Head over Heels…). También en la Pi.

## Servidores TNFS (Spectranet) en el selector

Con la red en marcha, la raíz del selector (F1) tiene una primera entrada **`[Internet (TNFS)]`**:
- Dentro aparecen los servidores TNFS de Spectrum de `SD:/tnfs.txt`: por defecto tnfs.markround.com (más de 16.000 programas), vexed4.alioth.net, tnfs.millhill.org y tnfs.bytedelight.com.
- Se recorren como carpetas de la SD.
- Al elegir un fichero, se descarga a **`SD:/descargas/<servidor>/`** y se carga como cualquier otro: cinta, snapshot, `.DSK`…

**Cómo funciona**:
- TNFS es el sistema de ficheros en red de Spectranet: UDP, puerto 16384.
- `src/tnfs.cpp` implementa la parte de lectura: MOUNT, OPENDIR/READDIR, STAT, OPEN/READ/CLOSE y UMOUNT, con reintentos y respetando el tiempo mínimo que pide el servidor.
- Para que las listas largas no tarden, usa **OPENDIRX/READDIRX**, que devuelven muchas entradas por datagrama y si son carpetas. Si el servidor no los conoce, usa el método clásico y pregunta con STAT solo por lo que no tiene extensión de fichero.
- Mientras se habla con el servidor, el menú muestra "Conectando…", "Leyendo la lista…" o "Descargando…".

Con la **Spectranet** emulada (ver su sección), el Spectrum también usa estos servidores directamente.

**Probado**: en el PC, el cliente contra el servidor de referencia `tnfsd`:
- listado de la raíz y de subcarpetas, con READDIRX y con el método clásico;
- STAT de ficheros y carpetas;
- descarga byte a byte idéntica de un `.DSK` de 128 KB;
- nombres con espacios y errores.

También usado en la Pi.
