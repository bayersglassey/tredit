#ifndef _TREDIT_PARSER_H_
#define _TREDIT_PARSER_H_

/* This file is included for you by tredit.h */


struct parser_node_def {
    struct tredit_type *type;
    struct tredit_node *node;
};


struct parser {
    bool verbose;
    struct lexer *lexer; /* weakref */
    struct ptr_map type_defs; /* struct tredit_type */
    struct ptr_map node_defs; /* struct parser_node_def */
    struct stringstore *stringstore; /* weakref */
    struct ptr_array weakrefs; /* struct parser_weakref */
};


void parser_init(struct parser *parser, struct lexer *lexer, struct stringstore *stringstore, bool verbose);
void parser_cleanup(struct parser *parser);
int parser_parse(struct parser *parser);

void parser_print_types(FILE *file, struct parser *parser);
void parser_print_nodes(FILE *file, struct parser *parser);
void parser_print_hfile(FILE *file, struct parser *parser);
void parser_print_cfile(FILE *file, struct parser *parser);

#endif
