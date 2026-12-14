#include "bugshrink/bugshrink.h"

#include <stdlib.h>
#include <string.h>

static size_t storage_size(size_t size)
{
    return size / 8 + (size % 8 != 0);
}

bool bit_init(Bitset *set, size_t size, bool full)
{
    size_t bytes = storage_size(size);
    unsigned char *data = malloc(bytes ? bytes : 1);
    if (!data) return false;
    memset(data, full ? 255 : 0, bytes);
    if (full && size % 8) data[bytes - 1] = (unsigned char)((1u << (size % 8)) - 1);
    *set = (Bitset){data, size};
    return true;
}

bool bit_copy(Bitset *out, const Bitset *in)
{
    if (out == in) return true;
    Bitset copy = {0};
    if (!bit_init(&copy, in->size, false)) return false;
    if (in->size) memcpy(copy.data, in->data, storage_size(in->size));
    bit_free(out);
    *out = copy;
    return true;
}

bool bit_equal(const Bitset *a, const Bitset *b)
{
    return a->size == b->size && (!a->size || !memcmp(a->data, b->data, storage_size(a->size)));
}

bool bit_get(const Bitset *set, size_t index)
{
    return index < set->size && (set->data[index / 8] & (1u << (index % 8))) != 0;
}

void bit_set(Bitset *set, size_t index, bool value)
{
    if (index >= set->size) return;
    unsigned char mask = (unsigned char)(1u << (index % 8));
    if (value) set->data[index / 8] |= mask;
    else set->data[index / 8] &= (unsigned char)~mask;
}

size_t bit_count(const Bitset *set)
{
    size_t count = 0;
    for (size_t i = 0; i < storage_size(set->size); ++i) {
        unsigned char byte = set->data[i];
        while (byte) {
            byte &= (unsigned char)(byte - 1);
            ++count;
        }
    }
    return count;
}

void bit_free(Bitset *set)
{
    free(set->data);
    *set = (Bitset){0};
}
