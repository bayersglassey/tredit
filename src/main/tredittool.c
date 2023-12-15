
#include <stdio.h>

#include <SDL2/SDL.h>

#include "../tredit.h"
#include "../tredit_parser.h"


/* Don't bother reading more input than this */
#define MAX_READ_BYTES (1024 * 1024 * 5)
char buf[MAX_READ_BYTES + 1];

#define SELECTED_CHAR '+'
#define UNSELECTED_CHAR ' '


static void print_help(FILE *file) {
    fprintf(file,
        "Options:\n"
        "   -h   --help            Shows this message\n"
        "   -f   --file            Path of file to parse\n"
        "   -vl  --verbose-lexer   Verbose lexer\n"
        "   -vp  --verbose-parser  Verbose parser\n"
        "   -v   --verbose         Verbose lexer & parser\n"
        "   -pt  --print-types     Print all type definitions\n"
        "   -pn  --print-nodes     Print all nodes\n"
        "   -p   --print           Print all type definitions & nodes\n"
        "   -e   --edit            Start interactive editor for indicated node\n"
    );
}


static struct tredit_stack_elem *create_stack_elem(struct tredit_node *node) {
    struct tredit_stack_elem *stack_elem = malloc(sizeof(*stack_elem));
    if (!stack_elem) {
        perror(__func__);
        return NULL;
    }
    stack_elem->node = node;
    struct tredit_type *type = tredit_type_deref(node->type);
    if (type && type->tag == TREDIT_NODE_TAG_UNION) {
        stack_elem->selected_i = ptr_map_index(&type->u.fields, node->u.u.tag);
    } else {
        stack_elem->selected_i = 0;
    }
    return stack_elem;
}


static int tredit_stack_elem_len(struct tredit_stack_elem *stack_elem) {
    if (stack_elem->node->tag == TREDIT_NODE_TAG_OBJECT) {
        return stack_elem->node->u.fields.entries.len;
    } else if (stack_elem->node->tag == TREDIT_NODE_TAG_ARRAY) {
        return stack_elem->node->u.children.len;
    } else if (stack_elem->node->tag == TREDIT_NODE_TAG_UNION) {
        struct tredit_type *type = tredit_type_deref(stack_elem->node->type);
        if (type) return type->u.fields.entries.len;
    }
    return -1;
}


static struct tredit_node *tredit_stack_elem_selected_node(struct tredit_stack_elem *stack_elem) {
    struct tredit_node *node = stack_elem->node;
    if (node->tag == TREDIT_NODE_TAG_OBJECT) {
        if (!node->u.fields.entries.len) return NULL;
        return ptr_map_get_i(&node->u.fields, stack_elem->selected_i);
    } else if (node->tag == TREDIT_NODE_TAG_ARRAY) {
        if (!node->u.children.len) return NULL;
        return node->u.children.elems[stack_elem->selected_i];
    } else if (node->tag == TREDIT_NODE_TAG_UNION) {
        struct tredit_type *type = tredit_type_deref(stack_elem->node->type);
        if (!type) return node->u.u.child;
        const char *selected_tag = ptr_map_get_name_i(&type->u.fields, stack_elem->selected_i);
        if (node->u.u.tag == selected_tag) return node->u.u.child;
    }
    return NULL;
}


static void _render_child(struct tredit_node *child, FILE *outfile) {
    struct tredit_type *type = tredit_type_deref(child->type);
    if (type && type->is_inline) {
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
        struct tredit_stack_elem *stack_elem = stack->elems[depth];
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
    struct tredit_stack_elem *stack_elem = stack->elems[stack->len - 1];
    struct tredit_node *node = stack_elem->node;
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
        struct tredit_type *type = tredit_type_deref(node->type);
        if (type) {
            for (int i = 0; i < type->u.fields.entries.len; i++) {
                const char *field_name = ptr_map_get_name_i(&type->u.fields, i);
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


static int edit(struct tredit_node *root_node, struct ptr_map *types, FILE *infile, FILE *outfile) {
    int err = 0;
    struct ptr_array _stack = {0}, *stack = &_stack; /* struct tredit_stack_elem */
    struct tredit_stack_elem *root_stack_elem = create_stack_elem(root_node);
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

        struct tredit_stack_elem *stack_elem = stack->elems[stack->len - 1];
        struct tredit_node *node = stack_elem->node;
        struct tredit_node *selected_node = tredit_stack_elem_selected_node(stack_elem);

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
                break;
            }
            case 'u': {
                int len = tredit_stack_elem_len(stack_elem);
                if (--stack_elem->selected_i < 0) stack_elem->selected_i = len - 1;
                break;
            }
            case 'd': {
                int len = tredit_stack_elem_len(stack_elem);
                if (++stack_elem->selected_i >= len) stack_elem->selected_i = 0;
                break;
            }
            case 'e': {
                if (!selected_node) {
                    fprintf(outfile, "No selected node\n");
                } else if (selected_node->tag == TREDIT_NODE_TAG_OBJECT || selected_node->tag == TREDIT_NODE_TAG_ARRAY) {
                    struct tredit_stack_elem *new_stack_elem = create_stack_elem(selected_node);
                    if (!new_stack_elem) goto err;
                    if (ptr_array_append(stack, new_stack_elem)) goto err;
                } else {
                    fprintf(outfile, "Can only enter nodes of type array or object\n");
                }
                break;
            }
            case 'b': {
                if (stack->len <= 1) {
                    fprintf(outfile, "Already at top of stack!\n");
                } else {
                    struct tredit_stack_elem *stack_elem = ptr_array_pop(stack);
                    free(stack_elem);
                }
                break;
            }
            case 'p': {
                if (!selected_node) {
                    fprintf(outfile, "No selected node\n");
                } else {
                    tredit_node_print(outfile, selected_node, 0);
                    fputc('\n', outfile);
                }
                break;
            }
            case 'c': {
                if (!selected_node) {
                    fprintf(outfile, "No selected node\n");
                } else {
                    copied_node = selected_node;
                    fprintf(outfile, "Copied a reference to selected node!\n");
                }
                break;
            }
            case 'v': {
                /* TODO: "paste" copied_node as the value of the current object
                field or array element.
                NOTE: make sure we handle weak & strong refs correctly!..
                For a strong ref, we need to actually copy the nodes involved,
                no cycles allowed!..
                Whereas for weak refs, we should just paste a reference. */
                break;
            }
            case 'f': {
                /* TODO: set current object field or array element to its
                default value */
                break;
            }
            case 'n': {
                /* TODO: set current object field or array element to null */
                break;
            }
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
                break;
            }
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

                struct tredit_type *type;
                if (tredit_type_dereference(node->type, &type, NULL, NULL)) goto err;
                struct tredit_type *new_type = type? type->u.child_type: NULL;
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
                if (new_node) {
                    tredit_node_cleanup(new_node);
                    free(new_node);
                }
                goto err;
            }
            case 'r': {
                if (node->tag != TREDIT_NODE_TAG_ARRAY) {
                    fprintf(outfile, "Can only remove elements of an array\n");
                    continue;
                }
                if (!selected_node) {
                    fprintf(outfile, "No selected node\n");
                    continue;
                }

                /* TODO: instead of just nulling copied_node, let's first
                check whether it would be removed...
                Requires a way to recursively walk a node tree, though. */
                copied_node = NULL;

                /* TODO: remove selected node */
                break;
            }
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
                break;
            }
            default: {
                fprintf(outfile, "Unrecognized editor command character: [%c]\n", c);
                fprintf(outfile, "(Try [h] for help, [q] to quit)\n");
                break;
            }
        }
    }

err:
    err = 1;
end:
    for (int i = 0; i < stack->len; i++) {
        struct tredit_stack_elem *stack_elem = stack->elems[i];
        free(stack_elem);
    }
    ptr_array_cleanup(stack);
    return err;
}


static int parse(
    const char *buf,
    bool verbose_lexer,
    bool verbose_parser,
    bool print_types,
    bool print_nodes,
    const char *edit_node_name
) {
    struct lexer lexer = {0};
    struct ptr_map types = {0}; /* struct tredit_type */
    struct ptr_map nodes = {0}; /* struct tredit_node */
    struct stringstore stringstore = {0};
    struct parser parser = {
        .verbose = verbose_parser,
        .lexer = &lexer,
        .types = &types,
        .nodes = &nodes,
        .stringstore = &stringstore
    };
    lexer_init(&lexer, buf, verbose_lexer);

    /* Parse */
    if (parser_parse(&parser)) {
        fprintf(stderr,
            "NOTE: There were parse errors (try turning on verbose output)\n");
        return 1;
    }

    /* Print */
    if (print_types) parser_print_types(stdout, &parser);
    if (print_nodes) parser_print_nodes(stdout, &parser);

    /* Edit */
    if (edit_node_name) {
        struct tredit_node *node = ptr_map_get(parser.nodes, edit_node_name);
        if (!node) {
            fprintf(stderr, "Couldn't find node: %s\n", edit_node_name);
            return 1;
        }
        if (edit(node, parser.types, stdin, stderr)) return 1;
    }

    /* Cleanup types */
    for (int i = 0; i < types.entries.len; i++) {
        const char *name = ptr_map_get_name_i(&types, i);
        struct tredit_type *type = ptr_map_get_i(&types, i);
        tredit_type_cleanup(type);
        free(type);
    }
    ptr_map_cleanup(&types);

    /* Cleanup nodes */
    for (int i = 0; i < nodes.entries.len; i++) {
        const char *name = ptr_map_get_name_i(&nodes, i);
        struct tredit_node *node = ptr_map_get_i(&nodes, i);
        struct tredit_type *type = node->type;
        tredit_node_cleanup(node);
        free(node);
        /* NOTE: nodes in parser->nodes own their types */
        tredit_type_cleanup(type);
        free(type);
    }
    ptr_map_cleanup(&nodes);

    stringstore_cleanup(&stringstore);
    return 0;
}


int main(int n_args, char **args) {
    const char *filepath = NULL;
    bool verbose_lexer = false;
    bool verbose_parser = false;
    bool print_types = false;
    bool print_nodes = false;
    const char *edit_node_name = NULL;

    int arg_i = 1;
    for (; arg_i < n_args; arg_i++) {
        char *arg = args[arg_i];
        if (!strcmp(arg, "-h") || !strcmp(arg, "--help")) {
            print_help(stdout);
            exit(0);
        } else if (!strcmp(arg, "-f") || !strcmp(arg, "--file")) {
            if (++arg_i >= n_args) {
                fprintf(stderr, "Missing value for option: %s\n\n", arg);
                print_help(stderr);
                exit(1);
            }
            filepath = args[arg_i];
        } else if (!strcmp(arg, "-vl") || !strcmp(arg, "--verbose-lexer")) {
            verbose_lexer = true;
        } else if (!strcmp(arg, "-vp") || !strcmp(arg, "--verbose-parser")) {
            verbose_parser = true;
        } else if (!strcmp(arg, "-v") || !strcmp(arg, "--verbose")) {
            verbose_lexer = verbose_parser = true;
        } else if (!strcmp(arg, "-pt") || !strcmp(arg, "--print-types")) {
            print_types = true;
        } else if (!strcmp(arg, "-pn") || !strcmp(arg, "--print-nodes")) {
            print_nodes = true;
        } else if (!strcmp(arg, "-p") || !strcmp(arg, "--print")) {
            print_types = print_nodes = true;
        } else if (!strcmp(arg, "-e") || !strcmp(arg, "--edit")) {
            if (++arg_i >= n_args) {
                fprintf(stderr, "Missing value for option: %s\n\n", arg);
                print_help(stderr);
                exit(1);
            }
            edit_node_name = args[arg_i];
        } else {
            fprintf(stderr, "Unrecognized option: %s\n\n", arg);
            print_help(stderr);
            exit(1);
        }
    }

    if (!filepath) {
        fprintf(stderr, "Missing required option: --filepath\n\n");
        print_help(stderr);
        exit(1);
    }
    FILE *file = filepath[0] == '-' && filepath[1] == '\0'? stdin: fopen(filepath, "r");
    if (!file) {
        perror(__func__);
        return 1;
    }

    size_t size_read = fread(buf, 1, MAX_READ_BYTES, file);
    if (ferror(file)) {
        fprintf(stderr, "fread: error\n");
        return 1;
    }
    buf[size_read] = '\0';

    if (parse(
        buf, verbose_lexer, verbose_parser, print_types, print_nodes,
        edit_node_name
    )) return 1;

    if (file != stdin) if (fclose(file)) {
        perror(__func__);
        return 1;
    }
    return 0;
}
