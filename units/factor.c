static void write_factor(u8 *out, u32 prime, u8 exponent)
{
    out[0] = (u8)prime;
    out[1] = (u8)(prime >> 8);
    out[2] = (u8)(prime >> 16);
    out[3] = (u8)(prime >> 24);
    out[4] = exponent;
}

int bee_answer(const u8 *in, usize n, u8 *out, usize *len)
{
    if (n != 4)
        return 1;

    u32 remaining = (u32)in[0] | ((u32)in[1] << 8)
                  | ((u32)in[2] << 16) | ((u32)in[3] << 24);
    if (remaining == 0)
        return 1;

    usize written = 0;
    for (u32 prime = 2; (u64)prime * prime <= remaining;
         prime += prime == 2 ? 1 : 2) {
        if (remaining % prime != 0)
            continue;

        u8 exponent = 0;
        do {
            remaining /= prime;
            ++exponent;
        } while (remaining % prime == 0);

        write_factor(out + written, prime, exponent);
        written += 5;
    }

    if (remaining > 1) {
        write_factor(out + written, remaining, 1);
        written += 5;
    }

    *len = written;
    return 0;
}
