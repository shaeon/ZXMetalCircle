//
// midiout.h
//
// MIDI Out del 128K: el bit 2 del puerto A del AY (registro 14) es la línea
// MIDI del conector RS232/MIDI. La ROM (PLAY) y los programas mandan cada
// byte en serie por programa («bit-banged»), a 31250 baudios, 8N1: un bit de
// arranque a 0, los 8 de datos (primero el bit 0) y uno de parada a 1, con la
// línea a 1 en reposo. CMIDIOut hace de receptor: recibe cada cambio de la
// línea con su t-state y saca los bytes, mirando cada bit en su mitad
//
#ifndef _midiout_h
#define _midiout_h

#include <circle/types.h>

#define MIDI_BAUD		31250
#define MIDI_OUT_BUFFER		256		// bytes sin recoger (potencia de 2)

class CMIDIOut
{
public:
	CMIDIOut (void);

	// El reloj de la CPU (Hz), para el tiempo de un bit
	void SetClock (unsigned nClockHz);
	// La línea en reposo (a 1) y sin bytes pendientes
	void Reset (void);

	// La línea pasa a valer bLevel en el t-state absoluto nTstate (los cambios,
	// en orden; repetir el mismo valor no hace nada)
	void SetLine (u64 nTstate, boolean bLevel);
	// Mira los bits que caen antes de nTstate (al final de cada cuadro, para
	// que el último byte no espere al siguiente cambio)
	void Flush (u64 nTstate);

	// Los bytes recibidos, hasta nMax; devuelve cuántos
	unsigned Read (u8 *pBuffer, unsigned nMax);
	unsigned GetErrors (void) const		{ return m_nErrors; }

private:
	void Process (u64 nTime256);
	void Put (u8 nByte);

private:
	u64 m_nPeriod256;	// un bit, en 1/256 de t-state
	boolean m_bLevel;
	enum TState { StateIdle, StateReceiving, StateWaitHigh } m_State;
	u64 m_nStart256;	// la bajada del bit de arranque
	unsigned m_nBit;	// 0-7 los datos, 8 el de parada
	u8 m_nByte;
	unsigned m_nErrors;	// bytes sin bit de parada

	u8 m_Buffer[MIDI_OUT_BUFFER];
	unsigned m_nIn, m_nOut;
};

// Para el USB (CUSBMIDIDevice::SendPlainMIDI quiere mensajes enteros, cada uno
// con su byte de estado): junta los bytes en mensajes completos, pone el
// estado que falta con «running status» y guarda un SysEx hasta su F7
#define MIDI_SYSEX_MAX		256

class CMIDIMessages
{
public:
	CMIDIMessages (void)			{ Reset (); }
	void Reset (void)			{ m_nStatus = 0; m_nLength = 0; m_nNeed = 0; m_bSysEx = FALSE; }

	// Un byte más; si con él hay un mensaje completo, lo deja en pMessage
	// (MIDI_SYSEX_MAX bytes como mucho) y devuelve su longitud (0: aún no)
	unsigned Feed (u8 nByte, u8 *pMessage);

private:
	u8 m_nStatus;		// el último estado de canal (para el running status)
	u8 m_Message[MIDI_SYSEX_MAX];
	unsigned m_nLength;
	unsigned m_nNeed;	// bytes de datos que faltan
	boolean m_bSysEx;
};

#endif
