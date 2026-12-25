//
// wd1772.h - El controlador de disquetes WD1772 (el VL1772-02 del SAM Coupé),
// con su unidad
//
// Trabaja byte a byte sobre la pista en bruto (rawfloppy.h), con los tiempos
// del disco girando: 300 rpm, 32 us por byte. Va por detrás del Z80 y se pone
// al día (Sync) en cada acceso a sus puertos y al final del cuadro.
//
// Órdenes: las once, con el arranque del motor (6 vueltas), los pasos de la
// cabeza (6, 12, 2 o 3 ms), los 15 ms de asentarse, la comprobación de la
// pista, los sectores seguidos, las marcas de borrado, los CRC, el dato
// perdido si el programa no llega y el formateo de pistas enteras. Sin
// disquete no hay agujero de índice: lo que espere a que gire no acaba.
//
// Según la hoja de datos del WD1770/1772.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _zx_wd1772_h
#define _zx_wd1772_h

#include <circle/types.h>
#include "rawfloppy.h"

class CWD1772
{
public:
	CWD1772 (unsigned nClock);		// los t-states por segundo

	void Reset (void);

	// El disquete de la unidad (0: ninguno). Es de quien llama
	void SetDisk (CRawFloppy *pDisk, u64 nTstates);

	// Registros: 0 orden/estado, 1 pista, 2 sector, 3 datos
	u8 Read (unsigned nReg, u64 nTstates);
	void Write (unsigned nReg, u8 nValue, u64 nTstates);
	void SetSide (unsigned nSide, u64 nTstates);
	void Sync (u64 nTstates);

	boolean IsMotorOn (void) const		{ return m_bMotor; }
	boolean IsBusy (void) const		{ return m_bBusy; }
	u64 GetLastUse (void) const		{ return m_nLastUse; }	// 0: nunca

	// Los registros y la cabeza, para los snapshots: parado, sin una orden a
	// medias. RestoreState apaga el motor
	struct TSavedState
	{
		u8 nTrack, nSector, nData;
		u8 nErrors;		// los bits de error del estado
		boolean bTypeI, bStepIn;
		u8 nCyl, nSide;		// dónde está la cabeza
	};
	void SaveState (TSavedState *pState) const;
	void RestoreState (const TSavedState &rState);

	// Para el depurador
	u8 GetTrackRegister (void) const	{ return m_nTrack; }
	u8 GetSectorRegister (void) const	{ return m_nSector; }
	unsigned GetHeadCylinder (void) const	{ return m_nCyl; }

private:
	enum TState
	{
		StateIdle,
		StateSpinUp,		// esperando seis índices
		StateStart,		// (el retardo de 15 ms) y a empezar
		StateStep,		// después de un paso
		StateSettle,		// después del último
		StateWriteTrackWait,	// formatear: a que llegue el primer dato
		StateWaitIndex,		// leer o grabar una pista: al índice
		// byte a byte:
		StateFindID,
		StateReadID,
		StateFindData,
		StateReadData,
		StateReadCRC,
		StateWriteSector,
		StateWriteTrack,
		StateReadTrack
	};

	void Command (u8 nCommand);
	void Begin (void);			// con el motor ya en marcha
	void Event (void);
	void NextStep (void);			// tipo I
	void EndSteps (void);
	void FindID (void);
	void IDRead (void);
	void DataByte (u8 nByte);		// uno para el programa
	void ByteEvent (void);
	void WriteSectorByte (void);
	void WriteTrackByte (void);
	void LoadTrackByte (void);
	void End (void);

	unsigned TrackLength (void) const;
	void ScheduleByte (void);		// el byte que pasa ahora: cuándo acaba
	u64 NextIndex (u64 nTime) const		{ return (nTime / m_nRevolution + 1) * m_nRevolution; }
	u64 Milliseconds (unsigned n) const	{ return (u64) m_nClock * n / 1000; }
	void PutByte (u8 nByte, boolean bMark = FALSE)
		{ m_pDisk->WriteByte (m_nCyl, m_nSide, m_nPos, nByte, bMark); m_nCRC = CRawFloppy::CRC (m_nCRC, nByte); }

private:
	unsigned m_nClock;
	unsigned m_nRevolution;			// t-states por vuelta
	CRawFloppy *m_pDisk;
	unsigned m_nCyl, m_nSide;		// donde está la cabeza

	// los registros
	u8 m_nCommand, m_nTrack, m_nSector, m_nData;
	boolean m_bBusy, m_bDRQ, m_bTypeI;
	u8 m_nErrors;				// los bits de error del estado

	TState m_State;
	u64 m_nNow;				// hasta dónde ha llegado
	u64 m_nNext;				// el siguiente suceso (NEVER: ninguno)
	boolean m_bMotor;
	u64 m_nMotorOn;				// cuándo se encendió
	u64 m_nMotorOff;			// cuándo se apagará (NEVER: en uso)
	u64 m_nLastUse;

	unsigned m_nCount;			// índices, pasos o bytes, según el estado
	unsigned m_nTurns;			// índices desde que se busca un sector
	boolean m_bStepIn;			// hacia el centro
	unsigned m_nPos;			// el byte de la pista que pasa ahora
	unsigned m_nMarks;			// marcas A1 seguidas
	unsigned m_nSize;			// del sector
	u16 m_nCRC;
	u8 m_ID[6];
	u8 m_nOut;				// el byte que se está grabando
	boolean m_bOutCRC;			// falta la segunda mitad del CRC
};

#endif
