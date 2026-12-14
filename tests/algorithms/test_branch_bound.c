#include "../test_support.h"

void test_branch_bound(void)
{
    test_table(BOUND, "0xEA", "0", "A\n", true, MIN_VERIFIED);
    test_table(BOUND, "0xA0", "0", "A\nC\n", true, MIN_VERIFIED);
    test_table(BOUND, "0x81", "0", "", true, MIN_VERIFIED);
    test_table(BOUND, "0x82", "1", "A\n", false, MIN_INCONCLUSIVE);
}
