/* The hash of a specialisation key (TEV: 96 words, XF: 26), shared by the renderer and src/tools/tev_spec.py (key_hash). Four
 * lanes of "xor the word in, multiply", each taking every fourth word (a chain of 24 multiplies for a TEV key, against 384 for the
 * byte-wise FNV-1a it replaces, which cost the render thread about 2 us a state), then folded and avalanched. Pack version 2. */
#ifndef FZGX_SPEC_HASH_H
#define FZGX_SPEC_HASH_H

#include <stdint.h>

static inline uint64_t fzgx_spec_hash(const uint32_t *w, unsigned n)
{
    const uint64_t k = 0x9E3779B97F4A7C15ull;
    uint64_t h[4] = {0x243F6A8885A308D3ull, 0x13198A2E03707344ull, 0xA4093822299F31D0ull, 0x082EFA98EC4E6C89ull};
    unsigned i = 0;
    for (; i + 4 <= n; i += 4) {
        h[0] = (h[0] ^ w[i]) * k;
        h[1] = (h[1] ^ w[i + 1]) * k;
        h[2] = (h[2] ^ w[i + 2]) * k;
        h[3] = (h[3] ^ w[i + 3]) * k;
    }
    for (; i < n; i++) h[i & 3] = (h[i & 3] ^ w[i]) * k;
    uint64_t x = h[0];
    for (unsigned j = 1; j < 4; j++) x = (x ^ x >> 32) * 0xC2B2AE3D27D4EB4Full + h[j];
    x ^= x >> 33;
    x *= 0xFF51AFD7ED558CCDull;
    x ^= x >> 29;
    return x;
}

#endif
