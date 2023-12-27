#ifndef _TREDIT_C_
#define _TREDIT_C_

#include <stddef.h>
#include <stdbool.h>

#include "ptr_array.h"
#include "ptr_map.h"
#include "lexer.h"
#include "stringstore.h"


enum tredit_node_tag {
    TREDIT_NODE_TAG_UNDEFINED,
        /* Represents a node which does not have a valid value.
        E.g. this is the default value of a non-optional weakref. */
    TREDIT_NODE_TAG_NEWTYPE, /* only used by types, not nodes */
        /* Represents a type which has not been defined yet, e.g. because
        parser encountered a typeref for it, but no typedef yet. */
    TREDIT_NODE_TAG_TYPEREF, /* only used by types, not nodes */
    TREDIT_NODE_TAG_ARRAY,
    TREDIT_NODE_TAG_OBJECT,
    TREDIT_NODE_TAG_INTEGER,
    TREDIT_NODE_TAG_BOOLEAN,
    TREDIT_NODE_TAG_STRING,
    TREDIT_NODE_TAG_UNION,
    TREDIT_NODE_TAG_NULL,
    TREDIT_NODE_TAG_REF, /* only used by types, not nodes */
    TREDIT_NODE_TAG_ANY, /* only used by types, not nodes (?..) */
    TREDIT_NODE_TAGS
};


extern const char *tredit_node_tag_names[TREDIT_NODE_TAGS];
#define TREDIT_NODE_TAG_NAMES \
    "undefined", "newtype", "typeref", "array", "object", "int", \
    "bool", "string", "union", "null", "ref", "any"

extern struct tredit_type tredit_type_undefined;
extern struct tredit_type tredit_type_newtype;
extern struct tredit_type tredit_type_null;
extern struct tredit_type tredit_type_any;

extern struct tredit_node tredit_node_undefined;
extern struct tredit_node tredit_node_null;


struct tredit_params {
    union {
        struct {
            int base; /* if nonzero, values are printed in the indicated base (2, 8, or 16) */
            int size; /* size in bytes, i.e. the N in uintN_t. 0 for int. */
            bool is_unsigned;
            int value; /* default value */
        } i;
        struct {
            int len; /* for array, if >= 0, locks children length */
            bool is_inline; /* should be printed "inline", not indented */
        } a;
        struct {
            bool noweakrefs; /* if true, this type does not allow weakrefs to it */
            bool is_inline; /* should be printed "inline", not indented */
        } o; /* Used by object & union */
        struct {
            bool value; /* default value */
        } b;
        struct {
            const char *value; /* default value */
                /* NOTE: NULL means no default, *not* a default of NULL.
                NULL is not an allowed string value; use NULL nodes for that, and
                only with optional refs, e.g. optional ref-to-string. */
        } s;
        struct {
            bool optional; /* if true, this type is an optional pointer to u.child_type */
            bool weak; /* if true, this type is a weakref to u.child_type */
        } ref;
    } u;
};


struct tredit_type {
    int tag; /* enum tredit_node_tag */
    struct tredit_params params;
    union {
        struct ptr_map_entry *typeref; /* entry of parser->type_defs */
        struct ptr_map fields; /* struct tredit_type */
        struct tredit_type *children_type;
        struct tredit_type *child_type;
    } u;
};


enum tredit_ownership_type {
    TREDIT_OWNERSHIP_TYPE_NONE,
    TREDIT_OWNERSHIP_TYPE_TOPLEVEL,
    TREDIT_OWNERSHIP_TYPE_FIELD,
    TREDIT_OWNERSHIP_TYPE_INDEX,
    TREDIT_OWNERSHIP_TYPES
};


struct tredit_node_ownership {
    int ownership_type; /* enum tredit_ownership_type */
    struct tredit_node *owner; /* weakref, optional */
    union {
        const char *name; /* Used by TREDIT_OWNERSHIP_TYPE_TOPLEVEL, TREDIT_OWNERSHIP_TYPE_FIELD */
        int i; /* Used by TREDIT_OWNERSHIP_TYPE_INDEX */
    } u;
};


struct tredit_node {
    int tag; /* enum tredit_node_tag */
    struct tredit_node_ownership ownership;
    struct tredit_params params;
    union {
        int i;
        bool b;
        const char *s; /* NULL is not allowed! Use a NULL node for that. */
        struct ptr_map fields; /* struct tredit_node */
        struct ptr_array children; /* struct tredit_node */
        struct {
            const char *tag;
            struct tredit_node *child;
        } u;
    } u;
};


int tredit_params_get_min(struct tredit_params *params);
int tredit_params_get_max(struct tredit_params *params);

const char *tredit_type_tag(struct tredit_type *type);
const char *tredit_node_tag(struct tredit_node *node);

bool tredit_type_singleton(struct tredit_type *type);
bool tredit_node_singleton(struct tredit_node *node);

bool tredit_type_inline(struct tredit_type *type);
bool tredit_node_inline(struct tredit_node *node);

struct tredit_type *tredit_type_create(enum tredit_node_tag tag);
struct tredit_node *tredit_node_create(enum tredit_node_tag tag);
int tredit_type_dereference(struct tredit_type *type, struct tredit_type **type_ptr, bool *optional_ptr, bool *weak_ptr);
struct tredit_type *tredit_type_deref(struct tredit_type *type);
bool tredit_type_optional(struct tredit_type *type);
bool tredit_type_weak(struct tredit_type *type);
bool tredit_node_matches_dereferenced_type(struct tredit_node *node, struct tredit_type *type, bool optional);
bool tredit_node_matches_type(struct tredit_node *node, struct tredit_type *type);
int tredit_node_create_default(struct tredit_type *type, struct tredit_node **node_ptr);
struct tredit_node *tredit_node_get(struct tredit_node *node, const char *name);
struct tredit_node *tredit_node_get_i(struct tredit_node *node, int i);

void tredit_type_print(FILE *file, struct tredit_type *type, int depth);
void tredit_node_print(FILE *file, struct tredit_node *node, int depth);

void tredit_type_free(struct tredit_type *type);
void tredit_node_free(struct tredit_node *node);


#include "_tredit_walk.h"
#include "_tredit_parser.h"

#endif
