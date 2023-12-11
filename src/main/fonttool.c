#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

#include "../font.h"


#define DEFAULT_FONT "data/fonts/basic.txt"
#define DEFAULT_MESSAGE \
    "THE QUICK BROWN\nFOX JUMPS OVER\nTHE LAZY DOG...\n" \
    "the quick brown\nfox jumps over\nthe lazy dog...\n" \
    "[12 + (34 - 56)]\n{= 78 / 90}\n" \
    "That's all, folks!\n"


/* Don't bother reading more input than this */
#define MAX_READ_BYTES (1024 * 1024 * 5)
char buf[MAX_READ_BYTES + 1];


void print_help(FILE *file) {
    fprintf(file,
        "Options:\n"
        "   -f   --font     FONT  Filename of a font\n"
        "                         Default: " DEFAULT_FONT "\n"
        "   -d   --dump           Dump a text representation of the font\n"
        "                         (instead of displaying message)\n"
        "   -m   --message  MSG   Message to display in the given font\n"
        "                         Default: " DEFAULT_MESSAGE "\n"
        "   -h   --help           Shows this message\n"
    );
}


int main(int n_args, char **args) {
    const char *font_filename = DEFAULT_FONT;
    const char *message = DEFAULT_MESSAGE;
    bool dump = false;

    int arg_i = 1;
    for (; arg_i < n_args; arg_i++) {
        char *arg = args[arg_i];
        if (!strcmp(arg, "-f") || !strcmp(arg, "--font")) {
            if (++arg_i >= n_args) {
                fprintf(stderr, "Missing value for option: %s\n\n", arg);
                print_help(stderr);
                return 1;
            }
            font_filename = args[arg_i];
        } else if (!strcmp(arg, "-d") || !strcmp(arg, "--dump")) {
            dump = true;
        } else if (!strcmp(arg, "-m") || !strcmp(arg, "--message")) {
            if (++arg_i >= n_args) {
                fprintf(stderr, "Missing value for option: %s\n\n", arg);
                print_help(stderr);
                return 1;
            }
            message = args[arg_i];
        } else if (!strcmp(arg, "-h") || !strcmp(arg, "--help")) {
            print_help(stdout);
            return 0;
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

    FILE *file = fopen(font_filename, "r");
    if (!file) {
        perror("fopen");
        return 1;
    }

    size_t size_read = fread(buf, 1, MAX_READ_BYTES, file);
    if (ferror(file)) {
        fprintf(stderr, "fread: error\n");
        return 1;
    }
    buf[size_read] = '\0';

    /* Parse font */
    struct font font = {0};
    if (font_parse(&font, buf, size_read)) return 1;

    /* Test font */
    if (dump) {
        font_dump(&font, stdout);
    } else {
        font_blockprint(&font, stdout, message);
    }

    /* Cleanup */
    font_cleanup(&font);
    if (fclose(file)) {
        perror("fclose");
        return 1;
    }
    return 0;
}
