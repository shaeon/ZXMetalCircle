// El depurador parando de verdad en un 48K (CSpectrum::RunFrame con
// debugctl.cpp): paso en instrucciones con prefijo DD/FD/ED/DDCB (z80cpp las
// hace en una sola llamada a execute()), saltar una llamada, puntos de parada
// (no en mitad de una instrucción), salir de la rutina con PUSH/POP dentro, el
// cuadro a medias sigue donde iba y una interrupción para en 0038.
//
//   (con las mismas FLAGS y CORE que las demás pruebas de la Action)
//   g++ $FLAGS -o debugstop_test debugstop_test.cpp $CORE roms_host.S
#include "testutil.h"
#include "debugctl.h"

static CDebugControl D;

static void Poke (u16 a, const char *pHex)
{
	unsigned v;
	while (sscanf (pHex, "%2x", &v) == 1)
	{
		S->m_Mem.Write (a++, (u8) v);
		pHex += 2;
		while (*pHex == ' ') pHex++;
	}
}

static uint16_t PC (void) { return S->m_CPU.getRegPC (); }
static uint16_t SP (void) { return S->m_CPU.getRegSP (); }

static void Go (CDebugControl::TMode Mode, uint16_t nTarget = 0)
{
	D.Start (Mode, PC (), SP (), nTarget, CSpectrum::DebugRead, S);
	S->RunFrame ();
	S->GetAudio ()->ClearBuffer ();
}

int main (void)
{
	S = new CSpectrum (&kb, &tape);
	S->SetModel (Model48K);
	S->Reset ();
	run (10);
	S->SetDebug (&D);

	//  8000 DD 21 00 70   LD IX,$7000
	//  8004 FD 36 00 05   LD (IY+$00),$05
	//  8008 ED 44         NEG
	//  800A DD CB 01 C6   SET 0,(IX+$01)
	//  800E CD 00 90      CALL $9000
	//  8011 00            NOP
	//  9000 DD E5         PUSH IX
	//  9002 DD E1         POP IX
	//  9004 C9            RET
	Poke (0x8000, "DD 21 00 70 FD 36 00 05 ED 44 DD CB 01 C6 CD 00 90 00");
	Poke (0x9000, "DD E5 DD E1 C9");
	S->m_CPU.setIFF1 (false);
	S->m_CPU.setIFF2 (false);
	S->m_CPU.setRegPC (0x8000);
	S->m_CPU.setRegSP (0xFF00);
	S->m_CPU.setRegIY (0x6000);

	Go (CDebugControl::ModeStep);
	chk ("paso en LD IX,nn: para en la siguiente (8004), no tras el DD", S->IsFrameOpen () && PC () == 0x8004
	     && S->m_CPU.getRegIX () == 0x7000);
	Go (CDebugControl::ModeStep);
	chk ("paso en LD (IY+d),n: 8008", PC () == 0x8008 && S->m_Mem.Read (0x6000) == 5);
	Go (CDebugControl::ModeStep);
	chk ("paso en NEG (ED): 800A", PC () == 0x800A);
	Go (CDebugControl::ModeStep);
	chk ("paso en SET 0,(IX+d) (DD CB): 800E", PC () == 0x800E && (S->m_Mem.Read (0x7001) & 1) == 1);
	Go (CDebugControl::ModeOver);
	chk ("saltar la llamada: 8011, con la pila como estaba", PC () == 0x8011 && SP () == 0xFF00
	     && D.GetReason () == 2);

	// un punto de parada en mitad de una instrucción (el byte tras el DD) no para
	S->m_CPU.setRegPC (0x8000);
	D.AddBreak (0x8001, -1);
	D.AddBreak (0x800E, -1);
	Go (CDebugControl::ModeNone);
	chk ("punto en 8001 (dentro de LD IX,nn): no para; el de 800E, sí", PC () == 0x800E && D.GetReason () == 1);
	D.ClearBreaks ();

	// dentro de la rutina, salir
	Go (CDebugControl::ModeStep);
	chk ("paso en el CALL: 9000", PC () == 0x9000 && SP () == 0xFEFE);
	Go (CDebugControl::ModeStep);
	chk ("paso en PUSH IX: 9002, la pila más abajo", PC () == 0x9002 && SP () == 0xFEFC);
	Go (CDebugControl::ModeOut);
	chk ("salir de la rutina: tras el RET (8011), no tras el POP", PC () == 0x8011 && SP () == 0xFF00);

	// el cuadro sigue donde iba y acaba
	unsigned nFrames = 0;
	S->m_CPU.setRegPC (0x8011);
	Poke (0x8011, "18 FE");			// JR $
	D.Stop ();
	while (S->IsFrameOpen () && nFrames++ < 3)
	{
		S->RunFrame ();
	}
	chk ("sin nada armado, el cuadro abierto se acaba", !S->IsFrameOpen ());

	// una interrupción: el paso para en 0038 (la primera de la rutina)
	S->m_CPU.setIM (Z80::IM1);
	S->m_CPU.setIFF1 (true);
	S->m_CPU.setIFF2 (true);
	S->RunFrame ();			// (empieza un cuadro: la INT llega al principio)
	bool bSeen = false;
	for (unsigned i = 0; i < 80000 && !bSeen; i++)
	{
		Go (CDebugControl::ModeStep);
		bSeen = PC () == 0x0038;
	}
	chk ("paso a paso, la interrupción para en 0038", bSeen && SP () == 0xFEFE && S->m_Mem.Read (0xFEFE) == 0x11);

	// vigilancias: escribir en la memoria y salida a un puerto, con el PC de
	// la instrucción que lo hizo
	//  A000 3E 07      LD A,$07
	//  A002 32 00 70   LD ($7000),A
	//  A005 D3 FE      OUT ($FE),A
	//  A007 18 FE      JR $
	Poke (0xA000, "3E 07 32 00 70 D3 FE 18 FE");
	S->m_CPU.setIFF1 (false);
	S->m_CPU.setRegPC (0xA000);
	D.AddWatch (WATCH_WRITE, 0x7000, 0x70FF, 0);
	D.AddWatch (WATCH_OUT, 0x00FE, 0, 0x00FF);
	S->SetWatch (&D);
	Go (CDebugControl::ModeNone);
	chk ("escribir en 7000: para tras LD ($7000),A, en A005", PC () == 0xA005 && D.GetReason () == 4
	     && D.GetHitKind () == WATCH_WRITE && D.GetHitAddress () == 0x7000 && D.GetHitValue () == 7 && D.GetHitPC () == 0xA002);
	Go (CDebugControl::ModeNone);
	chk ("OUT ($FE),A: para en A007 con el puerto 07FE", PC () == 0xA007 && D.GetHitKind () == WATCH_OUT
	     && D.GetHitAddress () == 0x07FE && D.GetHitPC () == 0xA005);
	D.ClearWatches ();
	S->SetWatch (0);

	// una línea del cuadro: para en la primera instrucción que empieza en
	// el t-state 22400 (línea 100 del 48K) o justo después
	S->m_CPU.setRegPC (0xA007);		// (JR $: 12 t-states)
	D.AddRaster (22400);
	Go (CDebugControl::ModeNone);
	int t = S->m_nTstates;
	chk ("línea 100: para entre 22400 y 22411", D.GetReason () == 5 && t >= 22400 && t < 22412 && S->IsFrameOpen ());
	unsigned nFrame = 0;
	Go (CDebugControl::ModeNone);		// (acaba el cuadro y para en el siguiente)
	while (!S->IsFrameOpen () && nFrame++ < 3)
	{
		S->RunFrame ();
	}
	t = S->m_nTstates;
	chk ("y en el cuadro siguiente, otra vez", D.GetReason () == 5 && t >= 22400 && t < 22412);
	D.ClearRasters ();

	// punto con condición: el bucle A007 con B contando
	//  A010 06 05   LD B,5 / A012 10 FE  DJNZ $ / A014 18 FE  JR $
	Poke (0xA010, "06 05 10 FE 18 FE");
	S->m_CPU.setRegPC (0xA010);
	TDebugCondition C;
	CDebugControl::ParseCondition ("B=02", &C);
	D.AddBreak (0xA012, -1, &C, 0);
	Go (CDebugControl::ModeNone);
	chk ("punto en el DJNZ con B=02: para con B=2", PC () == 0xA012 && S->m_CPU.getRegB () == 2 && D.GetReason () == 1);
	D.ClearBreaks ();

	// historial
	D.SetTrace (true);
	S->m_CPU.setRegPC (0xA000);
	Go (CDebugControl::ModeStep);
	Go (CDebugControl::ModeStep);
	Go (CDebugControl::ModeStep);
	chk ("historial: A000, A002, A005 y la de ahora (A007)", D.GetTraceCount () >= 4
	     && D.GetTrace (D.GetTraceCount () - 4) == 0xA000 && D.GetTrace (D.GetTraceCount () - 1) == 0xA007);
	D.SetTrace (false);

	// el mapa de memoria y los puertos usados: un cuadro con
	//  A020 DB FE      IN A,($FE)
	//  A022 32 00 71   LD ($7100),A
	//  A025 3A 00 72   LD A,($7200)
	//  A028 D3 FE      OUT ($FE),A
	//  A02A 18 F4      JR $A020
	Poke (0xA020, "DB FE 32 00 71 3A 00 72 D3 FE 18 F4");
	S->m_CPU.setRegPC (0xA020);
	S->m_CPU.setIFF1 (false);
	D.SetHeat (true);
	D.SetPortLog (true);
	S->SetWatch (&D);
	D.Stop ();
	do
	{
		S->RunFrame ();
	} while (S->IsFrameOpen ());
	S->RunFrame ();			// (un cuadro entero)
	static uint8_t Heat[0x10000];
	D.GetHeat (Heat, sizeof Heat);
	chk ("mapa: A020 ejecutado, 7100 escrito, 7200 leído, 7300 nada",
	     (Heat[0xA020] & WATCH_EXEC) && (Heat[0x7100] == WATCH_WRITE) && (Heat[0x7200] == WATCH_READ) && Heat[0x7300] == 0);
	bool bFE = false;
	for (unsigned i = 0; i < D.GetPortCount (); i++)
	{
		const CDebugControl::TPortEntry &E = D.GetPort (i);
		if ((E.nPort & 0xFF) == 0xFE && E.nIn > 0 && E.nOut > 0)
		{
			bFE = E.nPC == 0xA028 || E.nPC == 0xA020;
		}
	}
	chk ("puertos: xxFE con entradas y salidas, y quién", bFE);
	D.SetHeat (false);
	D.SetPortLog (false);
	S->SetWatch (0);

	// cambiar la memoria desde el depurador: como el Z80 (no en la ROM)
	S->DebugWrite (0x7100, -1, 0x55);
	S->DebugWrite (0x0000, -1, 0x55);
	chk ("DebugWrite: en la RAM sí, en la ROM no", S->m_Mem.Read (0x7100) == 0x55 && S->m_Mem.Read (0x0000) == 0xF3);

	// el contador de cuadros del depurador vuelve a 0 al cambiar de modelo
	unsigned nBefore = S->GetFrameCount ();
	S->RunFrame ();
	S->GetAudio ()->ClearBuffer ();
	chk ("cuenta los cuadros", S->GetFrameCount () == nBefore + 1);
	S->SetModel (Model128K);
	chk ("al cambiar de modelo, desde 0", S->GetFrameCount () == 0);
	S->RunFrame ();
	S->GetAudio ()->ClearBuffer ();
	chk ("y sigue contando", S->GetFrameCount () == 1);

	// pausa entre dos cuadros con el 48K esperando en el BASIC (en un HALT):
	// la INT del cuadro siguiente ya está aceptada (PC en 0038); con «paso sin
	// interrupciones», sigue hasta que vuelve (lo que hace el kernel al pausar)
	S->SetModel (Model48K);
	S->Reset ();
	D.Stop ();
	for (int i = 0; i < 100; i++)
	{
		S->RunFrame ();
		S->GetAudio ()->ClearBuffer ();
	}
	uint16_t nRet = 0;
	bool bJust = CDebugControl::JustInterrupted (PC (), SP (), S->m_CPU.isIFF1 (), S->m_CPU.isIFF2 (), 1,
						      S->m_CPU.getRegI (), CSpectrum::DebugRead, S, &nRet);
	chk ("pausa en el BASIC: en 0038, recién entrada la INT", !S->IsFrameOpen () && PC () == 0x0038 && bJust);
	uint16_t nSPBefore = (uint16_t) (SP () + 2);
	D.StartIntReturn (nRet, SP (), CSpectrum::DebugRead, S);
	S->RunFrame ();
	S->GetAudio ()->ClearBuffer ();
	chk ("y sigue hasta la vuelta, con la pila como estaba (razón 6)",
	     S->IsFrameOpen () && PC () == nRet && SP () == nSPBefore && D.GetReason () == 6 && S->m_CPU.isIFF1 ());
	bJust = CDebugControl::JustInterrupted (PC (), SP (), S->m_CPU.isIFF1 (), S->m_CPU.isIFF2 (), 1,
						 S->m_CPU.getRegI (), CSpectrum::DebugRead, S, &nRet);
	chk ("fuera de la rutina no cuenta como recién interrumpida", !bJust);
	chk ("IM 2: el vector de la tabla I*256+FF",
	     [] { S->m_Mem.Write (0xBEFF, 0x34); S->m_Mem.Write (0xBF00, 0x12); uint16_t r;
		  return CDebugControl::JustInterrupted (0x1234, 0x8000, false, false, 2, 0xBE, CSpectrum::DebugRead, S, &r)
			 && !CDebugControl::JustInterrupted (0x0038, 0x8000, false, false, 2, 0xBE, CSpectrum::DebugRead, S, &r); } ());
	chk ("NMI: en 0066 con IFF2 como estaba; con IFF1 a 1, no",
	     [] { uint16_t r; return CDebugControl::JustInterrupted (0x0066, 0x8000, false, true, 1, 0, CSpectrum::DebugRead, S, &r)
				    && !CDebugControl::JustInterrupted (0x0066, 0x8000, true, true, 1, 0, CSpectrum::DebugRead, S, &r); } ());
	D.Stop ();

	// el visor de la pantalla (DebugScreen): parado a mitad del cuadro, lo de
	// encima del rayo se queda como lo dibujó la ULA aunque luego cambie la
	// memoria (con DebugWrite, como el depurador); debajo, el cuadro anterior
	for (int r = 5; r < 9; r++) for (int c = 0; c < 32; c++) S->m_Mem.Write (0x5800 + r * 32 + c, ((c % 8) << 3) | (7 - c % 8));
	S->RunFrame ();
	S->GetAudio ()->ClearBuffer ();
	S->RunFrame ();
	S->GetAudio ()->ClearBuffer ();
	D.AddRaster (120 * 224 + 60);		// (la fila 56 del papel)
	D.Start (CDebugControl::ModeNone, PC (), SP (), 0, CSpectrum::DebugRead, S);
	do
	{
		S->RunFrame ();
		S->GetAudio ()->ClearBuffer ();
	} while (!S->IsFrameOpen ());
	for (int r = 5; r < 9; r++) for (int c = 0; c < 32; c++) S->DebugWrite (0x5800 + r * 32 + c, -1, 0x00);
	static u8 Scr[8 + SCREEN_WIDTH * SCREEN_HEIGHT * 2];
	unsigned nScr = S->DebugScreen (Scr, sizeof Scr);
	auto Px = [] (int x, int y) { u16 v; memcpy (&v, Scr + 8 + ((BORDER_TOP + y) * SCREEN_WIDTH + BORDER_LEFT + x) * 2, 2); return v; };
	u16 Hd[4];
	memcpy (Hd, Scr, 8);
	chk ("DebugScreen: cabecera (ancho, alto, papel)", nScr == sizeof Scr && Hd[0] == SCREEN_WIDTH && Hd[1] == SCREEN_HEIGHT
	     && Hd[2] == BORDER_LEFT && Hd[3] == BORDER_TOP);
	chk ("encima del rayo (fila 40): los colores de antes, uno por columna", Px (8, 40) != Px (16, 40) && Px (16, 40) != Px (24, 40));
	chk ("debajo (fila 64): el cuadro anterior, también con los de antes", Px (8, 64) != Px (16, 64));
	chk ("sin sitio para la imagen, no da nada", S->DebugScreen (Scr, 8) == 0);
	D.ClearRasters ();
	D.Stop ();

	S->SetDebug (0);
	printf (fails ? "%d fallos\n" : "todo OK\n", fails);
	return fails ? 1 : 0;
}
