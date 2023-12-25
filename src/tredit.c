
#include <limits.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "tredit.h"


const char *tredit_node_tag_names[TREDIT_NODE_TAGS] = { TREDIT_NODE_TAG_NAMES };

struct tredit_type tredit_type_placeholder = { .tag = TREDIT_NODE_TAG_PLACEHOLDER };
struct tredit_type tredit_type_undefined = { .tag = TREDIT_NODE_TAG_UNDEFINED };
struct tredit_type tredit_type_newtype = { .tag = TREDIT_NODE_TAG_NEWTYPE };
struct tredit_type tredit_type_null = { .tag = TREDIT_NODE_TAG_NULL };
struct tredit_type tredit_type_any = { .tag = TREDIT_NODE_TAG_ANY };

struct tredit_node tredit_node_placeholder = {
    .tag = TREDIT_NODE_TAG_PLACEHOLDER,
    .type = &tredit_type_placeholder
};


const char *tredit_type_tag(struct tredit_type *type) {
    return type? tredit_node_tag_names[type->tag]: "NULL";
}


const char *tredit_node_tag(struct tredit_node *node) {
    return node? tredit_node_tag_names[node->tag]: "NULL";
}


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


int tredit_type_dereference(struct tredit_type *type, struct tredit_type **type_ptr, bool *optional_ptr, bool *weak_ptr) {
    bool optional = false;
    bool weak = false;
    while (1) {
        if (type->tag == TREDIT_NODE_TAG_TYPEREF) {
            if (!type->u.typeref) {
                /* Just in case we're asked to dereference a type which isn't
                fully initialized during parsing! */
                fprintf(stderr, "%s: Can't dereference uninitialized type reference\n",
                    __func__);
                return 1;
            }
            type = type->u.typeref->value;
        } else if (type->tag == TREDIT_NODE_TAG_REF) {
            if (type->optional) optional = true;
            if (type->weak) weak = true;
            type = type->u.child_type;
        } else {
            break;
        }
    }
    if (type_ptr) *type_ptr = type;
    if (optional_ptr) *optional_ptr = optional;
    if (weak_ptr) *weak_ptr = weak;
    return 0;
}


struct tredit_type *tredit_type_deref(struct tredit_type *type) {
    /* Slightly easier to call, but less powerful, wrapper around
    tredit_type_dereference */
    if (tredit_type_dereference(type, &type, NULL, NULL)) {
        return NULL;
    }
    return type;
}


bool tredit_type_optional(struct tredit_type *type) {
    bool optional;
    if (tredit_type_dereference(type, NULL, &optional, NULL)) {
        /* Error!.. nothing we can do to handle it, so return default value */
        return false;
    }
    return optional;
}


bool tredit_type_weak(struct tredit_type *type) {
    bool weak;
    if (tredit_type_dereference(type, NULL, NULL, &weak)) {
        /* Error!.. nothing we can do to handle it, so return default value */
        return false;
    }
    return weak;
}


bool tredit_node_matches_dereferenced_type(struct tredit_node *node, struct tredit_type *type, bool optional) {
    return (
        type->tag == TREDIT_NODE_TAG_ANY ||
        node->tag == type->tag ||
        (node->tag == TREDIT_NODE_TAG_NULL && optional)
    );
}

bool tredit_node_matches_type(struct tredit_node *node, struct tredit_type *type) {
    return tredit_node_matches_dereferenced_type(node, type, tredit_type_optional(type));
}


int tredit_node_create_default(struct tredit_type *type, struct tredit_node **node_ptr) {

    /* Dereference type to one which can actually be used as a node type */
    struct tredit_type *underlying_type;
    bool optional;
    bool weak;
    if (tredit_type_dereference(type, &underlying_type, &optional, &weak)) return 1;

    /* NOTE: for the rest of this function, errors should be handled
    with `goto err` */
    struct tredit_node *node = NULL;

    if (underlying_type->tag == TREDIT_NODE_TAG_ANY || optional) {
        /* Default value for "any" or optional types is null */
        node = tredit_node_create(TREDIT_NODE_TAG_NULL, type);
        if (!node) goto err;
        *node_ptr = node;
        return 0;
    } else if (weak) {
        /* Default value for non-optional weakrefs is undefined */
        node = tredit_node_create(TREDIT_NODE_TAG_UNDEFINED, type);
        if (!node) goto err;
        *node_ptr = node;
        return 0;
    }

    node = tredit_node_create(underlying_type->tag, type);
    if (!node) goto err;

    switch (underlying_type->tag) {
        case TREDIT_NODE_TAG_OBJECT: {
            for (int i = 0; i < underlying_type->u.fields.entries.len; i++) {
                struct tredit_type *field_type = ptr_map_get_i(&underlying_type->u.fields, i);
                const char *field_name = ptr_map_get_name_i(&underlying_type->u.fields, i);
                struct tredit_node *field_node = NULL;
                /* NOTE: error handling within the following block should
                be done with `goto field_err` */
                {
                    if (tredit_node_create_default(field_type, &field_node)) goto field_err;
                    if (ptr_map_set(&node->u.fields, field_name, field_node)) goto field_err;
                }
                continue;
                field_err:
                fprintf(stderr, "%s: Error while creating default node for object field '%s'\n",
                    __func__,
                    field_name);
                tredit_node_free(field_node);
                goto err;
            }
        } break;
        case TREDIT_NODE_TAG_ARRAY: {
            if (underlying_type->tag == TREDIT_NODE_TAG_ARRAY && underlying_type->len) {
                struct tredit_type *elem_type = underlying_type->u.children_type;
                for (int i = 0; i < underlying_type->len; i++) {
                    struct tredit_node *elem_node = NULL;
                    /* NOTE: error handling within the following block should
                    be done with `goto elem_err` */
                    {
                        if (tredit_node_create_default(elem_type, &elem_node)) goto elem_err;
                        if (ptr_array_append(&node->u.children, elem_node)) goto elem_err;
                    }
                    continue;
                    elem_err:
                    fprintf(stderr, "%s: Error while creating default node for array element (index=%i)\n",
                        __func__,
                        i);
                    tredit_node_free(elem_node);
                    goto err;
                }
            }
        } break;
        case TREDIT_NODE_TAG_STRING: {
            if (!underlying_type->u.s) {
                /* NULL is not a string value.
                If type's default string value is NULL, that means there is
                no default value. */
                node = tredit_node_create(TREDIT_NODE_TAG_UNDEFINED, type);
                if (!node) goto err;
            } else {
                size_t len = strlen(underlying_type->u.s);
                char *value_copy = malloc(len + 1);
                if (!value_copy) {
                    perror(__func__);
                    goto err;
                }
                strcpy(value_copy, underlying_type->u.s);
                node->u.s = value_copy;
            }
        } break;
        case TREDIT_NODE_TAG_INTEGER: {
            node->u.i = underlying_type->u.i;
        } break;
        case TREDIT_NODE_TAG_BOOLEAN: {
            node->u.b = underlying_type->u.b;
        } break;
        default: break;
    }

    *node_ptr = node;
    return 0;
err:
    fprintf(stderr, "%s: Error while creating default node of type '%s'\n",
        __func__,
        tredit_type_tag(underlying_type));
    if (node) tredit_node_free(node);
    return 1;
}


struct tredit_node *tredit_node_get(struct tredit_node *node, const char *name) {
    if (!node) return NULL;
    switch (node->tag) {
        case TREDIT_NODE_TAG_OBJECT: {
            return ptr_map_get(&node->u.fields, name);
        }
        case TREDIT_NODE_TAG_UNION: {
            if (name == node->u.u.tag) return node->u.u.child;
            else return NULL;
        }
        default: return NULL;
    }
}


struct tredit_node *tredit_node_get_i(struct tredit_node *node, int i) {
    if (!node) return NULL;
    switch (node->tag) {
        case TREDIT_NODE_TAG_ARRAY: {
            if (i < 0 || i >= node->u.children.len) return NULL;
            return node->u.children.elems[i];
        }
        default: return NULL;
    }
}


static void _print_spaces(FILE *file, int depth) {
    for (int i = 0; i < depth; i++) fputs("    ", file);
}


static void _print_params(FILE *file, struct tredit_type *type) {
    bool first = true;
#define PRINT_FIRST() if (first) { first = false; } else { fputc(' ', file); }
    fputc('(', file);
    if (type->tag == TREDIT_NODE_TAG_INTEGER && type->min > INT_MIN) {
        PRINT_FIRST()
        fprintf(file, "min=%i", type->min);
    }
    if (type->tag == TREDIT_NODE_TAG_INTEGER && type->max < INT_MAX) {
        PRINT_FIRST()
        fprintf(file, "max=%i", type->max);
    }
    if (type->tag == TREDIT_NODE_TAG_ARRAY && type->len >= 0) {
        PRINT_FIRST()
        fprintf(file, "len=%i", type->len);
    }
    if (type->base) {
        PRINT_FIRST()
        fprintf(file, "base=%i", type->base);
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
    if (type->optional) {
        PRINT_FIRST()
        fprintf(file, "optional=true");
    }
    if (type->weak) {
        PRINT_FIRST()
        fprintf(file, "weak=true");
    }
    if (type->noweakrefs) {
        PRINT_FIRST()
        fprintf(file, "noweakrefs=true");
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
        fputs("NULL", file);
        return;
    }
    switch (type->tag) {
        case TREDIT_NODE_TAG_STRING:
        case TREDIT_NODE_TAG_INTEGER:
        case TREDIT_NODE_TAG_BOOLEAN:
        {
            fputs(tredit_type_tag(type), file);
            _print_params(file, type);
        } break;
        case TREDIT_NODE_TAG_OBJECT:
        case TREDIT_NODE_TAG_UNION: {
            fputs(tredit_type_tag(type), file);
            _print_params(file, type);
            fputs(" {", file);
            for (int i = 0; i < type->u.fields.entries.len; i++) {
                struct tredit_type *subtype = ptr_map_get_i(&type->u.fields, i);
                const char *name = ptr_map_get_name_i(&type->u.fields, i);
                fputc('\n', file);
                _print_spaces(file, depth + 1);
                fprintf(file, "%s: ", name);
                tredit_type_print(file, subtype, depth + 1);
            }
            if (type->u.fields.entries.len > 0) {
                fputc('\n', file);
                _print_spaces(file, depth);
            }
            fputc('}', file);
        } break;
        case TREDIT_NODE_TAG_ARRAY: {
            fputs(tredit_type_tag(type), file);
            _print_params(file, type);
            fputc(' ', file);
            tredit_type_print(file, type->u.children_type, depth);
        } break;
        case TREDIT_NODE_TAG_TYPEREF: {
            fprintf(file, "@%s", type->u.typeref? type->u.typeref->name: "NULL");
        } break;
        case TREDIT_NODE_TAG_REF: {
            fputs(tredit_type_tag(type), file);
            _print_params(file, type);
            fputc(' ', file);
            tredit_type_print(file, type->u.child_type, depth + 1);
        } break;
        default: {
            fputs(tredit_type_tag(type), file);
        } break;
    }
}


void tredit_node_print(FILE *file, struct tredit_node *node, int depth) {
    if (!node) {
        fputs("NULL", file);
        return;
    }
    struct tredit_type *type = node->type;
    struct tredit_type *underlying_type;
    bool weak;
    if (tredit_type_dereference(type, &underlying_type, NULL, &weak)) {
        /* We're just printing, so better to print even typerefs
        which can't be dereferenced properly, might come in handy while
        debugging someday... */
        underlying_type = NULL;
    }

    if (weak) {
        /* TODO: print something like @a.b.c or whatever */
        fputs("WEAKREF", file);
        return;
    }

    bool is_inline = underlying_type && underlying_type->is_inline;
    bool bit = underlying_type && underlying_type->bit;

    switch (node->tag) {
        case TREDIT_NODE_TAG_OBJECT: {
            fputc('{', file);
            bool first = true;
            for (int i = 0; i < node->u.fields.entries.len; i++) {
                struct tredit_node *subnode = ptr_map_get_i(&node->u.fields, i);
                const char *name = ptr_map_get_name_i(&node->u.fields, i);
                if (is_inline) {
                    if (first) first = false;
                    else fputc(' ', file);
                    fprintf(file, "%s:", name);
                } else {
                    fputc('\n', file);
                    _print_spaces(file, depth + 1);
                    fprintf(file, "%s: ", name);
                }
                tredit_node_print(file, subnode, is_inline? depth: depth + 1);
            }
            if (!is_inline && node->u.fields.entries.len > 0) {
                fputc('\n', file);
                _print_spaces(file, depth);
            }
            fputc('}', file);
        } break;
        case TREDIT_NODE_TAG_ARRAY: {
            fputc('[', file);
            bool first = true;
            for (int i = 0; i < node->u.children.len; i++) {
                struct tredit_node *subnode = node->u.children.elems[i];
                if (is_inline) {
                    if (first) first = false;
                    else fputc(' ', file);
                } else {
                    fputc('\n', file);
                    _print_spaces(file, depth + 1);
                }
                tredit_node_print(file, subnode, is_inline? depth: depth + 1);
            }
            if (!is_inline && node->u.children.len > 0) {
                fputc('\n', file);
                _print_spaces(file, depth);
            }
            fputc(']', file);
        } break;
        case TREDIT_NODE_TAG_UNION: {
            fputs("union {", file);
            {
                struct tredit_node *subnode = node->u.u.child;
                const char *name = node->u.u.tag;
                if (is_inline) {
                    fprintf(file, "%s:", name);
                } else {
                    fputc('\n', file);
                    _print_spaces(file, depth + 1);
                    fprintf(file, "%s: ", name);
                }
                tredit_node_print(file, subnode, is_inline? depth: depth + 1);
            }
            if (!is_inline) {
                fputc('\n', file);
                _print_spaces(file, depth);
            }
            fputc('}', file);
        } break;
        case TREDIT_NODE_TAG_STRING: {
            fprintf(file, "\"%s\"", node->u.s? node->u.s: "");
        } break;
        case TREDIT_NODE_TAG_INTEGER: {
            if (type->base == 2) {
                int value = node->u.i;
                if (!value) {
                    fputs("0b0", file);
                } else {
                    if (value < 0) {
                        fputc('-', file);
                        value = -value;
                    }
                    char buf[sizeof (int) * 8 + 1];
                    int i = sizeof (int) * 8;
                    buf[i] = '\0';
                    while (value) {
                        buf[--i] = value % 2? '1': '0';
                        value /= 2;
                    }
                    fprintf(file, "0b%s", buf + i);
                }
            } else if (type->base == 8) {
                int value = node->u.i;
                if (value < 0) {
                    fputc('-', file);
                    value = -value;
                }
                fprintf(file, "0o%o", value);
            } else if (type->base == 16) {
                int value = node->u.i;
                if (value < 0) {
                    fputc('-', file);
                    value = -value;
                }
                fprintf(file, "0x%x", value);
            } else {
                fprintf(file, "%i", node->u.i);
            }
        } break;
        case TREDIT_NODE_TAG_BOOLEAN: {
            if (bit) fputs(node->u.b? "1": "0", file);
            else fputs(node->u.b? "true": "false", file);
        } break;
        case TREDIT_NODE_TAG_NULL: {
            fputs("null", file);
        }break;
        default: {
            fputs(tredit_node_tag(node), file);
        } break;
    }
}


static void tredit_type_cleanup(struct tredit_type *type) {
    if (!type) return;
    switch (type->tag) {
        case TREDIT_NODE_TAG_OBJECT:
        case TREDIT_NODE_TAG_UNION: {
            for (int i = 0; i < type->u.fields.entries.len; i++) {
                struct tredit_type *subtype = ptr_map_get_i(&type->u.fields, i);
                tredit_type_free(subtype);
            }
            ptr_map_cleanup(&type->u.fields);
        } break;
        case TREDIT_NODE_TAG_ARRAY: {
            if (type->u.children_type) {
                tredit_type_free(type->u.children_type);
            }
        } break;
        case TREDIT_NODE_TAG_REF: {
            if (type->u.children_type) {
                tredit_type_free(type->u.child_type);
            }
        } break;
        default: break;
    }
}


void tredit_type_free(struct tredit_type *type) {
    if (!type) return;
    if (
        type->tag == TREDIT_NODE_TAG_PLACEHOLDER ||
        type->tag == TREDIT_NODE_TAG_UNDEFINED ||
        type->tag == TREDIT_NODE_TAG_NEWTYPE ||
        type->tag == TREDIT_NODE_TAG_NULL ||
        type->tag == TREDIT_NODE_TAG_ANY
    ) {
        /* Don't free the singletons! */
    } else {
        tredit_type_cleanup(type);
        free(type);
    }
}


static void tredit_node_cleanup(struct tredit_node *node) {
    if (!node) return;
    switch (node->tag) {
        case TREDIT_NODE_TAG_OBJECT: {
            for (int i = 0; i < node->u.fields.entries.len; i++) {
                struct tredit_node *subnode = ptr_map_get_i(&node->u.fields, i);
                tredit_node_free(subnode);
            }
            ptr_map_cleanup(&node->u.fields);
        } break;
        case TREDIT_NODE_TAG_ARRAY: {
            for (int i = 0; i < node->u.children.len; i++) {
                struct tredit_node *subnode = node->u.children.elems[i];
                tredit_node_free(subnode);
            }
            ptr_array_cleanup(&node->u.children);
        } break;
        case TREDIT_NODE_TAG_UNION: {
            tredit_node_free(node->u.u.child);
        } break;
        default: break;
    }
}


void tredit_node_free(struct tredit_node *node) {
    if (!node) return;
    if (tredit_type_weak(node->type)) {
        /* Weakrefs are not owned, and should therefore not be cleaned up! */
        return;
    }
    if (
        node->tag == TREDIT_NODE_TAG_PLACEHOLDER
    ) {
        /* Don't free the singletons! */
    } else {
        tredit_node_cleanup(node);
        free(node);
    }
}
