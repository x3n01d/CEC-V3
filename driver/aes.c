/* Copyright 2023 Dual Tachyon
 * https://github.com/DualTachyon
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 *     Unless required by applicable law or agreed to in writing, software
 *     distributed under the License is distributed on an "AS IS" BASIS,
 *     WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *     See the License for the specific language governing permissions and
 *     limitations under the License.
 */

/* Portable AES-128-CBC.
 *
 * The original CEC driver drove the DP32G030 AES peripheral, which does not
 * exist on the PY32F071.  This is a plain software implementation of the same
 * API (AES_Encrypt(pKey, pIv, pIn, pOut, NumBlocks)), used by the CEC serial
 * protocol.  Verified against the NIST SP 800-38A AES-128-CBC test vector.
 */

#include <string.h>

#include "driver/aes.h"

static const uint8_t SBox[256] =
{
    0x63, 0x7C, 0x77, 0x7B, 0xF2, 0x6B, 0x6F, 0xC5,
    0x30, 0x01, 0x67, 0x2B, 0xFE, 0xD7, 0xAB, 0x76,
    0xCA, 0x82, 0xC9, 0x7D, 0xFA, 0x59, 0x47, 0xF0,
    0xAD, 0xD4, 0xA2, 0xAF, 0x9C, 0xA4, 0x72, 0xC0,
    0xB7, 0xFD, 0x93, 0x26, 0x36, 0x3F, 0xF7, 0xCC,
    0x34, 0xA5, 0xE5, 0xF1, 0x71, 0xD8, 0x31, 0x15,
    0x04, 0xC7, 0x23, 0xC3, 0x18, 0x96, 0x05, 0x9A,
    0x07, 0x12, 0x80, 0xE2, 0xEB, 0x27, 0xB2, 0x75,
    0x09, 0x83, 0x2C, 0x1A, 0x1B, 0x6E, 0x5A, 0xA0,
    0x52, 0x3B, 0xD6, 0xB3, 0x29, 0xE3, 0x2F, 0x84,
    0x53, 0xD1, 0x00, 0xED, 0x20, 0xFC, 0xB1, 0x5B,
    0x6A, 0xCB, 0xBE, 0x39, 0x4A, 0x4C, 0x58, 0xCF,
    0xD0, 0xEF, 0xAA, 0xFB, 0x43, 0x4D, 0x33, 0x85,
    0x45, 0xF9, 0x02, 0x7F, 0x50, 0x3C, 0x9F, 0xA8,
    0x51, 0xA3, 0x40, 0x8F, 0x92, 0x9D, 0x38, 0xF5,
    0xBC, 0xB6, 0xDA, 0x21, 0x10, 0xFF, 0xF3, 0xD2,
    0xCD, 0x0C, 0x13, 0xEC, 0x5F, 0x97, 0x44, 0x17,
    0xC4, 0xA7, 0x7E, 0x3D, 0x64, 0x5D, 0x19, 0x73,
    0x60, 0x81, 0x4F, 0xDC, 0x22, 0x2A, 0x90, 0x88,
    0x46, 0xEE, 0xB8, 0x14, 0xDE, 0x5E, 0x0B, 0xDB,
    0xE0, 0x32, 0x3A, 0x0A, 0x49, 0x06, 0x24, 0x5C,
    0xC2, 0xD3, 0xAC, 0x62, 0x91, 0x95, 0xE4, 0x79,
    0xE7, 0xC8, 0x37, 0x6D, 0x8D, 0xD5, 0x4E, 0xA9,
    0x6C, 0x56, 0xF4, 0xEA, 0x65, 0x7A, 0xAE, 0x08,
    0xBA, 0x78, 0x25, 0x2E, 0x1C, 0xA6, 0xB4, 0xC6,
    0xE8, 0xDD, 0x74, 0x1F, 0x4B, 0xBD, 0x8B, 0x8A,
    0x70, 0x3E, 0xB5, 0x66, 0x48, 0x03, 0xF6, 0x0E,
    0x61, 0x35, 0x57, 0xB9, 0x86, 0xC1, 0x1D, 0x9E,
    0xE1, 0xF8, 0x98, 0x11, 0x69, 0xD9, 0x8E, 0x94,
    0x9B, 0x1E, 0x87, 0xE9, 0xCE, 0x55, 0x28, 0xDF,
    0x8C, 0xA1, 0x89, 0x0D, 0xBF, 0xE6, 0x42, 0x68,
    0x41, 0x99, 0x2D, 0x0F, 0xB0, 0x54, 0xBB, 0x16,
};

static const uint8_t Rcon[11] = { 0x00, 0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80, 0x1B, 0x36 };

typedef struct
{
	uint8_t RoundKey[176];
} AES128_Key_t;

static void KeyExpansion(AES128_Key_t *pKey, const uint8_t *pKeyBytes)
{
	unsigned int i;
	uint8_t t[4];

	memcpy(pKey->RoundKey, pKeyBytes, 16);

	for (i = 16; i < 176; i += 4)
	{
		t[0] = pKey->RoundKey[i - 4];
		t[1] = pKey->RoundKey[i - 3];
		t[2] = pKey->RoundKey[i - 2];
		t[3] = pKey->RoundKey[i - 1];

		if ((i % 16) == 0)
		{
			const uint8_t tmp = t[0];
			t[0] = SBox[t[1]] ^ Rcon[i / 16];
			t[1] = SBox[t[2]];
			t[2] = SBox[t[3]];
			t[3] = SBox[tmp];
		}

		pKey->RoundKey[i + 0] = pKey->RoundKey[i - 16 + 0] ^ t[0];
		pKey->RoundKey[i + 1] = pKey->RoundKey[i - 16 + 1] ^ t[1];
		pKey->RoundKey[i + 2] = pKey->RoundKey[i - 16 + 2] ^ t[2];
		pKey->RoundKey[i + 3] = pKey->RoundKey[i - 16 + 3] ^ t[3];
	}
}

static void AddRoundKey(uint8_t *s, const uint8_t *pKey)
{
	unsigned int i;
	for (i = 0; i < 16; i++)
		s[i] ^= pKey[i];
}

static void SubBytes(uint8_t *s)
{
	unsigned int i;
	for (i = 0; i < 16; i++)
		s[i] = SBox[s[i]];
}

static void ShiftRows(uint8_t *s)
{
	uint8_t t;

	/* row 1: left by 1 */
	t = s[1]; s[1] = s[5]; s[5] = s[9]; s[9] = s[13]; s[13] = t;
	/* row 2: left by 2 */
	t = s[2]; s[2] = s[10]; s[10] = t;
	t = s[6]; s[6] = s[14]; s[14] = t;
	/* row 3: left by 3 (right by 1) */
	t = s[15]; s[15] = s[11]; s[11] = s[7]; s[7] = s[3]; s[3] = t;
}

static uint8_t XTime(uint8_t x)
{
	return (uint8_t)((x << 1) ^ ((x & 0x80) ? 0x1B : 0x00));
}

static void MixColumns(uint8_t *s)
{
	unsigned int c;

	for (c = 0; c < 4; c++)
	{
		uint8_t *p = s + (c * 4);
		const uint8_t a0 = p[0];
		const uint8_t a1 = p[1];
		const uint8_t a2 = p[2];
		const uint8_t a3 = p[3];
		const uint8_t all = a0 ^ a1 ^ a2 ^ a3;

		p[0] = a0 ^ all ^ XTime(a0 ^ a1);
		p[1] = a1 ^ all ^ XTime(a1 ^ a2);
		p[2] = a2 ^ all ^ XTime(a2 ^ a3);
		p[3] = a3 ^ all ^ XTime(a3 ^ a0);
	}
}

static void EncryptBlock(const AES128_Key_t *pKey, const uint8_t *pIn, uint8_t *pOut)
{
	uint8_t s[16];
	unsigned int round;

	memcpy(s, pIn, 16);
	AddRoundKey(s, pKey->RoundKey);

	for (round = 1; round <= 10; round++)
	{
		SubBytes(s);
		ShiftRows(s);
		if (round != 10)
			MixColumns(s);
		AddRoundKey(s, pKey->RoundKey + (round * 16));
	}

	memcpy(pOut, s, 16);
}

void AES_Encrypt(const void *pKey, const void *pIv, const void *pIn, void *pOut, uint8_t NumBlocks)
{
	AES128_Key_t Key;
	uint8_t IV[16];
	const uint8_t *pInput  = (const uint8_t *)pIn;
	uint8_t       *pOutput = (uint8_t *)pOut;
	uint8_t Block;

	if (pIv != NULL)
		memcpy(IV, pIv, 16);
	else
		memset(IV, 0, 16);

	KeyExpansion(&Key, (const uint8_t *)pKey);

	for (Block = 0; Block < NumBlocks; Block++)
	{
		uint8_t Chained[16];
		unsigned int i;

		for (i = 0; i < 16; i++)
			Chained[i] = pInput[i] ^ IV[i];

		EncryptBlock(&Key, Chained, pOutput);
		memcpy(IV, pOutput, 16);

		pInput  += 16;
		pOutput += 16;
	}
}
