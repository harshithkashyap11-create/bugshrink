#ifndef BUGSHRINK_TEST_SUPPORT_H
#define BUGSHRINK_TEST_SUPPORT_H

#include "bugshrink/bugshrink.h"
#include <assert.h>
#include <string.h>

static inline Bytes literal(const char *text)
{
    return (Bytes){.data = (unsigned char *)text, .len = strlen(text)};
}

static inline void expect_bytes(const Bytes *bytes, const char *want)
{
    assert(bytes->len == strlen(want));
    assert(!bytes->len || !memcmp(bytes->data, want, bytes->len));
}

void test_table(Algorithm, const char *, const char *, const char *, bool, Minimality);
void test_exhaustive(void);
void test_greedy(void);
void test_ddmin(void);
void test_backtracking(void);
void test_branch_bound(void);
void test_hierarchical(void);
void test_adaptive(void);
void test_data_structures(void);
void test_parsers(void);
void test_execution(void);
void test_oracle(void);
void test_cache_budget(void);

#endif
