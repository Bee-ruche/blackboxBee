/* figure: an integer written out as text, as table writes a number.
   The input is exactly four bytes, a little-endian signed 32-bit integer; any other length is refused.
   Zero is written as "-". A negative number is written in parentheses, its digits grouped by three
   with an apostrophe; a positive one is written with the same grouping and no parentheses. */
int bee_answer(const u8 *in, usize n, u8 *out, usize *len)
{
    u32 u;
    i32 v;
    u32 m;
    u8 digits[12];
    usize nd = 0;
    usize i;
    usize p = 0;
    int neg;

    if (n != 4)
        return 1;

    u = (u32)in[0] | ((u32)in[1] << 8) | ((u32)in[2] << 16) | ((u32)in[3] << 24);
    v = (i32)u;

    if (v == 0) {
        out[0] = (u8)'-';
        *len = 1;
        return 0;
    }

    neg = v < 0;
    m = neg ? (0u - u) : u;

    do {
        digits[nd] = (u8)('0' + m % 10);
        nd++;
        m /= 10;
    } while (m != 0);

    if (neg)
        out[p++] = (u8)'(';

    for (i = nd; i > 0; i--) {
        out[p++] = digits[i - 1];
        if (i > 1 && (i - 1) % 3 == 0)
            out[p++] = (u8)'\'';
    }

    if (neg)
        out[p++] = (u8)')';

    *len = p;
    return 0;
}
