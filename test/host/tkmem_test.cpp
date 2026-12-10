// TKMEM-128 en el TK90X y el TK95 (tkmem=; «Funcionamento do TKMEM-128» de
// TK Fan, 2024):
//
//  - Sin ella, el 7FFD no hace nada en el TK; en el 48K, tampoco con ella.
//  - 8 bancos de 16 KB: el 0 en C000 tras el reset, el 2 siempre en 8000, y
//    C000 cambia con los bits 0-2 del 7FFD.
//  - 4000-7FFF es la RAM interna (la pantalla, sin contención en C000): lo
//    escrito ahí va también al banco 5; lo escrito en el banco 5 en C000 no
//    vuelve a la interna. El bit 3 no cambia la pantalla, salvo con la
//    «pantalla sombra» (tkshadow=, no original): entonces el banco 7.
//  - El puerto: A15 = 0, A1 = 0, A0 = 1 (0x7FFD y 0x0001 sí; 0xFFFD, 0x7FFF
//    no), solo de escritura; el bit 5 lo bloquea hasta el reset.
//  - Arranca el BASIC del TK con ella puesta.
//  - Snapshots: .z80 y .SNA no (va en .SZX); el .SZX vuelve al TK con la
//    TKMEM, el 7FFD, los 8 bancos y la RAM interna.
//
//   (con las mismas FLAGS y CORE que las demás pruebas de la Action)
//   g++ $FLAGS -o tkmem_test tkmem_test.cpp $CORE roms_host.S
#include "testutil.h"

// OUT (C),A en 0x8000 y un bucle en 0x8002
static void Out (u16 nPort, u8 nValue)
{
	S->m_Mem.Write (0x8000, 0xED); S->m_Mem.Write (0x8001, 0x79);	// OUT (C),A
	S->m_Mem.Write (0x8002, 0x18); S->m_Mem.Write (0x8003, 0xFE);
	S->m_CPU.setRegBC (nPort);
	S->m_CPU.setRegA (nValue);
	S->m_CPU.setRegPC (0x8000);
	S->m_CPU.execute ();
}

int main (void)
{
	S = new CSpectrum (&kb, &tape);
	static std::vector<u8> RTK90X = ReadFile (ROMDIR "tk90x-v3-es.rom"), RTK95 = ReadFile (ROMDIR "tk95-es.rom");
	S->SetModelROM (ModelTK90X, RTK90X.data ());
	S->SetModelROM (ModelTK95, RTK95.data ());

	S->SetModel (ModelTK90X);
	S->Reset ();
	run (5);
	S->poke8 (0xC000, 0x11);
	Out (0x7FFD, 0x01);
	chk ("sin la TKMEM, el 7FFD no hace nada", !S->IsTKMEMActive () && S->peek8 (0xC000) == 0x11);

	S->SetTKMEM (TRUE);
	chk ("con ella, en el TK90X (y reset: el banco 0)", S->IsTKMEMActive () && S->GetTKMEM ()
	     && S->m_Mem.GetPort7FFD () == 0 && S->m_Mem.ReadPage (3) == S->m_Mem.Bank (0));
	run (100);
	chk ("arranca el BASIC del TK", InkPixels (0, 23) > 100 && S->m_CPU.getRegPC () >= 0x0000);

	S->poke8 (0xC000, 0xAA);
	Out (0x7FFD, 0x01);
	bool b1 = S->peek8 (0xC000) != 0xAA;
	S->poke8 (0xC000, 0x55);
	Out (0x7FFD, 0x00);
	chk ("bancos en C000: el 1 y el 0 guardan lo suyo", b1 && S->peek8 (0xC000) == 0xAA);
	Out (0x7FFD, 0x01);
	chk ("y el 1 lo suyo", S->peek8 (0xC000) == 0x55);

	S->poke8 (0x9000, 0x42);
	Out (0x7FFD, 0x02);
	chk ("8000 es el banco 2 (en C000 se ve lo mismo)", S->peek8 (0xD000) == 0x42);

	S->poke8 (0x4100, 0x77);
	Out (0x7FFD, 0x05);
	chk ("lo escrito en 4000-7FFF va también al banco 5", S->peek8 (0xC100) == 0x77);
	S->poke8 (0xC100, 0x99);
	chk ("lo escrito en el banco 5 en C000 no vuelve a la interna", S->peek8 (0x4100) == 0x77 && S->peek8 (0xC100) == 0x99);

	const u8 *pScreen = S->m_ULA.GetScreenPage ();
	Out (0x7FFD, 0x0D);
	chk ("la pantalla es la RAM interna y el bit 3 no la cambia",
	     pScreen == S->m_Mem.Bank (TKMEM_LOW_BANK) && S->m_ULA.GetScreenPage () == pScreen);
	S->SetTKShadow (TRUE);
	chk ("con la pantalla sombra (no original), el bit 3 pone el banco 7 de fuera",
	     S->m_ULA.GetScreenPage () == S->m_Mem.Bank (7));
	Out (0x7FFD, 0x05);
	chk ("y sin el bit 3, otra vez la RAM interna", S->m_ULA.GetScreenPage () == pScreen);
	Out (0x7FFD, 0x0F);
	S->poke8 (0xC000, 0x5A);
	chk ("lo escrito en el banco 7 en C000 se ve", S->m_ULA.GetScreenPage ()[0] == 0x5A);
	S->SetTKShadow (FALSE);
	chk ("quitada, la RAM interna aunque esté el bit 3", S->m_ULA.GetScreenPage () == pScreen);
	Out (0x7FFD, 0x0D);
	chk ("C000 (el banco 5 de fuera) sin contención; 4000 con ella",
	     !S->m_Mem.IsContendedAddr (0xC000) && S->m_Mem.IsContendedAddr (0x4000));

	Out (0x0001, 0x03);
	chk ("el puerto 0x0001 (A15 = 0, A1 = 0, A0 = 1) también", S->m_Mem.GetPort7FFD () == 0x03);
	Out (0xFFFD, 0x04);
	Out (0x7FFF, 0x04);
	chk ("0xFFFD (A15 = 1) y 0x7FFF (A1 = 1), no", S->m_Mem.GetPort7FFD () == 0x03);
	S->inPort (0x7FFD);
	chk ("leerlo no cambia nada", S->m_Mem.GetPort7FFD () == 0x03);

	Out (0x7FFD, 0x21);
	Out (0x7FFD, 0x02);
	chk ("el bit 5 bloquea el puerto", S->m_Mem.GetPort7FFD () == 0x21 && S->m_Mem.ReadPage (3) == S->m_Mem.Bank (1));
	S->Reset ();
	Out (0x7FFD, 0x02);
	chk ("el reset lo desbloquea", S->m_Mem.GetPort7FFD () == 0x02);

	// snapshots
	static u8 Buffer[0x40000];
	chk (".z80 y .SNA no (va en .SZX)", S->SaveState (0, Buffer, sizeof Buffer) == 0
						&& S->SaveState (1, Buffer, sizeof Buffer) == 0);
	run (50);
	Out (0x7FFD, 0x05);
	S->poke8 (0x4200, 0x31);		// interna y banco 5
	S->poke8 (0xC200, 0x32);		// solo el banco 5
	Out (0x7FFD, 0x06);
	S->poke8 (0xC300, 0x36);
	unsigned nSize = S->SaveState (2, Buffer, sizeof Buffer);
	chk (".SZX", nSize > 9 * 0x4000);
	S->SetTKMEM (FALSE);
	S->SetModel (Model48K);
	S->Reset ();
	const char *pErr = S->LoadState (Buffer, nSize, "t.szx");
	chk ("el .SZX vuelve al TK90X con la TKMEM y el 7FFD",
	     pErr == 0 && S->GetModel () == ModelTK90X && S->IsTKMEMActive () && S->GetTKMEM ()
	     && S->m_Mem.GetPort7FFD () == 0x06 && S->peek8 (0xC300) == 0x36);
	Out (0x7FFD, 0x05);
	chk ("y la RAM interna y el banco 5, cada uno lo suyo",
	     S->peek8 (0x4200) == 0x31 && S->peek8 (0xC200) == 0x32);

	S->SetModel (ModelTK95);
	S->Reset ();
	Out (0x7FFD, 0x03);
	chk ("también en el TK95", S->IsTKMEMActive () && S->m_Mem.ReadPage (3) == S->m_Mem.Bank (3));
	S->SetModel (Model48K);
	S->Reset ();
	Out (0x7FFD, 0x03);
	chk ("en el 48K, no", !S->IsTKMEMActive () && S->m_Mem.ReadPage (3) == S->m_Mem.Bank (0));
	S->SetModel (ModelTK90X);
	S->SetTKMEM (FALSE);
	chk ("y quitándola, el TK vuelve a ser de 48K", !S->IsTKMEMActive () && S->m_Mem.ReadPage (1) == S->m_Mem.Bank (5));

	printf (fails ? "%d FALLOS\n" : "todo bien\n", fails);
	return fails ? 1 : 0;
}
