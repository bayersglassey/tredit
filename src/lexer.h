#ifndef _LEXER_H_
#define _LEXER_H_


#define LEXER_SINGLE_CHARS "[]{}():="


enum lexer_token_type {
    LEXER_TOKEN_TYPE_SINGLE_CHAR, /* see LEXER_SINGLE_CHARS */
    LEXER_TOKEN_TYPE_NAME, /* e.g. some_name_2 */
    LEXER_TOKEN_TYPE_INTEGER, /* e.g. 123 */
    LEXER_TOKEN_TYPE_STRING, /* e.g. "hello!" */
    LEXER_TOKEN_TYPE_EOF,
    LEXER_TOKEN_TYPE_ERROR, /* when we encounter something unparseable */
    LEXER_TOKEN_TYPES
};


struct lexer {
    const char *buf;
    int buf_len;
    int row;
    int col;
    int token_i;
    int token_len;
    int token_type; /* enum lexer_token_type */
    int token_value; /* for when token_type == LEXER_TOKEN_TYPE_INTEGER */
};


void lexer_init(struct lexer *lexer, const char *buf);
int lexer_next(struct lexer *lexer);


#endif
