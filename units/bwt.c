enum { MAX_LENGTH = 64 };

static u8 fold_ascii(u8 c)
{
    return c >= 'A' && c <= 'Z' ? (u8)(c + ('a' - 'A')) : c;
}

static int rotation_less(const u8 *in, usize n, usize left, usize right)
{
    for (usize matched = 0; matched < n; ++matched) {
        const u8 a = fold_ascii(in[left]);
        const u8 b = fold_ascii(in[right]);
        if (a != b)
            return a < b;
        if (++left == n)
            left = 0;
        if (++right == n)
            right = 0;
    }
    return 0;
}

int bee_answer(const u8 *in, usize n, u8 *out, usize *len)
{
    if (n == 0 || n > MAX_LENGTH)
        return 1;

    /* Insert starts in index order so equal rotations retain that order. */
    u8 order[MAX_LENGTH];
    for (usize start = 0; start < n; ++start) {
        usize at = start;
        while (at > 0 && rotation_less(in, n, start, order[at - 1])) {
            order[at] = order[at - 1];
            --at;
        }
        order[at] = (u8)start;
    }

    for (usize row = 0; row < n; ++row) {
        const usize start = order[row];
        if (start == 0)
            out[0] = (u8)row;
        out[row + 1] = in[start == 0 ? n - 1 : start - 1];
    }
    *len = n + 1;
    return 0;
}
