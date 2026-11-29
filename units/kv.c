enum { KV_SLOTS = 16, KV_CAPACITY = 12, KV_KEY_MAX = 8 };
enum slot_state { EMPTY, LIVE, DELETED };

struct kv_slot {
    u8 state;
    u8 recent;
    u8 key_len;
    u8 key[KV_KEY_MAX];
    u16 value;
};

void *memcpy(void *dest, const void *src, usize n);
int memcmp(const void *a, const void *b, usize n);

static unsigned key_index(const u8 *key, unsigned key_len)
{
    u32 hash = key_len ^ 0x6c8e9cf5u;
    for (unsigned i = 0; i < key_len; ++i) {
        hash = (hash ^ key[i]) * 0x2f0b3a49u;
        hash ^= hash >> 15;
    }
    return hash & (KV_SLOTS - 1);
}

static struct kv_slot *find_key(struct kv_slot *slots, unsigned index,
                                const u8 *key, unsigned key_len)
{
    for (unsigned i = 0; i < KV_SLOTS; ++i) {
        struct kv_slot *slot = &slots[index];
        if (slot->state == EMPTY)
            break;
        if (slot->state == LIVE && slot->key_len == key_len &&
            memcmp(slot->key, key, key_len) == 0)
            return slot;
        index = (index + 3) & (KV_SLOTS - 1);
    }
    return 0;
}

static struct kv_slot *choose_victim(struct kv_slot *slots, unsigned *hand)
{
    for (;;) {
        struct kv_slot *slot = &slots[*hand];
        *hand = (*hand + 1) & (KV_SLOTS - 1);
        if (slot->state == LIVE) {
            if (!slot->recent)
                return slot;
            slot->recent = 0;
        }
    }
}

int bee_answer(const u8 *in, usize n, u8 *out, usize *len)
{
    struct kv_slot slots[KV_SLOTS] = {{0}};
    unsigned count = 0, hand = 0;
    usize pos = 0, written = 0;

    while (pos < n) {
        u8 op = in[pos++];
        if (op == 4) {
            for (unsigned i = 0; i < KV_SLOTS; ++i)
                slots[i].state = EMPTY;
            count = 0;
            continue;
        }
        if (written == BEE_OUT_MAX)
            return 1;
        if (op == 5) {
            out[written++] = (u8)count;
            continue;
        }
        if (op < 1 || op > 3 || pos == n)
            return 1;
        unsigned key_len = in[pos++];
        if (key_len == 0 || key_len > KV_KEY_MAX || n - pos < key_len)
            return 1;
        const u8 *key = in + pos;
        pos += key_len;

        unsigned index = key_index(key, key_len);
        struct kv_slot *slot = find_key(slots, index, key, key_len);
        if (op == 3) {
            out[written++] = slot != 0;
            if (slot) {
                slot->state = DELETED;
                --count;
            }
        } else if (op == 2) {
            out[written++] = slot != 0;
            if (slot) {
                if (written > BEE_OUT_MAX - 2)
                    return 1;
                slot->recent = 1;
                out[written++] = (u8)slot->value;
                out[written++] = (u8)(slot->value >> 8);
            }
        } else {
            if (n - pos < 2)
                return 1;
            u16 value = (u16)(in[pos] | ((u16)in[pos + 1] << 8));
            pos += 2;
            if (slot) {
                out[written++] = 1;
            } else {
                if (count == KV_CAPACITY) {
                    struct kv_slot *victim = choose_victim(slots, &hand);
                    if (2u + victim->key_len > BEE_OUT_MAX - written)
                        return 1;
                    out[written++] = 2;
                    out[written++] = victim->key_len;
                    memcpy(out + written, victim->key, victim->key_len);
                    written += victim->key_len;
                    victim->state = DELETED;
                } else {
                    ++count;
                    out[written++] = 0;
                }

                while (slots[index].state == LIVE)
                    index = (index + 3) & (KV_SLOTS - 1);
                slot = &slots[index];
                slot->state = LIVE;
                slot->key_len = (u8)key_len;
                memcpy(slot->key, key, key_len);
            }
            slot->value = value;
            slot->recent = 1;
        }
    }
    *len = written;
    return 0;
}
