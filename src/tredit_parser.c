
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tredit.h"


struct parser_weakref_part {
    int ownership_type; /* enum tredit_ownership_type */
    union {
        const char *name;
        int i;
    } u;
};


struct parser_weakref {
    struct tredit_node **node_ptr;
        /* At the end of parsing, once we know the actual node for this
        weakref, we assign it to *node_ptr, which we expect to have been
        left NULL until now (or set to &tredit_node_undefined or
        something). */
    struct ptr_array parts; /* struct parser_weakref_part */
};


static int _parser_get_type(struct parser *parser, struct tredit_type **type_ptr);


void parser_init(struct parser *parser, struct lexer *lexer, struct stringstore *stringstore, bool verbose) {
    parser->lexer = lexer;
    parser->stringstore = stringstore;
    parser->verbose = verbose;
}


static void parser_cleanup_weakrefs(struct parser *parser) {
    for (int i = 0; i < parser->weakrefs.len; i++) {
        struct parser_weakref *weakref = parser->weakrefs.elems[i];
        for (int j = 0; j < weakref->parts.len; j++) {
            struct parser_weakref_part *part = weakref->parts.elems[j];
            free(part);
        }
        ptr_array_cleanup(&weakref->parts);
        free(weakref);
    }
}


static void _print_weakref(FILE *file, struct parser_weakref *weakref) {
    for (int i = 0; i < weakref->parts.len; i++) {
        struct parser_weakref_part *part = weakref->parts.elems[i];
        switch (part->ownership_type) {
            case TREDIT_OWNERSHIP_TYPE_TOPLEVEL: fprintf(file, "@%s", part->u.name); break;
            case TREDIT_OWNERSHIP_TYPE_FIELD: fprintf(file, ".%s", part->u.name); break;
            case TREDIT_OWNERSHIP_TYPE_INDEX: fprintf(file, ".%i", part->u.i); break;
            default: fputc('?', file); break;
        }
    }
}


static int _lookup_weakref(struct ptr_map *node_defs, struct parser_weakref *weakref, struct tredit_node **node_ptr) {
    struct tredit_node *node = NULL;
    for (int i = 0; i < weakref->parts.len; i++) {
        struct parser_weakref_part *part = weakref->parts.elems[i];
        /* Within this block, errors should be handled with `goto part_err` */
        switch (part->ownership_type) {
            case TREDIT_OWNERSHIP_TYPE_TOPLEVEL: {
                struct parser_node_def *def = ptr_map_get(node_defs, part->u.name);
                if (!def) goto part_err;
                node = def->node;
            } break;
            case TREDIT_OWNERSHIP_TYPE_FIELD: {
                node = tredit_node_get(node, part->u.name);
                if (!node) goto part_err;
            } break;
            case TREDIT_OWNERSHIP_TYPE_INDEX: {
                node = tredit_node_get_i(node, part->u.i);
                if (!node) goto part_err;
            } break;
            default: goto err;
        }
        continue;
        part_err:
        fprintf(stderr, "At part %i\n", i);
        goto err;
    }
    if (!node) goto err;
    *node_ptr = node;
    return 0;
err:
    fprintf(stderr, "Couldn't find node for weakref: ");
    _print_weakref(stderr, weakref);
    fputc('\n', stderr);
    return 1;
}


void parser_cleanup(struct parser *parser) {
    if (!parser) return;

    /* Cleanup weakrefs */
    parser_cleanup_weakrefs(parser);
    ptr_array_cleanup(&parser->weakrefs);

    /* Cleanup nodes */
    for (int i = 0; i < parser->node_defs.entries.len; i++) {
        struct parser_node_def *def = ptr_map_get_i(&parser->node_defs, i);
        tredit_node_free(def->node);
        tredit_type_free(def->type);
        free(def);
    }
    ptr_map_cleanup(&parser->node_defs);

    /* Cleanup types */
    /* NOTE: this needs to happen *after* nodes are cleaned up, because
    cleaning up nodes may involve checking their types!
    E.g. nodes being weakly referred to are not cleaned up. */
    for (int i = 0; i < parser->type_defs.entries.len; i++) {
        struct tredit_type *type = ptr_map_get_i(&parser->type_defs, i);
        tredit_type_free(type);
    }
    ptr_map_cleanup(&parser->type_defs);
}


static int parser_weakref_append_part(struct parser_weakref *weakref, struct parser_weakref_part **part_ptr) {
    struct parser_weakref_part *part = calloc(1, sizeof *part);
    if (!part) {
        perror(__func__);
        return 1;
    }
    if (ptr_array_append(&weakref->parts, part)) {
        free(part);
        return 1;
    }
    *part_ptr = part;
    return 0;
}


static int _parser_next(struct parser *parser) {
    struct lexer *lexer = parser->lexer;
    if (lexer_next(lexer)) {
        lexer_info(stderr, lexer);
        fprintf(stderr, "Lexer error!\n");
        return 1;
    }
    return 0;
}


static int _parser_expect_token_type(struct parser *parser, enum lexer_token_type token_type) {
    struct lexer *lexer = parser->lexer;
    if (lexer->token_type != token_type) {
        lexer_info(stderr, lexer);
        fprintf(stderr, "Expected %s token, got %s\n",
            lexer_token_type_names[token_type],
            lexer_token_type_names[lexer->token_type]);
        return 1;
    }
    return 0;
}


static int _parser_expect_char(struct parser *parser, char expected) {
    struct lexer *lexer = parser->lexer;
    if (!lexer_token_equals_char(lexer, expected)) {
        lexer_info(stderr, lexer);
        fprintf(stderr, "Expected token '%c'\n",
            expected);
        return 1;
    }
    return 0;
}


static int _parser_expect_name(struct parser *parser, const char *expected) {
    struct lexer *lexer = parser->lexer;
    if (!lexer_token_equals(lexer, expected)) {
        lexer_info(stderr, lexer);
        fprintf(stderr, "Expected name token '%s'\n",
            expected);
        return 1;
    }
    return 0;
}


static int _parser_get_name(struct parser *parser, const char **name_ptr) {
    struct lexer *lexer = parser->lexer;
    struct stringstore *stringstore = parser->stringstore;
    if (_parser_expect_token_type(parser, LEXER_TOKEN_TYPE_NAME)) return 1;
    const char *name = stringstore_add_copy_len(stringstore,
        lexer->buf + lexer->token_i,
        lexer->token_len);
    if (!name) return 1;
    *name_ptr = name;
    return 0;
}


static int _parser_get_string(struct parser *parser, const char **value_ptr) {
    struct lexer *lexer = parser->lexer;
    struct stringstore *stringstore = parser->stringstore;
    if (_parser_expect_token_type(parser, LEXER_TOKEN_TYPE_STRING)) return 1;
    const char *value = stringstore_add_copy_len(stringstore,
        lexer->buf + lexer->token_i + 1,
        lexer->token_len - 2);
    if (!value) return 1;
    *value_ptr = value;
    return 0;
}


static int _parser_get_int(struct parser *parser, int *value_ptr) {
    struct lexer *lexer = parser->lexer;
    if (_parser_expect_token_type(parser, LEXER_TOKEN_TYPE_INTEGER)) return 1;
    *value_ptr = lexer->token_value;
    return 0;
}


static int _parser_get_bool(struct parser *parser, bool *value_ptr) {
    struct lexer *lexer = parser->lexer;
    if (_parser_expect_token_type(parser, LEXER_TOKEN_TYPE_NAME)) return 1;
    bool value;
    if (lexer_token_equals(lexer, "true")) value = true;
    else if (lexer_token_equals(lexer, "false")) value = false;
    else {
        lexer_info(stderr, lexer);
        fprintf(stderr, "Expected 'true' or 'false'\n");
        return 1;
    }
    *value_ptr = value;
    return 0;
}


static int _parser_get_param(struct parser *parser, const char **param_ptr) {
    struct lexer *lexer = parser->lexer;
    if (parser->verbose) {
        lexer_info(stderr, lexer);
        fprintf(stderr, "Parsing a param...\n");
    }
    const char *param;
    if (_parser_get_name(parser, &param)) return 1;
    if (_parser_next(parser)) return 1;
    if (_parser_expect_char(parser, '=')) return 1;
    if (_parser_next(parser)) return 1;
    *param_ptr = param;
    return 0;
}


static int _parser_parse_params(struct parser *parser, struct tredit_type *type) {
    struct lexer *lexer = parser->lexer;
    struct tredit_params *params = &type->params;
    if (_parser_expect_char(parser, '(')) return 1;
    if (_parser_next(parser)) return 1;
    while (!lexer_token_equals_char(lexer, ')')) {
        const char *param;
        if (_parser_get_param(parser, &param)) return 1;

        switch (type->tag) {
            case TREDIT_NODE_TAG_INTEGER: {
                if (!strcmp(param, "base")) {
                    int base;
                    if (_parser_get_int(parser, &base)) return 1;
                    if (_parser_next(parser)) return 1;
                    if (base != 2 && base != 8 && base != 16) {
                        lexer_info(stderr, lexer);
                        fprintf(stderr, "Only base 2, 8, or 16 are allowed, but got: %i\n", base);
                        return 1;
                    }
                    params->u.i.base = base;
                } else if (!strcmp(param, "size")) {
                    int size;
                    if (_parser_get_int(parser, &size)) return 1;
                    if (_parser_next(parser)) return 1;
                    if (size != 0 && size != 1 && size != 2 && size != 4) {
                        lexer_info(stderr, lexer);
                        fprintf(stderr, "Only size 0, 1, 2, 4 are allowed, but got: %i\n", size);
                        return 1;
                    }
                    params->u.i.size = size;
                } else if (!strcmp(param, "unsigned")) {
                    if (_parser_get_bool(parser, &params->u.i.is_unsigned)) return 1;
                    if (_parser_next(parser)) return 1;
                } else if (!strcmp(param, "default")) {
                    if (_parser_get_int(parser, &params->u.i.value)) return 1;
                    if (_parser_next(parser)) return 1;
                } else {
                    lexer_info(stderr, lexer);
                    fprintf(stderr, "Not a recognized %s parameter: '%s'\n",
                        tredit_type_tag(type),
                        param);
                    return 1;
                }
            } break;
            case TREDIT_NODE_TAG_ARRAY: {
                if (!strcmp(param, "len")) {
                    if (_parser_get_int(parser, &params->u.a.len)) return 1;
                    if (_parser_next(parser)) return 1;
                } else if (!strcmp(param, "inline")) {
                    if (_parser_get_bool(parser, &params->u.a.is_inline)) return 1;
                    if (_parser_next(parser)) return 1;
                } else {
                    lexer_info(stderr, lexer);
                    fprintf(stderr, "Not a recognized %s parameter: '%s'\n",
                        tredit_type_tag(type),
                        param);
                    return 1;
                }
            } break;
            case TREDIT_NODE_TAG_OBJECT:
            case TREDIT_NODE_TAG_UNION: {
                if (!strcmp(param, "noweakrefs")) {
                    if (_parser_get_bool(parser, &params->u.o.noweakrefs)) return 1;
                    if (_parser_next(parser)) return 1;
                } else if (!strcmp(param, "inline")) {
                    if (_parser_get_bool(parser, &params->u.o.is_inline)) return 1;
                    if (_parser_next(parser)) return 1;
                } else {
                    lexer_info(stderr, lexer);
                    fprintf(stderr, "Not a recognized %s parameter: '%s'\n",
                        tredit_type_tag(type),
                        param);
                    return 1;
                }
            } break;
            case TREDIT_NODE_TAG_BOOLEAN: {
                if (!strcmp(param, "default")) {
                    if (_parser_get_bool(parser, &params->u.b.value)) return 1;
                    if (_parser_next(parser)) return 1;
                } else {
                    lexer_info(stderr, lexer);
                    fprintf(stderr, "Not a recognized %s parameter: '%s'\n",
                        tredit_type_tag(type),
                        param);
                    return 1;
                }
            } break;
            case TREDIT_NODE_TAG_STRING: {
                if (!strcmp(param, "default")) {
                    if (_parser_get_string(parser, &params->u.s.value)) return 1;
                    if (_parser_next(parser)) return 1;
                } else {
                    lexer_info(stderr, lexer);
                    fprintf(stderr, "Not a recognized %s parameter: '%s'\n",
                        tredit_type_tag(type),
                        param);
                    return 1;
                }
            } break;
            case TREDIT_NODE_TAG_REF: {
                if (!strcmp(param, "optional")) {
                    if (_parser_get_bool(parser, &params->u.ref.optional)) return 1;
                    if (_parser_next(parser)) return 1;
                } else if (!strcmp(param, "weak")) {
                    if (_parser_get_bool(parser, &params->u.ref.weak)) return 1;
                    if (_parser_next(parser)) return 1;
                } else {
                    lexer_info(stderr, lexer);
                    fprintf(stderr, "Not a recognized %s parameter: '%s'\n",
                        tredit_type_tag(type),
                        param);
                    return 1;
                }
            } break;
            default: {
                lexer_info(stderr, lexer);
                fprintf(stderr, "Not a recognized %s parameter: '%s'\n",
                    tredit_type_tag(type),
                    param);
                return 1;
            } break;
        }
    }
    if (_parser_next(parser)) return 1; /* Eat the ')' */

    if (type->tag == TREDIT_NODE_TAG_INTEGER) {
        int value = params->u.i.value;
        int min = tredit_params_get_min(params);
        int max = tredit_params_get_max(params);
        if (value < min) {
            lexer_info(stderr, lexer);
            fprintf(stderr, "Default value %i is below minimum: %i\n", value, min);
            return 1;
        } else if (value > max) {
            lexer_info(stderr, lexer);
            fprintf(stderr, "Default value %i is above maximum: %i\n", value, max);
            return 1;
        }
    }

    return 0;
}


static int _parser_get_typedef(struct parser *parser, const char **name_ptr, struct tredit_type **type_ptr) {
    struct lexer *lexer = parser->lexer;
    if (parser->verbose) {
        lexer_info(stderr, lexer);
        fprintf(stderr, "Parsing a type definition...\n");
    }
    const char *name;
    if (_parser_get_name(parser, &name)) return 1;
    struct tredit_type *type = ptr_map_get(&parser->type_defs, name);
    if (type && type->tag != TREDIT_NODE_TAG_NEWTYPE) {
        lexer_info(stderr, lexer);
        fprintf(stderr, "Redefinition of type '%s'\n",
            name);
        return 1;
    }
    {
        /* NOTE: all error handling within this block should be
        done with `goto type_err` */
        if (_parser_next(parser)) goto type_err;
        if (_parser_get_type(parser, &type)) goto type_err;
        if (ptr_map_set(&parser->type_defs, name, type)) goto type_err;
    }
    if (parser->verbose) {
        lexer_info(stderr, lexer);
        fprintf(stderr, "Parsed a type definition '%s'\n",
            name);
    }
    if (name_ptr) *name_ptr = name;
    if (type_ptr) *type_ptr = type;
    return 0;
type_err:
    lexer_info(stderr, lexer);
    fprintf(stderr, "Error while parsing a type definition '%s'\n",
        name);
    tredit_type_free(type);
    return 1;
}


static int _parser_get_type(struct parser *parser, struct tredit_type **type_ptr) {
    struct lexer *lexer = parser->lexer;
    struct tredit_type *type = NULL;
    /* NOTE: all error handling within this function should be done
    with `goto err` */
    if (parser->verbose) {
        lexer_info(stderr, lexer);
        fprintf(stderr, "Parsing a type...\n");
    }
    if (lexer_token_equals(lexer, "any")) {
        /* Parse "any" */
        if (parser->verbose) {
            lexer_info(stderr, lexer);
            fprintf(stderr, "Parsed \"any\"...\n");
        }
        if (_parser_next(parser)) goto err;
        type = &tredit_type_any;
    } else if (
        lexer_token_equals_char(lexer, '{') ||
        lexer_token_equals(lexer, "object") ||
        lexer_token_equals(lexer, "union")
    ) {
        /* Parse an object or union */
        bool is_union = lexer_token_equals(lexer, "union");
        if (parser->verbose) {
            lexer_info(stderr, lexer);
            fprintf(stderr, "Parsing %s...\n", is_union? "a union": "an object");
        }
        type = tredit_type_create(is_union? TREDIT_NODE_TAG_UNION: TREDIT_NODE_TAG_OBJECT);
        if (!type) goto err;
        if (lexer_token_equals_char(lexer, '{')) {
            if (_parser_next(parser)) goto err;
        } else {
            if (_parser_next(parser)) goto err; /* eat the "object"/"union" token */
            if (_parser_parse_params(parser, type)) goto err;
            if (_parser_expect_char(parser, '{')) goto err;
            if (_parser_next(parser)) goto err;
        }
        while (!lexer_token_equals_char(lexer, '}')) {
            /* Parse a field */
            if (parser->verbose) {
                lexer_info(stderr, lexer);
                fprintf(stderr, "Parsing a field...\n");
            }
            const char *field_name;
            struct tredit_type *field_type = NULL;
            if (_parser_get_name(parser, &field_name)) goto err;
            if (ptr_map_has(&type->u.fields, field_name)) {
                lexer_info(stderr, lexer);
                fprintf(stderr, "Redefinition of field '%s'\n",
                    field_name);
                goto err;
            }
            {
                /* NOTE: all error handling within this block should be
                done with `goto field_err` */
                if (_parser_next(parser)) goto field_err;
                if (_parser_expect_char(parser, ':')) goto field_err;
                if (_parser_next(parser)) goto field_err;
                if (_parser_get_type(parser, &field_type)) goto field_err;
                if (ptr_map_set(&type->u.fields, field_name, field_type)) goto field_err;
            }
            if (parser->verbose) {
                lexer_info(stderr, lexer);
                fprintf(stderr, "Parsed a field definition '%s'\n",
                    field_name);
            }
            continue;
            field_err:
            lexer_info(stderr, lexer);
            fprintf(stderr, "Error while parsing a field definition '%s'\n",
                field_name);
            tredit_type_free(field_type);
            goto err;
        }
        if (_parser_next(parser)) goto err;
        if (is_union && !type->u.fields.entries.len) {
            lexer_info(stderr, lexer);
            fprintf(stderr, "Union must have at least one field!\n");
            goto err;
        }
    } else if (lexer_token_equals(lexer, "array")) {
        /* Parse an array */
        if (parser->verbose) {
            lexer_info(stderr, lexer);
            fprintf(stderr, "Parsing an array...\n");
        }
        type = tredit_type_create(TREDIT_NODE_TAG_ARRAY);
        if (!type) goto err;
        if (_parser_next(parser)) goto err;
        if (_parser_parse_params(parser, type)) goto err;
        /* Parse children type */
        if (parser->verbose) {
            lexer_info(stderr, lexer);
            fprintf(stderr, "Parsing type of array's children...\n");
        }
        if (_parser_get_type(parser, &type->u.children_type)) goto err;
    } else if (lexer_token_equals(lexer, "string")) {
        /* Parse a string */
        type = tredit_type_create(TREDIT_NODE_TAG_STRING);
        if (!type) goto err;
        if (_parser_next(parser)) goto err;
        if (_parser_parse_params(parser, type)) goto err;
    } else if (lexer_token_equals(lexer, "bool")) {
        /* Parse a boolean */
        type = tredit_type_create(TREDIT_NODE_TAG_BOOLEAN);
        if (!type) goto err;
        if (_parser_next(parser)) goto err;
        if (_parser_parse_params(parser, type)) goto err;
    } else if (lexer_token_equals(lexer, "int")) {
        /* Parse an integer */
        type = tredit_type_create(TREDIT_NODE_TAG_INTEGER);
        if (!type) goto err;
        if (_parser_next(parser)) goto err;
        if (_parser_parse_params(parser, type)) goto err;
    } else if (lexer_token_equals_char(lexer, '@')) {
        /* Parse a typeref */
        if (_parser_next(parser)) goto err;
        /* Parse typeref name */
        if (parser->verbose) {
            lexer_info(stderr, lexer);
            fprintf(stderr, "Parsing typeref name...\n");
        }
        const char *type_name;
        if (_parser_get_name(parser, &type_name)) goto err;
        if (_parser_next(parser)) goto err;
        /* Get/create ref'd type */
        struct ptr_map_entry *typeref = ptr_map_get_entry(&parser->type_defs, type_name);
        if (!typeref) {
            if (ptr_map_set(&parser->type_defs, type_name, &tredit_type_newtype)) goto err;
            typeref = ptr_map_get_entry(&parser->type_defs, type_name);
        }
        type = tredit_type_create(TREDIT_NODE_TAG_TYPEREF);
        if (!type) goto err;
        type->u.typeref = typeref;
    } else if (lexer_token_equals(lexer, "type")) {
        /* Parse a typedef/typeref */
        if (_parser_next(parser)) goto err;
        const char *type_name;
        if (_parser_get_typedef(parser, &type_name, NULL)) goto err;
        /* Guaranteed to find a map entry, since _parser_get_typedef was
        successful */
        struct ptr_map_entry *entry = ptr_map_get_entry(&parser->type_defs, type_name);
        /* Create typeref */
        type = tredit_type_create(TREDIT_NODE_TAG_TYPEREF);
        if (!type) goto err;
        type->u.typeref = entry;
    } else if (lexer_token_equals(lexer, "ref")) {
        /* Parse a ref */
        type = tredit_type_create(TREDIT_NODE_TAG_REF);
        if (!type) goto err;
        if (_parser_next(parser)) goto err;
        if (_parser_parse_params(parser, type)) goto err;
        if (parser->verbose) {
            lexer_info(stderr, lexer);
            fprintf(stderr, "Parsing ref subtype...\n");
        }
        if (_parser_get_type(parser, &type->u.child_type)) goto err;
    } else {
        lexer_info(stderr, lexer);
        fprintf(stderr, "Unexpected token while parsing a type\n");
        goto err;
    }
    *type_ptr = type;
    if (parser->verbose) {
        lexer_info(stderr, lexer);
        fprintf(stderr, "Parsed a(n) %s type\n",
            tredit_type_tag(type));
    }
    return 0;
err:
    if (type) {
        lexer_info(stderr, lexer);
        fprintf(stderr, "Error while parsing a(n) %s type\n",
            tredit_type_tag(type));
        tredit_type_free(type);
    } else {
        lexer_info(stderr, lexer);
        fprintf(stderr, "Error while parsing a type\n");
    }
    return 1;
}


static void _validation_failure(struct parser *parser, struct tredit_node *node) {
    struct lexer *lexer = parser->lexer;
    lexer_info(stderr, lexer);
    fprintf(stderr, "Invalid node of type '%s': ",
        tredit_node_tag(node));
}


static int _parser_get_node(
    struct parser *parser,
    struct tredit_type *type,
    struct tredit_node **node_ptr,
    struct parser_weakref **weakref_ptr
) {
    /* Returns either a new node in *node_ptr, or a new weakref in
    *weakref_ptr */

    struct lexer *lexer = parser->lexer;
    struct tredit_node *node = NULL;
    /* NOTE: all error handling within this function should be done
    with `goto err` */
    if (parser->verbose) {
        lexer_info(stderr, lexer);
        fprintf(stderr, "Parsing a node...\n");
    }
    struct tredit_type *underlying_type;
    bool optional;
    bool weak;
    if (tredit_type_dereference(type, &underlying_type, &optional, &weak)) goto err;
    if (parser->verbose) {
        lexer_info(stderr, lexer);
        fprintf(stderr, "Expecting to parse a node (optional=%s weak=%s) of type '%s'...\n",
            optional? "true": "false",
            weak? "true": "false",
            tredit_type_tag(underlying_type));
    }

    if (weak) {
        /* Parse a weakref */
        if (_parser_expect_char(parser, '@')) goto err;
        if (_parser_next(parser)) goto err;

        /* Create weakref */
        struct parser_weakref *weakref = calloc(1, sizeof *weakref);
        if (!weakref) {
            perror(__func__);
            goto err;
        }
        if (ptr_array_append(&parser->weakrefs, weakref)) {
            free(weakref);
            goto err;
        }

        /* Parse weakref's parts */
        const char *node_name;
        if (_parser_get_name(parser, &node_name)) goto err;
        if (_parser_next(parser)) goto err;
        struct parser_weakref_part *part;
        if (parser_weakref_append_part(weakref, &part)) goto err;
        part->ownership_type = TREDIT_OWNERSHIP_TYPE_TOPLEVEL;
        part->u.name = node_name;
        while (lexer_token_equals_char(lexer, '.')) {
            if (_parser_next(parser)) goto err;
            if (lexer->token_type == LEXER_TOKEN_TYPE_NAME) {
                if (parser_weakref_append_part(weakref, &part)) goto err;
                part->ownership_type = TREDIT_OWNERSHIP_TYPE_FIELD;
                if (_parser_get_name(parser, &part->u.name)) goto err;
                if (_parser_next(parser)) goto err;
            } else if (lexer->token_type == LEXER_TOKEN_TYPE_INTEGER) {
                if (parser_weakref_append_part(weakref, &part)) goto err;
                part->ownership_type = TREDIT_OWNERSHIP_TYPE_INDEX;
                part->u.i = lexer->token_value;
                if (_parser_next(parser)) goto err;
            } else {
                lexer_info(stderr, lexer);
                fprintf(stderr, "Expected name or integer\n");
                goto err;
            }
        }

        /* NOTE: it's up to caller to populate weakref->node_ptr */

        *node_ptr = NULL;
        *weakref_ptr = weakref;
        return 0;
    }

    if (lexer_token_equals(lexer, "null")) {
        /* Parse a null */
        if (parser->verbose) {
            lexer_info(stderr, lexer);
            fprintf(stderr, "Parsing a null...\n");
        }
        node = &tredit_node_null;
        if (_parser_next(parser)) goto err;
    } else if (lexer_token_equals_char(lexer, '{')) {
        /* Parse an object */
        if (parser->verbose) {
            lexer_info(stderr, lexer);
            fprintf(stderr, "Parsing an object...\n");
        }
        node = tredit_node_create(TREDIT_NODE_TAG_OBJECT);
        if (!node) goto err;
        if (_parser_next(parser)) goto err;
        if (underlying_type->tag == TREDIT_NODE_TAG_OBJECT) {
            /* If we have an explicit type, initialize our fields (with just
            their names, and NULL values) so they're in the correct order */
            for (int i = 0; i < underlying_type->u.fields.entries.len; i++) {
                const char *field_name = ptr_map_get_name_i(&underlying_type->u.fields, i);
                if (ptr_map_set(&node->u.fields, field_name, NULL)) goto err;
            }
        }
        while (!lexer_token_equals_char(lexer, '}')) {
            /* Parse a field */
            if (parser->verbose) {
                lexer_info(stderr, lexer);
                fprintf(stderr, "Parsing a field...\n");
            }
            const char *field_name;
            struct tredit_node *field_node = NULL;
            struct tredit_type *field_type = &tredit_type_any;
            if (_parser_get_name(parser, &field_name)) goto err;
            /* NOTE: we use ptr_map_get, not ptr_map_has, since map entries
            with a value of NULL have been added for all of type's fields */
            if (ptr_map_get(&node->u.fields, field_name)) {
                lexer_info(stderr, lexer);
                fprintf(stderr, "Redefinition of field '%s'\n",
                    field_name);
                goto err;
            }
            if (underlying_type->tag == TREDIT_NODE_TAG_OBJECT) {
                if (!ptr_map_has(&underlying_type->u.fields, field_name)) {
                    lexer_info(stderr, lexer);
                    fprintf(stderr, "Undeclared field: '%s'\n", field_name);
                    goto err;
                }
                field_type = ptr_map_get(&underlying_type->u.fields, field_name);
            }
            {
                /* NOTE: all error handling within this block should be
                done with `goto field_err` */
                if (_parser_next(parser)) goto field_err;
                if (_parser_expect_char(parser, ':')) goto field_err;
                if (_parser_next(parser)) goto field_err;
                struct parser_weakref *weakref;
                if (_parser_get_node(parser, field_type, &field_node, &weakref)) goto field_err;
                if (weakref) {
                    if (ptr_map_set(&node->u.fields, field_name, &tredit_node_undefined)) goto field_err;
                    weakref->node_ptr = (struct tredit_node **)&ptr_map_get_entry(&node->u.fields, field_name)->value;
                } else {
                    field_node->ownership.ownership_type = TREDIT_OWNERSHIP_TYPE_FIELD;
                    field_node->ownership.owner = node;
                    field_node->ownership.u.name = field_name;
                    if (ptr_map_set(&node->u.fields, field_name, field_node)) goto field_err;
                }
            }
            if (parser->verbose) {
                lexer_info(stderr, lexer);
                fprintf(stderr, "Parsed a field '%s'\n",
                    field_name);
            }
            continue;
            field_err:
            lexer_info(stderr, lexer);
            fprintf(stderr, "Error while parsing a field '%s'\n",
                field_name);
            tredit_node_free(field_node);
            goto err;
        }
        if (_parser_next(parser)) goto err;
        if (underlying_type->tag == TREDIT_NODE_TAG_OBJECT) {
            /* Fill in missing fields with default values */
            for (int i = 0; i < underlying_type->u.fields.entries.len; i++) {
                struct tredit_node *field_node = ptr_map_get_i(&node->u.fields, i);
                if (field_node) continue;
                struct tredit_type *field_type = ptr_map_get_i(&underlying_type->u.fields, i);
                const char *field_name = ptr_map_get_name_i(&underlying_type->u.fields, i);
                /* NOTE: error handling within the following block should
                be done with `goto default_field_err` */
                {
                    if (tredit_node_create_default(field_type, &field_node)) goto default_field_err;
                    if (ptr_map_set(&node->u.fields, field_name, field_node)) goto default_field_err;
                }
                continue;
                default_field_err:
                lexer_info(stderr, lexer);
                fprintf(stderr, "Error while creating default node for object field '%s'\n",
                    field_name);
                tredit_node_free(field_node);
                goto err;
            }
        }
    } else if (lexer_token_equals_char(lexer, '[')) {
        /* Parse an array */
        if (parser->verbose) {
            lexer_info(stderr, lexer);
            fprintf(stderr, "Parsing an array...\n");
        }
        node = tredit_node_create(TREDIT_NODE_TAG_ARRAY);
        if (!node) goto err;
        if (_parser_next(parser)) goto err;
        struct tredit_type *elem_type = &tredit_type_any;
        if (underlying_type->tag == TREDIT_NODE_TAG_ARRAY) {
            elem_type = underlying_type->u.children_type;
        }
        int elem_i = 0;
        while (!lexer_token_equals_char(lexer, ']')) {
            /* Parse an element */
            if (parser->verbose) {
                lexer_info(stderr, lexer);
                fprintf(stderr, "Parsing an array element (index=%i)...\n",
                    elem_i);
            }
            struct tredit_node *elem_node = NULL;
            {
                /* NOTE: all error handling within this block should be
                done with `goto elem_err` */
                struct parser_weakref *weakref;
                if (_parser_get_node(parser, elem_type, &elem_node, &weakref)) goto elem_err;
                if (weakref) {
                    if (ptr_array_append(&node->u.children, &tredit_node_undefined)) goto elem_err;
                    weakref->node_ptr = (struct tredit_node **)&node->u.children.elems[node->u.children.len - 1];
                } else {
                    if (ptr_array_append(&node->u.children, elem_node)) goto elem_err;
                    elem_node->ownership.ownership_type = TREDIT_OWNERSHIP_TYPE_INDEX;
                    elem_node->ownership.owner = node;
                    elem_node->ownership.u.i = node->u.children.len - 1;
                }
            }
            if (parser->verbose) {
                lexer_info(stderr, lexer);
                fprintf(stderr, "Parsed an array element (index=%i)\n",
                    elem_i);
            }
            elem_i++;
            continue;
            elem_err:
            lexer_info(stderr, lexer);
            fprintf(stderr, "Error while parsing an array element (index=%i)\n",
                elem_i);
            tredit_node_free(elem_node);
            goto err;
        }
        if (_parser_next(parser)) goto err;
        if (
            underlying_type->tag == TREDIT_NODE_TAG_ARRAY &&
            underlying_type->params.u.a.len >= 0 &&
            node->u.children.len != underlying_type->params.u.a.len
        ) {
            lexer_info(stderr, lexer);
            fprintf(stderr, "Expected %i array elements, got %i\n",
                underlying_type->params.u.a.len,
                node->u.children.len);
            goto err;
        }
    } else if (lexer_token_equals(lexer, "union")) {
        /* Parse a union */
        if (parser->verbose) {
            lexer_info(stderr, lexer);
            fprintf(stderr, "Parsing a union...\n");
        }
        node = tredit_node_create(TREDIT_NODE_TAG_UNION);
        if (!node) goto err;
        if (_parser_next(parser)) goto err;
        /* Parse tag & child */
        if (_parser_expect_char(parser, '{')) goto err;
        if (_parser_next(parser)) goto err;
        const char *tag;
        if (_parser_get_name(parser, &tag)) goto err;
        if (_parser_next(parser)) goto err;
        node->u.u.tag = tag;
        struct tredit_type *child_type = &tredit_type_any;
        if (underlying_type->tag == TREDIT_NODE_TAG_UNION) {
            child_type = ptr_map_get(&underlying_type->u.fields, tag);
            if (!child_type) {
                lexer_info(stderr, lexer);
                fprintf(stderr, "Undeclared field: '%s'\n", tag);
                goto err;
            }
        }
        if (_parser_expect_char(parser, ':')) goto err;
        if (_parser_next(parser)) goto err;
        struct tredit_node *child_node;
        struct parser_weakref *weakref;
        if (_parser_get_node(parser, child_type, &child_node, &weakref)) goto err;
        if (weakref) {
            weakref->node_ptr = &node->u.u.child;
        } else {
            node->u.u.child = child_node;
            child_node->ownership.ownership_type = TREDIT_OWNERSHIP_TYPE_FIELD;
            child_node->ownership.owner = node;
            child_node->ownership.u.name = tag;
        }
        if (_parser_expect_char(parser, '}')) goto err;
        if (_parser_next(parser)) goto err;
    } else if (lexer->token_type == LEXER_TOKEN_TYPE_STRING) {
        /* Parse a string */
        node = tredit_node_create(TREDIT_NODE_TAG_STRING);
        if (!node) goto err;
        const char *value;
        if (_parser_get_string(parser, &value)) goto err;
        node->u.s = value;
        if (_parser_next(parser)) goto err;
    } else if (lexer_token_equals(lexer, "true") || lexer_token_equals(lexer, "false")) {
        /* Parse a boolean */
        bool value = lexer_token_equals(lexer, "true");
        node = tredit_node_create(TREDIT_NODE_TAG_BOOLEAN);
        if (!node) goto err;
        node->u.b = value;
        if (_parser_next(parser)) goto err;
    } else if (lexer->token_type == LEXER_TOKEN_TYPE_INTEGER) {
        /* Parse an integer */
        int value = lexer->token_value;
        int min = tredit_params_get_min(&underlying_type->params);
        int max = tredit_params_get_max(&underlying_type->params);
        if (value < min) {
            lexer_info(stderr, lexer);
            fprintf(stderr, "Node value %i is below minimum: %i\n", value, min);
            goto err;
        } else if (value > max) {
            lexer_info(stderr, lexer);
            fprintf(stderr, "Node value %i is below maximum: %i\n", value, max);
            goto err;
        }
        node = tredit_node_create(TREDIT_NODE_TAG_INTEGER);
        if (!node) goto err;
        node->u.i = value;
        if (_parser_next(parser)) goto err;
    } else if (lexer_token_equals(lexer, "default")) {
        /* Create a default node */
        if (tredit_node_create_default(type, &node)) goto err;
        if (_parser_next(parser)) goto err;
    } else {
        lexer_info(stderr, lexer);
        fprintf(stderr, "Unexpected token while parsing a node\n");
        goto err;
    }

    if (!tredit_node_matches_dereferenced_type(node, underlying_type, optional)) {
        _validation_failure(parser, node);
        fprintf(stderr, "Expected node of type '%s'\n",
            tredit_type_tag(underlying_type));
        goto err;
    }

    if (!tredit_node_singleton(node)) {
        node->params = underlying_type->params;
    }

    *node_ptr = node;
    *weakref_ptr = NULL;
    if (parser->verbose) {
        lexer_info(stderr, lexer);
        fprintf(stderr, "Parsed a(n) %s node\n",
            tredit_node_tag(node));
    }
    return 0;
err:
    if (node) {
        lexer_info(stderr, lexer);
        fprintf(stderr, "Error while parsing a(n) %s node\n",
            tredit_node_tag(node));
        tredit_node_free(node);
    } else {
        lexer_info(stderr, lexer);
        fprintf(stderr, "Error while parsing a node\n");
    }
    return 1;
}


int parser_parse(struct parser *parser) {
    struct lexer *lexer = parser->lexer;
    while (!lexer_done(lexer)) {
        if (lexer_token_equals(lexer, "type")) {
            if (_parser_next(parser)) return 1;
            if (_parser_get_typedef(parser, NULL, NULL)) return 1;
        } else if (lexer_token_equals(lexer, "node")) {
            if (_parser_next(parser)) return 1;
            if (parser->verbose) {
                lexer_info(stderr, lexer);
                fprintf(stderr, "Parsing a node definition...\n");
            }
            const char *name;
            struct tredit_type *type = NULL;
            struct tredit_node *node = NULL;
            if (_parser_get_name(parser, &name)) return 1;
            if (ptr_map_has(&parser->node_defs, name)) {
                lexer_info(stderr, lexer);
                fprintf(stderr, "Redefinition of node '%s'\n",
                    name);
                return 1;
            }
            {
                /* NOTE: all error handling within this block should be
                done with `goto node_err` */
                if (_parser_next(parser)) goto node_err;
                if (_parser_get_type(parser, &type)) goto node_err;
                struct parser_weakref *weakref;
                if (_parser_get_node(parser, type, &node, &weakref)) goto node_err;
                if (weakref) {
                    node = &tredit_node_undefined;
                } else {
                    node->ownership.ownership_type = TREDIT_OWNERSHIP_TYPE_TOPLEVEL;
                    node->ownership.u.name = name;
                }
                struct parser_node_def *def = malloc(sizeof *def);
                if (!def) {
                    perror(__func__);
                    goto node_err;
                }
                def->node = node;
                def->type = type;
                if (ptr_map_set(&parser->node_defs, name, def)) goto node_err;
                if (weakref) {
                    weakref->node_ptr = (struct tredit_node **)&ptr_map_get_entry(&parser->node_defs, name)->value;
                }
            }
            if (parser->verbose) {
                lexer_info(stderr, lexer);
                fprintf(stderr, "Parsed a node definition '%s'\n",
                    name);
            }
            continue;
            node_err:
            lexer_info(stderr, lexer);
            fprintf(stderr, "Error while parsing a node definition '%s'\n",
                name);
            tredit_type_free(type);
            tredit_node_free(node);
            return 1;
        } else {
            lexer_info(stderr, lexer);
            fprintf(stderr, "Expected 'type' or 'node'\n");
            return 1;
        }
    }

    /* Expand weakrefs */
    for (int i = 0; i < parser->weakrefs.len; i++) {
        struct parser_weakref *weakref = parser->weakrefs.elems[i];
        for (int j = 0; j < weakref->parts.len; j++) {
            struct parser_weakref_part *part = weakref->parts.elems[j];
            struct tredit_node *node;
            if (_lookup_weakref(&parser->node_defs, weakref, &node)) return 1;
            *weakref->node_ptr = node;
        }
    }

    /* Cleanup weakrefs, clear the weakrefs array */
    parser_cleanup_weakrefs(parser);
    ptr_array_clear(&parser->weakrefs);

    /* Verify no types left undefined */
    for (int i = 0; i < parser->type_defs.entries.len; i++) {
        const char *name = ptr_map_get_name_i(&parser->type_defs, i);
        struct tredit_type *type = ptr_map_get_i(&parser->type_defs, i);
        if (type->tag == TREDIT_NODE_TAG_NEWTYPE) {
            fprintf(stderr, "Undefined type was referred to: %s\n", name);
            return 1;
        }
    }

    return 0;
}


void parser_print_types(FILE *file, struct parser *parser) {
    struct ptr_map *types = &parser->type_defs;
    for (int i = 0; i < types->entries.len; i++) {
        const char *name = ptr_map_get_name_i(types, i);
        struct tredit_type *type = ptr_map_get_i(types, i);
        fprintf(file, "type %s ", name);
        tredit_type_print(file, type, 0);
        fputc('\n', file);
    }
}


void parser_print_nodes(FILE *file, struct parser *parser) {
    struct ptr_map *node_defs = &parser->node_defs;
    for (int i = 0; i < node_defs->entries.len; i++) {
        const char *name = ptr_map_get_name_i(node_defs, i);
        struct parser_node_def *def = ptr_map_get_i(node_defs, i);
        fprintf(file, "node %s ", name);
        tredit_type_print(file, def->type, 0);
        fputc(' ', file);
        tredit_node_print(file, def->node, 0);
        fputc('\n', file);
    }
}


void parser_print_hfile(FILE *file, struct parser *parser) {
    struct ptr_map *types = &parser->type_defs;
    for (int i = 0; i < types->entries.len; i++) {
        const char *name = ptr_map_get_name_i(types, i);
        struct tredit_type *type = ptr_map_get_i(types, i);
        fprintf(file, "typedef %s ", name);
        fprintf(file, "typedef %s;", name);
    }
}


void parser_print_cfile(FILE *file, struct parser *parser) {
}
