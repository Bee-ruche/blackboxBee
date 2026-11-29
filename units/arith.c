static u32 read_word(const u8 *in)
{
    return (u32)in[0] | ((u32)in[1] << 8) |
           ((u32)in[2] << 16) | ((u32)in[3] << 24);
}

static i64 signed_value(u32 word)
{
    return (word & 0x80000000u) ? (i64)word - 0x100000000LL : (i64)word;
}

static u32 power(u32 base, u32 exponent)
{
    u32 result = 1;
    while (exponent != 0) {
        if (exponent & 1u)
            result *= base;
        base *= base;
        exponent >>= 1;
    }
    return result;
}

int bee_answer(const u8 *in, usize n, u8 *out, usize *len)
{
    if (n != 9)
        return 1;

    u32 left = read_word(in + 1);
    u32 right = read_word(in + 5);
    i64 a = signed_value(left);
    i64 b = signed_value(right);
    u32 result;

    /* Integer results are encoded modulo 2^32. */
    switch (in[0]) {
    case 1: result = left + right; break;
    case 2: result = left - right; break;
    case 3: result = left * right; break;
    case 4:
        if (b == 0)
            return 1;
        result = (u32)(a / b);
        break;
    case 5: {
        if (b == 0)
            return 1;
        i64 remainder = a % b;
        /* A nonzero remainder has the sign of the divisor. */
        if (remainder != 0 && (remainder < 0) != (b < 0))
            remainder += b;
        result = (u32)remainder;
        break;
    }
    case 6:
        result = b < 0 ? 0 : power(left, right);
        break;
    case 7: result = a < b; break;
    case 8: result = a > b; break;
    case 9: result = left == right; break;
    case 10: result = left != right; break;
    case 11: result = a <= b; break;
    case 12: result = a >= b; break;
    default: return 1;
    }

    for (usize i = 0; i < 4; ++i)
        out[i] = (u8)(result >> (8 * i));
    *len = 4;
    return 0;
}
