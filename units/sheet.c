enum {
    COLS = 8, ROWS = 16, SLOTS = COLS * ROWS, MAX_CELLS = 32,
    MAX_INPUT = 1024, MAX_FORMULA = 255, MAX_NESTING = 12, MAX_ARGS = 8
};

enum Kind {
    NUMBER, REFERENCE, RANGE, NEGATE, ADD, SUBTRACT, MULTIPLY, DIVIDE, MODULO,
    POWER, LESS, GREATER, EQUAL, NOT_EQUAL, LESS_EQUAL, GREATER_EQUAL,
    SUM, MINIMUM, MAXIMUM, COUNT, CONDITIONAL, ABSOLUTE
};

enum Status { VALUE, DIVISION_BY_ZERO, CIRCULAR, PENDING };

typedef struct { u32 value; u8 status; } Result;
typedef struct { u32 number; u16 left, right, next; u8 kind; } Formula;
typedef struct { Result result; u16 root; u8 visiting; } Cell;
typedef struct {
    Formula formulas[MAX_INPUT + 1];
    Cell cells[SLOTS];
    u16 used;
} Sheet;
typedef struct {
    Sheet *sheet;
    const u8 *pos, *end;
    unsigned depth, bytes;
} Parser;

static u8 peek(const Parser *p)
{
    return p->pos < p->end ? *p->pos : 0;
}

static void skip_spaces(Parser *p)
{
    while (peek(p) == ' ')
        ++p->pos;
}

static int take(Parser *p, u8 c)
{
    skip_spaces(p);
    if (peek(p) != c)
        return 0;
    ++p->pos;
    return 1;
}

static int digit(u8 c)
{
    return c >= '0' && c <= '9';
}

static int address(Parser *p)
{
    skip_spaces(p);
    if (p->end - p->pos < 2)
        return -1;
    const u8 *s = p->pos;
    unsigned col = (s[0] & ~0x20) - 'A';
    if (col >= COLS || s[1] < '1' || s[1] > '9')
        return -1;
    unsigned row = s[1] - '0';
    s += 2;
    if (s < p->end && digit(*s))
        row = row * 10 + (*s++ - '0');
    if (row > ROWS || (s < p->end && digit(*s)))
        return -1;
    p->pos = s;
    return col * ROWS + row - 1;
}

static u16 emit(Parser *p, Formula formula, unsigned size)
{
    /* Folding a minus into a literal can save four bytes. */
    if (p->bytes + size > MAX_FORMULA + 4)
        return 0;
    p->bytes += size;
    u16 id = ++p->sheet->used;
    p->sheet->formulas[id] = formula;
    return id;
}

static u16 expression(Parser *p, unsigned min_precedence);

static u16 argument(Parser *p, int ranges)
{
    const u8 *saved = p->pos;
    int a = ranges ? address(p) : -1;
    if (a < 0 || !take(p, ':')) {
        p->pos = saved;
        return expression(p, 1);
    }

    int b = address(p);
    if (b < 0)
        return 0;
    unsigned ac = a / ROWS, bc = b / ROWS, ar = a % ROWS, br = b % ROWS;
    u16 lo = (ac < bc ? ac : bc) * ROWS + (ar < br ? ar : br);
    u16 hi = (ac > bc ? ac : bc) * ROWS + (ar > br ? ar : br);
    return emit(p, (Formula){.kind = RANGE, .left = lo, .right = hi}, 3);
}

int memcmp(const void *, const void *, usize);

static u16 atom(Parser *p)
{
    if (digit(peek(p))) {
        u32 value = 0;
        do {
            u32 d = *p->pos++ - '0';
            if (value > (0x7fffffffu - d) / 10)
                return 0;
            value = value * 10 + d;
        } while (digit(peek(p)));
        return emit(p, (Formula){.kind = NUMBER, .number = value}, value < 16 ? 1 : 5);
    }

    if (take(p, '(')) {
        if (++p->depth > MAX_NESTING)
            return 0;
        u16 inner = expression(p, 1);
        --p->depth;
        return inner && take(p, ')') ? inner : 0;
    }
    int id = address(p);
    if (id >= 0)
        return emit(p, (Formula){.kind = REFERENCE, .left = (u16)id}, 2);

    static const char names[][6] = {"SUM", "MIN", "MAX", "COUNT", "IF", "ABS"};
    static const u8 lengths[] = {3, 3, 3, 5, 2, 3};
    for (unsigned f = 0; f < sizeof lengths; ++f) {
        if (p->end - p->pos < lengths[f] || memcmp(p->pos, names[f], lengths[f]))
            continue;
        p->pos += lengths[f];
        if (!take(p, '(') || ++p->depth > MAX_NESTING)
            return 0;
        enum Kind kind = SUM + f;
        u16 first = 0, previous = 0;
        unsigned args = 0;
        do {
            if (++args > MAX_ARGS)
                return 0;
            u16 arg = argument(p, kind <= COUNT);
            if (!arg)
                return 0;
            if (previous)
                p->sheet->formulas[previous].next = arg;
            else
                first = arg;
            previous = arg;
        } while (take(p, ','));
        if (!take(p, ')') || (kind == ABSOLUTE && args != 1) ||
            (kind == CONDITIONAL && args != 2 && args != 3))
            return 0;
        --p->depth;
        return emit(p, (Formula){.kind = kind, .left = first}, 2);
    }
    return 0;
}

static const u8 infix['>' + 1] = {
    ['+'] = ADD, ['-'] = SUBTRACT, ['*'] = MULTIPLY, ['/'] = DIVIDE,
    ['%'] = MODULO, ['='] = EQUAL, ['<'] = LESS, ['>'] = GREATER
};

static u16 expression(Parser *p, unsigned min_precedence)
{
    unsigned minuses = 0;
    while (take(p, '-') || take(p, '+'))
        minuses += p->pos[-1] == '-';

    u16 left = atom(p);
    if (left && take(p, '^')) {
        u16 right = expression(p, 4);
        left = right ? emit(p, (Formula){.kind = POWER, .left = left, .right = right}, 1) : 0;
    }
    if (!left)
        return 0;
    Formula *root = &p->sheet->formulas[left];
    if (root->kind == NUMBER) {
        if (minuses & 1u) {
            p->bytes -= root->number < 16 ? 1 : 5;
            root->number = 0u - root->number;
            p->bytes += root->number < 16 ? 1 : 5;
        }
    } else if (minuses) {
        left = emit(p, (Formula){.kind = NEGATE, .left = left, .number = minuses & 1u},
                    minuses);
    }

    while (left) {
        skip_spaces(p);
        u8 c = peek(p);
        if (c >= sizeof infix || !infix[c])
            return left;
        enum Kind op = infix[c];
        unsigned priority = op <= SUBTRACT ? 2 : (op <= MODULO ? 3 : 1);
        if (priority < min_precedence)
            return left;
        unsigned width = 1;
        if ((op == LESS || op == GREATER) && p->end - p->pos > 1) {
            u8 next = p->pos[1];
            if (next == '=' || (op == LESS && next == '>')) {
                width = 2;
                op = next == '>' ? NOT_EQUAL : (op == LESS ? LESS_EQUAL : GREATER_EQUAL);
            }
        }
        p->pos += width;
        u16 right = expression(p, priority + 1);
        left = right ? emit(p, (Formula){.kind = op, .left = left, .right = right}, 1) : 0;
    }
    return 0;
}

static int read_sheet(Sheet *sheet, const u8 *in, usize n)
{
    for (usize i = 0; i < n; ++i)
        if (in[i] == '\t' || (in[i] == '\r' && (i + 1 == n || in[i + 1] != '\n')))
            return 0;

    unsigned defined = 0;
    for (const u8 *line = in, *limit = in + n; line < limit;) {
        const u8 *end = line;
        while (end < limit && *end != '\n')
            ++end;
        const u8 *last = end > line && end[-1] == '\r' ? end - 1 : end;
        Parser p = {.sheet = sheet, .pos = line, .end = last};
        line = end < limit ? end + 1 : end;
        skip_spaces(&p);
        if (p.pos == p.end || peek(&p) == ';')
            continue;
        int id = address(&p);
        if (id < 0 || !take(&p, '='))
            return 0;
        u16 root = expression(&p, 1);
        if (!root || p.pos != p.end || p.bytes > MAX_FORMULA)
            return 0;
        if (!sheet->cells[id].root && ++defined > MAX_CELLS)
            return 0;
        sheet->cells[id] = (Cell){.result = {0, PENDING}, .root = root};
    }
    return 1;
}

static Result cell_value(const Sheet *sheet, unsigned id)
{
    const Cell *cell = &sheet->cells[id];
    if (cell->visiting)
        return (Result){0, CIRCULAR};
    return cell->result.status == PENDING ? (Result){id, PENDING} : cell->result;
}

static Result evaluate(const Sheet *sheet, u16 root);

static Result aggregate(const Sheet *sheet, const Formula *formula)
{
    u32 value = 0, count = 0;
    for (u16 id = formula->left; id; id = sheet->formulas[id].next) {
        const Formula *arg = &sheet->formulas[id];
        int range = arg->kind == RANGE;
        unsigned width = range ? arg->right / ROWS - arg->left / ROWS + 1 : 1;
        unsigned height = range ? arg->right % ROWS - arg->left % ROWS + 1 : 1;
        for (unsigned offset = 0; offset < width * height; ++offset) {
            unsigned cell = arg->left + offset / width + (offset % width) * ROWS;
            if (range && !sheet->cells[cell].root)
                continue;
            if (formula->kind != COUNT) {
                Result item = range ? cell_value(sheet, cell) : evaluate(sheet, id);
                if (item.status)
                    return item;
                if (formula->kind == SUM)
                    value += item.value;
                else if (!count ||
                         (formula->kind == MINIMUM && (i32)item.value < (i32)value) ||
                         (formula->kind == MAXIMUM && (i32)item.value > (i32)value))
                    value = item.value;
            }
            ++count;
        }
    }
    return (Result){formula->kind == COUNT ? count : value, VALUE};
}

static Result evaluate(const Sheet *sheet, u16 root)
{
    const Formula *f = &sheet->formulas[root];
    if (f->kind == NUMBER)
        return (Result){f->number, VALUE};
    if (f->kind == REFERENCE)
        return cell_value(sheet, f->left);
    if (f->kind >= SUM && f->kind <= COUNT)
        return aggregate(sheet, f);

    Result lhs = evaluate(sheet, f->left);
    if (lhs.status)
        return lhs;
    if (f->kind == CONDITIONAL) {
        u16 selected = sheet->formulas[f->left].next;
        if (!lhs.value)
            selected = sheet->formulas[selected].next;
        return evaluate(sheet, selected);
    }
    if (f->kind == NEGATE || f->kind == ABSOLUTE) {
        int negate = f->kind == NEGATE ? f->number != 0 : (i32)lhs.value < 0;
        return (Result){negate ? 0u - lhs.value : lhs.value, VALUE};
    }
    Result rhs = evaluate(sheet, f->right);
    if (rhs.status)
        return rhs;

    u32 x = lhs.value, y = rhs.value, value = 0;
    i64 a = (i32)x, b = (i32)y;
    if ((f->kind == DIVIDE || f->kind == MODULO) && !b)
        return (Result){0, DIVISION_BY_ZERO};
    switch (f->kind) {
    case ADD: value = x + y; break;
    case SUBTRACT: value = x - y; break;
    case MULTIPLY: value = x * y; break;
    case DIVIDE: value = (u32)(a / b); break;
    case MODULO: {
        i64 rem = a % b;
        if (rem && (rem < 0) != (b < 0))
            rem += b;
        value = (u32)rem;
        break;
    }
    case POWER:
        if (b >= 0) {
            value = 1;
            while (y) {
                if (y & 1u)
                    value *= x;
                x *= x;
                y >>= 1;
            }
        }
        break;
    case LESS: value = a < b; break;
    case GREATER: value = a > b; break;
    case EQUAL: value = x == y; break;
    case NOT_EQUAL: value = x != y; break;
    case LESS_EQUAL: value = a <= b; break;
    case GREATER_EQUAL: value = a >= b; break;
    default: break;
    }
    return (Result){value, VALUE};
}

int bee_answer(const u8 *in, usize n, u8 *out, usize *len)
{
    Sheet sheet = {0};
    if (n > MAX_INPUT || !read_sheet(&sheet, in, n))
        return 1;
    for (unsigned i = 0; i < SLOTS; ++i) {
        unsigned id = (i % COLS) * ROWS + i / COLS;
        if (sheet.cells[id].result.status != PENDING)
            continue;
        /* Evaluate pending references first, then resume with cached values. */
        u8 pending[MAX_CELLS];
        unsigned depth = 1;
        pending[0] = (u8)id;
        sheet.cells[id].visiting = 1;
        while (depth) {
            Cell *cell = &sheet.cells[pending[depth - 1]];
            Result r = evaluate(&sheet, cell->root);
            if (r.status == PENDING) {
                pending[depth++] = (u8)r.value;
                sheet.cells[r.value].visiting = 1;
            } else {
                cell->result = r;
                cell->visiting = 0;
                --depth;
            }
        }
    }
    usize used = 0;
    for (unsigned id = 0; id < SLOTS; ++id) {
        const Cell *cell = &sheet.cells[id];
        if (!cell->root)
            continue;
        Result r = cell->result;
        out[used++] = (u8)id;
        out[used++] = r.status == VALUE ? 0 : (r.status == DIVISION_BY_ZERO ? 0xd1 : 0xc7);
        if (r.status == VALUE)
            for (unsigned shift = 0; shift < 32; shift += 8)
                out[used++] = (u8)(r.value >> shift);
    }
    *len = used;
    return 0;
}
