#!/usr/bin/env python3
# romlabels.py - Genera src/romlabels.cpp con los nombres de la ROM del 48K
#
# Uso: python3 tools/romlabels.py <rom.skool> > src/romlabels.cpp
# (rom.skool: github.com/skoolkid/rom, sources/rom.skool). Toma cada @label y la
# dirección de la instrucción que le sigue; los subrayados pasan a guiones, como
# en «The Complete Spectrum ROM Disassembly» de Ian Logan y Frank O'Hara.
import re, sys

lines = open(sys.argv[1], encoding='utf-8').read().split('\n')
labels = {}
for i, l in enumerate(lines):
    m = re.match(r'@label=(\S+)', l)
    if not m:
        continue
    for j in range(i + 1, min(i + 6, len(lines))):
        n = re.match(r'^[ *bcgistuw]?\$([0-9A-F]{4})\b', lines[j])
        if n:
            labels.setdefault(int(n.group(1), 16), m.group(1).replace('_', '-'))
            break

print('//\n// romlabels.cpp - Los nombres de las rutinas de la ROM del 48K, para el depurador\n//\n// This program is free software: you can redistribute it and/or modify\n// it under the terms of the GNU General Public License as published by\n// the Free Software Foundation, either version 3 of the License, or\n// (at your option) any later version.\n//\n// Los de «The Complete Spectrum ROM Disassembly» (Ian Logan y Frank O\'Hara,\n// 1983), tal como los recoge la versión de SkoolKit de Richard Dymond\n// (github.com/skoolkid/rom, sources/rom.skool, @label; con guiones en lugar\n// de subrayados, como en el libro). Generado con tools/romlabels.py.\n//\n#include "romlabels.h"\n\n', end='')
print('const TROMLabel ROMLabels48[] =\n{')
for a in sorted(labels):
    print('\t{0x%04X, "%s"},' % (a, labels[a]))
print('};\n\nconst unsigned ROMLabels48Count = sizeof ROMLabels48 / sizeof ROMLabels48[0];')
