// MIDI Out del 128K (midi=; midiout.h): el bit 2 del puerto A del AY, en serie
// a 31250 baudios, 8N1.
//
//  - El receptor (CMIDIOut): un byte con sus bits a 113,5 t-states (el reloj
//    del 128K), dos seguidos, uno sin bit de parada (se tira) y la línea
//    quieta sin bytes.
//  - El de verdad: en el 128K, PLAY "Y1c" del BASIC 128 manda por MIDI el
//    Note On del canal 1 (0x90) y luego su Note Off.
//  - Sin la opción, nada.
//  - CMIDIMessages (para el USB): mensajes enteros, con el running status
//    puesto, el tiempo real suelto, un SysEx hasta su F7 y datos sin estado
//    tirados.
//
//   (con las mismas FLAGS y CORE que las demás pruebas de la Action)
//   g++ $FLAGS -o midiout_test midiout_test.cpp $CORE roms_host.S
#include "testutil.h"
#include <vector>

// Un byte a la línea desde el t-state nT (en 1/256 para los medios t-states)
static u64 SendByte (CMIDIOut &M, u64 nT256, u8 nByte, bool bStop = true)
{
	const u64 P = 3546900ULL * 256 / 31250;
	M.SetLine (nT256 / 256, false);			// arranque
	for (unsigned i = 0; i < 8; i++)
	{
		M.SetLine ((nT256 + P * (i + 1)) / 256, (nByte >> i) & 1);
	}
	M.SetLine ((nT256 + P * 9) / 256, bStop);	// parada
	return nT256 + P * 10;
}

static void Type128 (const char *p)
{
	for (; *p; p++)
	{
		if (*p == '"')
		{
			press ({SS, key ('p')});
		}
		else if (*p >= 'A' && *p <= 'Z')
		{
			press ({CS, key (*p - 'A' + 'a')});
		}
		else
		{
			press ({key (*p)});
		}
	}
}

int main (void)
{
	// el receptor solo
	CMIDIOut M;
	M.SetClock (3546900);
	u8 b[16];
	u64 t = SendByte (M, 1000 * 256, 0x90);
	M.Flush (t / 256 + 200);
	unsigned n = M.Read (b, sizeof b);
	chk ("un byte (0x90)", n == 1 && b[0] == 0x90);
	t = SendByte (M, t, 0x3C);
	t = SendByte (M, t, 0x7F);
	M.Flush (t / 256 + 200);
	n = M.Read (b, sizeof b);
	chk ("dos seguidos (0x3C 0x7F)", n == 2 && b[0] == 0x3C && b[1] == 0x7F);
	t = SendByte (M, t, 0x55, false);
	M.Flush (t / 256 + 200);
	chk ("sin bit de parada: se tira", M.Read (b, sizeof b) == 0 && M.GetErrors () == 1);
	M.SetLine (t / 256 + 300, true);
	t = SendByte (M, (t / 256 + 400) * 256, 0xA5);
	M.Flush (t / 256 + 200);
	n = M.Read (b, sizeof b);
	chk ("y luego sigue (0xA5)", n == 1 && b[0] == 0xA5);
	M.Flush (t / 256 + 100000);
	chk ("la línea quieta no da bytes", M.Read (b, sizeof b) == 0);

	// los mensajes para el USB
	{
		CMIDIMessages Msg;
		u8 m[MIDI_SYSEX_MAX];
		std::vector<std::vector<u8>> Out;
		auto Feed = [&] (std::initializer_list<int> Bytes)
		{
			for (int x : Bytes)
			{
				unsigned k = Msg.Feed ((u8) x, m);
				if (k) Out.push_back (std::vector<u8> (m, m + k));
			}
		};
		Feed ({0x90, 0x3C, 0x78, 0x3E, 0x60});		// el segundo, con running status
		chk ("Note On y otro con running status",
		     Out.size () == 2 && Out[0] == std::vector<u8> ({0x90, 0x3C, 0x78}) && Out[1] == std::vector<u8> ({0x90, 0x3E, 0x60}));
		Out.clear ();
		Feed ({0xC1, 0x05, 0x90, 0x40, 0xF8, 0x50});	// tiempo real en medio
		chk ("Program Change (1 dato) y el tiempo real suelto, en medio de otro",
		     Out.size () == 3 && Out[0] == std::vector<u8> ({0xC1, 0x05}) && Out[1] == std::vector<u8> ({0xF8})
		     && Out[2] == std::vector<u8> ({0x90, 0x40, 0x50}));
		Out.clear ();
		Feed ({0xF0, 0x7E, 0x7F, 0x09, 0x01, 0xF7, 0x45});
		chk ("SysEx hasta su F7, y luego un dato sin estado se tira",
		     Out.size () == 1 && Out[0] == std::vector<u8> ({0xF0, 0x7E, 0x7F, 0x09, 0x01, 0xF7}));
	}

	// el de verdad: PLAY del BASIC 128
	S = new CSpectrum (&kb, &tape);
	S->SetModel (Model128K);
	S->SetMIDIOut (TRUE);
	S->Reset ();
	run (150);
	press ({CS, key ('6')});	// abajo: 128 BASIC
	press ({ENTER});
	run (60);
	Type128 ("play \"Y1c\"");
	press ({ENTER});
	run (150);
	u8 Got[64];
	n = S->ReadMIDI (Got, sizeof Got);
	printf ("MIDI:");
	for (unsigned i = 0; i < n; i++) printf (" %02X", Got[i]);
	printf ("\n");
	bool bOn = false, bOff = false;
	for (unsigned i = 0; i + 2 < n; i++)
	{
		if (Got[i] == 0x90 && Got[i + 2] != 0) bOn = true;
		if ((Got[i] == 0x80) || (Got[i] == 0x90 && Got[i + 2] == 0 && bOn)) bOff = true;
	}
	chk ("PLAY \"Y1c\": Note On en el canal 1 (0x90)", bOn);
	chk ("y su Note Off", bOff);

	// sin la opción, nada
	S->SetMIDIOut (FALSE);
	press ({ENTER});		// otra vez el PLAY (la última línea)
	run (150);
	chk ("sin la opción, nada", S->ReadMIDI (Got, sizeof Got) == 0);

	printf (fails ? "%d FALLOS\n" : "todo bien\n", fails);
	return fails ? 1 : 0;
}
