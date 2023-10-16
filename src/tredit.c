
#include <limits.h>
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
    type->min = INT_MIN;
    type->max = INT_MAX;
    type->len = -1;
    return type;
}


struct tredit_node *tredit_node_create(enum tredit_node_tag tag, struct tredit_type *type) {
    struct tredit_node *node = calloc(1, sizeof(*node));
    if (!node) {
        perror(__func__);
        fprintf(stderr, "Couldn't create node of type '%s'\n",
            tredit_node_tag_names[tag]);
        return NULL;
    }
    node->tag = tag;
    node->type = type;
    return node;
}


static void _print_spaces(FILE *file, int depth) {
    for (int i = 0; i < depth; i++) fputc(' ', file);
}


static void _print_params(FILE *file, struct tredit_type *type) {
    bool first = true;
#define PRINT_FIRST() if (first) { first = false; } else { fputc(' ', file); }
    fputc('(', file);
    if (type->min > INT_MIN) {
        PRINT_FIRST()
        fprintf(file, "min=%i", type->min);
    }
    if (type->max < INT_MAX) {
        PRINT_FIRST()
        fprintf(file, "max=%i", type->max);
    }
    if (type->len >= 0) {
        PRINT_FIRST()
        fprintf(file, "len=%i", type->len);
    }
    if (type->wrap) {
        PRINT_FIRST()
        fprintf(file, "wrap=true");
    }
    if (type->bit) {
        PRINT_FIRST()
        fprintf(file, "bit=true");
    }
    if (type->is_inline) {
        PRINT_FIRST()
        fprintf(file, "inline=true");
    }
    switch (type->tag) {
        case TREDIT_NODE_TAG_STRING: {
            if (type->u.s) {
                PRINT_FIRST()
                fprintf(file, "default=\"%s\"", type->u.s);
            }
        } break;
        case TREDIT_NODE_TAG_INTEGER: {
            if (type->u.i) {
                PRINT_FIRST()
                fprintf(file, "default=%i", type->u.i);
            }
        } break;
        case TREDIT_NODE_TAG_BOOLEAN: {
            if (type->u.b) {
                PRINT_FIRST()
                fprintf(file, "default=true");
            }
        } break;
        default: break;
    }
    fputc(')', file);
}


void tredit_type_print(FILE *file, struct tredit_type *type, int depth) {
    if (!type) {
        fputs("any", file);
        return;
    }
    switch (type->tag) {
        case TREDIT_NODE_TAG_STRING:
        case TREDIT_NODE_TAG_INTEGER:
        case TREDIT_NODE_TAG_BOOLEAN:
        {
            fputs(tredit_node_tag_names[type->tag], file);
            _print_params(file, type);
        } break;
        case TREDIT_NODE_TAG_OBJECT: {
            fputs(tredit_node_tag_names[type->tag], file);
            _print_params(file, type);
            fputs(" {", file);
            for (int i = 0; i < type->u.fields.entries.len; i++) {
                struct tredit_type *subtype = ptr_map_get_i(&type->u.fields, i);
                const char *name = ptr_map_get_name_i(&type->u.fields, i);
                fputc('\n', file);
                _print_spaces(file, depth + 4);
                fprintf(file, "%s: ", name);
                tredit_type_print(file, subtype, depth + 4);
            }
            if (type->u.fields.entries.len > 0) {
                fputc('\n', file);
                _print_spaces(file, depth);
            }
            fputc('}', file);
        } break;
        case TREDIT_NODE_TAG_ARRAY: {
            fputs(tredit_node_tag_names[type->tag], file);
            _print_params(file, type);
            fputc(' ', file);
            tredit_type_print(file, type->u.children_type, depth);
        } break;
        case TREDIT_NODE_TAG_REF: {
            fputs(tredit_node_tag_names[type->tag], file);
            _print_params(file, type);
            fprintf(file, " %s", type->u.ref_name? type->u.ref_name : "NULL");
        } break;
        default: fprintf(file, "<UNKNOWN>"); break;
    }
}


void tredit_node_print(FILE *file, struct tredit_node *node, int depth) {
    if (!node) {
        fputs("null", file);
        return;
    }
    struct tredit_type *type = node->type;
    switch (node->tag) {
        case TREDIT_NODE_TAG_OBJECT: {
            fputc('{', file);
            bool is_inline = type && type->is_inline;
            bool first = true;
            for (int i = 0; i < node->u.fields.entries.len; i++) {
                struct tredit_node *subnode = ptr_map_get_i(&node->u.fields, i);
                const char *name = ptr_map_get_name_i(&node->u.fields, i);
                if(is_inline) {
                    if (first) first = false;
                    else fputc(' ', file);
                    fprintf(file, "%s:", name);
                } else {
                    fputc('\n', file);
                    _print_spaces(file, depth + 4);
                    fprintf(file, "%s: ", name);
                }
                tredit_node_print(file, subnode, is_inline? depth: depth + 4);
            }
            if (!is_inline && node->u.fields.entries.len > 0) {
                fputc('\n', file);
                _print_spaces(file, depth);
            }
            fputc('}', file);
        } break;
        case TREDIT_NODE_TAG_ARRAY: {
            fputc('[', file);
            bool is_inline = type && type->is_inline;
            bool first = true;
            for (int i = 0; i < node->u.children.len; i++) {
                struct tredit_node *subnode = node->u.children.elems[i];
                if(is_inline) {
                    if (first) first = false;
                    else fputc(' ', file);
                } else {
                    fputc('\n', file);
                    _print_spaces(file, depth + 4);
                }
                tredit_node_print(file, subnode, is_inline? depth: depth + 4);
            }
            if (!is_inline && node->u.children.len > 0) {
                fputc('\n', file);
                _print_spaces(file, depth);
            }
            fputc(']', file);
        } break;
        case TREDIT_NODE_TAG_STRING: {
            if (node->u.s) fprintf(file, "\"%s\"", node->u.s);
            else fputs("NULL", file);
        } break;
        case TREDIT_NODE_TAG_INTEGER: {
            fprintf(file, "%i", node->u.i);
        } break;
        case TREDIT_NODE_TAG_BOOLEAN: {
            if (type && type->bit) fputs(node->u.b? "1": "0", file);
            else fputs(node->u.b? "true": "false", file);
        } break;
        default: fprintf(file, "<UNKNOWN>"); break;
    }
}


void tredit_type_cleanup(struct tredit_type *type) {
    if (!type) return;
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
    if (!node) return;
    switch (node->tag) {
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
        case TREDIT_NODE_TAG_STRING: {
            free(node->u.s);
        } break;
        default: break;
    }
}
