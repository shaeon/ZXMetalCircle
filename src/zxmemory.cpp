//
// zxmemory.cpp - Memoria del Spectrum: RAM, ROMs y paginación
//
// Lógica portada a C++ desde JSpeccy (machine/Memory.java)
// (c) José Luis Sánchez, GPLv3
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#include "zxmemory.h"
#include <circle/util.h>

extern "C" const u8 rom_48[];
extern "C" const u8 rom_128_0[];
extern "C" const u8 rom_128_1[];

CMemory::CMemory (void)
:	m_Model (Model48K),
	m_pTiming (&MachineTiming[Model48K]),
	m_pBasicROM (rom_48),
	m_pTapeROM (rom_48),
	m_pEXROM (0),
	m_pScreenPage (0),
	m_nPort7FFD (0),
	m_nPort1FFD (0),
	m_nHSR (0),
	m_bEXROM (FALSE),
	m_pDock (0)
{
	m_bTKMEM = FALSE;
	m_bTKShadow = FALSE;
	memset (m_RAM, 0, sizeof m_RAM);
	memset (m_ROMSink, 0, sizeof m_ROMSink);
	memset (m_NoRAM, 0xFF, sizeof m_NoRAM);
	for (unsigned i = 0; i < 4; i++)
	{
		m_ROM[i] = rom_48;
		m_pReadPage[i] = rom_48;
		m_pWritePage[i] = m_ROMSink;
		m_bContendedRAM[i] = FALSE;
		m_bContendedIO[i] = FALSE;
		SyncChunks (i);
	}
}

void CMemory::SetModel (TModel Model, const TMachineTiming *pTiming, const u8 *pROM)
{
	m_Model = Model;
	m_pTiming = pTiming;
	m_pEXROM = 0;

	switch (m_pTiming->CodeModel)
	{
	case CodeModel48K:
		if (pROM == 0)
		{
			pROM = rom_48;
		}
		m_ROM[0] = m_ROM[1] = m_ROM[2] = m_ROM[3] = pROM;
		m_pBasicROM = pROM;
		if (ModelHas (Model, MODEL_DOCK))
		{
			m_pEXROM = pROM + 0x4000;	// TC2068/TS2068: HOME (16 KB) + EXROM (8 KB)
		}
		break;

	case CodeModel128K:
		if (pROM == 0)
		{
			m_ROM[0] = m_ROM[2] = rom_128_0;
			m_ROM[1] = m_ROM[3] = rom_128_1;
		}
		else if (ModelHas (Model, MODEL_SCORPION))
		{
			// Scorpion: BASIC 128, BASIC 48, el monitor y TR-DOS
			for (unsigned i = 0; i < 4; i++)
			{
				m_ROM[i] = pROM + i * 0x4000;
			}
		}
		else
		{
			m_ROM[0] = m_ROM[2] = pROM;
			m_ROM[1] = m_ROM[3] = pROM + 0x4000;
		}
		m_pBasicROM = m_ROM[1];
		break;

	default:		// +2A, +3 y +3e: cuatro bancos de 16 KB
		for (unsigned i = 0; i < 4; i++)
		{
			m_ROM[i] = pROM + i * 0x4000;
		}
		m_pBasicROM = m_ROM[3];
		break;
	}
	m_pTapeROM = m_pEXROM != 0 ? m_pEXROM : m_pBasicROM;
}

void CMemory::Reset (void)
{
	if (ModelHas (m_Model, MODEL_INVES))
	{
		// Inves: al encender, la RAM (los TMS4464 de TI) tiene FF en las
		// direcciones pares y 00 en las impares (imd.guru); también la de
		// debajo de la ROM, que es m_ROMSink
		for (unsigned i = 0; i < 0x4000; i += 2)
		{
			m_ROMSink[i] = 0xFF;
			m_ROMSink[i + 1] = 0x00;
		}
		for (unsigned b = 0; b < 8; b++)
		{
			memcpy (m_RAM[b], m_ROMSink, 0x4000);
		}
	}
	else
	memset (m_RAM, 0, sizeof m_RAM);
	m_nPort7FFD = 0;
	m_nPort1FFD = 0;
	m_nHSR = 0;
	m_bEXROM = FALSE;
}

unsigned CMemory::GetROMNumber (void) const
{
	switch (m_pTiming->CodeModel)
	{
	case CodeModel128K:
		if (ModelHas (m_Model, MODEL_SCORPION) && (m_nPort1FFD & 0x02))
		{
			return 2;		// el monitor del Scorpion
		}
		return (m_nPort7FFD >> 4) & 1;

	case CodeModelPlus3:
		return ((m_nPort1FFD >> 1) & 0x02) | ((m_nPort7FFD >> 4) & 0x01);

	default:
		return 0;
	}
}

void CMemory::UpdatePaging (void)
{
	switch (m_pTiming->CodeModel)
	{
	case CodeModel48K:
		m_pReadPage[0] = m_ROM[0];
		m_pReadPage[1] = m_RAM[5];
		m_pReadPage[2] = m_RAM[2];
		m_pReadPage[3] = m_RAM[0];
		if (m_Model == Model16K)
		{
			m_pReadPage[2] = m_pReadPage[3] = m_NoRAM;	// las escrituras se pierden
		}
		m_pScreenPage = m_RAM[5];
		if (m_bTKMEM)
		{
			// TKMEM-128: la RAM interna abajo (y la pantalla: el bit 3
			// no hace nada, salvo con la pantalla sombra, que no es de la
			// placa real) y el banco del 7FFD arriba
			m_pReadPage[1] = m_pScreenPage = m_RAM[TKMEM_LOW_BANK];
			m_pReadPage[3] = m_RAM[m_nPort7FFD & 7];
			if (m_bTKShadow && (m_nPort7FFD & 0x08))
			{
				m_pScreenPage = m_RAM[7];
			}
		}
		break;

	case CodeModel128K:
		// Pentagon 1024: con el bit 3 del EFF7, la RAM 0 en lugar de la ROM;
		// Scorpion: con el bit 0 del 1FFD
		m_pReadPage[0] =    (GetPortEFF7 () & 0x08)
				 || (ModelHas (m_Model, MODEL_SCORPION) && (m_nPort1FFD & 0x01))
				  ? m_RAM[0] : m_ROM[GetROMNumber ()];
		m_pReadPage[1] = m_RAM[5];
		m_pReadPage[2] = m_RAM[2];
		m_pReadPage[3] = m_RAM[GetPagedBank ()];
		m_pScreenPage = m_RAM[(m_nPort7FFD & 0x08) ? 7 : 5];
		break;

	case CodeModelPlus3:
		if (m_nPort1FFD & 0x01)
		{
			// Modos especiales "all RAM"
			static const u8 Special[4][4] =
			{
				{0, 1, 2, 3}, {4, 5, 6, 7}, {4, 5, 6, 3}, {4, 7, 6, 3}
			};
			const u8 *pBanks = Special[(m_nPort1FFD >> 1) & 3];
			for (unsigned i = 0; i < 4; i++)
			{
				m_pReadPage[i] = m_RAM[pBanks[i]];
			}
		}
		else
		{
			m_pReadPage[0] = m_ROM[GetROMNumber ()];
			m_pReadPage[1] = m_RAM[5];
			m_pReadPage[2] = m_RAM[2];
			m_pReadPage[3] = m_RAM[m_nPort7FFD & 7];
		}
		m_pScreenPage = m_RAM[(m_nPort7FFD & 0x08) ? 7 : 5];
		break;
	}

	for (unsigned nSlot = 0; nSlot < 4; nSlot++)
	{
		const u8 *pPage = m_pReadPage[nSlot];

		int nBank = -1;
		for (unsigned i = 0; i < RAM_BANKS; i++)
		{
			if (pPage == m_RAM[i])
			{
				nBank = i;
				break;
			}
		}

		m_pWritePage[nSlot] = nBank >= 0 ? m_RAM[nBank] : m_ROMSink;

		switch (m_pTiming->CodeModel)
		{
		case CodeModel48K:
			m_bContendedRAM[nSlot] = nSlot == 1;
			m_bContendedIO[nSlot] = nSlot == 1;
			break;

		case CodeModel128K:
			m_bContendedRAM[nSlot] = nBank >= 0 && (nBank & 1);
			m_bContendedIO[nSlot] = m_bContendedRAM[nSlot];
			break;

		case CodeModelPlus3:
			m_bContendedRAM[nSlot] = nBank >= 4;
			m_bContendedIO[nSlot] = FALSE;
			break;
		}

		SyncChunks (nSlot);
	}

	// TC2068/TS2068: los trozos de 8 KB que el HSR cambia por DOCK o EXROM,
	// y lo que el cartucho ponga en HOME (la contención y la pantalla siguen
	// siendo las de HOME)
	if (m_pEXROM == 0)
	{
		return;
	}
	boolean bDock = m_pDock != 0 && m_pDock->IsInserted ();
	if (m_nHSR == 0 && !bDock)
	{
		return;
	}
	for (unsigned nChunk = 0; nChunk < 8; nChunk++)
	{
		u8 *pCart = 0;
		unsigned nBank;
		if (m_nHSR & (1 << nChunk))
		{
			nBank = m_bEXROM ? DockBankEXROM : DockBankDock;
			pCart = bDock ? m_pDock->GetChunk (nBank, nChunk) : 0;
			if (pCart == 0)
			{
				// sin cartucho: la EXROM de la máquina o DOCK vacío (FF)
				m_pReadChunk[nChunk] = m_bEXROM ? m_pEXROM : m_NoRAM;
				m_pWriteChunk[nChunk] = m_ROMSink + (nChunk & 1) * 0x2000;
				continue;
			}
		}
		else
		{
			nBank = DockBankHome;
			pCart = bDock ? m_pDock->GetChunk (nBank, nChunk) : 0;
			if (pCart == 0 || (nChunk >= 2 && m_pDock->IsRAM (nBank, nChunk)))
			{
				continue;		// HOME de siempre
			}
		}
		m_pReadChunk[nChunk] = pCart;
		m_pWriteChunk[nChunk] = m_pDock->IsRAM (nBank, nChunk) ? pCart : m_ROMSink + (nChunk & 1) * 0x2000;
	}
}
