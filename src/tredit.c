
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
                struct tredit_type *subtype = ptr_map_get_i(&type->u.fields, i);
                tredit_type_cleanup(subtype);
                free(subtype);
            }
            ptr_map_cleanup(&type->u.fields);
        } break;
        case TREDIT_NODE_TAG_ARRAY: {
            if (type->u.children_type) {
                tredit_type_cleanup(type->u.children_type);
                free(type->u.children_type);
            }
        } break;
        default: break;
    }
}


void tredit_node_cleanup(struct tredit_node *node) {
    switch (node->type->tag) {
        case TREDIT_NODE_TAG_OBJECT: {
            for (int i = 0; i < node->u.fields.entries.len; i++) {
                struct tredit_node *subnode = ptr_map_get_i(&node->u.fields, i);
                tredit_node_cleanup(subnode);
                free(subnode);
            }
            ptr_map_cleanup(&node->u.fields);
        } break;
        case TREDIT_NODE_TAG_ARRAY: {
            for (int i = 0; i < node->u.children.len; i++) {
                struct tredit_node *subnode = node->u.children.elems[i];
                tredit_node_cleanup(subnode);
                free(subnode);
            }
            ptr_array_cleanup(&node->u.children);
        } break;
        default: break;
    }
}
