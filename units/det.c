/* det: the determinant of a square table of signed bytes.
   Input: the side s (1 to 7), then s * s entries, row by row, and nothing more; anything else is refused.
   Answer: the determinant, a 64-bit two's complement integer, low byte first. */

#define SIDE_MAX 7

int bee_answer(const u8 *in, usize n, u8 *out, usize *len)
{
    /* minor[used]: the determinant left once the first rows have taken the columns of the set `used`, one each. */
    u64 minor[1u << SIDE_MAX];
    u32 side, full, used;

    if (n == 0)
        return 1;
    side = in[0];
    if (side < 1 || side > SIDE_MAX || n != side * side + 1)
        return 1;

    full = (1u << side) - 1;
    minor[full] = 1;
    /* A set with one more column is a larger number, so going down finds every minor it needs already made. */
    for (used = full; used-- > 0;) {
        const u8 *row = in + 1;
        u64 sum = 0;
        u32 column, negative = 0;

        for (column = 0; column < side; column++)
            if (used >> column & 1)
                row += side;
        for (column = 0; column < side; column++) {
            u64 term;

            if (used >> column & 1)
                continue;
            term = (u64)(i64)(i8)row[column] * minor[used | 1u << column];
            sum = negative ? sum - term : sum + term;
            negative = !negative;
        }
        minor[used] = sum;
    }

    for (used = 0; used < 8; used++)
        out[used] = (u8)(minor[0] >> (8 * used));
    *len = 8;
    return 0;
}
