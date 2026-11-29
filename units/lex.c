enum {
    IDENTIFIER_TAG = 0x5a,
    INTEGER_TAG = 0x3c,
    MAX_IDENTIFIER_LENGTH = 8,
    MAX_TOKENS = 1024,
    TOKEN_OUTPUT_RESERVE = 15
};

static const struct {
    char spelling[MAX_IDENTIFIER_LENGTH + 1];
    u8 tag;
} keywords[] = {
    {"let", 0x91},
    {"if", 0x17},
    {"else", 0xa4},
    {"while", 0x62},
    {"print", 0x0e},
    {"fn", 0xc9},
    {"return", 0x48},
    {"out", 0x0e}
};

static const struct punctuation {
    u8 single_tag;
    u8 suffix;
    u8 pair_tag;
} punctuation['}' + 1] = {
    ['!'] = {0xe7, '=', 0x84},
    ['%'] = {0xde, 0, 0},
    ['&'] = {0, '&', 0x98},
    ['('] = {0xab, 0, 0},
    [')'] = {0x72, 0, 0},
    ['*'] = {0xb5, 0, 0},
    ['+'] = {0x23, 0, 0},
    [','] = {0x31, 0, 0},
    ['-'] = {0x7f, 0, 0},
    ['/'] = {0x06, 0, 0},
    [';'] = {0x5f, 0, 0},
    ['<'] = {0x51, '=', 0xf2},
    ['='] = {0x40, '=', 0x39},
    ['>'] = {0x2d, '=', 0x6b},
    ['{'] = {0x0b, 0, 0},
    ['|'] = {0, '|', 0x15},
    ['}'] = {0xcd, 0, 0}
};

static int is_lowercase(u8 c)
{
    return c >= 'a' && c <= 'z';
}

static int is_digit(u8 c)
{
    return c >= '0' && c <= '9';
}

static u8 word_tag(const u8 *word, usize length)
{
    for (usize k = 0; k < sizeof keywords / sizeof keywords[0]; ++k) {
        const char *spelling = keywords[k].spelling;
        usize matched = 0;
        while (matched < length && word[matched] == spelling[matched])
            ++matched;
        if (matched == length && spelling[matched] == '\0')
            return keywords[k].tag;
    }
    return IDENTIFIER_TAG;
}

int bee_answer(const u8 *in, usize n, u8 *out, usize *len)
{
    usize pos = 0;
    usize used = 0;
    usize tokens = 0;

    while (pos < n) {
        u8 c = in[pos];
        if (c == ' ' || c == '\t' || c == '\n') {
            ++pos;
            continue;
        }
        if (c == '#') {
            do {
                ++pos;
            } while (pos < n && in[pos] != '\n');
            continue;
        }

        /* The reference reserves 15 bytes before starting each token. */
        if (tokens == MAX_TOKENS || used > BEE_OUT_MAX - TOKEN_OUTPUT_RESERVE)
            return 1;
        ++tokens;

        if (is_lowercase(c)) {
            usize start = pos++;
            while (pos < n && (is_lowercase(in[pos]) || is_digit(in[pos])))
                ++pos;
            usize length = pos - start;
            if (length > MAX_IDENTIFIER_LENGTH)
                return 1;

            u8 tag = word_tag(in + start, length);
            out[used++] = tag;
            if (tag == IDENTIFIER_TAG) {
                out[used++] = (u8)length;
                for (usize i = start; i < pos; ++i)
                    out[used++] = in[i];
            }
        } else if (is_digit(c)) {
            u64 value = 0;
            do {
                value = value * 10 + (in[pos++] - '0');
                if (value > 0x7fffffff)
                    return 1;
            } while (pos < n && is_digit(in[pos]));

            out[used++] = INTEGER_TAG;
            for (unsigned shift = 0; shift < 32; shift += 8)
                out[used++] = (u8)(value >> shift);
        } else {
            if (c >= sizeof punctuation / sizeof punctuation[0])
                return 1;
            const struct punctuation *entry = &punctuation[c];
            u8 tag = entry->single_tag;
            ++pos;
            if (entry->pair_tag && pos < n && in[pos] == entry->suffix) {
                tag = entry->pair_tag;
                ++pos;
            }
            if (tag == 0)
                return 1;
            out[used++] = tag;
        }
    }

    *len = used;
    return 0;
}
