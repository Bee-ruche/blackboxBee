enum {
    HEAP_BLOCKS = 1024,
    HEAP_BYTES = 4088,
    HEAP_HEADER = 4,
    HEAP_HANDLES = 256,
    HEAP_END = 0xffff
};

struct heap_block {
    u16 offset;
    u16 size;
    u16 next;
    u8 used;
};

static unsigned next_block(const struct heap_block *block)
{
    return block->next == HEAP_END ? 0 : block->next;
}

static unsigned find_block(const struct heap_block *blocks, unsigned start,
                           unsigned size)
{
    unsigned index = start;
    do {
        const struct heap_block *block = &blocks[index];
        if (!block->used && block->size >= size)
            return index;
        index = next_block(block);
    } while (index != start);
    return HEAP_END;
}

int bee_answer(const u8 *in, usize n, u8 *out, usize *len)
{
    struct heap_block blocks[HEAP_BLOCKS];
    u16 handles[HEAP_HANDLES];
    usize issued = 0, pos = 0, written = 0;
    unsigned allocated_blocks = 1, search_start = 0;

    blocks[0] = (struct heap_block){ HEAP_HEADER, HEAP_BYTES, HEAP_END, 0 };
    for (unsigned i = 0; i < HEAP_HANDLES; ++i)
        handles[i] = HEAP_END;

    while (pos < n) {
        u8 op = in[pos++];
        if (op == 1) {
            if (n - pos < 2 || written > BEE_OUT_MAX - 2)
                return 1;
            unsigned requested = in[pos] | ((unsigned)in[pos + 1] << 8);
            unsigned size = (requested + HEAP_HEADER + 7u) & ~7u;
            unsigned result = HEAP_END;
            pos += 2;
            if (requested != 0 && size <= HEAP_BYTES) {
                unsigned index = find_block(blocks, search_start, size);
                if (index != HEAP_END) {
                    struct heap_block *block = &blocks[index];
                    unsigned remainder = block->size - size;
                    if (remainder >= 16 && allocated_blocks < HEAP_BLOCKS) {
                        blocks[allocated_blocks] = (struct heap_block){
                            (u16)(block->offset + size), (u16)remainder,
                            block->next, 0
                        };
                        block->size = (u16)size;
                        block->next = (u16)allocated_blocks++;
                    }
                    block->used = 1;
                    if (issued < HEAP_HANDLES)
                        handles[issued] = (u16)index;
                    search_start = next_block(block);
                    result = block->offset + HEAP_HEADER;
                }
            }
            ++issued;
            out[written++] = (u8)result;
            out[written++] = (u8)(result >> 8);
        } else if (op == 2) {
            if (pos == n || written == BEE_OUT_MAX)
                return 1;
            unsigned handle = in[pos++];
            unsigned index = handles[handle];
            if (index == HEAP_END) {
                out[written++] = 1;
                continue;
            }

            handles[handle] = HEAP_END;
            struct heap_block *block = &blocks[index];
            block->used = 0;
            /* Freeing joins only the immediate free successor. */
            unsigned next = block->next;
            if (next != HEAP_END && !blocks[next].used) {
                block->size += blocks[next].size;
                block->next = blocks[next].next;
                if (search_start == next)
                    search_start = index;
            }
            out[written++] = 0;
        } else {
            return 1;
        }
    }
    *len = written;
    return 0;
}
