#ifndef Z80OPERATIONS_H
#define Z80OPERATIONS_H

#include <cstdint>

class Z80operations {
public:
    Z80operations() = default;

    virtual ~Z80operations() = default;

    /* Read opcode from RAM */
    virtual uint8_t fetchOpcode(uint16_t address) = 0;

    /* Read/Write byte from/to RAM */
    virtual uint8_t peek8(uint16_t address) = 0;
    virtual void poke8(uint16_t address, uint8_t value) = 0;

    /* Read/Write word from/to RAM */
   virtual uint16_t peek16(uint16_t address) = 0;
   virtual void poke16(uint16_t address, RegisterPair word) = 0;

    /* In/Out byte from/to IO Bus */
    virtual uint8_t inPort(uint16_t port) = 0;
    virtual void outPort(uint16_t port, uint8_t value) = 0;

    /* Put an address on bus lasting 'tstates' cycles */
    virtual void addressOnBus(uint16_t address, int32_t wstates) = 0;

    /* Clocks needed for processing INT and NMI */
    virtual void interruptHandlingTime(int32_t wstates) = 0;

    /* Callback to know when the INT signal is active */
    virtual bool isActiveINT() = 0;

#ifdef WITH_BREAKPOINT_SUPPORT
    /* Callback for notify at PC address */
    virtual uint8_t breakpoint(uint16_t address, uint8_t opcode) = 0;
#endif

    /* Callback to notify that one instruction has ended (ZXMetalCircle:
       siempre está, vacío por defecto; solo lo pide el ZX81, con
       setExecDone, para su ULA) */
    virtual void execDone(void) {}

    /* ZXMetalCircle: el byte que hay en el bus al atender la INT en modo 2
       (el bajo del vector). 0xFF por defecto, el bus al aire; el Jupiter
       Ace pone lo que leen en ese momento sus dos RAM de vídeo */
    virtual uint8_t interruptVector(void) { return 0xFF; }
};

#endif // Z80OPERATIONS_H
