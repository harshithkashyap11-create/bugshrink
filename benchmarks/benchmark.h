#ifndef BUGSHRINK_BENCHMARK_H
#define BUGSHRINK_BENCHMARK_H

#include "bugshrink/bugshrink.h"

typedef struct {
    const char *name, *predicate;
    Format format;
    size_t records;
} Dataset;

bool build_dataset(const Dataset *, Bytes *);

#endif
