#include "../test_support.h"
#include "cli/cli.h"

static void hierarchy(const char *source, const char *wanted, Format format, char **target)
{
    Bytes raw = literal(source);
    Input input;
    assert(input_parse(&input, &raw, format));
    Config config = default_config();
    config.format = format;
    config.algorithm = HIERARCHICAL;
    config.input = "fixture";
    config.target = target;
    config.target_count = 2;
    config.expect_exit = 1;
    config.expect_stderr = format == CSV ? "QUOTED_RECORD_FAILURE" : "NESTED_FAILURE";
    config.keep_json_key = format == JSON ? "outer" : NULL;
    config.quiet = true;
    ReductionContext context;
    assert(context_init(&context, &config, &input));
    assert(reduction_run(&context, false) == 0);
    assert(context.final == FAIL && context.structured);
    expect_bytes(&context.best, wanted);
    context_free(&context);
    input_free(&input);
}

void test_hierarchical(void)
{
    char *csv[] = {"bin/examples/04_structured_csv", "{input}", NULL};
    hierarchy("id,note,comment\r\n1,ok,x\r\n2,\"trigger,quoted\",irrelevant\r\n",
              "id,note,comment\r\n,\"trigger,quoted\",\r\n", CSV, csv);
    char *json[] = {"bin/examples/07_hierarchical_json", "{input}", NULL};
    hierarchy("{\"outer\": {\"xs\": [12,13], \"trigger\": true}, \"junk\": \"foo\"}",
              "{\"outer\":{\"trigger\":true}}", JSON, json);
}
