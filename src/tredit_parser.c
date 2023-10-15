
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tredit_parser.h"


static int _parser_next(struct parser *parser) {
    struct lexer *lexer = parser->lexer;
    if (lexer_next(lexer)) {
        lexer_info(stderr, lexer);
        fprintf(stderr, "Lexer error!\n");
        return 1;
    }
    if (false) {
        lexer_info(stderr, lexer);
        fprintf(stderr, "Got a token!\n");
    }
    return 0;
}


static int _parser_expect_token_type(struct parser *parser, enum lexer_token_type token_type) {
    struct lexer *lexer = parser->lexer;
    if (lexer->token_type != token_type) {
        lexer_info(stderr, lexer);
        fprintf(stderr, "Expected %s token\n",
            lexer_token_type_names[token_type]);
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
    return !strncmp(lexer->buf + lexer->token_i, expected, lexer->token_len);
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


static int _parser_get_type(struct parser *parser, struct tredit_type **type_ptr) {
    struct lexer *lexer = parser->lexer;
    struct tredit_type *type;
    if (_parser_got_char(parser, '{')) {
        if (_parser_next(parser)) return 1;
        type = tredit_type_create(TREDIT_NODE_TAG_OBJECT);
        if (!type) {
            lexer_info(stderr, lexer);
            fprintf(stderr, "Error while parsing a type\n");
            return 1;
        }

        /* TODO: parse fields */

        _parser_expect_char(parser, '}');
        if (_parser_next(parser)) return 1;
    } else if (_parser_got_char(parser, '[')) {
        if (_parser_next(parser)) return 1;
        type = tredit_type_create(TREDIT_NODE_TAG_ARRAY);
        if (!type) {
            lexer_info(stderr, lexer);
            fprintf(stderr, "Error while parsing a type\n");
            return 1;
        }

        /* TODO: parse children */

        _parser_expect_char(parser, ']');
        if (_parser_next(parser)) return 1;
    } else {
        lexer_info(stderr, lexer);
        fprintf(stderr, "Unexpected %s token while parsing a type\n",
            lexer_token_type_names[lexer->token_type]);
        return 1;
    }
    *type_ptr = type;
    return 0;
}


static int _parser_parse_types(struct parser *parser) {
    struct lexer *lexer = parser->lexer;
    while (_parser_got_name(parser, "type")) {
        if (_parser_next(parser)) return 1;
        const char *name;
        if (_parser_get_name(parser, &name)) return 1;
        if (_parser_next(parser)) return 1;
        if (ptr_map_get(parser->types, name)) {
            lexer_info(stderr, lexer);
            fprintf(stderr, "Redefinition of type \"%s\"\n",
                name);
            return 1;
        }
        struct tredit_type *type;
        if (_parser_get_type(parser, &type)) return 1;
        if (ptr_map_set(parser->types, name, type)) {
            lexer_info(stderr, lexer);
            fprintf(stderr, "Error while parsing type\n");
            tredit_type_cleanup(type);
            free(type);
            return 1;
        }
    }
    return 0;
}


int parser_parse(struct parser *parser) {
    struct lexer *lexer = parser->lexer;
    /* MAYBE TODO: parse includes?.. */
    if (_parser_parse_types(parser)) return 1;
    /* MAYBE TODO: parse a value?.. */
    return 0;
}
