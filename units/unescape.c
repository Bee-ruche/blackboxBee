static int hex_value(u8 byte)
{
    if (byte >= '0' && byte <= '9')
        return byte - '0';
    if (byte >= 'a' && byte <= 'f')
        return byte - 'a' + 10;
    if (byte >= 'A' && byte <= 'F')
        return byte - 'A' + 10;
    return -1;
}

int bee_answer(const u8 *in, usize n, u8 *out, usize *len)
{
    /* The encoded text itself may contain only printable ASCII. */
    for (usize i = 0; i < n; ++i) {
        if (in[i] < ' ' || in[i] > '~')
            return 1;
    }

    usize written = 0;
    for (usize i = 0; i < n;) {
        u8 byte = in[i++];
        if (byte == '\\') {
            if (i == n)
                return 1;

            byte = in[i++];
            switch (byte) {
            case '\\':
            case '"':
            case '\'':
                break;
            case '0':
                byte = 0;
                break;
            case 'e':
                byte = 0x1b;
                break;
            case 'n':
                byte = '\n';
                break;
            case 'r':
                byte = '\r';
                break;
            case 't':
                byte = '\t';
                break;
            case 'x': {
                if (n - i < 2)
                    return 1;

                int high = hex_value(in[i]);
                int low = hex_value(in[i + 1]);
                if (high < 0 || low < 0)
                    return 1;

                byte = (u8)((high << 4) | low);
                i += 2;
                break;
            }
            default:
                return 1;
            }
        }

        if (written == BEE_OUT_MAX)
            return 1;
        out[written++] = byte;
    }

    *len = written;
    return 0;
}
