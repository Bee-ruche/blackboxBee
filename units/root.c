/* root: the square root of an unsigned integer of 1 to 8 bytes, little-endian; any other length is refused.
   The answer is 13 bytes: r, the whole number nearest the root, as 4 bytes little-endian; then a sign byte,
   '+' when r squared is at most the input and '-' when it is above; then the distance between the input and
   r squared, as 8 bytes little-endian. r is the floor of the root, or the next whole number when that is
   nearer and still fits in 32 bits. */
int bee_answer(const u8 *in, usize n, u8 *out, usize *len)
{
    u64 x = 0;
    u64 num;
    u64 res = 0;
    u64 bit = (u64)1 << 62;
    u64 s;
    u64 d1;
    u64 d2 = 0;
    u64 r;
    u64 rem;
    int neg = 0;
    usize i;

    if (n < 1 || n > 8)
        return 1;

    for (i = n; i > 0; i--)
        x = (x << 8) | (u64)in[i - 1];

    /* the whole number part of the square root of x, bit by bit */
    num = x;
    while (bit > num)
        bit >>= 2;
    while (bit != 0) {
        if (num >= res + bit) {
            num -= res + bit;
            res = (res >> 1) + bit;
        } else {
            res >>= 1;
        }
        bit >>= 2;
    }
    s = res;

    d1 = x - s * s;
    r = s;
    rem = d1;

    if (s < 0xFFFFFFFFu) {
        d2 = (s + 1) * (s + 1) - x;
        if (d2 < d1) {
            r = s + 1;
            rem = d2;
            neg = 1;
        }
    }

    for (i = 0; i < 4; i++)
        out[i] = (u8)((r >> (8 * i)) & 0xFF);
    out[4] = (u8)(neg ? '-' : '+');
    for (i = 0; i < 8; i++)
        out[5 + i] = (u8)((rem >> (8 * i)) & 0xFF);

    *len = 13;
    return 0;
}
