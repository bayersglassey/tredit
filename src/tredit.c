
#include <limits.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>

#include "tredit.h"


const char *tredit_node_tag_names[TREDIT_NODE_TAGS] = { TREDIT_NODE_TAG_NAMES };

struct tredit_type tredit_type_undefined = { .tag = TREDIT_NODE_TAG_UNDEFINED };
struct tredit_type tredit_type_newtype = { .tag = TREDIT_NODE_TAG_NEWTYPE };
struct tredit_type tredit_type_null = { .tag = TREDIT_NODE_TAG_NULL };
struct tredit_type tredit_type_any = { .tag = TREDIT_NODE_TAG_ANY };

struct tredit_node tredit_node_undefined = { .tag = TREDIT_NODE_TAG_UNDEFINED };
struct tredit_node tredit_node_null = { .tag = TREDIT_NODE_TAG_NULL };


static bool _is_inline(int tag, struct tredit_params *params) {
    return (
        (
            (tag == TREDIT_NODE_TAG_OBJECT || tag == TREDIT_NODE_TAG_UNION)
            && params->u.o.is_inline
        ) ||
        (tag == TREDIT_NODE_TAG_ARRAY && params->u.a.is_inline)
    );
}


int tredit_params_get_min(struct tredit_params *params) {
    if (params->u.i.is_unsigned) {
        return 0;
    } else {
        switch (params->u.i.size) {
            case 1: return INT8_MIN;
            case 2: return INT16_MIN;
            case 4: return INT32_MIN;
            /* case 8: return INT64_MIN; */ /* we only assume at least 32bit ints for now */
            default: return INT_MIN;
        }
    }
}


int tredit_params_get_max(struct tredit_params *params) {
    if (params->u.i.is_unsigned) {
        switch (params->u.i.size) {
            case 1: return UINT8_MAX;
            case 2: return UINT16_MAX;
            case 4: return UINT32_MAX;
            /* case 8: return UINT64_MAX; */ /* we only assume at least 32bit ints for now */
            default: return UINT_MAX;
        }
    } else {
        switch (params->u.i.size) {
            case 1: return INT8_MAX;
            case 2: return INT16_MAX;
            case 4: return INT32_MAX;
            /* case 8: return INT64_MAX; */ /* we only assume at least 32bit ints for now */
            default: return INT_MAX;
        }
    }
}


const char *tredit_type_tag(struct tredit_type *type) {
    return type? tredit_node_tag_names[type->tag]: "NULL";
}


const char *tredit_node_tag(struct tredit_node *node) {
    return node? tredit_node_tag_names[node->tag]: "NULL";
}


bool tredit_type_singleton(struct tredit_type *type) {
    return
        type == &tredit_type_undefined ||
        type == &tredit_type_newtype ||
        type == &tredit_type_null ||
        type == &tredit_type_any;
}


bool tredit_type_inline(struct tredit_type *type) {
    if (!type) return false;
    return _is_inline(type->tag, &type->params);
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
    if (tag == TREDIT_NODE_TAG_ARRAY) {
        type->params.u.a.len = -1;
    }
    return type;
}


bool tredit_node_singleton(struct tredit_node *node) {
    return
        node == &tredit_node_undefined ||
        node == &tredit_node_null;
}


bool tredit_node_inline(struct tredit_node *node) {
    if (!node) return false;
    return _is_inline(node->tag, &node->params);
}


struct tredit_node *tredit_node_create(enum tredit_node_tag tag) {

    /* Singletons: return them directly */
    if (tag == TREDIT_NODE_TAG_UNDEFINED) return &tredit_node_undefined;
    if (tag == TREDIT_NODE_TAG_NULL) return &tredit_node_null;

    /* Create a fresh node */
    struct tredit_node *node = calloc(1, sizeof(*node));
    if (!node) {
        perror(__func__);
        fprintf(stderr, "Couldn't create node of type '%s'\n",
            tredit_node_tag_names[tag]);
        return NULL;
    }
    node->tag = tag;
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
            if (type->params.u.ref.optional) optional = true;
            if (type->params.u.ref.weak) weak = true;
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
        *node_ptr = &tredit_node_null;
        return 0;
    } else if (underlying_type->tag == TREDIT_NODE_TAG_STRING && !underlying_type->params.u.s.value) {
        /* NULL is not a string value.
        If type's default string value is NULL, that means there is
        no default value. */
        *node_ptr = &tredit_node_undefined;
        return 0;
    } else if (weak) {
        /* Default value for non-optional weakrefs is undefined */
        *node_ptr = &tredit_node_undefined;
        return 0;
    }

    /* Create a fresh node!.. */
    node = tredit_node_create(underlying_type->tag);
    if (!node) goto err;
    node->params = underlying_type->params;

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
            if (underlying_type->tag == TREDIT_NODE_TAG_ARRAY && underlying_type->params.u.a.len >= 0) {
                struct tredit_type *elem_type = underlying_type->u.children_type;
                for (int i = 0; i < underlying_type->params.u.a.len; i++) {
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
            /* NOTE: we handle the case when underlying_type->params.u.s.value
            is NULL above (before bothering to create a new node) */
            node->u.s = underlying_type->params.u.s.value;
        } break;
        case TREDIT_NODE_TAG_INTEGER: {
            node->u.i = underlying_type->params.u.i.value;
        } break;
        case TREDIT_NODE_TAG_BOOLEAN: {
            node->u.b = underlying_type->params.u.b.value;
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


static void _print_string(FILE *file, const char *s) {
    /* TODO: fancier stuff like escape sequences!.. */
    fprintf(file, "\"%s\"", s);
}


static void _print_spaces(FILE *file, int depth) {
    for (int i = 0; i < depth; i++) fputs("    ", file);
}


static void _print_params(FILE *file, struct tredit_type *type) {
    struct tredit_params *params = &type->params;
    bool first = true;
#define PRINT_FIRST() if (first) { first = false; } else { fputc(' ', file); }
    fputc('(', file);
    switch (type->tag) {
        case TREDIT_NODE_TAG_INTEGER: {
            if (params->u.i.base) {
                PRINT_FIRST()
                fprintf(file, "base=%i", params->u.i.base);
            }
            if (params->u.i.size) {
                PRINT_FIRST()
                fprintf(file, "size=%i", params->u.i.size);
            }
            if (params->u.i.is_unsigned) {
                PRINT_FIRST()
                fprintf(file, "unsigned=true");
            }
            if (params->u.i.value) {
                PRINT_FIRST()
                fprintf(file, "default=%i", params->u.i.value);
            }
        } break;
        case TREDIT_NODE_TAG_ARRAY: {
            if (params->u.a.len >= 0) {
                PRINT_FIRST()
                fprintf(file, "len=%i", params->u.a.len);
            }
            if (params->u.a.is_inline) {
                PRINT_FIRST()
                fprintf(file, "inline=true");
            }
        } break;
        case TREDIT_NODE_TAG_OBJECT:
        case TREDIT_NODE_TAG_UNION: {
            if (params->u.o.noweakrefs) {
                PRINT_FIRST()
                fprintf(file, "noweakrefs=true");
            }
            if (params->u.o.is_inline) {
                PRINT_FIRST()
                fprintf(file, "inline=true");
            }
        } break;
        case TREDIT_NODE_TAG_BOOLEAN: {
            if (params->u.b.value) {
                PRINT_FIRST()
                fprintf(file, "default=true");
            }
        } break;
        case TREDIT_NODE_TAG_STRING: {
            if (params->u.s.value) {
                PRINT_FIRST()
                fputs("default=", file);
                _print_string(file, params->u.s.value);
            }
        } break;
        case TREDIT_NODE_TAG_REF: {
            if (params->u.ref.optional) {
                PRINT_FIRST()
                fprintf(file, "optional=true");
            }
            if (params->u.ref.weak) {
                PRINT_FIRST()
                fprintf(file, "weak=true");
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


static void _print_weakref(FILE *file, struct tredit_node *node) {
    /* TODO: print something like @a.b.c or whatever */
    fputs("WEAKREF", file);
}


void tredit_node_print(FILE *file, struct tredit_node *node, int depth) {
    if (!node) {
        fputs("NULL", file);
        return;
    }

    bool is_inline = tredit_node_inline(node);

#   define PRINT_SUBNODE(_SUBNODE) if (_SUBNODE && _SUBNODE->ownership.owner != node) { \
        _print_weakref(file, _SUBNODE); \
    } else { \
        tredit_node_print(file, _SUBNODE, is_inline? depth: depth + 1); \
    }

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
            /* NOTE: node->u.s should never be NULL! */
            if (node->u.s) _print_string(file, node->u.s);
            else fputs("NULL", file);
        } break;
        case TREDIT_NODE_TAG_INTEGER: {
            int base = node->params.u.i.base;
            if (base == 2) {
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
            } else if (base == 8) {
                int value = node->u.i;
                if (value < 0) {
                    fputc('-', file);
                    value = -value;
                }
                fprintf(file, "0o%o", value);
            } else if (base == 16) {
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
            fputs(node->u.b? "true": "false", file);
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
    if (tredit_type_singleton(type)) {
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
    if (tredit_node_singleton(node)) {
        /* Don't free the singletons! */
    } else {
        tredit_node_cleanup(node);
        free(node);
    }
}
