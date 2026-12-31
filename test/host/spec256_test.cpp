// Spec256: el motor de los 8 carriles (src/spec256.h)
//
//  1. Igualdad con el Z80 (z80cpp): si los planos son la memoria del maestro y
//     los carriles empiezan con sus registros, cada carril tiene que hacer
//     exactamente lo que el maestro: los mismos registros (y el mismo
//     acarreo) tras cada instrucción y la misma memoria. Con código aleatorio
//     (todas las instrucciones, prefijos incluidos), interrupciones y NMI.
//     Lo pasan el motor de 64 bits y el escalar.
//  2. Los 8 carriles juntos (64 bits) contra 8 motores escalares, cada uno
//     con su plano: con planos y registros distintos en cada carril, ninguno
//     pisa al de al lado (el acarreo de un byte no pasa al siguiente).
//  3. El contrato: las direcciones son las del maestro, cada carril su
//     acarreo, PUSH AF con las banderas del maestro, IN con lo que leyó el
//     maestro, la aritmética mono.
//
//   g++ -O2 -std=c++17 -I. -I../../src -I../../third_party/z80cpp
//       spec256_test.cpp ../../third_party/z80cpp/z80.cpp -o spec256_test
//   (argumento: las vueltas; 200 si no se da. COBERTURA=1: las instrucciones
//    que no salieron; DBGMEM=n: la memoria entera tras cada instrucción desde
//    la vuelta n)
//
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include "z80.h"
#include "spec256.h"

static int fails = 0;
static void chk (const char *pName, bool b)
{
	printf ("%s %s\n", b ? "ok   " : "FALLO", pName);
	if (!b)
	{
		fails++;
	}
}

static uint32_t s_nSeed = 12345;
static uint32_t Rand (void)
{
	s_nSeed ^= s_nSeed << 13;
	s_nSeed ^= s_nSeed >> 17;
	s_nSeed ^= s_nSeed << 5;
	return s_nSeed;
}

typedef CSpec256Engine<TSpec256Swar> CSwar;
typedef CSpec256Engine<TSpec256Scalar> CScalar;

// La máquina de prueba: 64K de RAM, puertos que devuelven lo que toque, y
// los ganchos que en el emulador pone CSpectrum
class CHost : public Z80operations
{
public:
	CHost (void) : m_CPU (this), m_bNeedBegin (true), m_nINT (0), m_bINT (false),
		m_pSwar (0), m_nScalars (0)
	{
		m_CPU.setExecDone (true);
	}

	uint8_t fetchOpcode (uint16_t a) override	{ return Mem[a]; }
	uint8_t peek8 (uint16_t a) override		{ return Mem[a]; }
	void poke8 (uint16_t a, uint8_t v) override	{ Mem[a] = v; }
	uint16_t peek16 (uint16_t a) override		{ return Mem[a] | (Mem[(uint16_t) (a + 1)] << 8); }
	void poke16 (uint16_t a, RegisterPair w) override
	{
		Mem[a] = w.byte8.lo;
		Mem[(uint16_t) (a + 1)] = w.byte8.hi;
	}
	uint8_t inPort (uint16_t) override		{ return (uint8_t) Rand (); }
	void outPort (uint16_t, uint8_t) override	{}
	void addressOnBus (uint16_t, int32_t) override	{}
	void interruptHandlingTime (int32_t) override
	{
		// el maestro acepta una INT o una NMI (aún sin guardar el PC)
		if (m_pSwar != 0)
		{
			m_pSwar->Interrupt (m_CPU.getRegSP ());
		}
		for (unsigned i = 0; i < m_nScalars; i++)
		{
			m_pScalar[i]->Interrupt (m_CPU.getRegSP ());
		}
		m_bNeedBegin = true;
	}
	bool isActiveINT () override			{ return m_bINT; }
#ifdef WITH_BREAKPOINT_SUPPORT
	uint8_t breakpoint (uint16_t, uint8_t opcode) override	{ return opcode; }
#endif
	void execDone (void) override
	{
		// (como CSpectrum: z80cpp también avisa en las esperas de la HALT,
		// que no son instrucciones para los carriles)
		if (m_bHalted)
		{
			m_bHalted = false;
			return;
		}
		TSpec256Master Post = State ();
		if (m_pSwar != 0)
		{
			m_pSwar->End (Post, Read, this);
		}
		for (unsigned i = 0; i < m_nScalars; i++)
		{
			m_pScalar[i]->End (Post, Read, this);
		}
		m_bNeedBegin = true;
	}
	uint16_t m_nPrePC;

	static uint8_t Read (uint16_t a, void *p)	{ return ((CHost *) p)->Mem[a]; }

	TSpec256Master State (void) const
	{
		TSpec256Master M;
		M.AF = m_CPU.getRegAF (); M.BC = m_CPU.getRegBC (); M.DE = m_CPU.getRegDE ();
		M.HL = m_CPU.getRegHL (); M.IX = m_CPU.getRegIX (); M.IY = m_CPU.getRegIY ();
		M.SP = m_CPU.getRegSP (); M.PC = m_CPU.getRegPC ();
		M.I = m_CPU.getRegI (); M.R = m_CPU.getRegR ();
		return M;
	}

	// una instrucción completa (con sus prefijos), y una INT de vez en cuando
	void Step (void)
	{
		m_bINT = (++m_nINT % 23) == 0;
		if (m_nINT % 97 == 0)
		{
			m_CPU.triggerNMI ();
		}
		do
		{
			if (m_bNeedBegin)
			{
				TSpec256Master Pre = State ();
				m_nPrePC = Pre.PC;
				if (m_pSwar != 0)
				{
					m_pSwar->Begin (Pre, Read, this);
				}
				for (unsigned i = 0; i < m_nScalars; i++)
				{
					m_pScalar[i]->Begin (Pre, Read, this);
				}
				m_bNeedBegin = false;
			}
			m_bHalted = m_CPU.isHalted ();
			m_CPU.execute ();
		}
		while (!m_bNeedBegin && !m_CPU.isHalted ());
		// (lo mismo que hacerlo al empezar la siguiente; así la vuelta de una
		// interrupción ya está en los planos al comparar)
		if (m_bNeedBegin)
		{
			TSpec256Master Pre = State ();
			m_nPrePC = Pre.PC;
			if (m_pSwar != 0)
			{
				m_pSwar->Begin (Pre, Read, this);
			}
			for (unsigned i = 0; i < m_nScalars; i++)
			{
				m_pScalar[i]->Begin (Pre, Read, this);
			}
			m_bNeedBegin = false;
		}
	}

	uint8_t Mem[65536];
	Z80 m_CPU;
	bool m_bNeedBegin;
	bool m_bHalted = false;
	unsigned m_nINT;
	bool m_bINT;
	CSwar *m_pSwar;
	CScalar *m_pScalar[8];
	unsigned m_nScalars;
};

static CHost Host;

// Código aleatorio: bytes al azar, con más prefijos de lo normal, y casi sin
// saltos (si no, el procesador se queda enseguida en un bucle corto)
static void RandomCode (uint8_t *pMem)
{
	for (unsigned i = 0; i < 65536; i++)
	{
		pMem[i] = (uint8_t) Rand ();
	}
	for (unsigned i = 0; i < 65536; i++)
	{
		uint8_t b = pMem[i];
		unsigned r = Rand () % 100;
		if (r < 6)
		{
			pMem[i] = 0xDD;
		}
		else if (r < 12)
		{
			pMem[i] = 0xFD;
		}
		else if (r < 18)
		{
			pMem[i] = 0xED;
		}
		else if (r < 24)
		{
			pMem[i] = 0xCB;
		}
		else if (r < 27 && i < 65532)
		{
			// DD CB d op / FD CB d op entera
			pMem[i] = Rand () & 1 ? 0xDD : 0xFD;
			pMem[i + 1] = 0xCB;
			pMem[i + 2] = (uint8_t) Rand ();
			pMem[i + 3] = (uint8_t) Rand ();
			i += 3;
		}
		// saltos (JR, DJNZ, JP, CALL, RET, RST, JP (HL)) casi siempre NOP
		else if (   (b == 0x10 || b == 0x18 || (b & 0xE7) == 0x20 || (b & 0xC7) == 0xC2
			  || b == 0xC3 || (b & 0xC7) == 0xC4 || b == 0xCD || (b & 0xC7) == 0xC0
			  || b == 0xC9 || (b & 0xC7) == 0xC7 || b == 0xE9 || b == 0x76)
			 && Rand () % 10 != 0)
		{
			pMem[i] = 0x00;
		}
	}
}

static void RandomRegs (void)
{
	Z80Regs &Z = Host.m_CPU;
	Z.setRegAF ((uint16_t) Rand ()); Z.setRegBC ((uint16_t) Rand ());
	Z.setRegDE ((uint16_t) Rand ()); Z.setRegHL ((uint16_t) Rand ());
	Z.setRegAFx ((uint16_t) Rand ()); Z.setRegBCx ((uint16_t) Rand ());
	Z.setRegDEx ((uint16_t) Rand ()); Z.setRegHLx ((uint16_t) Rand ());
	Z.setRegIX ((uint16_t) Rand ()); Z.setRegIY ((uint16_t) Rand ());
	Z.setRegSP ((uint16_t) Rand ()); Z.setRegPC ((uint16_t) Rand ());
	Z.setIFF1 (Rand () & 1); Z.setIFF2 (Rand () & 1);
	Z.setIM ((Z80::IntMode) (Rand () % 3));
	Z.setHalted (false);
}

template <class E>
static void FromMaster (E *pE)
{
	Z80Regs &Z = Host.m_CPU;
	pE->SetFromMaster (Host.State (), Z.getRegAFx (), Z.getRegBCx (), Z.getRegDEx (), Z.getRegHLx ());
}

// los registros de un carril (en el de 64 bits, el byte p) contra el maestro
template <class P>
static bool SameAsMaster (const CSpec256Engine<P> &e, unsigned p, char *pWhy)
{
	Z80Regs &Z = Host.m_CPU;
	const struct { typename P::L v; uint8_t m; const char *n; } R[] =
	{
		{e.A, Z.getRegA (), "A"}, {e.B, Z.getRegB (), "B"}, {e.C, Z.getRegC (), "C"},
		{e.D, Z.getRegD (), "D"}, {e.E, Z.getRegE (), "E"}, {e.H, Z.getRegH (), "H"},
		{e.Lr, Z.getRegL (), "L"},
		{e.IXH, (uint8_t) (Z.getRegIX () >> 8), "IXH"}, {e.IXL, (uint8_t) Z.getRegIX (), "IXL"},
		{e.IYH, (uint8_t) (Z.getRegIY () >> 8), "IYH"}, {e.IYL, (uint8_t) Z.getRegIY (), "IYL"},
		{e.A2, Z.getRegAx (), "A'"}, {e.B2, Z.getRegBx (), "B'"}, {e.C2, Z.getRegCx (), "C'"},
		{e.D2, Z.getRegDx (), "D'"}, {e.E2, Z.getRegEx (), "E'"}, {e.H2, Z.getRegHx (), "H'"},
		{e.L2, Z.getRegLx (), "L'"},
		{e.Cy, (uint8_t) (Z.getFlags () & 1), "acarreo"}, {e.Cy2, (uint8_t) (Z.getRegFx () & 1), "acarreo'"}
	};
	for (const auto &r : R)
	{
		if (P::Get (r.v, p) != r.m)
		{
			sprintf (pWhy, "%s=%02X (maestro %02X)", r.n, P::Get (r.v, p), r.m);
			return false;
		}
	}
	return true;
}

static bool s_Cover[5][256];

// 1. planos = memoria: cada carril, igual que el maestro
template <class P>
static void TestEquality (const char *pName, unsigned nRuns, unsigned nSteps)
{
	static typename P::L Planes[4][16384];
	CSpec256Engine<P> *pE = new CSpec256Engine<P>;
	for (unsigned s = 0; s < 4; s++)
	{
		pE->SetSlot (s, Planes[s], false);
	}
	unsigned nBad = 0;
	char Why[80] = "";
	uint8_t Op[4] = {0, 0, 0, 0};
	unsigned long nInstr = 0;
	for (unsigned nRun = 0; nRun < nRuns && nBad == 0; nRun++)
	{
		RandomCode (Host.Mem);
		RandomRegs ();
		for (unsigned a = 0; a < 65536; a++)
		{
			pE->PokeMaster ((uint16_t) a, Host.Mem[a]);
		}
		FromMaster (pE);
		Host.m_pSwar = 0;
		Host.m_nScalars = 0;
		if (P::Lanes == 8)
		{
			Host.m_pSwar = (CSwar *) (void *) pE;
		}
		else
		{
			Host.m_pScalar[0] = (CScalar *) (void *) pE;
			Host.m_nScalars = 1;
		}
		Host.m_bNeedBegin = true;
		for (unsigned i = 0; i < nSteps && nBad == 0; i++)
		{
			uint16_t nPC = Host.m_CPU.getRegPC ();
			for (unsigned k = 0; k < 4; k++)
			{
				Op[k] = Host.Mem[(uint16_t) (nPC + k)];
			}
			Host.Step ();
			nInstr++;
			{
				// cobertura: 0 sin prefijo, 1 CB, 2 ED, 3 DD/FD, 4 DD/FD CB
				uint16_t a = nPC;
				unsigned k = 0;
				while (Host.Mem[a] == 0xDD || Host.Mem[a] == 0xFD)
				{
					k = 3;
					a++;
				}
				uint8_t o = Host.Mem[a];
				if (o == 0xCB)
				{
					k = k ? 4 : 1;
					o = Host.Mem[(uint16_t) (a + (k == 4 ? 2 : 1))];
				}
				else if (o == 0xED)
				{
					k = 2;
					o = Host.Mem[(uint16_t) (a + 1)];
				}
				s_Cover[k][o] = true;
			}
			if (getenv ("DBGMEM") && nRun >= (unsigned) atoi (getenv ("DBGMEM")))
			{
				for (unsigned a = 0; a < 65536 && nBad == 0; a++)
				{
					if (pE->Peek ((uint16_t) a) != P::Rep (Host.Mem[a]))
					{
						printf ("      %s: memoria %04X distinta tras %02X %02X %02X %02X en %04X, SP %04X\n", pName, a,
							Op[0], Op[1], Op[2], Op[3], nPC, Host.m_CPU.getRegSP ());
						nBad++;
					}
				}
			}
			for (unsigned p = 0; p < P::Lanes && nBad == 0; p++)
			{
				if (!SameAsMaster (*pE, p, Why))
				{
					printf ("      %s: tras %02X %02X %02X %02X en %04X (vuelta %u, paso %u), carril %u: %s\n",
						pName, Op[0], Op[1], Op[2], Op[3], nPC, nRun, i, p, Why);
					nBad++;
				}
			}
		}
		// la memoria entera, al final de cada vuelta
		for (unsigned a = 0; a < 65536 && nBad == 0; a++)
		{
			if (pE->Peek ((uint16_t) a) != P::Rep (Host.Mem[a]))
			{
				printf ("      %s: memoria %04X distinta (vuelta %u)\n", pName, a, nRun);
				nBad++;
			}
		}
	}
	Host.m_pSwar = 0;
	Host.m_nScalars = 0;
	char Line[120];
	snprintf (Line, sizeof Line, "%s: igual que el Z80 en %lu instrucciones aleatorias", pName, nInstr);
	chk (Line, nBad == 0);
	delete pE;
}

// 2. 64 bits contra 8 escalares, con planos y registros distintos
static void TestLanes (unsigned nRuns, unsigned nSteps)
{
	static uint64_t Planes[4][16384];
	static uint8_t Scalar[8][4][16384];
	CSwar *pS = new CSwar;
	CScalar *pE[8];
	for (unsigned s = 0; s < 4; s++)
	{
		pS->SetSlot (s, Planes[s], false);
	}
	for (unsigned p = 0; p < 8; p++)
	{
		pE[p] = new CScalar;
		for (unsigned s = 0; s < 4; s++)
		{
			pE[p]->SetSlot (s, Scalar[p][s], false);
		}
	}
	unsigned nBad = 0;
	unsigned long nInstr = 0;
	for (unsigned nRun = 0; nRun < nRuns && nBad == 0; nRun++)
	{
		RandomCode (Host.Mem);
		RandomRegs ();
		// cada plano, la memoria del maestro con bytes cambiados aquí y allá
		for (unsigned a = 0; a < 65536; a++)
		{
			uint64_t w = TSpec256Swar::Rep (Host.Mem[a]);
			if (Rand () % 4 == 0)
			{
				w ^= ((uint64_t) Rand () << 32) | Rand ();
			}
			pS->Poke ((uint16_t) a, w);
			for (unsigned p = 0; p < 8; p++)
			{
				pE[p]->Poke ((uint16_t) a, TSpec256Swar::Get (w, p));
			}
		}
		FromMaster (pS);
		// registros distintos en cada carril
		uint64_t *Regs[] = {&pS->A, &pS->B, &pS->C, &pS->D, &pS->E, &pS->H, &pS->Lr, &pS->IXH,
				    &pS->IXL, &pS->IYH, &pS->IYL, &pS->A2, &pS->B2, &pS->C2, &pS->D2,
				    &pS->E2, &pS->H2, &pS->L2};
		for (uint64_t *r : Regs)
		{
			*r = ((uint64_t) Rand () << 32) | Rand ();
		}
		pS->Cy = (((uint64_t) Rand () << 32) | Rand ()) & TSpec256Swar::Rep (1);
		pS->Cy2 = (((uint64_t) Rand () << 32) | Rand ()) & TSpec256Swar::Rep (1);
		for (unsigned p = 0; p < 8; p++)
		{
			CScalar &e = *pE[p];
			e.A = TSpec256Swar::Get (pS->A, p);     e.B = TSpec256Swar::Get (pS->B, p);
			e.C = TSpec256Swar::Get (pS->C, p);     e.D = TSpec256Swar::Get (pS->D, p);
			e.E = TSpec256Swar::Get (pS->E, p);     e.H = TSpec256Swar::Get (pS->H, p);
			e.Lr = TSpec256Swar::Get (pS->Lr, p);   e.IXH = TSpec256Swar::Get (pS->IXH, p);
			e.IXL = TSpec256Swar::Get (pS->IXL, p); e.IYH = TSpec256Swar::Get (pS->IYH, p);
			e.IYL = TSpec256Swar::Get (pS->IYL, p); e.A2 = TSpec256Swar::Get (pS->A2, p);
			e.B2 = TSpec256Swar::Get (pS->B2, p);   e.C2 = TSpec256Swar::Get (pS->C2, p);
			e.D2 = TSpec256Swar::Get (pS->D2, p);   e.E2 = TSpec256Swar::Get (pS->E2, p);
			e.H2 = TSpec256Swar::Get (pS->H2, p);   e.L2 = TSpec256Swar::Get (pS->L2, p);
			e.Cy = TSpec256Swar::Get (pS->Cy, p);   e.Cy2 = TSpec256Swar::Get (pS->Cy2, p);
		}
		// ventanas de lectura al azar, las mismas en los 9 motores
		TSpec256Rule Rules[3];
		unsigned nRules = Rand () % 4;
		for (unsigned r = 0; r < nRules; r++)
		{
			uint8_t a = (uint8_t) Rand (), b = (uint8_t) Rand ();
			Rules[r].nLo = a < b ? a : b;
			Rules[r].nHi = a < b ? b : a;
			Rules[r].nOp = (uint8_t) Rand ();
			Rules[r].nMask = Rand () & 1 ? 0 : (uint8_t) Rand ();
			Rules[r].bNegate = Rand () & 1;
			Rules[r].nXor = Rand () & 1 ? 0 : (uint8_t) Rand ();
		}
		bool bKeepF = Rand () & 1;
		pS->SetRules (Rules, nRules);
		pS->SetKeepF (bKeepF);
		for (unsigned p = 0; p < 8; p++)
		{
			pE[p]->SetRules (Rules, nRules);
			pE[p]->SetKeepF (bKeepF);
		}
		Host.m_pSwar = pS;
		Host.m_nScalars = 8;
		for (unsigned p = 0; p < 8; p++)
		{
			Host.m_pScalar[p] = pE[p];
		}
		Host.m_bNeedBegin = true;
		for (unsigned i = 0; i < nSteps && nBad == 0; i++)
		{
			uint16_t nPC = Host.m_CPU.getRegPC ();
			Host.Step ();
			nInstr++;
			for (unsigned p = 0; p < 8 && nBad == 0; p++)
			{
				const CScalar &e = *pE[p];
				const uint8_t Mine[] = {e.A, e.B, e.C, e.D, e.E, e.H, e.Lr, e.IXH, e.IXL, e.IYH,
							e.IYL, e.A2, e.B2, e.C2, e.D2, e.E2, e.H2, e.L2, e.Cy, e.Cy2};
				const uint64_t Wide[] = {pS->A, pS->B, pS->C, pS->D, pS->E, pS->H, pS->Lr, pS->IXH,
							 pS->IXL, pS->IYH, pS->IYL, pS->A2, pS->B2, pS->C2, pS->D2,
							 pS->E2, pS->H2, pS->L2, pS->Cy, pS->Cy2};
				for (unsigned r = 0; r < sizeof Mine; r++)
				{
					if (TSpec256Swar::Get (Wide[r], p) != Mine[r])
					{
						printf ("      carriles: tras %02X %02X %02X en %04X, carril %u, registro %u: %02X (escalar %02X)\n",
							Host.Mem[nPC], Host.Mem[(uint16_t) (nPC + 1)], Host.Mem[(uint16_t) (nPC + 2)],
							nPC, p, r, TSpec256Swar::Get (Wide[r], p), Mine[r]);
						nBad++;
						break;
					}
				}
			}
		}
		for (unsigned a = 0; a < 65536 && nBad == 0; a++)
		{
			for (unsigned p = 0; p < 8; p++)
			{
				if (TSpec256Swar::Get (pS->Peek ((uint16_t) a), p) != pE[p]->Peek ((uint16_t) a))
				{
					printf ("      carriles: memoria %04X, plano %u distinto\n", a, p);
					nBad++;
					break;
				}
			}
		}
	}
	Host.m_pSwar = 0;
	Host.m_nScalars = 0;
	char Line[120];
	snprintf (Line, sizeof Line, "64 bits igual que 8 escalares (planos distintos, ventanas de lectura) en %lu instrucciones", nInstr);
	chk (Line, nBad == 0);
	for (unsigned p = 0; p < 8; p++)
	{
		delete pE[p];
	}
	delete pS;
}

// 3. el contrato, con un programa a mano
static uint64_t Planes3[4][16384];

static void Run (CSwar *pE, const uint8_t *pCode, unsigned nLen, unsigned nInstr)
{
	memcpy (&Host.Mem[0x8000], pCode, nLen);
	Host.m_CPU.setRegPC (0x8000);
	Host.m_CPU.setIFF1 (false);
	Host.m_CPU.setIFF2 (false);
	Host.m_pSwar = pE;
	Host.m_nScalars = 0;
	Host.m_bNeedBegin = true;
	Host.m_nINT = 1;		// (sin INT ni NMI)
	for (unsigned i = 0; i < nInstr; i++)
	{
		Host.m_bINT = false;
		do
		{
			if (Host.m_bNeedBegin)
			{
				pE->Begin (Host.State (), CHost::Read, &Host);
				Host.m_bNeedBegin = false;
			}
			Host.m_CPU.execute ();
		}
		while (!Host.m_bNeedBegin);
	}
	Host.m_pSwar = 0;
}

static void TestContract (void)
{
	CSwar *pE = new CSwar;
	for (unsigned s = 0; s < 4; s++)
	{
		pE->SetSlot (s, Planes3[s], s == 0);
	}
	memset (Host.Mem, 0, sizeof Host.Mem);
	for (unsigned a = 0; a < 65536; a++)
	{
		pE->PokeMaster ((uint16_t) a, 0);
	}
	Host.m_CPU.setRegSP (0xF000);
	Host.m_CPU.setRegAF (0x0000);
	Host.m_CPU.setRegHL (0x9000);
	FromMaster (pE);

	// LD A,(HL) con el HL de los carriles distinto: la dirección es la del
	// maestro, el dato el de cada plano
	pE->H = 0x1122334455667788ULL;
	pE->Poke (0x9000, 0x0102030405060708ULL);
	static const uint8_t P1[] = {0x7E};		// LD A,(HL)
	Run (pE, P1, sizeof P1, 1);
	chk ("LD A,(HL): dirección del maestro, dato de cada plano", pE->A == 0x0102030405060708ULL);

	// ADD A,n: cada carril con su acarreo
	pE->A = 0xFF01FF01FF01FF01ULL;
	static const uint8_t P2[] = {0xC6, 0x01};	// ADD A,1
	Run (pE, P2, sizeof P2, 1);
	chk ("ADD A,1: el acarreo de cada carril", pE->A == 0x0002000200020002ULL
						  && pE->Cy == 0x0100010001000100ULL);

	// PUSH AF: A de cada carril y F del maestro con el acarreo de cada uno
	static const uint8_t P3[] = {0xF5};		// PUSH AF
	uint8_t nF = (uint8_t) Host.m_CPU.getRegAF ();
	Run (pE, P3, sizeof P3, 1);
	chk ("PUSH AF: F del maestro con el acarreo de cada carril",
	     pE->Peek (0xEFFF) == pE->A && pE->Peek (0xEFFE) == (TSpec256Swar::Rep (nF & 0xFE) | pE->Cy));

	// la ROM no se escribe
	static const uint8_t P4[] = {0x21, 0x00, 0x10, 0x36, 0x55};	// LD HL,1000h / LD (HL),55h
	Run (pE, P4, sizeof P4, 2);
	chk ("la ROM de los planos no se escribe", pE->Peek (0x1000) == 0);

	// CALL: la vuelta, sin colorear, en los planos
	static const uint8_t P5[] = {0xCD, 0x00, 0xA0};	// CALL A000h
	Host.Mem[0xA000] = 0x00;
	uint16_t nSP = Host.m_CPU.getRegSP ();
	Run (pE, P5, sizeof P5, 1);
	chk ("CALL: la vuelta en los planos", pE->Peek ((uint16_t) (nSP - 1)) == TSpec256Swar::Rep (0x80)
					       && pE->Peek ((uint16_t) (nSP - 2)) == TSpec256Swar::Rep (0x03));

	// aritmética mono: tras ADD, A es la del maestro
	pE->SetMonoArith (true);
	pE->A = 0x0102030405060708ULL;
	Host.m_CPU.setRegA (0x10);
	static const uint8_t P6[] = {0xC6, 0x05};	// ADD A,5
	Run (pE, P6, sizeof P6, 1);
	bool bAdd = pE->A == TSpec256Swar::Rep (0x15);
	pE->A = 0x0102030405060708ULL;
	static const uint8_t P7[] = {0xB0};		// OR B: conserva el color
	Run (pE, P7, sizeof P7, 1);
	chk ("aritmética mono: ADD como el maestro, OR B conserva el color",
	     bAdd && pE->A == (0x0102030405060708ULL | pE->B));
	pE->SetMonoArith (false);

	// ventanas de lectura: LD A,(HL) en la página F0, cada carril con su L
	// (la tabla que da el bit invertido: 0xF0xx = ~xx), con el XOR 0x0F
	for (unsigned i = 0; i < 256; i++)
	{
		pE->Poke ((uint16_t) (0xF000 + i), TSpec256Swar::Rep ((uint8_t) ~i));
		Host.Mem[0xF000 + i] = (uint8_t) ~i;
	}
	static const TSpec256Rule Rules[] = {{0xF0, 0xF0, 0x7E, 0xFF, false, 0x0F}};
	pE->SetRules (Rules, 1);
	Host.m_CPU.setRegHL (0xF010);
	pE->H = TSpec256Swar::Rep (0xF0);
	pE->Lr = 0x0706050403020100ULL;
	static const uint8_t P8[] = {0x7E};		// LD A,(HL)
	Run (pE, P8, sizeof P8, 1);
	chk ("ventana: LD A,(HL), cada carril con su L y el XOR", pE->A == (~0x0706050403020100ULL ^ TSpec256Swar::Rep (0x0F)));
	static const uint8_t P9[] = {0x86};		// ADD A,(HL): otro código
	pE->A = 0;
	Run (pE, P9, sizeof P9, 1);
	chk ("ventana: con otro código, la dirección del maestro", pE->A == TSpec256Swar::Rep ((uint8_t) ~0x10));
	static const TSpec256Rule Rules2[] = {{0xF0, 0xFF, 0x7E, 0xFF, true, 0}};	// todos menos LD A,(HL)
	pE->SetRules (Rules2, 1);
	pE->A = 0;
	Run (pE, P9, sizeof P9, 1);
	chk ("ventana negada: ADD A,(HL) entra", pE->A == ~0x0706050403020100ULL);
	pE->SetRules (0, 0);

	// (IX+d): la dirección de cada carril, su IX + d
	static const TSpec256Rule Rules3[] = {{0xF0, 0xF0, 0, 0, false, 0}};	// cualquier código
	pE->SetRules (Rules3, 1);
	Host.m_CPU.setRegIX (0xF000);
	pE->IXH = TSpec256Swar::Rep (0xF0);
	pE->IXL = 0x0807060504030201ULL;
	static const uint8_t P10[] = {0xDD, 0x46, 0x10};	// LD B,(IX+10h)
	Run (pE, P10, sizeof P10, 1);
	chk ("ventana: LD B,(IX+d) con el IX de cada carril", pE->B == ~0x1817161514131211ULL);
	// DD CB d xx: el código M1 es CB
	static const TSpec256Rule Rules4[] = {{0xF0, 0xF0, 0xCB, 0xFF, false, 0xFF}};
	pE->SetRules (Rules4, 1);
	static const uint8_t P11[] = {0xDD, 0xCB, 0x10, 0x06};	// RLC (IX+10h): lee y escribe en 0xF010
	Run (pE, P11, sizeof P11, 1);
	uint64_t nRead = 0x1817161514131211ULL;		// (~~: la tabla y el XOR FF)
	uint64_t nRlc = 0;
	for (unsigned k = 0; k < 8; k++)
	{
		uint8_t b = (uint8_t) (nRead >> (8 * k));
		nRlc |= (uint64_t) (uint8_t) ((b << 1) | (b >> 7)) << (8 * k);
	}
	chk ("ventana: DD CB d xx usa el código CB", pE->Peek (0xF010) == nRlc);
	pE->SetRules (0, 0);

	// RUL1 bit 4: PUSH AF tras POP AF, el F de cada carril
	pE->SetKeepF (true);
	pE->Poke (0xE000, 0x0102030405060708ULL);	// F
	pE->Poke (0xE001, 0x1112131415161718ULL);	// A
	Host.m_CPU.setRegSP (0xE000);
	static const uint8_t P12[] = {0xF1, 0xF5};	// POP AF / PUSH AF
	Run (pE, P12, sizeof P12, 2);
	chk ("PUSH AF tras POP AF: el F de cada carril", pE->Peek (0xE000) == 0x0102030405060708ULL);
	pE->SetKeepF (false);
	Run (pE, P12, sizeof P12, 2);
	chk ("sin el bit: el F del maestro", pE->Peek (0xE000) != 0x0102030405060708ULL);

	delete pE;
}

int main (int argc, char **argv)
{
	unsigned nRuns = argc > 1 ? (unsigned) atoi (argv[1]) : 200;
	TestEquality<TSpec256Scalar> ("escalar", nRuns, 2000);
	TestEquality<TSpec256Swar> ("64 bits", nRuns, 2000);
	unsigned nMiss[5] = {0, 0, 0, 0, 0};
	for (unsigned k = 0; k < 5; k++)
	{
		for (unsigned o = 0; o < 256; o++)
		{
			nMiss[k] += !s_Cover[k][o];
		}
	}
	for (unsigned k = 0; k < 5 && getenv ("COBERTURA"); k++)
	{
		for (unsigned o = 0; o < 256; o++)
		{
			if (!s_Cover[k][o])
			{
				printf ("      %u:%02X\n", k, o);
			}
		}
	}
	printf ("      (sin probar: %u, CB %u, ED %u, DD/FD %u, DD/FD CB %u)\n",
		nMiss[0], nMiss[1], nMiss[2], nMiss[3], nMiss[4]);
	TestLanes (nRuns / 2, 2000);
	TestContract ();
	printf (fails ? "%d fallos\n" : "todo OK\n", fails);
	return fails ? 1 : 0;
}
