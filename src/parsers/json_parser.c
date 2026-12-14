#include "bugshrink/bugshrink.h"

#include <string.h>

typedef struct { const Bytes *raw; size_t at, next_id; } Parser;

static unsigned char peek(const Parser *parser)
{
    return parser->at < parser->raw->len ? parser->raw->data[parser->at] : 0;
}

static bool take(Parser *parser, unsigned char expected)
{
    if (peek(parser) != expected) return false;
    ++parser->at;
    return true;
}

static void whitespace(Parser *parser)
{
    unsigned char next = peek(parser);
    while (next == ' ' || next == '\n' || next == '\r' || next == '\t') {
        ++parser->at;
        next = peek(parser);
    }
}

static bool hex_quad(Parser *parser, unsigned *value)
{
    *value = 0;
    for (unsigned i = 0; i < 4; ++i) {
        unsigned char c = peek(parser);
        unsigned digit;
        if (c >= '0' && c <= '9') digit = c - '0';
        else if (c >= 'a' && c <= 'f') digit = c - 'a' + 10u;
        else if (c >= 'A' && c <= 'F') digit = c - 'A' + 10u;
        else return false;
        *value = (*value << 4) | digit;
        ++parser->at;
    }
    return true;
}

static bool escaped(Parser *parser, unsigned *point)
{
    unsigned char c = peek(parser);
    if (!c) return false;
    ++parser->at;
    switch (c) {
    case '"': case '/': case '\\': *point = c; return true;
    case 'b': *point = '\b'; return true;
    case 'f': *point = '\f'; return true;
    case 'n': *point = '\n'; return true;
    case 'r': *point = '\r'; return true;
    case 't': *point = '\t'; return true;
    case 'u':
        if (!hex_quad(parser, point)) return false;
        if (*point >= 0xd800 && *point <= 0xdbff) {
            unsigned low;
            if (!take(parser, '\\') || !take(parser, 'u') || !hex_quad(parser, &low) ||
                low < 0xdc00 || low > 0xdfff) return false;
            *point = 0x10000 + ((*point - 0xd800) << 10) + (low - 0xdc00);
        }
        return !(*point >= 0xdc00 && *point <= 0xdfff);
    default: return false;
    }
}

static bool character(Parser *parser, unsigned *point)
{
    unsigned char c = peek(parser);
    if (c < 0x20) return false;
    ++parser->at;
    if (c == '\\') return escaped(parser, point);
    if (c < 0x80) { *point = c; return true; }
    unsigned trailing, minimum;
    if (c >= 0xc2 && c <= 0xdf) { trailing = 1; minimum = 0x80; *point = c & 0x1fu; }
    else if (c >= 0xe0 && c <= 0xef) { trailing = 2; minimum = 0x800; *point = c & 0x0fu; }
    else if (c >= 0xf0 && c <= 0xf4) { trailing = 3; minimum = 0x10000; *point = c & 0x07u; }
    else return false;
    for (unsigned i = 0; i < trailing; ++i) {
        c = peek(parser);
        if ((c & 0xc0u) != 0x80u) return false;
        *point = (*point << 6) | (c & 0x3fu);
        ++parser->at;
    }
    return *point >= minimum && *point <= 0x10ffff && !(*point >= 0xd800 && *point <= 0xdfff);
}

static bool string(Parser *parser, Span *span)
{
    span->start = parser->at;
    if (!take(parser, '"')) return false;
    unsigned point;
    while (!take(parser, '"')) if (!character(parser, &point)) return false;
    span->end = parser->at;
    return true;
}

static bool digits(Parser *parser)
{
    size_t start = parser->at;
    while (peek(parser) >= '0' && peek(parser) <= '9') ++parser->at;
    return parser->at != start;
}

static bool number(Parser *parser)
{
    (void)take(parser, '-');
    if (!take(parser, '0') && !digits(parser)) return false;
    if (take(parser, '.') && !digits(parser)) return false;
    if (take(parser, 'e') || take(parser, 'E')) {
        if (!take(parser, '+')) (void)take(parser, '-');
        return digits(parser);
    }
    return true;
}

static bool literal(Parser *parser, const char *text)
{
    size_t length = strlen(text);
    if (length > parser->raw->len - parser->at ||
        memcmp(parser->raw->data + parser->at, text, length)) return false;
    parser->at += length;
    return true;
}

static Node *value(Parser *, Node *, unsigned);

static bool container(Parser *parser, Node *node, unsigned depth)
{
    unsigned char end = node->kind == OBJECT ? '}' : ']';
    ++parser->at;
    whitespace(parser);
    if (take(parser, end)) return true;
    for (;;) {
        Span key = {0};
        if (node->kind == OBJECT) {
            if (!string(parser, &key)) return false;
            whitespace(parser);
            if (!take(parser, ':')) return false;
        }
        Node *child = value(parser, node, depth + 1);
        if (!child || !tree_add(node, child)) {
            tree_free(child);
            return false;
        }
        child->key = key;
        whitespace(parser);
        if (take(parser, end)) return true;
        if (!take(parser, ',')) return false;
        whitespace(parser);
    }
}

static Node *value(Parser *parser, Node *parent, unsigned depth)
{
    if (depth > 256) return NULL;
    whitespace(parser);
    size_t start = parser->at;
    NodeKind kind;
    switch (peek(parser)) {
    case '{': kind = OBJECT; break;
    case '[': kind = ARRAY; break;
    case '"': kind = STRING; break;
    case 't': kind = TRUE_VALUE; break;
    case 'f': kind = FALSE_VALUE; break;
    case 'n': kind = NULL_VALUE; break;
    default: kind = NUMBER; break;
    }
    Node *node = tree_node(kind, parent, parser->next_id++);
    if (!node) return NULL;
    bool valid;
    switch (kind) {
    case OBJECT: case ARRAY: valid = container(parser, node, depth); break;
    case STRING: valid = string(parser, &node->token); break;
    case NUMBER: valid = number(parser); break;
    case TRUE_VALUE: valid = literal(parser, "true"); break;
    case FALSE_VALUE: valid = literal(parser, "false"); break;
    default: valid = literal(parser, "null"); break;
    }
    if (!valid) { tree_free(node); return NULL; }
    node->token = (Span){start, parser->at};
    return node;
}

Node *parse_json(const Bytes *raw)
{
    Parser parser = {raw, 0, 0};
    Node *node = value(&parser, NULL, 0);
    whitespace(&parser);
    if (parser.at == raw->len) return node;
    tree_free(node);
    return NULL;
}

bool json_key_equal(const Bytes *raw, Span key, const char *name)
{
    if (!key.end) return false;
    Parser key_parser = {raw, key.start + 1, 0};
    const unsigned char *plain = (const unsigned char *)name;
    while (key_parser.at < key.end - 1) {
        unsigned point;
        if (!character(&key_parser, &point)) return false;
        unsigned char encoding[4];
        size_t length;
        if (point < 0x80) { encoding[0] = (unsigned char)point; length = 1; }
        else {
            length = point < 0x800 ? 2u : (point < 0x10000 ? 3u : 4u);
            for (size_t i = length - 1; i > 0; --i) {
                encoding[i] = (unsigned char)(0x80u | (point & 0x3fu));
                point >>= 6;
            }
            const unsigned char prefix[] = {0, 0, 0xc0, 0xe0, 0xf0};
            encoding[0] = (unsigned char)(prefix[length] | point);
        }
        for (size_t i = 0; i < length; ++i) {
            if (!*plain || *plain != encoding[i]) return false;
            ++plain;
        }
    }
    return *plain == 0;
}

static bool emit_span(const Bytes *raw, Span span, Bytes *out)
{
    return bytes_add(out, raw->data + span.start, span.end - span.start);
}

bool emit_json(const Bytes *raw, const Node *node, size_t edit, const char *replacement,
               const Bitset *root_subset, Bytes *out)
{
    if (node->id == edit && replacement) return bytes_add(out, replacement, strlen(replacement));
    if (node->kind != OBJECT && node->kind != ARRAY) return emit_span(raw, node->token, out);
    const char *open = node->kind == OBJECT ? "{" : "[";
    const char *close = node->kind == OBJECT ? "}" : "]";
    if (!bytes_add(out, open, 1)) return false;
    bool first = true;
    for (size_t i = 0; i < node->count; ++i) {
        const Node *child = node->children[i];
        if ((root_subset && !bit_get(root_subset, i)) || (child->id == edit && !replacement)) continue;
        if (!first && !bytes_add(out, ",", 1)) return false;
        first = false;
        if (root_subset) {
            size_t start = node->kind == OBJECT ? child->key.start : child->token.start;
            if (!emit_span(raw, (Span){start, child->token.end}, out)) return false;
        } else if (node->kind == OBJECT &&
            (!emit_span(raw, child->key, out) || !bytes_add(out, ":", 1))) return false;
        if (!root_subset && !emit_json(raw, child, edit, replacement, NULL, out)) return false;
    }
    return bytes_add(out, close, 1);
}
