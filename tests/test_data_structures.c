#include "test_support.h"

void test_data_structures(void)
{
    Vector data = {.width = sizeof(int)};
    int one = 1, two = 2, three = 3;
    assert(vec_push(&data, &one) && vec_push(&data, &three) && vec_insert(&data, 1, &two));
    assert(*(int *)vec_at(&data, 1) == 2);
    vec_remove(&data, 1);
    assert(data.len == 2 && *(int *)vec_at(&data, 1) == 3);
    assert(!vec_reserve(&data, SIZE_MAX));
    assert(!vec_at(&data, 2));
    vec_free(&data);

    Bitset packed = {0}, copy = {0};
    assert(bit_init(&packed, 257, true));
    assert(bit_count(&packed) == 257);
    bit_set(&packed, 256, false);
    assert(bit_copy(&copy, &packed));
    assert(bit_equal(&copy, &packed) && bit_count(&copy) == 256);
    assert(!bit_get(&copy, 257));
    bit_set(&copy, 0, false);
    assert(!bit_equal(&copy, &packed));
    bit_free(&copy);
    bit_free(&packed);

    Bytes bytes = {0};
    assert(bytes_add(&bytes, "ok", 2));
    assert(!bytes_add(&bytes, "x", SIZE_MAX));
    expect_bytes(&bytes, "ok");
    bytes_free(&bytes);
}
