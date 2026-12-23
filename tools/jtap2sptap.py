#!/usr/bin/env python3
# jtap2sptap.py - Pasa un .tap del Jupiter Ace al formato del Spectrum, o al revés
#
# Autor: Pedro Gimeno (la idea y la primera versión); limpieza y el paso al
# revés, Shaeon (Carlos Palmero) para ZXMetalCircle.
# Licencia: CC0 1.0 (dominio público). En la medida que la ley lo permita, el
# autor renuncia a todos sus derechos sobre este programa:
# https://creativecommons.org/publicdomain/zero/1.0/
# SPDX-License-Identifier: CC0-1.0
#
# En la cinta, el Ace pone delante de cada bloque un byte de tipo, como el
# Spectrum: 00 en la cabecera y FF en los datos. El .tap del Ace (el de
# EightyOne, SpudACE y MAME) no lo lleva; el del Spectrum, sí. Así un .tap
# del Ace se puede usar con las herramientas del Spectrum (y al revés: el
# .tap que sale de pasar a fichero el audio de una cinta del Ace con ellas).
# La suma de cada bloque es la del Ace, sin el byte de tipo; al pasar al
# del Ace, se acepta también con él (como la haría el Spectrum).
#
# Uso: python3 jtap2sptap.py entrada.tap salida.tap      (del Ace al Spectrum)
#      python3 jtap2sptap.py -r entrada.tap salida.tap   (del Spectrum al Ace)
#
# ZXMetalCircle carga en el Ace los dos formatos tal cual.

import struct
import sys


def blocks(data):
    """Los bloques de un .tap (sin su longitud)."""
    n = 0
    while n < len(data):
        if n + 2 > len(data):
            raise ValueError('el .tap acaba a mitad de una longitud')
        length = struct.unpack_from('<H', data, n)[0]
        block = data[n + 2:n + 2 + length]
        if len(block) != length:
            raise ValueError('el último bloque está cortado: ¿es un .tap?')
        yield bytes(block)
        n += 2 + length


def ace_to_spectrum(data):
    out = bytearray()
    for i, block in enumerate(blocks(data)):
        flag = 0xFF if i % 2 else 0x00	# cabecera, datos, cabecera...
        out += struct.pack('<HB', len(block) + 1, flag) + block
    return out


def spectrum_to_ace(data):
    out = bytearray()
    for block in blocks(data):
        if len(block) < 2 or block[0] not in (0x00, 0xFF):
            raise ValueError('un bloque sin byte de tipo 00 o FF: ¿es un .tap del Spectrum?')
        flag, body = block[0], bytearray(block[1:])
        total = 0
        for b in body:
            total ^= b
        if total != 0 and total ^ flag == 0:
            body[-1] ^= flag		# (la suma con el byte de tipo)
        out += struct.pack('<H', len(body)) + body
    return out


def main(argv):
    reverse = len(argv) == 4 and argv[1] in ('-r', '--reverse')
    if len(argv) != (4 if reverse else 3):
        sys.stderr.write('Uso: python3 jtap2sptap.py [-r] entrada.tap salida.tap\n')
        return 2
    src, dst = argv[-2], argv[-1]
    with open(src, 'rb') as f:
        data = f.read()
    try:
        out = spectrum_to_ace(data) if reverse else ace_to_spectrum(data)
    except ValueError as e:
        sys.stderr.write('%s: %s\n' % (src, e))
        return 1
    with open(dst, 'wb') as f:
        f.write(out)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
