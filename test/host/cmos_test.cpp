// El reloj CMOS del Pentagon 1024 (cmos.h): el 512ВИ1 en DFF7 (registro) y
// BFF7 (valor), con el bit 7 del EFF7 a 1, como Xpeccy y Unreal Speccy.
//
//  - Sin el bit 7 del EFF7, ni se escribe ni se lee (FF); en el 512, nada.
//  - La hora de la Pi en BCD y en binario, 24 y 12 horas; el día de la
//    semana, un contador aparte (de fábrica, 1 = lunes, como la Gluk).
//  - Poner la hora (con SET y sin él) deja una diferencia que sigue contando.
//  - La memoria de 0x0E a 0x3F; 64 bytes (0x40 es el 0x00); C y D.
//  - Lo que guarda la pila (GetState/SetState) y el reset no la borra.
//  - La Gluk 6.61 lee el reloj.
//
//   (con las mismas FLAGS y CORE que las demás pruebas de la Action)
//   g++ $FLAGS -o cmos_test cmos_test.cpp $CORE roms_host.S
//
#include "testutil.h"
#include <string.h>

static void Reg (u8 nReg, u8 nValue)
{
	S->outPort (0xDFF7, nReg);
	S->outPort (0xBFF7, nValue);
}

static u8 Get (u8 nReg)
{
	S->outPort (0xDFF7, nReg);
	return S->inPort (0xBFF7);
}

// 7-12-2026, lunes, 13:45:30 (hora local, segundos desde 1970)
static const u64 TIME = 1796651130ULL;

int main (void)
{
	S = new CSpectrum (&kb, &tape);
	std::vector<u8> ROM = ReadFile (ROMDIR "pentagon.rom");
	S->SetModelROM (ModelPentagon, ROM.data ());
	S->SetModel (ModelPentagon1024);
	S->Reset ();
	CCMOS *pCMOS = S->GetCMOS ();
	pCMOS->SetHostTime (TIME);

	chk ("el 1024 lleva el reloj", S->HasCMOS ());

	// sin el bit 7 del EFF7
	S->outPort (0xEFF7, 0x00);
	Reg (0x20, 0x55);
	chk ("sin el bit 7 del EFF7: BFF7 da FF", S->inPort (0xBFF7) == 0xFF);
	S->outPort (0xEFF7, 0x80);
	chk ("y no se ha escrito", Get (0x20) != 0x55);

	// la hora, en BCD y 24 h (como queda de fábrica)
	chk ("segundos 30 (BCD)", Get (0x00) == 0x30);
	chk ("minutos 45", Get (0x02) == 0x45);
	chk ("hora 13", Get (0x04) == 0x13);
	chk ("lunes (1, como la Gluk)", Get (0x06) == 0x01);
	chk ("0x11 = AA: la Gluk con el reloj", Get (0x11) == 0xAA);
	chk ("día 7, mes 12, año 26", Get (0x07) == 0x07 && Get (0x08) == 0x12 && Get (0x09) == 0x26);
	chk ("registro D: la pila bien", Get (0x0D) == 0x80);
	chk ("registro A sin UIP", (Get (0x0A) & 0x80) == 0);

	// 12 h: 1 PM
	Reg (0x0B, 0x00);
	chk ("12 horas: la 1 con el bit de PM", Get (0x04) == 0x81);
	// binario, 24 h
	Reg (0x0B, 0x06);
	chk ("binario: 45 minutos = 0x2D, año 26 = 0x1A", Get (0x02) == 45 && Get (0x09) == 26);
	Reg (0x0B, 0x02);

	// el registro C: UF una vez por segundo, leerlo lo borra
	Get (0x0C);
	chk ("C: sin aviso en el mismo segundo", (Get (0x0C) & 0x10) == 0);
	pCMOS->SetHostTime (TIME + 1);
	chk ("C: UF al pasar el segundo", (Get (0x0C) & 0x10) != 0);
	chk ("C: leído, se borra", Get (0x0C) == 0);

	// poner la hora con SET: 31-12-1999 23:59:50
	pCMOS->SetHostTime (TIME);
	Reg (0x0B, 0x82);
	Reg (0x00, 0x50); Reg (0x02, 0x59); Reg (0x04, 0x23);
	Reg (0x07, 0x31); Reg (0x08, 0x12); Reg (0x09, 0x99); Reg (0x06, 0x05);
	pCMOS->SetHostTime (TIME + 5);
	chk ("con SET, la hora parada en lo escrito", Get (0x00) == 0x50 && Get (0x09) == 0x99);
	Reg (0x0B, 0x02);
	pCMOS->SetHostTime (TIME + 5 + 15);
	chk ("sin SET, sigue: 1-1-2000 00:00:05, y el día de la semana pasa de 5 a 6",
	     Get (0x00) == 0x05 && Get (0x02) == 0x00 && Get (0x04) == 0x00
	     && Get (0x07) == 0x01 && Get (0x08) == 0x01 && Get (0x09) == 0x00 && Get (0x06) == 0x06);
	pCMOS->SetHostTime (TIME + 5 + 15 + 86400 * 2);
	chk ("dos días después: el 3, y el día 7 pasa al 1", Get (0x07) == 0x03 && Get (0x06) == 0x01);
	pCMOS->SetHostTime (TIME + 5 + 15);
	Reg (0x07, 0x02);
	chk ("cambiar el día del mes no cambia el de la semana", Get (0x07) == 0x02 && Get (0x06) == 0x06);

	// sin SET: cada registro cambia ya
	Reg (0x04, 0x10);
	chk ("sin SET, la hora 10 enseguida", Get (0x04) == 0x10 && Get (0x02) == 0x00);

	// memoria
	pCMOS->ClearModified ();
	Reg (0x0E, 0xA5); Reg (0x3F, 0x5A);
	chk ("memoria 0x0E y 0x3F", Get (0x0E) == 0xA5 && Get (0x3F) == 0x5A);
	chk ("64 bytes: 0x7F es el 0x3F", Get (0x7F) == 0x5A);
	chk ("escribir en la memoria la marca para grabar", pCMOS->IsModified ());
	Reg (0x0D, 0x00);
	chk ("D de solo lectura", Get (0x0D) == 0x80);

	// lo que guarda la pila
	u8 State[CMOS_STATE_SIZE];
	pCMOS->GetState (State);
	CCMOS Other;
	Other.SetHostTime (TIME + 20);
	chk ("SetState", Other.SetState (State, sizeof State) && !Other.IsModified ());
	CCMOS::TDateTime T1, T2;
	pCMOS->GetDateTime (&T1);
	Other.GetDateTime (&T2);
	chk ("con la misma hora (la diferencia guardada)", T1.nYear == 2000 && T1.nHour == 10 && memcmp (&T1, &T2, sizeof T1) == 0);
	Other.WriteAddress (0x0E);
	chk ("y la misma memoria", Other.ReadData () == 0xA5);

	S->Reset ();
	S->outPort (0xEFF7, 0x80);
	chk ("el reset no la borra", Get (0x0E) == 0xA5);
	S->outPort (0xEFF7, 0x00);

	// en el 512 no hay reloj
	S->SetModel (ModelPentagon512);
	S->Reset ();
	S->outPort (0xEFF7, 0x80);
	chk ("el 512, sin reloj", !S->HasCMOS () && S->inPort (0xBFF7) == 0xFF);

	// La Gluk lee el reloj
	std::vector<u8> TRDOS = ReadFile (ROMDIR "trdos.rom"), Gluk = ReadFile (ROMDIR "gluk.rom");
	S->SetBeta128ROM (TRDOS.data ());
	S->SetGlukROM (Gluk.data ());
	S->SetGluk (true);
	S->SetModel (ModelPentagon1024);
	pCMOS->SetHostTime (TIME);
	pCMOS->SetState (State, sizeof State);
	S->Reset ();
	pCMOS->WriteAddress (0x3F);
	run (150);
	u8 nLast = pCMOS->m_nAddress;
	S->outPort (0xEFF7, 0x80);
	chk ("la Gluk lee la hora (no escribe 55 en 0x11, «NO CMOS»)", nLast <= 0x09 && Get (0x11) == 0xAA);

	printf ("%s\n", fails ? "HAY FALLOS" : "todo bien");
	return fails ? 1 : 0;
}
