
#include <stdlib.h>
#include <stdio.h>

#include "tredit.h"


const char *tredit_node_tag_names[TREDIT_NODE_TAGS] = { TREDIT_NODE_TAG_NAMES };


struct tredit_type *tredit_type_create(enum tredit_node_tag tag) {
    struct tredit_type *type = calloc(1, sizeof(*type));
    if (!type) {
        perror(__func__);
        fprintf(stderr, "Couldn't create type with tag '%s'\n",
            tredit_node_tag_names[tag]);
        return NULL;
    }
    type->tag = tag;
    return type;
}


struct tredit_node *tredit_node_create(struct tredit_type *type) {
    struct tredit_node *node = calloc(1, sizeof(*node));
    if (!node) {
        perror(__func__);
        fprintf(stderr, "Couldn't create node of type '%s'\n",
            tredit_node_tag_names[type->tag]);
        return NULL;
    }
    node->type = type;
    return node;
}


void tredit_type_cleanup(struct tredit_type *type) {
    switch (type->tag) {
        case TREDIT_NODE_TAG_OBJECT: {
            for (int i = 0; i < type->u.fields.entries.len; i++) {
                tredit_type_cleanup(type->u.fields.entries.elems[i]);
            }
        } break;
        case TREDIT_NODE_TAG_ARRAY: {
            tredit_type_cleanup(type->u.children);
        } break;
        default: break;
    }
}


void tredit_node_cleanup(struct tredit_node *node) {
    switch (node->type->tag) {
        case TREDIT_NODE_TAG_OBJECT: {
            for (int i = 0; i < node->u.fields.entries.len; i++) {
                tredit_node_cleanup(node->u.fields.entries.elems[i]);
            }
        } break;
        case TREDIT_NODE_TAG_ARRAY: {
            for (int i = 0; i < node->u.children.len; i++) {
                tredit_node_cleanup(node->u.children.elems[i]);
            }
        } break;
        default: break;
    }
}
