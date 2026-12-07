// divIDE (divmmc=divide): la paginación de la divMMC con 32 KB de RAM y un
// disco IDE (solo el maestro) en los puertos con (puerto & 0xE3) == 0xA3,
// como Fuse y ZEsarUX. El registro de datos (0xA3) da los bytes del sector
// en orden (la palabra de 16 bits, el byte bajo primero).
//
//  - IDENTIFY: disco fijo, LBA, la geometría y el tamaño.
//  - Leer y escribir sectores con LBA y con CHS, de uno en uno y varios; los
//    registros pasan al siguiente sector.
//  - El esclavo no está (estado 0); sin disco, tampoco el maestro. Una orden
//    que no se conoce da error (ABRT).
//  - Los puertos de la divMMC (0xE7, 0xEB) no hacen nada; 0xE3 sí, con 4
//    bancos de RAM.
//  - Arranca la esxDOS 0.9.0 para divIDE: busca el disco (IDENTIFY) y lee
//    el sector 0.
//
//   (con las mismas FLAGS y CORE que las demás pruebas de la Action)
//   g++ $FLAGS -o divide_test divide_test.cpp $CORE roms_host.S
#include "testutil.h"

class CMemoryDisk : public CBlockDevice
{
public:
	CMemoryDisk (void) : m_Data (4 * 1024 * 1024, 0) {}
	u32 GetSectors (void) const		{ return m_Data.size () / 512; }
	boolean ReadSector (u32 n, u8 *p)	{ m_nReads++; memcpy (p, &m_Data[n * 512], 512); return TRUE; }
	boolean WriteSector (u32 n, const u8 *p) { memcpy (&m_Data[n * 512], p, 512); return TRUE; }
	std::vector<u8> m_Data;
	unsigned m_nReads = 0;
};

enum {RData = 0xA3, RError = 0xA7, RCount = 0xAB, RSector = 0xAF, RCylLow = 0xB3, RCylHigh = 0xB7,
      RHead = 0xBB, RStatus = 0xBF};

static void Out (u8 nPort, u8 nValue)	{ S->outPort (nPort, nValue); }
static u8 In (u8 nPort)			{ return S->inPort (nPort); }

static void SetLBA (u32 nLBA, u8 nCount)
{
	Out (RCount, nCount);
	Out (RSector, nLBA & 0xFF);
	Out (RCylLow, (nLBA >> 8) & 0xFF);
	Out (RCylHigh, (nLBA >> 16) & 0xFF);
	Out (RHead, 0xE0 | ((nLBA >> 24) & 0x0F));
}

static bool ReadData (u8 *pBuffer, unsigned nBytes)
{
	for (unsigned i = 0; i < nBytes; i++)
	{
		if (i % 512 == 0 && !(In (RStatus) & 0x08)) return false;	// DRQ
		pBuffer[i] = In (RData);
	}
	return true;
}

int main (void)
{
	S = new CSpectrum (&kb, &tape);
	CMemoryDisk Disk;
	std::vector<u8> ESX = ReadFile ("../../third_party/esxdos/ROMS/esxdos-0.9.0-divide.bin");
	chk ("esxdos-0.9.0-divide.bin de 8 KB", ESX.size () == 0x2000);
	if (ESX.size () != 0x2000) return 1;

	S->SetModel (Model48K);
	S->SetDivIDE (TRUE);
	S->SetDivMMCROM (ESX.data ());
	S->SetDivMMCEnabled (TRUE);
	chk ("divIDE puesta", S->IsDivIDE () && S->IsDivMMCActive () && S->HasDivMMCPorts ());

	chk ("sin disco, nadie contesta (estado 0)", In (RStatus) == 0x00);
	S->GetSDCard ()->Insert (&Disk);
	S->Reset ();
	chk ("con disco: listo (DRDY)", (In (RStatus) & 0xC1) == 0x40);

	// IDENTIFY
	Out (RHead, 0xA0);
	Out (RStatus, 0xEC);
	u8 Id[512];
	bool bId = ReadData (Id, 512);
	auto Word = [&] (unsigned n) { return Id[n * 2] | (Id[n * 2 + 1] << 8); };
	chk ("IDENTIFY: disco fijo, LBA, 8192 sectores, 16 cabezas y 63 sectores por pista",
	     bId && Word (0) == 0x0040 && (Word (49) & 0x0200) && (Word (60) | (Word (61) << 16)) == 8192
	     && Word (3) == 16 && Word (6) == 63 && Word (1) == 8192 / (16 * 63));
	chk ("IDENTIFY: el modelo, con los bytes de cada palabra cambiados", Id[54] == 'X' && Id[55] == 'Z');
	chk ("y al acabar, sin DRQ", !(In (RStatus) & 0x08));

	// leer con LBA, dos sectores
	for (unsigned i = 0; i < 1024; i++) Disk.m_Data[100 * 512 + i] = (u8) (i * 13 + 5);
	SetLBA (100, 2);
	Out (RStatus, 0x20);
	u8 Buffer[1024];
	chk ("leer dos sectores con LBA", ReadData (Buffer, 1024) && memcmp (Buffer, &Disk.m_Data[100 * 512], 1024) == 0
	     && !(In (RStatus) & 0x08));
	chk ("los registros, en el sector siguiente (102) y la cuenta a 0",
	     In (RSector) == 102 && In (RCylLow) == 0 && In (RCount) == 0);

	// escribir con LBA
	for (unsigned i = 0; i < 512; i++) Buffer[i] = (u8) (255 - i);
	SetLBA (0x1234, 1);
	Out (RStatus, 0x30);
	bool bDRQ = In (RStatus) & 0x08;
	for (unsigned i = 0; i < 512; i++) Out (RData, Buffer[i]);
	chk ("escribir un sector con LBA", bDRQ && memcmp (Buffer, &Disk.m_Data[0x1234 * 512], 512) == 0
	     && !(In (RStatus) & 0x09));

	// CHS: cilindro 1, cabeza 2, sector 3 -> (1 * 16 + 2) * 63 + 2
	u32 nCHS = (1 * 16 + 2) * 63 + 2;
	for (unsigned i = 0; i < 512; i++) Disk.m_Data[nCHS * 512 + i] = (u8) (i ^ 0x5A);
	Out (RCount, 1); Out (RSector, 3); Out (RCylLow, 1); Out (RCylHigh, 0); Out (RHead, 0xA2);
	Out (RStatus, 0x20);
	chk ("leer con CHS", ReadData (Buffer, 512) && memcmp (Buffer, &Disk.m_Data[nCHS * 512], 512) == 0);

	// errores
	SetLBA (8192, 1);
	Out (RStatus, 0x20);
	chk ("fuera del disco: error (IDNF)", (In (RStatus) & 0x01) && (In (RError) & 0x10));
	Out (RStatus, 0xC8);			// READ DMA
	chk ("una orden que no se conoce: error (ABRT)", (In (RStatus) & 0x01) && In (RError) == 0x04);
	Out (RHead, 0xB0);
	chk ("el esclavo no está (estado 0)", In (RStatus) == 0x00);
	Out (RHead, 0xA0);

	// los puertos de la divMMC no hacen nada; 0xE3 sí, con 4 bancos
	Out (0xE3, 0x83);
	S->poke8 (0x2000, 0x33);
	Out (0xE3, 0x87);			// banco 7: el 3 en la divIDE
	chk ("0xE3: 4 bancos de RAM (el 7 es el 3)", S->peek8 (0x2000) == 0x33);
	Out (0xE3, 0x80);
	chk ("y se ve su ROM", S->peek8 (0x0000) == ESX[0]);
	Out (0xE3, 0x00);
	unsigned nReads = Disk.m_nReads;
	Out (0xE7, 0xFE);
	Out (0xEB, 0x40);
	chk ("0xE7 y 0xEB, nada", Disk.m_nReads == nReads && In (0xEB) == 0xFF);

	// arranca esxDOS: busca el disco y lee el sector 0
	memset (Disk.m_Data.data (), 0, Disk.m_Data.size ());
	Disk.m_nReads = 0;
	S->Reset ();
	run (100);
	chk ("esxDOS para divIDE: IDENTIFY y lee el disco", Disk.m_nReads > 0
	     && S->GetModel () == Model48K);

	// y la divMMC vuelve a ser la de siempre, con su RAM a 0 (es otro aparato:
	// si no, esxDOS se creería arrancado con el controlador de la divIDE)
	Out (0xE3, 0x81);
	S->poke8 (0x2000, 0x77);
	Out (0xE3, 0x00);
	S->SetDivIDE (FALSE);
	Out (0xE3, 0x81);
	chk ("divmmc=esxdos: otra vez la divMMC, con la RAM a 0", !S->IsDivIDE () && S->peek8 (0x2000) == 0);
	Out (0xE3, 0x00);

	printf ("%s\n", fails ? "HAY FALLOS" : "todo OK");
	return fails ? 1 : 0;
}
