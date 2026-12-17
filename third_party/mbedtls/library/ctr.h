/**
 * \file ctr.h
 *
 * \brief    This file contains common functionality for counter algorithms.
 *
 *  Copyright The Mbed TLS Contributors
 *  SPDX-License-Identifier: Apache-2.0 OR GPL-2.0-or-later
 */

#ifndef MBEDTLS_CTR_H
#define MBEDTLS_CTR_H

#include "common.h"

/**
 * \brief               Increment a big-endian 16-byte value.
 *                      This is quite performance-sensitive for AES-CTR and CTR-DRBG.
 *
 * \param n             A 16-byte value to be incremented.
 */
static inline void mbedtls_ctr_increment_counter(uint8_t n[16])
{
    // The 32-bit version seems to perform about the same as a 64-bit version
    // on 64-bit architectures, so no need to define a 64-bit version.
    // ZXMetalCircle: the loop has explicit bounds (offsets 12, 8, 4, 0) instead
    // of "for (int i = 3;; i--) ... if (x != 0 || i == 0) break;": same result,
    // but gcc 14/15 for 32-bit Arm, inlining it into ctr_drbg.c, warned of a
    // 4-byte write at offset 16 of the counter (-Wstringop-overflow, a false
    // positive: that offset is never reached).
    for (int i = 12; i >= 0; i -= 4) {
        uint32_t x = MBEDTLS_GET_UINT32_BE(n, i);
        x += 1;
        MBEDTLS_PUT_UINT32_BE(x, n, i);
        if (x != 0) {
            break;
        }
    }
}

#endif /* MBEDTLS_CTR_H */
