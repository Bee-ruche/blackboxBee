int bee_answer(const u8 *in, usize n, u8 *out, usize *len)
{
    if (n != 2)
        return 1;
    const unsigned value = in[0] | ((unsigned)in[1] << 8);
    if (value == 0 || value > 4999)
        return 1;

    static const unsigned scales[] = {100, 10, 1};
    static const u8 symbols[][3] = {
        {'C', 'D', 'M'},
        {'X', 'L', 'C'},
        {'I', 'V', 'X'}
    };

    usize used = 0;
    for (unsigned i = 0; i < value / 1000; ++i)
        out[used++] = 'M';

    for (unsigned place = 0; place < 3; ++place) {
        unsigned digit = (value / scales[place]) % 10;
        const u8 *symbol = symbols[place];
        /* The units place writes four as IIII. */
        if (digit == 9 || (digit == 4 && place != 2)) {
            out[used++] = symbol[0];
            out[used++] = symbol[digit == 9 ? 2 : 1];
        } else {
            if (digit >= 5) {
                out[used++] = symbol[1];
                digit -= 5;
            }
            for (unsigned i = 0; i < digit; ++i)
                out[used++] = symbol[0];
        }
    }

    *len = used;
    return 0;
}
