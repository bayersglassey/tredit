
#include <stdio.h>

#include <SDL2/SDL.h>

#include "../tredit.h"
#include "../tredit_parser.h"


/* Don't bother reading more input than this */
#define MAX_READ_BYTES (1024 * 1024 * 5)
char buf[MAX_READ_BYTES + 1];


void print_help(FILE *file) {
    fprintf(file,
        "Options:\n"
        "   -h   --help            Shows this message\n"
        "   -vl  --verbose-lexer   Verbose lexer\n"
        "   -vp  --verbose-parser  Verbose parser\n"
        "   -v   --verbose         Verbose lexer & parser\n"
        "   -pt  --print-types     Print all type definitions\n"
        "   -pn  --print-nodes     Print all nodes\n"
        "   -p   --print           Print all type definitions & nodes\n"
    );
}


static int parse(const char *buf, bool verbose_lexer, bool verbose_parser, bool print_types, bool print_nodes) {
    struct lexer lexer = {0};
    struct ptr_map types = {0}; /* struct tredit_type */
    struct ptr_map nodes = {0}; /* struct tredit_node */
    struct stringstore stringstore = {0};
    struct parser parser = {
        .verbose = verbose_parser,
        .lexer = &lexer,
        .types = &types,
        .nodes = &nodes,
        .stringstore = &stringstore
    };
    lexer_init(&lexer, buf, verbose_lexer);

    int err = parser_parse(&parser);
    if (print_types) parser_print_types(stdout, &parser);
    if (print_nodes) parser_print_nodes(stdout, &parser);

    /* Cleanup types */
    for (int i = 0; i < types.entries.len; i++) {
        const char *name = ptr_map_get_name_i(&types, i);
        struct tredit_type *type = ptr_map_get_i(&types, i);
        tredit_type_cleanup(type);
        free(type);
    }
    ptr_map_cleanup(&types);

    /* Cleanup nodes */
    for (int i = 0; i < nodes.entries.len; i++) {
        const char *name = ptr_map_get_name_i(&nodes, i);
        struct tredit_node *node = ptr_map_get_i(&nodes, i);
        struct tredit_type *type = node->type;
        tredit_node_cleanup(node);
        free(node);
        /* NOTE: nodes in parser->nodes own their types */
        tredit_type_cleanup(type);
        free(type);
    }
    ptr_map_cleanup(&nodes);

    stringstore_cleanup(&stringstore);
    return err;
}


int main(int n_args, char **args) {
    bool verbose_lexer = false;
    bool verbose_parser = false;
    bool print_types = false;
    bool print_nodes = false;

    int arg_i = 1;
    for (; arg_i < n_args; arg_i++) {
        char *arg = args[arg_i];
        if (!strcmp(arg, "-h") || !strcmp(arg, "--help")) {
            print_help(stdout);
            exit(0);
        } else if (!strcmp(arg, "-vl") || !strcmp(arg, "--verbose-lexer")) {
            verbose_lexer = true;
        } else if (!strcmp(arg, "-vp") || !strcmp(arg, "--verbose-parser")) {
            verbose_parser = true;
        } else if (!strcmp(arg, "-v") || !strcmp(arg, "--verbose")) {
            verbose_lexer = verbose_parser = true;
        } else if (!strcmp(arg, "-pt") || !strcmp(arg, "--print-types")) {
            print_types = true;
        } else if (!strcmp(arg, "-pn") || !strcmp(arg, "--print-nodes")) {
            print_nodes = true;
        } else if (!strcmp(arg, "-p") || !strcmp(arg, "--print")) {
            print_types = print_nodes = true;
        } else if (!strcmp(arg, "--")) {
            arg_i++;
            break;
        } else if (arg[0] == '-') {
            fprintf(stderr, "Unrecognized option: %s\n\n", arg);
            print_help(stderr);
            exit(1);
        } else {
            break;
        }
    }

    FILE *file = stdin;
    if (arg_i < n_args) {
        char *filename = args[arg_i];
        if (arg_i < n_args - 1) {
            fprintf(stderr, "Extra positional arguments after: %s\n\n", filename);
            print_help(stderr);
            exit(1);
        }
        file = fopen(filename, "r");
        if (!file) {
            perror("fopen");
            return 1;
        }
    }

    size_t size_read = fread(buf, 1, MAX_READ_BYTES, file);
    if (ferror(file)) {
        fprintf(stderr, "fread: error\n");
        return 1;
    }
    buf[size_read] = '\0';

    int err = parse(buf, verbose_lexer, verbose_parser, print_types, print_nodes);
    if (err) {
        fprintf(stderr, "NOTE: There were parse errors (try turning on verbose output)\n");
    }

    if (file != stdin) {
        if (fclose(file)) {
            perror("fclose");
            return 1;
        }
    }
    return err;
}
