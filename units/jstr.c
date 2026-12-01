static int read_hex4(const u8 *in)
{
    int value = 0;
    for (usize i = 0; i < 4; ++i) {
        u8 byte = in[i];
        int digit;
        if (byte >= '0' && byte <= '9')
            digit = byte - '0';
        else if (byte >= 'a' && byte <= 'f')
            digit = byte - 'a' + 10;
        else if (byte >= 'A' && byte <= 'F')
            digit = byte - 'A' + 10;
        else
            return -1;
        value = (value << 4) | digit;
    }
    return value;
}

static u32 read_unicode(const u8 *in, usize end, usize *position)
{
    usize i = *position;
    if (end - i < 4)
        return 0;

    int first = read_hex4(in + i);
    if (first <= 0)
        return 0;
    i += 4;

    if (first < 0xd800 || first > 0xdfff) {
        *position = i;
        return (u32)first;
    }

    if (first >= 0xdc00 || end - i < 6 || in[i] != '\\' || in[i + 1] != 'u')
        return 0;
    int second = read_hex4(in + i + 2);
    if (second < 0xdc00 || second > 0xdfff)
        return 0;

    *position = i + 6;
    return 0x10000u + ((u32)(first - 0xd800) << 10) + (u32)(second - 0xdc00);
}

static int append_utf8(u8 *out, usize *written, u32 code_point)
{
    static const u8 lead_prefix[] = {0, 0, 0xc0, 0xe0, 0xf0};
    usize width = 1;
    if (code_point >= 0x10000)
        width = 4;
    else if (code_point >= 0x800)
        width = 3;
    else if (code_point >= 0x80)
        width = 2;

    if (width > BEE_OUT_MAX - *written)
        return 1;

    u8 *dst = out + *written;
    for (usize i = width - 1; i > 0; --i) {
        dst[i] = (u8)(0x80 | (code_point & 0x3f));
        code_point >>= 6;
    }
    dst[0] = (u8)(lead_prefix[width] | code_point);
    *written += width;
    return 0;
}

int bee_answer(const u8 *in, usize n, u8 *out, usize *len)
{
    if (n < 2 || in[0] != '"' || in[n - 1] != '"')
        return 1;

    usize end = n - 1;
    usize written = 0;
    for (usize i = 1; i < end;) {
        u32 code_point = in[i++];
        if (code_point < ' ' || code_point > '~' || code_point == '"')
            return 1;

        if (code_point == '\\') {
            if (i == end)
                return 1;

            code_point = in[i++];
            switch (code_point) {
            case '"':
            case '\\':
            case '/':
                break;
            case 'b':
                code_point = '\b';
                break;
            case 'f':
                code_point = '\f';
                break;
            case 'n':
                code_point = '\n';
                break;
            case 'r':
                code_point = '\r';
                break;
            case 't':
                code_point = '\t';
                break;
            case 'u':
                code_point = read_unicode(in, end, &i);
                if (code_point == 0)
                    return 1;
                break;
            default:
                return 1;
            }
        }

        if (append_utf8(out, &written, code_point))
            return 1;
    }

    *len = written;
    return 0;
}
