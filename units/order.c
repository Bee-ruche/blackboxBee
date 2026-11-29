enum Order { SAME, BEFORE, AFTER };

static enum Order compare_unsigned(usize left, usize right)
{
    return left < right ? BEFORE : (left > right ? AFTER : SAME);
}

static enum Order compare_bytes(const u8 *left, usize nleft, const u8 *right, usize nright)
{
    for (usize i = 0; i < nleft && i < nright; ++i) {
        if (left[i] != right[i])
            return compare_unsigned(left[i], right[i]);
    }
    return compare_unsigned(nleft, nright);
}

static int digit(u8 c)
{
    return c >= '0' && c <= '9';
}

static u8 lowercase(u8 c)
{
    return c >= 'A' && c <= 'Z' ? (u8)(c + ('a' - 'A')) : c;
}

static enum Order compare_texts(const u8 *left, usize nleft, const u8 *right, usize nright)
{
    usize i = 0;
    usize j = 0;
    while (i < nleft && j < nright) {
        int left_digit = digit(left[i]);
        int right_digit = digit(right[j]);
        if (left_digit != right_digit)
            return left_digit ? BEFORE : AFTER;

        if (!left_digit) {
            enum Order order = compare_unsigned(lowercase(left[i++]), lowercase(right[j++]));
            if (order != SAME)
                return order;
            continue;
        }

        usize left_end = i;
        usize right_end = j;
        while (left_end < nleft && digit(left[left_end]))
            ++left_end;
        while (right_end < nright && digit(right[right_end]))
            ++right_end;
        while (i < left_end && left[i] == '0')
            ++i;
        while (j < right_end && right[j] == '0')
            ++j;

        usize left_digits = left_end - i;
        usize right_digits = right_end - j;
        if (left_digits != right_digits)
            return compare_unsigned(left_digits, right_digits);
        enum Order number = compare_bytes(left + i, left_digits, right + j, right_digits);
        if (number != SAME)
            return number;
        i = left_end;
        j = right_end;
    }

    if (i < nleft)
        return AFTER;
    if (j < nright)
        return BEFORE;
    return compare_bytes(left, nleft, right, nright);
}

int bee_answer(const u8 *in, usize n, u8 *out, usize *len)
{
    usize split = n;
    for (usize i = 0; i < n; ++i) {
        u8 c = in[i];
        if (c == 0) {
            if (split != n)
                return 1;
            split = i;
        } else if (c < ' ' || c > '~') {
            return 1;
        }
    }
    if (split == n)
        return 1;

    out[0] = (u8)compare_texts(in, split, in + split + 1, n - split - 1);
    *len = 1;
    return 0;
}
