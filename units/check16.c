int bee_answer(const u8 *in, usize n, u8 *out, usize *len)
{
    u16 check = 0x3a6f;
    for (usize i = 0; i < n; ++i) {
        check ^= (u16)in[i] << 8;
        for (unsigned bit = 0; bit < 8; ++bit) {
            u16 feedback = (check & 0x8000u) ? 0x8bb7u : 0;
            check = (u16)((check << 1) ^ feedback);
        }
    }
    check ^= 0x0f0f;
    out[0] = (u8)check;
    out[1] = (u8)(check >> 8);
    *len = 2;
    return 0;
}
