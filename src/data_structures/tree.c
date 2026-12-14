#include "bugshrink/bugshrink.h"

#include <stdlib.h>

Node *tree_node(NodeKind kind, Node *parent, size_t id)
{
    Node *node = calloc(1, sizeof(*node));
    if (node) {
        node->kind = kind;
        node->parent = parent;
        node->id = id;
    }
    return node;
}

bool tree_add(Node *parent, Node *child)
{
    Vector children = {parent->children, parent->count, parent->capacity, sizeof(child)};
    if (!vec_push(&children, &child)) return false;
    parent->children = children.data;
    parent->count = children.len;
    parent->capacity = children.cap;
    return true;
}

void tree_free(Node *node)
{
    if (!node) return;
    for (size_t i = 0; i < node->count; ++i) tree_free(node->children[i]);
    free(node->children);
    free(node);
}
