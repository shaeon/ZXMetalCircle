// Scorpion ZS-256, con roms/scorpion.rom (la 2.95 de ZEsarUX: BASIC 128,
// BASIC 48, el monitor y TR-DOS):
//
//  - Los tiempos (69888 T, 224 por línea) y 256 KB (16 bancos).
//  - El 1FFD (A15 y A14 a 0, A12 a 1, A5 a 1, A2-A0 101, como ZEsarUX):
//    bit 0, la RAM 0 en 0000; bit 1, la ROM del monitor; bit 4, los bancos
//    8-15. El bit 5 del 7FFD bloquea el 7FFD, no el 1FFD.
//  - TR-DOS (la página 3 de su ROM, sin trdos.rom) entra en 0x3D00-0x3DFF con
//    el BASIC de 48K y sin los bits 0 y 1 del 1FFD; sale en 0x4000 o más.
//  - Arranca en su menú y su «128 TR-DOS» arranca el «boot» del disco.
//  - El botón MAGIC (la NMI de F5): espera a leer una instrucción de la RAM,
//    pone el monitor y entra en su 0x0066; «0. Continue program» vuelve.
//  - El Turbo+: 7 MHz al leer el 7FFD, 3,5 al leer el 1FFD; el AY R14.
//  - Con la divMMC, 0x3D00-0x3DFF es suyo y la NMI también.
//  - Turbo+: las esperas de la lógica SC15.1 a 7 MHz (M1 de la RAM siempre;
//    datos de la RAM y escrituras, la mitad de huecos en el papel; E/S, dos
//    ticks).
//  - «Even M1»: un M1 de la RAM (también la RAM 0 en 0000) que empieza en un
//    t-state impar espera uno; de la ROM, no; LD A,n en un bucle de la RAM
//    cuenta 8.
//  - El Covox en el puerto DD; su Kempston da 0 sin el joystick.
//  - .Z80 (hardware 10, 16 páginas y el 1FFD) y .SZX (máquina 10); el .SNA,
//    no.
//
//   (con las mismas FLAGS y CORE que las demás pruebas de la Action)
//   g++ $FLAGS -o scorpion_test scorpion_test.cpp $CORE roms_host.S
#include "testutil.h"
#include "snapshot.h"
#include <string.h>
#include <functional>

// Un programa de BASIC: líneas ya tokenizadas
static void Line (std::vector<u8> &v, unsigned nLine, std::initializer_list<u8> Body)
{
	v.push_back (nLine >> 8);
	v.push_back (nLine & 0xFF);
	unsigned nLen = Body.size () + 1;
	v.push_back (nLen & 0xFF);
	v.push_back (nLen >> 8);
	for (u8 b : Body) v.push_back (b);
	v.push_back (0x0D);
}

#define NUM5(n)	0x0E, 0, 0, (u8) ((n) & 0xFF), (u8) ((n) >> 8), 0

// Un .TRD de 80 pistas y dos caras con el programa "boot"
static std::vector<u8> MakeTRD (const std::vector<u8> &Prog)
{
	std::vector<u8> TRD (80 * 2 * 4096, 0);
	unsigned nLen = Prog.size ();
	unsigned nSectors = (nLen + 4 + 255) / 256;
	u8 *e = &TRD[0];
	memcpy (e, "boot    B", 9);
	e[9] = nLen & 0xFF;  e[10] = nLen >> 8;
	e[11] = nLen & 0xFF; e[12] = nLen >> 8;
	e[13] = nSectors;
	e[14] = 0; e[15] = 1;
	memcpy (&TRD[4096], Prog.data (), nLen);
	u8 *pAuto = &TRD[4096 + nLen];
	pAuto[0] = 0x80; pAuto[1] = 0xAA; pAuto[2] = 10; pAuto[3] = 0;
	CBeta128::MakeDiskInfo (&TRD[0], 1, 16 + nSectors, "PRUEBA");
	return TRD;
}

// OUT (port),A en 0x8000 y un bucle en 0x8003
static void Out (u16 nPort, u8 nValue)
{
	S->m_Mem.Write (0x8000, 0xED); S->m_Mem.Write (0x8001, 0x79);	// OUT (C),A
	S->m_Mem.Write (0x8002, 0x18); S->m_Mem.Write (0x8003, 0xFE);
	S->m_CPU.setRegBC (nPort);
	S->m_CPU.setRegA (nValue);
	S->m_CPU.setRegPC (0x8000);
	S->m_CPU.execute ();
}

// Un JP 0x3D2F en 0x8000 (TR-DOS: un RET a 0x8003, donde hay un bucle)
static void JumpTo3D (void)
{
	S->m_Mem.Write (0x8000, 0xC3); S->m_Mem.Write (0x8001, 0x2F); S->m_Mem.Write (0x8002, 0x3D);
	S->m_Mem.Write (0x8003, 0x18); S->m_Mem.Write (0x8004, 0xFE);
	S->m_Mem.Write (0x9000, 0x03); S->m_Mem.Write (0x9001, 0x80);
	S->m_CPU.setRegSP (0x9000);
	S->m_CPU.setRegPC (0x8000);
}

int main (void)
{
	std::vector<u8> ROM = ReadFile (ROMDIR "scorpion.rom");
	chk ("scorpion.rom de 64 KB", ROM.size () == 0x10000);
	if (ROM.size () != 0x10000) return 1;

	chk ("el modelo: «scorpion» y «zs256», en los rusos, con su ROM",
	     FindModel ("scorpion") != 0 && FindModel ("zs256") == FindModel ("scorpion")
	     && FindModel ("scorpion")->Model == ModelScorpion && ModelList[ModelScorpion].Family == ModelFamilyPentagon
	     && strcmp (ModelList[ModelScorpion].pROMFile, "scorpion.rom") == 0 && ModelList[ModelScorpion].nROMSize == 0x10000);
	chk ("la familia se llama «Rusos»", strcmp (ModelFamilyName[ModelFamilyPentagon], "Rusos") == 0);
	chk ("tiempos: 69888 T, 224 por línea, 312 líneas, sin contención, INT de 36 T",
	     MachineTiming[ModelScorpion].nTstatesFrame == 69888 && MachineTiming[ModelScorpion].nTstatesLine == 224
	     && MachineTiming[ModelScorpion].nScanLines == 312 && MachineTiming[ModelScorpion].bNoContention
	     && MachineTiming[ModelScorpion].nLengthINT == 36 && MachineTiming[ModelScorpion].bHasAY);

	S = new CSpectrum (&kb, &tape);
	S->SetModel (ModelScorpion);
	chk ("sin su ROM, el 128K", S->GetModel () == Model128K);
	S->SetModelROM (ModelScorpion, ROM.data ());
	S->SetModel (ModelScorpion);
	S->Reset ();
	chk ("con ella, el Scorpion, con el Beta 128 sin trdos.rom", S->GetModel () == ModelScorpion && S->HasBeta128 () && !S->HasBeta128ROM ());
	chk ("16 bancos", S->m_Mem.GetRAMBanks () == 16);

	// paginación
	chk ("tras el reset, la ROM 0 (BASIC 128)", S->peek8 (0x0000) == ROM[0] && S->peek8 (0x1234) == ROM[0x1234]);
	Out (0x7FFD, 0x10);
	chk ("7FFD bit 4: la ROM 1 (BASIC 48)", S->peek8 (0x1234) == ROM[0x5234]);
	Out (0x1FFD, 0x02);
	chk ("1FFD bit 1: el monitor (ROM 2), con el bit 4 del 7FFD", S->peek8 (0x1234) == ROM[0x9234]);
	Out (0x1FFD, 0x00);
	Out (0x7FFD, 0x13);
	S->m_Mem.Write (0xC000, 0x33);
	Out (0x1FFD, 0x10);
	chk ("1FFD bit 4: el banco 8+3 en C000", S->m_Mem.GetPagedBank () == 11 && S->peek8 (0xC000) != 0x33);
	S->m_Mem.Write (0xC000, 0xBB);
	chk ("y es el banco 11", S->m_Mem.m_RAM[11][0] == 0xBB && S->m_Mem.m_RAM[3][0] == 0x33);
	Out (0x1FFD, 0x11);
	chk ("1FFD bit 0: la RAM 0 en 0000 (escribible)", S->peek8 (0x0000) == S->m_Mem.m_RAM[0][0]);
	S->m_Mem.Write (0x0010, 0x5A);
	chk ("y se escribe", S->m_Mem.m_RAM[0][0x10] == 0x5A);
	Out (0x1FFD, 0x00);
	chk ("el 1FFD a 0: la ROM otra vez", S->peek8 (0x1234) == ROM[0x5234]);
	Out (0x7FFD, 0x30);		// bloqueo
	Out (0x7FFD, 0x01);
	chk ("7FFD bit 5: el 7FFD bloqueado", S->m_Mem.GetPort7FFD () == 0x30);
	Out (0x1FFD, 0x10);
	chk ("pero el 1FFD no (bancos 8-15)", S->m_Mem.GetPort1FFD () == 0x10 && S->m_Mem.GetPagedBank () == 8);
	Out (0xFFFD, 0x00);
	chk ("el FFFD (AY) no toca el 7FFD ni el 1FFD", S->m_Mem.GetPort7FFD () == 0x30 && S->m_Mem.GetPort1FFD () == 0x10);
	Out (0x0FFD, 0x02);
	chk ("ni el 0FFD (el 1FFD lleva A12 a 1)", S->m_Mem.GetPort1FFD () == 0x10);

	// TR-DOS
	S->Reset ();
	Out (0x7FFD, 0x10);
	JumpTo3D ();
	S->m_CPU.execute ();		// el JP
	S->m_CPU.execute ();		// la instrucción en 0x3D2F
	chk ("0x3D2F con el BASIC 48: TR-DOS (la página 3 de la ROM)", S->IsTRDOSPaged () && S->peek8 (0x0123) == ROM[0xC123]);
	run (1);
	chk ("y sale con el RET a 0x8003", !S->IsTRDOSPaged () && S->m_CPU.getRegPC () >= 0x8003 && S->m_CPU.getRegPC () <= 0x8004);
	Out (0x1FFD, 0x02);
	JumpTo3D ();
	run (1);
	chk ("con el monitor (1FFD bit 1), no entra", !S->IsTRDOSPaged () && S->m_CPU.getRegPC () != 0x8003);
	Out (0x1FFD, 0x01);
	S->m_Mem.Write (0x3D2F, 0x18); S->m_Mem.Write (0x3D30, 0xFE);	// (en la RAM 0)
	JumpTo3D ();
	run (1);
	chk ("con la RAM 0 (1FFD bit 0), tampoco", !S->IsTRDOSPaged ());

	// puertos libres: el atributo que se pinta (FF en el borde)
	S->Reset ();
	chk ("un puerto libre en el borde: FF", S->inPort (0x00FF) == 0xFF);

	// botón MAGIC (F5): espera a leer de la RAM, pone el monitor y la NMI;
	// «0. Continue program» vuelve
	S->Reset ();
	run (250);
	chk ("la NMI es el MAGIC (sin divMMC ni Spectranet) y la atiende", S->IsMagic () && S->IsNMIAttended () && !S->IsMultifaceAvailable ());
	S->TriggerNMI ();
	for (int i = 0; i < 5000 && S->IsMagicPending (); i++) S->m_CPU.execute ();
	chk ("MAGIC: entra en el 0x0066 con el monitor (1FFD bit 1)", !S->IsMagicPending () && S->m_CPU.getRegPC () == 0x0066
	     && (S->m_Mem.GetPort1FFD () & 0x03) == 0x02 && S->peek8 (0x0066) == ROM[0x8066]);
	run (100);
	unsigned nMonitor = InkPixels (0, 23);
	chk ("y sale el menú del monitor", nMonitor > 1000);
	press ({key ('0')});
	run (100);
	chk ("«0. Continue program»: vuelve al menú, sin el monitor", (S->m_Mem.GetPort1FFD () & 0x02) == 0 && InkPixels (0, 23) < nMonitor);
	Out (0x7FFD, 0x10);
	Out (0x00FE, 0x00);
	S->m_Mem.Write (0x8000, 0x18); S->m_Mem.Write (0x8001, 0xFE);	// JR $ en la RAM
	S->m_CPU.setRegPC (0x8000);
	S->m_CPU.setIFF1 (false); S->m_CPU.setIFF2 (false);
	S->TriggerNMI ();
	S->m_CPU.execute ();
	chk ("con el programa en la RAM, la NMI enseguida", S->m_CPU.getRegPC () == 0x0066);

	// Covox en el DD (con covox=), no en el FB
	S->SetCovox (TRUE);
	Out (0x00FB, 0x40);
	chk ("Covox: el FB no es suyo", S->m_nCovoxValue == 128);
	Out (0x00DD, 0x40);
	chk ("Covox: el DD sí", S->m_nCovoxValue == 0x40);
	S->SetCovox (FALSE);
	chk ("su Kempston: 0 sin el joystick", S->inPort (0x001F) == 0x00);

	// el menú y el «boot» del disco
	std::vector<u8> Prog;
	Line (Prog, 10, {0xF4, '3', '2', '7', '6', '8', NUM5 (32768), ',', '1', '2', '3', NUM5 (123)});	// POKE
	Line (Prog, 20, {0xE2});									// STOP
	std::vector<u8> TRD = MakeTRD (Prog);
	S->Reset ();
	chk ("el .TRD entra", S->m_Beta.Insert (0, TRD.data (), TRD.size ()) == 0);
	run (250);
	chk ("arranca en su menú (en la pantalla)", InkPixels (0, 23) > 300);
	press ({ENTER});
	run (500);
	chk ("«128 TR-DOS»: el «boot» del disco (POKE 32768,123)", S->peek8 (32768) == 123);
	S->m_Mem.Write (32768, 0);
	S->ResetToTRDOS ();
	run (500);
	chk ("reset a TR-DOS (al abrir un .TRD): también el «boot»", S->peek8 (32768) == 123);

	// Turbo+ (scorpturbo=): leer el 7FFD pone 7 MHz, leer el 1FFD 3,5 MHz;
	// el registro 14 del AY lee la paginación. Un bucle DI / INC HL / JR (18 T)
	auto Loops = [&] (void) -> unsigned
	{
		S->m_Mem.Write (0x8000, 0xF3); S->m_Mem.Write (0x8001, 0x23);
		S->m_Mem.Write (0x8002, 0x18); S->m_Mem.Write (0x8003, 0xFD);
		S->m_CPU.setRegPC (0x8000);
		run (1);
		S->m_CPU.setRegHL (0);
		run (1);
		return S->m_CPU.getRegHL ();
	};
	S->Reset ();
	run (5);
	unsigned nNormal = Loops ();
	S->inPort (0x7FFD);
	chk ("sin el Turbo+, leer el 7FFD no cambia nada", !S->IsCPUTurbo () && Loops () == nNormal && nNormal >= 3880 && nNormal <= 3883);
	S->SetScorpionTurbo (TRUE);
	S->inPort (0x7FFD);
	unsigned nFast = Loops ();
	// a 7 MHz, la vuelta (18 ciclos) espera 6 más (los dos M1 de la RAM y la
	// lectura del JR, por la lógica SC15.1): 24 ticks, 5824 vueltas
	chk ("Turbo+: leer el 7FFD, 7 MHz (con las esperas de la RAM, 24 ticks la vuelta)",
	     S->IsCPUTurbo () && nFast >= 5822 && nFast <= 5826);
	// Cada ciclo, en ticks de 7 MHz (medio t-state), desde un tick dado
	auto Ticks = [&] (int nT, int nHalf, std::function<void (void)> Cycle) -> int
	{
		S->m_nTstates = nT;
		S->m_nHalfT = nHalf;
		Cycle ();
		return 2 * (S->m_nTstates - nT) + S->m_nHalfT - nHalf;
	};
	auto M1 = [&] (u16 a) { return [=] { S->fetchOpcode (a); }; };
	auto Rd = [&] (u16 a) { return [=] { S->peek8 (a); }; };
	auto Wr = [&] (u16 a) { return [=] { S->poke8 (a, 0); }; };
	chk ("turbo, M1 de la RAM: 5, 7, 8 o 6 ticks según la fase (siempre espera)",
	     Ticks (1000, 0, M1 (0x8000)) == 5 && Ticks (1001, 0, M1 (0x8000)) == 7
	     && Ticks (1000, 1, M1 (0x8000)) == 8 && Ticks (1001, 1, M1 (0x8000)) == 6);
	chk ("turbo, M1 de la ROM: 4 ticks", Ticks (1001, 0, M1 (0x0000)) == 4 && Ticks (1000, 1, M1 (0x0000)) == 4);
	chk ("turbo, lectura de la RAM en el borde: 3 o 4 ticks",
	     Ticks (1000, 0, Rd (0x8000)) == 3 && Ticks (1001, 0, Rd (0x8000)) == 3 && Ticks (1000, 1, Rd (0x8000)) == 4);
	chk ("turbo, lectura de la RAM en el papel: 3 o 5 ticks (la mitad de huecos)",
	     Ticks (14336 + 10, 0, Rd (0x8000)) == 3 && Ticks (14336 + 11, 0, Rd (0x8000)) == 5);
	chk ("turbo, lectura de la ROM en el papel: 3 ticks", Ticks (14336 + 11, 0, Rd (0x0000)) == 3);
	chk ("turbo, escritura en el papel: espera como la lectura", Ticks (14336 + 11, 0, Wr (0x8000)) == 5 && Ticks (14336 + 11, 0, Wr (0x0000)) == 5);
	chk ("turbo, E/S: dos ticks más", Ticks (1000, 0, [] { S->inPort (0x00FE); }) == 6);
	S->inPort (0x1FFD);
	unsigned nBack = Loops ();
	chk ("leer el 1FFD, 3,5 MHz", !S->IsCPUTurbo () && nBack + 1 >= nNormal && nBack <= nNormal + 1);
	S->inPort (0x7FFD);
	S->Reset ();
	chk ("el reset vuelve a 3,5 MHz", !S->IsCPUTurbo ());
	Out (0x7FFD, 0x1D);
	Out (0x1FFD, 0x10);
	Out (0xFFFD, 14);
	chk ("Turbo+: el registro 14 del AY, la paginación", (S->inPort (0xFFFD) & 0x3F) == (0x0D | 0x10 | 0x20));
	S->SetScorpionTurbo (FALSE);
	chk ("sin él, no", (S->inPort (0xFFFD) & 0x3F) != (0x0D | 0x10 | 0x20));
	S->Reset ();

	// «Even M1» (lógica SC15.1 de la placa turbo): cada M1 de la RAM empieza
	// en t-state par
	auto Fetch = [&] (u16 nAddress, int nStart) -> int
	{
		S->m_nTstates = nStart;
		S->fetchOpcode (nAddress);
		return S->m_nTstates - nStart;
	};
	chk ("M1 de la RAM en t-state impar: 5 T; en par: 4", Fetch (0x8000, 1001) == 5 && Fetch (0x8000, 1000) == 4);
	chk ("M1 de la ROM en impar: 4 T", Fetch (0x0000, 1001) == 4);
	chk ("una lectura de datos de la RAM en impar: 3 T",
	     (S->m_nTstates = 1001, S->peek8 (0x8000), S->m_nTstates == 1004));
	Out (0x1FFD, 0x01);
	chk ("la RAM 0 en 0000 (bit 0 del 1FFD): también espera", Fetch (0x0000, 1001) == 5);
	Out (0x1FFD, 0x00);
	// Un bucle INC HL / LD A,n / JR (6 + 7 + 12 = 25 T): en la RAM, 26
	auto OddLoops = [&] (void) -> unsigned
	{
		S->m_Mem.Write (0x8000, 0xF3);
		S->m_Mem.Write (0x8001, 0x23); S->m_Mem.Write (0x8002, 0x3E); S->m_Mem.Write (0x8003, 0x00);
		S->m_Mem.Write (0x8004, 0x18); S->m_Mem.Write (0x8005, 0xFB);
		S->m_CPU.setRegPC (0x8000);
		run (1);
		S->m_CPU.setRegHL (0);
		run (1);
		return S->m_CPU.getRegHL ();
	};
	unsigned nOdd = OddLoops ();
	chk ("INC HL / LD A,n / JR en la RAM: 26 T la vuelta (69888 / 26)", nOdd >= 2686 && nOdd <= 2689);
	S->Reset ();
	run (250);

	// con la divMMC, 0x3D00-0x3DFF es suyo (como ZEsarUX): esxDOS atiende la
	// llamada del 48 BASIC del Scorpion a 0x3DFD y arranca
	std::vector<u8> ESX = ReadFile (ROMDIR "esxmmc.bin");
	S->SetDivMMCROM (ESX.data ());
	S->SetDivMMCEnabled (TRUE);
	chk ("con la divMMC, la NMI es suya (no el MAGIC)", !S->IsMagic ());
	S->Reset ();
	run (5);
	Out (0x7FFD, 0x10);
	Out (0x1FFD, 0x00);
	JumpTo3D ();
	S->m_CPU.execute ();
	S->m_CPU.execute ();
	chk ("con la divMMC, 0x3D2F: la divMMC, no TR-DOS", S->m_Div.IsPaged () && !S->IsTRDOSPaged ());
	S->SetDivMMCEnabled (FALSE);
	S->Reset ();
	run (250);

	// snapshots
	static u8 Buffer[SNAPSHOT_MAX_SIZE];
	Out (0x1FFD, 0x10);
	Out (0x7FFD, 0x15);
	S->m_Mem.m_RAM[13][0x100] = 0xA5;
	S->m_Mem.m_RAM[8][0x200] = 0x5A;
	unsigned nZ80 = S->SaveState (0, Buffer, sizeof Buffer);
	chk (".Z80: hardware 10", nZ80 > 0 && Buffer[34] == 10 && Buffer[30] == 55 && Buffer[86] == 0x10);
	CSpectrum *U = new CSpectrum (&kb, &tape);
	U->SetModelROM (ModelScorpion, ROM.data ());
	U->SetModel (Model48K);
	chk (".Z80: vuelve al Scorpion con sus 16 bancos y el 1FFD",
	     U->LoadState (Buffer, nZ80, "s.z80") == 0 && U->GetModel () == ModelScorpion
	     && U->m_Mem.GetPort1FFD () == 0x10 && U->m_Mem.GetPort7FFD () == 0x15
	     && U->m_Mem.m_RAM[13][0x100] == 0xA5 && U->m_Mem.m_RAM[8][0x200] == 0x5A);
	unsigned nSZX = S->SaveState (2, Buffer, sizeof Buffer);
	chk (".SZX: máquina 10", nSZX > 0 && Buffer[6] == 10);
	U->SetModel (Model48K);
	chk (".SZX: vuelve igual",
	     U->LoadState (Buffer, nSZX, "s.szx") == 0 && U->GetModel () == ModelScorpion
	     && U->m_Mem.GetPort1FFD () == 0x10 && U->m_Mem.m_RAM[13][0x100] == 0xA5 && U->m_Mem.m_RAM[8][0x200] == 0x5A);
	chk (".SNA: no (va en .SZX)", S->SaveState (1, Buffer, sizeof Buffer) == 0);

	// Desde el TC2068 (sin periféricos con su ROM): el Beta 128 vuelve a
	// conectarse y el Scorpion arranca igual que desde el 48K (José Luis:
	// del UK2086 al Scorpion se quedaba grabando en la ROM de 48K, ni con
	// reset). Lo mismo en el Pentagon
	std::vector<u8> TS = ReadFile (ROMDIR "ts2068.rom"), PE = ReadFile (ROMDIR "pentagon.rom");
	chk ("ts2068.rom y pentagon.rom", TS.size () == 0x6000 && PE.size () == 0x8000);
	if (TS.size () == 0x6000 && PE.size () == 0x8000)
	{
		CSpectrum *V = new CSpectrum (&kb, &tape);
		CSpectrum *W = new CSpectrum (&kb, &tape);
		for (CSpectrum *p : {V, W})
		{
			p->SetModelROM (ModelTC2068, TS.data ());
			p->SetModelROM (ModelScorpion, ROM.data ());
			p->SetModelROM (ModelPentagon, PE.data ());
		}
		V->SetModel (ModelTC2068);
		W->SetModel (Model48K);
		chk ("en el TC2068, sin Beta 128", !V->HasBeta128 ());
		V->SetModel (ModelScorpion);
		W->SetModel (ModelScorpion);
		chk ("del TC2068 al Scorpion: el Beta 128 conectado", V->HasBeta128 ());
		for (unsigned i = 0; i < 200; i++)
		{
			V->RunFrame (); V->GetAudio ()->ClearBuffer ();
			W->RunFrame (); W->GetAudio ()->ClearBuffer ();
		}
		chk ("del TC2068 al Scorpion: arranca como desde el 48K (no en la ROM de 48K)",
		     V->m_CPU.getRegPC () == W->m_CPU.getRegPC () && V->m_CPU.getRegSP () == W->m_CPU.getRegSP ()
		     && V->m_Mem.GetPort7FFD () == W->m_Mem.GetPort7FFD () && V->m_Mem.GetPort1FFD () == W->m_Mem.GetPort1FFD ()
		     && memcmp (V->m_Mem.Bank (5), W->m_Mem.Bank (5), 0x4000) == 0);
		std::vector<u8> TR = ReadFile (ROMDIR "trdos.rom");
		V->SetBeta128ROM (TR.size () == 0x4000 ? TR.data () : 0);
		V->SetModel (ModelTC2068);
		V->SetModel (ModelPentagon);
		chk ("del TC2068 al Pentagon (con trdos.rom): el Beta 128 conectado", TR.size () == 0x4000 && V->HasBeta128 ());
		delete V;
		delete W;
	}

	printf ("%s\n", fails ? "FALLOS" : "todo bien");
	return fails != 0;
}
