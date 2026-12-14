#include "bugshrink/bugshrink.h"

double calculate_metrics(size_t original, size_t reduced)
{
    return original ? (1.0 - (double)reduced / (double)original) * 100.0 : 0.0;
}
