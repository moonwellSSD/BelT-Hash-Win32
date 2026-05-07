#include "belt_hash.h"

#include <cstring>
#include <sstream>
#include <iomanip>

// --------------------------------------------------------------------------
// S-box H (таблица 2 из STB 34.101.31-2020)
// --------------------------------------------------------------------------
const u8 Belt_H[256] = {
    0xB1,0x94,0xBA,0xC8,0x0A,0x08,0xF5,0x3B,0x36,0x6D,0x00,0x8E,0x58,0x4A,0x5D,0xE4,
    0x85,0x04,0xFA,0x9D,0x1B,0xB6,0xC7,0xAC,0x25,0x2E,0x72,0xC2,0x02,0xFD,0xCE,0x0D,
    0x5B,0xE3,0xD6,0x12,0x17,0xB9,0x61,0x81,0xFE,0x67,0x86,0xAD,0x71,0x6B,0x89,0x0B,
    0x5C,0xB0,0xC0,0xFF,0x33,0xC3,0x56,0xB8,0x35,0xC4,0x05,0xAE,0xD8,0xE0,0x7F,0x99,
    0xE1,0x2B,0xDC,0x1A,0xE2,0x82,0x57,0xEC,0x70,0x3F,0xCC,0xF0,0x95,0xEE,0x8D,0xF1,
    0xC1,0xAB,0x76,0x38,0x9F,0xE6,0x78,0xCA,0xF7,0xC6,0xF8,0x60,0xD5,0xBB,0x9C,0x4F,
    0xF3,0x3C,0x65,0x7B,0x63,0x7C,0x30,0x6A,0xDD,0x4E,0xA7,0x79,0x9E,0xB2,0x3D,0x31,
    0x3E,0x98,0xB5,0x6E,0x27,0xD3,0xBC,0xCF,0x59,0x1E,0x18,0x1F,0x4C,0x5A,0xB7,0x93,
    0xE9,0xDE,0xE7,0x2C,0x8F,0x0C,0x0F,0xA6,0x2D,0xDB,0x49,0xF4,0x6F,0x73,0x96,0x47,
    0x06,0x07,0x53,0x16,0xED,0x24,0x7A,0x37,0x39,0xCB,0xA3,0x83,0x03,0xA9,0x8B,0xF6,
    0x92,0xBD,0x9B,0x1C,0xE5,0xD1,0x41,0x01,0x54,0x45,0xFB,0xC9,0x5E,0x4D,0x0E,0xF2,
    0x68,0x20,0x80,0xAA,0x22,0x7D,0x64,0x2F,0x26,0x87,0xF9,0x34,0x90,0x40,0x55,0x11,
    0xBE,0x32,0x97,0x13,0x43,0xFC,0x9A,0x48,0xA0,0x2A,0x88,0x5F,0x19,0x4B,0x09,0xA1,
    0x7E,0xCD,0xA4,0xD0,0x15,0x44,0xAF,0x8C,0xA5,0x84,0x50,0xBF,0x66,0xD2,0xE8,0x8A,
    0xA2,0xD7,0x46,0x52,0x42,0xA8,0xDF,0xB3,0x69,0x74,0xC5,0x51,0xEB,0x23,0x29,0x21,
    0xD4,0xEF,0xD9,0xB4,0x3A,0x62,0x28,0x75,0x91,0x14,0x10,0xEA,0x77,0x6C,0xDA,0x1D
};

// --------------------------------------------------------------------------
// Низкоуровневые вспомогательные функции
// --------------------------------------------------------------------------

// Циклический сдвиг влево на n бит
static inline u32 rotl32(u32 x, int n)
{
    return (x << n) | (x >> (32 - n));
}

// Читает 4 байта из памяти как little-endian u32
static inline u32 load32le(const u8* p)
{
    return (u32)p[0]
        | ((u32)p[1] << 8)
        | ((u32)p[2] << 16)
        | ((u32)p[3] << 24);
}

// Записывает u32 как 4 байта в little-endian
static inline void store32le(u8* p, u32 v)
{
    p[0] = (u8)v;
    p[1] = (u8)(v >> 8);
    p[2] = (u8)(v >> 16);
    p[3] = (u8)(v >> 24);
}

// --------------------------------------------------------------------------
// Ключевая функция BelT: G(u, r)
//
//  1) Разбивает u на 4 байта
//  2) Прогоняет каждый байт через S-box Belt_H
//  3) Собирает обратно в u32
//  4) Циклически сдвигает влево на r бит
// --------------------------------------------------------------------------
static inline u32 G(u32 u, int r)
{
    u32 y = (u32)Belt_H[(u8)u]
        | ((u32)Belt_H[(u8)(u >> 8)] << 8)
        | ((u32)Belt_H[(u8)(u >> 16)] << 16)
        | ((u32)Belt_H[(u8)(u >> 24)] << 24);
    return rotl32(y, r);
}

// Зацикленный доступ к 256-битному ключу (8 слов)
// Нужен потому что алгоритм использует 56 раундов при ключе из 8 слов
static inline u32 KK(const u32 key[8], int i)
{
    return key[(i - 1) % 8];
}

// --------------------------------------------------------------------------
// belt-block: шифрование 128-битного блока 256-битным ключом
// Реализует §6.1.3 стандарта STB 34.101.31-2020
// --------------------------------------------------------------------------
static void belt_block_enc(const u32 in[4], const u32 key[8], u32 out[4])
{
    u32 a = in[0], b = in[1], c = in[2], d = in[3];

    for (int i = 1; i <= 8; i++) {
        b ^= G(a + KK(key, 7 * i - 6), 5);
        c ^= G(d + KK(key, 7 * i - 5), 21);
        a -= G(b + KK(key, 7 * i - 4), 13);

        u32 e = G(b + c + KK(key, 7 * i - 3), 21) ^ (u32)i;
        b += e;
        c -= e;

        d += G(c + KK(key, 7 * i - 2), 13);
        b ^= G(a + KK(key, 7 * i - 1), 21);
        c ^= G(d + KK(key, 7 * i), 5);

        // Перестановка: a<->b, c<->d, b<->c
        u32 t;
        t = a; a = b; b = t;
        t = c; c = d; d = t;
        t = b; b = c; c = t;
    }

    // Результат: b || d || a || c
    out[0] = b;
    out[1] = d;
    out[2] = a;
    out[3] = c;
}

// --------------------------------------------------------------------------
// Вспомогательная: XOR двух 128-битных блоков (4 x u32)
// --------------------------------------------------------------------------
static inline void xor128(u32 dst[4], const u32 a[4], const u32 b[4])
{
    dst[0] = a[0] ^ b[0];
    dst[1] = a[1] ^ b[1];
    dst[2] = a[2] ^ b[2];
    dst[3] = a[3] ^ b[3];
}

// --------------------------------------------------------------------------
// belt-compress: функция сжатия по §6.3.2
//
//  Входы:  X1, X2, X3, X4 — четыре 128-битных блока
//  Выходы: S (128 бит), Y1 (128 бит), Y2 (128 бит)
// --------------------------------------------------------------------------
static void belt_compress(
    const u32 X1[4], const u32 X2[4],
    const u32 X3[4], const u32 X4[4],
    u32 S[4], u32 Y1[4], u32 Y2[4])
{
    // Шаг 2: S = belt-block(X3 ^ X4,  X1 || X2) ^ X3 ^ X4
    u32 inp[4];
    xor128(inp, X3, X4);
    u32 key1[8] = { X1[0],X1[1],X1[2],X1[3], X2[0],X2[1],X2[2],X2[3] };
    belt_block_enc(inp, key1, S);
    S[0] ^= X3[0] ^ X4[0];
    S[1] ^= X3[1] ^ X4[1];
    S[2] ^= X3[2] ^ X4[2];
    S[3] ^= X3[3] ^ X4[3];

    // Шаг 3: Y1 = belt-block(X1,  S || X4) ^ X1
    u32 key2[8] = { S[0],S[1],S[2],S[3], X4[0],X4[1],X4[2],X4[3] };
    belt_block_enc(X1, key2, Y1);
    Y1[0] ^= X1[0]; Y1[1] ^= X1[1];
    Y1[2] ^= X1[2]; Y1[3] ^= X1[3];

    // Шаг 4: Y2 = belt-block(X2,  (S ^ 1^128) || X3) ^ X2
    // 1^128 = 0xFFFFFFFF по каждому слову
    u32 Sinv[4] = {
        S[0] ^ 0xFFFFFFFFu,
        S[1] ^ 0xFFFFFFFFu,
        S[2] ^ 0xFFFFFFFFu,
        S[3] ^ 0xFFFFFFFFu
    };
    u32 key3[8] = { Sinv[0],Sinv[1],Sinv[2],Sinv[3], X3[0],X3[1],X3[2],X3[3] };
    belt_block_enc(X2, key3, Y2);
    Y2[0] ^= X2[0]; Y2[1] ^= X2[1];
    Y2[2] ^= X2[2]; Y2[3] ^= X2[3];
}

// --------------------------------------------------------------------------
// belt-hash: инициализация контекста
// IV = первые 32 байта таблицы H (§7.8.2)
// --------------------------------------------------------------------------
void belt_hash_init(BeltHashCtx* ctx)
{
    static const u8 iv[32] = {
        0xB1,0x94,0xBA,0xC8, 0x0A,0x08,0xF5,0x3B,
        0x36,0x6D,0x00,0x8E, 0x58,0x4A,0x5D,0xE4,
        0x85,0x04,0xFA,0x9D, 0x1B,0xB6,0xC7,0xAC,
        0x25,0x2E,0x72,0xC2, 0x02,0xFD,0xCE,0x0D
    };

    for (int i = 0; i < 8; i++)
        ctx->h[i] = load32le(iv + 4 * i);

    for (int i = 0; i < 4; i++)
        ctx->s[i] = 0;

    ctx->totalBits = 0;
    ctx->bufLen = 0;
}

// --------------------------------------------------------------------------
// belt-hash: обработка одного полного 256-битного (32-байтного) блока
// --------------------------------------------------------------------------
static void belt_hash_process_block(BeltHashCtx* ctx, const u8* block32)
{
    // Xi = X1 (первые 128 бит) || X2 (вторые 128 бит)
    // h  = X3 (h_lo)           || X4 (h_hi)
    u32 X1[4], X2[4];
    for (int i = 0; i < 4; i++) X1[i] = load32le(block32 + 4 * i);
    for (int i = 0; i < 4; i++) X2[i] = load32le(block32 + 16 + 4 * i);

    u32* X3 = ctx->h;
    u32* X4 = ctx->h + 4;

    u32 S[4], Y1[4], Y2[4];
    belt_compress(X1, X2, X3, X4, S, Y1, Y2);

    // Накапливаем S
    ctx->s[0] ^= S[0]; ctx->s[1] ^= S[1];
    ctx->s[2] ^= S[2]; ctx->s[3] ^= S[3];

    // Обновляем h = Y1 || Y2
    for (int i = 0; i < 4; i++) ctx->h[i] = Y1[i];
    for (int i = 0; i < 4; i++) ctx->h[4 + i] = Y2[i];
}

// --------------------------------------------------------------------------
// belt-hash: подача данных
// --------------------------------------------------------------------------
void belt_hash_update(BeltHashCtx* ctx, const u8* data, size_t len)
{
    ctx->totalBits += (u64)len * 8;

    while (len > 0) {
        int space = 32 - ctx->bufLen;
        int take = (int)(len < (size_t)space ? len : (size_t)space);
        memcpy(ctx->buf + ctx->bufLen, data, take);
        ctx->bufLen += take;
        data += take;
        len -= take;

        if (ctx->bufLen == 32) {
            belt_hash_process_block(ctx, ctx->buf);
            ctx->bufLen = 0;
        }
    }
}

// --------------------------------------------------------------------------
// belt-hash: финализация, запись дайджеста (32 байта)
// --------------------------------------------------------------------------
void belt_hash_final(BeltHashCtx* ctx, u8* digest)
{
    // Финальный блок обрабатывается если:
    //  - есть неполный хвост в буфере
    //  - или сообщение было полностью пустым
    if (ctx->bufLen != 0 || ctx->totalBits == 0) {
        memset(ctx->buf + ctx->bufLen, 0, 32 - ctx->bufLen);
        belt_hash_process_block(ctx, ctx->buf);
        ctx->bufLen = 0;
    }

    // R = длина сообщения в битах как little-endian 128-битное число
    u32 R[4] = {
        (u32)(ctx->totalBits),
        (u32)(ctx->totalBits >> 32),
        0,
        0
    };

    u32 S_out[4], Y1[4], Y2[4];
    belt_compress(R, ctx->s, ctx->h, ctx->h + 4, S_out, Y1, Y2);

    for (int i = 0; i < 4; i++) store32le(digest + 4 * i, Y1[i]);
    for (int i = 0; i < 4; i++) store32le(digest + 16 + 4 * i, Y2[i]);
}

// --------------------------------------------------------------------------
// belt-hash: хэш одного буфера за один вызов
// --------------------------------------------------------------------------
void belt_hash_buf(const u8* data, size_t len, u8 digest[32])
{
    BeltHashCtx ctx;
    belt_hash_init(&ctx);
    if (len > 0)
        belt_hash_update(&ctx, data, len);
    belt_hash_final(&ctx, digest);
}

// --------------------------------------------------------------------------
// Утилита: перевод n байт в hex-строку (uppercase wide string)
// --------------------------------------------------------------------------
std::wstring hex32(const u8* d, int n)
{
    std::wstringstream ss;
    ss << std::hex << std::uppercase << std::setfill(L'0');
    for (int i = 0; i < n; i++)
        ss << std::setw(2) << (int)d[i];
    return ss.str();
}

// --------------------------------------------------------------------------
// Самотест: belt-block (таблица А.1 стандарта)
// --------------------------------------------------------------------------
bool test_belt_block()
{
    const u8 xb[16] = {
        0xB1,0x94,0xBA,0xC8, 0x0A,0x08,0xF5,0x3B,
        0x36,0x6D,0x00,0x8E, 0x58,0x4A,0x5D,0xE4
    };
    const u8 kb[32] = {
        0xE9,0xDE,0xE7,0x2C, 0x8F,0x0C,0x0F,0xA6,
        0x2D,0xDB,0x49,0xF4, 0x6F,0x73,0x96,0x47,
        0x06,0x07,0x53,0x16, 0xED,0x24,0x7A,0x37,
        0x39,0xCB,0xA3,0x83, 0x03,0xA9,0x8B,0xF6
    };
    const u8 yexp[16] = {
        0x69,0xCC,0xA1,0xC9, 0x35,0x57,0xC9,0xE3,
        0xD6,0x6B,0xC3,0xE0, 0xFA,0x88,0xFA,0x6E
    };

    u32 x[4], k[8], y[4];
    for (int i = 0; i < 4; i++) x[i] = load32le(xb + 4 * i);
    for (int i = 0; i < 8; i++) k[i] = load32le(kb + 4 * i);
    belt_block_enc(x, k, y);

    u8 yout[16];
    for (int i = 0; i < 4; i++) store32le(yout + 4 * i, y[i]);
    return memcmp(yout, yexp, 16) == 0;
}

// --------------------------------------------------------------------------
// Самотест: belt-compress (таблица А.8 стандарта)
// --------------------------------------------------------------------------
bool test_belt_compress()
{
    const u8 xb[64] = {
        0xB1,0x94,0xBA,0xC8, 0x0A,0x08,0xF5,0x3B, 0x36,0x6D,0x00,0x8E, 0x58,0x4A,0x5D,0xE4,
        0x85,0x04,0xFA,0x9D, 0x1B,0xB6,0xC7,0xAC, 0x25,0x2E,0x72,0xC2, 0x02,0xFD,0xCE,0x0D,
        0x5B,0xE3,0xD6,0x12, 0x17,0xB9,0x61,0x81, 0xFE,0x67,0x86,0xAD, 0x71,0x6B,0x89,0x0B,
        0x5C,0xB0,0xC0,0xFF, 0x33,0xC3,0x56,0xB8, 0x35,0xC4,0x05,0xAE, 0xD8,0xE0,0x7F,0x99
    };
    const u8 sexp[16] = {
        0x46,0xFE,0x74,0x25, 0xC9,0xB1,0x81,0xEB,
        0x41,0xDF,0xEE,0x3E, 0x72,0x16,0x3D,0x5A
    };
    const u8 yexp[32] = {
        0xED,0x2F,0x54,0x81, 0xD5,0x93,0xF4,0x0D,
        0x87,0xFC,0xE3,0x7D, 0x6B,0xC1,0xA2,0xE1,
        0xB7,0xD1,0xA2,0xCC, 0x97,0x5C,0x82,0xD3,
        0xC0,0x49,0x74,0x88, 0xC9,0x0D,0x99,0xD8
    };

    u32 X1[4], X2[4], X3[4], X4[4];
    for (int i = 0; i < 4; i++) X1[i] = load32le(xb + 4 * i);
    for (int i = 0; i < 4; i++) X2[i] = load32le(xb + 16 + 4 * i);
    for (int i = 0; i < 4; i++) X3[i] = load32le(xb + 32 + 4 * i);
    for (int i = 0; i < 4; i++) X4[i] = load32le(xb + 48 + 4 * i);

    u32 S[4], Y1[4], Y2[4];
    belt_compress(X1, X2, X3, X4, S, Y1, Y2);

    u8 sout[16], yout[32];
    for (int i = 0; i < 4; i++) store32le(sout + 4 * i, S[i]);
    for (int i = 0; i < 4; i++) store32le(yout + 4 * i, Y1[i]);
    for (int i = 0; i < 4; i++) store32le(yout + 16 + 4 * i, Y2[i]);

    return memcmp(sout, sexp, 16) == 0
        && memcmp(yout, yexp, 32) == 0;
}

// --------------------------------------------------------------------------
// Самотест: belt-hash (таблица А.23, 3 вектора)
// Возвращает количество пройденных тестов (максимум 3)
// --------------------------------------------------------------------------
int test_belt_hash()
{
    int passed = 0;

    // Вектор 1: 13 байт
    {
        const u8 x[] = {
            0xB1,0x94,0xBA,0xC8, 0x0A,0x08,0xF5,0x3B,
            0x36,0x6D,0x00,0x8E, 0x58
        };
        const u8 yexp[] = {
            0xAB,0xEF,0x97,0x25, 0xD4,0xC5,0xA8,0x35,
            0x97,0xA3,0x67,0xD1, 0x44,0x94,0xCC,0x25,
            0x42,0xF2,0x0F,0x65, 0x9D,0xDF,0xEC,0xC9,
            0x61,0xA3,0xEC,0x55, 0x0C,0xBA,0x8C,0x75
        };
        u8 d[32];
        belt_hash_buf(x, 13, d);
        if (memcmp(d, yexp, 32) == 0) passed++;
    }

    // Вектор 2: 32 байта
    {
        const u8 x[] = {
            0xB1,0x94,0xBA,0xC8, 0x0A,0x08,0xF5,0x3B,
            0x36,0x6D,0x00,0x8E, 0x58,0x4A,0x5D,0xE4,
            0x85,0x04,0xFA,0x9D, 0x1B,0xB6,0xC7,0xAC,
            0x25,0x2E,0x72,0xC2, 0x02,0xFD,0xCE,0x0D
        };
        const u8 yexp[] = {
            0x74,0x9E,0x4C,0x36, 0x53,0xAE,0xCE,0x5E,
            0x48,0xDB,0x47,0x61, 0x22,0x77,0x42,0xEB,
            0x6D,0xBE,0x13,0xF4, 0xA8,0x0F,0x7B,0xEF,
            0xF1,0xA9,0xCF,0x8D, 0x10,0xEE,0x77,0x86
        };
        u8 d[32];
        belt_hash_buf(x, 32, d);
        if (memcmp(d, yexp, 32) == 0) passed++;
    }

    // Вектор 3: 48 байт
    {
        const u8 x[] = {
            0xB1,0x94,0xBA,0xC8, 0x0A,0x08,0xF5,0x3B,
            0x36,0x6D,0x00,0x8E, 0x58,0x4A,0x5D,0xE4,
            0x85,0x04,0xFA,0x9D, 0x1B,0xB6,0xC7,0xAC,
            0x25,0x2E,0x72,0xC2, 0x02,0xFD,0xCE,0x0D,
            0x5B,0xE3,0xD6,0x12, 0x17,0xB9,0x61,0x81,
            0xFE,0x67,0x86,0xAD, 0x71,0x6B,0x89,0x0B
        };
        const u8 yexp[] = {
            0x9D,0x02,0xEE,0x44, 0x6F,0xB6,0xA2,0x9F,
            0xE5,0xC9,0x82,0xD4, 0xB1,0x3A,0xF9,0xD3,
            0xE9,0x08,0x61,0xBC, 0x4C,0xEF,0x27,0xCF,
            0x30,0x6B,0xFB,0x0B, 0x17,0x4A,0x15,0x4A
        };
        u8 d[32];
        belt_hash_buf(x, 48, d);
        if (memcmp(d, yexp, 32) == 0) passed++;
    }

    return passed;
}