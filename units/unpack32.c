static int decode_digit(u8 ch)
{
    static const u8 alphabet[32] = "0123456789abcdefghjkmnpqrstvwxyz";
    if (ch >= 'A' && ch <= 'Z')
        ch += 'a' - 'A';
    if (ch == 'o')
        return 0;
    if (ch == 'i' || ch == 'l')
        return 1;
    for (int i = 0; i < 32; ++i) {
        if (alphabet[i] == ch)
            return i;
    }
    return -1;
}

int bee_answer(const u8 *in, usize n, u8 *out, usize *len)
{
    if (n < 3 || n > 257)
        return 1;
    usize digits = n - 1;
    /* The final data digit may hold up to four low padding bits. */
    if ((digits * 5) % 8 >= 5)
        return 1;

    u32 pending = 0;
    unsigned bits = 0;
    u32 check = 0;
    usize written = 0;
    for (usize i = 0; i < digits; ++i) {
        int digit = decode_digit(in[i]);
        if (digit < 0)
            return 1;
        check += (u32)digit * (i + 1);
        pending = (pending << 5) | (u32)digit;
        bits += 5;
        if (bits >= 8) {
            bits -= 8;
            out[written++] = (u8)(pending >> bits);
        }
    }
    if (pending & ((1u << bits) - 1))
        return 1;
    int given = decode_digit(in[digits]);
    if (given != (int)((check ^ written) & 31u))
        return 1;
    *len = written;
    return 0;
}
