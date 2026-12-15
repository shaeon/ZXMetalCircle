//
// sha256.cpp - SHA-256 (FIPS 180-4)
//
// ZXMetalCircle
//
#include "sha256.h"
#include <string.h>

static const uint32_t K[64] =
{
	0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
	0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
	0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
	0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
	0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
	0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
	0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
	0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2
};

static uint32_t Ror (uint32_t x, unsigned n)
{
	return (x >> n) | (x << (32 - n));
}

static void Block (uint32_t *pH, const uint8_t *p)
{
	uint32_t W[64];
	for (unsigned i = 0; i < 16; i++)
	{
		W[i] = ((uint32_t) p[4 * i] << 24) | (p[4 * i + 1] << 16) | (p[4 * i + 2] << 8) | p[4 * i + 3];
	}
	for (unsigned i = 16; i < 64; i++)
	{
		uint32_t s0 = Ror (W[i - 15], 7) ^ Ror (W[i - 15], 18) ^ (W[i - 15] >> 3);
		uint32_t s1 = Ror (W[i - 2], 17) ^ Ror (W[i - 2], 19) ^ (W[i - 2] >> 10);
		W[i] = W[i - 16] + s0 + W[i - 7] + s1;
	}
	uint32_t a = pH[0], b = pH[1], c = pH[2], d = pH[3], e = pH[4], f = pH[5], g = pH[6], h = pH[7];
	for (unsigned i = 0; i < 64; i++)
	{
		uint32_t S1 = Ror (e, 6) ^ Ror (e, 11) ^ Ror (e, 25);
		uint32_t ch = (e & f) ^ (~e & g);
		uint32_t t1 = h + S1 + ch + K[i] + W[i];
		uint32_t S0 = Ror (a, 2) ^ Ror (a, 13) ^ Ror (a, 22);
		uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
		uint32_t t2 = S0 + maj;
		h = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
	}
	pH[0] += a; pH[1] += b; pH[2] += c; pH[3] += d; pH[4] += e; pH[5] += f; pH[6] += g; pH[7] += h;
}

void SHA256 (const uint8_t *pData, unsigned nSize, uint8_t Digest[32])
{
	uint32_t H[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
	unsigned n = 0;
	for (; n + 64 <= nSize; n += 64)
	{
		Block (H, pData + n);
	}
	uint8_t Last[128];
	unsigned nRest = nSize - n;
	memset (Last, 0, sizeof Last);
	memcpy (Last, pData + n, nRest);
	Last[nRest] = 0x80;
	unsigned nBlocks = nRest + 9 <= 64 ? 1 : 2;
	uint64_t nBits = (uint64_t) nSize * 8;
	for (unsigned i = 0; i < 8; i++)
	{
		Last[nBlocks * 64 - 1 - i] = (uint8_t) (nBits >> (8 * i));
	}
	for (unsigned b = 0; b < nBlocks; b++)
	{
		Block (H, Last + b * 64);
	}
	for (unsigned i = 0; i < 8; i++)
	{
		Digest[4 * i] = (uint8_t) (H[i] >> 24);
		Digest[4 * i + 1] = (uint8_t) (H[i] >> 16);
		Digest[4 * i + 2] = (uint8_t) (H[i] >> 8);
		Digest[4 * i + 3] = (uint8_t) H[i];
	}
}
