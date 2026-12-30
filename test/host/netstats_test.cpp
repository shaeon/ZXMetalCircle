// netstats_test.cpp - Las medidas de las copias por la red (netstats.cpp)
#include "netstats.h"
#include <stdio.h>
#include <string.h>

static int fails = 0;
static void chk (const char *pWhat, bool bOK)
{
	printf ("%s  %s\n", bOK ? "ok   " : "FALLO", pWhat);
	if (!bOK) fails++;
}

static void Ctx (CString *p) { *p = "Pi 3, model 48k, cable"; }

int main (void)
{
	CNetStats::s_pContext = Ctx;
	CNetStats A, B;
	CString Line;

	// cuadros de antes de la copia: no cuentan
	CNetStats::s_Frames.nFrames = 100;
	CNetStats::s_Frames.nEmuUs = 999999;
	CNetStats::FrameLate (50000);

	A.Begin ("upload", "juego.tap", 1000000);
	chk ("activa", A.IsActive () && CNetStats::s_nActive == 1);
	chk ("el mayor retraso empieza en 0", CNetStats::s_Frames.nLateMaxUs == 0);
	A.Begin ("upload", "otro", 1000000);		// (otra vez: no cuenta dos)
	chk ("Begin dos veces: una copia", CNetStats::s_nActive == 1);

	for (int i = 0; i < 50; i++)			// 50 cuadros: 12 ms emulando, 3 de tareas, 5 esperando
	{
		CNetStats::s_Frames.nFrames++;
		CNetStats::s_Frames.nEmuUs += 12000;
		CNetStats::s_Frames.nYieldAfterUs += 3000;
		CNetStats::s_Frames.nIdleUs += 5000;
	}
	CNetStats::FrameLate (2500);
	CNetStats::FrameLate (7300);
	CNetStats::s_Frames.nMenuFrames += 3;
	A.AddBytes (1024 * 1024);
	A.AddWait (400000);
	A.AddSD (20000);
	A.AddSD (45600);
	A.AddSD (10000);

	B.Begin ("download", "b.z80", 1500000);
	chk ("dos copias", CNetStats::s_nActive == 2);
	B.AddBytes (2048);
	B.End (1600000, TRUE, "", &Line);
	chk ("acaba una: queda una", CNetStats::s_nActive == 1 && !B.IsActive ());
	chk ("sin cuadros en medio: sin la parte de cuadros", strstr (Line, "frames") == 0);
	printf ("      %s\n", (const char *) Line);

	CString Ctxt;
	Ctx (&Ctxt);
	A.End (3000000, TRUE, Ctxt, &Line);
	printf ("      %s\n", (const char *) Line);
	chk ("ninguna activa", CNetStats::s_nActive == 0 && !A.IsActive ());
	chk ("bytes, tiempo y velocidad", strstr (Line, "net: upload juego.tap: 1024 KB in 2000.0 ms = 512 KB/s") != 0);
	chk ("espera y tarjeta", strstr (Line, "network wait 400.0 ms, SD 75.6 ms (3 ops, max 45.6 ms)") != 0);
	chk ("por cuadro", strstr (Line, "50 frames: per frame emulating 12.0 ms, tasks after it 3.0 ms, waiting 5.0 ms") != 0);
	chk ("tarde", strstr (Line, "late 2 (max 7.3 ms)") != 0);
	chk ("menú", strstr (Line, "3 loops with a menu open") != 0);
	chk ("contexto al final", strstr (Line, "; Pi 3, model 48k, cable") != 0);

	chk ("un núcleo: sin lo del 0 libre", strstr (Line, "core 0 free") == 0);
	A.End (4000000, TRUE, "", &Line);
	chk ("End sin Begin: nada", Line.GetLength () == 0 && CNetStats::s_nActive == 0);

	A.Begin ("upload", "x", 0);
	A.End (0, FALSE, 0, &Line);
	chk ("cortada y sin tiempo: no divide por 0", strstr (Line, "x (cut): 0 KB in 0.0 ms = 0 KB/s") != 0);

	chk ("sin los contadores de TCP: no salen", strstr (Line, "TCP") == 0);

	unsigned nResent = 7, nOutOfOrder = 100;	// (de antes: no cuentan)
	CNetStats::s_pResent = &nResent;
	CNetStats::s_pOutOfOrder = &nOutOfOrder;
	A.Begin ("upload", "x", 0);
	nResent += 2;
	nOutOfOrder += 35;
	A.End (1000, TRUE, "WiFi", &Line);
	chk ("los de TCP, solo los de esta copia", strstr (Line, "; WiFi; TCP segments: 2 resent by the Pi, 35 received out of order") != 0);

	// la máquina en el núcleo 2: el 0, libre para las tareas mientras
	{
		CNetStats B;
		B.Begin ("upload", "dos", 0);
		CNetStats::s_Frames.nFrames += 10;
		CNetStats::s_Frames.nEmuUs += 80000;
		CNetStats::s_Frames.nSharedUs += 69000;
		B.End (200000, TRUE, "", &Line);
		chk ("el 0 libre mientras emula el 2", strstr (Line,
			"per frame emulating 8.0 ms (core 0 free for the tasks 6.9 ms), tasks after it") != 0);
	}

	printf (fails == 0 ? "todo OK\n" : "%d FALLOS\n", fails);
	return fails != 0;
}
