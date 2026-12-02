// CMemory en trozos de 8 KB: cada página de 16 KB son dos trozos seguidos
// (también las de los periféricos, MapSlot), y un trozo se puede cambiar
// solo (MapChunk, para la paginación de los Timex), con su contención.
//
//   (con las mismas FLAGS y CORE que las demás pruebas de la Action)
//   g++ $FLAGS -o memchunk_test memchunk_test.cpp $CORE roms_host.S
#include "testutil.h"

int main (void)
{
	S = new CSpectrum (&kb, &tape);
	S->SetModel (Model128K);
	CMemory &M = S->m_Mem;

	// 128K: página 7 arriba (OUT 7FFD,7)
	S->outPort (0x7FFD, 0x07);
	M.Bank (7)[0x0000] = 0x11;
	M.Bank (7)[0x2000] = 0x22;
	M.Bank (7)[0x3FFF] = 0x33;
	chk ("128K: los dos trozos de la página 7, en C000 y E000",
	     M.Read (0xC000) == 0x11 && M.Read (0xE000) == 0x22 && M.Read (0xFFFF) == 0x33);
	M.Write (0xE001, 0x44);
	chk ("escribir en E001 va a la página 7 (0x2001)", M.Bank (7)[0x2001] == 0x44);
	chk ("contención del 128K por trozo: 4000-7FFF y la página 7 sí, la ROM no",
	     M.IsContendedAddr (0x4000) && M.IsContendedAddr (0x7FFF) && M.IsContendedAddr (0xE000)
	     && !M.IsContendedAddr (0x0000) && !M.IsContendedAddr (0x8000));

	// Un periférico tapa la ROM (MapSlot): los dos trozos
	static u8 Page[0x4000];
	Page[0x0000] = 0x55;
	Page[0x2000] = 0x66;
	M.MapSlot (0, Page, M.GetROMSink ());
	chk ("MapSlot (0): 0000 y 2000 del periférico", M.Read (0x0000) == 0x55 && M.Read (0x2000) == 0x66);
	M.UpdatePaging ();
	chk ("UpdatePaging: vuelve la ROM", M.Read (0x0000) == M.ReadPage (0)[0]);

	// Un trozo solo (MapChunk): 6000-7FFF con otra memoria, sin contención
	static u8 Chunk[0x2000];
	Chunk[0x0000] = 0x77;
	M.MapChunk (3, Chunk, Chunk, FALSE);
	chk ("MapChunk (3): 6000 del trozo nuevo, 4000 sigue en la página 5",
	     M.Read (0x6000) == 0x77 && M.Read (0x4000) == M.Bank (5)[0]);
	M.Write (0x7FFF, 0x88);
	chk ("escribir en 7FFF va al trozo nuevo", Chunk[0x1FFF] == 0x88);
	chk ("contención por trozo: 4000 sí, 6000 no", M.IsContendedAddr (0x4000) && !M.IsContendedAddr (0x6000));
	M.UpdatePaging ();
	chk ("UpdatePaging: 6000 vuelve a la página 5", M.Read (0x6000) == M.Bank (5)[0x2000] && M.IsContendedAddr (0x6000));

	printf (fails == 0 ? "todo OK\n" : "%d FALLOS\n", fails);
	return fails != 0;
}
