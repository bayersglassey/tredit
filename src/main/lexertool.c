#include <stdio.h>

#include <SDL2/SDL.h>

#include "../lexer.h"


/* Don't bother reading more input than this */
#define MAX_READ_BYTES (1024 * 1024 * 5)
char buf[MAX_READ_BYTES + 1];


void print_help(FILE *file) {
    fprintf(file,
        "Options:\n"
        "   -h   --help           Shows this message\n"
    );
}


static int parse(const char *buf) {
    struct lexer _lexer, *lexer = &_lexer;
    lexer_init(lexer, buf);

    while (!lexer_done(lexer)) {
        fprintf(stderr, "[row=%i col=%i pos=%i] %s [%.*s]\n",
            lexer->row + 1,
            lexer->col + 1,
            lexer->token_i,
            lexer_token_type_names[lexer->token_type],
            lexer->token_len,
            lexer->buf + lexer->token_i);
        if (lexer_next(lexer)) {
            fprintf(stderr, "Lexer error at row %i, col %i\n",
                lexer->row + 1, lexer->col + 1);
            return 1;
        }
    }

    return 0;
}


int main(int n_args, char **args) {

    int arg_i = 1;
    for (; arg_i < n_args; arg_i++) {
        char *arg = args[arg_i];
        if (!strcmp(arg, "-h") || !strcmp(arg, "--help")) {
            print_help(stdout);
            exit(0);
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

    int err = parse(buf);

    if (file != stdin) {
        if (fclose(file)) {
            perror("fclose");
            return 1;
        }
    }
    return err;
}
