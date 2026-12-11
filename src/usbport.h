//
// usbport.h
//
// El puerto USB de un aparato: su ruta desde la Pi, como en Linux: el puerto
// del controlador y, por cada hub, el puerto en él ("1-1.3": el puerto 3 del
// hub que hay en el puerto 1). No cambia al reiniciar ni al conectar las
// cosas en otro orden (las direcciones USB sí): pad1= y pad2= la recuerdan.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
#ifndef _zx_usbport_h
#define _zx_usbport_h

#include <circle/usb/usbdevice.h>

#define USB_PORT_PATH_LEN	16		// "1-1.2.3.4.5" y el cero

// "" si no se sabe
void USBPortPath (CUSBDevice *pDevice, char *pPath, unsigned nSize);

#endif
