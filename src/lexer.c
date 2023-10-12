
#include <ctype.h>
#include <string.h>
#include <stdlib.h>
#include <stdbool.h>

#include "lexer.h"


/* TODO: populate lexer's row, col fields */


const char *lexer_token_type_names[LEXER_TOKEN_TYPES] = { LEXER_TOKEN_TYPE_NAMES };


void lexer_init(struct lexer *lexer, const char *buf) {
    memset(lexer, 0, sizeof(*lexer));
    lexer->buf = buf;
    lexer->buf_len = strlen(buf);
}


bool lexer_done(struct lexer *lexer) {
    return
        lexer->token_type == LEXER_TOKEN_TYPE_EOF ||
        lexer->token_type == LEXER_TOKEN_TYPE_ERROR;
}


static void _lexer_eat_whitespace(struct lexer *lexer) {
    while (1) {
        if (lexer->token_i >= lexer->buf_len) return; /* EOF */
        char c = lexer->buf[lexer->token_i];
        if (c == '#') {
            /* Eat a comment */
            while (1) {
                lexer->token_i++;
                if (lexer->token_i >= lexer->buf_len) return; /* EOF */
                char c = lexer->buf[lexer->token_i];
                if (c == '\n') break;
            }
        } else if (isspace(c)) {
            /* Eat whitespace character */
            lexer->token_i++;
        } else {
            /* Found non-whitespace, stop eating */
            return;
        }
    }
}


int lexer_next(struct lexer *lexer) {
    /* Modifies lexer's token_i, token_len, token_type to point at the
    next token in lexer->buf */

    /* jump to the end of previous token */
    lexer->token_i += lexer->token_len;
    lexer->token_len = 0;
    lexer->token_value = 0;

    /* eat whitespace */
    _lexer_eat_whitespace(lexer);

    /* check for eof */
    if (lexer->token_i >= lexer->buf_len) {
        lexer->token_type = LEXER_TOKEN_TYPE_EOF;
        return 0;
    }

    /* peek at next char */
    char c = lexer->buf[lexer->token_i];
    if (strchr(LEXER_SINGLE_CHARS, c)) {
        /* parse a single special char, like "[]{}():=" */
        lexer->token_type = LEXER_TOKEN_TYPE_SINGLE_CHAR;
        lexer->token_len = 1;
        return 0;
    } else if (c == '_' || isalpha(c)) {
        /* parse a name */
        lexer->token_len++;
        while (lexer->token_i + lexer->token_len < lexer->buf_len) {
            char c = lexer->buf[lexer->token_i + lexer->token_len];
            if (c != '_' && !isalnum(c)) break;
            lexer->token_len++;
        }
        lexer->token_type = LEXER_TOKEN_TYPE_NAME;
        return 0;
    } else if (c == '-' || isdigit(c)) {
        /* parse an integer */
        bool is_neg = c == '-';
        lexer->token_len++;
        while (lexer->token_i + lexer->token_len < lexer->buf_len) {
            char c = lexer->buf[lexer->token_i + lexer->token_len];
            if (!isdigit(c)) break;
            lexer->token_len++;
        }

        /* parse integer value from the token we just found */
        int value = 0;
        int i = is_neg? 1: 0;
        while (i < lexer->token_len) {
            char c = lexer->buf[lexer->token_i + i];
            value = value * 10 + (c - '0');
            i++;
        }

        lexer->token_type = LEXER_TOKEN_TYPE_INTEGER;
        lexer->token_value = is_neg? -value: value;
        return 0;
    } else if (c == '"') {
        /* parse a string */
        lexer->token_len++;
        while (lexer->token_i + lexer->token_len < lexer->buf_len) {
            char c = lexer->buf[lexer->token_i + lexer->token_len];
            if (c == '\n') break;
            if (c == '"') {
                lexer->token_len++;
                lexer->token_type = LEXER_TOKEN_TYPE_STRING;
                return 0;
            }
            lexer->token_len++;
        }

        /* if we got this far, there was no ending '"', so it's a
        parse error */
        lexer->token_type = LEXER_TOKEN_TYPE_ERROR;
        return 1;
    } else {
        /* it's a parse error! */
        lexer->token_type = LEXER_TOKEN_TYPE_ERROR;
        return 1;
    }
}
