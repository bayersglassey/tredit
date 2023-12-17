#ifndef _TREDIT_PARSER_H_
#define _TREDIT_PARSER_H_

#include "tredit.h"
#include "lexer.h"
#include "ptr_map.h"
#include "stringstore.h"


struct parser {
    bool verbose;
    struct lexer *lexer; /* weakref */
    struct ptr_map *types; /* weakref, struct tredit_type */
    struct ptr_map *nodes; /* weakref, struct tredit_node */
    struct stringstore *stringstore; /* weakref */
};


int parser_parse(struct parser *parser);

void parser_print_types(FILE *file, struct parser *parser);
void parser_print_nodes(FILE *file, struct parser *parser);
void parser_print_hfile(FILE *file, struct parser *parser);
void parser_print_cfile(FILE *file, struct parser *parser);

#endif
