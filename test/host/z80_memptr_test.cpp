//
// z80_memptr_test.cpp - Registro MEMPTR (WZ) del Z80 tras OUT (n),A
//
// OUT (n),A deja W = A y Z = n + 1 en 8 bits: con n = FFh, Z = 00h y W no
// cambia. z80cpp hacía la suma en int y con el puerto FFh (el de los Timex)
// metía el acarreo en W (W = A | 1). Arreglo de José Luis Sánchez en z80cpp:
// REG_WZ |= (uint8_t) (work8 + 1). IN A,(n) sí suma en 16 bits.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "z80.h"
#include <cstdio>
#include <cstring>

class CTestBus : public Z80operations
{
public:
	uint8_t Mem[0x10000];

	CTestBus (void)						{ memset (Mem, 0, sizeof Mem); }
	uint8_t fetchOpcode (uint16_t address) override		{ return Mem[address]; }
	uint8_t peek8 (uint16_t address) override		{ return Mem[address]; }
	void poke8 (uint16_t address, uint8_t value) override	{ Mem[address] = value; }
	uint16_t peek16 (uint16_t address) override
		{ return Mem[address] | (Mem[(uint16_t) (address + 1)] << 8); }
	void poke16 (uint16_t address, RegisterPair word) override
		{ Mem[address] = word.byte8.lo; Mem[(uint16_t) (address + 1)] = word.byte8.hi; }
	uint8_t inPort (uint16_t) override			{ return 0xFF; }
	void outPort (uint16_t, uint8_t) override		{ }
	void addressOnBus (uint16_t, int32_t) override		{ }
	void interruptHandlingTime (int32_t) override		{ }
	bool isActiveINT (void) override			{ return false; }
	uint8_t breakpoint (uint16_t, uint8_t opcode) override	{ return opcode; }
	void execDone (void)					{ }
};

static unsigned s_nErrors = 0;

// LD A,a ; OUT/IN (n) ; y el MEMPTR que queda
static uint16_t Run (uint8_t nA, uint8_t nOpcode, uint8_t nPort)
{
	static CTestBus Bus;
	memset (Bus.Mem, 0, sizeof Bus.Mem);
	const uint8_t Program[] = {0x3E, nA, nOpcode, nPort};
	memcpy (Bus.Mem, Program, sizeof Program);
	Z80 CPU (&Bus);
	CPU.reset ();
	CPU.setRegPC (0);
	CPU.execute ();
	CPU.execute ();
	return CPU.getMemPtr ();
}

static void Check (const char *pName, uint16_t nGot, uint16_t nExpected)
{
	if (nGot != nExpected)
	{
		printf ("FALLO %s: MEMPTR = %04Xh, se esperaba %04Xh\n", pName, nGot, nExpected);
		s_nErrors++;
	}
}

int main (void)
{
	Check ("OUT (34h),A con A = 12h", Run (0x12, 0xD3, 0x34), 0x1235);
	Check ("OUT (FFh),A con A = 12h", Run (0x12, 0xD3, 0xFF), 0x1200);	// (antes, 1300h)
	Check ("OUT (FFh),A con A = FFh", Run (0xFF, 0xD3, 0xFF), 0xFF00);
	Check ("IN A,(FFh) con A = 12h", Run (0x12, 0xDB, 0xFF), 0x1300);	// (16 bits)

	if (s_nErrors == 0)
	{
		printf ("z80_memptr_test: todo OK\n");
	}
	return s_nErrors == 0 ? 0 : 1;
}
