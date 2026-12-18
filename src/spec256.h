//
// spec256.h - Spec256: los 8 carriles de color (el «Z80_GFX» de Spec256)
//
// Spec256 (Iñigo Ayo y David Goti, DOS, 1999) juega los juegos de 48K a 256
// colores: el juego corre tal cual en el Z80 (el maestro, nuestro z80cpp) y
// un procesador imaginario repite cada instrucción sobre una memoria propia
// de 64 bits por dirección: 8 planos de color, un byte por plano. El color
// de cada píxel son los 8 bits de los planos (guia-spec256.md).
//
// Aquí está la parte de datos de ese procesador: 8 carriles, cada uno con
// sus A, B, C, D, E, H, L, los alternativos, IX, IY y su propio acarreo, y su
// plano de memoria. No tiene control propio: el maestro decide adónde va el
// programa, las direcciones, los puertos y el resto de banderas. El contrato
// es el de karabas-go-core-spec256 (docs/SIMD.md: un T80 y 8 carriles de
// datos), contrastado con GZX y SPEC256_MISTER; el código es nuestro.
//
// Cómo se usa (CSpectrum): Begin con el estado del maestro antes de cada
// instrucción, End después (el gancho execDone de z80cpp), Interrupt cuando
// el maestro acepta una INT o una NMI (antes de guardar el PC).
//
// El motor es una plantilla sobre cómo se guardan los carriles: TSpec256Swar
// lleva los 8 en un entero de 64 bits (un byte por plano: cada operación se
// hace a la vez en los 8, sin pasar el acarreo de uno a otro) y es el que usa
// el emulador; TSpec256Scalar es un solo carril de 8 bits, para las pruebas
// (test/host/spec256_test.cpp): el de 64 bits tiene que hacer lo mismo que 8
// escalares, y el escalar, lo mismo que el Z80 si su plano es la memoria.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _zx_spec256_h
#define _zx_spec256_h

#include <stdint.h>

// El estado del maestro que hace falta: antes de la instrucción (direcciones,
// banderas) y después (lo que se lee de los puertos, LD A,I...)
struct TSpec256Master
{
	uint16_t AF, BC, DE, HL, IX, IY, SP, PC;
	uint8_t I, R;
};

// Lo que ve el maestro en la memoria (los códigos de las instrucciones, los
// operandos inmediatos, lo que deja un IN en la memoria), sin efectos
typedef uint8_t TSpec256Read (uint16_t nAddress, void *pParam);

// Una «ventana de lectura» (RUL1 del .256 de Alberto Conde): si la CPU lee un
// dato de las páginas nLo-nHi (el byte alto de la dirección del maestro) con
// una instrucción cuyo último código M1 cumple ((código ^ nOp) & nMask) == 0
// (o no la cumple, con bNegate), cada carril lee con su propia dirección
// (sus H y L, IX + d...: las tablas que solo reordenan bits, con el color en
// el índice) y su dato pasa por el XOR. El código M1: xx en CB xx y ED xx;
// CB en DD CB d xx
struct TSpec256Rule
{
	uint8_t nLo, nHi;
	uint8_t nOp, nMask;
	bool bNegate;
	uint8_t nXor;
};
#define SPEC256_MAX_RULES	8

// Los 8 carriles en un entero de 64 bits: el byte p es el plano p
struct TSpec256Swar
{
	typedef uint64_t L;
	static const unsigned Lanes = 8;
	static L Rep (uint8_t v)		{ return v * 0x0101010101010101ULL; }
	static uint8_t Get (L x, unsigned p)	{ return (uint8_t) (x >> (8 * p)); }
	static void Set (L &x, unsigned p, uint8_t v)
	{
		x = (x & ~(0xFFULL << (8 * p))) | ((L) v << (8 * p));
	}

	// a + b + c en cada byte (c: 0 o 1 en cada byte); *pCarry, el acarreo de
	// cada uno. Los bytes pares e impares, por separado en carriles de 16
	// bits: el noveno bit no pisa el byte de al lado
	static L Add (L a, L b, L c, L *pCarry)
	{
		const L M = 0x00FF00FF00FF00FFULL, K = 0x0001000100010001ULL;
		L e = (a & M) + (b & M) + (c & M);
		L o = ((a >> 8) & M) + ((b >> 8) & M) + ((c >> 8) & M);
		*pCarry = ((e >> 8) & K) | (((o >> 8) & K) << 8);
		return (e & M) | ((o & M) << 8);
	}

	// a - b - c en cada byte; *pBorrow, el préstamo de cada uno
	static L Sub (L a, L b, L c, L *pBorrow)
	{
		const L M = 0x00FF00FF00FF00FFULL, K = 0x0001000100010001ULL, H = 0x0100010001000100ULL;
		L e = ((a & M) | H) - (b & M) - (c & M);
		L o = (((a >> 8) & M) | H) - ((b >> 8) & M) - ((c >> 8) & M);
		*pBorrow = (((e >> 8) & K) | (((o >> 8) & K) << 8)) ^ Rep (1);
		return (e & M) | ((o & M) << 8);
	}
};

// Un solo carril (las pruebas)
struct TSpec256Scalar
{
	typedef uint8_t L;
	static const unsigned Lanes = 1;
	static L Rep (uint8_t v)		{ return v; }
	static uint8_t Get (L x, unsigned)	{ return x; }
	static void Set (L &x, unsigned, uint8_t v)	{ x = v; }
	static L Add (L a, L b, L c, L *pCarry)
	{
		unsigned r = a + b + c;
		*pCarry = (L) (r >> 8);
		return (L) r;
	}
	static L Sub (L a, L b, L c, L *pBorrow)
	{
		unsigned r = 0x100 + a - b - c;
		*pBorrow = (L) ((r >> 8) ^ 1);
		return (L) r;
	}
};

template <class P>
class CSpec256Engine
{
public:
	typedef typename P::L L;

	CSpec256Engine (void)
	:	A (0), B (0), C (0), D (0), E (0), H (0), Lr (0), IXH (0), IXL (0), IYH (0), IYL (0),
		A2 (0), B2 (0), C2 (0), D2 (0), E2 (0), H2 (0), L2 (0), Cy (0), Cy2 (0),
		m_bMonoArith (false), m_bInterrupt (false), m_nIntSP (0), m_nOpLen (0),
		m_nRules (0), m_nM1 (0), m_bKeepF (false), m_KeepF (0), m_bKeepFValid (false), m_nKeepFMaster (0)
	{
		for (unsigned i = 0; i < 4; i++)
		{
			m_pSlot[i] = 0;
			m_bReadOnly[i] = true;
		}
	}

	// La memoria de los planos de cada trozo de 16K (0x0000, 0x4000...): 16384
	// palabras (las pone quien llama). Uno de solo lectura (la ROM) no se
	// escribe, como en el maestro
	void SetSlot (unsigned nSlot, L *pPlanes, bool bReadOnly)
	{
		m_pSlot[nSlot & 3] = pPlanes;
		m_bReadOnly[nSlot & 3] = bReadOnly;
	}

	L Peek (uint16_t nAddress) const
	{
		const L *p = m_pSlot[nAddress >> 14];
		return p != 0 ? p[nAddress & 0x3FFF] : 0;
	}

	void Poke (uint16_t nAddress, L v)
	{
		L *p = m_pSlot[nAddress >> 14];
		if (p != 0 && !m_bReadOnly[nAddress >> 14])
		{
			p[nAddress & 0x3FFF] = v;
		}
	}

	// Al cargar (también en la ROM): v en los planos
	void Load (uint16_t nAddress, L v)
	{
		L *p = m_pSlot[nAddress >> 14];
		if (p != 0)
		{
			p[nAddress & 0x3FFF] = v;
		}
	}

	// El byte b sin colorear: el mismo en los 8 planos (al cargar, o lo que
	// escribe alguien que no es la CPU)
	void PokeMaster (uint16_t nAddress, uint8_t b)	{ Load (nAddress, P::Rep (b)); }

	// Los registros de los carriles, los del maestro (al cargar un juego)
	void SetFromMaster (const TSpec256Master &M, uint16_t nAFx, uint16_t nBCx,
			    uint16_t nDEx, uint16_t nHLx)
	{
		A = P::Rep (M.AF >> 8);   Cy = P::Rep (M.AF & 1);
		B = P::Rep (M.BC >> 8);   C = P::Rep ((uint8_t) M.BC);
		D = P::Rep (M.DE >> 8);   E = P::Rep ((uint8_t) M.DE);
		H = P::Rep (M.HL >> 8);   Lr = P::Rep ((uint8_t) M.HL);
		IXH = P::Rep (M.IX >> 8); IXL = P::Rep ((uint8_t) M.IX);
		IYH = P::Rep (M.IY >> 8); IYL = P::Rep ((uint8_t) M.IY);
		A2 = P::Rep (nAFx >> 8);  Cy2 = P::Rep (nAFx & 1);
		B2 = P::Rep (nBCx >> 8);  C2 = P::Rep ((uint8_t) nBCx);
		D2 = P::Rep (nDEx >> 8);  E2 = P::Rep ((uint8_t) nDEx);
		H2 = P::Rep (nHLx >> 8);  L2 = P::Rep ((uint8_t) nHLx);
		m_bInterrupt = false;
	}

	// «Aritmética mono» (los 12 juegos de Spec256 para DOS): tras la
	// aritmética en A, el A de los carriles es el del maestro
	void SetMonoArith (bool bOn)	{ m_bMonoArith = bOn; }

	// Las ventanas de lectura del juego (como mucho SPEC256_MAX_RULES)
	void SetRules (const TSpec256Rule *pRules, unsigned nRules)
	{
		m_nRules = nRules < SPEC256_MAX_RULES ? nRules : SPEC256_MAX_RULES;
		for (unsigned i = 0; i < m_nRules; i++)
		{
			m_Rule[i] = pRules[i];
		}
	}

	// RUL1, bit 4: tras POP AF, cada carril guarda su F; mientras el F del
	// maestro no cambie, PUSH AF escribe el de cada carril
	void SetKeepF (bool bOn)	{ m_bKeepF = bOn; m_bKeepFValid = false; }

	// Antes de cada instrucción del maestro (con su estado de entonces)
	void Begin (const TSpec256Master &Pre, TSpec256Read *pRead, void *pParam)
	{
		if (m_bInterrupt)
		{
			// la vuelta que guardó la interrupción (la escribe el maestro):
			// sin colorear en los planos
			m_bInterrupt = false;
			uint16_t a = (uint16_t) (m_nIntSP - 1), b = (uint16_t) (m_nIntSP - 2);
			Poke (a, P::Rep (pRead (a, pParam)));
			Poke (b, P::Rep (pRead (b, pParam)));
		}
		m_Pre = Pre;
		// los bytes de la instrucción, ahora: la instrucción puede cambiarse
		// a sí misma (RRC (HL) con HL en su código) y en End ya no estarían.
		// Los prefijos que se encadenan, y después 4 bytes
		uint16_t a = Pre.PC;
		unsigned n = 0;
		uint8_t b = pRead (a, pParam);
		while (n < OpMax - 5 && (b == 0xDD || b == 0xFD || b == 0xED))
		{
			m_Op[n++] = b;
			a++;
			uint8_t c = pRead (a, pParam);
			if (b == 0xED && c != 0xDD && c != 0xFD && c != 0xED)
			{
				b = c;
				break;
			}
			b = c;
		}
		m_Op[n++] = b;
		for (unsigned i = 0; i < 3; i++)
		{
			m_Op[n++] = pRead ((uint16_t) (a + 1 + i), pParam);
		}
		m_nOpLen = n;
	}

	// El maestro acepta una INT o una NMI (aún sin guardar el PC)
	void Interrupt (uint16_t nSP)
	{
		m_bInterrupt = true;
		m_nIntSP = nSP;
	}

	// Después de cada instrucción: su parte de datos en los carriles
	void End (const TSpec256Master &Post, TSpec256Read *pRead, void *pParam);

	// los registros de los carriles (para las pruebas y el depurador)
	L A, B, C, D, E, H, Lr, IXH, IXL, IYH, IYL;
	L A2, B2, C2, D2, E2, H2, L2;
	L Cy, Cy2;		// el acarreo de cada carril (0 o 1 en cada byte)

private:
	static L One (void)	{ return P::Rep (1); }
	static L Mask (uint8_t m)	{ return P::Rep (m); }
	static L Shl1 (L x)	{ return (L) ((L) (x << 1) & Mask (0xFE)); }
	static L Shr1 (L x)	{ return (L) ((x >> 1) & Mask (0x7F)); }
	static L Bit7 (L x)	{ return (L) ((x >> 7) & One ()); }

	uint8_t Fetch (void)
	{
		unsigned i = (uint16_t) (m_nPC - m_Pre.PC);
		uint8_t b = i < m_nOpLen ? m_Op[i] : m_pRead (m_nPC, m_pParam);
		m_nPC++;
		return b;
	}

	// el registro r de los de 8 bits (6: no es un registro); con IX o IY,
	// H y L son IXH/IXL o IYH/IYL
	L &Reg (unsigned r, unsigned nIndex)
	{
		switch (r)
		{
		case 0:	return B;
		case 1:	return C;
		case 2:	return D;
		case 3:	return E;
		case 4:	return nIndex == 1 ? IXH : nIndex == 2 ? IYH : H;
		case 5:	return nIndex == 1 ? IXL : nIndex == 2 ? IYL : Lr;
		default: return A;
		}
	}

	uint16_t IndexAddress (unsigned nIndex, int8_t d) const
	{
		return (uint16_t) ((nIndex == 1 ? m_Pre.IX : m_Pre.IY) + d);
	}

	// la dirección de (HL), o la de (IX+d)/(IY+d) leyendo d
	uint16_t MemAddress (unsigned nIndex)
	{
		return nIndex == 0 ? m_Pre.HL : IndexAddress (nIndex, (int8_t) Fetch ());
	}

	// Lee un dato de nAddr (la dirección del maestro). Con una ventana de
	// lectura, cada carril con su dirección: la de su par pHi:pLo más d (sin
	// par, la misma para todos), y con el XOR de la ventana
	L Read (uint16_t nAddr, const L *pHi = 0, const L *pLo = 0, int d = 0)
	{
		if (m_nRules == 0)
		{
			return Peek (nAddr);
		}
		uint8_t nPage = nAddr >> 8;
		for (unsigned i = 0; i < m_nRules; i++)
		{
			const TSpec256Rule &R = m_Rule[i];
			if (   nPage >= R.nLo && nPage <= R.nHi
			    && (((m_nM1 ^ R.nOp) & R.nMask) == 0) != R.bNegate)
			{
				L v;
				if (pHi == 0)
				{
					v = Peek (nAddr);
				}
				else
				{
					v = 0;
					for (unsigned p = 0; p < P::Lanes; p++)
					{
						uint16_t a = (uint16_t) (((P::Get (*pHi, p) << 8) | P::Get (*pLo, p)) + d);
						P::Set (v, p, P::Get (Peek (a), p));
					}
				}
				return (L) (v ^ P::Rep (R.nXor));
			}
		}
		return Peek (nAddr);
	}

	// (HL), o (IX+d)/(IY+d) leyendo d: el dato, y la dirección del maestro
	L ReadMem (unsigned nIndex, uint16_t *pAddr)
	{
		if (nIndex == 0)
		{
			*pAddr = m_Pre.HL;
			return Read (m_Pre.HL, &H, &Lr);
		}
		int8_t d = (int8_t) Fetch ();
		*pAddr = IndexAddress (nIndex, d);
		return nIndex == 1 ? Read (*pAddr, &IXH, &IXL, d) : Read (*pAddr, &IYH, &IYL, d);
	}

	// el par de 16 bits rp (0 BC, 1 DE, 2 HL/IX/IY; 3 SP o AF: aparte)
	void Pair (unsigned rp, unsigned nIndex, L **ppHi, L **ppLo)
	{
		switch (rp)
		{
		case 0:	*ppHi = &B; *ppLo = &C; break;
		case 1:	*ppHi = &D; *ppLo = &E; break;
		default:
			*ppHi = nIndex == 1 ? &IXH : nIndex == 2 ? &IYH : &H;
			*ppLo = nIndex == 1 ? &IXL : nIndex == 2 ? &IYL : &Lr;
			break;
		}
	}

	void Inc16 (L *pHi, L *pLo)
	{
		L c, d;
		*pLo = P::Add (*pLo, 0, One (), &c);
		*pHi = P::Add (*pHi, 0, c, &d);
	}

	void Dec16 (L *pHi, L *pLo)
	{
		L b, d;
		*pLo = P::Sub (*pLo, 0, One (), &b);
		*pHi = P::Sub (*pHi, 0, b, &d);
	}

	bool Condition (unsigned y) const
	{
		uint8_t f = (uint8_t) m_Pre.AF;
		static const uint8_t Flag[4] = {0x40, 0x01, 0x04, 0x80};	// Z, C, P/V, S
		bool b = (f & Flag[y >> 1]) != 0;
		return (y & 1) ? b : !b;
	}

	void Push (uint16_t nSP, L Hi, L Lo)
	{
		Poke ((uint16_t) (nSP - 1), Hi);
		Poke ((uint16_t) (nSP - 2), Lo);
	}

	void PushReturn (uint16_t nReturn)
	{
		Push (m_Pre.SP, P::Rep (nReturn >> 8), P::Rep ((uint8_t) nReturn));
	}

	void Alu (unsigned nOp, L v, bool bImmediate);
	L Rotate (unsigned nOp, L x);
	void Daa (void);
	void Main (uint8_t nOp, unsigned nIndex);
	void PrefixCB (void);
	void IndexCB (unsigned nIndex);
	void PrefixED (uint8_t nOp);

	L *m_pSlot[4];
	bool m_bReadOnly[4];
	bool m_bMonoArith;
	bool m_bInterrupt;
	uint16_t m_nIntSP;

	TSpec256Master m_Pre;
	const TSpec256Master *m_pPost;
	TSpec256Read *m_pRead;
	void *m_pParam;
	uint16_t m_nPC;			// lo siguiente que se lee de la instrucción
	static const unsigned OpMax = 16;
	uint8_t m_Op[OpMax];		// sus bytes, como estaban en Begin
	unsigned m_nOpLen;
	bool m_bMono;			// esta instrucción iguala A al del maestro

	TSpec256Rule m_Rule[SPEC256_MAX_RULES];
	unsigned m_nRules;
	uint8_t m_nM1;			// el último código leído en un ciclo M1
	bool m_bKeepF;
	L m_KeepF;			// el F de cada carril del último POP AF
	bool m_bKeepFValid;
	uint8_t m_nKeepFMaster;		// el F del maestro tras ese POP AF
};

template <class P>
void CSpec256Engine<P>::End (const TSpec256Master &Post, TSpec256Read *pRead, void *pParam)
{
	m_pPost = &Post;
	m_pRead = pRead;
	m_pParam = pParam;
	m_nPC = m_Pre.PC;
	m_bMono = false;

	// los prefijos DD y FD (el último manda); ED y CB, aparte. Como en
	// z80cpp (desde la rama develop de 2026) y en el Z80 de verdad, un DD, ED
	// o FD tras ED es una instrucción ED que no hace nada (las dos, juntas), y
	// un ED tras DD/FD hace que el DD/FD no cuente
	unsigned nIndex = 0;
	bool bDone = false;
	uint8_t nOp = Fetch ();
	for (;;)
	{
		if (nOp == 0xDD || nOp == 0xFD)
		{
			nIndex = nOp == 0xDD ? 1 : 2;
			nOp = Fetch ();
			continue;
		}
		if (nOp == 0xED)
		{
			uint8_t nNext = Fetch ();
			m_nM1 = nNext;
			PrefixED (nNext);		// (ED DD, ED ED, ED FD: nada)
			bDone = true;
		}
		break;
	}
	if (!bDone)
	{
		m_nM1 = nOp;		// (CB en DD CB d xx; en CB xx, PrefixCB pone xx)
	}
	if (bDone)
	{
		// (ya hecha: la de ED)
	}
	else if (nOp == 0xCB)
	{
		if (nIndex != 0)
		{
			IndexCB (nIndex);
		}
		else
		{
			PrefixCB ();
		}
	}
	else
	{
		Main (nOp, nIndex);
	}

	if (m_bMono && m_bMonoArith)
	{
		A = P::Rep (Post.AF >> 8);
	}
}

// ADD, ADC, SUB, SBC, AND, XOR, OR, CP con v en cada carril
template <class P>
void CSpec256Engine<P>::Alu (unsigned nOp, L v, bool bImmediate)
{
	L c;
	switch (nOp)
	{
	case 0:	A = P::Add (A, v, 0, &Cy);	break;
	case 1:	A = P::Add (A, v, Cy, &Cy);	break;
	case 2:	A = P::Sub (A, v, 0, &Cy);	break;
	case 3:	A = P::Sub (A, v, Cy, &Cy);	break;
	case 4:	A &= v; Cy = 0;			break;
	case 5:	A ^= v; Cy = 0;			break;
	case 6:	A |= v; Cy = 0;			break;
	default: P::Sub (A, v, 0, &c); Cy = c;	return;		// CP: solo el acarreo
	}
	// la aritmética mono: ADD..SBC siempre; AND, XOR, OR solo con un
	// número (con un registro conservan el color)
	m_bMono = nOp < 4 || bImmediate;
}

// RLC, RRC, RL, RR, SLA, SRA, SLL, SRL
template <class P>
typename CSpec256Engine<P>::L CSpec256Engine<P>::Rotate (unsigned nOp, L x)
{
	L c;
	switch (nOp)
	{
	case 0:	c = Bit7 (x);       x = (L) (Shl1 (x) | c);			break;
	case 1:	c = (L) (x & One ()); x = (L) (Shr1 (x) | (L) (c << 7));	break;
	case 2:	c = Bit7 (x);       x = (L) (Shl1 (x) | Cy);			break;
	case 3:	c = (L) (x & One ()); x = (L) (Shr1 (x) | (L) (Cy << 7));	break;
	case 4:	c = Bit7 (x);       x = Shl1 (x);				break;
	case 5:	c = (L) (x & One ()); x = (L) (Shr1 (x) | (L) (x & Mask (0x80)));	break;
	case 6:	c = Bit7 (x);       x = (L) (Shl1 (x) | One ());		break;
	default: c = (L) (x & One ()); x = Shr1 (x);				break;
	}
	Cy = c;
	return x;
}

// DAA en cada carril: su A y su acarreo, con H y N del maestro
template <class P>
void CSpec256Engine<P>::Daa (void)
{
	uint8_t f = (uint8_t) m_Pre.AF;
	bool bH = (f & 0x10) != 0, bN = (f & 0x02) != 0;
	for (unsigned p = 0; p < P::Lanes; p++)
	{
		uint8_t a = P::Get (A, p);
		bool bC = (P::Get (Cy, p) & 1) != 0;
		uint8_t nFix = 0;
		if (bH || (a & 0x0F) > 9)
		{
			nFix |= 0x06;
		}
		if (bC || a > 0x99)
		{
			nFix |= 0x60;
			bC = true;
		}
		a = bN ? (uint8_t) (a - nFix) : (uint8_t) (a + nFix);
		P::Set (A, p, a);
		P::Set (Cy, p, bC ? 1 : 0);
	}
	m_bMono = true;
}

template <class P>
void CSpec256Engine<P>::Main (uint8_t nOp, unsigned nIndex)
{
	unsigned x = nOp >> 6, y = (nOp >> 3) & 7, z = nOp & 7, rp = y >> 1, q = y & 1;
	L *pHi, *pLo;
	L c;

	if (x == 1)
	{
		if (y == 6 && z == 6)
		{
			return;			// HALT
		}
		// LD r,r': con (IX+d), el otro registro es el H o el L de verdad
		if (z == 6)
		{
			uint16_t nAddr;
			Reg (y, 0) = ReadMem (nIndex, &nAddr);
		}
		else if (y == 6)
		{
			Poke (MemAddress (nIndex), Reg (z, 0));
		}
		else
		{
			Reg (y, nIndex) = Reg (z, nIndex);
		}
		return;
	}

	if (x == 2)
	{
		uint16_t nAddr;
		Alu (y, z == 6 ? ReadMem (nIndex, &nAddr) : Reg (z, nIndex), false);
		return;
	}

	if (x == 0)
	{
		switch (z)
		{
		case 0:
			if (y == 1)		// EX AF,AF'
			{
				L t = A; A = A2; A2 = t;
				t = Cy; Cy = Cy2; Cy2 = t;
			}
			else if (y == 2)	// DJNZ: B baja en cada carril
			{
				B = P::Sub (B, 0, One (), &c);
			}
			return;			// NOP, JR

		case 1:
			if (q == 0)		// LD rp,nn
			{
				uint8_t lo = Fetch (), hi = Fetch ();
				if (rp != 3)
				{
					Pair (rp, nIndex, &pHi, &pLo);
					*pHi = P::Rep (hi);
					*pLo = P::Rep (lo);
				}
			}
			else			// ADD HL,rp (o IX, IY)
			{
				L bHi, bLo;
				if (rp == 3)
				{
					bHi = P::Rep (m_Pre.SP >> 8);
					bLo = P::Rep ((uint8_t) m_Pre.SP);
				}
				else
				{
					Pair (rp, nIndex, &pHi, &pLo);
					bHi = *pHi;
					bLo = *pLo;
				}
				Pair (2, nIndex, &pHi, &pLo);
				*pLo = P::Add (*pLo, bLo, 0, &c);
				*pHi = P::Add (*pHi, bHi, c, &Cy);
			}
			return;

		case 2:
		{
			uint16_t nAddr = 0;
			if (rp >= 2)
			{
				uint8_t lo = Fetch (), hi = Fetch ();
				nAddr = (uint16_t) (lo | (hi << 8));
			}
			else
			{
				nAddr = rp == 0 ? m_Pre.BC : m_Pre.DE;
			}
			if (rp == 2)		// LD (nn),HL / LD HL,(nn)
			{
				Pair (2, nIndex, &pHi, &pLo);
				if (q == 0)
				{
					Poke (nAddr, *pLo);
					Poke ((uint16_t) (nAddr + 1), *pHi);
				}
				else
				{
					*pLo = Read (nAddr);
					*pHi = Read ((uint16_t) (nAddr + 1));
				}
			}
			else if (q == 0)	// LD (BC),A, LD (DE),A, LD (nn),A
			{
				Poke (nAddr, A);
			}
			else
			{
				A = rp == 0 ? Read (nAddr, &B, &C) : rp == 1 ? Read (nAddr, &D, &E) : Read (nAddr);
			}
			return;
		}

		case 3:			// INC rp, DEC rp (SP: no es de los carriles)
			if (rp != 3)
			{
				Pair (rp, nIndex, &pHi, &pLo);
				if (q == 0)
				{
					Inc16 (pHi, pLo);
				}
				else
				{
					Dec16 (pHi, pLo);
				}
			}
			return;

		case 4:			// INC r
		case 5:			// DEC r (el acarreo no cambia)
			if (y == 6)
			{
				uint16_t nAddr;
				L v = ReadMem (nIndex, &nAddr);
				v = z == 4 ? P::Add (v, 0, One (), &c) : P::Sub (v, 0, One (), &c);
				Poke (nAddr, v);
			}
			else
			{
				L &r = Reg (y, nIndex);
				r = z == 4 ? P::Add (r, 0, One (), &c) : P::Sub (r, 0, One (), &c);
				if (y == 7)
				{
					m_bMono = true;
				}
			}
			return;

		case 6:			// LD r,n
			if (y == 6)
			{
				uint16_t nAddr = MemAddress (nIndex);
				Poke (nAddr, P::Rep (Fetch ()));
			}
			else
			{
				Reg (y, nIndex) = P::Rep (Fetch ());
				if (y == 7)
				{
					m_bMono = true;
				}
			}
			return;

		default:			// z == 7
			switch (y)
			{
			case 0:	A = Rotate (0, A);	break;		// RLCA
			case 1:	A = Rotate (1, A);	break;		// RRCA
			case 2:	A = Rotate (2, A);	break;		// RLA
			case 3:	A = Rotate (3, A);	break;		// RRA
			case 4:	Daa ();			break;
			case 5:	A = (L) ~A;		break;		// CPL
			case 6:	Cy = One ();		break;		// SCF
			default: Cy = (L) (Cy ^ One ());	break;	// CCF
			}
			return;
		}
	}

	// x == 3
	switch (z)
	{
	case 0:				// RET cc
	case 2:				// JP cc
		return;

	case 1:
		if (q == 0)		// POP
		{
			L lo = Read (m_Pre.SP), hi = Read ((uint16_t) (m_Pre.SP + 1));
			if (rp == 3)	// POP AF: A y el acarreo de cada plano
			{
				A = hi;
				Cy = (L) (lo & One ());
				if (m_bKeepF)
				{
					m_KeepF = lo;
					m_bKeepFValid = true;
					m_nKeepFMaster = (uint8_t) m_pPost->AF;
				}
			}
			else
			{
				Pair (rp, nIndex, &pHi, &pLo);
				*pHi = hi;
				*pLo = lo;
			}
		}
		else if (rp == 1)	// EXX
		{
			L t;
			t = B; B = B2; B2 = t;
			t = C; C = C2; C2 = t;
			t = D; D = D2; D2 = t;
			t = E; E = E2; E2 = t;
			t = H; H = H2; H2 = t;
			t = Lr; Lr = L2; L2 = t;
		}
		return;			// RET, JP (HL), LD SP,HL

	case 3:
		switch (y)
		{
		case 1:	PrefixCB ();	return;		// (no llega: lo trata End)
		case 3:			// IN A,(n): lo que leyó el maestro
			Fetch ();
			A = P::Rep (m_pPost->AF >> 8);
			m_bMono = true;
			return;
		case 4:			// EX (SP),HL (o IX, IY)
		{
			Pair (2, nIndex, &pHi, &pLo);
			L lo = Read (m_Pre.SP), hi = Read ((uint16_t) (m_Pre.SP + 1));
			Poke (m_Pre.SP, *pLo);
			Poke ((uint16_t) (m_Pre.SP + 1), *pHi);
			*pLo = lo;
			*pHi = hi;
			return;
		}
		case 5:			// EX DE,HL (sin IX ni IY)
		{
			L t = D; D = H; H = t;
			t = E; E = Lr; Lr = t;
			return;
		}
		default:		// JP nn, OUT (n),A, DI, EI
			return;
		}

	case 4:				// CALL cc,nn
	{
		Fetch ();
		Fetch ();
		if (Condition (y))
		{
			PushReturn (m_nPC);
		}
		return;
	}

	case 5:
		if (q == 0)		// PUSH
		{
			if (rp == 3)	// PUSH AF: F del maestro con el acarreo de cada plano
			{
				if (m_bKeepF && m_bKeepFValid && (uint8_t) m_Pre.AF == m_nKeepFMaster)
				{
					Push (m_Pre.SP, A, m_KeepF);	// (el F de cada plano, RUL1 bit 4)
				}
				else
				{
					Push (m_Pre.SP, A, (L) (P::Rep ((uint8_t) m_Pre.AF & 0xFE) | Cy));
				}
			}
			else
			{
				Pair (rp, nIndex, &pHi, &pLo);
				Push (m_Pre.SP, *pHi, *pLo);
			}
		}
		else if (rp == 0)	// CALL nn
		{
			Fetch ();
			Fetch ();
			PushReturn (m_nPC);
		}
		return;

	case 6:				// ALU A,n
		Alu (y, P::Rep (Fetch ()), true);
		return;

	default:			// RST
		PushReturn (m_nPC);
		return;
	}
}

template <class P>
void CSpec256Engine<P>::PrefixCB (void)
{
	uint8_t nOp = Fetch ();
	m_nM1 = nOp;
	unsigned x = nOp >> 6, y = (nOp >> 3) & 7, z = nOp & 7;
	if (x == 1)
	{
		return;			// BIT: solo banderas
	}
	L v = z == 6 ? Read (m_Pre.HL, &H, &Lr) : Reg (z, 0);
	if (x == 0)
	{
		v = Rotate (y, v);
	}
	else if (x == 2)
	{
		v &= (L) ~Mask ((uint8_t) (1 << y));	// RES
	}
	else
	{
		v |= Mask ((uint8_t) (1 << y));		// SET
	}
	if (z == 6)
	{
		Poke (m_Pre.HL, v);
	}
	else
	{
		Reg (z, 0) = v;
	}
}

// DD CB d op / FD CB d op: sobre (IX+d); sin documentar, el resultado
// también va al registro (salvo con BIT y con (HL))
template <class P>
void CSpec256Engine<P>::IndexCB (unsigned nIndex)
{
	int8_t d = (int8_t) Fetch ();
	uint16_t nAddr = IndexAddress (nIndex, d);
	uint8_t nOp = Fetch ();
	unsigned x = nOp >> 6, y = (nOp >> 3) & 7, z = nOp & 7;
	if (x == 1)
	{
		return;
	}
	L v = nIndex == 1 ? Read (nAddr, &IXH, &IXL, d) : Read (nAddr, &IYH, &IYL, d);
	if (x == 0)
	{
		v = Rotate (y, v);
	}
	else if (x == 2)
	{
		v &= (L) ~Mask ((uint8_t) (1 << y));
	}
	else
	{
		v |= Mask ((uint8_t) (1 << y));
	}
	Poke (nAddr, v);
	if (z != 6)
	{
		Reg (z, 0) = v;
	}
}

template <class P>
void CSpec256Engine<P>::PrefixED (uint8_t nOp)
{
	unsigned x = nOp >> 6, y = (nOp >> 3) & 7, z = nOp & 7, rp = y >> 1, q = y & 1;
	L *pHi, *pLo;
	L c;

	if (x == 1)
	{
		switch (z)
		{
		case 0:			// IN r,(C): lo que leyó el maestro
			if (y != 6)
			{
				uint8_t v;
				switch (y)
				{
				case 0:	v = m_pPost->BC >> 8;		break;
				case 1:	v = (uint8_t) m_pPost->BC;	break;
				case 2:	v = m_pPost->DE >> 8;		break;
				case 3:	v = (uint8_t) m_pPost->DE;	break;
				case 4:	v = m_pPost->HL >> 8;		break;
				case 5:	v = (uint8_t) m_pPost->HL;	break;
				default: v = m_pPost->AF >> 8; m_bMono = true; break;
				}
				Reg (y, 0) = P::Rep (v);
			}
			return;

		case 2:			// SBC HL,rp / ADC HL,rp
		{
			L bHi, bLo;
			if (rp == 3)
			{
				bHi = P::Rep (m_Pre.SP >> 8);
				bLo = P::Rep ((uint8_t) m_Pre.SP);
			}
			else
			{
				Pair (rp, 0, &pHi, &pLo);
				bHi = *pHi;
				bLo = *pLo;
			}
			if (q == 0)
			{
				Lr = P::Sub (Lr, bLo, Cy, &c);
				H = P::Sub (H, bHi, c, &Cy);
			}
			else
			{
				Lr = P::Add (Lr, bLo, Cy, &c);
				H = P::Add (H, bHi, c, &Cy);
			}
			return;
		}

		case 3:			// LD (nn),rp / LD rp,(nn)
		{
			uint8_t lo = Fetch (), hi = Fetch ();
			uint16_t nAddr = (uint16_t) (lo | (hi << 8));
			if (q == 0)
			{
				if (rp == 3)
				{
					Poke (nAddr, P::Rep ((uint8_t) m_Pre.SP));
					Poke ((uint16_t) (nAddr + 1), P::Rep (m_Pre.SP >> 8));
				}
				else
				{
					Pair (rp, 0, &pHi, &pLo);
					Poke (nAddr, *pLo);
					Poke ((uint16_t) (nAddr + 1), *pHi);
				}
			}
			else if (rp != 3)
			{
				Pair (rp, 0, &pHi, &pLo);
				*pLo = Read (nAddr);
				*pHi = Read ((uint16_t) (nAddr + 1));
			}
			return;
		}

		case 4:			// NEG
			A = P::Sub (0, A, 0, &Cy);
			m_bMono = true;
			return;

		case 7:
			switch (y)
			{
			case 2:		// LD A,I
			case 3:		// LD A,R
				A = P::Rep (m_pPost->AF >> 8);
				m_bMono = true;
				return;
			case 4:		// RRD
			{
				L m = Read (m_Pre.HL, &H, &Lr);
				L n = (L) ((L) ((L) (A & Mask (0x0F)) << 4) | (L) ((m >> 4) & Mask (0x0F)));
				A = (L) ((A & Mask (0xF0)) | (m & Mask (0x0F)));
				Poke (m_Pre.HL, n);
				return;
			}
			case 5:		// RLD
			{
				L m = Read (m_Pre.HL, &H, &Lr);
				L n = (L) ((L) ((L) (m << 4) & Mask (0xF0)) | (L) (A & Mask (0x0F)));
				A = (L) ((A & Mask (0xF0)) | (L) ((m >> 4) & Mask (0x0F)));
				Poke (m_Pre.HL, n);
				return;
			}
			default:	// LD I,A, LD R,A, NOP
				return;
			}

		default:		// OUT, RETN, IM
			return;
		}
	}

	if (x == 2 && y >= 4 && z <= 3)
	{
		// las de bloque: una vuelta (las que repiten, el maestro las vuelve
		// a ejecutar)
		bool bDec = (y & 1) != 0;
		switch (z)
		{
		case 0:			// LDI, LDD, LDIR, LDDR
			Poke (m_Pre.DE, Read (m_Pre.HL, &H, &Lr));
			if (bDec)
			{
				Dec16 (&D, &E);
			}
			else
			{
				Inc16 (&D, &E);
			}
			Dec16 (&B, &C);
			break;
		case 1:			// CPI, CPD...
			Dec16 (&B, &C);
			break;
		case 2:			// INI, IND...: lo que leyó el maestro, sin colorear
			Poke (m_Pre.HL, P::Rep (m_pRead (m_Pre.HL, m_pParam)));
			B = P::Sub (B, 0, One (), &c);
			break;
		default:		// OUTI, OUTD...
			B = P::Sub (B, 0, One (), &c);
			break;
		}
		if (bDec)
		{
			Dec16 (&H, &Lr);
		}
		else
		{
			Inc16 (&H, &Lr);
		}
		if (z >= 2)
		{
			// INI, OUTI...: el acarreo sale del dato del puerto o de la
			// memoria y de L o C (sin documentar): el del maestro
			Cy = P::Rep (m_pPost->AF & 1);
		}
	}
	// el resto de ED: NOP
}

#endif
