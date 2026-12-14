#include "bugshrink/bugshrink.h"

bool partition(const Bitset *set, size_t chunks, size_t index, bool complement, Bitset *trial)
{
    size_t count = bit_count(set);
    if (!chunks || chunks > count || index >= chunks || trial->size != set->size) return false;
    size_t remainder = count % chunks;
    size_t begin = (count / chunks) * index + (index < remainder ? index : remainder);
    size_t end = begin + count / chunks + (index < remainder);
    size_t ordinal = 0;
    for (size_t i = 0; i < set->size; ++i) {
        bool retained = bit_get(set, i), inside = false;
        if (retained) {
            inside = ordinal >= begin && ordinal < end;
            ++ordinal;
        }
        bit_set(trial, i, retained && (inside != complement));
    }
    return true;
}
