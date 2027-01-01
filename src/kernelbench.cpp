//
// kernelbench.cpp - Medida de la velocidad de la emulación (bench=1; bench=2,
// la del motor de Spec256, abajo)
//
// Con bench=1 en cmdline.txt, al arrancar se ejecuta siempre el mismo
// programa (el de abajo, hecho para esto: no depende de ningún fichero) en
// el 48K, el 128K, el +3 y el TC2048 (en el modo de 512, el que más cuesta
// dibujar; si está su ROM), 50 cuadros para empezar y 500 medidos. Después,
// el 128K con el General Sound (sus dos Z80), el ZX81 con su ROM esperando
// una tecla (lo que cuesta es su imagen, que la hace el Z80) y el Jupiter Ace
// y el SAM Coupé con un programa sin puertos (BenchProgramOther). Se mide
// solo lo que tarda en emularse cada cuadro (RunFrame): ni la espera al
// refresco, ni el sonido, ni el escalado. Los cuadros van a su velocidad
// normal (50 por segundo) y se ven en pantalla. El resultado sale abajo y se
// añade a SD:/medida.txt, para comparar versiones (la reestructuración en
// una capa de máquinas no debe hacer más lento el emulador).
//
// El programa trabaja sin parar, con las interrupciones desactivadas, para
// que cada cuadro cueste lo mismo:
//
//	8000 F3          DI
//	8001 31 00 00    LD SP,0
//	8004 21 00 00 loop: LD HL,0       ; la ROM a la pantalla (memoria contenida)
//	8007 11 00 40    LD DE,4000h
//	800A 01 00 18    LD BC,1800h
//	800D ED B0       LDIR
//	800F 0E 10       LD C,16          ; el borde: 16 x 256 OUT (FEh)
//	8011 06 00    b1: LD B,0
//	8013 D3 FE    b2: OUT (FEh),A
//	8015 3C          INC A
//	8016 E6 07       AND 7
//	8018 10 F9       DJNZ b2
//	801A 0D          DEC C
//	801B 20 F4       JR NZ,b1
//	801D 21 00 58    LD HL,5800h      ; los atributos
//	8020 3C          INC A
//	8021 77          LD (HL),A
//	8022 11 01 58    LD DE,5801h
//	8025 01 FF 02    LD BC,02FFh
//	8028 ED B0       LDIR
//	802A 16 10       LD D,16          ; el AY: 16 x 14 registros
//	802C 1E 00    a1: LD E,0
//	802E 01 FD FF a2: LD BC,FFFDh
//	8031 ED 59       OUT (C),E
//	8033 06 BF       LD B,BFh
//	8035 ED 51       OUT (C),D
//	8037 1C          INC E
//	8038 7B          LD A,E
//	8039 FE 0E       CP 14
//	803B 38 F1       JR C,a2
//	803D 15          DEC D
//	803E 20 EC       JR NZ,a1
//	8040 1E 00       LD E,0           ; paginación del 128: bancos 0 a 7
//	8042 01 FD 7F p1: LD BC,7FFDh
//	8045 ED 59       OUT (C),E
//	8047 21 00 00    LD HL,0          ; 1 KB a F000h (lejos del programa
//	804A 11 00 F0    LD DE,F000h      ; también con el banco 2 arriba)
//	804D 01 00 04    LD BC,0400h
//	8050 ED B0       LDIR
//	8052 1C          INC E
//	8053 7B          LD A,E
//	8054 FE 08       CP 8
//	8056 38 EA       JR C,p1
//	8058 DD 21 00 90 LD IX,9000h      ; instrucciones con IX
//	805C 06 00       LD B,0
//	805E DD 7E 01 x1: LD A,(IX+1)
//	8061 DD 86 02    ADD A,(IX+2)
//	8064 DD 77 03    LD (IX+3),A
//	8067 DD CB 04 06 RLC (IX+4)
//	806B DD 23       INC IX
//	806D 10 EF       DJNZ x1
//	806F C3 04 80    JP loop
//
// En el 48K y el TC2048, los OUT al AY y a 7FFDh no hacen nada (no se
// decodifican). En el TC2048, la ROM copiada a 0x4000 se ve a 512 con lo
// que haya en 0x6000.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "kernel.h"
#include "benchprog.h"
#include "version.h"
#include "i18n.h"
#include <circle/machineinfo.h>
#include <circle/timer.h>
#include <circle/util.h>

#define BENCH_WARMUP	50
#define BENCH_FRAMES	500

static const char FromBench[] = "bench";


// Un .Z80 v3 con el programa en 8000h (el resto de la memoria, como quede
// tras el reset). Hardware: 0 = 48K, 4 = 128K, 7 = +3, 14 = TC2048 (con el
// modo de 512 puesto: el byte 36 es el puerto FF).
static unsigned MakeSnapshot (u8 *pBuffer, u8 nHardware)
{
	const unsigned nHeader = 32 + 54;
	memset (pBuffer, 0, nHeader + 3 + 0x4000);

	pBuffer[10] = 0x3F;			// I (como tras la ROM)
	pBuffer[12] = 0x0E;			// borde 7
	pBuffer[29] = 0x01;			// IM 1 (con DI: no se usa)
	pBuffer[30] = 54;			// v3
	pBuffer[32] = BENCH_ORG & 0xFF;		// PC
	pBuffer[33] = BENCH_ORG >> 8;
	pBuffer[34] = nHardware;
	pBuffer[36] = nHardware == 14 ? 0x06 : 0x00;

	// un bloque sin comprimir: el de 8000h (48K: página 4; 128K y +3: banco 2)
	u8 *pBlock = pBuffer + nHeader;
	pBlock[0] = 0xFF;
	pBlock[1] = 0xFF;
	pBlock[2] = nHardware == 0 || nHardware == 14 ? 4 : 3 + 2;
	memcpy (pBlock + 3, BenchProgram, sizeof BenchProgram);

	return nHeader + 3 + 0x4000;
}

void CKernel::RunBenchmark (void)
{
	static const struct
	{
		TModel Model;
		u8 nHardware;
		const char *pName;
	}
	Tests[] =
	{
		{Model48K,   0, "48K"},
		{Model128K,  4, "128K"},
		{ModelPlus3, 7, "+3"},
		{ModelTC2048, 14, "TC2048"}
	};

	TModel SavedModel = m_pSpectrum->GetModel ();
	u8 *pSnapshot = new u8[32 + 54 + 3 + 0x4000];
	if (pSnapshot == 0)
	{
		return;
	}

	CString Report;
	Report.Format ("ZXMetalCircle %s - %s, %u bits, %u MHz, %u C%s\r\n",
		       ZXCIRCLE_VERSION, CMachineInfo::Get ()->GetMachineName (),
#if AARCH == 64
		       64,
#else
		       32,
#endif
		       GetCPUMHz (), GetCelsius (),
#ifdef ARM_ALLOW_MULTI_CORE
		       m_pCores != 0 ? ", multinucleo" : ""
#else
		       ""
#endif
		       );
	CString Summary;

	for (unsigned t = 0; t < sizeof Tests / sizeof Tests[0]; t++)
	{
		if (!m_pSpectrum->IsModelAvailable (Tests[t].Model))
		{
			CString Line;
			Line.Format ("%-6s sin sus ROMs: no se mide\r\n", Tests[t].pName);
			Report.Append (Line);
			continue;
		}
		// en ese modelo (con el Inves, el 48ES o el TC2048 puestos, un .Z80
		// de 48K se cargaría en ellos; y desde el ZX81, vuelta al Spectrum)
		SetModel (Tests[t].Model);
		unsigned nSize = MakeSnapshot (pSnapshot, Tests[t].nHardware);
		const char *pError = m_pMachine->LoadState (pSnapshot, nSize, "bench.z80");
		if (pError != 0)
		{
			m_Logger.Write (FromBench, LogError, "%s: %s", Tests[t].pName, pError);
			continue;
		}

		unsigned nFrameUs = m_pMachine->GetFrameUs ();
		unsigned nMin, nMax;
		unsigned nAvg = MeasureFrames (Tests[t].pName, BENCH_WARMUP, &nMin, &nMax);
		unsigned nPercent10 = nAvg * 1000 / nFrameUs;
		CString Line;
		Line.Format ("%-6s media %5u us  min %5u  max %5u  (%u,%u %% de %u us)\r\n",
			     Tests[t].pName, nAvg, nMin, nMax, nPercent10 / 10, nPercent10 % 10, nFrameUs);
		Report.Append (Line);
		m_Logger.Write (FromBench, LogNotice, "%s", (const char *) Line);

		CString Part;
		// (con los cuatro, «ms» una sola vez al final, para que quepa)
		Part.Format ("%s%s %u,%u", Summary.GetLength () > 0 ? "  " : "",
			     Tests[t].pName, nAvg / 1000, nAvg % 1000 / 100);
		Summary.Append (Part);
	}
	if (Summary.GetLength () > 0)
	{
		Summary.Append (" ms");
	}
	delete [] pSnapshot;

	RunOtherBenchmarks (&Report);

	SetModel (Model48K);			// (la imagen, desde el Spectrum)
	RunRenderBenchmark (&Report);

	Report.Append ("\r\n");
	WriteFile ("SD:/medida.txt", (const u8 *) (const char *) Report, Report.GetLength (), TRUE);

	SetModel (SavedModel);		// y vuelta a empezar, como al arrancar

	strncpy (m_OptionWarning, Summary, sizeof m_OptionWarning - 1);
	m_OptionWarning[sizeof m_OptionWarning - 1] = '\0';
	ShowMessage (m_OptionWarning);
	m_nWarningFrames = 1500;			// unos 30 s (también en medida.txt)
	m_nMessageFrames = m_nWarningFrames;
}

// Una línea más de medida.txt, con la máquina que esté puesta
void CKernel::MeasureAndReport (const char *pName, unsigned nWarmup, CString *pReport)
{
	unsigned nFrameUs = m_pMachine->GetFrameUs ();
	unsigned nMin, nMax;
	unsigned nAvg = MeasureFrames (pName, nWarmup, &nMin, &nMax);
	unsigned nPercent10 = nAvg * 1000 / nFrameUs;
	CString Line;
	Line.Format ("%-7s media %5u us  min %5u  max %5u  (%u,%u %% de %u us)\r\n",
		     pName, nAvg, nMin, nMax, nPercent10 / 10, nPercent10 % 10, nFrameUs);
	pReport->Append (Line);
	m_Logger.Write (FromBench, LogNotice, "%s", (const char *) Line);
}

// Las otras máquinas (cada una con su copia del Z80: Z80Core). Sin su ROM, no
// se miden
void CKernel::RunOtherBenchmarks (CString *pReport)
{
	// el General Sound, en un 128K: su Z80 trabaja siempre
	CGeneralSound *pGS = m_pSpectrum->GetGeneralSound ();
	if (m_pSpectrum->IsModelAvailable (Model128K) && pGS->HasROM ())
	{
		unsigned nOldKB = pGS->GetRAMKB ();
		m_pSpectrum->SetGeneralSound (nOldKB != 0 ? nOldKB : 512);
		SetModel (Model128K);
		if (m_pSpectrum->IsGeneralSoundActive ())
		{
			MeasureAndReport ("128K+GS", 150, pReport);
		}
		m_pSpectrum->SetGeneralSound (nOldKB);
	}

	if (IsRealZX81ROMPresent (OtherZX81) && StartRealZX81 (OtherZX81))
	{
		for (unsigned i = 0; i < 300; i++)	// hasta la K del cursor
		{
			RunMachineFrame ();
			m_pMachine->GetAudio ()->ClearBuffer ();
		}
		MeasureAndReport ("ZX81", BENCH_WARMUP, pReport);
	}

	for (unsigned n = 0; n < 2; n++)
	{
		CDebugTarget *pTarget;
		if (n == 0)
		{
			if (!IsJupiterAceROMPresent () || !StartJupiterAce ())
			{
				continue;
			}
			m_pJupiterAce->SetRAMExpansion (48);	// (el programa va en 8000h)
			pTarget = m_pJupiterAce;
		}
		else
		{
			if (!IsSAMROMPresent () || !StartSAM ())
			{
				continue;
			}
			pTarget = m_pSAM;
		}
		for (unsigned i = 0; i < 300; i++)	// que la ROM acabe de arrancar
		{
			RunMachineFrame ();
			m_pMachine->GetAudio ()->ClearBuffer ();
		}
		for (unsigned i = 0; i < sizeof BenchProgramOther; i++)
		{
			pTarget->DebugPoke (BENCH_ORG + i, -1, BenchProgramOther[i]);
		}
		if (pTarget->DebugPeek (BENCH_ORG) != BenchProgramOther[0])
		{
			continue;			// (ahí no hay RAM)
		}
		Z80Regs *pCPU = pTarget->DebugCPUWrite ();
		pCPU->setIFF1 (false);
		pCPU->setIFF2 (false);
		pCPU->setHalted (false);
		pCPU->setRegPC (BENCH_ORG);
		MeasureAndReport (n == 0 ? "Ace" : "SAM", BENCH_WARMUP, pReport);
	}
}

// Lo que tarda en emularse cada cuadro (RunFrame), como en bench=1: nWarmup
// cuadros para empezar y BENCH_FRAMES medidos, a 50 por segundo y en pantalla
unsigned CKernel::MeasureFrames (const char *pName, unsigned nWarmup, unsigned *pMin, unsigned *pMax)
{
	unsigned nFrameUs = m_pMachine->GetFrameUs ();
	u64 nSum = 0;
	unsigned nMin = ~0U, nMax = 0;
	CString Busy;
	for (unsigned nFrame = 0; nFrame < nWarmup + BENCH_FRAMES; nFrame++)
	{
		unsigned nStart = CTimer::GetClockTicks ();
		unsigned nUs = RunMachineFrame ();
		m_pMachine->GetAudio ()->ClearBuffer ();	// sin sonido

		if (nFrame >= nWarmup)
		{
			nSum += nUs;
			if (nUs < nMin) nMin = nUs;
			if (nUs > nMax) nMax = nUs;
		}

		if (nFrame % 25 == 0)
		{
			Busy.Format (T ("Midiendo la velocidad: %s (%u s)"), pName,
				     (nWarmup + BENCH_FRAMES - nFrame) / 50);
			ShowMessage (Busy);
		}
		memcpy (m_pOverlay, m_pMachine->GetScreenBuffer (),
			SCREEN_WIDTH * SCREEN_HEIGHT * sizeof (TPixel));
		m_nMessageFrames = 1;
		DrawMessage (m_pOverlay);
		ShowFrame (m_pOverlay);
		while (CTimer::GetClockTicks () - nStart < nFrameUs)
		{
			m_Scheduler.Yield ();
		}
	}
	*pMin = nMin;
	*pMax = nMax;
	return (unsigned) (nSum / BENCH_FRAMES);
}

// bench=2: el motor de Spec256 (los 8 carriles detrás del Z80; fase 1, sin
// juego: los planos, copia de la memoria). En el 48K, dos cargas: el programa
// de bench=1 (mucho LDIR, OUT e IX) y la ROM esperando una tecla (lo normal
// de un programa en BASIC o un juego en su menú), cada una sin el motor y con
// él; y el programa con el motor y el sonido encima (AY, TurboSound y
// TurboSound FM). El resultado, abajo y en SD:/spec256.txt
void CKernel::RunSpec256Benchmark (void)
{
	if (!m_pSpectrum->IsModelAvailable (Model48K))
	{
		return;
	}
	TModel SavedModel = m_pSpectrum->GetModel ();
	u8 *pSnapshot = new u8[32 + 54 + 3 + 0x4000];
	if (pSnapshot == 0)
	{
		return;
	}

	CString Report;
	Report.Format ("ZXMetalCircle %s - %s, %u bits, %u MHz, %u C - motor Spec256\r\n",
		       ZXCIRCLE_VERSION, CMachineInfo::Get ()->GetMachineName (),
#if AARCH == 64
		       64,
#else
		       32,
#endif
		       GetCPUMHz (), GetCelsius ());
	CString Summary;

	// sin sonido del AY en las cuatro primeras (como se tenga puesto, al final)
	boolean bAYInterface = m_pSpectrum->GetAYInterface ();
	unsigned nTSModels = m_pSpectrum->GetTurboSoundModels ();
	unsigned nTSFMModels = m_pSpectrum->GetTSFMModels ();
	m_pSpectrum->SetAYInterface (FALSE);
	m_pSpectrum->SetTurboSoundModels (0);
	m_pSpectrum->SetTSFMModels (0);

	static const char *Loads[] = {"programa", "ROM"};
	for (unsigned w = 0; w < 2; w++)
	{
		unsigned Avg[2];
		for (unsigned e = 0; e < 2; e++)
		{
			SetModel (Model48K);		// (el 48K de verdad: ver RunBenchmark)
			unsigned nSize = MakeSnapshot (pSnapshot, 0);
			const char *pError = m_pMachine->LoadState (pSnapshot, nSize, "bench.z80");
			if (pError != 0)
			{
				m_Logger.Write (FromBench, LogError, "%s", pError);
				delete [] pSnapshot;
				m_pSpectrum->SetAYInterface (bAYInterface);
				m_pSpectrum->SetTurboSoundModels (nTSModels);
				m_pSpectrum->SetTSFMModels (nTSFMModels);
				return;
			}
			unsigned nWarmup = BENCH_WARMUP;
			if (w == 1)
			{
				// la ROM, desde el reset hasta el mensaje del copyright
				m_pSpectrum->Reset ();
				for (unsigned i = 0; i < 150; i++)
				{
					RunMachineFrame ();
					m_pMachine->GetAudio ()->ClearBuffer ();
				}
			}
			if (e == 1 && !m_pSpectrum->AttachSpec256 (TRUE))
			{
				m_Logger.Write (FromBench, LogError, "sin memoria para el motor");
				delete [] pSnapshot;
				m_pSpectrum->SetAYInterface (bAYInterface);
				m_pSpectrum->SetTurboSoundModels (nTSModels);
				m_pSpectrum->SetTSFMModels (nTSFMModels);
				return;
			}

			CString Name;
			Name.Format ("%s%s", Loads[w], e == 1 ? " + Spec256" : "");
			unsigned nMin, nMax;
			Avg[e] = MeasureFrames (Name, nWarmup, &nMin, &nMax);
			m_pSpectrum->AttachSpec256 (FALSE);

			unsigned nFrameUs = m_pMachine->GetFrameUs ();
			unsigned nPercent10 = Avg[e] * 1000 / nFrameUs;
			CString Line;
			Line.Format ("%-19s media %5u us  min %5u  max %5u  (%u,%u %% de %u us)\r\n",
				     (const char *) Name, Avg[e], nMin, nMax, nPercent10 / 10, nPercent10 % 10, nFrameUs);
			Report.Append (Line);
			m_Logger.Write (FromBench, LogNotice, "%s", (const char *) Line);
		}

		// lo que cuesta el motor: cuántas veces más
		unsigned nTimes10 = Avg[0] != 0 ? (Avg[1] * 10 + Avg[0] / 2) / Avg[0] : 0;
		CString Line;
		Line.Format ("%-19s x%u,%u\r\n", "con el motor:", nTimes10 / 10, nTimes10 % 10);
		Report.Append (Line);
		CString Part;
		Part.Format ("%s%s %u,%u>%u,%u ms", Summary.GetLength () > 0 ? "  " : "", Loads[w],
			     Avg[0] / 1000, Avg[0] % 1000 / 100, Avg[1] / 1000, Avg[1] % 1000 / 100);
		Summary.Append (Part);
	}
	// el sonido encima (los juegos con música AY en el .256, o TurboSound):
	// el programa, que escribe los 14 registros del AY 16 veces por cuadro,
	// con el motor y el interfaz AY, la TurboSound y la TurboSound FM (con el
	// FM encendido en los dos chips)
	static const char *Sounds[] = {"programa + S256 + AY", "programa + S256 + TS", "programa + S256 + TSFM"};
	for (unsigned n = 0; n < 3; n++)
	{
		SetModel (Model48K);
		unsigned nSize = MakeSnapshot (pSnapshot, 0);
		if (m_pMachine->LoadState (pSnapshot, nSize, "bench.z80") != 0)
		{
			break;
		}
		m_pSpectrum->SetAYInterface (TRUE);
		m_pSpectrum->SetTurboSound (n >= 1);
		m_pSpectrum->SetTSFM (n >= 2);
		if (n >= 2)
		{
			// 11111FSC: FM encendido en cada chip (C = 0, el 2.º), y un
			// registro del FM escrito (el FM de un chip solo trabaja desde
			// que se usa)
			static const u8 Chips[] = {0xFA, 0xFB};
			for (u8 nChip : Chips)
			{
				m_pSpectrum->OutPort (0xFFFD, nChip);
				m_pSpectrum->OutPort (0xFFFD, 0x27);
				m_pSpectrum->OutPort (0xBFFD, 0x00);
			}
		}
		if (!m_pSpectrum->AttachSpec256 (TRUE))
		{
			break;
		}
		unsigned nMin, nMax;
		unsigned nAvg = MeasureFrames (Sounds[n], BENCH_WARMUP, &nMin, &nMax);
		m_pSpectrum->AttachSpec256 (FALSE);

		unsigned nFrameUs = m_pMachine->GetFrameUs ();
		unsigned nPercent10 = nAvg * 1000 / nFrameUs;
		CString Line;
		Line.Format ("%-22s media %5u us  min %5u  max %5u  (%u,%u %% de %u us)  [AY %u TS %u FM %u]\r\n",
			     Sounds[n], nAvg, nMin, nMax, nPercent10 / 10, nPercent10 % 10, nFrameUs,
			     m_pSpectrum->HasAY () ? 1 : 0, m_pSpectrum->HasTurboSound () ? 1 : 0,
			     m_pSpectrum->HasTSFM () ? 1 : 0);
		Report.Append (Line);
		m_Logger.Write (FromBench, LogNotice, "%s", (const char *) Line);
	}
	m_pSpectrum->SetAYInterface (bAYInterface);
	m_pSpectrum->SetTurboSoundModels (nTSModels);
	m_pSpectrum->SetTSFMModels (nTSFMModels);

	delete [] pSnapshot;

	Report.Append ("\r\n");
	WriteFile ("SD:/spec256.txt", (const u8 *) (const char *) Report, Report.GetLength (), TRUE);

	SetModel (SavedModel);

	strncpy (m_OptionWarning, Summary, sizeof m_OptionWarning - 1);
	m_OptionWarning[sizeof m_OptionWarning - 1] = '\0';
	ShowMessage (m_OptionWarning);
	m_nWarningFrames = 1500;
	m_nMessageFrames = m_nWarningFrames;
}

// test512=1: líneas de 512 de prueba en la mitad de arriba del papel (las de
// abajo, las normales). Cuatro bandas de 24 líneas: rayas de 1 píxel, rayas de
// 2, damero de 1 y un degradado de los 16 colores, cada uno de 32 píxeles
void CKernel::FillWideTest (TWideLines *pWide)
{
	static const TPixel Black = 0x0000, White = 0xFFFF;
	memset (pWide->Wide, 0, sizeof pWide->Wide);
	for (unsigned n = 0; n < WIDE_LINES; n++)
	{
		pWide->Wide[BORDER_TOP + n] = n < 96;
		for (unsigned x = 0; x < WIDE_WIDTH; x++)
		{
			TPixel nPixel;
			switch (n / 24)
			{
			case 0:	nPixel = (x & 1) ? White : Black;		break;
			case 1:	nPixel = (x & 2) ? White : Black;		break;
			case 2:	nPixel = ((x ^ n) & 1) ? White : Black;		break;
			default: nPixel = (TPixel) (((x / 32) * 0x1111) | 0x0821);	break;
			}
			pWide->Pixels[n][x] = nPixel;
		}
	}
}

// Medida del paso de la imagen a la pantalla (CVideo::Render, en este núcleo,
// con el núcleo 1 parado): normal, y preparada para las líneas de 512 sin
// ninguna, con la mitad y con todas
void CKernel::RunRenderBenchmark (CString *pReport)
{
	static const unsigned Frames = 100;
	TWideLines *pWide = new TWideLines;
	if (pWide == 0)
	{
		return;
	}
	FillWideTest (pWide);

#ifdef ARM_ALLOW_MULTI_CORE
	if (m_pVideoCore != 0)
	{
		m_pVideoCore->Pause ();
	}
#endif
	boolean bWasWide = m_Video.IsWideMode ();
	const TPixel *pScreen = m_pMachine->GetScreenBuffer ();

	static const struct { boolean bWide; unsigned nLines; const char *pName; } Tests[] =
	{
		{FALSE, 0,   "normal"},
		{TRUE,  0,   "preparada, sin 512"},
		{TRUE,  96,  "96 lineas de 512"},
		{TRUE,  192, "192 lineas de 512"}
	};
	for (unsigned t = 0; t < sizeof Tests / sizeof Tests[0]; t++)
	{
		m_Video.SetWideMode (Tests[t].bWide);
		for (unsigned n = 0; n < WIDE_LINES; n++)
		{
			pWide->Wide[BORDER_TOP + n] = n < Tests[t].nLines;
		}

		unsigned nStart = CTimer::GetClockTicks ();
		for (unsigned i = 0; i < Frames; i++)
		{
			m_Video.Render (pScreen, pWide);
		}
		unsigned nUs = (CTimer::GetClockTicks () - nStart) / Frames;

		CString Scale;
		if (m_Video.GetRepeat () == 0)
		{
			Scale = "fraccionario";
		}
		else
		{
			Scale.Format ("x%u", m_Video.GetRepeat ());
		}
		CString Line;
		Line.Format ("Imagen %-18s %5u us  (framebuffer %ux%u, %s)\r\n", Tests[t].pName, nUs,
			     m_Video.GetFBWidth (), m_Video.GetFBHeight (), (const char *) Scale);
		pReport->Append (Line);
		m_Logger.Write (FromBench, LogNotice, "%s", (const char *) Line);
	}

	m_Video.SetWideMode (bWasWide);
#ifdef ARM_ALLOW_MULTI_CORE
	if (m_pVideoCore != 0)
	{
		m_pVideoCore->Resume ();
	}
#endif
	delete pWide;
}
