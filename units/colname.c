int bee_answer(const u8 *in, usize n, u8 *out, usize *len)
{
    if (n != 2)
        return 1;

    unsigned column = (unsigned)in[0] | ((unsigned)in[1] << 8);
    if (column == 0 || column > 18278)
        return 1;

    u8 reversed[3];
    usize letters = 0;
    do {
        --column;
        reversed[letters++] = (u8)('A' + column % 26);
        column /= 26;
    } while (column);

    for (usize i = 0; i < letters; ++i)
        out[i] = reversed[letters - i - 1];
    *len = letters;
    return 0;
}
