//
// sha256.h - SHA-256 (FIPS 180-4), para reconocer ficheros (los juegos de
// Spec256 del paquete clásico, spec256file.cpp)
//
// ZXMetalCircle
//
#ifndef _zx_sha256_h
#define _zx_sha256_h

#include <stdint.h>

void SHA256 (const uint8_t *pData, unsigned nSize, uint8_t Digest[32]);

#endif
