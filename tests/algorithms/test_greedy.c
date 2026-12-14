#include "../test_support.h"

void test_greedy(void)
{
    test_table(GREEDY, "0xEA", "0", "B\nC\n", false, MIN_VERIFIED);
    test_table(GREEDY, "0xB0", "0", "A\nC\n", false, MIN_REDUCIBLE);
    test_table(ITERATIVE, "0xB0", "0", "C\n", false, MIN_VERIFIED);
}
