#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

#include "tredit_editor.h"


#define SELECTED_CHAR '+'
#define UNSELECTED_CHAR ' '


struct stack_elem {
    struct tredit_node *node; /* weakref */
    struct tredit_type *type; /* weakref */

    /* Index of selected child (array element or object field).
    The child node should be the next one down in the stack. */
    int selected_i;
};


static struct stack_elem *create_stack_elem(struct tredit_node *node, struct tredit_type *type) {
    struct stack_elem *stack_elem = malloc(sizeof(*stack_elem));
    if (!stack_elem) {
        perror(__func__);
        return NULL;
    }
    stack_elem->node = node;
    stack_elem->type = type;
    struct tredit_type *underlying_type = tredit_type_deref(type);
    if (underlying_type && underlying_type->tag == TREDIT_NODE_TAG_UNION) {
        stack_elem->selected_i = ptr_map_indexof(&underlying_type->u.fields, node->u.u.tag);
    } else {
        stack_elem->selected_i = 0;
    }
    return stack_elem;
}


static int stack_elem_len(struct stack_elem *stack_elem) {
    if (stack_elem->node->tag == TREDIT_NODE_TAG_OBJECT) {
        return stack_elem->node->u.fields.entries.len;
    } else if (stack_elem->node->tag == TREDIT_NODE_TAG_ARRAY) {
        return stack_elem->node->u.children.len;
    } else if (stack_elem->node->tag == TREDIT_NODE_TAG_UNION) {
        struct tredit_type *type = tredit_type_deref(stack_elem->type);
        if (type) return type->u.fields.entries.len;
    }
    return -1;
}


static struct tredit_node *_get_selected_node(struct stack_elem *stack_elem) {
    struct tredit_node *node = stack_elem->node;
    if (node->tag == TREDIT_NODE_TAG_OBJECT) {
        if (!node->u.fields.entries.len) return NULL;
        return ptr_map_get_i(&node->u.fields, stack_elem->selected_i);
    } else if (node->tag == TREDIT_NODE_TAG_ARRAY) {
        if (!node->u.children.len) return NULL;
        return node->u.children.elems[stack_elem->selected_i];
    } else if (node->tag == TREDIT_NODE_TAG_UNION) {
        struct tredit_type *type = tredit_type_deref(stack_elem->type);
        if (!type) return node->u.u.child;
        const char *selected_tag = ptr_map_get_name_i(&type->u.fields, stack_elem->selected_i);
        if (node->u.u.tag == selected_tag) return node->u.u.child;
    }
    return NULL;
}


static struct tredit_type *_get_selected_type(struct stack_elem *stack_elem) {
    struct tredit_type *type = stack_elem->type;
    if (type->tag == TREDIT_NODE_TAG_OBJECT) {
        if (!type->u.fields.entries.len) return NULL;
        return ptr_map_get_i(&type->u.fields, stack_elem->selected_i);
    } else if (type->tag == TREDIT_NODE_TAG_ARRAY) {
        return type->u.child_type;
    } else if (type->tag == TREDIT_NODE_TAG_UNION) {
        return ptr_map_get_i(&type->u.fields, stack_elem->selected_i);
    }
    return NULL;
}


static int _set_selected_node(struct stack_elem *stack_elem, struct tredit_node *new_node) {
    struct tredit_node *node = stack_elem->node;
    struct tredit_node **new_node_ptr = NULL;

    /* TODO: check types */

    if (node->tag == TREDIT_NODE_TAG_OBJECT) {
        if (node->u.fields.entries.len) {
            ptr_map_set_i(&node->u.fields, stack_elem->selected_i, new_node);
        }
    } else if (node->tag == TREDIT_NODE_TAG_ARRAY) {
        if (node->u.children.len) {
            node->u.children.elems[stack_elem->selected_i] = new_node;
        }
    } else if (node->tag == TREDIT_NODE_TAG_UNION) {
        struct tredit_type *type = tredit_type_deref(stack_elem->type);
        if (type) {
            const char *selected_tag = ptr_map_get_name_i(&type->u.fields, stack_elem->selected_i);
            node->u.u.tag = selected_tag;
        }
        node->u.u.child = new_node;
    }
    return 0;
}


static void _render_child(struct tredit_node *child, FILE *outfile) {
    if (tredit_node_inline(child)) {
        tredit_node_print(outfile, child, 0);
    } else if (child->tag == TREDIT_NODE_TAG_OBJECT) {
        fputs(child->u.fields.entries.len? "{ ... }": "{}", outfile);
    } else if (child->tag == TREDIT_NODE_TAG_ARRAY) {
        fputs(child->u.children.len? "[ ... ]": "[]", outfile);
    } else if (child->tag == TREDIT_NODE_TAG_UNION) {
        fputs("union {", outfile);
        _render_child(child->u.u.child, outfile);
        fputc('}', outfile);
    } else {
        tredit_node_print(outfile, child, 0);
    }
}


static void render_stack(struct ptr_array *stack, FILE *outfile) {

    /* Render all previous nodes as a dotted path */
    fputc('(', outfile);
    for (int depth = 0; depth < stack->len - 1; depth++) {
        struct stack_elem *stack_elem = stack->elems[depth];
        fputc('.', outfile);
        if (stack_elem->node->tag == TREDIT_NODE_TAG_OBJECT) {
            const char *field_name = ptr_map_get_name_i(&stack_elem->node->u.fields, stack_elem->selected_i);
            fputs(field_name, outfile);
        } else if (stack_elem->node->tag == TREDIT_NODE_TAG_ARRAY) {
            fprintf(outfile, "%i", stack_elem->selected_i);
        } else if (stack_elem->node->tag == TREDIT_NODE_TAG_UNION) {
            fputs(stack_elem->node->u.u.tag, outfile);
        }
    }
    fputs(")\n", outfile);

    /* Render the last node in the stack (the "current node") */
    struct stack_elem *stack_elem = stack->elems[stack->len - 1];
    struct tredit_node *node = stack_elem->node;
    struct tredit_type *type = stack_elem->type;
    if (node->tag == TREDIT_NODE_TAG_OBJECT) {
        fputs("{\n", outfile);
        for (int i = 0; i < node->u.fields.entries.len; i++) {
            struct tredit_node *child = ptr_map_get_i(&node->u.fields, i);
            const char *field_name = ptr_map_get_name_i(&node->u.fields, i);
            fputs("  ", outfile);
            fputc(stack_elem->selected_i == i? SELECTED_CHAR: UNSELECTED_CHAR, outfile);
            fprintf(outfile, " %s: ", field_name);
            _render_child(child, outfile);
            fputc('\n', outfile);
        }
        fputs("}\n", outfile);
    } else if (node->tag == TREDIT_NODE_TAG_ARRAY) {
        fputs("[\n", outfile);
        for (int i = 0; i < node->u.children.len; i++) {
            struct tredit_node *child = node->u.children.elems[i];
            fputs("  ", outfile);
            fputc(stack_elem->selected_i == i? SELECTED_CHAR: UNSELECTED_CHAR, outfile);
            fprintf(outfile, " %i: ", i);
            _render_child(child, outfile);
            fputc('\n', outfile);
        }
        fputs("]\n", outfile);
    } else if (node->tag == TREDIT_NODE_TAG_UNION) {
        fputs("union {\n", outfile);
        struct tredit_type *underlying_type = tredit_type_deref(type);
        if (underlying_type) {
            for (int i = 0; i < underlying_type->u.fields.entries.len; i++) {
                const char *field_name = ptr_map_get_name_i(&underlying_type->u.fields, i);
                fputs("  ", outfile);
                fputc(stack_elem->selected_i == i? SELECTED_CHAR: UNSELECTED_CHAR, outfile);
                fprintf(outfile, " %s: ", field_name);
                if (node->u.u.tag == field_name) {
                    _render_child(node->u.u.child, outfile);
                } else {
                    fputs("EMPTY", outfile);
                }
                fputc('\n', outfile);
            }
        } else {
            fprintf(outfile, "  %c %s: ", SELECTED_CHAR, node->u.u.tag);
            _render_child(node->u.u.child, outfile);
            fputc('\n', outfile);
        }
        fputs("}\n", outfile);
    }
}


static tredit_node_walk_func _node_contains_walk_func;
static int _node_contains_walk_func(struct tredit_node *node, struct tredit_node *parent, int i, const char *name, int depth, void *data) {
    struct tredit_node *find_node = data;
    if (node == find_node) {
        /* Stops recursion, returning 2 from the entire stack of recursive
        calls */
        return 2;
    }
    return 0;
}
static bool _node_contains(struct tredit_node *container_node, struct tredit_node *node) {
    return tredit_node_walk(container_node, NULL, -1, NULL, 0, &_node_contains_walk_func, node) == 2;
}


int tredit_editor(struct parser_node_def *root_node_def, FILE *infile, FILE *outfile) {
    int err = 0;
    struct ptr_array _stack = {0}, *stack = &_stack; /* struct stack_elem */
    struct stack_elem *root_stack_elem = create_stack_elem(root_node_def->node, root_node_def->type);
    if (!root_stack_elem) goto err;
    if (ptr_array_append(stack, root_stack_elem)) goto err;

    struct tredit_node *copied_node = NULL;

    while (1) {

        /* Render the stack */
        render_stack(stack, outfile);

        /* Prompt */
        fprintf(outfile, "> ");

        /* Eat whitespace, get first non-whitespace character */
        int c;
        while (strchr(" \t\n", c = getc(infile)));

        struct stack_elem *stack_elem = stack->elems[stack->len - 1];
        struct tredit_node *node = stack_elem->node;
        struct tredit_type *type = stack_elem->type;
        struct tredit_node *selected_node = _get_selected_node(stack_elem);
        struct tredit_type *selected_type = _get_selected_type(stack_elem);

        switch (c) {
            case EOF:
            case 'q':
                goto end;
            case 'h': {
                fprintf(outfile,
                    "Commands:\n"
                    "  q: quit\n"
                    "  h: help\n"
                    "  u/d: up/down\n"
                    "  e/b: enter/back\n"
                    "  p: print selected node\n"
                    "  c: copy (reference to selected node)\n"
                    "  v: paste (copied node reference)\n"
                    "  f: set to default value\n"
                    "  n: set to null\n"
                    "  mu/md: move up/down\n"
                    "  ib/ia: insert before/after\n"
                    "  r: remove\n"
                    "  +: increment integer\n"
                    "  -: decrement integer\n"
                    "  0: set integer to 0\n"
                );
            } break;
            case 'u': {
                int len = stack_elem_len(stack_elem);
                if (--stack_elem->selected_i < 0) stack_elem->selected_i = len - 1;
            } break;
            case 'd': {
                int len = stack_elem_len(stack_elem);
                if (++stack_elem->selected_i >= len) stack_elem->selected_i = 0;
            } break;
            case 'e': {
                if (!selected_node) {
                    fprintf(outfile, "No selected node\n");
                } else if (selected_node->tag == TREDIT_NODE_TAG_OBJECT || selected_node->tag == TREDIT_NODE_TAG_ARRAY) {
                    struct stack_elem *new_stack_elem = create_stack_elem(selected_node, selected_type);
                    if (!new_stack_elem) goto err;
                    if (ptr_array_append(stack, new_stack_elem)) goto err;
                } else {
                    fprintf(outfile, "Can only enter nodes of type array or object\n");
                }
            } break;
            case 'b': {
                if (stack->len <= 1) {
                    fprintf(outfile, "Already at top of stack!\n");
                } else {
                    struct stack_elem *stack_elem = ptr_array_pop(stack);
                    free(stack_elem);
                }
            } break;
            case 'p': {
                if (!selected_node) {
                    fprintf(outfile, "No selected node\n");
                } else {
                    tredit_node_print(outfile, selected_node, 0);
                    fputc('\n', outfile);
                }
            } break;
            case 'c': {
                if (!selected_node) {
                    fprintf(outfile, "No selected node\n");
                } else {
                    copied_node = selected_node;
                    fprintf(outfile, "Copied a reference to selected node!\n");
                }
            } break;
            case 'v': {
                if (!selected_node) {
                    fprintf(outfile, "No selected node\n");
                    continue;
                } else if (!copied_node) {
                    fprintf(outfile, "No copied node to paste!\n");
                    continue;
                } else if (_node_contains(selected_node, copied_node)) {
                    fprintf(outfile, "Can't paste a node over its container!\n");
                    continue;
                }
                if (tredit_type_weak(selected_type)) {
                    /* Paste weakref */
                    fprintf(outfile, "NOT IMPLEMENTED\n");
                } else {
                    fprintf(outfile, "Pasting is only allowed onto weakrefs right now\n");
                }
            } break;
            case 'f': {
                if (!selected_node) {
                    fprintf(outfile, "No selected node\n");
                    continue;
                }
                /* TODO: set current object field or array element to its
                default value */
                fprintf(outfile, "NOT IMPLEMENTED\n");
            } break;
            case 'n': {
                if (!selected_node) {
                    fprintf(outfile, "No selected node\n");
                    continue;
                }
                /* TODO: set current object field or array element to null */
                /* NOTE: make sure we check types! */
                fprintf(outfile, "NOT IMPLEMENTED\n");
            } break;
            case 'm': {
                c = getc(infile);
                if (c != 'u' && c != 'd') {
                    fprintf(outfile, "Following [m], expected [u] or [d], but got: [%c]\n", c);
                    continue;
                }
                if (node->tag != TREDIT_NODE_TAG_ARRAY) {
                    fprintf(outfile, "Can only move elements of an array\n");
                    continue;
                }

                /* TODO */
            } break;
            case 'i': {
                c = getc(infile);
                if (c != 'b' && c != 'a') {
                    fprintf(outfile, "Following [i], expected [b] or [a], but got: [%c]\n", c);
                    continue;
                }
                if (node->tag != TREDIT_NODE_TAG_ARRAY) {
                    fprintf(outfile, "Can only insert in an array\n");
                    continue;
                }

                struct tredit_type *underlying_type = tredit_type_deref(type);
                struct tredit_type *new_type = underlying_type? underlying_type->u.child_type: NULL;
                struct tredit_node *new_node;
                if (tredit_node_create_default(new_type, &new_node)) goto err;
                {
                    /* All error handling in this block should
                    `goto insert_err` */
                    if (!node->u.children.len) {
                        if (ptr_array_append(&node->u.children, new_node)) goto insert_err;
                        stack_elem->selected_i = 0;
                    } else if (c == 'b') {
                        if (ptr_array_insert_before(&node->u.children, stack_elem->selected_i, new_node)) goto insert_err;
                        stack_elem->selected_i++;
                    } else if (c == 'a') {
                        if (ptr_array_insert_after(&node->u.children, stack_elem->selected_i, new_node)) goto insert_err;
                    }
                }
                break;
                insert_err:
                tredit_node_free(new_node);
                goto err;
            } break;
            case 'r': {
                if (node->tag != TREDIT_NODE_TAG_ARRAY) {
                    fprintf(outfile, "Can only remove elements of an array\n");
                    continue;
                } else if (!selected_node) {
                    fprintf(outfile, "No selected node\n");
                    continue;
                }
                /* TODO: remove selected node (i.e. remove selected array element) */
                fprintf(outfile, "NOT IMPLEMENTED\n");
            } break;
            case '+':
            case '-':
            case '0':
            case '1': {
                if (!selected_node) {
                    fprintf(outfile, "No selected node\n");
                } else if (selected_node->tag == TREDIT_NODE_TAG_INTEGER) {
                    if (c == '+') {
                        selected_node->u.i++; /* TODO: min/max/wrap */
                    } else if (c == '-') {
                        selected_node->u.i--; /* TODO: min/max/wrap */
                    } else if (c == '0') {
                        selected_node->u.i = 0; /* TODO: min/max check */
                    } else if (c == '1') {
                        selected_node->u.i = 1; /* TODO: min/max check */
                    }
                } else if (selected_node->tag == TREDIT_NODE_TAG_BOOLEAN) {
                    if (c == '+' || c == '-') {
                        selected_node->u.b = ! selected_node->u.b;
                    } else if (c == '0') {
                        selected_node->u.b = false;
                    } else if (c == '1') {
                        selected_node->u.b = true;
                    }
                } else {
                    fprintf(outfile, "Can only use [%c] with integer nodes\n", c);
                }
            } break;
            default: {
                fprintf(outfile, "Unrecognized editor command character: [%c]\n", c);
                fprintf(outfile, "(Try [h] for help, [q] to quit)\n");
            } break;
        }
    }

err:
    err = 1;
end:
    for (int i = 0; i < stack->len; i++) {
        struct stack_elem *stack_elem = stack->elems[i];
        free(stack_elem);
    }
    ptr_array_cleanup(stack);
    return err;
}
