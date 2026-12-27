# Los snapshots del SAM Coupé (`.ssn`)

No conocemos un formato de snapshot común entre los emuladores del SAM Coupé, así que ZXMetalCircle lleva uno propio, el **`.ssn`** (*SAM snapshot*). Esta guía dice cómo se usa y cómo es por dentro, para que cualquiera pueda leerlo o escribirlo en otro programa.

## Cómo se usa

- **F8** graba el SAM como está en `snaps/`, con el nombre del disquete de la unidad 1: `snaps/juego_001.ssn`, `_002`… (o `snap_001.ssn`, sin disquete).
- **Se carga** como los demás: desde el navegador, la web o un ZIP, también desde otra máquina (pasa al SAM), y con `autorun=`. Si la memoria no es la misma (256K, 512K o la externa), cambia a la suya.
- **Con la disquetera en marcha no se graba**: sale «Espera a que pare la disquetera». Son unos dos segundos desde el último acceso.
- **Los disquetes no van dentro, solo su nombre.** Al grabar, lo escrito en ellos se guarda antes en sus ficheros. Al cargar, se vuelven a poner los que llevaba, y las unidades que estaban vacías se quedan vacías. Si uno ya no está en la SD, avisa («Falta su disquete: …») y sigue sin él. El contenido no se comprueba: si el juego ha escrito en el disco después, el snapshot verá el disco como está ahora.
- No se guardan las teclas pulsadas, el ratón ni la cinta.

## El fichero

Todos los números van con el byte bajo primero y sin signo, salvo donde se dice. Los tiempos son t-states de 6 MHz.

**Cabecera** (16 bytes):

| Byte | Tamaño | Qué es |
| --- | --- | --- |
| 0 | 8 | `SAMSNAP` y 1Ah |
| 8 | 1 | versión mayor: 1 |
| 9 | 1 | versión menor: 0 |
| 10 | 6 | a 0 |

Detrás van **los bloques**, uno tras otro. Cada uno empieza con 8 bytes: su nombre (4 letras) y lo que ocupan sus datos (4 bytes, sin contar estos 8).

**Las reglas**, para que los programas de hoy lean los ficheros de mañana:

- Un bloque que no se conoce se salta.
- Un bloque puede ser más largo de lo que dice esta guía: lo que sobra se ignora. Lo nuevo se añade siempre al final de un bloque o en un bloque nuevo, y sube la versión menor.
- La versión mayor solo sube si un programa de antes no podría entender el fichero. Uno con una versión mayor más alta no se carga.
- El orden da igual, menos el del último, que es siempre `CRC `.
- Tienen que estar `MACH`, `Z80 `, `ASIC`, todas las páginas `RAM ` y `CRC `. Sin los demás, esa parte se queda como tras un reset.

### `CREA`: quién lo ha hecho

El nombre y la versión del programa, en ASCII, sin 0 al final. Solo informa.

### `MACH`: la máquina (8 bytes)

| Byte | Tamaño | Qué es |
| --- | --- | --- |
| 0 | 2 | RAM interna, en KB: 256 o 512 |
| 2 | 1 | RAM externa, en MB: de 0 a 4 |
| 3 | 1 | a 0 |
| 4 | 4 | CRC-32 de la ROM (32 KB). Solo informa |

### `Z80 `: el procesador (30 bytes)

| Byte | Tamaño | Qué es |
| --- | --- | --- |
| 0 | 2 cada uno | AF, BC, DE, HL, AF', BC', DE', HL', IX, IY, SP, PC, MEMPTR (WZ) |
| 26 | 1 | I |
| 27 | 1 | R |
| 28 | 1 | modo de interrupción: 0, 1 o 2 |
| 29 | 1 | bit 0, IFF1; bit 1, IFF2; bit 2, parado en un HALT (PC es la dirección siguiente); bit 3, acaba de ejecutar EI |

Si se graba entre un prefijo DD o FD y su instrucción, PC y R son los del prefijo.

### `ASIC`: el vídeo, la paginación y los puertos (38 bytes)

| Byte | Tamaño | Qué es |
| --- | --- | --- |
| 0 | 4 | t-state del cuadro (de 0 a 119808; 0 es el principio de la INT de cuadro) |
| 4 | 1 | LMPR (puerto FA) |
| 5 | 1 | HMPR (FB) |
| 6 | 1 | VMPR (FC), sin el bit 7 |
| 7 | 1 | BORDER (FE, lo último escrito) |
| 8 | 1 | LINE (F9, lo último escrito) |
| 9 | 1 | LEPR (80h) |
| 10 | 1 | HEPR (81h) |
| 11 | 1 | ATTR (FF) guardado al apagar la pantalla |
| 12 | 1 | HPEN (1F8) guardado al apagar la pantalla |
| 13 | 1 | bits 0-3, cuadros desde el último cambio del FLASH; bit 4, el FLASH está invertido |
| 14 | 16 | CLUT (F8): los 16 colores, de 0 a 127 |
| 30 | 4 | lo que le falta al ASIC para despertar tras un reset (0: ya está) |
| 34 | 4 | lo que le falta al byte que sale por el MIDI, hasta poder mandar otro (0: no sale ninguno) |

### `SAA `: el sonido, el SAA1099 (88 bytes)

Los tiempos de este bloque son ciclos del chip, a 8 MHz (4 por cada 3 t-states), y llevan signo.

| Byte | Tamaño | Qué es |
| --- | --- | --- |
| 0 | 4 | hasta dónde ha llegado el chip, desde el principio del cuadro (puede ser algo negativo) |
| 4 | 1 | el registro elegido (0-31) |
| 5 | 1 | bit 0, sonido encendido (registro 28, bit 0); bit 1, parado (registro 28, bit 1) |
| 6 | 1 | registro 20: canales con tono |
| 7 | 1 | registro 21: canales con ruido |
| 8 | 6 × 9 | los seis canales (abajo) |
| 62 | 2 × 9 | los dos ruidos (abajo) |
| 80 | 2 × 4 | las dos envolventes (abajo) |

Cada **canal** (9 bytes): su registro de volumen; el tono que suena; el último tono escrito; la octava que suena (bits 0-2) y la última escrita (bits 4-6); un byte con el nivel de la onda (bit 0), si hay un tono u octava esperando a que cambie (bit 1) y si en ese cambio solo entra la octava (bit 2); y, en 4 bytes, lo que le falta para cambiar de nivel.

Cada **ruido** (9 bytes): su origen (0, 31,25 kHz; 1, 15,6; 2, 7,8; 3, el tono del canal 0 o 3); el registro de desplazamiento (4 bytes; suena el bit 0); y lo que falta para el siguiente paso (4 bytes; con el origen 3, está parado).

Cada **envolvente** (4 bytes): lo que hace ahora, con los bits de su registro (24 o 25); un byte con si ha acabado (bit 0), si hay otro valor esperando (bit 1) y si va por la segunda mitad de la onda (bit 2); la posición, de 0 a 15; y el valor que espera.

### `FDC `: el controlador de una unidad (8 bytes; uno por unidad)

| Byte | Qué es |
| --- | --- |
| 0 | la unidad: 0 o 1 |
| 1 | registro de pista |
| 2 | registro de sector |
| 3 | registro de datos |
| 4 | los bits de error del estado (3 a 6, y el 2) |
| 5 | bit 0, la última orden fue de mover la cabeza; bit 1, iba hacia el centro |
| 6 | la pista donde está la cabeza |
| 7 | la cara |

Siempre parado: sin una orden a medias y con el motor apagado.

### `DISK`: el disquete de una unidad

Un byte con la unidad (0 o 1), otro a 0 y, hasta el final, la ruta del fichero desde la raíz de la SD, en UTF-8, sin 0 al final (`juegos/sam/juego.mgt`). Sin ruta: un disquete nuevo, formateado y vacío. Si una unidad no tiene bloque `DISK`, está vacía.

### `ATOM`: el disco duro

Solo si llevaba un Atom Lite: un byte con su registro elegido (lo último escrito en el puerto F5), otro a 0 y la ruta de la imagen, como en `DISK`. Lo que hay en el disco no va en el snapshot. Los programas que no conozcan este bloque pueden saltárselo.

### `SID `: el SID (148 bytes)

Solo si el programa lo ha usado. Los 25 registros, del 0 al 24, y 7 bytes a 0; y luego, en números de 4 bytes: el último valor escrito y los ciclos que le quedan, y por cada voz: el acumulador, el registro de desplazamiento del ruido, el contador de la envolvente y su periodo, el contador exponencial y su periodo, el nivel de la envolvente, su fase (0 ataque, 1 caída y sostenido, 2 relajación) y si se ha quedado en cero (1). Son los de reSID.

### `BLUE`: el Blue Alpha Sampler (4 bytes)

Solo si se ha usado: el último dato, el último valor del puerto B, los avisos (bit 0, listo; bit 1, el reloj) y un 0.

### `RAM `: una página de 16 KB

Un byte con la página (de 0 a 31; en el de 256K, de 0 a 15), otro con cómo va (0, tal cual; 1, comprimida con zlib, RFC 1950) y los datos.

### `XRAM`: una página de la memoria externa

Igual que `RAM `, con la página de 0 a 63 por cada MB (hasta 255). Es la que ven LEPR y HEPR. Si falta alguna, queda como al encender.

### `CRC `: el final (4 bytes)

El CRC-32 (el de los ZIP) de todo lo que hay antes de este bloque, desde el primer byte del fichero. Si no coincide, el fichero está cortado o estropeado y no se carga.

## Leerlo desde Python

```python
import struct, zlib

d = open('juego_001.ssn', 'rb').read()
assert d[:8] == b'SAMSNAP\x1a' and d[8] == 1
pos, ram = 16, {}
while pos < len(d):
    name, size = d[pos:pos + 4], struct.unpack_from('<I', d, pos + 4)[0]
    data = d[pos + 8:pos + 8 + size]
    if name == b'RAM ':
        ram[data[0]] = zlib.decompress(data[2:]) if data[1] else data[2:]
    elif name == b'CRC ':
        assert struct.unpack('<I', data)[0] == zlib.crc32(d[:pos])
    elif name == b'Z80 ':
        print('PC = %04X' % struct.unpack_from('<H', data, 22))
    pos += 8 + size
```

En el código del emulador está en `src/samstate.cpp`.
