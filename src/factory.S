//
// factory.S - config.txt y cmdline.txt de fábrica (los de boot/) embebidos
// en el binario, para la recuperación con mayúsculas + R al arrancar (ver
// kernelhdmi.cpp). Terminan en 0, como un texto de C.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//

	.section .rodata
	.balign	4

	.global	factory_config_txt
factory_config_txt:
	.incbin	"boot/config.txt"
	.byte	0

	.global	factory_cmdline_txt
factory_cmdline_txt:
	.incbin	"boot/cmdline.txt"
	.byte	0
