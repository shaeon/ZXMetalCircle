// Beta 128 del Pentagon (fase P1 de guia-pentagon.md), con roms/pentagon.rom y
// roms/trdos.rom (TR-DOS 5.04T):
//
//  - TR-DOS entra al leer una instrucción en 0x3D00-0x3DFF con la ROM del
//    BASIC de 48K, y sale en 0x4000 o más; sus puertos solo con él paginado.
//  - El reset a TR-DOS (como al abrir un .TRD) arranca el «boot» del disco.
//  - Lo que graba TR-DOS (SAVE) queda en la imagen y la marca como cambiada.
//  - Un .SCL se convierte a .TRD (y es de solo lectura); un disco nuevo sale
//    formateado.
//
//   (con las mismas FLAGS y CORE que las demás pruebas de la Action)
//   g++ $FLAGS -o beta128_test beta128_test.cpp $CORE roms_host.S
#include "testutil.h"
#include "snapshot.h"
#include <string.h>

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

// Un número en el programa: los dígitos y su forma de 5 bytes (entero corto)
#define NUM5(n)	0x0E, 0, 0, (u8) ((n) & 0xFF), (u8) ((n) >> 8), 0

// Un .TRD de 80 pistas y dos caras con el programa "boot"
static std::vector<u8> MakeTRD (const std::vector<u8> &Prog)
{
	std::vector<u8> TRD (80 * 2 * 4096, 0);
	unsigned nLen = Prog.size ();
	unsigned nSectors = (nLen + 4 + 255) / 256;
	u8 *e = &TRD[0];
	memcpy (e, "boot    B", 9);
	e[9] = nLen & 0xFF;  e[10] = nLen >> 8;		// programa + variables
	e[11] = nLen & 0xFF; e[12] = nLen >> 8;		// programa
	e[13] = nSectors;
	e[14] = 0; e[15] = 1;				// sector 0 de la pista 1
	memcpy (&TRD[4096], Prog.data (), nLen);
	u8 *pAuto = &TRD[4096 + nLen];			// autoarranque en la línea 10
	pAuto[0] = 0x80; pAuto[1] = 0xAA; pAuto[2] = 10; pAuto[3] = 0;
	CBeta128::MakeDiskInfo (&TRD[0], 1, 16 + nSectors, "PRUEBA");
	return TRD;
}

// ¿Está el fichero en el catálogo? (nombre de 8 y tipo)
static bool InCatalog (const u8 *pImage, const char *pName, char Type)
{
	for (unsigned i = 0; i < 128; i++)
	{
		const u8 *e = pImage + i * 16;
		if (e[0] == 0) break;
		if (memcmp (e, pName, 8) == 0 && e[8] == (u8) Type) return true;
	}
	return false;
}

int main (void)
{
	S = new CSpectrum (&kb, &tape);
	std::vector<u8> ROM = ReadFile (ROMDIR "pentagon.rom");
	std::vector<u8> TRDOS = ReadFile (ROMDIR "trdos.rom");
	chk ("pentagon.rom de 32 KB y trdos.rom de 16 KB", ROM.size () == 0x8000 && TRDOS.size () == 0x4000);
	if (ROM.size () != 0x8000 || TRDOS.size () != 0x4000) return 1;
	S->SetModelROM (ModelPentagon, ROM.data ());

	// sin la ROM de TR-DOS no hay Beta 128; con ella, solo en el Pentagon
	S->SetModel (ModelPentagon);
	chk ("sin trdos.rom, sin Beta 128", !S->HasBeta128 ());
	S->SetBeta128ROM (TRDOS.data ());
	chk ("con trdos.rom, el Pentagon lleva el Beta 128", S->HasBeta128 ());
	S->SetModel (Model128K);
	chk ("el 128K no lo lleva", !S->HasBeta128 ());
	S->SetModel (ModelPentagon);

	// los puertos no responden sin TR-DOS paginado (0x1F: Kempston)
	S->Reset ();
	run (50);
	chk ("arranca sin TR-DOS paginado", !S->IsTRDOSPaged ());
	chk ("0x1F sin TR-DOS no es del Beta", !S->m_Beta.IsPort (0x1F));

	// paginación: con la ROM 1, una instrucción en 0x3D00 la pagina...
	S->outPort (0x7FFD, 0x10);
	S->m_CPU.setRegPC (0x3D2F);		// (RET en TR-DOS 5.04T: no importa)
	S->breakpoint (0x3D2F, S->peek8 (0x3D2F));
	chk ("0x3D2F con la ROM 1: TR-DOS paginado", S->IsTRDOSPaged ());
	chk ("se ve la ROM de TR-DOS", S->peek8 (0x0000) == TRDOS[0] && S->peek8 (0x3D2F) == TRDOS[0x3D2F]);
	chk ("con TR-DOS, 0x1F/0x3F/0x5F/0x7F/0xFF son del Beta",
	     S->m_Beta.IsPort (0x1F) && S->m_Beta.IsPort (0x3F) && S->m_Beta.IsPort (0x5F)
	     && S->m_Beta.IsPort (0x7F) && S->m_Beta.IsPort (0xFF) && !S->m_Beta.IsPort (0xFE)
	     && !S->m_Beta.IsPort (0x7FFD) && !S->m_Beta.IsPort (0xFFFD));
	// snapshots: TR-DOS paginado en el .SZX (bloque B128) y el .SNA
	static u8 Buffer[SNAPSHOT_MAX_SIZE];
	for (unsigned nFormat = 1; nFormat <= 2; nFormat++)
	{
		unsigned nSnap = S->SaveState (nFormat, Buffer, sizeof Buffer);
		S->Reset ();
		const char *pError = S->LoadState (Buffer, nSnap, nFormat == 1 ? "x.sna" : "x.szx");
		chk (nFormat == 1 ? ".SNA: vuelve con TR-DOS paginado" : ".SZX: vuelve con TR-DOS paginado",
		     pError == 0 && S->GetModel () == ModelPentagon && S->IsTRDOSPaged ()
		     && S->peek8 (0x0000) == TRDOS[0]);
	}
	if (true)
	{
		unsigned nSnap = S->SaveState (2, Buffer, sizeof Buffer);
		bool bB128 = false;
		for (unsigned i = 0; i + 4 < nSnap; i++) bB128 = bB128 || memcmp (Buffer + i, "B128", 4) == 0;
		chk (".SZX: lleva el bloque B128", bB128);
	}

	// ... y una en 0x4000 o más la despagina
	S->breakpoint (0x8000, 0);
	chk ("0x8000: TR-DOS fuera", !S->IsTRDOSPaged () && S->peek8 (0x0000) == ROM[0x4000]);
	for (unsigned nFormat = 1; nFormat <= 2; nFormat++)
	{
		unsigned nSnap = S->SaveState (nFormat, Buffer, sizeof Buffer);
		S->m_Beta.Page ();
		S->LoadState (Buffer, nSnap, nFormat == 1 ? "x.sna" : "x.szx");
		chk (nFormat == 1 ? ".SNA: sin TR-DOS, vuelve sin él" : ".SZX: sin TR-DOS, vuelve sin él", !S->IsTRDOSPaged ());
	}
	// con la ROM 0 (el menú del Pentagon) no entra
	S->outPort (0x7FFD, 0x00);
	S->breakpoint (0x3D00, S->peek8 (0x3D00));
	chk ("0x3D00 con la ROM 0: no entra", !S->IsTRDOSPaged ());

	// reset a TR-DOS sin disco: su mensaje en la pantalla
	S->ResetToTRDOS ();
	run (100);
	chk ("reset a TR-DOS: algo en la pantalla", InkPixels (0, 23) > 200);

	// el «boot» del disco: POKE 32768,123 y graba con TR-DOS 10 bytes como "x"
	// (detrás del REM no hay números de 5 bytes: el BASIC no los pone ahí)
	std::vector<u8> Prog;
	Line (Prog, 10, {0xF4, '3', '2', '7', '6', '8', NUM5 (32768), ',', '1', '2', '3', NUM5 (123)});	// POKE
	Line (Prog, 20, {0xF9, 0xC0, '1', '5', '6', '1', '9', NUM5 (15619), ':', 0xEA,			// RANDOMIZE USR 15619: REM
			 ':', 0xF8, '"', 'x', '"', 0xAF, '3', '2', '7', '6', '8', ',', '1', '0'});	// : SAVE "x" CODE 32768,10
	Line (Prog, 30, {0xE2});										// STOP
	std::vector<u8> TRD = MakeTRD (Prog);
	chk ("el .TRD entra", S->m_Beta.Insert (0, TRD.data (), TRD.size ()) == 0);
	chk ("recién puesto, sin cambios", !S->m_Beta.IsModified (0));
	S->poke8 (32768, 0);
	S->ResetToTRDOS ();
	run (600);
	chk ("el «boot» se ha ejecutado (POKE 32768,123)", S->peek8 (32768) == 123);
	unsigned nSize = 0;
	const u8 *pImage = S->m_Beta.GetImage (0, &nSize);
	chk ("SAVE de TR-DOS: \"x\" en el catálogo", pImage != 0 && InCatalog (pImage, "x       ", 'C'));
	chk ("y el disco, marcado como cambiado", S->m_Beta.IsModified (0));
	chk ("la imagen sigue de 640 KB", nSize == 80 * 2 * 4096);
	if (pImage != 0)
	{
		// el fichero: tras el boot, con sus 10 bytes (el primero, 123)
		const u8 *e = pImage + 16;
		unsigned nOffset = (e[15] * 16 + e[14]) * 256;
		chk ("y sus datos en la imagen", e[13] == 1 && pImage[nOffset] == 123);
	}

	// .TRD corto (solo lo usado): se completa a cero
	std::vector<u8> Short (TRD.begin (), TRD.begin () + 4096 * 2);
	chk ("un .TRD corto entra en B:", S->m_Beta.Insert (1, Short.data (), Short.size ()) == 0);
	S->m_Beta.GetImage (1, &nSize);
	chk ("y queda de 640 KB", nSize == 80 * 2 * 4096);
	std::vector<u8> Bad (TRD);
	Bad[0x8E3] = 0x33;
	chk ("un tipo de disco desconocido no entra", S->m_Beta.Insert (1, Bad.data (), Bad.size ()) != 0);

	// .SCL: cabecera, el boot y sus datos
	std::vector<u8> SCL;
	for (const char *p = "SINCLAIR"; *p; p++) SCL.push_back (*p);
	SCL.push_back (1);
	for (unsigned i = 0; i < 14; i++) SCL.push_back (TRD[i]);
	unsigned nBytes = TRD[13] * 256;
	SCL.insert (SCL.end (), TRD.begin () + 4096, TRD.begin () + 4096 + nBytes);
	for (int i = 0; i < 4; i++) SCL.push_back (0);	// (la suma del final)
	chk ("el .SCL entra en A:", S->m_Beta.Insert (0, SCL.data (), SCL.size ()) == 0);
	pImage = S->m_Beta.GetImage (0, &nSize);
	chk ("convertido: el boot en el catálogo, en la pista 1",
	     pImage != 0 && InCatalog (pImage, "boot    ", 'B') && pImage[14] == 0 && pImage[15] == 1
	     && memcmp (pImage + 4096, Prog.data (), Prog.size ()) == 0);
	chk ("y la información del disco (tipo 0x16, 1 fichero)", pImage[0x8E3] == 0x16 && pImage[0x8E4] == 1
	     && pImage[0x8E7] == 0x10);
	chk ("de solo lectura", S->m_Beta.IsSCL (0));
	S->poke8 (32768, 0);
	S->ResetToTRDOS ();
	run (600);
	chk ("arranca el «boot» del .SCL", S->peek8 (32768) == 123);
	chk ("el SAVE no lo cambia (protegido)", !S->m_Beta.IsModified (0) && !InCatalog (pImage, "x       ", 'C'));

	// disco nuevo: formateado, vacío y para grabar
	chk ("disco nuevo en A:", S->m_Beta.InsertBlank (0));
	pImage = S->m_Beta.GetImage (0, &nSize);
	chk ("formateado: 0 ficheros, 2544 sectores libres",
	     pImage[0x8E3] == 0x16 && pImage[0x8E4] == 0 && pImage[0x8E5] + pImage[0x8E6] * 256 == 2544
	     && pImage[0x8E1] == 0 && pImage[0x8E2] == 1);

	// sin disco, un reset normal va al menú del Pentagon (ROM 0)
	S->m_Beta.Eject (0);
	S->m_Beta.Eject (1);
	S->Reset ();
	run (20);
	chk ("reset normal: el menú, sin TR-DOS", !S->IsTRDOSPaged () && S->peek8 (0x0000) == ROM[0]);

	printf ("%s\n", fails ? "HAY FALLOS" : "todo bien");
	return fails ? 1 : 0;
}
