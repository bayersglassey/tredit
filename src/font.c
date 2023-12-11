#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <ctype.h>

#include "font.h"


void font_cleanup(struct font *font) {
    for (int i = 0; i < font->n_glyphs; i++) {
        struct font_glyph *glyph = &font->glyphs[i];
        free(glyph->data);
    }
    free(font->glyphs);
}


void font_dump(struct font *font, FILE *file) {
    int glyph_w = font->glyph_w;
    int glyph_h = font->glyph_h;
    fprintf(file, "\"%s\" %i %i\n", font->name, glyph_w, glyph_h);
    for (int i = 0; i < font->n_glyphs; i++) {
        struct font_glyph *glyph = &font->glyphs[i];
        fprintf(file, "'%c'\n", glyph->c);
        for (int y = 0; y < glyph_h; y++) {
            for (int x = 0; x < glyph_w; x++) {
                char c = glyph->data[y * glyph_w + x];
                fputc(c? '#': '.', file);
            }
            fputc('\n', file);
        }
    }
}


struct font_glyph *font_get_glyph(struct font *font, int c) {
    if (c == EOF) return NULL;
    for (int i = 0; i < font->n_glyphs; i++) {
        struct font_glyph *glyph = &font->glyphs[i];
        if (glyph->c == c) return glyph;
    }
    return NULL;
}


void font_blockprint(struct font *font, FILE *file, const char *s) {
    /* Prints the given message, rendered in the given font, with pixels
    represented by the characters " ▀▄█" */

    /* Strings (they look like single characters, but some of them are
    multi-byte UTF-8) representing two pixels, one on top of the other */
    static const char *DOUBLE_PIXELS[4] = {" ", "▀", "▄", "█"};

    int glyph_w = font->glyph_w;
    int glyph_h = font->glyph_h;
    while (1) {
        const char *line = s;
        char c = '\0';
        for (int y = 0; y < glyph_h; y += 2) {
            s = line;
            while (c = *s++, c && c != '\n') {
                struct font_glyph *glyph = font_get_glyph(font, c);
                if (glyph) {
                    char *data = glyph->data + y * glyph_w;
                    for (int x = 0; x < glyph_w; x++) {
                        bool p0 = data[x];
                        bool p1 = y + 1 < glyph_h? data[glyph_w + x]: false;
                        const char *p = DOUBLE_PIXELS[p1 * 2 + p0];
                        fputs(p, file);
                    }
                } else {
                    for (int x = 0; x < glyph_w; x++) fputc(' ', file);
                }
            }
            fputc('\n', file);
        }
        if (!c) return;
    }
}


int font_parse(struct font *font, const char *buf, size_t buf_len) {
    /* Parses a font from the given buffer.
    The given font object is assumed to be zeroed.
    Returns 0 on success, 1 otherwise. */

    int c;
    int i = 0;
    int col = 0;
    int row = 1;

    int n_glyphs = 0;
    int glyphs_size = 0;
    struct font_glyph *glyphs = NULL;

#   define AS_CHAR(_C) (isprint(_C)? (char)(_C): ' ')

#   define INFO fprintf(stderr, "font_parse (row=%i col=%i char=%i [%c]): ", row, col, c, AS_CHAR(c));

#   define PERROR(_MSG) { INFO perror(_MSG); goto err; }

#   define NEXT { \
        c = i < buf_len? buf[i++]: EOF; \
        if (c == '\n') { \
            col = 0; \
            row ++; \
        } else { \
            col ++; \
        } \
    }

#   define EXPECT(_C) if (c != _C) { \
        INFO fprintf(stderr, "expected [%c]\n", AS_CHAR(_C)); \
        goto err; \
    }

#   define GET(_C) { EXPECT(_C) NEXT }

#   define PARSE_STRING(_S) { \
        GET('"') \
        int i0 = i; \
        while (1) { \
            if (c == '"' || c == EOF) break; \
            NEXT \
        } \
        int len = i - i0; \
        GET('"') \
        char *s = malloc(len + 1); \
        if (!s) PERROR("malloc string") \
        strncpy(s, buf + 1, len); \
        _S = s; \
    }

#   define PARSE_INT(_N) { \
        int n = 0; \
        bool neg = c == '-'; \
        if (neg) NEXT \
        while (1) { \
            if (c < '0' || c > '9') break; \
            n = n * 10 + (c - '0'); \
            NEXT \
        } \
        if (neg) n = -n; \
        _N = n; \
    }

    /* Get first character */
    NEXT

    /* Parse font name, glyph_w, glyph_h */
    char *name;
    int glyph_w, glyph_h;
    PARSE_STRING(name)
    GET(' ')
    PARSE_INT(glyph_w)
    GET(' ')
    PARSE_INT(glyph_h)
    GET('\n')

    /* Set up array of glyphs */
    glyphs_size = 40;
    glyphs = malloc((sizeof *glyphs) * glyphs_size);
    if (!glyphs) PERROR("malloc glyphs")

    while (1) {
        /* Each time through this loop, we parse a single glyph */

        /* Eat empty lines */
        while (c == '\n') NEXT

        /* NOTE: '!' can be used to end the font file early.
        This may be useful for leaving around comments or half-finished
        stuff at the end of the file, after a row of "!!!!!"... */
        if (c == EOF || c == '!') break;

        /* Get a character surrounded by quotes, i.e. QUOTE CHAR QUOTE.
        The QUOTEs can both be "'", or both be '"'. */
        if (c != '\'' && c != '"') {
            INFO fprintf(stderr, "expected ['] or [\"]\n");
            goto err;
        }
        char open_quote = c;
        NEXT
        if (!isprint(c)) {
            INFO fprintf(stderr, "expected printable character\n");
            goto err;
        }
        int glyph_c = c;
        NEXT
        GET(open_quote)
        GET('\n')

        /* Allocate a new glyph */
        if (n_glyphs >= glyphs_size) {
            glyphs_size *= 2;
            struct font_glyph *new_glyphs = realloc(glyphs, (sizeof *glyphs) * glyphs_size);
            if (!new_glyphs) PERROR("realloc glyphs")
            glyphs = new_glyphs;
        }
        n_glyphs++;
        struct font_glyph *glyph = &glyphs[n_glyphs - 1];
        glyph->c = glyph_c;
        glyph->data = malloc(glyph_w * glyph_h);
        if (!glyph->data) PERROR("malloc glyph data")

        /* Parse the glyph */
        for (int y = 0; y < glyph_h; y++) {
            for (int x = 0; x < glyph_w; x++) {
                if (c != '.' && c != '#') {
                    INFO fprintf(stderr, "expected [.] or [#]\n");
                    goto err;
                }
                glyph->data[y * glyph_w + x] = c == '#';
                NEXT
            }
            GET('\n')
        }
    }

    font->name = name;
    font->glyph_w = glyph_w;
    font->glyph_h = glyph_h;
    font->n_glyphs = n_glyphs;
    font->glyphs_size = glyphs_size;
    font->glyphs = glyphs;
    return 0;
err:
    for (int j = 0; j < n_glyphs; j++) {
        struct font_glyph *glyph = &glyphs[j];
        free(glyph->data);
    }
    free(glyphs);
    return 1;
}
