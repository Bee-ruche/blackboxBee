/* The parser uses the accepted pexpr grammar and builds the expression tree. */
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
    OR, AND, EQ, NE, LT, LE, GT, GE, ADD, SUB, MUL, DIV, MOD,
    ABSOLUTE, MINIMUM, MAXIMUM, MIX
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

struct Token {
    enum Kind kind;
    u32 value;                  /* Integer value or the start of a name. */
    u8 name_length;
};

struct Node {
    struct Token token;
    u16 children[MAX_ARGUMENTS];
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
    parser->nodes[id] = (struct Node){.token = token};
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

static i64 signed_word(u32 word)
{
    return word <= 0x7fffffffu ? (i64)word : (i64)word - 4294967296LL;
}

int memcmp(const void *, const void *, usize);

static enum Kind builtin(const struct Parser *parser, const struct Node *node)
{
    static const char names[][4] = {"abs", "min", "max", "mix"};
    if (node->token.name_length != 3)
        return INVALID;

    const u8 *name = parser->input + node->token.value;
    for (unsigned i = 0; i < sizeof names / sizeof names[0]; ++i)
        if (node->arity == (i == 0 ? 1 : 2) && memcmp(name, names[i], 3) == 0)
            return ABSOLUTE + i;
    return INVALID;
}

static u32 apply(enum Kind kind, u32 left, u32 right)
{
    const i64 a = signed_word(left), b = signed_word(right);
    switch (kind) {
    case NEGATE: return 0u - left;
    case NOT: return left == 0;
    case ABSOLUTE: return a < 0 ? 0u - left : left;
    case OR:
    case AND: return right != 0;
    case EQ: return left == right;
    case NE: return left != right;
    case LT: return a < b;
    case LE: return a <= b;
    case GT: return a > b;
    case GE: return a >= b;
    case ADD: return left + right;
    case SUB: return left - right;
    case MUL: return left * right;
    case DIV: return (u32)(a / b);
    case MOD: return (u32)(a % b);
    case MINIMUM: return a < b ? left : right;
    case MAXIMUM: return a > b ? left : right;
    case MIX: return (left * 31u) ^ right;
    default: return 0;
    }
}

struct Evaluation {
    u32 left;
    u16 id;
    u8 next_child;
};

static int evaluate(const struct Parser *parser, u32 *result)
{
    struct Evaluation frames[MAX_TOKENS];
    frames[0] = (struct Evaluation){.id = parser->values[0]};
    unsigned depth = 1;
    u32 value = 0;

    while (depth != 0) {
        struct Evaluation *frame = &frames[depth - 1];
        const struct Node *node = &parser->nodes[frame->id];
        enum Kind kind = node->token.kind;
        if (kind == NUMBER) {
            value = node->token.value;
        } else {
            if (kind == CALL)
                kind = builtin(parser, node);
            if (kind == NAME || kind == INVALID)
                return 1;

            const int short_circuit = (kind == OR && value != 0) || (kind == AND && value == 0);
            if (frame->next_child == 0 ||
                (frame->next_child == 1 && node->arity == 2 && !short_circuit)) {
                frame->left = value;
                const u16 id = node->children[frame->next_child++];
                frames[depth++] = (struct Evaluation){.id = id};
                continue;
            }

            if ((kind == DIV || kind == MOD) && value == 0)
                return 1;
            const u32 left = frame->next_child == 1 ? value : frame->left;
            value = apply(kind, left, value);
        }
        --depth;
    }
    *result = value;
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

    u32 value;
    if (parse(&parser) || evaluate(&parser, &value))
        return 1;
    for (unsigned i = 0; i < 4; ++i)
        out[i] = (u8)(value >> (8 * i));
    *len = 4;
    return 0;
}
