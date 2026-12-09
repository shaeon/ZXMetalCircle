// SMUC del Scorpion (smuc=) y la ProfROM (scorpprof=), con roms/scorpion.rom y
// roms/profrom.rom:
//
//  - Los puertos de la SMUC solo con TR-DOS puesto y en el Scorpion con
//    smuc=1.
//  - El disco IDE (el de la tarjeta): sin él (o con el esclavo), el estado
//    da FF, como Unreal Speccy; IDENTIFY y leer y escribir un sector
//    por el registro de datos de 16 bits (el byte alto en 0xD8BE).
//  - El reloj (0xDFBA, el registro o el valor según el bit 7 de 0xFFBA).
//  - La EEPROM 24C16 por I2C en 0xFFBA (SDA bit 4, SCL bit 6; lee SDA en el
//    bit 6): escribir dos bytes, leerlos con una lectura aleatoria, la
//    página de 16 bytes y que otro dispositivo no contesta.
//  - La ProfROM: arranca en su menú, el monitor del MAGIC es el suyo (4.01)
//    y cambia de juego de ROMs con lecturas en 0x0100-0x010C con el monitor
//    puesto (no sin él).
//
//   (con las mismas FLAGS y CORE que las demás pruebas de la Action)
//   g++ $FLAGS -o smuc_test smuc_test.cpp $CORE roms_host.S
#include "testutil.h"
#include <string.h>

class CMemoryDisk : public CBlockDevice
{
public:
	CMemoryDisk (void) : m_Data (4 * 1024 * 1024, 0) {}
	u32 GetSectors (void) const		{ return m_Data.size () / 512; }
	boolean ReadSector (u32 n, u8 *p)	{ memcpy (p, &m_Data[n * 512], 512); return TRUE; }
	boolean WriteSector (u32 n, const u8 *p) { memcpy (&m_Data[n * 512], p, 512); return TRUE; }
	std::vector<u8> m_Data;
};

static CSMUC *M;

// El IDE de la SMUC: el registro r en (0xF8 | r) << 8 | 0xBE
static void IDEOut (unsigned r, u8 v)	{ M->Out (((0xF8 | r) << 8) | 0xBE, v); }
static u8 IDEIn (unsigned r)		{ return M->In (((0xF8 | r) << 8) | 0xBE); }

// I2C por 0xFFBA: SDA en el bit 4 y SCL en el bit 6
static u8 s_nSys = 0x50;
static void Lines (bool bSCL, bool bSDA)
{
	s_nSys = (bSCL ? 0x40 : 0) | (bSDA ? 0x10 : 0);
	M->Out (0xFFBA, s_nSys);
}
static bool SDA (void)			{ return (M->In (0xFFBA) & 0x40) != 0; }
static void Start (void)		{ Lines (1, 1); Lines (1, 0); Lines (0, 0); }
static void Stop (void)			{ Lines (0, 0); Lines (1, 0); Lines (1, 1); }
static bool SendByte (u8 b)		// TRUE: ACK
{
	for (int i = 7; i >= 0; i--)
	{
		bool bit = (b >> i) & 1;
		Lines (0, bit); Lines (1, bit); Lines (0, bit);
	}
	Lines (0, 1); Lines (1, 1);
	bool bAck = !SDA ();
	Lines (0, 1);
	return bAck;
}
static u8 ReadByte (bool bAck)
{
	u8 b = 0;
	for (int i = 0; i < 8; i++)
	{
		Lines (0, 1); Lines (1, 1);
		b = (b << 1) | (SDA () ? 1 : 0);
	}
	Lines (0, 1);
	Lines (0, !bAck); Lines (1, !bAck); Lines (0, !bAck);
	return b;
}

int main (void)
{
	S = new CSpectrum (&kb, &tape);
	std::vector<u8> R = ReadFile (ROMDIR "scorpion.rom");
	std::vector<u8> P = ReadFile (ROMDIR "profrom.rom");
	chk ("profrom.rom de 256 KB", P.size () == 0x40000);
	if (P.size () != 0x40000) return 1;
	S->SetModelROM (ModelScorpion, R.data ());
	std::vector<u8> PR = ReadFile (ROMDIR "pentagon.rom");
	S->SetModelROM (ModelPentagon, PR.data ());
	CMemoryDisk Disk;
	for (unsigned i = 0; i < 512; i++) Disk.m_Data[5 * 512 + i] = (u8) (i * 7 + 1);
	S->GetSDCard ()->Insert (&Disk);
	M = S->GetSMUCDevice ();

	// los puertos, solo con TR-DOS y smuc=1 en el Scorpion
	S->SetModel (ModelScorpion);
	S->Reset ();
	chk ("sin smuc=, no está", !S->IsSMUCActive ());
	S->SetSMUC (TRUE);
	chk ("con smuc=1, en el Scorpion, con su reloj", S->IsSMUCActive () && S->HasCMOS () && S->GetCMOS (1) == M->GetCMOS ());
	chk ("sin TR-DOS, 0x5FBE no es suyo", S->inPort (0x5FBE) != 0x57);
	S->m_Beta.Page ();
	S->UpdatePaging ();
	chk ("con TR-DOS, 0x5FBE (su versión): 0x57", S->inPort (0x5FBE) == 0x57 && S->inPort (0x5FBA) == 0x3F);
	S->m_Beta.Unpage ();
	S->UpdatePaging ();

	// sin disco, el estado da FF (como Unreal Speccy): la ProfROM no espera
	S->GetSDCard ()->Insert (0);
	M->Reset ();
	chk ("sin disco, el estado del IDE: FF", IDEIn (7) == 0xFF);
	S->GetSDCard ()->Insert (&Disk);
	IDEOut (6, 0xF0);
	chk ("con el esclavo elegido, también FF", IDEIn (7) == 0xFF);

	// IDE: IDENTIFY
	M->Reset ();
	IDEOut (6, 0xE0);
	IDEOut (7, 0xEC);
	chk ("IDENTIFY: DRQ", (IDEIn (7) & 0x08) != 0);
	u16 Id[256];
	for (unsigned i = 0; i < 256; i++)
	{
		u8 lo = IDEIn (0);
		u8 hi = M->In (0xD8BE);
		Id[i] = lo | (hi << 8);
	}
	chk ("IDENTIFY: los sectores del disco (LBA) en las palabras 60-61",
	     (Id[60] | ((u32) Id[61] << 16)) == Disk.GetSectors ());

	// leer el sector 5
	IDEOut (2, 1); IDEOut (3, 5); IDEOut (4, 0); IDEOut (5, 0); IDEOut (6, 0xE0);
	IDEOut (7, 0x20);
	bool bSame = (IDEIn (7) & 0x08) != 0;
	for (unsigned i = 0; i < 512; i += 2)
	{
		u8 lo = IDEIn (0);
		u8 hi = M->In (0xD8BE);
		bSame = bSame && lo == Disk.m_Data[5 * 512 + i] && hi == Disk.m_Data[5 * 512 + i + 1];
	}
	chk ("leer el sector 5: el byte bajo en 0xF8BE y el alto en 0xD8BE", bSame);

	// escribir el sector 9: el alto primero en 0xD8BE
	IDEOut (2, 1); IDEOut (3, 9); IDEOut (6, 0xE0);
	IDEOut (7, 0x30);
	for (unsigned i = 0; i < 512; i += 2)
	{
		M->Out (0xD8BE, (u8) (i ^ 0x55));
		IDEOut (0, (u8) i);
	}
	chk ("escribir el sector 9", Disk.m_Data[9 * 512 + 10] == 10 && Disk.m_Data[9 * 512 + 11] == (10 ^ 0x55));
	M->Out (0xFFBA, 0x80);
	chk ("con el bit 7 de 0xFFBA, 0xFEBE es el estado (listo) y 0xFFBE, FF",
	     M->In (0xFEBE) == M->GetATA ()->Read (7) && (M->In (0xFEBE) & 0x40) && M->In (0xFFBE) == 0xFF);

	// reloj: el registro sin el bit 7, el valor con él
	M->Out (0xFFBA, 0x00);
	M->Out (0xDFBA, 0x20);
	M->Out (0xFFBA, 0x80);
	M->Out (0xDFBA, 0x99);
	M->Out (0xFFBA, 0x00);
	M->Out (0xDFBA, 0x20);
	chk ("reloj: el byte 0x20 de su memoria", M->In (0xDFBA) == 0x99 && M->GetCMOS ()->IsModified ());

	// EEPROM
	CSMUCEEPROM *E = M->GetEEPROM ();
	Start ();
	bool bAck = SendByte (0xA2) && SendByte (0x23) && SendByte (0x5A) && SendByte (0xA5);
	Stop ();
	chk ("EEPROM: escribir 5A A5 en 0x123 (bloque 1), con ACK", bAck && E->GetMemory ()[0x123] == 0x5A
	     && E->GetMemory ()[0x124] == 0xA5 && E->IsModified ());
	Start ();
	bAck = SendByte (0xA2) && SendByte (0x23);
	Start ();
	bAck = bAck && SendByte (0xA3);
	u8 b1 = ReadByte (true), b2 = ReadByte (false);
	Stop ();
	chk ("EEPROM: lectura aleatoria de 0x123 y 0x124", bAck && b1 == 0x5A && b2 == 0xA5);
	Start ();
	chk ("EEPROM: otro dispositivo (0x90) no contesta", !SendByte (0x90));
	Stop ();
	Start ();
	SendByte (0xA0); SendByte (0x0E);
	SendByte (1); SendByte (2); SendByte (3);
	Stop ();
	chk ("EEPROM: la escritura da la vuelta en su página de 16 bytes",
	     E->GetMemory ()[0x0E] == 1 && E->GetMemory ()[0x0F] == 2 && E->GetMemory ()[0x00] == 3);

	// en el Pentagon no está
	S->SetModel (ModelPentagon);
	chk ("en el Pentagon, sin SMUC", !S->IsSMUCActive ());

	// ProfROM
	S->SetModel (ModelScorpion);
	S->SetSMUC (FALSE);
	S->SetProfROM (P.data ());
	chk ("con la ProfROM cargada pero sin scorpprof=, la ROM de siempre", !S->IsProfROMActive ());
	S->SetScorpionProfROM (TRUE);
	chk ("con scorpprof=1: la ProfROM, el juego 0", S->IsProfROMActive () && S->GetProfROMBank () == 0
	     && S->peek8 (0x1234) == P[0x1234]);
	run (300);
	chk ("arranca en el menú", InkPixels (0, 23) > 300);
	S->TriggerNMI ();
	for (int i = 0; i < 5000 && S->IsMagicPending (); i++) S->m_CPU.execute ();
	run (100);
	// «V4.01» arriba a la derecha (la ProfROM): la pantalla tiene más que el
	// monitor de la 2.95
	chk ("MAGIC: el monitor de la ProfROM", (S->m_Mem.GetPort1FFD () & 0x02) && InkPixels (0, 23) > 1500);
	unsigned nBank = S->GetProfROMBank ();
	S->peek8 (0x0104);
	chk ("con el monitor, leer 0x0104 cambia de juego (tabla de Unreal)", S->GetProfROMBank () == (nBank == 3 ? 2u : 3u));
	S->peek8 (0x0100);
	chk ("y 0x0100 lo deja", S->GetProfROMBank () == (nBank == 3 ? 2u : 3u));
	S->outPort (0x1FFD, 0x00);
	nBank = S->GetProfROMBank ();
	S->peek8 (0x0108);
	chk ("sin el monitor, no cambia", S->GetProfROMBank () == nBank);
	S->SetScorpionProfROM (FALSE);
	chk ("sin scorpprof=, la de siempre", S->peek8 (0x1234) == R[0x1234]);

	printf ("%s\n", fails ? "FALLOS" : "todo bien");
	return fails != 0;
}
