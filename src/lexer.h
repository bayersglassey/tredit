#ifndef _LEXER_H_
#define _LEXER_H_

#include <stdbool.h>
#include <stdio.h>


#define LEXER_SINGLE_CHARS "[]{}():=@."


enum lexer_token_type {
    LEXER_TOKEN_TYPE_NONE, /* when we haven't parsed anything yet */
    LEXER_TOKEN_TYPE_SINGLE_CHAR, /* see LEXER_SINGLE_CHARS */
    LEXER_TOKEN_TYPE_NAME, /* e.g. some_name_2 */
    LEXER_TOKEN_TYPE_INTEGER, /* e.g. 123 */
    LEXER_TOKEN_TYPE_STRING, /* e.g. "hello!" */
    LEXER_TOKEN_TYPE_EOF,
    LEXER_TOKEN_TYPE_ERROR, /* when we encounter something unparseable */
    LEXER_TOKEN_TYPES
};


const char *lexer_token_type_names[LEXER_TOKEN_TYPES];
#define LEXER_TOKEN_TYPE_NAMES \
    "none", "single_char", "name", "integer", "string", "eof", "error"


struct lexer {
    FILE *logfile;
    const char *buf;
    int buf_len;
    int row;
    int col;
    int token_i;
    int token_len;
    int token_type; /* enum lexer_token_type */
    int token_value; /* for when token_type == LEXER_TOKEN_TYPE_INTEGER */
};


void lexer_init(struct lexer *lexer, const char *buf, FILE *logfile);
bool lexer_error(struct lexer *lexer);
bool lexer_done(struct lexer *lexer);
bool lexer_token_equals(struct lexer *lexer, const char *expected);
bool lexer_token_equals_char(struct lexer *lexer, char expected);
void lexer_info(FILE *file, struct lexer *lexer);
int lexer_next(struct lexer *lexer);


#endif
