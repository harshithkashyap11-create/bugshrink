#include "test_support.h"

void test_parsers(void)
{
    Input input;
    Bytes bytes = literal("");
    assert(input_parse(&input, &bytes, TEXT) && input.count == 0);
    input_free(&input);
    assert(input_parse(&input, &bytes, CSV) && input.count == 0);
    input_free(&input);
    assert(!input_parse(&input, &bytes, JSON));
    bytes = literal("a\r\n\nb");
    assert(input_parse(&input, &bytes, TEXT) && input.count == 3);
    input_free(&input);

    bytes = literal("id,val,note\r\n1,\"a,b\",\"one \"\"quote\"\"\nline\"\n2,,\r\n3,,");
    assert(input_parse(&input, &bytes, CSV) && input.count == 3 && input.columns == 3);
    Bitset bits = {0};
    Bytes result = {0};
    assert(bit_init(&bits, 3, false));
    assert(render_subset(&input, &bits, &result));
    expect_bytes(&result, "id,val,note\r\n");
    bytes_free(&result);
    bit_set(&bits, 1, true);
    assert(render_subset(&input, &bits, &result));
    expect_bytes(&result, "id,val,note\r\n2,,\r\n");
    bytes_free(&result);
    bit_free(&bits);
    input_free(&input);
    const char *bad_csv[] = {"a,b\n1", "a,b\n\"open,x", "a,b\nwhat\"x,y", "a,b\rx,y", "a,b\n\"x\"rest,y"};
    for (size_t i = 0; i < sizeof(bad_csv) / sizeof(*bad_csv); ++i) {
        bytes = literal(bad_csv[i]);
        assert(!input_parse(&input, &bytes, CSV));
    }

    bytes = literal(" { \"\\u0061\": [\"\\uD83D\\uDE00\", -12.5e-09, true, null], \"z\": \"x\\n\\\"\" }");
    assert(input_parse(&input, &bytes, JSON) && input.count == 2 && json_kept_key(&input, "a"));
    assert(input.root->children[0]->parent == input.root);
    assert(emit_json(&bytes, input.root, SIZE_MAX, NULL, NULL, &result));
    expect_bytes(&result, "{\"\\u0061\":[\"\\uD83D\\uDE00\",-12.5e-09,true,null],\"z\":\"x\\n\\\"\"}");
    Input roundtrip;
    assert(input_parse(&roundtrip, &result, JSON) && roundtrip.root->count == 2);
    input_free(&roundtrip);
    input_free(&input);
    bytes_free(&result);

    const char *bad_json[] = {"[,1]", "[1,]", "{\"b\" 1}", "01", "1e+", "[]{}", "\"\\uD800\"",
                              "\"\\q\"", "\"abc\ndef\"", "\"\300\257\"", "\"\355\240\200\""};
    for (size_t i = 0; i < sizeof(bad_json) / sizeof(*bad_json); ++i) {
        bytes = literal(bad_json[i]);
        assert(!input_parse(&input, &bytes, JSON));
    }
}
