int bee_answer(const u8 *in, usize n, u8 *out, usize *len)
{
    enum { ESCAPE = 0xc5, MAX_RUN = 64 };
    usize pos = 0, written = 0;
    u8 last_literal = 0;
    unsigned literals = 0;
    int short_escape = -1;

    while (pos < n) {
        u8 value = in[pos++];
        if (value != ESCAPE) {
            literals = literals != 0 && value == last_literal ? literals + 1 : 1;
            if (literals == 4 || written == BEE_OUT_MAX)
                return 1;
            out[written++] = value;
            last_literal = value;
            short_escape = -1;
            continue;
        }

        if (n - pos < 2)
            return 1;
        unsigned count = (unsigned)in[pos++] + 1;
        value = in[pos++];
        if (count > MAX_RUN || (count <= 2 && value != ESCAPE) ||
            value == short_escape || count > BEE_OUT_MAX - written)
            return 1;

        for (unsigned i = 0; i < count; ++i)
            out[written++] = value;
        short_escape = count == MAX_RUN ? -1 : value;
        literals = 0;
    }

    *len = written;
    return 0;
}
