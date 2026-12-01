int bee_answer(const u8 *in, usize n, u8 *out, usize *len)
{
    enum { MAX_NODES = 16 };

    if (n == 0 || (n & 1u) == 0)
        return 1;

    const usize node_count = in[0];
    if (node_count == 0 || node_count > MAX_NODES)
        return 1;

    u32 predecessors[MAX_NODES] = {0};
    for (usize i = 1; i < n; i += 2) {
        const usize from = in[i];
        const usize to = in[i + 1];
        if (from >= node_count || to >= node_count)
            return 1;
        predecessors[to] |= 1u << from;
    }

    u32 remaining = (1u << node_count) - 1u;
    for (usize i = 0; i < node_count; ++i) {
        /* Prefer the largest node whose predecessors have all been emitted. */
        int node;
        for (node = (int)node_count - 1; node >= 0; --node) {
            const u32 bit = 1u << node;
            if ((remaining & bit) != 0 && (predecessors[node] & remaining) == 0)
                break;
        }
        if (node < 0)
            return 1;

        out[i] = (u8)node;
        remaining &= ~(1u << node);
    }

    *len = node_count;
    return 0;
}
