#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

#include "../tredit.h"
#include "../tredit_editor.h"


/* Don't bother reading more input than this */
#define MAX_READ_BYTES (1024 * 1024 * 5)
char buf[MAX_READ_BYTES + 1];


static void print_help(FILE *file) {
    fprintf(file,
        "Options:\n"
        "   -h   --help            Shows this message\n"
        "   -f   --file            Path of file to parse\n"
        "   -vl  --verbose-lexer   Verbose lexer\n"
        "   -vp  --verbose-parser  Verbose parser\n"
        "   -v   --verbose         Verbose lexer & parser\n"
        "   -pt  --print-types     Print all type definitions\n"
        "   -pn  --print-nodes     Print all nodes\n"
        "   -p   --print           Print all type definitions & nodes\n"
        "   -ph  --print-hfile     Print all type definitions as an .h file\n"
        "   -pc  --print-cfile     Print all type definitions as a .c file\n"
        "   -wt  --walk-types      Walk all types & print their tags\n"
        "   -wn  --walk-nodes      Walk all nodes & print their tags\n"
        "   -e   --edit            Start interactive editor for indicated node\n"
    );
}


static tredit_type_walk_func _print_type;
static int _print_type(struct tredit_type *type, struct tredit_type *parent, int i, const char *name, int depth, void *data) {
    /* For use with tredit_type_walk */
    for (int j = 0; j < depth; j++) fputs("  ", stdout);
    if (i >= 0) fprintf(stdout, "%i: ", i);
    if (name) fprintf(stdout, "%s: ", name);
    fprintf(stdout, "%s\n", tredit_type_tag(type));
    return 0;
}


static tredit_node_walk_func _print_node;
static int _print_node(struct tredit_node *node, struct tredit_node *parent, int i, const char *name, int depth, void *data) {
    /* For use with tredit_node_walk */
    for (int j = 0; j < depth; j++) fputs("  ", stdout);
    if (i >= 0) fprintf(stdout, "%i: ", i);
    if (name) fprintf(stdout, "%s: ", name);
    fprintf(stdout, "%s\n", tredit_node_tag(node));
    return 0;
}


int main(int n_args, char **args) {
    const char *filepath = NULL;
    bool verbose_lexer = false;
    bool verbose_parser = false;
    bool print_types = false;
    bool print_nodes = false;
    bool print_hfile = false;
    bool print_cfile = false;
    bool walk_types = false;
    bool walk_nodes = false;
    const char *edit_node_name = NULL;

    int arg_i = 1;
    for (; arg_i < n_args; arg_i++) {
        char *arg = args[arg_i];
        if (!strcmp(arg, "-h") || !strcmp(arg, "--help")) {
            print_help(stdout);
            exit(0);
        } else if (!strcmp(arg, "-f") || !strcmp(arg, "--file")) {
            if (++arg_i >= n_args) {
                fprintf(stderr, "Missing value for option: %s\n\n", arg);
                print_help(stderr);
                exit(1);
            }
            filepath = args[arg_i];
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
        } else if (!strcmp(arg, "-ph") || !strcmp(arg, "--print-hfile")) {
            print_hfile = true;
        } else if (!strcmp(arg, "-pc") || !strcmp(arg, "--print-cfile")) {
            print_cfile = true;
        } else if (!strcmp(arg, "-wt") || !strcmp(arg, "--walk-types")) {
            walk_types = true;
        } else if (!strcmp(arg, "-wn") || !strcmp(arg, "--walk-nodes")) {
            walk_nodes = true;
        } else if (!strcmp(arg, "-e") || !strcmp(arg, "--edit")) {
            if (++arg_i >= n_args) {
                fprintf(stderr, "Missing value for option: %s\n\n", arg);
                print_help(stderr);
                exit(1);
            }
            edit_node_name = args[arg_i];
        } else {
            fprintf(stderr, "Unrecognized option: %s\n\n", arg);
            print_help(stderr);
            exit(1);
        }
    }

    if (!filepath) {
        fprintf(stderr, "Missing required option: --filepath\n\n");
        print_help(stderr);
        exit(1);
    }
    FILE *file = filepath[0] == '-' && filepath[1] == '\0'? stdin: fopen(filepath, "r");
    if (!file) {
        perror(__func__);
        return 1;
    }

    size_t size_read = fread(buf, 1, MAX_READ_BYTES, file);
    if (ferror(file)) {
        fprintf(stderr, "fread: error\n");
        return 1;
    }
    buf[size_read] = '\0';

    {
        struct lexer _lexer = {0}, *lexer = &_lexer;
        struct ptr_map types = {0}; /* struct tredit_type */
        struct ptr_map nodes = {0}; /* struct tredit_node */
        struct stringstore stringstore = {0};
        struct parser _parser = {
            .verbose = verbose_parser,
            .lexer = lexer,
            .types = &types,
            .nodes = &nodes,
            .stringstore = &stringstore
        }, *parser = &_parser;
        lexer_init(lexer, buf, verbose_lexer? stderr: NULL);

        /* Parse */
        if (parser_parse(parser)) {
            fprintf(stderr,
                "NOTE: There were parse errors (try turning on verbose output)\n");
            return 1;
        }

        /* Print */
        if (print_types) parser_print_types(stdout, parser);
        if (print_nodes) parser_print_nodes(stdout, parser);
        if (print_hfile) parser_print_hfile(stdout, parser);
        if (print_cfile) parser_print_cfile(stdout, parser);
        if (walk_types) {
            for (int i = 0; i < parser->types->entries.len; i++) {
                const char *name = ptr_map_get_name_i(parser->types, i);
                struct tredit_type *type = ptr_map_get_i(parser->types, i);
                fprintf(stdout, "%s:\n", name);
                if (tredit_type_walk(type, NULL, -1, NULL, 1, &_print_type, NULL) == 1) return 1;
            }
        }
        if (walk_nodes) {
            for (int i = 0; i < parser->nodes->entries.len; i++) {
                const char *name = ptr_map_get_name_i(parser->nodes, i);
                struct tredit_node *node = ptr_map_get_i(parser->nodes, i);
                fprintf(stdout, "%s:\n", name);
                if (tredit_node_walk(node, NULL, -1, NULL, 1, &_print_node, NULL) == 1) return 1;
            }
        }

        /* Edit */
        if (edit_node_name) {
            edit_node_name = stringstore_add_copy(&stringstore, edit_node_name);
            if (!edit_node_name) return 1;
            struct tredit_node *node = ptr_map_get(parser->nodes, edit_node_name);
            if (!node) {
                fprintf(stderr, "Couldn't find node: %s\n", edit_node_name);
                fprintf(stderr, "Available nodes:\n");
                for (int i = 0; i < parser->nodes->entries.len; i++) {
                    const char *name = ptr_map_get_name_i(parser->nodes, i);
                    fprintf(stderr, " * %s\n", name);
                }
                return 1;
            }
            if (tredit_editor(node, parser->types, stdin, stdout)) return 1;
        }

        /* Cleanup nodes */
        for (int i = 0; i < nodes.entries.len; i++) {
            const char *name = ptr_map_get_name_i(&nodes, i);
            struct tredit_node *node = ptr_map_get_i(&nodes, i);
            struct tredit_type *type = node->type;
            tredit_node_free(node);
            /* NOTE: nodes in parser->nodes own their types */
            tredit_type_free(type);
        }
        ptr_map_cleanup(&nodes);

        /* Cleanup types */
        /* NOTE: this needs to happen *after* nodes are cleaned up, because
        cleaning up nodes may involve checking their types!
        E.g. weakrefs are not cleaned up. */
        for (int i = 0; i < types.entries.len; i++) {
            const char *name = ptr_map_get_name_i(&types, i);
            struct tredit_type *type = ptr_map_get_i(&types, i);
            tredit_type_free(type);
        }
        ptr_map_cleanup(&types);

        stringstore_cleanup(&stringstore);
    }

    if (file != stdin) if (fclose(file)) {
        perror(__func__);
        return 1;
    }
    return 0;
}
