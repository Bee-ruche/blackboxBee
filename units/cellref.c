int bee_answer(const u8 *in, usize n, u8 *out, usize *len)
{
    if (n != 2 && n != 3)
        return 1;

    const unsigned column = (in[0] & ~0x20u) - 'A';
    if (column >= 8 || in[1] < '1' || in[1] > '9')
        return 1;

    unsigned row = in[1] - '0';
    if (n == 3) {
        if (in[2] < '0' || in[2] > '9')
            return 1;
        row = 10 * row + (in[2] - '0');
        if (row > 16)
            return 1;
    }

    out[0] = (u8)(16 * column + row - 1);
    *len = 1;
    return 0;
}
