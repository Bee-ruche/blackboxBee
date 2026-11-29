int bee_answer(const u8 *in, usize n, u8 *out, usize *len)
{
    if (n == 0)
        return 1;
    int negative = in[0] == '-';
    usize pos = negative || in[0] == '+' ? 1 : 0;
    if (pos == n)
        return 1;

    u32 limit = negative ? 0x80000000u : 0x7fffffffu;
    u32 value = 0;
    for (; pos < n; ++pos) {
        u8 c = in[pos];
        if (c < '0' || c > '9')
            return 1;
        u32 digit = c - '0';
        if (value > (limit - digit) / 10)
            return 1;
        value = value * 10 + digit;
    }

    if (negative)
        value = 0u - value;
    for (unsigned byte = 0; byte < 4; ++byte)
        out[byte] = (u8)(value >> (8 * byte));
    *len = 4;
    return 0;
}
