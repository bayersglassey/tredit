#ifndef _TREE_EDITOR_C_
#define _TREE_EDITOR_C_

#include <stdbool.h>

#include "ptr_array.h"


struct tredit_node_array;
struct tredit_node_object;
struct tredit_node_integer;
struct tredit_node_boolean;
struct tredit_node_string;
struct tredit_field;


enum tredit_node_tag {
    TREDIT_NODE_TAG_ARRAY,
    TREDIT_NODE_TAG_OBJECT,
    TREDIT_NODE_TAG_INTEGER,
    TREDIT_NODE_TAG_BOOLEAN,
    TREDIT_NODE_TAG_STRING,
    TREDIT_NODE_TAGS
};


struct tredit_node_array {
    struct ptr_array children; /* struct tredit_node */
    int selected; /* index into children */
    bool locked; /* if true, children cannot be added/removed/reordered */
};


struct tredit_node_object {
    struct ptr_array fields; /* struct tredit_field */
    int selected; /* index into fields */
};


struct tredit_node_integer {
    int value;
    int min; /* if INT_MIN, no minimum value */
    int max; /* if INT_MAX, no maximum value */
    bool wrap; /* if true, value wraps around from min to max and vice versa */
    bool locked; /* if true, value cannot be changed */
};


struct tredit_node_boolean {
    bool value;
    bool locked; /* if true, value cannot be changed */
};


struct tredit_node_string {
    char *value;
    bool locked; /* if true, value cannot be changed */
};


struct tredit_node {
    int tag; /* enum tredit_node_tag */
    union {
        struct tredit_node_array array;
        struct tredit_node_object object;
        struct tredit_node_integer integer;
        struct tredit_node_boolean boolean;
        struct tredit_node_string string;
    } u;
};


struct tredit_field {
    const char *name;
    struct tredit_node child;
};

#endif
