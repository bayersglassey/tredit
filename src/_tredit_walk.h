#ifndef _TREDIT_WALK_H_
#define _TREDIT_WALK_H_

/* This file is included for you by tredit.h */


struct tredit_walk_step {
    void *target; /* the value of walk->target when this step was created */
    int i; /* Current element/field of target */
};


struct tredit_walk {
    void *root; /* struct tredit_type/tredit_node */
    void *target; /* struct tredit_type/tredit_node */
    struct ptr_array steps; /* struct tredit_walk_step */
    bool done;
};


/* These walk_func types represent functions called on each recursive step
of a type/node walk.
The meanings of the parameters are:
    parent: parent of this type/node
    name: field name of this type/node within parent (or NULL)
    i: field/element index of the type/node within parent (or -1)
    depth: depth of this type/node from the root
    data: arbitrary data specific to this func
The accepted return values are:
    0 = continue the walk
    1 = error
    2 = end the walk early
    3 = don't recurse into current node
*/
typedef int tredit_type_walk_func(struct tredit_type *type, struct tredit_type *parent, int i, const char *name, int depth, void *data);
typedef int tredit_node_walk_func(struct tredit_node *node, struct tredit_node *parent, int i, const char *name, int depth, void *data);

int tredit_type_walk(struct tredit_type *type, struct tredit_type *parent, int i, const char *name, int depth, tredit_type_walk_func *func, void *data);
int tredit_node_walk(struct tredit_node *node, struct tredit_node *parent, int i, const char *name, int depth, tredit_node_walk_func *func, void *data);

#endif
