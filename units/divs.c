static u32 read_u32le(const u8 *bytes)
{
    return (u32)bytes[0] | ((u32)bytes[1] << 8) |
           ((u32)bytes[2] << 16) | ((u32)bytes[3] << 24);
}

int bee_answer(const u8 *in, usize n, u8 *out, usize *len)
{
    if (n != 8)
        return 1;

    const u32 left = read_u32le(in);
    const u32 right = read_u32le(in + 4);
    u32 gcd = left;
    u32 divisor = right;
    while (divisor != 0) {
        const u32 remainder = gcd % divisor;
        gcd = divisor;
        divisor = remainder;
    }
    if (gcd == 0)
        return 1;

    const u64 lcm = (u64)(left / gcd) * right;
    for (unsigned i = 0; i < 4; ++i)
        out[i] = (u8)(gcd >> (8 * i));
    for (unsigned i = 0; i < 8; ++i)
        out[i + 4] = (u8)(lcm >> (8 * i));
    *len = 12;
    return 0;
}
