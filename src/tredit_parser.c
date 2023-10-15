
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tredit_parser.h"


static void _parser_got_token(struct parser *parser) {
    struct lexer *lexer = parser->lexer;
    if (parser->verbose_lexer) {
        lexer_info(stderr, lexer);
        fprintf(stderr, "Got a token!\n");
    }
}


void parser_init(struct parser *parser) {
    _parser_got_token(parser);
}


static int _parser_next(struct parser *parser) {
    struct lexer *lexer = parser->lexer;
    if (lexer_next(lexer)) {
        lexer_info(stderr, lexer);
        fprintf(stderr, "Lexer error!\n");
        return 1;
    }
    _parser_got_token(parser);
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


static bool _parser_got_char(struct parser *parser, char expected) {
    struct lexer *lexer = parser->lexer;
    if (lexer->token_type != LEXER_TOKEN_TYPE_SINGLE_CHAR) return false;
    return lexer->buf[lexer->token_i] == expected;
}


static int _parser_expect_char(struct parser *parser, char expected) {
    struct lexer *lexer = parser->lexer;
    if (!_parser_got_char(parser, expected)) {
        lexer_info(stderr, lexer);
        fprintf(stderr, "Expected token '%c'\n",
            expected);
        return 1;
    }
    return 0;
}


static bool _parser_got_name(struct parser *parser, const char *expected) {
    struct lexer *lexer = parser->lexer;
    if (lexer->token_type != LEXER_TOKEN_TYPE_NAME) return false;
    return lexer_token_equals(lexer, expected);
}


static int _parser_expect_name(struct parser *parser, const char *expected) {
    struct lexer *lexer = parser->lexer;
    if (!_parser_got_name(parser, expected)) {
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
    if (parser->verbose_parser) {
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
    if (_parser_expect_char(parser, '(')) return 1;
    if (_parser_next(parser)) return 1;
    while (!_parser_got_char(parser, ')')) {
        const char *param;
        if (_parser_get_param(parser, &param)) return 1;
        if (!strcmp(param, "default")) {
            switch (type->tag) {
                case TREDIT_NODE_TAG_STRING: {
                    if (_parser_get_string(parser, &type->u.s)) return 1;
                    if (_parser_next(parser)) return 1;
                } break;
                case TREDIT_NODE_TAG_INTEGER: {
                    if (_parser_get_int(parser, &type->u.i)) return 1;
                    if (_parser_next(parser)) return 1;
                } break;
                case TREDIT_NODE_TAG_BOOLEAN: {
                    if (_parser_get_bool(parser, &type->u.b)) return 1;
                    if (_parser_next(parser)) return 1;
                } break;
                default: {
                    lexer_info(stderr, lexer);
                    fprintf(stderr, "Can't specify a default for '%s' types\n",
                        tredit_node_tag_names[type->tag]);
                    return 1;
                } break;
            }
        } else if (!strcmp(param, "min")) {
            if (_parser_get_int(parser, &type->min)) return 1;
            if (_parser_next(parser)) return 1;
        } else if (!strcmp(param, "max")) {
            if (_parser_get_int(parser, &type->max)) return 1;
            if (_parser_next(parser)) return 1;
        } else if (!strcmp(param, "len")) {
            if (_parser_get_int(parser, &type->len)) return 1;
            if (_parser_next(parser)) return 1;
        } else if (!strcmp(param, "wrap")) {
            if (_parser_get_bool(parser, &type->wrap)) return 1;
            if (_parser_next(parser)) return 1;
        } else if (!strcmp(param, "bit")) {
            if (_parser_get_bool(parser, &type->bit)) return 1;
            if (_parser_next(parser)) return 1;
        } else if (!strcmp(param, "inline")) {
            if (_parser_get_bool(parser, &type->is_inline)) return 1;
            if (_parser_next(parser)) return 1;
        } else {
            lexer_info(stderr, lexer);
            fprintf(stderr, "Not a recognized %s parameter: '%s'\n",
                tredit_node_tag_names[type->tag],
                param);
            return 1;
        }
    }
    if (_parser_next(parser)) return 1;
    return 0;
}


static int _parser_get_type(struct parser *parser, struct tredit_type **type_ptr) {
    struct lexer *lexer = parser->lexer;
    struct tredit_type *type = NULL;
    /* NOTE: all error handling within this function should be done
    with `goto err` */
    if (parser->verbose_parser) {
        lexer_info(stderr, lexer);
        fprintf(stderr, "Parsing a type...\n");
    }
    if (_parser_got_char(parser, '{') || _parser_got_name(parser, "object")) {
        /* Parse an object */
        type = tredit_type_create(TREDIT_NODE_TAG_OBJECT);
        if (!type) goto err;
        if (_parser_got_char(parser, '{')) {
            if (_parser_next(parser)) goto err;
        } else {
            if (_parser_next(parser)) goto err; /* eat the "object" token */
            if (_parser_parse_params(parser, type)) goto err;
            if (_parser_expect_char(parser, '{')) goto err;
            if (_parser_next(parser)) goto err;
        }
        while (!_parser_got_char(parser, '}')) {
            /* Parse a field */
            if (parser->verbose_parser) {
                lexer_info(stderr, lexer);
                fprintf(stderr, "Parsing a field...\n");
            }
            const char *field_name;
            struct tredit_type *field_type = NULL;
            if (_parser_get_name(parser, &field_name)) goto err;
            if (ptr_map_get(&type->u.fields, field_name)) {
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
            if (parser->verbose_parser) {
                lexer_info(stderr, lexer);
                fprintf(stderr, "Parsed a field '%s'\n",
                    field_name);
            }
            continue;
            field_err:
            lexer_info(stderr, lexer);
            fprintf(stderr, "Error while parsing a field definition '%s'\n",
                field_name);
            if (field_type) {
                tredit_type_cleanup(field_type);
                free(field_type);
            }
            goto err;
        }
        if (_parser_next(parser)) goto err;
    } else if (_parser_got_name(parser, "array")) {
        /* Parse an array */
        if (parser->verbose_parser) {
            lexer_info(stderr, lexer);
            fprintf(stderr, "Parsing an array...\n");
        }
        type = tredit_type_create(TREDIT_NODE_TAG_ARRAY);
        if (!type) goto err;
        if (_parser_next(parser)) goto err;
        if (_parser_parse_params(parser, type)) goto err;
        /* Parse children type */
        if (parser->verbose_parser) {
            lexer_info(stderr, lexer);
            fprintf(stderr, "Parsing type of array's children...\n");
        }
        if (_parser_get_type(parser, &type->u.children_type)) goto err;
    } else if (_parser_got_name(parser, "string")) {
        /* Parse a string */
        type = tredit_type_create(TREDIT_NODE_TAG_STRING);
        if (!type) goto err;
        if (_parser_next(parser)) goto err;
        if (_parser_parse_params(parser, type)) goto err;
    } else if (_parser_got_name(parser, "bool")) {
        /* Parse a boolean */
        type = tredit_type_create(TREDIT_NODE_TAG_BOOLEAN);
        if (!type) goto err;
        if (_parser_next(parser)) goto err;
        if (_parser_parse_params(parser, type)) goto err;
    } else if (_parser_got_name(parser, "int")) {
        /* Parse an integer */
        type = tredit_type_create(TREDIT_NODE_TAG_INTEGER);
        if (!type) goto err;
        if (_parser_next(parser)) goto err;
        if (_parser_parse_params(parser, type)) goto err;
    } else if (_parser_got_name(parser, "ref")) {
        /* Parse a ref */
        type = tredit_type_create(TREDIT_NODE_TAG_REF);
        if (!type) goto err;
        if (_parser_next(parser)) goto err;
        if (_parser_parse_params(parser, type)) goto err;
        if (_parser_get_name(parser, &type->u.ref_name)) goto err;
        if (_parser_next(parser)) goto err;
    } else {
        lexer_info(stderr, lexer);
        fprintf(stderr, "Unexpected token while parsing a type\n");
        goto err;
    }
    *type_ptr = type;
    if (parser->verbose_parser) {
        lexer_info(stderr, lexer);
        fprintf(stderr, "Parsed a(n) %s type\n",
            tredit_node_tag_names[type->tag]);
    }
    return 0;
err:
    lexer_info(stderr, lexer);
    if (type) {
        fprintf(stderr, "Error while parsing a(n) %s type\n",
            tredit_node_tag_names[type->tag]);
        tredit_type_cleanup(type);
        free(type);
    } else {
        fprintf(stderr, "Error while parsing a type\n");
    }
    return 1;
}


static int _parser_parse_types(struct parser *parser) {
    struct lexer *lexer = parser->lexer;
    while (_parser_got_name(parser, "type")) {
        if (_parser_next(parser)) return 1;
        if (parser->verbose_parser) {
            lexer_info(stderr, lexer);
            fprintf(stderr, "Parsing a type definition...\n");
        }
        const char *name;
        struct tredit_type *type = NULL;
        if (_parser_get_name(parser, &name)) return 1;
        if (ptr_map_get(parser->types, name)) {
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
            if (ptr_map_set(parser->types, name, type)) goto type_err;
        }
        if (parser->verbose_parser) {
            lexer_info(stderr, lexer);
            fprintf(stderr, "Parsed a type definition '%s'\n",
                name);
        }
        continue;
        type_err:
        lexer_info(stderr, lexer);
        fprintf(stderr, "Error while parsing a type definition '%s'\n",
            name);
        if (type) {
            tredit_type_cleanup(type);
            free(type);
        }
        return 1;
    }
    return 0;
}


int parser_parse(struct parser *parser) {
    struct lexer *lexer = parser->lexer;
    /* MAYBE TODO: parse includes?.. */
    if (_parser_parse_types(parser)) return 1;
    /* MAYBE TODO: parse a value?.. */
    if (!_parser_expect_token_type(parser, LEXER_TOKEN_TYPE_EOF)) return 1;
    return 0;
}
