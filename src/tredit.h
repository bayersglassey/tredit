#ifndef _TREDIT_C_
#define _TREDIT_C_

#include <stddef.h>
#include <stdbool.h>

#include "ptr_array.h"
#include "ptr_map.h"
#include "lexer.h"
#include "stringstore.h"


enum tredit_node_tag {
    TREDIT_NODE_TAG_TYPEREF, /* only used by types, not nodes */
    TREDIT_NODE_TAG_ARRAY,
    TREDIT_NODE_TAG_OBJECT,
    TREDIT_NODE_TAG_INTEGER,
    TREDIT_NODE_TAG_BOOLEAN,
    TREDIT_NODE_TAG_STRING,
    TREDIT_NODE_TAG_UNION,
    TREDIT_NODE_TAG_NULL, /* only used by nodes, not types */
    TREDIT_NODE_TAG_REF, /* only used by types, not nodes */
    TREDIT_NODE_TAGS
};


extern const char *tredit_node_tag_names[TREDIT_NODE_TAGS];
#define TREDIT_NODE_TAG_NAMES \
    "typeref", "array", "object", "int", "bool", "string", "union", "null", "ref"


struct tredit_type {
    int tag; /* enum tredit_node_tag */
    struct ptr_map *types; /* struct tredit_type, used for dereferencing */

    /* Params: */
    int min; /* if INT_MIN, no minimum value */
    int max; /* if INT_MAX, no maximum value */
    int len; /* for array, if >= 0, locks children length */
    bool wrap; /* if true, integer value wraps around from min to max and
        vice versa */
    bool locked; /* if true, string/integer/boolean value cannot be changed */
    bool bit; /* boolean represented by 0/1 */
    bool is_inline; /* array/object should be printed "inline", not indented */
    bool optional; /* if true, this type is an optional pointer to u.child_type */
    bool weak; /* if true, this type is a weakref to u.child_type */

    /* Data: */
    union {
        const char *s; /* default string value (NULL means empty string) */
        int i; /* default integer value */
        bool b; /* default boolean value */
        const char *ref_name; /* name of another struct tredit_type */
        struct ptr_map fields; /* struct tredit_type */
        struct tredit_type *children_type;
        struct tredit_type *child_type;
    } u;
};


struct tredit_node {
    int tag; /* enum tredit_node_tag */
    struct tredit_type *type; /* weakref, optional */
    union {
        int i;
        bool b;
        char *s; /* owned; NULL means empty string */
        struct ptr_map fields; /* struct tredit_node */
        struct ptr_array children; /* struct tredit_node */
        struct {
            const char *tag;
            struct tredit_node *child;
        } u;
    } u;
    int selected; /* index into fields/children */
};


const char *tredit_type_tag(struct tredit_type *type);
const char *tredit_node_tag(struct tredit_node *node);

struct tredit_type *tredit_type_create(enum tredit_node_tag tag, struct ptr_map *types);
struct tredit_node *tredit_node_create(enum tredit_node_tag tag, struct tredit_type *type);
int tredit_type_dereference(struct tredit_type *type, struct tredit_type **type_ptr, bool *optional_ptr, bool *weak_ptr);
struct tredit_type *tredit_type_deref(struct tredit_type *type);
bool tredit_type_optional(struct tredit_type *type);
bool tredit_type_weak(struct tredit_type *type);
bool tredit_node_matches_dereferenced_type(struct tredit_node *node, struct tredit_type *type, bool optional);
bool tredit_node_matches_type(struct tredit_node *node, struct tredit_type *type);
int tredit_node_create_default(struct tredit_type *type, struct tredit_node **node_ptr);

void tredit_type_print(FILE *file, struct tredit_type *type, int depth);
void tredit_node_print(FILE *file, struct tredit_node *node, int depth);

void tredit_type_cleanup(struct tredit_type *type);
void tredit_node_cleanup(struct tredit_node *node);


#include "_tredit_walk.h"
#include "_tredit_parser.h"

#endif
