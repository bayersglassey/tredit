#ifndef _TREE_EDITOR_C_
#define _TREE_EDITOR_C_

#include <stdbool.h>

#include "ptr_array.h"
#include "ptr_map.h"


enum tredit_node_tag {
    TREDIT_NODE_TAG_ARRAY,
    TREDIT_NODE_TAG_OBJECT,
    TREDIT_NODE_TAG_INTEGER,
    TREDIT_NODE_TAG_BOOLEAN,
    TREDIT_NODE_TAG_STRING,
    TREDIT_NODE_TAGS
};


struct tredit_type {
    int tag; /* enum tredit_node_tag */
    int min; /* if INT_MIN, no minimum value */
    int max; /* if INT_MAX, no maximum value */
    bool wrap; /* if true, integer value wraps around from min to max and
        vice versa */
    bool locked; /* if true, value cannot be changed (for arrays, this means
        children cannot be added/removed/reordered) */
};


struct tredit_node {
    struct tredit_type *type; /* weakref */
    union {
        int i;
        bool b;
        char *s; /* owned */
        struct ptr_map fields; /* struct tredit_node */
        struct ptr_array children; /* struct tredit_node */
    } value;
    int selected; /* index into fields/children */
};

#endif
