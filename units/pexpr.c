enum {
    MAX_TOKENS = 1024,
    MAX_NAME_LENGTH = 8,
    MAX_ARGUMENTS = 8,
    MAX_GROUP_DEPTH = 16,
    MAX_UNARY_DEPTH = 64
};

enum Kind {
    END, INVALID, OPEN, CLOSE, COMMA,
    NUMBER, NAME, CALL, NEGATE, NOT,
    OR, AND, EQ, NE, LT, LE, GT, GE, ADD, SUB, MUL, DIV, MOD
};

static const u8 precedence[] = {
    [OR] = 1,
    [AND] = 2,
    [EQ] = 3, [NE] = 3,
    [LT] = 4, [LE] = 4, [GT] = 4, [GE] = 4,
    [ADD] = 5, [SUB] = 5,
    [MUL] = 6, [DIV] = 6, [MOD] = 6,
    [NEGATE] = 7, [NOT] = 7
};

static const u8 tags[] = {
    [NUMBER] = 0xc2, [NAME] = 0x0d, [CALL] = 0xa7,
    [NEGATE] = 0x59, [NOT] = 0xf6,
    [OR] = 0x37, [AND] = 0x9e, [EQ] = 0x05, [NE] = 0xba,
    [LT] = 0x76, [LE] = 0x2c, [GT] = 0xd3, [GE] = 0x58,
    [ADD] = 0x61, [SUB] = 0x1f, [MUL] = 0xe8, [DIV] = 0x92, [MOD] = 0x4d
};

struct Token {
    enum Kind kind;
    u32 value;                  /* Integer value or the start of a name. */
    u8 name_length;
};

struct Node {
    u32 value;
    u16 children[MAX_ARGUMENTS];
    u8 kind;
    u8 name_length;
    u8 arity;
};

struct Operator {
    u16 call;                   /* The node being built for a CALL marker. */
    u8 kind;
};

struct Parser {
    const u8 *input;
    usize size;
    usize pos;
    unsigned token_count;
    unsigned depth;

    /* Each entry in any of these arrays corresponds to a source token. */
    struct Node nodes[MAX_TOKENS];
    struct Operator operators[MAX_TOKENS];
    u16 values[MAX_TOKENS];
    unsigned node_count;
    unsigned operator_count;
    unsigned value_count;
};

static int is_digit(u8 c)
{
    return c >= '0' && c <= '9';
}

static int is_lower(u8 c)
{
    return c >= 'a' && c <= 'z';
}

static int is_keyword(const u8 *name, usize length)
{
    static const char keywords[][7] = {
        "let", "if", "else", "while", "print", "fn", "return", "out"
    };

    for (usize i = 0; i < sizeof keywords / sizeof keywords[0]; ++i) {
        const char *word = keywords[i];
        usize j = 0;
        while (j < length && word[j] != '\0' && name[j] == word[j])
            ++j;
        if (j == length && word[j] == '\0')
            return 1;
    }
    return 0;
}

static int take(struct Parser *parser, u8 c)
{
    if (parser->pos == parser->size || parser->input[parser->pos] != c)
        return 0;
    ++parser->pos;
    return 1;
}

static struct Token next_token(struct Parser *parser)
{
    const u8 *in = parser->input;
    const usize n = parser->size;
    while (parser->pos < n) {
        const u8 c = in[parser->pos];
        if (c == '#') {
            do {
                ++parser->pos;
            } while (parser->pos < n && in[parser->pos] != '\n');
        } else if (c == ' ' || c == '\t' || c == '\n') {
            ++parser->pos;
        } else {
            break;
        }
    }

    if (parser->pos == n)
        return (struct Token){END, 0, 0};
    if (parser->token_count == MAX_TOKENS)
        return (struct Token){INVALID, 0, 0};
    ++parser->token_count;

    const usize start = parser->pos++;
    const u8 c = in[start];
    struct Token token = {INVALID, 0, 0};
    if (is_lower(c)) {
        while (parser->pos < n && (is_lower(in[parser->pos]) || is_digit(in[parser->pos])))
            ++parser->pos;
        const usize length = parser->pos - start;
        if (length <= MAX_NAME_LENGTH && !is_keyword(in + start, length))
            token = (struct Token){NAME, start, (u8)length};
    } else if (is_digit(c)) {
        u32 value = 0;
        usize pos = start;
        do {
            const u32 digit = in[pos++] - '0';
            if (value > (0x7fffffffu - digit) / 10)
                return token;
            value = value * 10 + digit;
        } while (pos < n && is_digit(in[pos]));
        parser->pos = pos;
        token = (struct Token){NUMBER, value, 0};
    } else {
        switch (c) {
        case '(': token.kind = OPEN; break;
        case ')': token.kind = CLOSE; break;
        case ',': token.kind = COMMA; break;
        case '+': token.kind = ADD; break;
        case '-': token.kind = SUB; break;
        case '*': token.kind = MUL; break;
        case '/': token.kind = DIV; break;
        case '%': token.kind = MOD; break;
        case '<': token.kind = take(parser, '=') ? LE : LT; break;
        case '>': token.kind = take(parser, '=') ? GE : GT; break;
        case '!': token.kind = take(parser, '=') ? NE : NOT; break;
        case '=': token.kind = take(parser, '=') ? EQ : INVALID; break;
        case '&': token.kind = take(parser, '&') ? AND : INVALID; break;
        case '|': token.kind = take(parser, '|') ? OR : INVALID; break;
        }
    }
    return token;
}

static u16 new_node(struct Parser *parser, struct Token token)
{
    const u16 id = (u16)parser->node_count++;
    struct Node *node = &parser->nodes[id];
    node->kind = (u8)token.kind;
    node->value = token.value;
    node->name_length = token.name_length;
    node->arity = 0;
    return id;
}

static void push_operator(struct Parser *parser, enum Kind kind, u16 call)
{
    parser->operators[parser->operator_count++] = (struct Operator){call, (u8)kind};
}

static void reduce_operator(struct Parser *parser)
{
    const enum Kind kind = parser->operators[--parser->operator_count].kind;
    const u16 id = new_node(parser, (struct Token){kind, 0, 0});
    struct Node *node = &parser->nodes[id];
    if (kind == NEGATE || kind == NOT) {
        node->arity = 1;
        node->children[0] = parser->values[--parser->value_count];
        --parser->depth;
    } else {
        node->arity = 2;
        node->children[1] = parser->values[--parser->value_count];
        node->children[0] = parser->values[--parser->value_count];
    }
    parser->values[parser->value_count++] = id;
}

static int parse(struct Parser *parser)
{
    int need_operand = 1;
    struct Token token = next_token(parser);

    for (;;) {
        const enum Kind kind = token.kind;
        if (need_operand) {
            if (kind == SUB || kind == NOT) {
                if (++parser->depth > MAX_UNARY_DEPTH)
                    return 1;
                push_operator(parser, kind == SUB ? NEGATE : NOT, 0);
            } else if (kind == OPEN) {
                if (++parser->depth > MAX_GROUP_DEPTH)
                    return 1;
                push_operator(parser, OPEN, 0);
            } else if (kind == NAME || kind == NUMBER) {
                struct Token atom = token;
                token = next_token(parser);
                if (kind == NAME && token.kind == OPEN) {
                    atom.kind = CALL;
                    const u16 call = new_node(parser, atom);
                    token = next_token(parser);
                    if (token.kind != CLOSE) {
                        push_operator(parser, CALL, call);
                        continue;
                    }
                    parser->values[parser->value_count++] = call;
                    token = next_token(parser);
                } else {
                    parser->values[parser->value_count++] = new_node(parser, atom);
                }
                need_operand = 0;
                continue;
            } else {
                return 1;
            }
        } else if (kind >= OR && kind <= MOD) {
            while (parser->operator_count != 0 &&
                   precedence[parser->operators[parser->operator_count - 1].kind] >= precedence[kind])
                reduce_operator(parser);
            push_operator(parser, kind, 0);
            need_operand = 1;
        } else if (kind == CLOSE || kind == COMMA || kind == END) {
            while (parser->operator_count != 0 &&
                   precedence[parser->operators[parser->operator_count - 1].kind] != 0)
                reduce_operator(parser);

            if (kind == END)
                return parser->operator_count != 0 || parser->value_count != 1;
            if (parser->operator_count == 0)
                return 1;

            const struct Operator marker = parser->operators[parser->operator_count - 1];
            if (marker.kind == OPEN) {
                if (kind != CLOSE)
                    return 1;
                --parser->depth;
                --parser->operator_count;
            } else {
                struct Node *call = &parser->nodes[marker.call];
                call->children[call->arity++] = parser->values[--parser->value_count];
                if (kind == COMMA) {
                    if (call->arity == MAX_ARGUMENTS)
                        return 1;
                    need_operand = 1;
                } else {
                    --parser->operator_count;
                    parser->values[parser->value_count++] = marker.call;
                }
            }
        } else {
            return 1;
        }
        token = next_token(parser);
    }
}

static int write_tree(struct Parser *parser, u8 *out, usize *len)
{
    /* Reuse the value stack to visit nodes in prefix order. */
    usize used = 0;
    while (parser->value_count != 0) {
        const struct Node *node = &parser->nodes[parser->values[--parser->value_count]];
        if (used == BEE_OUT_MAX)
            return 1;
        out[used++] = tags[node->kind];

        if (node->kind == NUMBER) {
            if (BEE_OUT_MAX - used < 4)
                return 1;
            for (unsigned shift = 0; shift < 32; shift += 8)
                out[used++] = (u8)(node->value >> shift);
        } else if (node->kind == NAME || node->kind == CALL) {
            const usize overhead = node->kind == CALL ? 2 : 1;
            if (BEE_OUT_MAX - used < overhead + node->name_length)
                return 1;
            out[used++] = node->name_length;
            for (usize i = 0; i < node->name_length; ++i)
                out[used++] = parser->input[node->value + i];
            if (node->kind == CALL)
                out[used++] = node->arity;
        }
        for (unsigned i = node->arity; i != 0; --i)
            parser->values[parser->value_count++] = node->children[i - 1];
    }
    *len = used;
    return 0;
}

int bee_answer(const u8 *in, usize n, u8 *out, usize *len)
{
    struct Parser parser;
    parser.input = in;
    parser.size = n;
    parser.pos = 0;
    parser.token_count = 0;
    parser.depth = 0;
    parser.node_count = 0;
    parser.operator_count = 0;
    parser.value_count = 0;

    if (parse(&parser))
        return 1;
    return write_tree(&parser, out, len);
}
