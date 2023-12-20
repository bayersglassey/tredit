#include <stdio.h>
#include <stdlib.h>

#include "tredit.h"


#define _CALL(_VALUE) { \
    int _value = _VALUE; \
    if (_value == 3) return 0; /* 3: don't recurse into current node */ \
    if (_value) return _value; /* 1 or 2: end the entire walk */ \
}


int tredit_type_walk(struct tredit_type *type, struct tredit_type *parent, int i, const char *name, int depth, tredit_type_walk_func *func, void *data) {
    if (!type) return 0;
    _CALL(func(type, parent, i, name, depth, data))
    switch (type->tag) {
        case TREDIT_NODE_TAG_OBJECT:
        case TREDIT_NODE_TAG_UNION: {
            for (int i = 0; i < type->u.fields.entries.len; i++) {
                struct tredit_type *subtype = ptr_map_get_i(&type->u.fields, i);
                const char *name = ptr_map_get_name_i(&type->u.fields, i);
                _CALL(tredit_type_walk(subtype, type, i, name, depth + 1, func, data))
            }
        } break;
        case TREDIT_NODE_TAG_ARRAY: {
            _CALL(tredit_type_walk(type->u.children_type, type, -1, NULL, depth + 1, func, data))
        } break;
        case TREDIT_NODE_TAG_REF: {
            _CALL(tredit_type_walk(type->u.child_type, type, -1, NULL, depth + 1, func, data))
        } break;
        default: break;
    }
    return 0;
}


int tredit_node_walk(struct tredit_node *node, struct tredit_node *parent, int i, const char *name, int depth, tredit_node_walk_func *func, void *data) {
    if (!node) return 0;
    _CALL(func(node, parent, i, name, depth, data))
    switch (node->tag) {
        case TREDIT_NODE_TAG_OBJECT: {
            for (int i = 0; i < node->u.fields.entries.len; i++) {
                struct tredit_node *subnode = ptr_map_get_i(&node->u.fields, i);
                const char *name = ptr_map_get_name_i(&node->u.fields, i);
                _CALL(tredit_node_walk(subnode, node, i, name, depth + 1, func, data))
            }
        } break;
        case TREDIT_NODE_TAG_ARRAY: {
            for (int i = 0; i < node->u.children.len; i++) {
                struct tredit_node *subnode = node->u.children.elems[i];
                _CALL(tredit_node_walk(subnode, node, i, NULL, depth + 1, func, data))
            }
        } break;
        case TREDIT_NODE_TAG_UNION: {
            struct tredit_node *subnode = node->u.u.child;
            const char *name = node->u.u.tag;
            struct tredit_type *type = tredit_type_deref(node->type);
            int i = type? ptr_map_indexof(&type->u.fields, name): 0;
            _CALL(tredit_node_walk(subnode, node, i, name, depth + 1, func, data))
        } break;
        default: break;
    }

    return 0;
}
