#include "bugshrink/bugshrink.h"

#include <stdlib.h>
#include <string.h>

struct CacheEntry {
    CacheEntry *next;
    uint64_t hash;
    size_t len;
    OracleResult result;
    unsigned char data[];
};

uint64_t hash_bytes(const Bytes *bytes)
{
    uint64_t hash = UINT64_C(14695981039346656037);
    for (size_t i = 0; i < bytes->len; ++i)
        hash = (hash ^ bytes->data[i]) * UINT64_C(1099511628211);
    return hash;
}

bool cache_get(const Cache *cache, const Bytes *bytes, uint64_t hash, OracleResult *result)
{
    if (!cache->cap) return false;
    for (CacheEntry *entry = cache->buckets[hash % cache->cap]; entry; entry = entry->next) {
        if (entry->hash == hash && entry->len == bytes->len &&
            (!bytes->len || !memcmp(entry->data, bytes->data, bytes->len))) {
            *result = entry->result;
            return true;
        }
    }
    return false;
}

static bool resize(Cache *cache, size_t new_capacity)
{
    CacheEntry **buckets = calloc(new_capacity, sizeof(*buckets));
    if (!buckets) return false;
    for (size_t i = 0; i < cache->cap; ++i) {
        CacheEntry *entry = cache->buckets[i];
        while (entry) {
            CacheEntry *next = entry->next;
            size_t index = entry->hash % new_capacity;
            entry->next = buckets[index];
            buckets[index] = entry;
            entry = next;
        }
    }
    free(cache->buckets);
    cache->buckets = buckets;
    cache->cap = new_capacity;
    return true;
}

void cache_put(Cache *cache, const Bytes *bytes, uint64_t hash, OracleResult result)
{
    const size_t cache_limit = 64u * 1024u * 1024u;
    if (bytes->len > cache_limit - sizeof(CacheEntry) - cache->bytes) return;
    if (!cache->cap && !resize(cache, 16)) return;
    if (cache->count >= cache->cap && cache->cap < (1u << 20))
        (void)resize(cache, cache->cap * 2);
    CacheEntry *entry = malloc(sizeof(*entry) + bytes->len);
    if (!entry) return;
    size_t index = hash % cache->cap;
    *entry = (CacheEntry){cache->buckets[index], hash, bytes->len, result};
    if (bytes->len) memcpy(entry->data, bytes->data, bytes->len);
    cache->buckets[index] = entry;
    ++cache->count;
    cache->bytes += sizeof(*entry) + bytes->len;
}

void cache_free(Cache *cache)
{
    for (size_t i = 0; i < cache->cap; ++i) {
        while (cache->buckets[i]) {
            CacheEntry *entry = cache->buckets[i];
            cache->buckets[i] = entry->next;
            free(entry);
        }
    }
    free(cache->buckets);
    *cache = (Cache){0};
}
