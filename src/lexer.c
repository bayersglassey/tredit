
#include <ctype.h>
#include <string.h>
#include <stdlib.h>
#include <stdbool.h>

#include "lexer.h"


const char *lexer_token_type_names[LEXER_TOKEN_TYPES] = { LEXER_TOKEN_TYPE_NAMES };


void lexer_init(struct lexer *lexer, const char *buf, bool verbose) {
    memset(lexer, 0, sizeof(*lexer));
    lexer->verbose = verbose;
    lexer->buf = buf;
    lexer->buf_len = strlen(buf);
    lexer_next(lexer);
}


bool lexer_done(struct lexer *lexer) {
    return
        lexer->token_type == LEXER_TOKEN_TYPE_EOF ||
        lexer->token_type == LEXER_TOKEN_TYPE_ERROR;
}


bool lexer_token_equals(struct lexer *lexer, const char *expected) {
    return
        strlen(expected) == lexer->token_len &&
        !strncmp(lexer->buf + lexer->token_i, expected, lexer->token_len);
}


bool lexer_token_equals_char(struct lexer *lexer, char expected) {
    return lexer->token_len == 1 && lexer->buf[lexer->token_i] == expected;
}


int lexer_info(FILE *file, struct lexer *lexer) {
    return fprintf(file, "[row=%i col=%i pos=%i %s '%.*s'] ",
        lexer->row + 1,
        lexer->col + 1,
        lexer->token_i,
        lexer_token_type_names[lexer->token_type],
        lexer->token_len,
        lexer->buf + lexer->token_i);
}


static void _lexer_check_char(struct lexer *lexer, char c) {
    if (c == '\n') {
        lexer->row++;
        lexer->col = 0;
    } else {
        lexer->col++;
    }
}


static void _lexer_eat_whitespace(struct lexer *lexer) {
    /* Modifies lexer's token_i to point at the next non-whitespace
    character in lexer->buf.
    NOTE: comments count as whitespace. */
    int whitespace_i = lexer->token_i;
    while (lexer->token_i < lexer->buf_len) {
        char c = lexer->buf[lexer->token_i];
        if (c == '#') {
            /* Eat a comment */
            lexer->token_i++;
            while (lexer->token_i < lexer->buf_len) {
                char c = lexer->buf[lexer->token_i];
                if (c == '\n') break; /* EOL */
                lexer->token_i++;
            }
        } else if (isspace(c)) {
            /* Eat whitespace character */
            lexer->token_i++;
        } else {
            /* Found non-whitespace, stop eating */
            break;
        }
    }

    /* check chars in whitespace */
    int whitespace_len = lexer->token_i - whitespace_i;
    for (int i = 0; i < whitespace_len; i++) {
        char c = lexer->buf[whitespace_i + i];
        _lexer_check_char(lexer, c);
    }
}


int lexer_next(struct lexer *lexer) {
    /* Modifies lexer's token_i, token_len, token_type to point at the
    next token in lexer->buf */

    /* check chars in previous token */
    for (int i = 0; i < lexer->token_len; i++) {
        char c = lexer->buf[lexer->token_i + i];
        _lexer_check_char(lexer, c);
    }

    /* jump to the end of previous token */
    lexer->token_i += lexer->token_len;
    lexer->token_len = 0;
    lexer->token_value = 0;

    /* eat whitespace */
    _lexer_eat_whitespace(lexer);

    /* check for eof */
    if (lexer->token_i >= lexer->buf_len) {
        lexer->token_type = LEXER_TOKEN_TYPE_EOF;
        goto end;
    }

    /* peek at next char */
    char c = lexer->buf[lexer->token_i];
    if (strchr(LEXER_SINGLE_CHARS, c)) {
        /* parse a single special char, like "[]{}():=" */
        lexer->token_type = LEXER_TOKEN_TYPE_SINGLE_CHAR;
        lexer->token_len = 1;
    } else if (c == '_' || isalpha(c)) {
        /* parse a name */
        lexer->token_len++;
        while (lexer->token_i + lexer->token_len < lexer->buf_len) {
            char c = lexer->buf[lexer->token_i + lexer->token_len];
            if (c != '_' && !isalnum(c)) break;
            lexer->token_len++;
        }
        lexer->token_type = LEXER_TOKEN_TYPE_NAME;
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
    } else if (c == '"') {
        /* parse a string */
        lexer->token_len++;
        while (lexer->token_i + lexer->token_len < lexer->buf_len) {
            char c = lexer->buf[lexer->token_i + lexer->token_len];
            if (c == '\n') break;
            if (c == '"') {
                lexer->token_len++;
                lexer->token_type = LEXER_TOKEN_TYPE_STRING;
                goto end;
            }
            lexer->token_len++;
        }

        /* if we got this far, there was no ending '"', so it's a
        parse error */
        lexer->token_type = LEXER_TOKEN_TYPE_ERROR;
    } else {
        /* it's a parse error! */
        lexer->token_type = LEXER_TOKEN_TYPE_ERROR;
    }

end:
    if (lexer->verbose) {
        lexer_info(stderr, lexer);
        fprintf(stderr, "Got a token!\n");
    }
    return lexer->token_type == LEXER_TOKEN_TYPE_ERROR? 1: 0;
}
