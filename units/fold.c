struct affine {
    u32 scale;
    u32 add;
};

struct fold_frame {
    struct affine map;
    u32 operations;
    u32 repetitions;
};

static u32 read_word(const u8 *in)
{
    return (u32)in[0] | ((u32)in[1] << 8) |
           ((u32)in[2] << 16) | ((u32)in[3] << 24);
}

static void write_word(u8 *out, u32 word)
{
    for (unsigned i = 0; i < 4; ++i)
        out[i] = (u8)(word >> (8 * i));
}

static struct affine compose(struct affine first, struct affine second)
{
    return (struct affine){
        first.scale * second.scale,
        first.add * second.scale + second.add
    };
}

static struct affine repeat(struct affine map, u32 repetitions)
{
    struct affine result = {1, 0};
    while (repetitions != 0) {
        if (repetitions & 1u)
            result = compose(result, map);
        map = compose(map, map);
        repetitions >>= 1;
    }
    return result;
}

int bee_answer(const u8 *in, usize n, u8 *out, usize *len)
{
    if (n <= 4)
        return 1;
    struct fold_frame stack[5] = {{{1, 0}, 0, 0}};
    unsigned depth = 0;
    usize pos = 4;

    while (pos < n) {
        u8 opcode = in[pos++];
        u32 operand = 0;
        if ((opcode >= 1 && opcode <= 3) || opcode == 6) {
            if (n - pos < 4)
                return 1;
            operand = read_word(in + pos);
            pos += 4;
        } else if (opcode == 5) {
            if (pos == n)
                return 1;
            operand = in[pos++];
        }

        struct affine operation = {1, 0};
        u32 count = 1;
        switch (opcode) {
        case 1:
            operation.add = operand;
            break;
        case 2:
            operation.add = 0u - operand;
            break;
        case 3:
            operation.scale = operand;
            break;
        case 4:
            operation.scale = 0xffffffffu;
            break;
        case 5:
            operation.scale = operand < 32 ? 1u << operand : 0;
            break;
        case 6:
            if (depth == 4)
                return 1;
            stack[++depth] = (struct fold_frame){{1, 0}, 0, operand};
            continue;
        case 7: {
            if (depth == 0)
                return 1;
            struct fold_frame frame = stack[depth--];
            operation = repeat(frame.map, frame.repetitions);
            count += frame.operations * frame.repetitions;
            break;
        }
        default:
            return 1;
        }
        stack[depth].map = compose(stack[depth].map, operation);
        stack[depth].operations += count;
    }
    if (depth != 0)
        return 1;

    write_word(out, read_word(in) * stack[0].map.scale + stack[0].map.add);
    write_word(out + 4, stack[0].operations);
    *len = 8;
    return 0;
}
