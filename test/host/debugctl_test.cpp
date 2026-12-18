// debugctl_test.cpp - Puntos de parada y paso a paso del depurador (debugctl.cpp)
#include "debugctl.h"
#include <stdio.h>
#include <string.h>

static int fails = 0;
static void chk (const char *pWhat, bool bOK)
{
	printf ("%s  %s\n", bOK ? "ok   " : "FALLO", pWhat);
	if (!bOK) fails++;
}

static uint8_t Mem[65536];
static uint8_t Read (uint16_t a, void *) { return Mem[a]; }
static int Bank (uint16_t a, void *) { return a >= 0xC000 ? 4 : 0; }
static unsigned Len (const char *pBytes)
{
	unsigned n = 0, v;
	while (sscanf (pBytes, "%2x", &v) == 1)
	{
		Mem[0x8000 + n++] = (uint8_t) v;
		pBytes += 2;
		while (*pBytes == ' ') pBytes++;
	}
	return CDebugControl::InstructionLength (0x8000, Read, 0);
}

int main (void)
{
	// longitudes
	chk ("NOP 1", Len ("00") == 1);
	chk ("LD BC,nn 3", Len ("01 34 12") == 3);
	chk ("DJNZ 2", Len ("10 FE") == 2);
	chk ("LD (nn),HL 3", Len ("22 00 40") == 3);
	chk ("LD A,(nn) 3", Len ("3A 00 40") == 3);
	chk ("LD B,n 2", Len ("06 05") == 2);
	chk ("JP nn 3", Len ("C3 00 00") == 3);
	chk ("OUT (n),A 2", Len ("D3 FE") == 2);
	chk ("CALL nn 3", Len ("CD 00 00") == 3);
	chk ("CP n 2", Len ("FE 20") == 2);
	chk ("BIT 5,(IY+1) 4", Len ("FD CB 01 6E") == 4);
	chk ("LD (IX+d),n 4", Len ("DD 36 05 AA") == 4);
	chk ("LD A,(IX+d) 3", Len ("DD 7E 05") == 3);
	chk ("INC (IY+d) 3", Len ("FD 34 05") == 3);
	chk ("LD IX,nn 4", Len ("DD 21 00 40") == 4);
	chk ("ADD A,(IX+d) 3", Len ("DD 86 02") == 3);
	chk ("LD IXh,n 3", Len ("DD 26 07") == 3);
	chk ("JP (IX) 2", Len ("DD E9") == 2);
	chk ("LD (nn),DE 4", Len ("ED 53 00 40") == 4);
	chk ("LDIR 2", Len ("ED B0") == 2);
	chk ("RLC B 2", Len ("CB 00") == 2);
	chk ("HALT 1", Len ("76") == 1);

	// llamadas
	auto Call = [] (const char *p) { Len (p); return CDebugControl::IsCallLike (0x8000, Read, 0); };
	chk ("CALL, RST, DJNZ, LDIR, HALT son llamadas",
	     Call ("CD 00 00") && Call ("C4 00 00") && Call ("FF") && Call ("10 FE") && Call ("ED B0") && Call ("76"));
	chk ("JP, LD, NOP no", !Call ("C3 00 00") && !Call ("3E 05") && !Call ("00") && !Call ("ED 44"));

	// puntos de parada
	CDebugControl D;
	chk ("sin nada, desarmado", !D.IsArmed ());
	D.AddBreak (0x8E08, -1);
	D.AddBreak (0xC000, 4);
	D.AddBreak (0xC010, 6);
	chk ("con puntos, armado", D.IsArmed () && D.GetBreakCount () == 3);
	chk ("para en 8E08", D.Check (0x8E08, 0xFF00, 0, Bank, 0) && D.GetReason () == 1);
	chk ("C000 con su banco", D.Check (0xC000, 0xFF00, 0, Bank, 0));
	chk ("C010 con otro banco, no", !D.Check (0xC010, 0xFF00, 0, Bank, 0));
	chk ("otra dirección, no", !D.Check (0x8E09, 0xFF00, 0, Bank, 0));
	// seguir desde un punto de parada: la primera no para
	D.Start (CDebugControl::ModeNone, 0x8E08, 0xFF00, 0, Read, 0);
	chk ("seguir desde el punto: no para en él", !D.Check (0x8E08, 0xFF00, 0, Bank, 0));
	chk ("la siguiente vez que pasa, sí", D.Check (0x8E08, 0xFF00, 0, Bank, 0));
	D.RemoveBreak (0x8E08, -1);
	D.RemoveBreak (0xC000, 4);
	D.RemoveBreak (0xC010, 6);
	chk ("sin puntos, desarmado", !D.IsArmed ());

	// paso
	D.Start (CDebugControl::ModeStep, 0x8000, 0xFF00, 0, Read, 0);
	chk ("paso: la primera sigue", !D.Check (0x8000, 0xFF00, 0, Bank, 0));
	chk ("paso: para en la siguiente", D.Check (0x8001, 0xFF00, 0, Bank, 0) && D.GetReason () == 2 && !D.IsArmed ());

	// saltar una llamada
	Len ("CD 00 90");
	D.Start (CDebugControl::ModeOver, 0x8000, 0xFF00, 0, Read, 0);
	chk ("saltar: dentro de la rutina, no", !D.Check (0x8000, 0xFF00, 0, Bank, 0) && !D.Check (0x9000, 0xFEFE, 0, Bank, 0));
	chk ("saltar: recursiva en la de después con la pila más abajo, no", !D.Check (0x8003, 0xFEF0, 0, Bank, 0));
	chk ("saltar: a la vuelta, sí", D.Check (0x8003, 0xFF00, 0, Bank, 0));
	Len ("3E 05");
	D.Start (CDebugControl::ModeOver, 0x8000, 0xFF00, 0, Read, 0);
	chk ("saltar sin llamada = paso", !D.Check (0x8000, 0xFF00, 0, Bank, 0) && D.Check (0x8002, 0xFF00, 0, Bank, 0));

	// salir de la rutina: 9000 PUSH AF / 9001 POP AF / 9002 POP HL / 9003 RET
	Mem[0x9000] = 0xF5; Mem[0x9001] = 0xF1; Mem[0x9002] = 0xE1; Mem[0x9003] = 0xC9; Mem[0x8003] = 0x00;
	D.Start (CDebugControl::ModeOut, 0x9000, 0xFEFC, 0, Read, 0);
	chk ("salir: dentro, con la pila más abajo, no", !D.Check (0x9000, 0xFEFC, 0, Bank, 0) && !D.Check (0x9001, 0xFEFA, 0, Bank, 0));
	chk ("salir: un POP que sube la pila no es salir", !D.Check (0x9002, 0xFEFC, 0, Bank, 0) && !D.Check (0x9003, 0xFEFE, 0, Bank, 0));
	chk ("salir: tras el RET, sí", D.Check (0x8003, 0xFF00, 0, Bank, 0));
	D.Start (CDebugControl::ModeOut, 0x9003, 0xFEFE, 0, Read, 0);
	chk ("salir estando en el RET: para tras él", !D.Check (0x9003, 0xFEFE, 0, Bank, 0) && D.Check (0x8003, 0xFF00, 0, Bank, 0));
	Mem[0x9003] = 0xED; Mem[0x9004] = 0x4D;
	chk ("RETI y RETN son vueltas", CDebugControl::IsReturn (0x9003, Read, 0) && (Mem[0x9004] = 0x45, CDebugControl::IsReturn (0x9003, Read, 0))
	     && (Mem[0x9003] = 0xD8, CDebugControl::IsReturn (0x9003, Read, 0)) && !(Mem[0x9003] = 0xE1, CDebugControl::IsReturn (0x9003, Read, 0)));

	// seguir hasta aquí
	D.Start (CDebugControl::ModeTo, 0x8000, 0xFF00, 0x8010, Read, 0);
	chk ("hasta aquí: antes no", !D.Check (0x8000, 0xFF00, 0, Bank, 0) && !D.Check (0x8005, 0xFF00, 0, Bank, 0));
	chk ("hasta aquí: al llegar, sí", D.Check (0x8010, 0xFF00, 0, Bank, 0) && D.GetReason () == 3);

	// vigilancias
	CDebugControl W;
	chk ("vigilancia de escritura 5C00-5C0F", W.AddWatch (WATCH_WRITE, 0x5C0F, 0x5C00, 0) && W.IsArmed ());
	chk ("puerto FE de salida (solo la parte baja)", W.AddWatch (WATCH_OUT, 0x00FE, 0, 0x00FF));
	chk ("memoria y puerto a la vez, no", !W.AddWatch (WATCH_WRITE | WATCH_IN, 0, 0, 0));
	chk ("sin nada, no para", !W.Check (0x8000, 0xFF00, 0, Bank, 0));
	W.Access (WATCH_READ, 0x5C05, 1);
	W.Access (WATCH_WRITE, 0x5C10, 1);
	W.Access (WATCH_OUT, 0x7FFD, 1);
	chk ("leer, fuera del rango, otro puerto: no", !W.Check (0x8001, 0xFF00, 0, Bank, 0));
	W.Access (WATCH_WRITE, 0x5C08, 0x42);
	W.Access (WATCH_WRITE, 0x5C09, 0x43);	// (la primera es la que cuenta)
	chk ("escribir en 5C08: para en la siguiente", W.Check (0x8004, 0xFF00, 0, Bank, 0) && W.GetReason () == 4);
	chk ("y dice qué, dónde, el valor y el PC", W.GetHitKind () == WATCH_WRITE && W.GetHitAddress () == 0x5C08
	     && W.GetHitValue () == 0x42 && W.GetHitPC () == 0x8001);
	W.Start (CDebugControl::ModeNone, 0x8004, 0xFF00, 0, Read, 0);
	chk ("al seguir no vuelve a parar", !W.Check (0x8004, 0xFF00, 0, Bank, 0));
	W.Access (WATCH_OUT, 0x12FE, 7);
	chk ("OUT a xxFE: para", W.Check (0x8006, 0xFF00, 0, Bank, 0) && W.GetHitAddress () == 0x12FE && W.GetHitPC () == 0x8004);
	W.RemoveWatch (0);
	W.Access (WATCH_WRITE, 0x5C08, 0x42);
	chk ("quitada la de memoria, no", !W.Check (0x8007, 0xFF00, 0, Bank, 0));
	W.ClearWatches ();
	chk ("sin vigilancias, desarmado", !W.IsArmed ());

	// condiciones
	TDebugCondition C;
	char Text[32];
	chk ("condición vacía: ninguna", CDebugControl::ParseCondition ("", &C) && C.nOperand == DebugRegNone);
	chk ("A=05", CDebugControl::ParseCondition ("A=05", &C) && C.nOperand == DebugRegA && C.nOp == 1 && C.nValue == 5);
	chk ("AF no es A seguida de F", CDebugControl::ParseCondition ("af != $1234", &C) && C.nOperand == DebugRegAF && C.nOp == 2
	     && C.nValue == 0x1234);
	chk ("V&10=10", CDebugControl::ParseCondition ("V&10=10", &C) && C.nOperand == DebugRegValue && C.nMask == 0x10
	     && (CDebugControl::FormatCondition (C, Text, sizeof Text), strcmp (Text, "V&10=10") == 0));
	chk ("HL>=4000h y su texto", CDebugControl::ParseCondition ("HL >= 4000h", &C) && C.nOp == 6
	     && (CDebugControl::FormatCondition (C, Text, sizeof Text), strcmp (Text, "HL>=4000") == 0));
	chk ("lo que no se entiende, no", !CDebugControl::ParseCondition ("Q=1", &C) && !CDebugControl::ParseCondition ("A=", &C)
	     && !CDebugControl::ParseCondition ("A=5 x", &C) && !CDebugControl::ParseCondition ("A 5", &C));

	static uint16_t Regs[DebugRegCount];
	CDebugControl K;
	K.SetRegReader ([] (unsigned n, void *) -> uint16_t { return Regs[n]; }, 0);
	CDebugControl::ParseCondition ("A=05", &C);
	K.AddBreak (0x8000, -1, &C, 0);
	Regs[DebugRegA] = 4;
	chk ("punto con A=05: con A=04 no para", !K.Check (0x8000, 0xFF00, 0, Bank, 0));
	Regs[DebugRegA] = 5;
	chk ("con A=05, sí", K.Check (0x8000, 0xFF00, 0, Bank, 0) && K.GetReason () == 1);
	K.AddBreak (0x8000, -1, 0, 3);		// (lo cambia: sin condición, cada 3)
	unsigned nStops = 0;
	for (int i = 0; i < 9; i++)
	{
		nStops += K.Check (0x8000, 0xFF00, 0, Bank, 0);
		K.Check (0x8001, 0xFF00, 0, Bank, 0);
	}
	chk ("cada 3 veces: 3 paradas en 9 pasos, y lleva la cuenta", nStops == 3 && K.GetBreakCount () == 1 && K.GetBreakHits (0) == 9);
	K.ClearBreaks ();

	// vigilancia con condición sobre el valor
	CDebugControl::ParseCondition ("V&10=10", &C);
	K.AddWatch (WATCH_OUT, 0x7FFD, 0, 0x8002, &C, 0);
	K.Check (0x9000, 0xFF00, 0, Bank, 0);
	K.Access (WATCH_OUT, 0x7FFD, 0x07);
	chk ("OUT a 7FFD sin el bit 4: no", !K.Check (0x9002, 0xFF00, 0, Bank, 0));
	K.Access (WATCH_OUT, 0x7FFD, 0x17);
	chk ("con el bit 4: sí", K.Check (0x9004, 0xFF00, 0, Bank, 0) && K.GetReason () == 4 && K.GetHitValue () == 0x17);
	K.ClearWatches ();

	// una línea del cuadro (t-state 22400 = línea 100 del 48K)
	CDebugControl Rs;
	Rs.AddRaster (22400);
	chk ("línea: arma", Rs.IsArmed ());
	chk ("antes, no", !Rs.Check (0x8000, 0xFF00, 22390, Bank, 0));
	chk ("al pasar por ella, sí", Rs.Check (0x8001, 0xFF00, 22402, Bank, 0) && Rs.GetReason () == 5 && Rs.GetRasterHit () == 22400);
	Rs.Start (CDebugControl::ModeNone, 0x8001, 0xFF00, 0, Read, 0);
	chk ("al seguir, no vuelve a parar en el mismo cuadro", !Rs.Check (0x8001, 0xFF00, 22402, Bank, 0) && !Rs.Check (0x8002, 0xFF00, 30000, Bank, 0));
	chk ("cuadro nuevo, antes de la línea: no", !Rs.Check (0x0038, 0xFF00, 20, Bank, 0) && !Rs.Check (0x0039, 0xFF00, 22395, Bank, 0));
	chk ("y al llegar, sí", Rs.Check (0x003A, 0xFF00, 22406, Bank, 0));
	Rs.AddRaster (0);
	Rs.Start (CDebugControl::ModeNone, 0x8001, 0xFF00, 0, Read, 0);
	Rs.Check (0x8001, 0xFF00, 60000, Bank, 0);
	chk ("línea 0: en la primera de un cuadro nuevo", Rs.Check (0x0038, 0xFF00, 19, Bank, 0) && Rs.GetRasterHit () == 0);
	Rs.RemoveRaster (1);
	Rs.RemoveRaster (0);
	chk ("sin líneas, desarmado", !Rs.IsArmed ());

	// historial
	CDebugControl Tr;
	Tr.SetTrace (true);
	chk ("historial: arma", Tr.IsArmed ());
	for (unsigned i = 0; i < 300; i++)
	{
		Tr.Check ((uint16_t) (0x8000 + i), 0xFF00, 0, Bank, 0);
	}
	Tr.Check (0x812B, 0xFF00, 0, Bank, 0);		// (la misma otra vez: HALT, LDIR…)
	chk ("guarda las últimas 256, sin repetir seguidas", Tr.GetTraceCount () == 256 && Tr.GetTrace (0) == 0x8000 + 44
	     && Tr.GetTrace (255) == 0x812B);
	Tr.SetTrace (false);
	chk ("apagado, desarmado", !Tr.IsArmed ());

	// paso sin entrar en las interrupciones
	{
		CDebugControl P;
		Mem[0x8000] = 0x00;				// NOP
		Mem[0xFEFE] = 0x01; Mem[0xFEFF] = 0x80;		// (la vuelta que mete la INT: 8001)
		P.Start (CDebugControl::ModeStep, 0x8000, 0xFF00, 0, Read, 0);
		P.Check (0x8000, 0xFF00, 0, Bank, 0);
		chk ("paso con una INT: no para en 0038", !P.Check (0x0038, 0xFEFE, 0, Bank, 0) && !P.Check (0x0039, 0xFEFC, 0, Bank, 0)
		     && !P.Check (0x0052, 0xFEFE, 0, Bank, 0));
		chk ("para al volver, en 8001", P.Check (0x8001, 0xFF00, 0, Bank, 0) && P.GetReason () == 2);
		P.SetSkipInterrupts (false);
		P.Start (CDebugControl::ModeStep, 0x8000, 0xFF00, 0, Read, 0);
		P.Check (0x8000, 0xFF00, 0, Bank, 0);
		chk ("sin la casilla: para en 0038", P.Check (0x0038, 0xFEFE, 0, Bank, 0));
		P.SetSkipInterrupts (true);
		Mem[0x8000] = 0xCD; Mem[0x8001] = 0x38; Mem[0x8002] = 0x00;	// CALL 0038 (de verdad)
		Mem[0xFEFE] = 0x03; Mem[0xFEFF] = 0x80;
		P.Start (CDebugControl::ModeStep, 0x8000, 0xFF00, 0, Read, 0);
		P.Check (0x8000, 0xFF00, 0, Bank, 0);
		chk ("un CALL 0038 no es una interrupción: para dentro", P.Check (0x0038, 0xFEFE, 0, Bank, 0));
	}

	printf (fails ? "%d fallos\n" : "todo OK\n", fails);
	return fails ? 1 : 0;
}
