#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

#include "../lexer.h"


/* Don't bother reading more input than this */
#define MAX_READ_BYTES (1024 * 1024 * 5)
char buf[MAX_READ_BYTES + 1];


static void print_help(FILE *file) {
    fprintf(file,
        "Options:\n"
        "   -h   --help           Shows this message\n"
        "   -v   --verbose        Verbose mode (log to stderr)\n"
        "   -vv                   Verbose mode (log to stdout)\n"
    );
}


static int parse(const char *buf, FILE *logfile) {
    struct lexer _lexer, *lexer = &_lexer;
    lexer_init(lexer, buf, logfile);

    while (!lexer_done(lexer)) {
        if (lexer_next(lexer)) {
            fprintf(stderr, "Lexer error at row %i, col %i\n",
                lexer->row + 1, lexer->col + 1);
            return 1;
        }
    }

    return 0;
}


int main(int n_args, char **args) {
    FILE *logfile = NULL;

    int arg_i = 1;
    for (; arg_i < n_args; arg_i++) {
        char *arg = args[arg_i];
        if (!strcmp(arg, "-h") || !strcmp(arg, "--help")) {
            print_help(stdout);
            return 0;
        } else if (!strcmp(arg, "-v") || !strcmp(arg, "--verbose")) {
            logfile = stderr;
        } else if (!strcmp(arg, "-vv")) {
            logfile = stdout;
        } else if (!strcmp(arg, "--")) {
            arg_i++;
            break;
        } else if (arg[0] == '-') {
            fprintf(stderr, "Unrecognized option: %s\n\n", arg);
            print_help(stderr);
            return 1;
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
            perror(__func__);
            return 1;
        }
    }

    size_t size_read = fread(buf, 1, MAX_READ_BYTES, file);
    if (ferror(file)) {
        fprintf(stderr, "fread: error\n");
        return 1;
    }
    buf[size_read] = '\0';

    int err = parse(buf, logfile);

    if (file != stdin) {
        if (fclose(file)) {
            perror(__func__);
            return 1;
        }
    }
    return err;
}
