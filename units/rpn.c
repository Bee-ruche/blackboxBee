/* The black box's rpn: a program for a stack calculator, run.
 *
 * The input is printable ASCII (0x20 to 0x7e), cut into words by spaces. Each word works on a stack of at most
 * 16 signed 32-bit values:
 *   digits, or '-' then digits   push the number, which must fit in 32 bits
 *   + - * / %                    replace the two top values; the first four wrap or truncate as the machine does
 *   ~                            negate the top value, wrapping
 *   dup drop swap                copy, remove or exchange the top values
 * The answer is the stack left at the end, bottom first, each value on four bytes, low byte first. Anything else,
 * a stack too short or too full, or a division with no 32-bit result, refuses the input.
 */

#define DEPTH_MAX 16
#define MIN_BITS 0x80000000u

int bee_answer(const u8 *in, usize n, u8 *out, usize *len)
{
    u32 stack[DEPTH_MAX];
    usize depth = 0;
    usize pos, i;

    for (i = 0; i < n; i++)
        if (in[i] < 0x20 || in[i] > 0x7e)
            return 1;

    pos = 0;
    while (pos < n) {
        u8 c = in[pos];
        usize end, size;

        if (c == ' ') {
            pos++;
            continue;
        }
        end = pos;
        while (end < n && in[end] != ' ')
            end++;
        size = end - pos;

        if ((c >= '0' && c <= '9') || (c == '-' && size > 1)) {
            int negative = c == '-';
            u64 value = 0;

            for (i = negative ? 1 : 0; i < size; i++) {
                u8 d = in[pos + i];

                if (d < '0' || d > '9')
                    return 1;
                value = value * 10 + (u32)(d - '0');
                if (value > MIN_BITS)
                    return 1;
            }
            if (depth == DEPTH_MAX || (!negative && value == MIN_BITS))
                return 1;
            stack[depth++] = negative ? 0u - (u32)value : (u32)value;
        } else if (size == 1 && c == '~') {
            if (depth < 1)
                return 1;
            stack[depth - 1] = 0u - stack[depth - 1];
        } else if (size == 1) {
            u32 a, b, r;

            if (c != '+' && c != '-' && c != '*' && c != '/' && c != '%')
                return 1;
            if (depth < 2)
                return 1;
            a = stack[depth - 2];
            b = stack[depth - 1];
            if (c == '+') {
                r = a + b;
            } else if (c == '-') {
                r = a - b;
            } else if (c == '*') {
                r = a * b;
            } else {
                if (b == 0 || (a == MIN_BITS && b == 0xffffffffu))
                    return 1;
                if (c == '/')
                    r = (u32)((i32)a / (i32)b);
                else
                    r = (u32)((i32)a % (i32)b);
            }
            stack[depth - 2] = r;
            depth--;
        } else if (size == 3 && c == 'd' && in[pos + 1] == 'u' && in[pos + 2] == 'p') {
            if (depth < 1 || depth == DEPTH_MAX)
                return 1;
            stack[depth] = stack[depth - 1];
            depth++;
        } else if (size == 4 && c == 'd' && in[pos + 1] == 'r' && in[pos + 2] == 'o' && in[pos + 3] == 'p') {
            if (depth < 1)
                return 1;
            depth--;
        } else if (size == 4 && c == 's' && in[pos + 1] == 'w' && in[pos + 2] == 'a' && in[pos + 3] == 'p') {
            u32 top;

            if (depth < 2)
                return 1;
            top = stack[depth - 1];
            stack[depth - 1] = stack[depth - 2];
            stack[depth - 2] = top;
        } else {
            return 1;
        }
        pos = end;
    }

    for (i = 0; i < depth; i++) {
        out[4 * i] = (u8)stack[i];
        out[4 * i + 1] = (u8)(stack[i] >> 8);
        out[4 * i + 2] = (u8)(stack[i] >> 16);
        out[4 * i + 3] = (u8)(stack[i] >> 24);
    }
    *len = 4 * depth;
    return 0;
}
