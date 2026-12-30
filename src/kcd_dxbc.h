#ifndef KCD_DXBC_H
#define KCD_DXBC_H
/* DXBC shader checksum, including the compiler-specific final block. */
static void md5_block(UINT s[4], const UINT *x)
{
    static const BYTE R[16] = { 7, 12, 17, 22, 5, 9, 14, 20, 4, 11, 16, 23, 6, 10, 15, 21 };
    static const UINT K[64] = { 0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501, 0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821, 0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8, 0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a, 0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70, 0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665, 0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1, 0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391 };
    UINT a = s[0], b = s[1], c = s[2], d = s[3], f, t; int i, g, r;
    for (i = 0; i < 64; i++) {
        if (i < 16) { f = (b & c) | (~b & d); g = i; } else if (i < 32) { f = (d & b) | (~d & c); g = (5 * i + 1) & 15; } else if (i < 48) { f = b ^ c ^ d; g = (3 * i + 5) & 15; } else { f = c ^ (b | ~d); g = (7 * i) & 15; }
        t = d; d = c; c = b; f += a + K[i] + x[g]; r = R[(i / 16) * 4 + (i & 3)]; b += f << r | f >> (32 - r); a = t; }
    s[0] += a; s[1] += b; s[2] += c; s[3] += d;
}
static void dxbc_sum(BYTE *b, DWORD len)
{
    UINT s[4] = { 0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476 }, x[16]; DWORD n = len - 20, l = n & 63, i; const BYTE *p = b + 20;
    for (i = 0; i + 64 <= n; i += 64) { memcpy(x, p + i, 64); md5_block(s, x); }
    p += i; memset(x, 0, 64);
    if (l >= 56) { memcpy(x, p, l); ((BYTE *)x)[l] = 0x80; md5_block(s, x); memset(x, 0, 64); } else { memcpy(x + 1, p, l); ((BYTE *)(x + 1))[l] = 0x80; }
    x[0] = n * 8; x[15] = (n * 2) | 1; md5_block(s, x); memcpy(b + 4, s, 16);
}
#endif
