#ifndef _TREDIT_PARSER_H_
#define _TREDIT_PARSER_H_

#include "tredit.h"
#include "lexer.h"
#include "ptr_map.h"
#include "stringstore.h"


struct parser {
    struct lexer *lexer; /* weakref */
    struct ptr_map *types; /* weakref, struct tredit_type */
    struct stringstore *stringstore; /* weakref */
};


int parser_parse(struct parser *parser);

#endif
