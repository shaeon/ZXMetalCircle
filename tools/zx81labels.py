#!/usr/bin/env python3
# zx81labels.py - Genera src/romlabels81.cpp con los nombres de la ROM del ZX81
#
# Uso: python3 tools/zx81labels.py <zx81.asm> > src/romlabels81.cpp
# (el listado ensamblable de la ROM «mejorada» del ZX81, el que pone cada
# nombre en una línea «;; NOMBRE» justo encima de «Lxxxx:»). Solo se toman el
# nombre y la dirección, sin los comentarios; si un nombre lleva detrás texto
# (los literales del calculador, «char-set - ...»), se queda la primera palabra.
import re, sys

lines = open(sys.argv[1], encoding='latin-1').read().split('\n')
labels = {}
for i, l in enumerate(lines):
    m = re.match(r'^;; (\S+)', l)
    if not m:
        continue
    for j in range(i + 1, min(i + 4, len(lines))):
        n = re.match(r'^L([0-9A-F]{4}):', lines[j])
        if n:
            labels.setdefault(int(n.group(1), 16), m.group(1))
            break

for a, n in labels.items():
    assert a < 0x2000 and '"' not in n and '\\' not in n and len(n) <= 24, (a, n)

print('//\n// romlabels81.cpp - Los nombres de las rutinas de la ROM del ZX81, para el depurador\n//\n// This program is free software: you can redistribute it and/or modify\n// it under the terms of the GNU General Public License as published by\n// the Free Software Foundation, either version 3 of the License, or\n// (at your option) any later version.\n//\n// Valen con la ROM «mejorada» (ediciones 2 y 3, y la de la ZX81+). Generado\n// con tools/zx81labels.py (de dónde salen: CHANGELOG).\n//\n#include "romlabels.h"\n\n', end='')
print('const TROMLabel ROMLabels81[] =\n{')
for a in sorted(labels):
    print('\t{0x%04X, "%s"},' % (a, labels[a]))
print('};\n\nconst unsigned ROMLabels81Count = sizeof ROMLabels81 / sizeof ROMLabels81[0];')
