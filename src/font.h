#ifndef _FONT_H_
#define _FONT_H_

#include <stddef.h>


struct font_glyph {
    /* A glyph, i.e. an image representing a character */

    int c; /* The character whose glyph this object represents */

    /* An array of size glyph_w * glyph_h, each element is 1 (solid) or
    0 (transparent) */
    char *data;
};


struct font {
    char *name;
    int glyph_w;
    int glyph_h;
    int n_glyphs;
    int glyphs_size;
    struct font_glyph *glyphs;
};


void font_cleanup(struct font *font);
void font_dump(struct font *font, FILE *file);
struct font_glyph *font_get_glyph(struct font *font, int c);
void font_blockprint(struct font *font, FILE *file, const char *s);
int font_parse(struct font *font, const char *buf, size_t buf_len);

#endif
