#include "../test_support.h"

void test_exhaustive(void)
{
    test_table(EXHAUSTIVE, "0xEA", "0", "A\n", true, MIN_VERIFIED);
    test_table(EXHAUSTIVE, "0x81", "0", "", true, MIN_VERIFIED);
    test_table(EXHAUSTIVE, "0x82", "1", "A\n", false, MIN_INCONCLUSIVE);
    test_table(EXHAUSTIVE, "0x80", "0", "A\nB\nC\n", true, MIN_VERIFIED);
}
