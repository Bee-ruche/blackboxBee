int bee_answer(const u8 *in, usize n, u8 *out, usize *len)
{
    usize pos = 0;
    usize used = 0;
    while (pos < n) {
        u32 encoded = 0;
        unsigned shift = 0;
        u8 byte;
        do {
            if (pos == n)
                return 1;
            byte = in[pos++];
            if ((shift == 28 && byte > 15) || (shift != 0 && byte == 0))
                return 1;
            encoded |= (u32)(byte & 0x7f) << shift;
            shift += 7;
        } while (byte & 0x80);

        /* Zigzag maps the lowest bit to the sign of the decoded integer. */
        u32 value = (encoded >> 1) ^ (0u - (encoded & 1u));
        if (used > BEE_OUT_MAX - 4)
            return 1;
        for (unsigned bit = 0; bit < 32; bit += 8)
            out[used++] = (u8)(value >> bit);
    }
    *len = used;
    return 0;
}
