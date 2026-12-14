#include "benchmark.h"

bool build_dataset(const Dataset *dataset, Bytes *out)
{
    uint32_t state = UINT32_C(0x42c0ffee);
    if (dataset->format == CSV && !bytes_printf(out, "id,value\r\n")) return false;
    if (dataset->format == JSON) return bytes_printf(out,
        "{\"meta\":{\"rows\":[4,1,8],\"enabled\":false},\"outer\":{\"noise\":[7,8],\"trigger\":true},\"comment\":\"irrelevant\"}\n");
    for (size_t i = 0; i < dataset->records; ++i) {
        state = state * UINT32_C(1664525) + UINT32_C(1013904223);
        const char *tag = NULL;
        if (dataset->predicate[0] == 'a' && i < 3) tag = i == 0 ? "A" : (i == 1 ? "B" : "C");
        if (dataset->predicate[0] == 'n' && i < 4)
            tag = i == 0 ? "A" : (i == 1 ? "N" : (i == 2 ? "B" : "C"));
        if (dataset->predicate[0] == 'i') {
            if (i == dataset->records / 4) tag = "B";
            if (i == dataset->records * 3 / 4) tag = "C";
        }
        if (dataset->predicate[0] == 's' && i == dataset->records / 2) tag = "A";
        if (dataset->predicate[0] == 't' && i == dataset->records / 2) tag = "WAIT";
        if (dataset->format == CSV) {
            if (!bytes_printf(out, "%zu,%s\r\n", i, i == dataset->records / 2 ? "BAD" : "\"ok,value\""))
                return false;
        } else if (tag ? !bytes_printf(out, "%s\n", tag) : !bytes_printf(out, "noise-%08x\n", (unsigned)state))
            return false;
    }
    return true;
}
