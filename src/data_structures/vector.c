#include "bugshrink/bugshrink.h"

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

bool vec_reserve(Vector *vector, size_t count)
{
    if (count <= vector->cap) return true;
    if (!vector->width || count > SIZE_MAX / vector->width) return false;
    size_t capacity = vector->cap ? vector->cap : 8;
    while (capacity < count) {
        if (capacity > SIZE_MAX / vector->width / 2) {
            capacity = count;
            break;
        }
        capacity *= 2;
    }
    if (capacity > SIZE_MAX / vector->width) capacity = count;
    void *data = realloc(vector->data, capacity * vector->width);
    if (!data) return false;
    vector->data = data;
    vector->cap = capacity;
    return true;
}

bool vec_insert(Vector *vector, size_t index, const void *item)
{
    if (index > vector->len || vector->len == SIZE_MAX ||
        !vec_reserve(vector, vector->len + 1)) return false;
    unsigned char *slot = (unsigned char *)vector->data + index * vector->width;
    memmove(slot + vector->width, slot, (vector->len - index) * vector->width);
    memcpy(slot, item, vector->width);
    ++vector->len;
    return true;
}

bool vec_push(Vector *vector, const void *item)
{
    return vec_insert(vector, vector->len, item);
}

void vec_remove(Vector *vector, size_t index)
{
    unsigned char *slot = vec_at(vector, index);
    if (!slot) return;
    --vector->len;
    memmove(slot, slot + vector->width, (vector->len - index) * vector->width);
}

void *vec_at(const Vector *vector, size_t index)
{
    if (index >= vector->len) return NULL;
    return (unsigned char *)vector->data + index * vector->width;
}

void vec_free(Vector *vector)
{
    free(vector->data);
    *vector = (Vector){0};
}

bool bytes_add(Bytes *bytes, const void *data, size_t count)
{
    if (bytes->len == SIZE_MAX || count > SIZE_MAX - bytes->len - 1) return false;
    Vector storage = {bytes->data, bytes->len, bytes->cap, 1};
    if (!vec_reserve(&storage, bytes->len + count + 1)) return false;
    bytes->data = storage.data;
    bytes->cap = storage.cap;
    if (count) memcpy(bytes->data + bytes->len, data, count);
    bytes->len += count;
    bytes->data[bytes->len] = 0;
    return true;
}

bool bytes_copy(Bytes *out, const Bytes *in)
{
    Bytes copy = {0};
    if (!bytes_add(&copy, in->data, in->len)) return false;
    bytes_free(out);
    *out = copy;
    return true;
}

void bytes_free(Bytes *bytes)
{
    free(bytes->data);
    *bytes = (Bytes){0};
}

bool bytes_printf(Bytes *bytes, const char *format, ...)
{
    va_list args, copy;
    va_start(args, format);
    va_copy(copy, args);
    int length = vsnprintf(NULL, 0, format, copy);
    va_end(copy);
    Vector storage = {bytes->data, bytes->len, bytes->cap, 1};
    bool ok = length >= 0 && bytes->len < SIZE_MAX - (size_t)length &&
              vec_reserve(&storage, bytes->len + (size_t)length + 1);
    if (ok) {
        bytes->data = storage.data;
        bytes->cap = storage.cap;
        vsnprintf((char *)bytes->data + bytes->len, (size_t)length + 1, format, args);
        bytes->len += (size_t)length;
    }
    va_end(args);
    return ok;
}
