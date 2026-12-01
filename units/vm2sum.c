/* Reuse the accepted vm2 instruction semantics and digest its final state. */
enum {
    VM2_REGISTERS = 8,
    VM2_DATA_DEPTH = 16,
    VM2_CALL_DEPTH = 8,
    VM2_MEMORY_SIZE = 64,
    VM2_OUTPUT_LIMIT = 512,
    VM2_STEPS = 4000
};

struct vm2_flags {
    unsigned zero;
    unsigned negative;
    unsigned carry;
};

static i64 signed_word(u32 word)
{
    return word <= 0x7fffffffu ? (i64)word : (i64)word - 4294967296LL;
}

static u32 signed_byte(u8 byte)
{
    return byte < 128 ? byte : (u32)byte - 256u;
}

static void set_result_flags(struct vm2_flags *flags, u32 value)
{
    flags->zero = value == 0;
    flags->negative = value >> 31;
}

static u32 arithmetic(struct vm2_flags *flags, unsigned op, u32 left, u32 right)
{
    u32 value = 0;
    unsigned shift = right & 31u;
    flags->carry = 0;
    switch (op) {
    case 0:
        value = left + right;
        flags->carry = value < left;
        break;
    case 1:
        value = left - right;
        flags->carry = left < right;
        break;
    case 2:
        value = left & right;
        break;
    case 3:
        value = left | right;
        break;
    case 4:
        value = left ^ right;
        break;
    case 5:
        value = left << shift;
        break;
    case 6:
        value = left >> shift;
        break;
    case 7:
        value = left >> shift;
        if ((left >> 31) && shift != 0)
            value |= 0xffffffffu << (32 - shift);
        break;
    case 8:
        value = left * right;
        break;
    case 9:
        value = (u32)(signed_word(left) / signed_word(right));
        break;
    case 10:
        value = (u32)(signed_word(left) % signed_word(right));
        break;
    }
    set_result_flags(flags, value);
    return value;
}

static unsigned decimal_length(u32 word)
{
    const unsigned negative = word >> 31;
    u32 magnitude = negative ? 0u - word : word;
    unsigned length = negative + 1;
    while (magnitude >= 10) {
        magnitude /= 10;
        ++length;
    }
    return length;
}

static u32 digest_mix(u32 digest, u32 value)
{
    const u32 word = (digest ^ value) * 0x2c9277b5u;
    return word ^ (word >> 15);
}

int bee_answer(const u8 *in, usize n, u8 *out, usize *len)
{
    u32 registers[VM2_REGISTERS] = {0};
    u32 data[VM2_DATA_DEPTH];
    i64 returns[VM2_CALL_DEPTH];
    u8 memory[VM2_MEMORY_SIZE] = {0};
    struct vm2_flags flags = {0, 0, 0};
    usize data_depth = 0, call_depth = 0, written = 0;
    i64 pc = 0;
    unsigned steps = 0;
    u32 exhausted = 0;
    u32 digest = 0x52a1d3e7u;

    while (steps < VM2_STEPS) {
        if (pc < 0 || pc >= (i64)n)
            return 1;
        ++steps;
        const u8 opcode = in[pc];
        if (opcode == 0)
            goto finished;
        ++pc;

        unsigned reg = opcode & 7u;
        const u8 *operand = in + pc;
        usize remaining = n - (usize)pc;
        if (opcode == 1) {
            if (call_depth == 0)
                return 1;
            pc = returns[--call_depth];
        } else if (opcode <= 0x47) {
            switch (opcode >> 3) {
            case 1:
                if (data_depth == VM2_DATA_DEPTH)
                    return 1;
                data[data_depth++] = registers[reg];
                break;
            case 2:
                if (data_depth == 0)
                    return 1;
                registers[reg] = data[--data_depth];
                break;
            case 3:
                if (written == VM2_OUTPUT_LIMIT)
                    goto finished;
                ++written;
                break;
            case 4: {
                const unsigned count = decimal_length(registers[reg]);
                if (count > VM2_OUTPUT_LIMIT - written) {
                    written = VM2_OUTPUT_LIMIT;
                    goto finished;
                }
                written += count;
                break;
            }
            case 5:
                set_result_flags(&flags, ++registers[reg]);
                break;
            case 6:
                set_result_flags(&flags, --registers[reg]);
                break;
            case 7:
                registers[reg] = ~registers[reg];
                set_result_flags(&flags, registers[reg]);
                flags.carry = 0;
                break;
            case 8:
                registers[reg] = 0u - registers[reg];
                set_result_flags(&flags, registers[reg]);
                flags.carry = 0;
                break;
            default:
                return 1;
            }
        } else if (opcode <= 0x57) {
            usize width = opcode < 0x50 ? 1 : 2;
            if (remaining < width)
                return 1;
            u32 value = operand[0];
            if (width == 2)
                value |= (u32)operand[1] << 8;
            registers[reg] = value;
            pc += width;
        } else if (opcode >= 0x80 && opcode <= 0x86) {
            if (remaining == 0)
                return 1;
            i64 offset = signed_word(signed_byte(*operand));
            ++pc;
            int take;
            switch (opcode) {
            case 0x81: take = flags.zero; break;
            case 0x82: take = !flags.zero; break;
            case 0x83: take = flags.negative; break;
            case 0x84: take = flags.carry; break;
            case 0x85: take = !flags.carry; break;
            case 0x86:
                if (call_depth == VM2_CALL_DEPTH)
                    return 1;
                returns[call_depth++] = pc;
                /* Fall through to the unconditional branch. */
            default:
                take = 1;
                break;
            }
            if (take)
                pc += offset;
        } else if (opcode >= 0x88 && opcode <= 0x97) {
            if (remaining < 2)
                return 1;
            u32 base = registers[operand[0] & 7u];
            unsigned displacement = operand[1] & 63u;
            if (base >= VM2_MEMORY_SIZE - displacement)
                return 1;
            usize address = base + displacement;
            if (opcode < 0x90)
                registers[reg] = memory[address];
            else
                memory[address] = (u8)registers[reg];
            pc += 2;
        } else if ((opcode >= 0x58 && opcode <= 0x5c) ||
                   (opcode >= 0x60 && opcode <= 0x6a) ||
                   (opcode >= 0x70 && opcode <= 0x7a)) {
            int immediate = opcode == 0x5c || opcode >= 0x70;
            usize width = immediate ? 2 : 1;
            if (remaining < width)
                return 1;
            unsigned src = operand[0] & 7u;
            unsigned dst = immediate ? src : (operand[0] >> 4) & 7u;
            u32 right = immediate ? signed_byte(operand[1]) : registers[src];
            u32 left = registers[dst];
            pc += width;
            switch (opcode) {
            case 0x58:
                registers[dst] = right;
                break;
            case 0x59:
                registers[dst] = right;
                registers[src] = left;
                break;
            case 0x5a:
            case 0x5c:
                arithmetic(&flags, 1, left, right);
                break;
            case 0x5b:
                set_result_flags(&flags, left & right);
                flags.carry = 0;
                break;
            default: {
                unsigned operation = opcode & 15u;
                if (operation >= 9 && right == 0)
                    return 1;
                registers[dst] = arithmetic(&flags, operation, left, right);
                break;
            }
            }
        } else {
            return 1;
        }
    }

    exhausted = 1;
finished:
    for (unsigned i = 0; i < VM2_REGISTERS; ++i)
        digest = digest_mix(digest, registers[i]);
    digest = digest_mix(digest, flags.zero | (flags.negative << 1) | (flags.carry << 2));
    digest = digest_mix(digest, (u32)pc);
    digest = digest_mix(digest, steps);
    digest = digest_mix(digest, (u32)data_depth);
    for (unsigned i = 0; i < VM2_MEMORY_SIZE; ++i)
        digest = digest_mix(digest, memory[i]);
    digest = digest_mix(digest, (u32)written);
    digest = digest_mix(digest, exhausted);

    for (unsigned i = 0; i < 4; ++i)
        out[i] = (u8)(digest >> (8 * i));
    *len = 4;
    return 0;
}
