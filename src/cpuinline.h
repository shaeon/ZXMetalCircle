//
// cpuinline.h - Para integrar en el código del Z80 los accesos de la máquina
//
// Cada máquina tiene su copia de la ejecución del Z80 (Z80Core<Maquina>, ver
// third_party/z80cpp), así que lo que llama en cada instrucción puede ir
// integrado en ella en vez de ser una función aparte. El compilador, por su
// cuenta, no lo hace: son funciones grandes y se usan en muchos sitios. Solo
// para las que van en casi todas las instrucciones, porque el código crece.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _zx_cpuinline_h
#define _zx_cpuinline_h

#define CPU_INLINE	__attribute__ ((always_inline)) inline

#endif
