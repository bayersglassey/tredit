#include <stdio.h>
#include <stdlib.h>

#include "ptr_array.h"


void ptr_array_cleanup(struct ptr_array *array) {
    free(array->elems);
}


int ptr_array_resize(struct ptr_array *array, int new_size) {
    /* Resizes array's underlying storage to indicated size.
    Silently refuses to resize to less than array->len.
    Returns 0 on success, 1 otherwise. */
    if (new_size < array->len) return 0;
    void **new_elems = realloc(array->elems, sizeof(*new_elems) * new_size);
    if (!new_elems) {
        perror(__func__);
        fprintf(stderr, "Couldn't resize array elems %p from %i to %i\n",
            array->elems, array->size, new_size);
        return 1;
    }
    array->elems = new_elems;
    array->size = new_size;
    return 0;
}


int ptr_array_add(struct ptr_array *array, void *elem) {
    if (array->len >= array->size) {
        int err = ptr_array_resize(array, array->size + 1);
        if (err) return err;
    }
    array->elems[array->len++] = elem;
    return 0;
}


void *ptr_array_pop(struct ptr_array *array) {
    if (!array->len) return NULL;
    void *elem = array->elems[array->len - 1];
    array->len--;
    return elem;
}
