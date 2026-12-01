int bee_answer(const u8 *in, usize n, u8 *out, usize *len)
{
    enum { MAX_WORD = 32, CODE_LENGTH = 4, SKIP = 7 };
    static const u8 groups[26] = {
        ['B' - 'A'] = 1, ['F' - 'A'] = 1, ['P' - 'A'] = 1, ['V' - 'A'] = 1,
        ['C' - 'A'] = 2, ['G' - 'A'] = 2, ['J' - 'A'] = 2, ['K' - 'A'] = 2,
        ['Q' - 'A'] = 2, ['S' - 'A'] = 2, ['X' - 'A'] = 2, ['Z' - 'A'] = 2,
        ['D' - 'A'] = 3, ['T' - 'A'] = 3,
        ['L' - 'A'] = 4,
        ['M' - 'A'] = 5, ['N' - 'A'] = 5,
        ['R' - 'A'] = 6,
        ['H' - 'A'] = SKIP, ['W' - 'A'] = SKIP
    };

    if (n == 0 || n > MAX_WORD)
        return 1;
    u8 letters[MAX_WORD];
    for (usize i = 0; i < n; ++i) {
        const unsigned letter = (in[i] & ~0x20u) - 'A';
        if (letter >= sizeof groups)
            return 1;
        letters[i] = (u8)letter;
    }

    out[0] = (u8)('A' + letters[0]);
    u8 previous = groups[letters[0]];
    usize used = 1;
    for (usize i = 1; i < n && used < CODE_LENGTH; ++i) {
        const u8 group = groups[letters[i]];
        if (group == SKIP)
            continue;
        if (group != 0 && group != previous)
            out[used++] = (u8)('0' + group);
        previous = group;
    }
    while (used < CODE_LENGTH)
        out[used++] = '0';

    *len = CODE_LENGTH;
    return 0;
}
