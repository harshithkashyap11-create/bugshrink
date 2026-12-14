#include "../test_support.h"

void test_ddmin(void)
{
    test_table(DDMIN, "0xA0", "0", "A\nC\n", false, MIN_VERIFIED);
    test_table(DDMIN, "0xC0", "0", "B\nC\n", false, MIN_VERIFIED);
    test_table(DDMIN, "0xFF", "0", "", false, MIN_VERIFIED);

    Bitset original = {0}, trial = {0};
    assert(bit_init(&original, 8, true) && bit_init(&trial, 8, false));
    bit_set(&original, 2, false);
    assert(partition(&original, 3, 0, false, &trial) && bit_count(&trial) == 3);
    assert(bit_get(&trial, 0) && bit_get(&trial, 1) && bit_get(&trial, 3));
    assert(partition(&original, 3, 2, true, &trial) && bit_count(&trial) == 5);
    assert(!bit_get(&trial, 6) && !bit_get(&trial, 7));
    assert(!partition(&original, 3, 3, false, &trial));
    bit_free(&original);
    bit_free(&trial);
}
