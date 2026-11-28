static int read_item(const u8 **cursor, const u8 *end, unsigned depth,
                     int *item_tag)
{
    const u8 *p = *cursor;
    if (p == end || depth > 8)
        return 1;

    u8 identifier = *p++;
    if (identifier & 0x60)
        return 1;
    int constructed = (identifier & 0x80) != 0;
    int tag = identifier & 0x1f;
    if (tag == 31) {
        if (p == end || *p < 31)
            return 1;
        tag = *p++;
    } else if (((0x0003002fu >> tag) & 1u) == 0) {
        return 1;
    }

    if (p == end)
        return 1;
    usize size = *p++;
    if (size == 0x81) {
        if (p == end || *p < 128)
            return 1;
        size = *p++;
    } else if (size == 0x82) {
        if (end - p < 2 || p[0] == 0)
            return 1;
        size = ((usize)p[0] << 8) | p[1];
        p += 2;
    } else if (size >= 0x80) {
        return 1;
    }
    if (size > (usize)(end - p))
        return 1;
    const u8 *item_end = p + size;

    switch (tag) {
    case 1:
        if (constructed || size != 1 || (p[0] != 0 && p[0] != 0xff))
            return 1;
        break;
    case 2:
        if (constructed || size < 1 || size > 8)
            return 1;
        if (size > 1 && ((p[0] == 0 && p[1] < 0x80) ||
                         (p[0] == 0xff && p[1] >= 0x80)))
            return 1;
        break;
    case 5:
        if (constructed || size != 0)
            return 1;
        break;
    case 16:
    case 17:
        if (!constructed)
            return 1;
        break;
    }

    if (constructed) {
        int previous_tag = -1;
        while (p != item_end) {
            int child_tag;
            if (read_item(&p, item_end, depth + 1, &child_tag))
                return 1;
            if (tag == 17 && child_tag <= previous_tag)
                return 1;
            previous_tag = child_tag;
        }
    }
    *cursor = item_end;
    *item_tag = tag;
    return 0;
}

int bee_answer(const u8 *in, usize n, u8 *out, usize *len)
{
    const u8 *cursor = in;
    const u8 *end = in + n;
    int tag;

    (void)out;
    if (read_item(&cursor, end, 1, &tag) || cursor != end)
        return 1;
    *len = 0;
    return 0;
}
