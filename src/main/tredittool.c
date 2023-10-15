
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
    );
}


static int parse(const char *buf, bool verbose_lexer, bool verbose_parser, bool print_types) {
    struct lexer lexer = {0};
    struct ptr_map types = {0}; /* struct tredit_type */
    struct stringstore stringstore = {0};
    struct parser parser = {
        .verbose_lexer = verbose_lexer,
        .verbose_parser = verbose_parser,
        .lexer = &lexer,
        .types = &types,
        .stringstore = &stringstore
    };
    lexer_init(&lexer, buf);
    parser_init(&parser);

    int err = parser_parse(&parser);

    if (print_types) for (int i = 0; i < types.entries.len; i++) {
        const char *name = ptr_map_get_name_i(&types, i);
        struct tredit_type *type = ptr_map_get_i(&types, i);
        fprintf(stdout, "type %s ", name);
        tredit_type_print(stdout, type, 0);
        fputc('\n', stdout);
    }

    for (int i = 0; i < types.entries.len; i++) {
        const char *name = ptr_map_get_name_i(&types, i);
        struct tredit_type *type = ptr_map_get_i(&types, i);
        tredit_type_cleanup(type);
        free(type);
    }
    ptr_map_cleanup(&types);
    stringstore_cleanup(&stringstore);
    return err;
}


int main(int n_args, char **args) {
    bool verbose_lexer = false;
    bool verbose_parser = false;
    bool print_types = false;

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

    int err = parse(buf, verbose_lexer, verbose_parser, print_types);

    if (file != stdin) {
        if (fclose(file)) {
            perror("fclose");
            return 1;
        }
    }
    return err;
}
