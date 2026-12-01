enum {
    COLS = 8,
    ROWS = 16,
    MAX_CELLS = 32,
    MAX_INPUT = 1024,
    MAX_FORMULA = 255,
    MAX_NESTING = 12,
    MAX_ARGUMENTS = 8,
    /* An outer minus can shorten a five-byte literal to one byte. */
    COMPILE_CAP = MAX_FORMULA + 4
};

enum Opcode {
    ADD = 0x01, SUBTRACT = 0x02, MULTIPLY = 0x03, DIVIDE = 0x04, MODULO = 0x05,
    POWER = 0x06, LESS = 0x07, GREATER = 0x08, EQUAL = 0x09, NOT_EQUAL = 0x0a,
    LESS_EQUAL = 0x0b, GREATER_EQUAL = 0x0c, NEGATE = 0x0e,
    INTEGER = 0x31, SMALL_INTEGER = 0x40, REFERENCE = 0x52, RANGE = 0x5a,
    SUM = 0x71, MINIMUM = 0x72, MAXIMUM = 0x73, COUNT = 0x74, IF = 0x75, ABS = 0x76
};

struct Parser {
    const u8 *pos;
    const u8 *end;
    unsigned depth;
    unsigned used;
    u8 code[COMPILE_CAP];
};

struct Cell {
    u8 length;
    u8 code[MAX_FORMULA];
};

static u8 peek(const struct Parser *p)
{
    return p->pos < p->end ? *p->pos : 0;
}

static void skip_spaces(struct Parser *p)
{
    while (peek(p) == ' ')
        ++p->pos;
}

static int take(struct Parser *p, u8 c)
{
    skip_spaces(p);
    if (peek(p) != c)
        return 0;
    ++p->pos;
    return 1;
}

static int is_digit(u8 c)
{
    return c >= '0' && c <= '9';
}

static int read_address(struct Parser *p)
{
    skip_spaces(p);
    if (p->end - p->pos < 2)
        return -1;

    const u8 *s = p->pos;
    const unsigned col = (s[0] & ~0x20) - 'A';
    if (col >= COLS || s[1] < '1' || s[1] > '9')
        return -1;

    unsigned row = s[1] - '0';
    s += 2;
    if (s < p->end && is_digit(*s))
        row = row * 10 + (*s++ - '0');
    if (row > ROWS || (s < p->end && is_digit(*s)))
        return -1;

    p->pos = s;
    return col * ROWS + row - 1;
}

static int emit(struct Parser *p, u8 byte)
{
    if (p->used == COMPILE_CAP)
        return 0;
    p->code[p->used++] = byte;
    return 1;
}

static int emit_integer(struct Parser *p, u32 value)
{
    if (value < 16)
        return emit(p, SMALL_INTEGER + (u8)value);
    if (!emit(p, INTEGER))
        return 0;
    for (unsigned shift = 0; shift < 32; shift += 8)
        if (!emit(p, (u8)(value >> shift)))
            return 0;
    return 1;
}

static int literal_at(const struct Parser *p, unsigned start, u32 *value)
{
    const u8 *code = p->code + start;
    const unsigned length = p->used - start;
    if (length == 1 && code[0] >= SMALL_INTEGER && code[0] < SMALL_INTEGER + 16) {
        *value = code[0] - SMALL_INTEGER;
        return 1;
    }
    if (length != 5 || code[0] != INTEGER)
        return 0;
    *value = (u32)code[1] | (u32)code[2] << 8 | (u32)code[3] << 16 | (u32)code[4] << 24;
    return 1;
}

static int expression(struct Parser *p, unsigned min_precedence);

static int argument(struct Parser *p, int allow_range)
{
    if (allow_range) {
        const u8 *saved = p->pos;
        const int from = read_address(p);
        if (from >= 0 && take(p, ':')) {
            const int to = read_address(p);
            if (to < 0)
                return 0;
            const unsigned from_col = from / ROWS, to_col = to / ROWS;
            const unsigned from_row = from % ROWS, to_row = to % ROWS;
            const unsigned left = from_col < to_col ? from_col : to_col;
            const unsigned right = from_col > to_col ? from_col : to_col;
            const unsigned top = from_row < to_row ? from_row : to_row;
            const unsigned bottom = from_row > to_row ? from_row : to_row;
            return emit(p, RANGE) && emit(p, (u8)(left * ROWS + top)) &&
                   emit(p, (u8)(right * ROWS + bottom));
        }
        p->pos = saved;
    }
    return expression(p, 1);
}

static int function_call(struct Parser *p)
{
    static const struct {
        char name[6];
        u8 length;
        u8 opcode;
    } functions[] = {
        {"SUM", 3, SUM}, {"MIN", 3, MINIMUM}, {"MAX", 3, MAXIMUM},
        {"COUNT", 5, COUNT}, {"IF", 2, IF}, {"ABS", 3, ABS}
    };

    for (usize i = 0; i < sizeof functions / sizeof functions[0]; ++i) {
        const unsigned length = functions[i].length;
        if (p->end - p->pos < length)
            continue;
        unsigned matched = 0;
        while (matched < length && p->pos[matched] == functions[i].name[matched])
            ++matched;
        if (matched != length)
            continue;

        p->pos += length;
        if (!take(p, '(') || ++p->depth > MAX_NESTING)
            return 0;
        const u8 opcode = functions[i].opcode;
        unsigned args = 0;
        do {
            if (++args > MAX_ARGUMENTS || !argument(p, opcode <= COUNT))
                return 0;
        } while (take(p, ','));

        if (!take(p, ')') || (opcode == IF && args != 2 && args != 3) ||
            (opcode == ABS && args != 1))
            return 0;
        --p->depth;
        return emit(p, opcode) && emit(p, (u8)args);
    }
    return 0;
}

static int atom(struct Parser *p)
{
    skip_spaces(p);
    if (is_digit(peek(p))) {
        u32 value = 0;
        do {
            const u32 digit = *p->pos++ - '0';
            if (value > (0x7fffffffu - digit) / 10)
                return 0;
            value = value * 10 + digit;
        } while (is_digit(peek(p)));
        return emit_integer(p, value);
    }

    if (take(p, '(')) {
        if (++p->depth > MAX_NESTING || !expression(p, 1) || !take(p, ')'))
            return 0;
        --p->depth;
        return 1;
    }

    const int address = read_address(p);
    if (address >= 0)
        return emit(p, REFERENCE) && emit(p, (u8)address);
    return function_call(p);
}

static int operand(struct Parser *p)
{
    unsigned minuses = 0;
    while (take(p, '-') || take(p, '+'))
        minuses += p->pos[-1] == '-';

    const unsigned start = p->used;
    if (!atom(p))
        return 0;
    /* Power is right-associative and binds before the preceding signs. */
    if (take(p, '^') && (!operand(p) || !emit(p, POWER)))
        return 0;

    u32 value;
    if (minuses && literal_at(p, start, &value)) {
        if (minuses % 2 == 0)
            return 1;
        p->used = start;
        return emit_integer(p, 0u - value);
    }
    for (unsigned i = 0; i < minuses; ++i)
        if (!emit(p, NEGATE))
            return 0;
    return 1;
}

static int expression(struct Parser *p, unsigned min_precedence)
{
    static const u8 operators['>' + 1] = {
        ['+'] = ADD, ['-'] = SUBTRACT, ['*'] = MULTIPLY, ['/'] = DIVIDE, ['%'] = MODULO,
        ['='] = EQUAL, ['<'] = LESS, ['>'] = GREATER
    };

    if (!operand(p))
        return 0;
    for (;;) {
        skip_spaces(p);
        const u8 c = peek(p);
        if (c >= sizeof operators || operators[c] == 0)
            return 1;

        u8 opcode = operators[c];
        const unsigned precedence = opcode <= SUBTRACT ? 2 : opcode <= MODULO ? 3 : 1;
        if (precedence < min_precedence)
            return 1;
        ++p->pos;

        if (opcode == LESS || opcode == GREATER) {
            if (peek(p) == '=') {
                opcode = opcode == LESS ? LESS_EQUAL : GREATER_EQUAL;
                ++p->pos;
            } else if (opcode == LESS && peek(p) == '>') {
                opcode = NOT_EQUAL;
                ++p->pos;
            }
        }
        if (!expression(p, precedence + 1) || !emit(p, opcode))
            return 0;
    }
}

int bee_answer(const u8 *in, usize n, u8 *out, usize *len)
{
    if (n > MAX_INPUT)
        return 1;
    for (usize i = 0; i < n; ++i)
        if (in[i] == '\t' || (in[i] == '\r' && (i + 1 == n || in[i + 1] != '\n')))
            return 1;

    u8 slots[ROWS * COLS];
    for (unsigned i = 0; i < ROWS * COLS; ++i)
        slots[i] = MAX_CELLS;
    struct Cell cells[MAX_CELLS];
    unsigned defined = 0;

    for (const u8 *line = in, *limit = in + n; line < limit;) {
        const u8 *end = line;
        while (end < limit && *end != '\n')
            ++end;
        struct Parser p;
        p.pos = line;
        p.end = end > line && end[-1] == '\r' ? end - 1 : end;
        p.depth = 0;
        p.used = 0;
        line = end < limit ? end + 1 : end;

        skip_spaces(&p);
        if (p.pos == p.end || peek(&p) == ';')
            continue;
        const int address = read_address(&p);
        if (address < 0 || !take(&p, '=') || !expression(&p, 1) ||
            p.pos != p.end || p.used > MAX_FORMULA)
            return 1;

        if (slots[address] == MAX_CELLS) {
            if (defined == MAX_CELLS)
                return 1;
            slots[address] = (u8)defined++;
        }
        struct Cell *cell = &cells[slots[address]];
        cell->length = (u8)p.used;
        for (unsigned i = 0; i < p.used; ++i)
            cell->code[i] = p.code[i];
    }

    usize used = 0;
    for (unsigned row = 0; row < ROWS; ++row) {
        for (unsigned col = 0; col < COLS; ++col) {
            const unsigned address = col * ROWS + row;
            const u8 slot = slots[address];
            if (slot == MAX_CELLS)
                continue;
            const struct Cell *cell = &cells[slot];
            if (BEE_OUT_MAX - used < cell->length + 2u)
                return 1;
            out[used++] = (u8)address;
            out[used++] = cell->length;
            for (unsigned i = 0; i < cell->length; ++i)
                out[used++] = cell->code[i];
        }
    }
    *len = used;
    return 0;
}
